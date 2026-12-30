// Mod: every warehouse and the headquarters in one window: goods and soldiers of each, and what each of them may keep.
// A click on a picture does the same as in the game's own warehouse window (takes no more, carried away), and one more thing:
// gathered here, in one or in several chosen stores: everything new goes there, because all the others take no more. What the
// others already hold stays with them, unless the player has it carried away from there. All of it is done with the game's own
// order (0x20020), so nothing here changes the rules.
// Licence: GPL-3.0-or-later
#include "panel.h"
#include "goods.h"
#include "sigs_stores.h"
#include "gather_icon.h"
S2_RUNTIME

#define IN_DEPOT(b, g) (((int (THISCALL*)(u8*, const u32*))0x004621E0)((b) + B_DEPOT_STOCK, &(u32){ (g) }))
static int KEEPS(u8* b, u32 g) {                         // 0 as usual, 1 takes no more, 2 has it carried away; read as the game's own window does
    if (!(((int (THISCALL*)(u8*, const u32*))0x005EB910)(b + O(0x3E4, 0x3E0), &g) & 0xFF)) return 0;
    u8* e = ((u8* (THISCALL*)(u8*, const u32*))0x005EB940)(b + O(0x3E4, 0x3E0), &g); return e[5] ? 2 : e[4] ? 1 : 0;
}
enum { KINDS = GOODS + 5, STORES = 40, ROWS = 5, WAITS = 1024, A_PAGE = 10, A_TILE, A_GO };
static const u32 RANK[5] = { 0x15E86843, 0xBA0E7F83, 0x466C6C23, 0x906014F3, 0x559DDEA3 };
static const WCHAR* const RANK_NAME[2][5] = { { L"Privates", L"Corporals", L"Sergeants", L"Officers", L"Generals" }, { L"Szeregowcy", L"Kaprale", L"Sierżanci", L"Oficerowie", L"Generałowie" } };
typedef struct { u32 lo, hi, type; int number, have[KINDS]; u8 keeps[KINDS]; } Store;
static const S2Host* g_host; static Store g_store[STORES], g_old[STORES]; static int g_n, g_page, g_log; static u8* g_world; static int g_player = -1; static float g_look;
static struct { u32 lo; int kind, want; float at; DWORD tick; } g_wait[WAITS]; static int g_waits;       // orders on their way: what the store will do then
// a good gathered in chosen stores: "before" is what every store did until then. Clicks are only wishes at first, the orders go
// out a second and a half after the last one, so clicking through to "as usual" moves nothing
static struct { u32 lo[STORES]; int n, on; DWORD tick; struct { u32 lo; int keeps; } before[STORES]; int befores; } g_home[KINDS]; static int g_first = 1;
static struct { u32 lo; int kind, st; } g_wish[WAITS]; static int g_wishes;
// New soldiers begin in the store that holds the sword, the shield and the beer. Where they are not gathered, only as many leave as are new
static struct { u32 lo; int have, out; } g_new[STORES]; static int g_news;
static Art g_ranks; static int g_artTried;

static u32 idOf(int k) { return k < GOODS ? GOOD[k].id : RANK[k - GOODS]; }
static const WCHAR* nameOf(int k) { return k < GOODS ? GOOD[k].name[LANG] : RANK_NAME[LANG][k - GOODS]; }
static void storeName(const Store* s, WCHAR* t) { if (s->type == 0xF6E26CB3u) lstrcpyW(t, TR(L"Headquarters", L"Ratusz")); else wsprintfW(t, s->type == 0xCF526FF3u ? TR(L"Harbor %d", L"Port %d") : TR(L"Warehouse %d", L"Spichlerz %d"), s->number); }
static u8* building(const Store* s) { UniqueId id = { 0, 0, s->lo, s->hi }; return g_world ? FIND_BUILDING(g_world, &id) : NULL; }
static int waiting(u32 lo, int kind) { for (int i = 0; i < g_waits; i++) if (g_wait[i].lo == lo && g_wait[i].kind == kind) return i; return -1; }
static int keeps(const Store* s, int kind) { int i = waiting(s->lo, kind); return i >= 0 ? g_wait[i].want : s->keeps[kind]; }

