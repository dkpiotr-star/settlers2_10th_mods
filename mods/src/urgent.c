// Mod: urgent building sites. Click on one of your building sites: a button above it makes it urgent. Boards and
// stone that are free then go to urgent sites first; the mark is gone when the building is finished, and the button
// switches it off again. Goods already on their way still arrive.
//
// The choice travels as the game's coin command (0x2000C) with a marked building number, so every computer of a
// network game changes the list at the same moment. The mod is a rule of the game: all players need it.
// Licence: GPL-3.0-or-later
#include "gameart.h"
#include "under.h"
#include "sigs_urgent.h"
S2_RUNTIME
#include "lang.h"

#define CMD_VTABLE  0x00662FC8
#define CMD_COINS   CMD_NO(0x0C)
#define MARK        0x5A5B0000u                         // in the upper half of the building number; garrison_panel uses 5A5A
#define CONNECTED(a, b) (((int (THISCALL*)(u8*, u8*, u8*, int))0x0052F070)(AT(GAME(), 0x50, u8*), (a), (b), 1) & 0xFF)
#define REF(p)      (((u8* (THISCALL*)(u8*))0x005FE240)(p))
#define MAX_URGENT  64
typedef struct { u32 vtable, type, senderId, slot, idLo, idHi; } Command;

static const S2Host* g_host; static struct { u32 lo, hi; } g_urgent[MAX_URGENT]; static int g_count; static u8* g_world;
static OvSurface g_pic; static int g_scale, g_btn, g_hover, g_held, g_mx, g_my, g_failed; static u32 g_offer[2]; static float g_x, g_y; static WCHAR g_face[LF_FACESIZE]; static HFONT g_font;
static int g_picked;

static int unfinished(const u8* b) { return AT(b, B_WORK_A, float) > 0.0f || AT(b, B_WORK_B, float) > 0.0f; }
static int isUrgent(const u8* b) { for (int i = 0; i < g_count; i++) if (g_urgent[i].lo == AT(b, B_ID_LO, u32) && g_urgent[i].hi == AT(b, B_ID_HI, u32)) return 1; return 0; }

// ---- the rule: which of the places that need this good gets the next one ----
// The game takes the one that waits longest, or the one chosen by the distribution settings. `entry` is one good of
// one player: +4..+8 the places that need it.
static u8* THISCALL pick(u8* self, u8* needs, u8* entry, u8* from) {
    if (g_count) {
        u8* best = NULL; u32 since = 0;
        for (u8** q = AT(entry, 4, u8**); q && q != AT(entry, 8, u8**); q++) {
            u8* b = REF(*q + 8);
            if (!b || !unfinished(b) || !isUrgent(b) || (best && AT(*q, 0x50, u32) >= since) || !CONNECTED(REF(b + B_FLAG_REF), from)) continue;
            best = *q; since = AT(*q, 0x50, u32);
        }
        if (best) { g_picked++; return best; }
    }
    return ((u8* (THISCALL*)(u8*, u8*, u8*, u8*))0x004F11D0)(self, needs, entry, from);
}
static void __cdecl command(const u8* c) {
    if (AT(c, CMD_TYPE, u32) != CMD_COINS || (AT(c, CMD_ARGS + 4, u32) & 0xFFFFFFFE) != MARK || !GAME()) return;
    u32 lo = AT(c, CMD_ARGS, u32); int on = AT(c, CMD_ARGS + 4, u32) & 1, n = 0; u8* w = AT(GAME(), GAME_WORLD, u8*); char t[100];
    if (w != g_world) { g_world = w; g_count = 0; }
    for (int i = 0; i < g_count; i++) {                 // without the finished and demolished ones and this one
        UniqueId id = { 0, 0, g_urgent[i].lo, g_urgent[i].hi }; u8* b = FIND_BUILDING(w, &id);
        if (b && unfinished(b) && g_urgent[i].lo != lo) g_urgent[n++] = g_urgent[i];
    }
    g_count = n;
    UniqueId id = { 0, 0, lo, 0 }; u8* b = FIND_BUILDING(w, &id);
    if (on && b && unfinished(b) && g_count < MAX_URGENT) { g_urgent[g_count].lo = lo; g_urgent[g_count++].hi = 0; }
    wsprintfA(t, "site %X %s, %d urgent, %d goods sent first so far", lo, on ? "urgent" : "normal", g_count, g_picked); g_host->log("urgent", t);
}
static void send(u32 lo, int on) {
    u8* n = NET(); Command c = { CMD_VTABLE, CMD_COINS, NET_SENDER_ID(n), NET_SLOT(n), lo, MARK | (on ? 1 : 0) };
    NET_SEND(n, &c);
}

