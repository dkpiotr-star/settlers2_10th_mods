// Mod: sets of priorities with one click: Balanced (the game's own), Training, Production, Expansion, and back to
// what the player had set before. A set changes the distribution of goods (which workshops get food, grain, iron,
// coal, boards and water first) and the order in which carriers take goods.
//
// Only the game's own commands for these two settings windows are sent (0x20025, 0x20027, 0x20028), so it works in
// network games also when the other players do not have it, and everything can still be changed by hand.
// Licence: GPL-3.0-or-later
#include "panel.h"
#include "sigs_presets.h"
S2_RUNTIME
#include "lang.h"

#define CMD_SHARE  CMD_NO(0x25)                           // good, number of the user in the list, share 0..1
#define CMD_ORDER  CMD_NO(0x27)                           // carriers: from place, to place
#define CMD_ORDER_RESET CMD_NO(0x28)
#define SHARES(pl) ((pl) + 0xC4)
#define ORDER(pl)  ((pl) + 0xAC)                        // +0x0C..+0x10: { vtable, good, place } of 12 bytes
#define SHARE_OF(pl, good) (((u8* (THISCALL*)(u8*, u32))0x00458420)(SHARES(pl), (good)))    // +0x10..+0x14: users of 20 bytes, share at +4, kind of building at +0xC
#define COMMAND(v, t) (v), (t), NET_SENDER_ID(NET()), NET_SLOT(NET())
enum { A_SET = 10 };
enum { BALANCED, TRAINING, PRODUCTION, EXPANSION, MINE, SETS };

#define COIN 0x499D4C63
#define SWORD 0xA8483903
#define SHIELD 0x1EEBCF03
#define BEER 0x58647DA3
#define GOLD 0x4F41C633
#define COAL 0x7068DCD3
#define IRON 0x8198BF23
#define ORE 0xEC5020BE
#define WOOD 0xCD6EC133
#define BOARDS 0xC5C945A3
#define STONE 0x55E952D3
#define FISH 0x4012E5A3
#define MEAT 0xAD0D6C63
#define BREAD 0x90AB8923
#define FLOUR 0xE70C72D3
#define GRAIN 0x17626A03
#define PIG 0xBB5D0683
#define WATER 0xA9676263
#define FOOD 0x65CD3AFE

static const struct { u32 good, user; u8 share[4]; } SHARE[] = {        // percent: balanced, training, production, expansion
    { FOOD, 0x6222A09E, { 30, 5, 40, 100 } }, { FOOD, 0x9B027DAE, { 70, 90, 100, 40 } }, { FOOD, 0x18282BD3, { 50, 50, 100, 30 } }, { FOOD, 0x154C1DAE, { 100, 100, 70, 20 } },     // mines: granite, coal, iron, gold
    { GRAIN, 0xF7E2ED93, { 50, 40, 80, 50 } }, { GRAIN, 0xA6C72EDE, { 30, 25, 60, 30 } }, { GRAIN, 0x1F0FCD1E, { 20, 5, 50, 60 } }, { GRAIN, 0xFBCA3A8E, { 30, 100, 30, 20 } },     // mill, pigs, donkeys, brewery
    { IRON, 0xB779AB83, { 80, 100, 50, 60 } }, { IRON, 0xFAADA31E, { 40, 5, 80, 40 } },                                                                                             // smithy, locksmith
    { COAL, 0xB779AB83, { 50, 80, 50, 50 } }, { COAL, 0x154551B3, { 50, 60, 100, 50 } }, { COAL, 0xBC203663, { 100, 100, 50, 50 } },                                                // smithy, smeltery, mint
    { BOARDS, 0x4A2CE4DE, { 100, 80, 80, 100 } }, { BOARDS, 0xFAADA31E, { 40, 5, 60, 10 } }, { BOARDS, 0x78F8184E, { 20, 5, 10, 5 } },                                              // building, locksmith, shipyard
    { WATER, 0x0AF7BB13, { 60, 50, 80, 50 } }, { WATER, 0xFBCA3A8E, { 30, 100, 30, 20 } }, { WATER, 0xA6C72EDE, { 20, 30, 60, 30 } }, { WATER, 0x1F0FCD1E, { 30, 5, 40, 60 } },      // bakery, brewery, pigs, donkeys
};
#define SHARE_N ((int)(sizeof(SHARE) / sizeof(SHARE[0])))
static const u32 FIRST[4][10] = {
    { 0 },
    { COIN, SWORD, SHIELD, BEER, GOLD, COAL, IRON, ORE },
    { FISH, BREAD, MEAT, COAL, ORE, IRON, BOARDS, GRAIN, WATER },
    { BOARDS, STONE, WOOD },
};
static const WCHAR* const NAME[2][SETS] = { { L"Balanced", L"Training", L"Production", L"Expansion", L"My settings" }, { L"Równowaga", L"Szkolenie", L"Produkcja", L"Ekspansja", L"Moje" } };
static const WCHAR* const ABOUT[2][SETS] = { {
    L"The game's own settings", L"Soldiers first: beer, weapons, coins, gold", L"Mines and workshops first: food, coal, iron, tools",
    L"Building sites first: boards, stone, granite", L"Back to what you had before the first click" }, {
    L"Domyślne ustawienia gry", L"Najpierw żołnierze: piwo, broń, monety, złoto", L"Najpierw warsztaty: pożywienie, węgiel, żelazo",
    L"Najpierw budowy: deski, kamień, pnie", L"Powrót do ustawień sprzed kliknięcia" } };
