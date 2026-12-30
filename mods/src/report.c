// Mod: a report after the battle. The parchment at the end of a game gets one more button, "Battle report": a window with what
// everybody has built, won, lost and made, charts of the whole game, and the course of it. During the game it only counts and
// shows nothing, so nobody learns anything about the others before the end. It only reads: the other players of a network game
// do not need it. Counted from the moment the game or savegame starts.
// Licence: GPL-3.0-or-later
#include "panel.h"
#include "sigs_report.h"
S2_RUNTIME
#include "lang.h"
#include "donkeys.h"

#define PLAYERS     8
#define PLAYER_USED 0x164
#define PLAYER_COLOR 0x08
#define B_MADE      0x264
#define PLAYER_AT(i) (AT(GAME(), GAME_PLAYERS, u8*) + 4 + (i) * PLAYER_SIZE)
#define AI_AT(i)    (AT(AT(GAME(), 0x58, u8*), 0x10 + (i) * 4, u8*))
#define IN_STOCK(p, g) (((int (THISCALL*)(u8*, const u32*))0x004621E0)((p) + 0x114, &(u32){ (g) }))
#define STRENGTH(pl) (((int (__stdcall*)(u8*))0x00464B80)(pl))      // all soldiers, weighted by rank
#define SECONDS()   AT(GAME(), GAME_SECONDS, float)
#define T_HOME      0xF6E26CB3u
static const u32 RANK[5] = { 0x15E86843, 0xBA0E7F83, 0x466C6C23, 0x906014F3, 0x559DDEA3 };
static const WCHAR* const RANK_NAME[2][5] = { { L"Privates", L"Corporals", L"Sergeants", L"Officers", L"Generals" }, { L"Szeregowcy", L"Kaprale", L"Sierżanci", L"Oficerowie", L"Generałowie" } };
static const struct { const WCHAR* name[2]; int col, row; u32 type, type2; } MADE[] = {
    { { L"Wood", L"Pnie" }, 0, 0, 0x5A926FA3, 0 }, { { L"Boards", L"Deski" }, 1, 0, 0x918FF373, 0 }, { { L"Stone", L"Kamień" }, 2, 0, 0x043185F3, 0x6222A09E },
    { { L"Fish", L"Ryby" }, 6, 0, 0x3EF3BC43, 0 }, { { L"Grain", L"Zboże" }, 4, 0, 0x07F63873, 0 }, { { L"Bread", L"Chleb" }, 8, 0, 0x0AF7BB13, 0 }, { { L"Meat", L"Mięso" }, 7, 0, 0x5C5E9743, 0 }, { { L"Beer", L"Piwo" }, 0, 1, 0xFBCA3A8E, 0 },
    { { L"Coal", L"Węgiel" }, 3, 1, 0x9B027DAE, 0 }, { { L"Iron ore", L"Ruda żelaza" }, 1, 1, 0x18282BD3, 0 }, { { L"Gold", L"Złoto" }, 2, 1, 0x154C1DAE, 0 }, { { L"Iron", L"Żelazo" }, 4, 1, 0x154551B3, 0 },
    { { L"Coins", L"Monety" }, 5, 1, 0xBC203663, 0 }, { { L"Weapons", L"Broń" }, 8, 2, 0xB779AB83, 0 }, { { L"Tools", L"Narzędzia" }, 3, 3, 0xFAADA31E, 0 }, { { L"Donkeys", L"Osły" }, 5, 3, 0x1F0FCD1E, 0 },
};
#define KINDS ((int)(sizeof(MADE) / sizeof(MADE[0])))
enum { K_COINS = 12, K_WEAPONS = 13 };
enum { S_POWER, S_SOLDIERS, S_FORTS, S_BUILDINGS, S_LAND, SERIES };
static const WCHAR* const SERIES_NAME[2][SERIES] = { { L"Army strength", L"Soldiers", L"Military", L"Buildings", L"Land" }, { L"Siła armii", L"Żołnierze", L"Wojskowe", L"Budynki", L"Ziemia" } };
enum { A_PAGE = 10, A_SERIES, A_TURN, A_PLAY, A_JUMP };
enum { E_WON, E_HOME, E_BEATEN, E_COIN, E_WEAPON };     // what the course of the game tells
#define SAMPLES 480
#define MAX_SEEN 3000
#define MAX_EVENTS 600
#define LINES 16

static const S2Host* g_host; static u8* g_world; static int g_page, g_series, g_first, g_test, g_ended;
static float g_from = -1, g_nextArmy, g_nextLook, g_nextSample, g_step, g_firstAt, g_lastAt, g_endAt; static int g_samples;
static struct { int used, ai, now, sites, forts, built, won, lost, rank[5], all, most, power, peak, land, fallen, joined, beaten, made[KINDS]; } g_p[PLAYERS];
static struct { u32 id, type; int made, x, y; u8 player, done, there, fresh; } g_seen[MAX_SEEN]; static int g_seenN;
static struct { float at; u8 kind, who, other; u32 type; } g_event[MAX_EVENTS]; static int g_events;
static int g_hist[SAMPLES][PLAYERS][SERIES];
#define GRID 96                                         // the map in squares of one or more fields: whose land, + 16 with a military building
static u8 g_map[SAMPLES][GRID * GRID], g_ground[GRID * GRID]; static int g_gw, g_gh, g_shown, g_play; static DWORD g_playAt; static int g_playFrom;