static void set(const Store* s, int kind, int want) {    // each order goes one step on: usual, takes no more, carried away, usual
    u8 *b = building(s), *n = NET(); int i = waiting(s->lo, kind), steps = (want - keeps(s, kind) + 3) % 3; if (!b || !steps || (i < 0 && g_waits == WAITS)) return;
    struct { u32 v, type, sender, slot, lo, hi, good; } c = { 0x00662FE4, CMD_NO(0x20), NET_SENDER_ID(n), NET_SLOT(n), s->lo, s->hi, idOf(kind) };
    for (int k = 0; k < steps; k++) NET_SEND(n, &c);
    if (i < 0) { i = g_waits++; g_wait[i].lo = s->lo; g_wait[i].kind = kind; }
    g_wait[i].want = want; g_wait[i].at = AT(GAME(), GAME_SECONDS, float); g_wait[i].tick = GetTickCount();
    if (g_log) { char t[120]; wsprintfA(t, "order: store %X, %S, %d steps to %d", s->lo, idOf(kind) ? (kind < GOODS ? GOOD[kind].name[0] : RANK_NAME[0][kind - GOODS]) : L"", steps, want); g_host->log("stores", t); }
}
static int homeAt(int k, u32 lo) { for (int i = 0; i < g_home[k].n; i++) if (g_home[k].lo[i] == lo) return i; return -1; }
static int wished(u32 lo, int k) { for (int i = 0; i < g_wishes; i++) if (g_wish[i].lo == lo && g_wish[i].kind == k) return i; return -1; }
static int leaving(u32 lo) { for (int i = 0; i < g_news; i++) if (g_new[i].lo == lo) return g_new[i].out; return 0; }
static int now_(const Store* s, int k) { return homeAt(k, s->lo) >= 0 ? 3 : k == GOODS && leaving(s->lo) ? 1 : keeps(s, k); }
static int shown(const Store* s, int k) { int i = wished(s->lo, k); return i >= 0 ? g_wish[i].st : now_(s, k); }
static void homeDrop(int k, int i) { g_home[k].lo[i] = g_home[k].lo[--g_home[k].n]; }
static void homeEnd(int k) {                             // nobody gathers it any more: every store does again what it did before
    for (int i = 0; g_home[k].on && i < g_n; i++) { int want = 0; for (int j = 0; j < g_home[k].befores; j++) if (g_home[k].before[j].lo == g_store[i].lo) want = g_home[k].before[j].keeps; set(&g_store[i], k, want); }
    g_home[k].n = g_home[k].on = g_home[k].befores = 0;
}
static void click(const Store* s, int k) {               // as usual, takes no more, carried away, gathered here, as usual (takes no more while others gather it)
    int st = shown(s, k), others = 0, i = wished(s->lo, k); for (int j = 0; j < g_n; j++) others |= g_store[j].lo != s->lo && shown(&g_store[j], k) == 3;
    if (i < 0) { if (g_wishes == WAITS) return; i = g_wishes++; g_wish[i].lo = s->lo; g_wish[i].kind = k; }
    g_wish[i].st = st < 3 ? st + 1 : others; g_home[k].tick = GetTickCount();
}
static void commit(int k) {                              // the wishes for one good become orders
    int want[STORES], homes_ = 0, on = g_home[k].on, asked[STORES];
    for (int i = 0; i < g_n; i++) { asked[i] = wished(g_store[i].lo, k) >= 0; want[i] = shown(&g_store[i], k); homes_ += want[i] == 3; }
    if (homes_ && !on) { g_home[k].befores = g_n; for (int i = 0; i < g_n; i++) { g_home[k].before[i].lo = g_store[i].lo; g_home[k].before[i].keeps = want[i] == 3 ? 0 : asked[i] ? want[i] : now_(&g_store[i], k); } }
    for (int i = 0; homes_ && i < g_n; i++) if (want[i] == 3) for (int j = 0; j < g_home[k].befores; j++) if (g_home[k].before[j].lo == g_store[i].lo) g_home[k].before[j].keeps = 0;
    for (int i = g_wishes - 1; i >= 0; i--) if (g_wish[i].kind == k) g_wish[i] = g_wish[--g_wishes];
    if (!homes_ && on) { homeEnd(k); for (int i = 0; i < g_n; i++) if (asked[i]) set(&g_store[i], k, want[i]); return; }
    g_home[k].n = 0; g_home[k].on = homes_ > 0;
    for (int i = 0; i < g_n; i++) { if (want[i] == 3) g_home[k].lo[g_home[k].n++] = g_store[i].lo; if (homes_ || asked[i]) set(&g_store[i], k, want[i] == 3 ? 0 : homes_ && !want[i] ? 1 : want[i]); }
}
static void homes(int had) {
    for (int i = g_wishes - 1; i >= 0; i--) { int here = 0; for (int j = 0; j < g_n; j++) here |= g_store[j].lo == g_wish[i].lo; if (!here) g_wish[i] = g_wish[--g_wishes]; }
    for (int k = 0; k < KINDS; k++) {
        if (g_first) {                                   // a loaded game: some keep it and none of the others takes it
            int some = 0; for (int i = 0; i < g_n; i++) some += g_store[i].keeps[k] == 0;
            if (some && some < g_n) { g_home[k].on = 1; for (int i = 0; i < g_n; i++) if (!g_store[i].keeps[k]) g_home[k].lo[g_home[k].n++] = g_store[i].lo; }
            continue;
        }
        int asked = 0; for (int i = 0; i < g_wishes; i++) asked |= g_wish[i].kind == k;
        if (asked) { if (GetTickCount() - g_home[k].tick > 1500) commit(k); continue; }
        if (!g_home[k].on) continue;
        for (int j = g_home[k].n - 1; j >= 0; j--) { int gone = 1; for (int i = 0; i < g_n; i++) if (g_store[i].lo == g_home[k].lo[j]) gone = keeps(&g_store[i], k); if (gone) homeDrop(k, j); }       // lost, or changed in the game's own window
        if (!g_home[k].n) { homeEnd(k); continue; }
        for (int i = 0; i < g_n; i++) { int old = 0; for (int j = 0; j < had; j++) old |= g_old[j].lo == g_store[i].lo; if (!old && !keeps(&g_store[i], k)) set(&g_store[i], k, 1); }       // a new store takes none either
    }
    if (g_n) g_first = 0;
}
static void recruits(void) {
    for (int i = g_news - 1; i >= 0; i--) { int here = 0; for (int j = 0; j < g_n; j++) here |= g_store[j].lo == g_new[i].lo; if (!here) g_new[i] = g_new[--g_news]; }
    for (int i = 0; i < g_n; i++) {
        const Store* s = &g_store[i]; int have = s->have[GOODS], e = 0; while (e < g_news && g_new[e].lo != s->lo) e++;
        if (e == g_news) { g_new[g_news].lo = s->lo; g_new[g_news].out = 0; g_new[g_news++].have = have; }
        if (!g_home[GOODS].on || homeAt(GOODS, s->lo) >= 0) { g_new[e].out = 0; g_new[e].have = have; continue; }
        if (g_new[e].out) { if (have <= g_new[e].have) { g_new[e].out = 0; g_new[e].have = have; set(s, GOODS, 1); } continue; }
        if (have > g_new[e].have && s->keeps[GOODS] == 1 && waiting(s->lo, GOODS) < 0) { set(s, GOODS, 2); g_new[e].out = 1; continue; }
        if (have < g_new[e].have || keeps(s, GOODS) != 1) g_new[e].have = have;
    }
}
static void look(u8* w, u8* pl) {
    int harbors = 0, houses = 0, had = g_n; float now = AT(GAME(), GAME_SECONDS, float); g_n = 0;
    for (int i = g_waits - 1; i >= 0; i--) { UniqueId id = { 0, 0, g_wait[i].lo, 0 }; u8* b = NULL; for (int k = 0; k < had; k++) if (g_old[k].lo == id.lo) { id.hi = g_old[k].hi; b = FIND_BUILDING(w, &id); }
        float past = now - g_wait[i].at; DWORD real = GetTickCount() - g_wait[i].tick; if (!b || past < 0 || (past > 1.0f && real > 700 && (KEEPS(b, idOf(g_wait[i].kind)) == g_wait[i].want || past > 10.0f))) g_wait[i] = g_wait[--g_waits]; }
    for (int pass = 0; pass < 2; pass++) for (u8** q = AT(w, 0x08, u8**); q != AT(w, 0x0C, u8**) && g_n < STORES; q++) {       // the headquarters first
        u8* t = AT(*q, B_TYPE, u8*); if (AT(*q, B_PLAYER, u8*) != pl || !t || !AT(t, TYPE_IS_DEPOT, u8) || AT(*q, B_WORK_A, float) > 0.0f || AT(*q, B_WORK_B, float) > 0.0f) continue;
        u32 type = AT(t, TYPE_ID, u32); if ((type == 0xF6E26CB3u) == pass) continue;
        Store* s = &g_store[g_n++]; s->lo = AT(*q, B_ID_LO, u32); s->hi = AT(*q, B_ID_HI, u32); s->type = type; s->number = type == 0xCF526FF3u ? ++harbors : type == 0xF6E26CB3u ? 0 : ++houses;
        for (int k = 0; k < KINDS; k++) { s->have[k] = IN_DEPOT(*q, idOf(k)); s->keeps[k] = (u8)KEEPS(*q, idOf(k)); }
    }
    homes(had); recruits(); memcpy(g_old, g_store, sizeof(g_store)); if (g_page * ROWS >= g_n) g_page = g_n ? (g_n - 1) / ROWS : 0;
}
static void go(u8* b) {                                  // only the camera: our window stays
    u8* gui = ((u8* (*)(void))0x0047C4E0)(); u8* screen = gui ? AT(gui, GUI_SCREEN, u8*) : NULL; if (!screen) return;
    ((void (THISCALL*)(u8*))0x00615E30)(screen + SCREEN_CAMERA); ((void (THISCALL*)(u8*, int*))0x006182F0)(screen + SCREEN_CAMERA, &AT(b, B_POS, int));
    RECT rc; HWND h = pnWindow(); if (h && GetClientRect(h, &rc)) { int free_ = rc.right / 2 - P(110) - pn.s.w; if (pn.x > free_ && pn.x < rc.right / 2) pn.x = free_ > 0 ? free_ : 0; }       // the place is in the middle of the screen: do not stand on it
}
static u32 hash(void) { u32 h = 2166136261u ^ g_page << 4 ^ g_n << 14 ^ (u32)g_waits << 20; for (int i = 0; i < g_n; i++) for (int k = 0; k < KINDS; k++) h = (h ^ (g_store[i].have[k] << 2 | shown(&g_store[i], k))) * 16777619u; return h; }
static void icon(int k, int x, int y, int d, int alpha) {
    if (k < GOODS) { pnGood(GOOD[k].col, GOOD[k].row, x, y, d, alpha); return; }
    if (!g_artTried) { g_artTried = 1; artLoad(g_host, &g_ranks, "uielements4.dds"); }
    if (g_ranks.px) artDraw(&pn.s, &g_ranks, 194 + 48 * (k - GOODS), 97, 42, 40, x, y, d, d, alpha);
}
static void mark(int st, int x, int y, int d) {          // the game's own two signs, and ours for gathering
    static const Art GATHER = { (DWORD*)GATHER_ICON, 32, 32 };
    if (st == 3) artDraw(&pn.s, &GATHER, 0, 0, 32, 32, x, y, d, d, 255); else if (st && pn.slots.px) artDraw(&pn.s, &pn.slots, st == 1 ? 312 : 336, 72, 16, 16, x, y, d, d, 255);
}
static int paint(void) {
    int pad = P(PAD), in = P(pn.baseW) - 2 * pad, y = P(HEAD + 8), pages = (g_n + ROWS - 1) / ROWS; WCHAR t[200]; const WCHAR* tip = NULL;
    int left = P(118), gap = P(12), cw = (in - left - gap) / 13, ch = P(38), rowH = 2 * (ch + P(4)) + P(6);
    pnText(pn.bold, pad + left, y, 10 * cw, P(27), C_TITLE, DT_LEFT, TR(L"Goods", L"Surowce")); pnText(pn.bold, pad + left + gap + 10 * cw, y, P(100), P(27), C_TITLE, DT_LEFT, TR(L"Soldiers", L"Żołnierze"));
    for (int i = 0; pages > 1 && i < pages; i++) { int x = pad + i * P(28); pnSlot(x, y, P(25), P(26), g_page == i); wsprintfW(t, L"%d", i + 1); pnText(pn.bold, x, y, P(25), P(25), g_page == i ? C_TITLE : C_TEXT, DT_CENTER, t); pnHit(x, y, P(25), P(26), A_PAGE, i, NULL); }
    y += P(32);
    for (int r = g_page * ROWS; r < g_n && r < (g_page + 1) * ROWS; r++, y += rowH + P(6)) {
        Store* s = &g_store[r]; pnRow(pad, y, in, rowH); storeName(s, t); pnText(pn.bold, pad + P(8), y + P(4), left - P(12), P(24), C_TEXT, DT_LEFT, t);
        pnButton(pad + P(8), y + P(30), P(100), P(24), TR(L"Show", L"Pokaż"), A_GO, r, NULL);
        for (int i = 0; i < TOOLS + 5; i++) {
            int rank = i - TOOLS, k = rank < 0 ? i : GOODS + rank, x = pad + left + (rank < 0 ? i % 10 * cw : gap + (10 + rank % 3) * cw), v = y + P(4) + (rank < 0 ? i / 10 : rank / 3) * (ch + P(4)), st = shown(s, k); WCHAR n[16];
            pnSlot(x, v, cw - P(3), ch, 0); icon(k, x + P(2), v + P(3), P(24), s->have[k] || st ? 255 : 100); wsprintfW(n, L"%d", s->have[k]);
            pnText(s->have[k] > 99 ? pn.font : pn.bold, x + P(27), v - P(2), cw - P(29), ch - P(4), s->have[k] ? C_TEXT : C_DIM, DT_LEFT, n); mark(st, x + P(13), v + P(17), P(18)); pnHit(x, v, cw - P(3), ch, A_TILE, r * 64 + k, nameOf(k));
            if (pnHot(x, v, cw - P(3), ch)) { int more = 0; for (int j = 0; j < g_n; j++) more |= j != r && shown(&g_store[j], k) == 3;
                tip = st == 3 ? (more ? TR(L"new ones go here and to the other chosen ones. Click: not here", L"nowe idą tutaj i do innych wybranych. Kliknij: tutaj już nie") : TR(L"all new ones go here. Click: as usual again", L"wszystkie nowe idą tutaj. Kliknij: znowu normalnie"))
                : st == 2 ? (more ? TR(L"carried from here to the chosen ones. Click: new ones go here too", L"wynoszone stąd do wybranych. Kliknij: nowe mają iść też tutaj") : TR(L"carried away. Click: all new ones go here", L"wynoszone stąd. Kliknij: wszystkie nowe mają iść tutaj"))
                : st ? (more ? TR(L"new ones go to the chosen ones, these stay. Click: carry them there", L"nowe idą do wybranych, te tutaj zostają. Kliknij: wynoś je do wybranych") : TR(L"takes no more. Click: carry it away", L"nie przyjmuje nowych. Kliknij: wynoś stąd")) : TR(L"as usual. Click: take no more", L"przyjmuje normalnie. Kliknij: nie przyjmuj"); }
        }
    }
    if (tip && pnTip()) { wsprintfW(t, L"%s: %s", pnTip(), tip); pnText(pn.font, pad, y, in, P(24), C_TITLE, DT_LEFT | DT_END_ELLIPSIS, t); }
    else {
        static const WCHAR* const SAY[2][3] = { { L"takes no more", L"carried away", L"new ones go here" }, { L"nie przyjmuje", L"wynoszone stąd", L"nowe idą tutaj" } };
        pnText(pn.font, pad, y, P(270), P(24), C_DIM, DT_LEFT, TR(L"Click a picture to change it", L"Kliknij obrazek, żeby zmienić"));
        for (int i = 0; i < 3; i++) { int x = pad + P(290 + 165 * i); mark(i + 1, x, y + P(3), P(18)); pnText(pn.font, x + P(24), y, P(200), P(24), C_DIM, DT_LEFT, SAY[LANG][i]); }
    }
    y += P(26);
    return (y * 100 + pn.scale - 1) / pn.scale + 14;
}
static void act(int a, int arg) {
    if (a == A_PAGE) g_page = arg;
    if (a == A_GO && arg < g_n) { u8* b = building(&g_store[arg]); if (b) go(b); }
    if (a == A_TILE && arg / 64 < g_n && arg % 64 < KINDS) click(&g_store[arg / 64], arg % 64);
}
static void test(float now);
static void __cdecl frame(void) {
    u8* w = pnFrame(); if (w != g_world || g_player != pn.player) { g_world = w; g_player = pn.player; g_n = g_waits = g_wishes = g_news = g_page = 0; g_look = 0; g_first = 1; memset(g_home, 0, sizeof(g_home)); }
    if (!w || !AT(GAME(), 0x58, u8*)) return;
    float now = AT(GAME(), GAME_SECONDS, float); if (now < 1.0f) return;
    if (now >= g_look || now < g_look - 5.0f) { g_look = now + 0.5f; look(w, LOCAL_PLAYER(AT(GAME(), GAME_PLAYERS, u8*))); if (g_log) test(now); }
}
static void test(float now) {                            // [Stores] Log = 1: writes down soldiers and logs of each store
    static float next;
    if (now < next) return;
    next = now + 10; for (int i = 0; i < g_n; i++) { char t[200]; Store* s = &g_store[i]; wsprintfA(t, "%d s, store %d %X: ranks %d %d %d %d %d, keeps %d %d %d %d %d, logs %d keeps %d, waits %d, out %d", (int)now, i, s->lo, s->have[GOODS], s->have[GOODS + 1], s->have[GOODS + 2], s->have[GOODS + 3], s->have[GOODS + 4],
        s->keeps[GOODS], s->keeps[GOODS + 1], s->keeps[GOODS + 2], s->keeps[GOODS + 3], s->keeps[GOODS + 4], s->have[0], s->keeps[0], g_waits, leaving(s->lo)); g_host->log("stores", t); }
}
__declspec(dllexport) int __cdecl S2ModInit(const S2Host* host) {
    g_host = host;
    langInit(host); if (host->apiVersion != S2_API_VERSION || !GetPrivateProfileIntW(L"Stores", L"Enabled", 1, host->ini)) return 0;
    for (int i = 0; i < (int)(sizeof(SIGS) / sizeof(SIGS[0])); i++)
        if (!host->sameBytes(SIGS[i].addr, SIGS[i].bytes, SIGS[i].len)) { char t[120]; wsprintfA(t, "game code differs: %s", SIGS[i].name); host->log("stores", t); return 0; }
    pn.title[0] = L"Warehouses and headquarters"; pn.title[1] = L"Magazyny i ratusz"; pn.baseW = 860; pn.baseH = 640; pn.paint = paint; pn.hash = hash; pn.act = act;
    pnInit(host, "stores", L"Stores", L"5", '5', 10, 90);
    pn.startOpen = GetPrivateProfileIntW(L"Stores", L"Open", 0, host->ini); g_log = GetPrivateProfileIntW(L"Stores", L"Log", 0, host->ini); g_page = GetPrivateProfileIntW(L"Stores", L"Page", 0, host->ini);
    host->onFrame(frame); host->log("stores", "ready");
    return 1;
}
