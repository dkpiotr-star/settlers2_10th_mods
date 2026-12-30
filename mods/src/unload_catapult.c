// Mod: a button in the game's own window of a catapult ("Unload stones") and of a mint, smeltery, smithy and locksmith ("Unload
// goods"). The building stops (the game's own switch, so it orders nothing new), and the goods it holds go to its flag, from
// where the carriers take them to a warehouse. What finds no place at the flag goes straight to the nearest warehouse. So
// nothing is lost when the building is pulled down. Goods that were already on their way are unloaded too when they arrive.
// The game's own button starts the building again.
// A workshop uses its goods up only at the end of a piece of work: while somebody works, one of each stays for that piece.
//
// The order travels as the game's coin command with a marked building number, see urgent.c, so all computers of a network
// game do the same at the same moment. This is a rule of the game: all players need this mod.
// The name of the file matters: it must be loaded after tower.dll, both add something to the same window.
// Licence: GPL-3.0-or-later
#include "gameart.h"
#include "sigs_unload_catapult.h"
S2_RUNTIME
#include "lang.h"
#include "nearest.h"

static const struct { u32 type, good[2]; } KIND[] = {   // the first one is the catapult
    { 0xA1445EF3, { 0x55E952D3, 0 } },                  // catapult: stone
    { 0xBC203663, { 0x4F41C633, 0x7068DCD3 } },         // mint: gold, coal
    { 0x154551B3, { 0xEC5020BE, 0x7068DCD3 } },         // smeltery: iron ore, coal
    { 0xB779AB83, { 0x8198BF23, 0x7068DCD3 } },         // smithy: iron, coal
    { 0xFAADA31E, { 0x8198BF23, 0xC5C945A3 } },         // locksmith: iron, boards
};
#define KINDS ((int)(sizeof(KIND) / sizeof(KIND[0])))
#define CMD_VTABLE  0x00662FC8
#define CMD_COINS   CMD_NO(0x0C)
#define MARK        0x5A5D0000u                         // in the upper half of the building number; 5A5A, 5A5B and 5A5C are taken
#define B_RUNNING   0x260
#define SET_RUNNING(b, on) (((void (THISCALL*)(u8*, int))0x005ED3F0)((b) + 0x258, (on)))     // off: also takes back the orders for goods
#define GUI()       (((u8* (*)(void))0x0047C4E0)())
#define WINDOW_OPEN(gui, i) (((int (THISCALL*)(u8*, int))0x0047AD00)((gui), (i)) & 0xFF)
#define HOUSE_WINDOW 4
#define DRAW_SLOT   0x00669B78                          // how the game draws windows of this kind
#define MAX_JOBS    32
typedef struct { u32 vtable, type, senderId, slot, idLo, idHi; } Command;

static const S2Host* g_host; static u8* g_world; static u32 g_was;
static struct { u32 lo; int off, closed; DWORD since, sent; } g_job[MAX_JOBS]; static int g_jobs;    // buildings this player wants empty
static OvSurface g_pic; static WCHAR g_face[LF_FACESIZE], g_shown[2][120]; static HFONT g_font, g_small; static Art g_parts;
static IDirect3DDevice9* g_dev; static int g_sw, g_sh, g_failed, g_hover, g_held, g_btn, g_scale, g_high = 28, g_ready, g_seen, g_log;

static int jobOf(u32 lo) { for (int i = 0; i < g_jobs; i++) if (g_job[i].lo == lo) return i; return -1; }