static const struct { u32 id; int col, row; } ICON[] = {
    { COIN, 5, 1 }, { SWORD, 8, 2 }, { SHIELD, 9, 2 }, { BEER, 0, 1 }, { GOLD, 2, 1 }, { COAL, 3, 1 }, { IRON, 4, 1 }, { ORE, 1, 1 }, { WOOD, 0, 0 }, { BOARDS, 1, 0 }, { STONE, 2, 0 },
    { FISH, 6, 0 }, { MEAT, 7, 0 }, { BREAD, 8, 0 }, { FLOUR, 5, 0 }, { GRAIN, 4, 0 }, { PIG, 3, 0 }, { WATER, 9, 0 } };

static const S2Host* g_host; static u8* g_world; static int g_have, g_mineN, g_active; static float g_mine[SHARE_N]; static u32 g_order[64]; static int g_mineOrder[64]; static int g_orderN; static int g_player = -1; static DWORD g_next; static int g_test;

static float* share(u8* pl, int i, int* at) {
    u8* s = SHARE_OF(pl, SHARE[i].good); int k = 0; if (!s) return NULL;
    for (u8* u = AT(s, 0x10, u8*); u && u < AT(s, 0x14, u8*); u += 20, k++) if (AT(u, 0x0C, u32) == SHARE[i].user) { *at = k; return &AT(u, 4, float); }
    return NULL;
}
static int g_place[64];
static int order(u8* pl, u32* out) {                    // the goods in the order in which carriers take them
    int n = 0, *place = g_place; u8* o = ORDER(pl);
    for (u8* e = AT(o, 0x0C, u8*); e && e < AT(o, 0x10, u8*) && n < 64; e += 12, n++) {
        int k = n, p = AT(e, 8, int); while (k > 0 && place[k - 1] > p) { place[k] = place[k - 1]; out[k] = out[k - 1]; k--; }
        place[k] = p; out[k] = AT(e, 4, u32);
    }
    return n;
}
static u8* player(void) { int p; return pnWorld(&p) ? LOCAL_PLAYER(AT(GAME(), GAME_PLAYERS, u8*)) : NULL; }
// Goods share places (all weapons, all food ...): a move takes everything on one place to another, and what lies between moves on
static int placeOf(u8* pl, const int* now, u32 good) {
    u8* o = ORDER(pl); int i = 0; for (u8* e = AT(o, 0x0C, u8*); e && e < AT(o, 0x10, u8*) && i < 64; e += 12, i++) if (AT(e, 4, u32) == good) return now[i];
    return -1;
}
static void moveTo(int* now, int n, int from, int to) {     // as the game's window does when goods are moved up
    if (from <= to) return;
    struct { u32 v, type, id, slot; int from, to; } c = { COMMAND(0x00662F74, CMD_ORDER), from, to }; NET_SEND(NET(), &c);
    for (int i = 0; i < n; i++) if (now[i] == from) now[i] = to; else if (now[i] >= to && now[i] < from) now[i]++;
}
static int raw(u8* pl, int i) { u8* o = ORDER(pl); return AT(AT(o, 0x0C, u8*), 12 * i + 8, int); }
static int places(u8* pl, int* now) { u8* o = ORDER(pl); int n = AT(o, 0x0C, u8*) ? (int)(AT(o, 0x10, u8*) - AT(o, 0x0C, u8*)) / 12 : 0; if (n > 64) n = 64; for (int i = 0; i < n; i++) now[i] = raw(pl, i); return n; }
static int fits(u8* pl, int set) {
    int at; for (int i = 0; i < SHARE_N; i++) { float* f = share(pl, i, &at); float d = f ? *f - (set == MINE ? g_mine[i] : SHARE[i].share[set] / 100.0f) : 0; if (d > 0.012f || d < -0.012f) return 0; }
    if (set == MINE) { for (int i = 0; i < g_mineN; i++) if (g_mineOrder[i] != raw(pl, i)) return 0; return 1; }
    int now[64], n = places(pl, now), k = 0; (void)n;
    for (int i = 0; i < 10 && FIRST[set][i]; i++) { int p = placeOf(pl, now, FIRST[set][i]); if (p > k) return 0; if (p == k) k++; }
    return 1;
}
static void use(int set) {
    u8* pl = player(); int at, n, now[64]; char t[100]; if (!pl || set >= SETS || (set == MINE && !g_have)) return;
    if (!g_have) { for (int i = 0; i < SHARE_N; i++) { float* f = share(pl, i, &at); g_mine[i] = f ? *f : 0; } g_mineN = places(pl, g_mineOrder); g_have = 1; }
    for (int i = 0; i < SHARE_N; i++) {
        float* f = share(pl, i, &at); float want = set == MINE ? g_mine[i] : SHARE[i].share[set] / 100.0f; if (!f) continue;
        struct { u32 v, type, id, slot, good; int user; float share; } c = { COMMAND(0x00662F90, CMD_SHARE), SHARE[i].good, at, want }; NET_SEND(NET(), &c);
    }
    n = places(pl, now);
    if (set == BALANCED) { struct { u32 v, type, id, slot; } c = { COMMAND(0x00660844, CMD_ORDER_RESET) }; NET_SEND(NET(), &c); }
    else if (set == MINE) { for (int to = 0; to < 64; to++) for (int i = 0; i < n && i < g_mineN; i++) if (g_mineOrder[i] == to) { moveTo(now, n, now[i], to); break; } }
    else for (int i = 0, k = 0; i < 10 && FIRST[set][i]; i++) { int p = placeOf(pl, now, FIRST[set][i]); if (p >= k) moveTo(now, n, p, k++); }
    wsprintfA(t, "%S", NAME[0][set]); g_host->log("presets", t); g_next = 0;
}