static void event(float at, int kind, int who, int other, u32 type) {
    if (g_events == MAX_EVENTS) return;
    g_event[g_events].at = at; g_event[g_events].kind = (u8)kind; g_event[g_events].who = (u8)who; g_event[g_events].other = (u8)other; g_event[g_events++].type = type;
}
#define CALM 40                                         // looks a change has to last: twenty seconds
static int g_calm[PLAYERS][CALM], g_turn;
static void army(int last) {                                // twice a second: whoever stays missing has fallen (one who changes his place can be nowhere for some seconds)
    int rank[PLAYERS][5]; memset(rank, 0, sizeof(rank)); u8* people = AT(GAME(), 0x0C, u8*);
    for (u8** q = AT(people, 0x48, u8**); q != AT(people, 0x4C, u8**); q++) {
        u8* o = AT(*q, 0x2C, u8*); u32 t = AT(*q, 0x58, u32); if (!o) continue;
        for (int r = 0; r < 5; r++) if (t == RANK[r]) { int i = AT(o, PLAYER_INDEX, int); if (i >= 0 && i < PLAYERS) rank[i][r]++; }
    }
    for (int i = 0; i < PLAYERS; i++) {
        if (!g_p[i].used) continue;
        int all = 0, was = g_p[i].all, least, most; for (int r = 0; r < 5; r++) { rank[i][r] += IN_STOCK(PLAYER_AT(i), RANK[r]); g_p[i].rank[r] = rank[i][r]; all += rank[i][r]; }
        if (was < 0) for (int k = 0; k < CALM; k++) g_calm[i][k] = all;
        g_calm[i][g_turn % CALM] = all; least = most = all; for (int k = 0; k < CALM; k++) { if (g_calm[i][k] < least) least = g_calm[i][k]; if (g_calm[i][k] > most) most = g_calm[i][k]; }
        if (was >= 0 && !last) { if (least > was) all = least; else if (most < was) all = most; else continue; }
        if (was >= 0) { if (all < was) g_p[i].fallen += was - all; else g_p[i].joined += all - was; }
        g_p[i].all = all; if (all > g_p[i].most) g_p[i].most = all;
    }
    g_turn++;
}
static void look(u8* w, float now) {
    int first = !g_seenN;
    for (int i = 0; i < PLAYERS; i++) { g_p[i].used = AT(PLAYER_AT(i), PLAYER_USED, u8) != 0; g_p[i].ai |= AI_AT(i) && AT(AI_AT(i), 0x10, u8); g_p[i].now = g_p[i].sites = g_p[i].forts = 0; }
    for (int i = 0; i < g_seenN; i++) g_seen[i].there = g_seen[i].fresh = 0;
    for (u8** q = AT(w, 0x08, u8**); q != AT(w, 0x0C, u8**); q++) {
        u8 *o = AT(*q, B_PLAYER, u8*), *t = AT(*q, B_TYPE, u8*); u32 id = AT(*q, B_ID_LO, u32); if (!o || !t || !id) continue;
        int who = AT(o, PLAYER_INDEX, int), done = AT(*q, B_WORK_A, float) <= 0.0f && AT(*q, B_WORK_B, float) <= 0.0f, i = 0; u32 type = AT(t, TYPE_ID, u32); if (who < 0 || who >= PLAYERS) continue;
        if (done) g_p[who].now++; else g_p[who].sites++;
        while (i < g_seenN && g_seen[i].id != id) i++;
        if (i == g_seenN) { if (g_seenN == MAX_SEEN) continue; g_seen[i].id = id; g_seen[i].type = type; g_seen[i].player = (u8)who; g_seen[i].done = (u8)(first && done); g_seen[i].made = 0; g_seen[i].x = AT(*q, B_POS, int); g_seen[i].y = AT(*q, B_POS + 4, int); g_seen[i].fresh = !first; g_seenN++; }
        g_seen[i].there = 1;
        if (g_seen[i].player != who) { g_p[who].won++; g_p[g_seen[i].player].lost++; event(now, E_WON, who, g_seen[i].player, type); g_seen[i].player = (u8)who; }
        if (done && !g_seen[i].done) { g_seen[i].done = 1; g_p[who].built++; }
        int more = done ? AT(*q, B_MADE, int) - g_seen[i].made : 0; if (more <= 0 || more > 100000) continue;
        for (int k = 0; k < KINDS; k++) if (type == MADE[k].type || type == MADE[k].type2) {
            if (!g_p[who].made[k] && !first && (k == K_COINS || k == K_WEAPONS)) event(now, k == K_COINS ? E_COIN : E_WEAPON, who, who, 0);
            g_p[who].made[k] += more; g_seen[i].made += more;
        }
    }
    for (int i = 0; i < g_seenN; i++) if (g_seen[i].fresh) for (int k = 0; k < g_seenN; k++)      // a captured building is a new one for the game, on the same place
        if (!g_seen[k].there && g_seen[k].x == g_seen[i].x && g_seen[k].y == g_seen[i].y && g_seen[k].player != g_seen[i].player && g_seen[k].type == g_seen[i].type) {
            int a = g_seen[i].player, b = g_seen[k].player; g_p[a].won++; g_p[b].lost++; if (g_p[a].built > 0 && g_seen[i].done) g_p[a].built--; event(now, E_WON, a, b, g_seen[i].type);
        }
    if (g_test) for (int i = 0; i < g_seenN; i++) if (g_seen[i].type == 0xA7BBC573 || g_seen[i].type == 0x12E67603 || g_seen[i].type == 0x7D00B493 || g_seen[i].type == 0x8C137E93) if (!g_seen[i].there || g_seen[i].fresh) { char t[120]; wsprintfA(t, "%d s: %s %X of P%d at %d,%d done %d", (int)now, g_seen[i].fresh ? "new" : "gone", g_seen[i].id, g_seen[i].player, g_seen[i].x, g_seen[i].y, g_seen[i].done); g_host->log("report", t); }
    for (int i = 0; i < g_seenN; i++) if (!g_seen[i].there) { if (g_seen[i].type == T_HOME) event(now, E_HOME, g_seen[i].player, g_seen[i].player, 0); g_seen[i--] = g_seen[--g_seenN]; }
    for (u8** q = AT(w, WORLD_MIL_BEGIN, u8**); q != AT(w, WORLD_MIL_END, u8**); q++) { u8* o = AT(*q, B_PLAYER, u8*); int i = o ? AT(o, PLAYER_INDEX, int) : -1; if (i >= 0 && i < PLAYERS && AT(*q, B_WORK_A, float) <= 0.0f && AT(*q, B_WORK_B, float) <= 0.0f) g_p[i].forts++; }
    for (int i = 0; i < PLAYERS; i++) {
        if (!g_p[i].used) continue;
        g_p[i].power = STRENGTH(PLAYER_AT(i)); if (g_p[i].power > g_p[i].peak) g_p[i].peak = g_p[i].power;
        if (!g_p[i].beaten && !g_p[i].now && !first) { g_p[i].beaten = 1; event(now, E_BEATEN, i, i, 0); }
    }
}
static void drawMap(u8* w, u8* out) {                   // whose land it is now
    int mw = *(int*)0x006C0BF0, mh = *(int*)0x006C0BF4, big = mw > mh ? mw : mh, step = (big + GRID - 1) / GRID; u8* layers = AT(GAME(), 0x34, u8*); for (int i = 0; i < PLAYERS; i++) g_p[i].land = 0;
    memset(out, 0, GRID * GRID); if (!layers || step < 1 || mw < 1 || mh < 1) return;
    const int *owner = AT(AT(layers, 0x1C, u8*), 0x14, int*), *region = AT(AT(layers, 0x2C, u8*), 0x1C, int*); if (!owner || !region) return;
    g_gw = (mw + step - 1) / step; g_gh = (mh + step - 1) / step;
    for (int i = 0; i < mw * mh; i++) if (owner[i] >= 0 && owner[i] < PLAYERS) g_p[owner[i]].land++;
    for (int y = 0; y < g_gh; y++) for (int x = 0; x < g_gw; x++) {
        int fx = x * step + step / 2, fy = y * step + step / 2; if (fx >= mw) fx = mw - 1; if (fy >= mh) fy = mh - 1;
        int o = owner[fy * mw + fx]; out[y * GRID + x] = (u8)(o >= 0 && o < PLAYERS ? o + 1 : 0); g_ground[y * GRID + x] = region[fy * mw + fx] >= 0;
    }
    for (u8** q = AT(w, WORLD_MIL_BEGIN, u8**); q != AT(w, WORLD_MIL_END, u8**); q++) { int x = AT(*q, B_POS, int) / step, y = AT(*q, B_POS + 4, int) / step; if (x >= 0 && y >= 0 && x < g_gw && y < g_gh && AT(*q, B_WORK_A, float) <= 0.0f && AT(*q, B_WORK_B, float) <= 0.0f) out[y * GRID + x] |= 16; }
}
static void sample(float now) {                         // the whole game in at most 480 steps
    if (g_samples == SAMPLES) { for (int i = 0; i < SAMPLES / 2; i++) { memcpy(g_hist[i], g_hist[2 * i], sizeof(g_hist[0])); memcpy(g_map[i], g_map[2 * i], sizeof(g_map[0])); } g_samples = SAMPLES / 2; g_step *= 2; }
    drawMap(AT(GAME(), GAME_WORLD, u8*), g_map[g_samples]);
    for (int i = 0; i < PLAYERS; i++) { int* h = g_hist[g_samples][i]; h[S_POWER] = g_p[i].power; h[S_SOLDIERS] = g_p[i].all < 0 ? 0 : g_p[i].all; h[S_FORTS] = g_p[i].forts; h[S_BUILDINGS] = g_p[i].now; h[S_LAND] = g_p[i].land; }
    if (!g_samples) g_firstAt = now;
    g_samples++; g_lastAt = now; g_nextSample = now + g_step;
}