// ---- the rule, carried out in the game's command step ----
static int kindOf(const u8* b) {
    if (!b || !AT(b, B_PLAYER, u8*) || !AT(b, B_TYPE, u8*) || AT(b, B_WORK_A, float) > 0.0f || AT(b, B_WORK_B, float) > 0.0f) return -1;
    for (int i = 0; i < KINDS; i++) if (KIND[i].type == AT(AT(b, B_TYPE, u8*), TYPE_ID, u32)) return i;
    return -1;
}
static int held(u8* b, int kind) { int n = 0; for (int i = 0; i < 2; i++) if (KIND[kind].good[i]) n += STOCK_COUNT(b, &KIND[kind].good[i]); return n; }
static int atWork(u8* b, int kind) {                    // a piece of work has begun, its goods are still in the stock
    if (!kind || !AT(b, 0xB8, u32)) return 0;
    u8* man = ((u8* (THISCALL*)(u8*, int))0x005E93E0)(b + 0xB0, 0);
    return man && AT(man, 0x20, int) == 4 && !AT(man, 0x380, u8);
}
static u8* find(u8* w, u32 lo) { UniqueId id = { 0, 0, lo, 0 }; u8* b = w ? FIND_BUILDING(w, &id) : NULL; return kindOf(b) >= 0 ? b : NULL; }
static void __cdecl command(const u8* c) {
    char t[140]; int toFlag = 0, toDepot = 0, closed = 0;
    if (AT(c, CMD_TYPE, u32) != CMD_COINS || AT(c, CMD_ARGS + 4, u32) != MARK || !GAME()) return;
    u8* b = find(AT(GAME(), GAME_WORLD, u8*), AT(c, CMD_ARGS, u32)); if (!b) return;
    SET_RUNNING(b, 0);                                  // first, or it orders new goods at once; also when it is off: a catapult's last shot has ordered one more
    u8 *flag = FLAG_OF(b), *transport = AT(GAME(), GAME_TRANSPORT, u8*), *depot = nearestStore(b); int job = jobOf(AT(c, CMD_ARGS, u32)), kind = kindOf(b), keep = atWork(b, kind);
    for (int more = 1; more;) {                         // one of each in turn, so that the flag gets both
        more = 0;
        for (int i = 0; i < 2; i++) {
            u32 good = KIND[kind].good[i]; if (!good || STOCK_COUNT(b, &good) <= keep) continue;
            if (!flag || !transport || !depot) { closed = 1; continue; }     // no road: the goods stay
            int room = (int)(AT(flag, FLAG_WARES_END, u32) - AT(flag, FLAG_WARES_BEGIN, u32)) / 32 + 1 < (int)FLAG_LIMIT;      // one place stays free for the traffic
            if (!STOCK_REMOVE(b, &good)) continue;
            if (room) { WARE_AT_FLAG(transport, flag, good); toFlag++; more = 1; }
            else if (DEPOT_ADD(depot, &good)) { toDepot++; more = 1; }
            else STOCK_ADD(b, &good);
        }
    }
    if (job >= 0) g_job[job].closed = closed;
    if (g_log) { wsprintfA(t, "building %X, kind %d: %d goods to the flag, %d to the warehouse, %d left%s%s", AT(c, CMD_ARGS, u32), kind, toFlag, toDepot, held(b, kind), keep ? ", at work" : "", closed ? ", no road" : ""); g_host->log("unload_catapult", t); }
}

// ---- the player's wish: stays until the player starts the catapult again ----
static u8* world(u8** pl) {
    u8* game = GAME(); u8* w = game ? AT(game, GAME_WORLD, u8*) : NULL; u8* pm = game ? AT(game, GAME_PLAYERS, u8*) : NULL;
    if (!w || !pm || !NET() || !HAS_LOCAL(pm)) return NULL;
    *pl = LOCAL_PLAYER(pm); return w;
}
static void send(u32 lo) { u8* n = NET(); Command c = { CMD_VTABLE, CMD_COINS, NET_SENDER_ID(n), NET_SLOT(n), lo, MARK }; NET_SEND(n, &c); }
static void runJobs(u8* w, const u8* pl) {
    DWORD now = GetTickCount();
    for (int i = 0; i < g_jobs; i++) {
        u8* b = find(w, g_job[i].lo); int runs = b && AT(b, B_RUNNING, u8); if (b && !runs) g_job[i].off = 1;
        if (!b || AT(b, B_PLAYER, u8*) != pl || (runs && (g_job[i].off || now - g_job[i].since > 10000))) { g_job[i--] = g_job[--g_jobs]; continue; }
        if (runs || !held(b, kindOf(b)) || now - g_job[i].sent < 1500) continue;     // more goods have arrived, a piece of work is done, or there was no road
        g_job[i].sent = now; send(g_job[i].lo);
    }
}

