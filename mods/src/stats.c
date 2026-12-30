// Mod: what the game knows about your economy and army but does not show. Production: how much every kind of building
// made in the last ten minutes and in the whole game, and how much of its time it works. Army: your soldiers by rank,
// their strength over time, military buildings won and lost. Building: how long your sites take, and which one waits
// longest. Only your own people; it only reads. Counted from the moment the game or savegame starts.
// Licence: GPL-3.0-or-later
#include "panel.h"
#include "sigs_stats.h"
S2_RUNTIME
#include "lang.h"

#include "donkeys.h"
#include "hasall.h"        // HAS_ALL: somebody works there, it is not stopped and has its goods
#define IN_STOCK(p, g) (((int (THISCALL*)(u8*, const u32*))0x004621E0)((p) + 0x114, &(u32){ (g) }))
#define STRENGTH(pl) (((int (__stdcall*)(u8*))0x00464B80)(pl))      // all soldiers, weighted by rank
#define B_WORKER  0xB8
#define B_RUNNING 0x260
#define B_MADE    0x264
static const struct { u32 id; const WCHAR* name[2]; int col, row; } KIND[] = {
    { 0x5A926FA3, { L"Woodcutters", L"Chaty drwali" }, 0, 0 }, { 0x918FF373, { L"Sawmills", L"Tartaki" }, 1, 0 }, { 0x043185F3, { L"Quarries", L"Kamieniołomy" }, 2, 0 }, { 0x3EF3BC43, { L"Fishers", L"Chaty rybaków" }, 6, 0 }, { 0x3C10E223, { L"Hunters", L"Chaty myśliwych" }, 7, 0 }, { 0xC2C7C303, { L"Wells", L"Studnie" }, 9, 0 }, { 0x07F63873, { L"Farms", L"Farmy" }, 4, 0 },
    { 0xF7E2ED93, { L"Mills", L"Młyny" }, 5, 0 }, { 0x0AF7BB13, { L"Bakeries", L"Piekarnie" }, 8, 0 }, { 0xA6C72EDE, { L"Pig farms", L"Hodowle świń" }, 3, 0 }, { 0x5C5E9743, { L"Slaughterhouses", L"Rzeźnie" }, 7, 0 }, { 0xFBCA3A8E, { L"Breweries", L"Browary" }, 0, 1 }, { 0x1F0FCD1E, { L"Donkey farms", L"Hodowle osłów" }, 5, 3 },
    { 0x9B027DAE, { L"Coal mines", L"Kopalnie węgla" }, 3, 1 }, { 0x18282BD3, { L"Iron mines", L"Kopalnie żelaza" }, 1, 1 }, { 0x154C1DAE, { L"Gold mines", L"Kopalnie złota" }, 2, 1 }, { 0x6222A09E, { L"Granite mines", L"Kopalnie kamienia" }, 2, 0 }, { 0x154551B3, { L"Smelteries", L"Huty" }, 4, 1 }, { 0xB779AB83, { L"Smithies", L"Kuźnie" }, 8, 2 }, { 0xBC203663, { L"Mints", L"Mennice" }, 5, 1 }, { 0xFAADA31E, { L"Locksmiths", L"Odlewnie" }, 3, 3 } };