// ---- the window ----
static COLORREF colorOf(int i) {                        // the game's own colour, never too dark to read
    int c = AT(PLAYER_AT(i), PLAYER_COLOR, int); if (c < 0 || c > 15) return C_TEXT;
    const float* f = (const float*)(0x006C0468 + c * 16); int v[3], most = 0; for (int k = 0; k < 3; k++) { v[k] = (int)(f[k] * 255); if (v[k] < 0) v[k] = 0; if (v[k] > 255) v[k] = 255; }
    int light = (v[0] * 3 + v[1] * 6 + v[2]) / 10; if (light < 110) for (int k = 0; k < 3; k++) v[k] += (255 - v[k]) * (110 - light) / 255 + (110 - light) / 3;
    for (int k = 0; k < 3; k++) { if (v[k] > 255) v[k] = 255; if (v[k] > most) most = v[k]; }
    return most < 40 ? C_DIM : RGB(v[0], v[1], v[2]);
}
static void nameOf(int i, WCHAR* t) {
    int me = i == pn.player, ai = g_p[i].ai;
    wsprintfW(t, me ? TR(L"Player %d (you)", L"Gracz %d (Ty)") : ai ? TR(L"Player %d (AI)", L"Gracz %d (SI)") : TR(L"Player %d", L"Gracz %d"), i + 1);
}
static void clock(float s, WCHAR* t) { int n = (int)s; wsprintfW(t, L"%d:%02d:%02d", n / 3600, n / 60 % 60, n % 60); }
static void cell(int x, int y, int w, int v, COLORREF c) { WCHAR t[20]; wsprintfW(t, L"%d", v); pnText(pn.bold, x, y, w, P(26), c, DT_CENTER, t); }
static int people(int* who) { int n = 0; for (int i = 0; i < PLAYERS; i++) if (g_p[i].used) who[n++] = i; return n; }
static u32 hash(void) { return 2166136261u ^ g_page ^ g_series << 4 ^ g_first << 8 ^ g_samples << 18 ^ (g_page == 4 ? g_shown * 7919u + g_play : 0); }
static int summary(int x, int y, int in, const int* who, int n) {
    static const WCHAR* const HEAD_NAME[2][8] = { { L"Buildings", L"Built", L"Military", L"Captured", L"Lost", L"Soldiers", L"Fallen", L"Top strength" }, { L"Budynki", L"Postawił", L"Wojskowe", L"Zdobył", L"Stracił", L"Żołnierze", L"Polegli", L"Siła maks." } };
    int left = P(150), w = (in - left) / 8; WCHAR t[60];
    for (int k = 0; k < 8; k++) pnText(pn.small, x + left + k * w, y, w, P(20), C_DIM, DT_CENTER, HEAD_NAME[LANG][k]);
    y += P(22);
    for (int j = 0; j < n; j++, y += P(28)) {
        int i = who[j], v[8] = { g_p[i].now, g_p[i].built, g_p[i].forts, g_p[i].won, g_p[i].lost, g_p[i].all, g_p[i].fallen, g_p[i].peak }; pnRow(x, y, in, P(26)); nameOf(i, t); pnText(pn.bold, x + P(8), y, left, P(26), colorOf(i), DT_LEFT, t);
        for (int k = 0; k < 8; k++) { int best = 1; for (int m = 0; m < n; m++) { int o = who[m], u[8] = { g_p[o].now, g_p[o].built, g_p[o].forts, g_p[o].won, g_p[o].lost, g_p[o].all, g_p[o].fallen, g_p[o].peak }; if (u[k] > v[k]) best = 0; } cell(x + left + k * w, y, w, v[k], !v[k] ? C_DIM : best && k != 4 && k != 6 ? C_TITLE : C_TEXT); }
    }
    y += P(16); pnText(pn.bold, x, y, in, P(24), C_TITLE, DT_LEFT, TR(L"Army at the end", L"Armia na końcu gry")); y += P(26); w = (in - left) / 7;
    static const WCHAR* const MORE[2][2] = { { L"At most", L"Recruited" }, { L"Najwięcej", L"Zwerbowani" } };
    for (int k = 0; k < 7; k++) pnText(pn.small, x + left + k * w, y, w, P(20), C_DIM, DT_CENTER, k < 5 ? RANK_NAME[LANG][k] : MORE[LANG][k - 5]);
    y += P(22);
    for (int j = 0; j < n; j++, y += P(28)) {
        int i = who[j]; pnRow(x, y, in, P(26)); nameOf(i, t); pnText(pn.bold, x + P(8), y, left, P(26), colorOf(i), DT_LEFT, t);
        for (int k = 0; k < 7; k++) { int v = k < 5 ? g_p[i].rank[k] : k == 5 ? g_p[i].most : g_p[i].joined; cell(x + left + k * w, y, w, v, v ? C_TEXT : C_DIM); }
    }
    return y;
}
static int charts(int x, int y, int in, const int* who, int n) {
    WCHAR t[60]; HDC dc = pn.s.dc; int bw = P(120);
    for (int k = 0; k < SERIES; k++) { int bx = x + k * P(126); pnSlot(bx, y, bw, P(27), g_series == k); pnText(pn.font, bx, y, bw, P(26), g_series == k ? C_TITLE : C_DIM, DT_CENTER, SERIES_NAME[LANG][k]); pnHit(bx, y, bw, P(27), A_SERIES, k, NULL); }
    y += P(38); int h = P(300), x0 = x + P(46), w = in - P(50), most = 4, unit = 1;
    for (int s = 0; s < g_samples; s++) for (int j = 0; j < n; j++) if (g_hist[s][who[j]][g_series] > most) most = g_hist[s][who[j]][g_series];
    for (int m = 1; unit * 4 < most; m++) unit = m % 3 == 1 ? unit * 2 : m % 3 == 2 ? unit / 2 * 5 : unit * 2;      // 1, 2, 5, 10, 20, 50 ...
    GdiFlush(); ovFill(dc, x0, y, w, h, RGB(12, 26, 42));
    for (int i = 0; i <= 4; i++) { int v = y + h - 1 - i * (h - 1) / 4; ovFill(dc, x0, v, w, 1, i ? RGB(36, 60, 86) : C_LINE); wsprintfW(t, L"%d", i * unit); pnText(pn.small, x, v - P(9), P(40), P(18), C_DIM, DT_RIGHT, t); }
    if (g_samples > 1) for (int j = n - 1; j >= 0; j--) {
        static POINT pt[SAMPLES]; for (int s = 0; s < g_samples; s++) { pt[s].x = x0 + s * (w - 1) / (g_samples - 1); pt[s].y = y + h - 1 - g_hist[s][who[j]][g_series] * (h - 1) / (unit * 4); }
        HPEN p = CreatePen(PS_SOLID, P(2), colorOf(who[j])); HGDIOBJ o = SelectObject(dc, p); Polyline(dc, pt, g_samples); SelectObject(dc, o); DeleteObject(p);
    }
    y += h + P(2);
    for (int i = 0; i <= 4; i++) { clock(g_firstAt + (g_lastAt - g_firstAt) * i / 4, t); int c = x0 + i * w / 4; pnText(pn.small, i == 0 ? c : i == 4 ? c - P(80) : c - P(40), y, P(80), P(18), C_DIM, i == 0 ? DT_LEFT : i == 4 ? DT_RIGHT : DT_CENTER, t); }
    y += P(28); int cw = in / 4;
    for (int j = 0; j < n; j++) { int cx = x + j % 4 * cw, cy = y + j / 4 * P(24); ovFill(dc, cx, cy + P(10), P(18), P(4), colorOf(who[j])); nameOf(who[j], t); pnText(pn.bold, cx + P(26), cy, cw - P(28), P(24), C_TEXT, DT_LEFT, t); }
    return y + (n + 3) / 4 * P(24);
}
static int economy(int x, int y, int in, const int* who, int n) {
    int left = P(150), w = (in - left) / (n ? n : 1); WCHAR t[60];
    for (int j = 0; j < n; j++) { nameOf(who[j], t); pnText(n > 4 ? pn.small : pn.bold, x + left + j * w, y, w, P(24), colorOf(who[j]), DT_CENTER | DT_END_ELLIPSIS, t); }
    y += P(26);
    for (int k = 0; k < KINDS; k++, y += P(26)) {
        int best = 0; for (int j = 0; j < n; j++) if (g_p[who[j]].made[k] > best) best = g_p[who[j]].made[k];
        pnRow(x, y, in, P(24)); pnGood(MADE[k].col, MADE[k].row, x + P(3), y + P(1), P(22), 255); pnText(pn.bold, x + P(32), y, left, P(24), C_TEXT, DT_LEFT, MADE[k].name[LANG]);
        for (int j = 0; j < n; j++) { int v = g_p[who[j]].made[k]; cell(x + left + j * w, y - P(1), w, v, !v ? C_DIM : v == best ? C_TITLE : C_TEXT); }
    }
    return y;
}
static const WCHAR* fortName(u32 t) {
    switch (t) { case 0xA7BBC573: return TR(L"a barracks", L"koszary"); case 0x12E67603: return TR(L"a guard house", L"strażnicę"); case 0x7D00B493: return TR(L"a watchtower", L"wieżę strażniczą"); case 0x8C137E93: return TR(L"a stronghold", L"twierdzę"); case T_HOME: return TR(L"the headquarters", L"ratusz"); }
    return TR(L"a building", L"budynek");
}
static int course(int x, int y, int in) {
    WCHAR t[120], a[40];
    if (!g_events) { pnText(pn.font, x, y, in, P(30), C_DIM, DT_CENTER, TR(L"Nothing to tell", L"Nic się nie wydarzyło")); return y + P(30); }
    for (int k = g_first; k < g_first + LINES && k < g_events; k++, y += P(26)) {
        int who = g_event[k].who; pnRow(x, y, in, P(24)); clock(g_event[k].at, t); pnText(pn.font, x + P(8), y, P(70), P(24), C_DIM, DT_LEFT, t); nameOf(who, a); pnText(pn.bold, x + P(84), y, P(130), P(24), colorOf(who), DT_LEFT, a);
        switch (g_event[k].kind) {
        case E_WON: wsprintfW(t, TR(L"captured %s of player %d", L"zdobywa %s gracza %d"), fortName(g_event[k].type), g_event[k].other + 1); break;
        case E_HOME: lstrcpyW(t, TR(L"lost the headquarters", L"traci ratusz")); break;
        case E_BEATEN: lstrcpyW(t, TR(L"has no buildings left", L"nie ma już żadnych budynków")); break;
        case E_COIN: lstrcpyW(t, TR(L"minted the first coin", L"wybija pierwszą monetę")); break;
        default: lstrcpyW(t, TR(L"forged the first weapon", L"wykuwa pierwszą broń"));
        }
        pnText(pn.font, x + P(216), y, in - P(220), P(24), g_event[k].kind == E_COIN || g_event[k].kind == E_WEAPON ? C_DIM : C_TEXT, DT_LEFT | DT_END_ELLIPSIS, t);
    }
    if (g_events > LINES) {
        int last = g_first + LINES < g_events ? g_first + LINES : g_events; y += P(4); wsprintfW(t, TR(L"%d to %d of %d", L"%d do %d z %d"), g_first + 1, last, g_events);
        pnArrow(x + in / 2 - P(90), y, P(22), 0, g_first > 0, A_TURN, -1, NULL); pnText(pn.font, x + in / 2 - P(66), y, P(132), P(22), C_DIM, DT_CENTER, t); pnArrow(x + in / 2 + P(68), y, P(22), 1, last < g_events, A_TURN, 1, NULL); y += P(26);
    }
    return y;
}
static int replay(int x, int y, int in, const int* who, int n) {      // the land of everybody through the whole game, like a film
    int h = P(400), cell_ = g_gw && g_gh ? (in - P(190)) / g_gw : 0, right, at = g_shown < g_samples ? g_shown : g_samples - 1; WCHAR t[60]; if (g_gh && cell_ > h / g_gh) cell_ = h / g_gh;
    if (cell_ < 1 || at < 0) return y; 
    COLORREF c[PLAYERS]; for (int i = 0; i < PLAYERS; i++) c[i] = g_p[i].used ? colorOf(i) : 0;
    HDC dc = pn.s.dc; int mw = g_gw * cell_, mh = g_gh * cell_; ovFrame(dc, x, y, mw + 2, mh + 2, C_LINE); GdiFlush();
    for (int v = 0; v < g_gh; v++) for (int u = 0; u < g_gw; u++) {
        int m = g_map[at][v * GRID + u], o = (m & 15) - 1; COLORREF k = g_ground[v * GRID + u] ? RGB(74, 72, 52) : RGB(46, 47, 44);
        if (o >= 0) k = RGB((GetRValue(k) + 2 * GetRValue(c[o])) / 3, (GetGValue(k) + 2 * GetGValue(c[o])) / 3, (GetBValue(k) + 2 * GetBValue(c[o])) / 3);
        if (m & 16) k = RGB(255, 250, 230);
        DWORD q = (DWORD)GetRValue(k) << 16 | (DWORD)GetGValue(k) << 8 | GetBValue(k); for (int j = 0; j < cell_; j++) for (int i = 0; i < cell_; i++) pn.s.px[(y + 1 + v * cell_ + j) * pn.s.w + x + 1 + u * cell_ + i] = q;
    }
    right = x + mw + P(16); clock(g_samples > 1 ? g_firstAt + (g_lastAt - g_firstAt) * at / (g_samples - 1) : g_firstAt, t); pnText(pn.titleFont, right, y, in - mw - P(16), P(28), C_TITLE, DT_LEFT, t);
    pnButton(right, y + P(36), P(130), P(28), g_play ? TR(L"Pause", L"Zatrzymaj") : TR(L"Play", L"Odtwórz"), A_PLAY, 0, NULL);
    for (int j = 0; j < n; j++) {
        int v = y + P(80) + j * P(44), all = 0; for (int k = 0; k < n; k++) all += g_hist[at][who[k]][S_LAND]; ovFill(dc, right, v + P(6), P(12), P(12), colorOf(who[j])); nameOf(who[j], t); pnText(pn.bold, right + P(20), v, P(140), P(24), C_TEXT, DT_LEFT, t);
        wsprintfW(t, TR(L"%d%% of the land taken", L"%d%% zajętej ziemi"), all ? (100 * g_hist[at][who[j]][S_LAND] + all / 2) / all : 0); pnText(pn.small, right + P(20), v + P(20), P(150), P(18), C_DIM, DT_LEFT, t);
    }
    y += mh + P(10); int bar = in, done = g_samples > 1 ? bar * at / (g_samples - 1) : bar; ovFill(dc, x, y + P(6), bar, P(6), RGB(12, 26, 42)); ovFill(dc, x, y + P(6), done, P(6), C_GOLD); ovFill(dc, x + done - P(4), y + P(1), P(8), P(16), C_TITLE);
    for (int i = 0; i < 60; i++) pnHit(x + i * bar / 60, y - P(2), bar / 60 + 1, P(22), A_JUMP | ACT_REPEAT, i, NULL);
    return y + P(24);
}
static int paint(void) {
    static const WCHAR* const PAGE[2][5] = { { L"Summary", L"Charts", L"Goods made", L"Course", L"Map" }, { L"Ogólne", L"Wykresy", L"Towary", L"Przebieg", L"Mapa" } };
    int who[PLAYERS], n = people(who), pad = P(PAD), in = P(pn.baseW) - 2 * pad, y = P(HEAD + 8); WCHAR t[120], c[20], d[20];
    for (int p = 0; p < 5; p++) { int x = pad + p * P(110); pnSlot(x, y, P(104), P(28), g_page == p); pnText(pn.bold, x, y, P(104), P(27), g_page == p ? C_TITLE : C_DIM, DT_CENTER, PAGE[LANG][p]); pnHit(x, y, P(104), P(28), A_PAGE, p, NULL); }
    clock(g_endAt, c); wsprintfW(t, TR(L"Time: %s", L"Czas gry: %s"), c); pnText(pn.bold, pad + in - P(170), y, P(170), P(27), C_TEXT, DT_RIGHT, t); y += P(40);
    y = g_page == 0 ? summary(pad, y, in, who, n) : g_page == 1 ? charts(pad, y, in, who, n) : g_page == 2 ? economy(pad, y, in, who, n) : g_page == 3 ? course(pad, y, in) : replay(pad, y, in, who, n);
    if (g_from > 60.0f) { clock(g_from, d); wsprintfW(t, TR(L"Counted since the savegame was loaded, at %s", L"Liczone od wczytania zapisu, od %s"), d); pnText(pn.small, pad, y + P(6), in, P(18), C_DIM, DT_LEFT, t); y += P(24); }
    return (y * 100 + pn.scale - 1) / pn.scale + 14;
}
static void act(int a, int arg) {
    if (a == A_PAGE) { g_page = arg; g_play = 0; } if (a == A_SERIES) g_series = arg;
    if (a == A_JUMP) { g_shown = arg == 59 ? g_samples - 1 : arg * g_samples / 60; g_playFrom = g_shown; g_playAt = GetTickCount(); }
    if (a == A_PLAY) { g_play = !g_play; if (g_play && g_shown >= g_samples - 1) g_shown = 0; g_playFrom = g_shown; g_playAt = GetTickCount(); }
    if (a == A_TURN) { g_first += arg * LINES; if (g_first >= g_events) g_first -= LINES; if (g_first < 0) g_first = 0; }
}