// ---- the button in the window ----
static u8* selected(u8* w, const u8* pl) {
    u8 *v = AT(GAME(), GAME_VIEW, u8*), *gui = GUI(); if (!v || AT(v, 4, int) != 1 || AT(v, 0x38, u32) == 0xFFFFFFFF || AT(v, 0x3C, u32)) return NULL;
    if (!gui || !AT(gui, 0x14 + 4 * HOUSE_WINDOW, u8*) || !WINDOW_OPEN(gui, HOUSE_WINDOW)) return NULL;
    u8* b = find(w, AT(v, 0x38, u32)); return b && AT(b, B_PLAYER, u8*) == pl ? b : NULL;
}
#define S(v) ((v) * g_scale / 100)
#define BW 200                                          // all sizes in dots of the window's own picture, 480 wide
#define BH g_high                                       // 28, in a workshop 24: a line of the game stands under it ("no worker", "stopped" ...)
#define BX 20
#define BY 151
#define BY_SHOP 153
#define TW 330
static void words(const u8* b, WCHAR* button, WCHAR* text) {
    int kind = kindOf(b), n = held((u8*)b, kind), at = jobOf(AT(b, B_ID_LO, u32)), job = at >= 0; g_ready = n > 0 && !job;
    if (kind) {                                         // no room for a line of our own: the button says it
        text[0] = 0;
        if (job && n) lstrcpyW(button, g_job[at].closed ? TR(L"No road to a warehouse", L"Brak drogi do spichlerza") : TR(L"Unloading...", L"Wyładowuję..."));
        else if (n) wsprintfW(button, TR(L"Unload goods (%d)", L"Wyładuj towary (%d)"), n);
        else lstrcpyW(button, job ? TR(L"Empty and stopped", L"Pusto, praca stoi") : TR(L"No goods to unload", L"Brak towarów"));
        return;
    }
    if (n) wsprintfW(button, TR(L"Unload stones (%d)", L"Wyładuj kamienie (%d)"), n); else lstrcpyW(button, TR(L"Unload stones", L"Wyładuj kamienie"));
    lstrcpyW(text, job && !n ? TR(L"Empty. No new stones until you start it again", L"Pusta. Bez nowych kamieni, aż ją znowu włączysz")
        : job && !g_job[at].closed ? TR(L"Unloading...", L"Wyładowuję...")
        : job ? TR(L"No road to a warehouse, the stones stay here", L"Brak drogi do spichlerza, kamienie zostają")
        : n ? TR(L"To the flag or a warehouse. It stops firing", L"Do flagi lub spichlerza. Ostrzał się zatrzyma")
        : TR(L"No stones to unload", L"Nie ma kamieni do wyładowania"));
}
static int paint(IDirect3DDevice9* dev, const WCHAR* button, const WCHAR* text) {      // rows: the button, lit, grey; then the line of text as a mask
    if (g_pic.px && g_pic.dev == dev && lstrcmpW(button, g_shown[0]) == 0 && lstrcmpW(text, g_shown[1]) == 0) return 1;
    if (!g_pic.px) {
        if (!ovInit(&g_pic, 1024, 256)) return 0;
        g_font = ovFontNamed(S(15), 1, g_face); g_small = ovFontNamed(S(14), 0, g_face); artLoad(g_host, &g_parts, "uielements0.dds");
    }
    int w = S(BW), h = S(BH); GdiFlush(); memset(g_pic.px, 0, 1024 * 256 * 4);
    for (int i = 0; i < 3; i++) {
        int y = i * (h + 1), lit = i == 1;
        if (g_parts.px) artSlice(&g_pic, &g_parts, lit ? 8 : 9, lit ? 264 : 185, lit ? 206 : 204, lit ? 25 : 23, 10, 6, 10, 6, 0, y, w, h, 100, 255, 0);
        else { ovFill(g_pic.dc, 0, y, w, h, lit ? RGB(180, 90, 20) : RGB(84, 26, 20)); ovFrame(g_pic.dc, 0, y, w, h, RGB(196, 146, 74)); }
        ovText(g_pic.dc, g_font, 1, y + 1, w, h - 1, RGB(4, 8, 14), DT_CENTER, button); ovText(g_pic.dc, g_font, 0, y, w, h - 1, lit ? RGB(255, 255, 255) : i ? RGB(150, 140, 130) : RGB(255, 226, 164), DT_CENTER, button);
        GdiFlush(); for (int j = y; j < y + h; j++) for (int x = 0; x < w; x++) g_pic.px[j * 1024 + x] |= 0xFF000000;
    }
    int y = 3 * (h + 1), tw = S(TW), th = S(20); ovText(g_pic.dc, g_small, 0, y, tw, th, RGB(255, 255, 255), DT_LEFT | DT_END_ELLIPSIS, text);
    GdiFlush(); for (int j = y; j < y + th; j++) for (int x = 0; x < tw; x++) { DWORD* q = &g_pic.px[j * 1024 + x]; *q = (*q & 255) << 24 | 0xFFFFFF; }
    lstrcpyW(g_shown[0], button); lstrcpyW(g_shown[1], text); return ovUpload(&g_pic, dev, 256);
}
// The game draws its window, our button comes right after it.
static void THISCALL drawWindow(u8* win) {
    ((void (THISCALL*)(u8*))g_was)(win);
    u8 *pl, *w = g_failed || !g_dev ? NULL : world(&pl), *b = w ? selected(w, pl) : NULL; if (!b || win != AT(GUI(), 0x14 + 4 * HOUSE_WINDOW, u8*)) return;
    float* r = &AT(win, WINDOW_PLACE, float); OvState st; WCHAR button[120], text[120]; HWND f = GetForegroundWindow(); DWORD pid = 0; POINT c; RECT rc;
    if (!g_scale) { g_scale = (int)(r[4] * g_sw / 480 * 100 + 0.5f); if (g_scale < 40 || g_scale > 300) { g_failed = 1; return; } }
    g_high = kindOf(b) ? 24 : 28; words(b, button, text); if (!paint(g_dev, button, text)) { g_failed = 1; return; }
    int x = (int)(r[0] * g_sw + 0.5f) + S(BX), y = (int)(r[1] * g_sh + 0.5f) + S(kindOf(b) ? BY_SHOP : BY); g_seen = 1; g_hover = 0;
    if (f && (GetWindowThreadProcessId(f, &pid), pid == GetCurrentProcessId()) && GetCursorPos(&c) && ScreenToClient(f, &c) && GetClientRect(f, &rc) && rc.right > 0 && rc.bottom > 0) {
        int mx = c.x * g_sw / rc.right, my = c.y * g_sh / rc.bottom; g_hover = mx >= x && my >= y && mx < x + S(BW) && my < y + S(BH);
    }
    if (!ovBegin(g_dev, &st)) return;
    ovQuad(g_dev, &g_pic, (float)x, (float)y, (float)S(BW), (float)S(BH), 0, (!g_ready ? 2 : g_hover) * (S(BH) + 1), S(BW), S(BH), 0xFFFFFFFF);
    if (text[0]) ovQuad(g_dev, &g_pic, (float)(x + 1), (float)(y + S(BH + 5) + 1), (float)S(TW), (float)S(20), 0, 3 * (S(BH) + 1), S(TW), S(20), 0xFF04080E);
    if (text[0]) ovQuad(g_dev, &g_pic, (float)x, (float)(y + S(BH + 5)), (float)S(TW), (float)S(20), 0, 3 * (S(BH) + 1), S(TW), S(20), 0xFFECEEF0);
    ovEnd(g_dev, &st);
}
static void __cdecl after(IDirect3DDevice9* dev, int w, int h) { if (!g_seen) g_hover = 0; g_seen = 0; if (g_sw && g_sw != w) { g_failed = g_pic.px != NULL; } g_dev = dev; g_sw = w; g_sh = h; }
static void __cdecl frame(void) {
    u8 *pl, *w = world(&pl); int down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0, click = down && !g_btn; g_btn = down; if (!down) g_held = 0;
    if (w != g_world) { g_world = w; g_jobs = 0; }
    if (!w) { g_hover = 0; return; }
    if (click && g_hover) {
        u8* b = selected(w, pl); g_held = 1;
        if (b && g_ready && g_jobs < MAX_JOBS) { DWORD now = GetTickCount(); g_job[g_jobs].lo = AT(b, B_ID_LO, u32); g_job[g_jobs].off = g_job[g_jobs].closed = 0; g_job[g_jobs].since = g_job[g_jobs].sent = now; g_jobs++; send(AT(b, B_ID_LO, u32)); }
    }
    runJobs(w, pl);
}
static int __cdecl mouseIsOurs(void) { return g_hover || g_held; }

__declspec(dllexport) int __cdecl S2ModInit(const S2Host* host) {
    char t[120]; u32 now = (u32)drawWindow; g_host = host; langInit(host);
    if (host->apiVersion != S2_API_VERSION || !GetPrivateProfileIntW(L"UnloadCatapult", L"Enabled", 1, host->ini)) return 0;
    for (int i = 0; i < (int)(sizeof(SIGS) / sizeof(SIGS[0])); i++)
        if (!host->sameBytes(SIGS[i].addr, SIGS[i].bytes, SIGS[i].len)) { wsprintfA(t, "game code differs: %s", SIGS[i].name); host->log("unload_catapult", t); return 0; }
    g_log = GetPrivateProfileIntW(L"UnloadCatapult", L"Log", 0, host->ini);
    GetPrivateProfileStringW(L"GarrisonPanel", L"Font", L"Palatino Linotype", g_face, LF_FACESIZE, host->ini);
    g_was = *(u32*)DRAW_SLOT; if (!host->writeCode(DRAW_SLOT, &now, 4)) return 0;      // the game's function, or the one of tower.dll
    host->onFrame(frame); host->onDraw(after); host->onCommand(command); host->onMouse(mouseIsOurs); host->log("unload_catapult", "ready");
    return 1;
}