#define KINDS ((int)(sizeof(KIND) / sizeof(KIND[0])))
static const u32 RANK[5] = { 0x15E86843, 0xBA0E7F83, 0x466C6C23, 0x906014F3, 0x559DDEA3 };
static const WCHAR* const RANK_NAME[2][5] = { { L"Privates", L"Corporals", L"Sergeants", L"Officers", L"Generals" }, { L"Szeregowcy", L"Kaprale", L"Sierżanci", L"Oficerowie", L"Generałowie" } };
enum { A_PAGE = 10, A_GO };
#define BACK 61                                         // samples of ten seconds: ten minutes
#define SAMPLES 720
#define MAX_SEEN 3000
static const S2Host* g_host; static u8* g_world; static int g_player = -1, g_page, g_test; static float g_next, g_step, g_long, g_from;
static int g_n[KINDS], g_sum[KINDS], g_total[KINDS]; static float g_busy[KINDS]; static int g_ring[BACK][KINDS], g_army[BACK][5], g_ringN;
static int g_rank[5], g_homes, g_power, g_forts, g_won, g_lost, g_sites, g_built, g_builtAt[BACK], g_ago, g_unknown; static float g_ringT[BACK]; static float g_time, g_oldest; static u32 g_oldestId[2];
static int g_hist[SAMPLES], g_histN; static float g_first, g_last;
static struct { u32 id; float since; int x, y; u32 type; u8 player, done, there, fresh; } g_seen[MAX_SEEN]; static int g_seenN;

