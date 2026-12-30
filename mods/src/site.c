// Mod: a small window beside the build menu that tells what the chosen place is good for, before anything is built:
// trees, ground for new trees and fields, rocks and fish in reach of a building there, and how many of your own
// buildings already share them. It only reads. What lies inside the mountains stays the geologist's secret.
// Licence: GPL-3.0-or-later
#define PN_STAY
#include "panel.h"
#include "nature.h"
#include "sigs_site.h"
S2_RUNTIME
#include "lang.h"

#define DISTANCE(a, b) (((int (THISCALL*)(const int*, const int*))0x00539150)((a), (b)))
#define WALKABLE(p)  (((int (THISCALL*)(u8*, const int*))0x00467D30)(AT(GAME(), 0x24, u8*), (p)))
#define STEP(p, dir) (((void (THISCALL*)(int*, int, int, int))0x00539240)((p), (dir), 1, 0))
#define MAP_W (*(int*)0x006C0BF0)
#define MAP_H (*(int*)0x006C0BF4)
#define GUI() (((u8* (*)(void))0x0047C4E0)())
#define BUILD_MENU 0
#define WINDOW_OPEN(gui, i) (((int (THISCALL*)(u8*, int))0x0047AD00)((gui), (i)) & 0xFF)
#define WOOD 0xCD6EC133u
#define STONE 0x55E952D3u
#define FISH 0x4012E5A3u
enum { TREES, GROUND, ROCKS, WATERS, FIELDS, ROWS };
static const struct { u32 type; const WCHAR* name[2]; int r, col, row; } ROW[ROWS] = {
    { 0x5A926FA3, { L"Woodcutter", L"Chata drwala" }, 6, 0, 0 }, { 0x3FF43D23, { L"Forester", L"Chata leśnika" }, 6, 1, 2 }, { 0x043185F3, { L"Quarry", L"Kamieniołom" }, 8, 2, 0 }, { 0x3EF3BC43, { L"Fisher", L"Chata rybaka" }, 8, 6, 0 }, { 0x07F63873, { L"Farm", L"Farma" }, 2, 4, 0 } };
static const S2Host* g_host; static int g_on, g_at[2], g_grown, g_young, g_n[ROWS], g_share[ROWS], g_all, g_log; static float g_next; static int* g_place; static u8* g_world;