// ---- the button and the marks ----
static u8* world(u8** pl) {
    u8* game = GAME(); u8* w = game ? AT(game, GAME_WORLD, u8*) : NULL; u8* pm = game ? AT(game, GAME_PLAYERS, u8*) : NULL;
    if (!w || !pm || !NET() || !HAS_LOCAL(pm)) return NULL;
    *pl = LOCAL_PLAYER(pm); return w;
}
static u8* selected(u8* w, u8* pl) {
    u8* v = AT(GAME(), GAME_VIEW, u8*); if (!v || AT(v, 4, int) != 1) return NULL;
    UniqueId id = { 0, 0, AT(v, 0x38, u32), AT(v, 0x3C, u32) }; if (id.lo == 0xFFFFFFFF) return NULL;
    u8* b = FIND_BUILDING(w, &id); return b && AT(b, B_PLAYER, u8*) == pl && AT(b, B_TYPE, u8*) && unfinished(b) ? b : NULL;
}
#define BW (170 * g_scale / 100)
#define BH (28 * g_scale / 100)
#define MD (30 * g_scale / 100)
static int makePictures(IDirect3DDevice9* dev, int sh) {   // rows: "Make urgent", the same lit, "Urgent", the same lit; then the round mark
    if (g_pic.px && g_pic.dev == dev) return 1;
    if (!g_scale) g_scale = sh >= 2000 ? 175 : sh >= 1400 ? 135 : 100;
    if (!g_pic.px) {
        static Art parts; if (!ovInit(&g_pic, 512, 256)) return 0;
        memset(g_pic.px, 0, 512 * 256 * 4); g_font = ovFontNamed(15 * g_scale / 100, 1, g_face); artLoad(g_host, &parts, "uielements0.dds");
        for (int i = 0; i < 4; i++) {
            int y = i * (BH + 1), lit = i & 1;
            if (parts.px) artSlice(&g_pic, &parts, lit ? 8 : 9, lit ? 264 : 185, lit ? 206 : 204, lit ? 25 : 23, 10, 6, 10, 6, 0, y, BW, BH, 100, 255, 0);
            else { ovFill(g_pic.dc, 0, y, BW, BH, lit ? RGB(180, 90, 20) : RGB(84, 26, 20)); ovFrame(g_pic.dc, 0, y, BW, BH, RGB(196, 146, 74)); }
            const WCHAR* t = i < 2 ? TR(L"Make urgent", L"Pilna budowa") : TR(L"Urgent: click to stop", L"Pilna budowa: cofnij");
            ovText(g_pic.dc, g_font, 1, y + 1, BW, BH - 1, RGB(4, 8, 14), DT_CENTER, t); ovText(g_pic.dc, g_font, 0, y, BW, BH - 1, lit ? RGB(255, 255, 255) : RGB(255, 226, 164), DT_CENTER, t);
            GdiFlush(); for (int j = y; j < y + BH; j++) for (int x = 0; x < BW; x++) g_pic.px[j * 512 + x] |= 0xFF000000;
        }
        int r = MD / 2, cx = 400;
        for (int y = 0; y < MD; y++) for (int x = 0; x < MD; x++) {
            int d = (2 * x + 1 - MD) * (2 * x + 1 - MD) + (2 * y + 1 - MD) * (2 * y + 1 - MD), o = MD * MD, e = (MD - 5) * (MD - 5), k = x >= r - MD / 12 - 1 && x <= r + MD / 12;
            int bang = k && ((y > MD / 5 && y < MD * 3 / 5) || (y > MD * 2 / 3 && y < MD * 4 / 5 + 1));
            if (d < o) g_pic.px[y * 512 + cx + x] = d > e ? 0xFFC4924A : bang ? 0xFFFFF4DC : 0xF0B4281E;
        }
    }
    return ovUpload(&g_pic, dev, 256);
}
static int place(const u8* b, float* p) {
    float at[3]; u8* cam = CAMERA(); if (!cam) return 0;
    FIELD_TO_WORLD(&AT(b, B_POS, int), at); return PROJECT(cam, p, at) && p[2] > 0.0f && p[2] < 1.0f;
}
static void drawPart(IDirect3DDevice9* dev, int sw, int sh, int button) {      // the marks lie under the windows, the button above
    u8 *pl, *w = g_failed ? NULL : world(&pl); float p[3]; OvState st; int began = 0;
    if (button) { g_hover = 0; g_offer[0] = 0; } if (!w || w != g_world) return;
    u8* s = selected(w, pl); if (!s && !g_count) return;
    if (!makePictures(dev, sh)) { g_failed = 1; return; }
    if (!button) for (int i = 0; i < g_count; i++) {
        UniqueId id = { 0, 0, g_urgent[i].lo, g_urgent[i].hi }; u8* b = FIND_BUILDING(w, &id);
        if (!b || b == s || !unfinished(b) || AT(b, B_PLAYER, u8*) != pl || !place(b, p) || p[0] < 0 || p[1] < 0 || p[0] > sw || p[1] > sh) continue;
        if (!began && !(began = ovBegin(dev, &st))) return;
        ovQuad(dev, &g_pic, (float)(int)(p[0] - MD / 2), (float)(int)(p[1] - 60 * g_scale / 100 - MD), (float)MD, (float)MD, 400, 0, MD, MD, 0xFFFFFFFF);
    }
    if (button && s && place(s, p)) {
        DWORD pid = 0; HWND h = GetForegroundWindow(); POINT c; RECT rc; int on = isUrgent(s);
        g_x = (float)(int)(p[0] - BW / 2); g_y = (float)(int)(p[1] - 70 * g_scale / 100 - BH); g_offer[0] = AT(s, B_ID_LO, u32); g_offer[1] = on;
        if (h && (GetWindowThreadProcessId(h, &pid), pid == GetCurrentProcessId()) && GetCursorPos(&c) && ScreenToClient(h, &c) && GetClientRect(h, &rc) && rc.right > 0 && rc.bottom > 0) {
            g_mx = c.x * sw / rc.right; g_my = c.y * sh / rc.bottom; g_hover = g_mx >= g_x && g_my >= g_y && g_mx < g_x + BW && g_my < g_y + BH;
        }
        if (!began && !(began = ovBegin(dev, &st))) return;
        ovQuad(dev, &g_pic, g_x, g_y, (float)BW, (float)BH, 0, (on * 2 + g_hover) * (BH + 1), BW, BH, 0xFFFFFFFF);
    }
    if (began) ovEnd(dev, &st);
}
static void __cdecl marks(IDirect3DDevice9* dev, int sw, int sh) { drawPart(dev, sw, sh, 0); }
static void __cdecl draw(IDirect3DDevice9* dev, int sw, int sh) { drawPart(dev, sw, sh, 1); }
static void __cdecl frame(void) {
    u8 *pl, *w = world(&pl); int down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0, click = down && !g_btn; g_btn = down;
    if (w != g_world) { g_world = w; g_count = 0; g_picked = 0; }
    if (!down) g_held = 0;
    if (w && click && g_hover && g_offer[0]) { g_held = 1; send(g_offer[0], !g_offer[1]); }
}
static int __cdecl mouseIsOurs(void) { return g_hover || g_held; }

__declspec(dllexport) int __cdecl S2ModInit(const S2Host* host) {
    char t[120]; u8 c[5] = { 0xE8 }; g_host = host;
    langInit(host); if (host->apiVersion != S2_API_VERSION || !GetPrivateProfileIntW(L"Urgent", L"Enabled", 1, host->ini)) return 0;
    for (int i = 0; i < (int)(sizeof(SIGS) / sizeof(SIGS[0])); i++)
        if (!host->sameBytes(SIGS[i].addr, SIGS[i].bytes, SIGS[i].len)) { wsprintfA(t, "game code differs: %s", SIGS[i].name); host->log("urgent", t); return 0; }
    *(u32*)(c + 1) = (u32)pick - (0x004F12DC + 5); if (!host->writeCode(0x004F12DC, c, 5)) return 0;
    GetPrivateProfileStringW(L"GarrisonPanel", L"Font", L"Palatino Linotype", g_face, LF_FACESIZE, host->ini);
    host->onFrame(frame); underInit(host, marks); host->onDraw(draw); host->onCommand(command); host->onMouse(mouseIsOurs); host->log("urgent", "ready");
    return 1;
}