static int unfinished(const u8* b) { return AT(b, B_WORK_A, float) > 0.0f || AT(b, B_WORK_B, float) > 0.0f; }
static void look(u8* w, u8* pl, float now) {
    int me = AT(pl, PLAYER_INDEX, int), n[KINDS] = { 0 }, sum[KINDS] = { 0 }, busy[KINDS] = { 0 }, first = !g_seenN; g_forts = g_sites = 0; g_oldest = 0; g_oldestId[0] = 0;
    memset(g_rank, 0, sizeof(g_rank)); for (int i = 0; i < g_seenN; i++) g_seen[i].there = g_seen[i].fresh = 0;
    for (u8** q = AT(w, 0x08, u8**); q != AT(w, 0x0C, u8**); q++) {
        u8* o = AT(*q, B_PLAYER, u8*); u8* t = AT(*q, B_TYPE, u8*); u32 id = AT(*q, B_ID_LO, u32); if (!o || !t || !id) continue;
        int who = AT(o, PLAYER_INDEX, int), done = !unfinished(*q), i = 0; while (i < g_seenN && g_seen[i].id != id) i++;
        if (i == g_seenN && g_seenN < MAX_SEEN) { g_seen[g_seenN].id = id; g_seen[g_seenN].since = first ? -1.0f : now; g_seen[g_seenN].player = (u8)who; g_seen[g_seenN].done = (u8)done; g_seen[g_seenN].fresh = !first; g_seen[g_seenN].x = AT(*q, B_POS, int); g_seen[g_seenN].y = AT(*q, B_POS + 4, int); g_seen[g_seenN].type = AT(t, TYPE_ID, u32); g_seenN++; }
        if (i < g_seenN) {
            g_seen[i].there = 1;
            if (g_seen[i].player != who) { if (who == me) g_won++; else if (g_seen[i].player == me) g_lost++; g_seen[i].player = (u8)who; }
            if (done && !g_seen[i].done) { g_seen[i].done = 1; if (who == me) { g_built++; if (g_seen[i].since >= 0) g_time += now - g_seen[i].since; else g_unknown++; } }
            if (who == me && !done) { float age = now - (g_seen[i].since >= 0 ? g_seen[i].since : g_from); g_sites++; if (age >= g_oldest) { g_oldest = age; g_oldestId[0] = id; g_oldestId[1] = AT(*q, B_ID_HI, u32); } }
        }
        if (who != me || !done) continue;
        for (int k = 0; k < KINDS; k++) if (KIND[k].id == AT(t, TYPE_ID, u32)) { n[k]++; sum[k] += AT(*q, B_MADE, int); busy[k] += AT(*q, B_WORKER, u32) && AT(*q, B_RUNNING, u8) && HAS_ALL(*q); }
    }
    for (int i = 0; i < g_seenN; i++) if (g_seen[i].fresh) for (int k = 0; k < g_seenN; k++)      // a captured building is a new one for the game, on the same place
        if (!g_seen[k].there && g_seen[k].x == g_seen[i].x && g_seen[k].y == g_seen[i].y && g_seen[k].player != g_seen[i].player && g_seen[k].type == g_seen[i].type) { if (g_seen[i].player == me) g_won++; else if (g_seen[k].player == me) g_lost++; }
    for (int i = 0; i < g_seenN; i++) if (!g_seen[i].there) g_seen[i--] = g_seen[--g_seenN];
    for (u8** q = AT(w, WORLD_MIL_BEGIN, u8**); q != AT(w, WORLD_MIL_END, u8**); q++) if (AT(*q, B_PLAYER, u8*) == pl && !unfinished(*q)) g_forts++;
    u8* people = AT(GAME(), 0x0C, u8*);                     // the soldiers in the buildings and on their way
    for (u8** q = AT(people, 0x48, u8**); q != AT(people, 0x4C, u8**); q++) if (AT(*q, 0x2C, u8*) == pl) for (int r = 0; r < 5; r++) g_rank[r] += AT(*q, 0x58, u32) == RANK[r];
    g_homes = 0; for (int r = 0; r < 5; r++) { int h = IN_STOCK(pl, RANK[r]); g_homes += h; g_rank[r] += h; }
    g_power = STRENGTH(pl);
    for (int k = 0; k < KINDS; k++) {
        if (n[k] >= g_n[k] && sum[k] > g_sum[k] && !first) g_total[k] += sum[k] - g_sum[k];      // with one pulled down its number is gone, not its goods
        else if (first) g_total[k] = sum[k];
        float share = n[k] ? 100.0f * busy[k] / n[k] : 0; g_busy[k] = g_n[k] ? g_busy[k] + (share - g_busy[k]) * 0.05f : share; g_n[k] = n[k]; g_sum[k] = sum[k];
    }
}
static void sample(float now) {
    memcpy(g_ring[g_ringN % BACK], g_total, sizeof(g_total)); memcpy(g_army[g_ringN % BACK], g_rank, sizeof(g_rank)); g_builtAt[g_ringN % BACK] = g_built; g_ringT[g_ringN % BACK] = now; g_ringN++;
    if (now < g_long) return;
    if (g_histN == SAMPLES) { for (int i = 0; i < SAMPLES / 2; i++) g_hist[i] = g_hist[2 * i + 1]; g_histN = SAMPLES / 2; g_step *= 2; }
    if (!g_histN) g_first = now;
    g_last = now; g_hist[g_histN++] = g_power; g_long = now + g_step;
}
static int then(void) {                                 // the oldest sample of the last ten minutes
    int last = (g_ringN + BACK - 1) % BACK, best = last; for (int i = 0; i < BACK && i < g_ringN; i++) if (g_ringT[last] - g_ringT[i] <= 605.0f && g_ringT[i] < g_ringT[best]) best = i;
    g_ago = (int)((g_ringT[last] - g_ringT[best]) / 60 + 0.5f); return best;
}
static u32 hash(void) { u32 h = 2166136261u ^ g_page ^ g_ringN << 3 ^ g_sites << 20; for (int k = 0; k < KINDS; k++) h = ((h ^ g_total[k]) * 16777619u ^ (u32)g_busy[k]) * 16777619u; return h; }
static void line(int x, int y, int w, const WCHAR* name, const WCHAR* v, COLORREF c) { pnRow(x, y, w, P(26)); pnText(pn.font, x + P(8), y, w * 2 / 3, P(26), C_TEXT, DT_LEFT, name); pnText(pn.bold, x + w / 3, y, w * 2 / 3 - P(8), P(26), c, DT_RIGHT, v); }
static int paint(void) {
    int pad = P(PAD), in = P(pn.baseW) - 2 * pad, y = P(HEAD + 8), old = g_ringN ? then() : 0, mins = g_ago; WCHAR t[120]; HDC dc = pn.s.dc; static const WCHAR* const PAGE[2][3] = { { L"Production", L"Army", L"Building" }, { L"Produkcja", L"Wojsko", L"Budowa" } };
    for (int p = 0; p < 3; p++) { int x = pad + p * P(124); pnSlot(x, y, P(118), P(28), g_page == p); pnText(pn.bold, x, y, P(118), P(27), g_page == p ? C_TITLE : C_DIM, DT_CENTER, PAGE[LANG][p]); pnHit(x, y, P(118), P(28), A_PAGE, p, NULL); }
    y += P(36); if (mins < 1) mins = 1;
    if (g_page == 0) {
        int c[4] = { in * 45 / 100, in * 62 / 100, in * 80 / 100, in }, shown = 0, wd = P(90); WCHAR h[30]; wsprintfW(h, TR(L"last %d min", L"ost. %d min"), mins); const WCHAR* head[4] = { TR(L"number", L"liczba"), h, TR(L"in all", L"razem"), TR(L"at work", L"praca") };
        for (int i = 0; i < 4; i++) pnText(pn.small, pad + c[i] - wd - P(6), y, wd, P(18), C_DIM, DT_RIGHT, head[i]);
        y += P(20);
        for (int k = 0; k < KINDS; k++) {
            if (!g_n[k] && !g_total[k]) continue;
            int ago = g_ringN ? g_ring[old][k] : 0; pnRow(pad, y, in, P(24)); pnGood(KIND[k].col, KIND[k].row, pad + P(3), y + P(1), P(22), 255); pnText(pn.bold, pad + P(32), y, P(140), P(24), C_TEXT, DT_LEFT, KIND[k].name[LANG]);
            wsprintfW(t, L"%d", g_n[k]); pnText(pn.font, pad + c[0] - wd - P(6), y, wd, P(24), C_DIM, DT_RIGHT, t); wsprintfW(t, L"%d", g_total[k] - ago); pnText(pn.bold, pad + c[1] - wd - P(6), y, wd, P(24), C_TITLE, DT_RIGHT, t);
            wsprintfW(t, L"%d", g_total[k]); pnText(pn.font, pad + c[2] - wd - P(6), y, wd, P(24), C_TEXT, DT_RIGHT, t); int b = (int)(g_busy[k] + 0.5f); if (!g_n[k] || k == 4) lstrcpyW(t, L"\u2013");      /* hunters: the game does not tell */ else wsprintfW(t, L"%d%%", b);
            pnText(pn.bold, pad + c[3] - wd - P(6), y, wd, P(24), !g_n[k] ? C_DIM : b < 40 ? C_WARN : b >= 75 ? RGB(150, 235, 150) : C_TEXT, DT_RIGHT, t); y += P(26); shown++;
        }
        if (!shown) { pnText(pn.font, pad, y, in, P(30), C_DIM, DT_CENTER, TR(L"No workshops yet", L"Nie masz jeszcze warsztatów")); y += P(30); }
    } else if (g_page == 1) {
        int all = 0, before = 0;
        for (int r = 4; r >= 0; r--, y += P(28)) { int was = g_ringN ? g_army[old][r] : 0, d = g_rank[r] - was; all += g_rank[r]; before += was; wsprintfW(t, d ? L"%d   (%s%d)" : L"%d", g_rank[r], d > 0 ? L"+" : L"", d); line(pad, y, in, RANK_NAME[LANG][r], t, d < 0 ? C_WARN : d > 0 ? RGB(150, 235, 150) : C_TEXT); }
        wsprintfW(t, TR(L"%d, %d of them in warehouses   (%s%d)", L"%d, w tym %d w spichlerzach   (%s%d)"), all, g_homes, all - before > 0 ? L"+" : L"", all - before); line(pad, y, in, TR(L"All soldiers", L"Wszyscy żołnierze"), t, C_TITLE); y += P(28);
        wsprintfW(t, TR(L"%d now, %d won, %d lost", L"teraz %d, zdobyte %d, stracone %d"), g_forts, g_won, g_lost); line(pad, y, in, TR(L"Military buildings", L"Budynki wojskowe"), t, C_TEXT); y += P(34);
        int h = P(120), x0 = pad + P(44), w = in - P(48), most = 4; for (int i = 0; i < g_histN; i++) if (g_hist[i] > most) most = g_hist[i];
        int unit = 1; while (unit * 4 < most) unit *= 2;
        wsprintfW(t, TR(L"Strength: %d", L"Siła: %d"), g_power); pnText(pn.bold, pad, y, in / 2, P(22), C_TITLE, DT_LEFT, t); wsprintfW(t, TR(L"in brackets: the last %d min", L"w nawiasach: ostatnie %d min"), mins); pnText(pn.small, pad + in / 2, y, in / 2, P(22), C_DIM, DT_RIGHT, t); y += P(26); GdiFlush(); ovFill(dc, x0, y, w, h, RGB(8, 22, 38));
        for (int i = 0; i <= 4; i++) { int v = y + h - 1 - i * (h - 1) / 4; ovFill(dc, x0, v, w, 1, i ? RGB(36, 60, 86) : C_LINE); wsprintfW(t, L"%d", i * unit); pnText(pn.small, pad, v - P(9), P(38), P(18), C_DIM, DT_RIGHT, t); }
        if (g_histN > 1) { static POINT pt[SAMPLES]; for (int i = 0; i < g_histN; i++) { pt[i].x = x0 + i * (w - 1) / (g_histN - 1); pt[i].y = y + h - 1 - g_hist[i] * (h - 1) / (unit * 4); } HPEN p = CreatePen(PS_SOLID, P(2), RGB(232, 150, 96)); HGDIOBJ o = SelectObject(dc, p); Polyline(dc, pt, g_histN); SelectObject(dc, o); DeleteObject(p); }
        y += h; wsprintfW(t, TR(L"%d min ago", L"%d min temu"), (int)((g_last - g_first) / 60)); pnText(pn.small, x0, y, w / 2, P(18), C_DIM, DT_LEFT, t); pnText(pn.small, x0 + w / 2, y, w / 2, P(18), C_DIM, DT_RIGHT, TR(L"now", L"teraz")); y += P(20);
    } else {
        int known = g_built - g_unknown, mean = known ? (int)(g_time / known) : 0; wsprintfW(t, L"%d", g_sites); line(pad, y, in, TR(L"Sites now", L"Place budowy teraz"), t, C_TITLE); y += P(28);
        wsprintfW(t, L"%d", g_built - (g_ringN ? g_builtAt[old] : 0)); WCHAR h[40]; wsprintfW(h, TR(L"Finished in the last %d min", L"Ukończone, ostatnie %d min"), mins); line(pad, y, in, h, t, C_TEXT); y += P(28); wsprintfW(t, L"%d", g_built); line(pad, y, in, TR(L"Finished in all", L"Ukończone razem"), t, C_TEXT); y += P(28);
        if (known) wsprintfW(t, L"%d:%02d min", mean / 60, mean % 60); else lstrcpyW(t, L"\u2013"); line(pad, y, in, TR(L"A building takes, on average", L"Średni czas budowy"), t, C_TEXT); y += P(28);
        if (g_sites) { wsprintfW(t, L"%d:%02d min", (int)g_oldest / 60, (int)g_oldest % 60); line(pad, y, in - P(76), TR(L"The site that waits longest", L"Najdłużej czekająca budowa"), t, g_oldest > 600 ? C_WARN : C_TEXT); pnButton(pad + in - P(70), y, P(70), P(26), TR(L"Show", L"Pokaż"), A_GO, 0, NULL); y += P(28); }
    }
    return (y * 100 + pn.scale - 1) / pn.scale + 16;
}
static void show(u8* b) {                               // as the game's own key "next military building": camera there, window open
    u8* gui = ((u8* (*)(void))0x0047C4E0)(); u8* screen = gui ? AT(gui, GUI_SCREEN, u8*) : NULL; u8* view = AT(GAME(), GAME_VIEW, u8*); int* pos = &AT(b, B_POS, int); if (!screen || !view) return;
    ((void (THISCALL*)(u8*))0x005A4E20)(view); ((void (THISCALL*)(u8*, u8*))0x005A4F60)(view, b); ((void (THISCALL*)(u8*))0x0047A760)(gui); ((void (THISCALL*)(u8*))0x00615E30)(screen + SCREEN_CAMERA);
    ((void (THISCALL*)(u8*, int*))0x006182F0)(screen + SCREEN_CAMERA, pos); ((void (THISCALL*)(u8*, int*))0x00614710)(screen + SCREEN_SELECT, pos); ((void (THISCALL*)(u8*, int, u8*))0x0047ACD0)(gui, 0x17, screen);
}
static void act(int a, int arg) { if (a == A_PAGE) g_page = arg; if (a == A_GO && g_oldestId[0] && g_world) { UniqueId id = { 0, 0, g_oldestId[0], g_oldestId[1] }; u8* b = FIND_BUILDING(g_world, &id); if (b) show(b); } }
static void __cdecl frame(void) {
    u8* w = pnFrame(); if (w != g_world || g_player != pn.player) {
        g_world = w; g_player = pn.player; g_next = g_long = 0; g_step = 10.0f; g_seenN = g_ringN = g_histN = g_won = g_lost = g_built = g_unknown = 0; g_time = 0; g_from = -1; memset(g_n, 0, sizeof(g_n)); memset(g_sum, 0, sizeof(g_sum)); memset(g_total, 0, sizeof(g_total)); memset(g_busy, 0, sizeof(g_busy)); }
    if (!w || !AT(GAME(), 0x58, u8*)) return;
    float now = AT(GAME(), GAME_SECONDS, float); if (now < 1.0f) return;
    if (g_test > 1) g_page = GetTickCount() / 1000 % 3;                                      // for tests: all pages in turn
    if (now < g_next && g_next - now < 20.0f) return;
    if (g_from < 0) g_from = now;
    static float at; g_next = now + 2.0f; look(w, LOCAL_PLAYER(AT(GAME(), GAME_PLAYERS, u8*)), now); if (g_ringN == 0 || now >= at || now < at - 20.0f) { at = now + 10.0f; sample(now); }
    if (g_test) { static int last; int m = (int)now / 600; if (m != last) { last = m; char t[600]; int k = wsprintfA(t, "%d min: power %d, ranks %d/%d/%d/%d/%d home %d, forts %d won %d lost %d, sites %d built %d; made", m * 10, g_power, g_rank[0], g_rank[1], g_rank[2], g_rank[3], g_rank[4], g_homes, g_forts, g_won, g_lost, g_sites, g_built); for (int i = 0; i < KINDS; i++) if (g_n[i]) k += wsprintfA(t + k, " %S %d:%d:%d%%", KIND[i].name[0], g_n[i], g_total[i], (int)g_busy[i]); g_host->log("stats", t); } }
}
__declspec(dllexport) int __cdecl S2ModInit(const S2Host* host) {
    g_host = host;
    langInit(host); if (host->apiVersion != S2_API_VERSION || !GetPrivateProfileIntW(L"Stats", L"Enabled", 1, host->ini)) return 0;
    for (int i = 0; i < (int)(sizeof(SIGS) / sizeof(SIGS[0])); i++)
        if (!host->sameBytes(SIGS[i].addr, SIGS[i].bytes, SIGS[i].len)) { char t[120]; wsprintfA(t, "game code differs: %s", SIGS[i].name); host->log("stats", t); return 0; }
    pn.title[0] = L"Statistics"; pn.title[1] = L"Statystyki"; pn.baseW = 480; pn.baseH = 660; pn.paint = paint; pn.hash = hash; pn.act = act;
    pnInit(host, "stats", L"Stats", L"NUM9", VK_NUMPAD9, 160, 100);
    pn.startOpen = GetPrivateProfileIntW(L"Stats", L"Open", 0, host->ini); g_test = GetPrivateProfileIntW(L"Stats", L"Log", 0, host->ini);
    donkeysInit(host); host->onFrame(frame); host->log("stats", "ready");
    return 1;
}