// ---- the button on the parchment ----
static OvSurface g_pic; static Art g_stone; static int g_hover, g_held, g_btn, g_failed, g_scale, g_sw; static HFONT g_font;
#define S(v) ((v) * g_scale / 1080)                     // the parchment is a part of the screen: 1080 dots high
#define BW 180
#define BH 28
static void __cdecl button(IDirect3DDevice9* dev, int sw, int sh) {
    OvState st; POINT c; RECT rc; HWND wnd = pnWindow(); g_hover = 0; if (!pn.world || !g_endWas || g_failed || pn.open) return;
    if (!g_pic.px) { g_scale = sh; g_sw = sw; if (!ovInit(&g_pic, 512, 256) || S(BW) > 512 || 2 * S(BH) + 2 > 256) { g_failed = 1; return; } g_font = ovFontNamed(S(16), 1, pn.face); artLoad(g_host, &g_stone, "uielements0.dds"); }
    if (g_scale != sh || g_sw != sw) return;
    int w = S(BW), h = S(BH), x = (sw - w) / 2 + S(11), y = S(660);
    if (g_pic.dev != dev) {
        memset(g_pic.px, 0, 512 * 256 * 4);
        for (int i = 0; i < 2; i++) {
            int v = i * (h + 1); const WCHAR* t = TR(L"Battle report", L"Raport z bitwy");
            if (g_stone.px) artSlice(&g_pic, &g_stone, i ? 8 : 9, i ? 264 : 185, i ? 206 : 204, i ? 25 : 23, 10, 6, 10, 6, 0, v, w, h, 100, 255, 0); else { ovFill(g_pic.dc, 0, v, w, h, i ? RGB(180, 90, 20) : RGB(84, 26, 20)); ovFrame(g_pic.dc, 0, v, w, h, C_GOLD); }
            ovText(g_pic.dc, g_font, 1, v + 1, w, h - 1, RGB(4, 8, 14), DT_CENTER, t); ovText(g_pic.dc, g_font, 0, v, w, h - 1, i ? RGB(255, 255, 255) : C_TITLE, DT_CENTER, t);
            GdiFlush(); for (int j = v; j < v + h; j++) for (int k = 0; k < w; k++) g_pic.px[j * 512 + k] |= 0xFF000000;
        }
        if (!ovUpload(&g_pic, dev, 256)) { g_failed = 1; return; }
    }
    if (wnd && GetCursorPos(&c) && ScreenToClient(wnd, &c) && GetClientRect(wnd, &rc) && rc.right > 0 && rc.bottom > 0) { int mx = c.x * sw / rc.right, my = c.y * sh / rc.bottom; g_hover = mx >= x && my >= y && mx < x + w && my < y + h; }
    if (!ovBegin(dev, &st)) return;
    ovQuad(dev, &g_pic, (float)x, (float)y, (float)w, (float)h, 0, g_hover * (h + 1), w, h, 0xFFFFFFFF); ovEnd(dev, &st);
}
static int __cdecl buttonMouse(void) { return g_hover || g_held; }