static int plantable(u32 id) { for (int i = 0; i < (int)(sizeof(PLANTABLE) / 4); i++) if (PLANTABLE[i] == id) return 1; return 0; }
static int stones(u32 id) { for (int i = 0; i < (int)(sizeof(ROCK) / sizeof(ROCK[0])); i++) if (ROCK[i].id == id) return ROCK[i].stones; return 1; }
static u8 g_taken[21][21];                               // a tree, rock or field stands there
static void look(void) {
    u8 *map = AT(GAME(), 0x34, u8*), *all = AT(GAME(), 0x10, u8*); const u32* state = AT(AT(map, 0x18, u8*), 0x0C, u32*); const int* res = AT(AT(map, 0x30, u8*), 0x14, int*); const u32* ground = AT(AT(map, 0x14, u8*), 0x0C, u32*);
    g_grown = g_young = g_all = 0; memset(g_n, 0, sizeof(g_n)); memset(g_share, 0, sizeof(g_share)); memset(g_taken, 0, sizeof(g_taken)); if (!state || !res || !ground || !all) return;
    for (u8** q = AT(all, 0x0C, u8**); q != AT(all, 0x10, u8**); q++) {
        int* p = &AT(*q, 0x20, int); u8* t = AT(*q, 0x1C, u8*); int x = p[0] - g_at[0], y = p[1] - g_at[1]; if (!t || x < -10 || y < -10 || x > 10 || y > 10) continue;
        int d = DISTANCE(g_at, p); u32 good = AT(t, 0x3C, u32); g_taken[y + 10][x + 10] = 1;
        if (good == WOOD && d <= ROW[TREES].r) { if (AT(*q, 0x18, float) >= 0.99f) g_grown++; else g_young++; }
        if (good == STONE && d <= ROW[ROCKS].r) g_n[ROCKS] += stones(AT(t, 0, u32));
    }
    static u8 seen[21][21]; memset(seen, 0, sizeof(seen)); int door[2] = { g_at[0], g_at[1] }; STEP(door, 1);
    for (int y = -9; y <= 9; y++) for (int x = -9; x <= 9; x++) {
        int p[2] = { g_at[0] + x, g_at[1] + y }; if (p[0] < 1 || p[1] < 1 || p[0] >= MAP_W - 1 || p[1] >= MAP_H - 1) continue;
        int i = p[1] * MAP_W + p[0], d = DISTANCE(g_at, p); u32 s = state[i];
        int open = d > 1 && !g_taken[y + 10][x + 10] && !(s & 0x107) && WALKABLE(p) && plantable(ground[i]);
        if (open && d <= ROW[GROUND].r) g_n[GROUND]++;
        if (d > 0 && d <= ROW[FIELDS].r) { g_all++; g_n[FIELDS] += open; }
        if (DISTANCE(door, p) > ROW[WATERS].r || !(s >> 3 & 1) || !WALKABLE(p)) continue;          // a shore he can stand on
        for (int k = -1; k < 6; k++) { int f[2] = { p[0], p[1] }; if (k >= 0) STEP(f, k); int u = f[0] - g_at[0] + 10, v = f[1] - g_at[1] + 10; if (u < 0 || v < 0 || u > 20 || v > 20 || seen[v][u] || f[0] < 0 || f[1] < 0 || f[0] >= MAP_W || f[1] >= MAP_H) continue; seen[v][u] = 1; const int* r = res + 2 * (f[1] * MAP_W + f[0]); if ((u32)r[1] == FISH && r[0] > 0) g_n[WATERS] += r[0]; }
    }
    g_n[TREES] = g_grown + g_young;
    u8* w = AT(GAME(), GAME_WORLD, u8*); u8* pl = LOCAL_PLAYER(AT(GAME(), GAME_PLAYERS, u8*));
    for (u8** b = AT(w, 0x08, u8**); b != AT(w, 0x0C, u8**); b++) if (AT(*b, B_PLAYER, u8*) == pl && AT(*b, B_TYPE, u8*)) for (int k = 0; k < ROWS; k++) if (AT(AT(*b, B_TYPE, u8*), 0, u32) == ROW[k].type && DISTANCE(g_at, &AT(*b, B_POS, int)) <= 2 * ROW[k].r - 2) g_share[k]++;
}
static u32 hash(void) { u32 h = g_grown * 7919u + g_young; for (int k = 0; k < ROWS; k++) h = (h ^ (u32)(g_n[k] << 5 | g_share[k])) * 16777619u; return h; }
static int paint(void) {
    int pad = P(PAD), in = P(pn.baseW) - 2 * pad, y = P(HEAD + 6); WCHAR t[90];
    for (int k = 0; k < ROWS; k++, y += P(40)) {
        static const int good[ROWS] = { 12, 40, 20, 40, 14 }, poor[ROWS] = { 5, 20, 6, 15, 9 }; int v = k == TREES ? g_grown + g_young / 2 : g_n[k];
        pnRow(pad, y, in, P(38)); pnGood(ROW[k].col, ROW[k].row, pad + P(4), y + P(4), P(30), v ? 255 : 90);
        pnText(pn.bold, pad + P(42), y + P(1), in - P(46), P(19), C_TITLE, DT_LEFT, ROW[k].name[LANG]);
        if (g_share[k]) { wsprintfW(t, TR(g_share[k] == 1 ? L"shared with 1 near" : L"shared with %d near", L"w pobliżu już %d"), g_share[k]); pnText(pn.small, pad + P(130), y + P(1), in - P(134), P(19), C_WARN, DT_RIGHT, t); }
        if (k == TREES) { if (LANG) { int n = wsprintfW(t, L"%d %s", g_grown, plCount(g_grown, L"drzewo", L"drzewa", L"drzew")); if (g_young) wsprintfW(t + n, L", %d %s", g_young, plCount(g_young, L"młode", L"młode", L"młodych")); } else wsprintfW(t, g_young ? L"%d trees, %d young" : L"%d trees", g_grown, g_young); } else if (k == GROUND) wsprintfW(t, TR(L"room for %d trees", L"miejsce na drzewa: %d"), g_n[k]); else if (k == ROCKS) wsprintfW(t, TR(L"%d stones", L"kamień: %d"), g_n[k]); else if (k == WATERS) wsprintfW(t, TR(L"%d fish", L"ryby: %d"), g_n[k]); else wsprintfW(t, TR(L"%d of %d fields free", L"wolne pola: %d z %d"), g_n[k], g_all);
        pnText(pn.font, pad + P(42), y + P(18), in - P(46), P(19), v >= good[k] ? RGB(150, 235, 150) : v < poor[k] ? C_DIM : C_TEXT, DT_LEFT, t);
    }
    return (y * 100 + pn.scale - 1) / pn.scale + 14;
}
static void act(int a, int arg) { (void)a; (void)arg; }
static int g_sw, g_sh; static void __cdecl size(IDirect3DDevice9* dev, int sw, int sh) { (void)dev; g_sw = sw; g_sh = sh; }
static void __cdecl frame(void) {
    u8* w = pnFrame(); static int was; u8* gui = w ? GUI() : NULL; u8* screen = gui ? AT(gui, GUI_SCREEN, u8*) : NULL;
    int* place = screen && AT(gui, 0x14 + 4 * BUILD_MENU, u8*) && WINDOW_OPEN(gui, BUILD_MENU) ? &AT(screen, SCREEN_FLAG, int) : NULL;      // the field the build menu belongs to
    if (place && (place[0] < 1 || place[1] < 1 || place[0] >= MAP_W - 1 || place[1] >= MAP_H - 1)) place = NULL;
    if (w != g_world) { g_world = w; g_place = NULL; pn.open = 0; was = 0; }
    if (!w) return;
    if (was != pn.open && place) { g_on = pn.open; pnSave(L"Show", g_on); g_host->toast(g_on ? TR(L"Site preview: on", L"Podgląd miejsca: włączony") : TR(L"Site preview: off", L"Podgląd miejsca: wyłączony")); }      // the key or the cross
    else if (was != pn.open) { g_on = !g_on; pnSave(L"Show", g_on); g_host->toast(g_on ? TR(L"Site preview: on", L"Podgląd miejsca: włączony") : TR(L"Site preview: off", L"Podgląd miejsca: wyłączony")); }
    if (place) {
        int* p = place; float now = AT(GAME(), GAME_SECONDS, float);
        if (!g_place || p[0] != g_at[0] || p[1] != g_at[1] || now > g_next || now < g_next - 5) {
            int fresh = !g_place || p[0] != g_at[0] || p[1] != g_at[1]; g_at[0] = p[0]; g_at[1] = p[1]; g_next = now + 2.0f; if (g_on) look();
            if (fresh && g_log) { char t[160]; wsprintfA(t, "place %d,%d: %d trees, %d young, room %d, %d stones, %d fish, %d of %d fields", p[0], p[1], g_grown, g_young, g_n[GROUND], g_n[ROCKS], g_n[WATERS], g_n[FIELDS], g_all); g_host->log("site", t); }
        }
    }
    g_place = place; pn.open = g_on && place != NULL; was = pn.open;
    if (pn.open && g_sh) {                              // beside the build menu, which the game opens at the mouse
        const float* r = &AT(AT(gui, 0x14 + 4 * BUILD_MENU, u8*), WINDOW_PLACE, float); int x = (int)(r[0] * g_sw), wd = (int)(r[4] * g_sw) - 12, own = P(pn.baseW), y = (int)(r[1] * g_sh);
        pn.x = x + wd + own <= g_sw ? x + wd : x - own + 4; if (pn.x < 0) pn.x = 0; if (y + P(pn.h) > g_sh) y = g_sh - P(pn.h); pn.y = y < 0 ? 0 : y;
    }
}
__declspec(dllexport) int __cdecl S2ModInit(const S2Host* host) {
    g_host = host;
    langInit(host); if (host->apiVersion != S2_API_VERSION || !GetPrivateProfileIntW(L"Site", L"Enabled", 1, host->ini)) return 0;
    for (int i = 0; i < (int)(sizeof(SIGS) / sizeof(SIGS[0])); i++)
        if (!host->sameBytes(SIGS[i].addr, SIGS[i].bytes, SIGS[i].len)) { char t[120]; wsprintfA(t, "game code differs: %s", SIGS[i].name); host->log("site", t); return 0; }
    pn.title[0] = L"This place"; pn.title[1] = L"To miejsce"; pn.baseW = 270; pn.baseH = 260; pn.paint = paint; pn.hash = hash; pn.act = act;
    pnInit(host, "site", L"Site", L"NUM0", VK_NUMPAD0, 380, 600); g_on = GetPrivateProfileIntW(L"Site", L"Show", 1, host->ini); g_log = GetPrivateProfileIntW(L"Site", L"Log", 0, host->ini);
    host->onDraw(size); host->onFrame(frame); host->log("site", "ready");
    return 1;
}
