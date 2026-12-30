// Mod: one window for all warehouses. Every good with its total and whether it grows, for the chosen good a chart over
// the whole game and how much lies in which warehouse, with a click to go there. It only reads.
// Licence: GPL-3.0-or-later
#include "panel.h"
#include "goods.h"
#include "sigs_stock.h"
S2_RUNTIME
#include "lang.h"

#define IN_STOCK(p, g) (((int (THISCALL*)(u8*, const u32*))0x004621E0)((p) + 0x114, &(u32){ (g) }))
#define IN_DEPOT(b, g) (((int (THISCALL*)(u8*, const u32*))0x004621E0)((b) + B_DEPOT_STOCK, &(u32){ (g) }))
#define SAMPLES 720
#define PLACES 40
enum { A_GOOD = 10, A_GO, A_SCROLL };
static const S2Host* g_host; static u8* g_world; static int g_player = -1, g_good = 1, g_n, g_places, g_first, g_test; static float g_next, g_step, g_look, g_first_t, g_last_t;
static unsigned short g_hist[GOODS][SAMPLES]; static int g_now[GOODS]; static struct { u32 lo, hi, type; int have; } g_place[PLACES];

static int past(int g, float ago) { float each = g_n > 1 ? (g_last_t - g_first_t) / (g_n - 1) : 0; int back = each > 0 ? (int)(ago / each + 0.5f) : 0, i = g_n - 1 - back; return g_n ? g_hist[g][i < 0 ? 0 : i] : 0; }
static int trend(int g) { int d = g_now[g] - past(g, 300.0f), lim = g_now[g] / 20 + 2; return d >= lim ? 1 : d <= -lim ? -1 : 0; }
static void look(u8* w, u8* pl) {
    for (int g = 0; g < GOODS; g++) g_now[g] = IN_STOCK(pl, GOOD[g].id);
    g_places = 0;
    for (u8** b = AT(w, 0x08, u8**); b != AT(w, 0x0C, u8**) && g_places < PLACES; b++) {
        u8* t = AT(*b, B_TYPE, u8*); if (AT(*b, B_PLAYER, u8*) != pl || !t || !AT(t, TYPE_IS_DEPOT, u8) || AT(*b, B_WORK_A, float) > 0.0f || AT(*b, B_WORK_B, float) > 0.0f) continue;
        int have = IN_DEPOT(*b, GOOD[g_good].id), at = g_places++; while (at > 0 && g_place[at - 1].have < have) { g_place[at] = g_place[at - 1]; at--; }
        g_place[at].lo = AT(*b, B_ID_LO, u32); g_place[at].hi = AT(*b, B_ID_HI, u32); g_place[at].type = AT(t, TYPE_ID, u32); g_place[at].have = have;
    }
    if (g_first > g_places - 5) g_first = g_places > 5 ? g_places - 5 : 0;
}
static void sample(void) {
    if (g_n == SAMPLES) { for (int g = 0; g < GOODS; g++) for (int i = 0; i < SAMPLES / 2; i++) g_hist[g][i] = g_hist[g][2 * i + 1]; g_n = SAMPLES / 2; g_step *= 2; }
    for (int g = 0; g < GOODS; g++) g_hist[g][g_n] = (unsigned short)(g_now[g] > 65535 ? 65535 : g_now[g]);
    g_n++;
}
static void show(u8* b) {                               // as the game's own key "next military building": camera there, window open
    u8* gui = ((u8* (*)(void))0x0047C4E0)(); u8* screen = gui ? AT(gui, GUI_SCREEN, u8*) : NULL; u8* view = AT(GAME(), GAME_VIEW, u8*); int* pos = &AT(b, B_POS, int); if (!screen || !view) return;
    ((void (THISCALL*)(u8*))0x005A4E20)(view); ((void (THISCALL*)(u8*, u8*))0x005A4F60)(view, b); ((void (THISCALL*)(u8*))0x0047A760)(gui); ((void (THISCALL*)(u8*))0x00615E30)(screen + SCREEN_CAMERA);
    ((void (THISCALL*)(u8*, int*))0x006182F0)(screen + SCREEN_CAMERA, pos); ((void (THISCALL*)(u8*, int*))0x00614710)(screen + SCREEN_SELECT, pos); ((void (THISCALL*)(u8*, int, u8*))0x0047ACD0)(gui, 0x17, screen);
}
static const WCHAR* placeName(u32 type) { return type == 0xF6E26CB3u ? TR(L"Headquarters", L"Ratusz") : type == 0xCF526FF3u ? TR(L"Harbor", L"Port") : TR(L"Warehouse", L"Spichlerz"); }
static u32 hash(void) { u32 h = 2166136261u ^ g_good ^ g_first << 6 ^ g_n << 12; for (int g = 0; g < GOODS; g++) h = (h ^ g_now[g]) * 16777619u; for (int i = 0; i < g_places; i++) h = ((h ^ g_place[i].lo) * 16777619u ^ g_place[i].have) * 16777619u; return h; }
static int paint(void) {
    int pad = P(PAD), in = P(pn.baseW) - 2 * pad, y = P(HEAD + 8), cw = in / 8, ch = P(38); WCHAR t[90]; HDC dc = pn.s.dc;
    for (int g = 0; g < GOODS; g++) {
        int x = pad + g % 8 * cw, v = y + g / 8 * (ch + P(4)), d = trend(g); pnSlot(x, v, cw - P(4), ch, g == g_good); pnGood(GOOD[g].col, GOOD[g].row, x + P(4), v + P(5), P(28), g_now[g] ? 255 : 100);
        wsprintfW(t, L"%d", g_now[g]); pnText(pn.bold, x + P(33), v, cw - P(48), ch, g_now[g] ? C_TEXT : C_DIM, DT_LEFT, t); pnHit(x, v, cw - P(4), ch, A_GOOD, g, NULL);
        if (d) pnText(pn.bold, x + cw - P(20), v, P(14), ch, d > 0 ? RGB(130, 230, 130) : C_WARN, DT_CENTER, d > 0 ? L"\u25B2" : L"\u25BC");
    }
    y += 4 * (ch + P(4)) + P(6);
    int h = P(130), x0 = pad + P(40), w = in - P(46), most = 5; for (int i = 0; i < g_n; i++) if (g_hist[g_good][i] > most) most = g_hist[g_good][i];
    int unit = 1; while (unit * 4 < most) unit = unit * 2 % 7 == 6 ? unit * 5 / 2 : unit * 2;                    // a round number for the four lines
    int top = unit * 4; float span = g_last_t - g_first_t;
    pnText(pn.bold, pad, y, in / 2, P(22), C_TITLE, DT_LEFT, GOOD[g_good].name[LANG]); wsprintfW(t, TR(L"now %d, 5 minutes ago %d", L"teraz %d, 5 minut temu %d"), g_now[g_good], past(g_good, 300.0f)); pnText(pn.font, pad + in / 3, y, in * 2 / 3, P(22), C_DIM, DT_RIGHT, t); y += P(26);
    GdiFlush(); ovFill(dc, x0, y, w, h, RGB(8, 22, 38));
    for (int i = 0; i <= 4; i++) { int v = y + h - 1 - i * (h - 1) / 4; ovFill(dc, x0, v, w, 1, i ? RGB(36, 60, 86) : C_LINE); wsprintfW(t, L"%d", i * unit); pnText(pn.small, pad, v - P(9), P(34), P(18), C_DIM, DT_RIGHT, t); }
    if (g_n > 1) {
        static POINT pt[SAMPLES + 2]; for (int i = 0; i < g_n; i++) { pt[i].x = x0 + i * (w - 1) / (g_n - 1); pt[i].y = y + h - 1 - g_hist[g_good][i] * (h - 1) / top; }
        pt[g_n].x = x0 + w - 1; pt[g_n].y = y + h - 1; pt[g_n + 1].x = x0; pt[g_n + 1].y = y + h - 1;
        HBRUSH b = CreateSolidBrush(RGB(26, 74, 92)); HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, GetStockObject(NULL_PEN)); Polygon(dc, pt, g_n + 2);
        HPEN p = CreatePen(PS_SOLID, P(2), RGB(104, 214, 196)); SelectObject(dc, p); Polyline(dc, pt, g_n); SelectObject(dc, op); SelectObject(dc, ob); DeleteObject(p); DeleteObject(b);
    }
    y += h; int m = (int)(span / 60.0f); wsprintfW(t, TR(L"%d min ago", L"%d min temu"), m); pnText(pn.small, x0, y, w / 2, P(18), C_DIM, DT_LEFT, t); pnText(pn.small, x0 + w / 2, y, w / 2, P(18), C_DIM, DT_RIGHT, TR(L"now", L"teraz")); y += P(24);
    for (int i = g_first; i < g_places && i < g_first + 5; i++, y += P(28)) {
        pnRow(pad, y, in, P(26)); pnText(pn.bold, pad + P(8), y, P(150), P(26), C_TEXT, DT_LEFT, placeName(g_place[i].type)); int bar = g_place[0].have ? P(150) * g_place[i].have / g_place[0].have : 0; if (bar) { GdiFlush(); ovFill(dc, pad + P(160), y + P(8), bar, P(10), RGB(60, 140, 140)); }
        wsprintfW(t, L"%d", g_place[i].have); pnText(pn.bold, pad + P(316), y, P(70), P(26), C_TEXT, DT_LEFT, t); pnButton(pad + in - P(70), y + P(1), P(66), P(24), TR(L"Show", L"Pokaż"), A_GO, i, NULL);
    }
    if (g_places > 5) { pnArrow(pad + in / 2 - P(30), y + P(2), P(20), 0, g_first > 0, A_SCROLL | ACT_REPEAT, -1, NULL); pnArrow(pad + in / 2 + P(10), y + P(2), P(20), 1, g_first + 5 < g_places, A_SCROLL | ACT_REPEAT, 1, NULL); y += P(26); }
    return (y * 100 + pn.scale - 1) / pn.scale + 16;
}
static void act(int a, int arg) {
    if (a == A_GOOD) { g_good = arg; g_first = 0; g_look = 0; }
    if (a == A_SCROLL) { g_first += arg; if (g_first > g_places - 5) g_first = g_places - 5; if (g_first < 0) g_first = 0; }
    if (a == A_GO && arg < g_places && g_world) { UniqueId id = { 0, 0, g_place[arg].lo, g_place[arg].hi }; u8* b = FIND_BUILDING(g_world, &id); if (b) show(b); }
}
static void __cdecl frame(void) {
    u8* w = pnFrame(); if (w != g_world || g_player != pn.player) { g_world = w; g_player = pn.player; g_n = g_places = g_first = 0; g_step = 10.0f; g_next = g_look = 0; }
    if (!w || !AT(GAME(), 0x58, u8*)) return;
    float now = AT(GAME(), GAME_SECONDS, float); if (now < 1.0f) return;
    if (now >= g_look || now < g_look - 5.0f) { g_look = now + 1.0f; look(w, LOCAL_PLAYER(AT(GAME(), GAME_PLAYERS, u8*))); }
    if (now >= g_next || now < g_next - 2 * g_step) { g_next = now + g_step; if (!g_n) g_first_t = now;
        g_last_t = now; sample(); if (g_test && g_n % 60 == 0) { char t[200]; wsprintfA(t, "%d s: %d samples each %d s, boards %d, %d warehouses, the first holds %d", (int)now, g_n, (int)g_step, g_now[1], g_places, g_places ? g_place[0].have : 0); g_host->log("stock", t); } }
}
__declspec(dllexport) int __cdecl S2ModInit(const S2Host* host) {
    g_host = host;
    langInit(host); if (host->apiVersion != S2_API_VERSION || !GetPrivateProfileIntW(L"Stock", L"Enabled", 1, host->ini)) return 0;
    for (int i = 0; i < (int)(sizeof(SIGS) / sizeof(SIGS[0])); i++)
        if (!host->sameBytes(SIGS[i].addr, SIGS[i].bytes, SIGS[i].len)) { char t[120]; wsprintfA(t, "game code differs: %s", SIGS[i].name); host->log("stock", t); return 0; }
    pn.title[0] = L"Warehouses"; pn.title[1] = L"Spichlerze"; pn.baseW = 600; pn.baseH = 580; pn.paint = paint; pn.hash = hash; pn.act = act;
    pnInit(host, "stock", L"Stock", L"NUM7", VK_NUMPAD7, 120, 120);
    pn.startOpen = GetPrivateProfileIntW(L"Stock", L"Open", 0, host->ini); g_test = GetPrivateProfileIntW(L"Stock", L"Log", 0, host->ini);
    host->onFrame(frame); host->log("stock", "ready");
    return 1;
}