static u32 hash(void) { u32 h = 2166136261u ^ g_active ^ g_have << 8; for (int i = 0; i < g_orderN; i++) h = (h ^ g_order[i]) * 16777619u; return h; }
static int paint(void) {
    int pad = P(PAD), in = P(pn.baseW) - 2 * pad, y = P(HEAD + 8), rh = P(36);
    for (int s = 0; s < SETS; s++, y += rh) {
        int h = rh - P(3), on = g_active == s; if (s == MINE && !g_have) { pnRow(pad, y, in, h); pnText(pn.font, pad + P(10), y, in - P(20), h, C_DIM, DT_LEFT, TR(L"Your own settings are kept for the way back", L"Twoje ustawienia zostaną zapamiętane, można do nich wrócić")); continue; }
        pnRow(pad, y, in, h); pnButton(pad + P(4), y + P(3), P(112), h - P(6), NAME[LANG][s], A_SET, s, ABOUT[LANG][s]);
        pnText(on ? pn.bold : pn.font, pad + P(126), y, in - P(200), h, on ? C_TITLE : C_DIM, DT_LEFT | DT_END_ELLIPSIS, ABOUT[LANG][s]);
        if (on) pnText(pn.bold, pad + in - P(72), y, P(64), h, C_TITLE, DT_RIGHT, TR(L"in use", L"działa"));
    }
    y += P(4); pnText(pn.font, pad, y, P(116), P(30), C_DIM, DT_LEFT, TR(L"Carried first:", L"Najpierw niosą:"));
    for (int i = 0, n = 0; i < g_orderN && n < 11; i++) for (int k = 0; k < (int)(sizeof(ICON) / sizeof(ICON[0])); k++) if (ICON[k].id == g_order[i]) { pnGood(ICON[k].col, ICON[k].row, pad + P(116) + n++ * P(32), y + P(1), P(28), 255); break; }
    return HEAD + 8 + SETS * 36 + 4 + 30 + 16;
}
static void act(int a, int arg) { if (a == A_SET) use(arg); }
static void __cdecl frame(void) {
    u8* w = pnFrame(); if (w != g_world || g_player != pn.player) { g_world = w; g_player = pn.player; g_have = 0; g_active = -1; g_orderN = 0; g_next = 0; }
    if (!w || !AT(GAME(), 0x58, u8*) || (int)(GetTickCount() - g_next) < 0) return;
    g_next = GetTickCount() + 400; u8* pl = player(); if (!pl) return;
    g_orderN = order(pl, g_order); g_active = -1;
    for (int s = 0; s < SETS; s++) if ((s != MINE || g_have) && fits(pl, s)) { g_active = s; break; }
    if (g_test && AT(GAME(), GAME_SECONDS, float) > 1.0f) {     // for tests: these sets one after the other (321 = first 1, then 2, then 3)
        char t[300]; int at, n = wsprintfA(t, "in use %d; shares", g_active); for (int i = 0; i < SHARE_N; i++) { float* f = share(pl, i, &at); n += wsprintfA(t + n, " %d", f ? (int)(*f * 100 + 0.5f) : -1); }
        n += wsprintfA(t + n, "; %d goods at %d %d %d..%d, order", g_orderN, g_place[0], g_place[1], g_place[2], g_place[g_orderN - 1]); for (int i = 0; i < 9 && i < g_orderN; i++) n += wsprintfA(t + n, " %X", g_order[i]);
        g_host->log("presets", t); use(g_test % 10); g_test /= 10;
    }
}
__declspec(dllexport) int __cdecl S2ModInit(const S2Host* host) {
    g_host = host;
    langInit(host); if (host->apiVersion != S2_API_VERSION || !GetPrivateProfileIntW(L"Presets", L"Enabled", 1, host->ini)) return 0;
    for (int i = 0; i < (int)(sizeof(SIGS) / sizeof(SIGS[0])); i++)
        if (!host->sameBytes(SIGS[i].addr, SIGS[i].bytes, SIGS[i].len)) { char t[120]; wsprintfA(t, "game code differs: %s", SIGS[i].name); host->log("presets", t); return 0; }
    pn.title[0] = L"Priorities"; pn.title[1] = L"Priorytety"; pn.baseW = 580; pn.baseH = 260; pn.paint = paint; pn.hash = hash; pn.act = act;
    pnInit(host, "presets", L"Presets", L"NUM4", VK_NUMPAD4, 80, 140);
    pn.startOpen = GetPrivateProfileIntW(L"Presets", L"Open", 0, host->ini); g_test = GetPrivateProfileIntW(L"Presets", L"Test", 0, host->ini);
    host->onFrame(frame); host->log("presets", "ready");
    return 1;
}