static void film(void) {                                // the whole game in half a minute
    if (!g_play || !pn.open) return;
    g_shown = g_playFrom + (int)((GetTickCount() - g_playAt) * (g_samples > 1 ? g_samples - 1 : 0) / 30000); if (g_shown >= g_samples - 1) { g_shown = g_samples - 1; g_play = 0; }
}
static void open_(void) {
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN); if (g_sw) { sw = g_sw; sh = g_scale; }
    int s = pn.scale ? pn.scale : sh >= 2000 ? 175 : sh >= 1400 ? 135 : 100;
    g_first = 0; pn.x = (sw - pn.baseW * s / 100) / 2; pn.y = sh / 8; pn.open = 1; pn.hover = 0; pn.last = 0;
}
static void tell(float now) {                           // for tests
    for (int i = 0; i < PLAYERS; i++) if (g_p[i].used) { char t[400]; int k = wsprintfA(t, "%d s P%d: color %d, buildings %d, sites %d, built %d, forts %d, won %d, lost %d, soldiers %d, most %d, fallen %d, joined %d, power %d, peak %d; made", (int)now, i, AT(PLAYER_AT(i), PLAYER_COLOR, int), g_p[i].now, g_p[i].sites, g_p[i].built, g_p[i].forts, g_p[i].won, g_p[i].lost, g_p[i].all, g_p[i].most, g_p[i].fallen, g_p[i].joined, g_p[i].power, g_p[i].peak); for (int m = 0; m < KINDS; m++) k += wsprintfA(t + k, " %d", g_p[i].made[m]); g_host->log("report", t); }
}
static void __cdecl frame(void) {
    u8* w = pnFrame(); int down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0, click = down && !g_btn; g_btn = down; if (!down) g_held = 0;
    if (w != g_world) { g_world = w; g_seenN = g_samples = g_events = g_ended = g_first = g_page = g_series = g_play = 0; g_from = -1; g_nextArmy = g_nextLook = g_nextSample = 0; g_step = 10.0f; memset(g_p, 0, sizeof(g_p)); for (int i = 0; i < PLAYERS; i++) g_p[i].all = -1; pn.open = 0; }
    if (!w || !AT(GAME(), 0x58, u8*)) return;
    float now = SECONDS(); if (now < 1.0f) return;
    if (g_endWas && !g_ended) { g_ended = 1; look(w, now); army(1); sample(now); g_endAt = now; g_shown = g_samples - 1; if (g_test) { tell(now); char t[60]; wsprintfA(t, "the end, %d events, %d samples", g_events, g_samples); g_host->log("report", t); } }
    if (!g_ended) pn.open = 0;                          // before the end it would tell too much about the others
    else {
        if (click && g_hover) { g_held = 1; open_(); }
        if (g_test > 1) { static int since; if (!since) since = GetTickCount(); if (!pn.open && GetTickCount() - since > 1500) open_(); int p = (GetTickCount() - since) / 2600 % 5; if (g_test < 7) g_page = g_test - 2; else if (g_page != p) { act(A_PAGE, p); if (p == 4) act(A_PLAY, 0); } }
        film(); return;                                 // what comes after the end is no longer counted
    }
    if (g_from < 0) g_from = now;
    if (now >= g_nextLook) { g_nextLook = now + 1.0f; look(w, now); }
    if (now >= g_nextArmy && now - g_from > 20.0f) {     // the first seconds fill the headquarters
        g_nextArmy = now + 0.5f; army(0); }
    if (now >= g_nextSample && now - g_from > 20.0f) sample(now);
    if (g_test) { static int last; int m = (int)now / 300; if (m != last) { last = m; tell(now); } }
}
__declspec(dllexport) int __cdecl S2ModInit(const S2Host* host) {
    g_host = host; langInit(host); if (host->apiVersion != S2_API_VERSION || !GetPrivateProfileIntW(L"Report", L"Enabled", 1, host->ini)) return 0;
    for (int i = 0; i < (int)(sizeof(SIGS) / sizeof(SIGS[0])); i++)
        if (!host->sameBytes(SIGS[i].addr, SIGS[i].bytes, SIGS[i].len)) { char t[120]; wsprintfA(t, "game code differs: %s", SIGS[i].name); host->log("report", t); return 0; }
    pn.title[0] = L"Battle report"; pn.title[1] = L"Raport z bitwy"; pn.baseW = 760; pn.baseH = 640; pn.paint = paint; pn.hash = hash; pn.act = act;
    host->onDraw(button); pnInit(host, "report", L"Report", L"", 0, 580, 140); g_test = GetPrivateProfileIntW(L"Report", L"Log", 0, host->ini);
    donkeysInit(host); host->onMouse(buttonMouse); host->onFrame(frame); host->log("report", "ready");
    return 1;
}
