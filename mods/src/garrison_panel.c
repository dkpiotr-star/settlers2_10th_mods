// Mod: a window with the garrisons and coins of the player's military buildings. One key opens and closes it, everything
// else is a button in the window: empty and man the buildings, stop and allow coins, and unload the coins to the
// building's flag (or straight into the nearest warehouse). It is painted with the pictures of the installed game.
//
// Reading never changes the game. Unloading travels as the game's coin command (0x2000C) with a marked building
// number, so it is carried out at the same moment as every other command; there it uses the game's own function
// that puts the materials of a demolished building on its flag.
// Licence: GPL-3.0-or-later
#include "gameart.h"
#include "sigs_garrison_panel.h"
S2_RUNTIME
#include "nearest.h"
#include "lang.h"
#include "endgame.h"

#define CMD_VTABLE    0x00662FC8
#define CMD_COINS     CMD_NO(0x0C)
#define CMD_MOVE_OUT  CMD_NO(0x10)
#define MARK          0x5A5A0000u        // in the upper half of the building number: "unload" (real numbers have 0 there)
#define MAX_ROWS      400
#define PAGE_ROWS     8
#define MAX_UNLOAD    400

typedef struct { u32 vtable, type, senderId, slot, idLo, idHi; } Command;
typedef struct {
    u32 lo, hi; int kind, sx, sy, onScreen;
    int rank[5], inside, linked, limit, coins, coinLimit, supply, out, upgrading, note, rise;
} Row;
typedef struct { u32 lo, hi; int tries, note, start; DWORD last; } Unload;
enum { NOTE_NONE, NOTE_UNLOADING, NOTE_FLAG_FULL, NOTE_NO_ROAD };
enum { A_NONE, A_TAB, A_SCOPE, A_TARGET, A_CLOSE, A_PREV, A_NEXT, A_UNLOAD_ALL, A_SUPPLY_ON, A_SUPPLY_OFF, A_EMPTY_ALL, A_MAN_ALL,
       A_ROW, A_UNLOAD_ROW, A_SUPPLY_ROW, A_EMPTY_ROW };
typedef struct { int x, y, w, h, act, arg; } Hit;

static const u32 KIND_ID[4] = { 0xA7BBC573, 0x12E67603, 0x7D00B493, 0x8C137E93 };
static const WCHAR* const g_name[2][4] = { { L"Barracks", L"Guardhouse", L"Watchtower", L"Fortress" }, { L"Koszary", L"Strażnica", L"Wieża strażnicza", L"Twierdza" } };
static const S2Host* g_host;
static int g_open, g_tab = 5, g_key = VK_NUMPAD1, g_wholeMap, g_page, g_toDepot, g_drawCursor, g_scale = 100;
static Row g_row[MAX_ROWS]; static int g_rows;
static Unload g_un[MAX_UNLOAD]; static int g_uns, g_unDone, g_unNoRoad;
static struct { u32 lo, hi, type; int want; DWORD sent; } g_switch[MAX_ROWS * 2]; static int g_switches;      // toggles on their way
static Art g_artParts, g_artGoods, g_artSlots, g_artRanks, g_artRound, g_artFrame, g_artHouses[4]; static int g_artTried, g_tribe;
static struct { int x, y, known; } g_icon[4]; static u8* g_alpha;
static Hit g_hit[64]; static int g_hits;
static OvSurface g_panel, g_marks; static HFONT g_font, g_bold, g_small, g_title, g_digits; static WCHAR g_face[LF_FACESIZE];
static int g_x = 24, g_y = 96, g_w, g_h, g_hover, g_mx, g_my, g_sw, g_sh, g_drag, g_dx, g_dy, g_btn, g_held;
static u32 g_hash; static u8 g_keys[256]; static u8* g_lastWorld;

#define P(v) ((v) * g_scale / 100)

static int pressed(int vk) { int d = s2_down(vk), r = d && !g_keys[vk]; g_keys[vk] = (u8)d; return r; }

static u8* world(int* player) {
    u8* game = GAME();
    if (!game) return NULL;
    u8* w = AT(game, GAME_WORLD, u8*); u8* pm = AT(game, GAME_PLAYERS, u8*);
    if (!w || !pm || !NET() || !HAS_LOCAL(pm)) return NULL;
    *player = AT(LOCAL_PLAYER(pm), PLAYER_INDEX, int);
    return w;
}
static u8* find(u8* w, u32 lo, u32 hi) { UniqueId id = { 0, 0, lo, hi }; return FIND_BUILDING(w, &id); }
static int kindOf(u8* b) { u32 t = AT(AT(b, B_TYPE, u8*), TYPE_ID, u32); for (int i = 0; i < 4; i++) if (KIND_ID[i] == t) return i; return -1; }
static int mine(u8* b, int player) {
    return b && AT(b, B_PLAYER, u8*) && AT(b, B_TYPE, u8*) && AT(AT(b, B_PLAYER, u8*), PLAYER_INDEX, int) == player && kindOf(b) >= 0 &&
           !(AT(b, B_WORK_A, float) > 0.0f) && !(AT(b, B_WORK_B, float) > 0.0f);
}

static int send(u32 type, u32 lo, u32 hi) {
    u8* n = NET(); Command c;
    c.vtable = CMD_VTABLE; c.type = type; c.slot = NET_SLOT(n); c.senderId = NET_SENDER_ID(n); c.idLo = lo; c.idHi = hi;
    return NET_SEND(n, &c) != 0;
}

// ---- the two switches of a building: coins wanted, soldiers move out ----
// The game only knows "toggle", so a switch stays here until its effect shows (or 3 s are over): no double toggles.
static int stateOf(u8* b, u32 type) { return type == CMD_COINS ? COINS_WANTED(b) != 0 : AT(b, B_MOVE_OUT, u8) != 0; }
static int addSwitch(const Row* r, u32 type, int want) {
    for (int i = 0; i < g_switches; i++) if (g_switch[i].lo == r->lo && g_switch[i].type == type) return 0;
    if (g_switches >= MAX_ROWS * 2 || (type == CMD_COINS ? r->supply : r->out) == want) return 0;
    g_switch[g_switches].lo = r->lo; g_switch[g_switches].hi = r->hi; g_switch[g_switches].type = type; g_switch[g_switches].want = want; g_switch[g_switches++].sent = 0;
    return 1;
}
static void runSwitches(u8* w, int player) {
    int sent = 0; DWORD now = GetTickCount();
    for (int i = 0; i < g_switches; i++) {
        u8* b = find(w, g_switch[i].lo, g_switch[i].hi);
        if (!mine(b, player) || stateOf(b, g_switch[i].type) == g_switch[i].want || (g_switch[i].sent && now - g_switch[i].sent > 3000)) {
            for (int k = i + 1; k < g_switches; k++) g_switch[k - 1] = g_switch[k];
            g_switches--; i--;
            continue;
        }
        if (!g_switch[i].sent && sent < 2) { if (!send(g_switch[i].type, g_switch[i].lo, g_switch[i].hi)) return; g_switch[i].sent = now ? now : 1; sent++; }
    }
}

// ---- unloading: carried out inside the game's command step ----
static int flagWares(u8* f) { return (int)(AT(f, FLAG_WARES_END, u32) - AT(f, FLAG_WARES_BEGIN, u32)) >> 5; }

static int unloadNow(u8* b, int toDepot) {
    static const u32 coin = GOOD_COIN;
    u8* flag = FLAG_OF(b); u8* transport = AT(GAME(), GAME_TRANSPORT, u8*);
    SET_COINS(b, 0);                                    // otherwise the building orders new coins at once
    if (STOCK_COUNT(b, &coin) <= 0) return NOTE_NONE;
    if (!flag || !transport) return NOTE_NO_ROAD;
    u8* depot = nearestStore(b);
    if (!depot) return NOTE_NO_ROAD;
    while (STOCK_COUNT(b, &coin) > 0) {
        if (toDepot) {
            if (!STOCK_REMOVE(b, &coin)) break;
            if (!DEPOT_ADD(depot, &coin)) { STOCK_ADD(b, &coin); return NOTE_NO_ROAD; }
        } else {
            if (flagWares(flag) + 1 >= (int)FLAG_LIMIT) return NOTE_FLAG_FULL;      // one place stays free for the traffic
            if (!STOCK_REMOVE(b, &coin)) break;
            WARE_AT_FLAG(transport, flag, coin);
        }
    }
    return NOTE_NONE;
}

static void __cdecl command(const u8* cmd) {
    if (AT(cmd, CMD_TYPE, u32) != CMD_COINS) return;
    u32 lo = AT(cmd, CMD_ARGS, u32), hi = AT(cmd, CMD_ARGS + 4, u32);
    if ((hi & 0xFFFFFFFE) != MARK || !GAME()) return;
    u8* w = AT(GAME(), GAME_WORLD, u8*); u8* b = w ? find(w, lo, 0) : NULL;
    if (!b || !AT(b, B_TYPE, u8*) || kindOf(b) < 0 || AT(b, B_WORK_A, float) > 0.0f || AT(b, B_WORK_B, float) > 0.0f) return;
    int note = unloadNow(b, hi & 1);
    for (int i = 0; i < g_uns; i++) if (g_un[i].lo == lo) g_un[i].note = note;
}

static void addUnload(const Row* r) {
    if (r->coins <= 0 || r->hi || g_uns >= MAX_UNLOAD) return;
    for (int i = 0; i < g_uns; i++) if (g_un[i].lo == r->lo) return;
    Unload* u = &g_un[g_uns++]; u->lo = r->lo; u->hi = 0; u->tries = 0; u->note = NOTE_UNLOADING; u->start = r->coins; u->last = 0;
}

static void runUnload(u8* w, int player) {
    static const u32 coin = GOOD_COIN;
    int sent = 0; DWORD now = GetTickCount();
    if (!g_uns) return;
    for (int i = 0; i < g_uns; i++) {
        Unload* u = &g_un[i]; u8* b = find(w, u->lo, u->hi);
        int left = mine(b, player) ? STOCK_COUNT(b, &coin) : -1;
        if (left <= 0 || u->note == NOTE_NO_ROAD || u->tries > 60) {                // finished with this one
            if (left >= 0) g_unDone += u->start - left;
            if (left > 0 && u->note == NOTE_NO_ROAD) g_unNoRoad++;
            g_un[i--] = g_un[--g_uns];
            continue;
        }
        if (sent < 2 && (!u->last || now - u->last > 1500) && send(CMD_COINS, u->lo, MARK | g_toDepot)) { u->last = now ? now : 1; u->tries++; sent++; }
    }
    if (!g_uns) {
        WCHAR t[120];
        if (g_unNoRoad) wsprintfW(t, TR(L"Coins unloaded: %d. No road to a warehouse: %d", L"Wyładowane monety: %d. Bez drogi do spichlerza: %d"), g_unDone, g_unNoRoad);
        else wsprintfW(t, TR(L"Coins unloaded: %d", L"Wyładowane monety: %d"), g_unDone);
        g_host->toast(t);
        char a[80]; wsprintfA(a, "unloaded %d coins, %d buildings without a road", g_unDone, g_unNoRoad); g_host->log("garrison_panel", a);
        g_unDone = g_unNoRoad = 0;
    }
}

// ---- reading ----
static void collect(u8* w, int player, int sw, int sh) {
    static const u32 coin = GOOD_COIN;
    u8** p = AT(w, WORLD_MIL_BEGIN, u8**); u8** e = AT(w, WORLD_MIL_END, u8**); u8* cam = CAMERA();
    g_rows = 0;
    for (; p != e && g_rows < MAX_ROWS; p++) {
        u8* b = *p;
        if (!mine(b, player)) continue;
        int k = kindOf(b);
        if (g_tab != 5 && g_tab != k + 1) continue;
        u8* type = AT(b, B_TYPE, u8*); Row* r = &g_row[g_rows];
        float at[3], out[3] = { -1, -1, 0 };
        FIELD_TO_WORLD(&AT(b, B_POS, int), at);
        r->onScreen = cam && PROJECT(cam, out, at) && out[0] >= 0 && out[1] >= 0 && out[0] < sw && out[1] < sh;
        if (!r->onScreen && !g_wholeMap) continue;
        r->sx = (int)out[0]; r->sy = (int)out[1]; r->kind = k;
        r->rise = AT(type, TYPE_SIZE, int) == 0 ? 60 : AT(type, TYPE_SIZE, int) == 1 ? 80 : 120;
        r->lo = AT(b, B_ID_LO, u32); r->hi = AT(b, B_ID_HI, u32);
        r->inside = 0;
        for (int i = 0; i < 5; i++) r->inside += r->rank[i] = RANK_COUNT(b, i);
        r->linked = (int)(AT(b, B_SOLDIERS_END, u32) - AT(b, B_SOLDIERS_BEGIN, u32)) >> 2;
        r->limit = AT(type, TYPE_SOLDIER_LIMIT, int); r->coinLimit = AT(type, TYPE_STOCK_LIMIT, int);
        r->coins = STOCK_COUNT(b, &coin); r->supply = AT(b, B_COINS_ON, u8) != 0; r->out = AT(b, B_MOVE_OUT, u8) != 0;
        r->upgrading = AT(b, B_UPGRADING, u8) != 0;
        r->note = NOTE_NONE;
        for (int i = 0; i < g_uns; i++) if (g_un[i].lo == r->lo) r->note = g_un[i].note == NOTE_NONE ? NOTE_UNLOADING : g_un[i].note;
        g_rows++;
    }
}

// ---- painting ----
// Pieces of the game's pictures. Without them (other version, missing files) plain shapes are painted instead.
#define C_BACK  RGB(19, 41, 65)
#define C_LINE  RGB(56, 84, 116)
#define C_GOLD  RGB(196, 146, 74)
#define C_TITLE RGB(255, 226, 164)
#define C_TEXT  RGB(236, 238, 240)
#define C_DIM   RGB(164, 184, 204)
#define C_WARN  RGB(255, 150, 110)
#define PAD     16
#define W_BASE  736
#define HEAD    29                                      // height of the stone title bar
#define ROW_H   46
#define X_SOLD  222
#define X_COIN  480
#define X_BTN   604
static const COLORREF RANK[5] = { RGB(126, 143, 160), RGB(96, 170, 110), RGB(76, 148, 214), RGB(170, 116, 214), RGB(240, 190, 70) };

static void loadArt(void) {
    static const char* const house[4] = { "uibuildings0.dds", "uibuildings1.dds", "uibuildings2.dds", "uibuildings3.dds" };
    if (!g_artTried) {
        g_artTried = 1; DWORD t = GetTickCount();
        int n = artLoad(g_host, &g_artParts, "uielements0.dds") + artLoad(g_host, &g_artGoods, "uielements1.dds") + artLoad(g_host, &g_artSlots, "uielements3.dds") +
                artLoad(g_host, &g_artRanks, "uielements4.dds") + artLoad(g_host, &g_artRound, "uielements5.dds") + artLoad(g_host, &g_artFrame, "uimedium2dialog.dds");
        char a[80]; wsprintfA(a, "game pictures: %d of 6 read in %d ms", n, (int)(GetTickCount() - t)); g_host->log("garrison_panel", a);
    }
    if (g_tribe >= 0 && g_tribe < 4 && !(g_artTried >> (g_tribe + 1) & 1)) {
        g_artTried |= 2 << g_tribe;
        if (!artLoad(g_host, &g_artHouses[g_tribe], house[g_tribe])) g_host->log("garrison_panel", "no pictures of the buildings");
    }
}
static void findIcons(void) {                           // where the pictures of the four buildings are
    for (int k = 0; k < 4; k++) {
        if (g_icon[k].known) continue;
        u8* t = TYPE_BY_ID(&KIND_ID[k]);
        g_icon[k].known = 1; g_icon[k].x = -1;
        if (!t || AT(t, TYPE_ID, u32) != KIND_ID[k]) continue;
        int x = AT(t, TYPE_ICON_X, int), y = AT(t, TYPE_ICON_Y, int);
        if (x >= 0 && y >= 0 && x < 6 && y < 6) { g_icon[k].x = x * 80; g_icon[k].y = y * 80; }
    }
}

static int hot(int x, int y, int w, int h) { int mx = g_mx - g_x, my = g_my - g_y; return g_hover && mx >= x && my >= y && mx < x + w && my < y + h; }
static void hit(int x, int y, int w, int h, int act, int arg) { if (g_hits < 64) { Hit* t = &g_hit[g_hits++]; t->x = x; t->y = y; t->w = w; t->h = h; t->act = act; t->arg = arg; } }

static void label(HFONT f, int x, int y, int w, int h, COLORREF c, UINT fmt, const WCHAR* t) {       // text with a dark edge, as in the game
    ovText(g_panel.dc, f, x + 1, y + 1, w, h, RGB(4, 8, 14), fmt, t); ovText(g_panel.dc, f, x, y, w, h, c, fmt, t);
}
static void house(int kind, int x, int y, int d) {
    const Art* a = g_tribe >= 0 && g_tribe < 4 ? &g_artHouses[g_tribe] : NULL;
    if (a && a->px && g_icon[kind].x >= 0) artDraw(&g_panel, a, g_icon[kind].x, g_icon[kind].y, 72, 72, x, y, d, d, 255);
    else { WCHAR t[2] = { g_name[LANG][kind][0], 0 }; label(g_bold, x, y, d, d, C_TITLE, DT_CENTER, t); }
}
static void slot(int x, int y, int w, int h, int on) {  // the game's dark field, with a green glow when chosen
    if (g_artSlots.px) artSlice(&g_panel, &g_artSlots, on ? 49 : 1, 81, 45, 42, 8, 8, 8, 8, x, y, w, h, 100, 255, 0);
    else { ovFill(g_panel.dc, x, y, w, h, RGB(12, 30, 40)); ovFrame(g_panel.dc, x, y, w, h, on ? RGB(40, 220, 160) : C_LINE); }
}
static void button(int x, int y, int w, int h, const WCHAR* t, int act, int arg) {                   // the game's long stone button
    int o = hot(x, y, w, h);
    if (g_artParts.px) artSlice(&g_panel, &g_artParts, o ? 8 : 9, o ? 264 : 185, o ? 206 : 204, o ? 25 : 23, 10, 6, 10, 6, x, y, w, h, 100, 255, 0);
    else { ovFill(g_panel.dc, x, y, w, h, o ? RGB(180, 90, 20) : RGB(84, 26, 20)); ovFrame(g_panel.dc, x, y, w, h, C_GOLD); }
    label(g_font, x + P(4), y, w - P(8), h - 1, o ? RGB(255, 255, 255) : C_TITLE, DT_CENTER | DT_END_ELLIPSIS, t);
    hit(x, y, w, h, act, arg);
}
static void arrow(int x, int y, int d, int right, int enabled, int act) {
    int o = enabled && hot(x, y, d, d);
    if (g_artParts.px) artDraw(&g_panel, &g_artParts, (right ? 104 : 8) + (o ? 64 : 0), 152, 20, 20, x, y, d, d, enabled ? 255 : 90);
    else { ovFrame(g_panel.dc, x, y, d, d, C_GOLD); label(g_font, x, y, d, d, C_TITLE, DT_CENTER, right ? L">" : L"<"); }
    if (enabled) hit(x, y, d, d, act, 0);
}
static void roundButton(int x, int y, int d, const Art* a, int sx, int sy, int onX, int onY, int on, int enabled, int act, int arg) {   // on: lit, as in the building's window
    int o = enabled && hot(x, y, d, d), lit = on || o;
    if (a->px) artDraw(&g_panel, a, lit ? onX : sx, lit ? onY : sy, 46, 46, x, y, d, d, enabled ? 255 : 70);
    else { ovFill(g_panel.dc, x, y, d, d, lit ? RGB(180, 90, 20) : RGB(20, 20, 20)); ovFrame(g_panel.dc, x, y, d, d, C_GOLD); }
    if (enabled) hit(x, y, d, d, act, arg);
}
static void coinIcon(int x, int y, int d, int full) {
    if (g_artGoods.px) { artDraw(&g_panel, &g_artGoods, 247, 55, 34, 34, x, y, d, d, full ? 255 : 45); return; }
    HDC dc = g_panel.dc; HBRUSH b = CreateSolidBrush(full ? RGB(240, 190, 60) : C_BACK); HPEN p = CreatePen(PS_SOLID, 1, full ? RGB(255, 232, 150) : C_LINE);
    HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, p);
    Ellipse(dc, x, y, x + d, y + d);
    SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(b); DeleteObject(p);
}
static void soldierIcon(int x, int y, int w, int h, int rank) {      // rank -1: empty place
    if (g_artSlots.px && g_artRanks.px) {
        artDraw(&g_panel, &g_artSlots, 1, 81, 45, 42, x, y, w, h, rank < 0 ? 110 : 255);
        if (rank >= 0) artDraw(&g_panel, &g_artRanks, 194 + 48 * rank, 97, 42, 40, x + 1, y + 1, w - 2, h - 2, 255);
        return;
    }
    ovFill(g_panel.dc, x, y, w, h, RGB(12, 21, 35)); ovFrame(g_panel.dc, x, y, w, h, C_LINE);
    for (int i = 0; i <= rank; i++) ovFill(g_panel.dc, x + 4, y + h - 2 - (i + 1) * (h / 6), w - 8, h / 6 - 1, RANK[rank]);
}

static const WCHAR* hint(int act, int arg) {
    const Row* r = arg >= 0 && arg < g_rows ? &g_row[arg] : NULL;
    switch (act) {
    case A_ROW: return TR(L"Click to go to the building and open its window", L"Kliknij, aby przejść do budynku i otworzyć jego okno");
    case A_UNLOAD_ROW: return g_toDepot ? TR(L"Unload the coins to the nearest warehouse", L"Wyładuj monety do najbliższego spichlerza") : TR(L"Unload the coins to the flag", L"Wyładuj monety przy fladze");
    case A_SUPPLY_ROW: return r && r->supply ? TR(L"Stop coin deliveries to this building", L"Wstrzymaj dostawy monet do tego budynku") : TR(L"Allow coin deliveries to this building", L"Wznów dostawy monet do tego budynku");
    case A_EMPTY_ROW: return r && r->out ? TR(L"Man this building again", L"Obsadź ten budynek ponownie") : TR(L"Send the soldiers to a warehouse", L"Odeślij żołnierzy do spichlerza");
    case A_SCOPE: return TR(L"List the buildings on screen or on the whole map", L"Pokaż budynki z ekranu albo z całej mapy");
    case A_TARGET: return g_toDepot ? TR(L"Coins go straight to the nearest warehouse", L"Monety trafiają prosto do najbliższego spichlerza") : TR(L"Coins go to the flag and carriers pick them up", L"Monety trafiają do flagi, skąd biorą je tragarze");
    case A_EMPTY_ALL: return TR(L"Send the soldiers of all listed buildings to a warehouse", L"Odeślij żołnierzy ze wszystkich budynków z listy");
    case A_MAN_ALL: return TR(L"Man all listed buildings again", L"Obsadź ponownie wszystkie budynki z listy");
    case A_UNLOAD_ALL: return TR(L"Unload the coins of all listed buildings", L"Wyładuj monety ze wszystkich budynków z listy");
    case A_SUPPLY_OFF: return TR(L"Stop coin deliveries to all listed buildings", L"Wstrzymaj dostawy monet do budynków z listy");
    case A_SUPPLY_ON: return TR(L"Allow coin deliveries to all listed buildings", L"Wznów dostawy monet do budynków z listy");
    }
    return NULL;
}

static void paint(void) {
    HDC dc = g_panel.dc; WCHAR t[160];
    int pad = P(PAD), W = P(W_BASE), head = P(HEAD), rowH = P(ROW_H), pages = (g_rows + PAGE_ROWS - 1) / PAGE_ROWS, in = W - 2 * pad;
    if (pages < 1) pages = 1;
    if (g_page >= pages) g_page = pages - 1;
    int first = g_page * PAGE_ROWS, shown = g_rows - first; if (shown > PAGE_ROWS) shown = PAGE_ROWS;
    int H = head + P(68) + (shown ? shown : 1) * rowH + P(34 + 46);
    g_w = W; g_h = H; g_hits = 0;
    loadArt();
    if (g_artFrame.px) {
        for (int i = 0; i < g_panel.w * H; i++) g_panel.px[i] = 0;
        artSlice(&g_panel, &g_artFrame, 8, 8, 464, 267, 20, 28, 20, 20, 0, 0, W, H, g_scale * 6 / 5, 255, 1);
    } else {
        ovFill(dc, 0, 0, W, H, C_BACK); ovFill(dc, 0, 0, W, head, RGB(66, 56, 50)); ovFrame(dc, 0, 0, W, H, C_GOLD);
        GdiFlush();
        for (int i = 0; i < g_panel.w * H; i++) g_panel.px[i] |= 0xFF000000;
    }
    // GDI clears the alpha of what it touches: remember the frame's own, a little less transparent for the sake of the text
    for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) { u32 a = g_panel.px[j * g_panel.w + i] >> 24; g_alpha[j * W + i] = (u8)(a >= 200 && a < 238 ? 238 : a); }

    label(g_title, pad, P(2), in, head - P(4), C_TITLE, DT_CENTER, g_wholeMap ? TR(L"Garrisons \u2013 Whole Map", L"Garnizony \u2013 cała mapa") : TR(L"Garrisons \u2013 On Screen", L"Garnizony \u2013 na ekranie"));
    int cd = P(21), cx = W - cd - P(8), cy = P(4), o = hot(cx, cy, cd, cd);
    if (g_artSlots.px) artDraw(&g_panel, &g_artSlots, o ? 441 : 417, 32, 18, 17, cx, cy, cd, cd, 255); else label(g_bold, cx, cy, cd, cd, C_TITLE, DT_CENTER, L"\u00D7");
    hit(cx, cy, cd, cd, A_CLOSE, 0);

    int y = head + P(10), ts = P(50);
    for (int i = 0; i < 5; i++) {
        int x = pad + i * (ts + P(6));
        slot(x, y, ts, ts, g_tab == i + 1);
        if (i < 4) house(i, x + P(3), y + P(3), ts - P(6)); else label(g_font, x, y, ts, ts, C_TITLE, DT_CENTER, TR(L"All", L"Razem"));
        if (g_tab != i + 1 && hot(x, y, ts, ts)) artShade(&g_panel, x + 2, y + 2, ts - 4, ts - 4, 0xFFFFFF, 28);
        hit(x, y, ts, ts, A_TAB, i + 1);
    }
    label(g_bold, pad + 5 * (ts + P(6)) + P(6), y, P(200), ts, C_TEXT, DT_LEFT | DT_END_ELLIPSIS, g_tab == 5 ? TR(L"All buildings", L"Wszystkie budynki") : g_name[LANG][g_tab - 1]);
    button(W - pad - P(200), y, P(200), P(24), g_wholeMap ? TR(L"Show: whole map", L"Pokaż: cała mapa") : TR(L"Show: on screen", L"Pokaż: na ekranie"), A_SCOPE, 0);
    button(W - pad - P(200), y + P(26), P(200), P(24), g_toDepot ? TR(L"Gold: to warehouse", L"Złoto: do spichlerza") : TR(L"Gold: to flag", L"Złoto: do flagi"), A_TARGET, 0);
    y += P(58);

    if (!shown) { label(g_font, pad, y, in, rowH, C_DIM, DT_CENTER, g_wholeMap ? TR(L"You have no such buildings", L"Nie masz takich budynków") : TR(L"No such buildings on screen", L"Na ekranie nie ma takich budynków")); y += rowH; }
    for (int i = 0; i < shown; i++, y += rowH) {
        Row* r = &g_row[first + i]; int a = first + i, h = rowH - P(3), over = hot(pad, y, in, h), tx = pad + P(76), tw = P(X_SOLD - 4) - tx;
        artShade(&g_panel, pad, y, in, h, over ? 0x5A86B4 : 0x000000, over ? 90 : 70);
        wsprintfW(t, L"%d", a + 1); label(g_bold, pad + P(4), y, P(26), h, C_TITLE, DT_CENTER, t);
        house(r->kind, pad + P(30), y + P(1), h - P(2));
        label(g_bold, tx, y + P(2), tw, P(20), C_TEXT, DT_LEFT | DT_END_ELLIPSIS, g_name[LANG][r->kind]);
        int trained = r->inside && r->rank[4] == r->inside && r->linked == r->inside;       // only generals: coins are of no use here
        const WCHAR* st = r->note == NOTE_FLAG_FULL ? TR(L"flag full", L"pełna flaga") : r->note == NOTE_NO_ROAD ? TR(L"no road", L"brak drogi") : r->note ? TR(L"unloading", L"wyładunek") :
                          r->out ? TR(L"evacuated", L"ewakuowany") : r->upgrading ? TR(L"training", L"szkolenie") : trained ? TR(L"fully trained", L"wyszkoleni") : NULL;
        if (st) wsprintfW(t, L"%d/%d, %s", r->inside, r->limit, st);
        else if (r->linked > r->inside) wsprintfW(t, TR(L"%d/%d, %d on the way", L"%d/%d, w drodze %d"), r->inside, r->limit, r->linked - r->inside);
        else wsprintfW(t, L"%d/%d", r->inside, r->limit);
        label(g_small, tx, y + P(22), tw, P(18), r->note || r->out || !r->inside ? C_WARN : trained ? C_TITLE : C_DIM, DT_LEFT | DT_END_ELLIPSIS, t);
        int n = 0, sw = P(27), sh = P(26), sy = y + (h - sh) / 2;
        for (int k = 4; k >= 0; k--) for (int q = 0; q < r->rank[k] && n < 9; q++, n++) soldierIcon(P(X_SOLD) + n * P(28), sy, sw, sh, k);
        for (; n < r->limit && n < 9; n++) soldierIcon(P(X_SOLD) + n * P(28), sy, sw, sh, -1);
        for (int q = 0; q < r->coinLimit && q < 6; q++) coinIcon(P(X_COIN) + q * P(19), y + (h - P(19)) / 2, P(19), q < r->coins);
        int d = P(36), by = y + (h - d) / 2;
        roundButton(P(X_BTN), by, d, &g_artRound, 209, 233, 209, 281, r->out, 1, A_EMPTY_ROW, a);
        roundButton(P(X_BTN + 38), by, d, &g_artRound, 305, 89, 305, 185, !r->supply, 1, A_SUPPLY_ROW, a);
        roundButton(P(X_BTN + 76), by, d, &g_artSlots, 98, 146, 98, 194, r->note != NOTE_NONE, r->coins > 0, A_UNLOAD_ROW, a);
        hit(pad, y, in, h, A_ROW, a);
    }

    int inside = 0, lim = 0, way = 0, coins = 0;
    for (int i = 0; i < g_rows; i++) { inside += g_row[i].inside; lim += g_row[i].limit; way += g_row[i].linked - g_row[i].inside; coins += g_row[i].coins; }
    if (pages > 1) {
        wsprintfW(t, L"%d / %d", g_page + 1, pages);
        arrow(W - pad - P(104), y + P(4), P(24), 0, g_page > 0, A_PREV);
        label(g_font, W - pad - P(80), y, P(56), P(32), C_TEXT, DT_CENTER, t);
        arrow(W - pad - P(24), y + P(4), P(24), 1, g_page + 1 < pages, A_NEXT);
    }
    static const struct { const WCHAR* t[2]; int act; } all[5] = { { { L"Evacuate", L"Ewakuuj" }, A_EMPTY_ALL }, { { L"Man", L"Obsadź" }, A_MAN_ALL }, { { L"Unload Gold", L"Wyładuj złoto" }, A_UNLOAD_ALL },
                                                                { { L"Stop Coins", L"Wstrzymaj złoto" }, A_SUPPLY_OFF }, { { L"Allow Coins", L"Wznów złoto" }, A_SUPPLY_ON } };
    int bw = (in - 4 * P(6)) / 5;
    for (int i = 0; i < 5; i++) button(pad + i * (bw + P(6)), y + P(36), bw, P(28), all[i].t[LANG], all[i].act, -1);
    const WCHAR* tip = NULL;                            // what the button under the mouse does, else the totals
    if (g_hover) for (int i = 0; i < g_hits; i++) if (hot(g_hit[i].x, g_hit[i].y, g_hit[i].w, g_hit[i].h)) { tip = hint(g_hit[i].act, g_hit[i].arg); break; }
    if (!tip) { wsprintfW(t, TR(L"Buildings: %d     Soldiers: %d/%d     On the way: %d     Coins: %d", L"Budynki: %d     Żołnierze: %d/%d     W drodze: %d     Monety: %d"), g_rows, inside, lim, way, coins); tip = t; }
    label(g_font, pad + P(2), y, in - P(112), P(32), tip == t ? C_TEXT : C_TITLE, DT_LEFT | DT_END_ELLIPSIS, tip);

    GdiFlush();
    for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) { DWORD* q = &g_panel.px[j * g_panel.w + i]; *q = (*q & 0xFFFFFF) | (DWORD)g_alpha[j * W + i] << 24; }
}

// ring, number plate, digits and cursor for the marks on the map: 256 x 64
static void paintMarks(void) {
    HDC dc = g_marks.dc; WCHAR d[2] = { 0, 0 };
    ovFill(dc, 0, 0, 256, 64, 0);
    HPEN p = CreatePen(PS_SOLID, 3, RGB(255, 255, 255)); HGDIOBJ op = SelectObject(dc, p), ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Ellipse(dc, 2, 2, 94, 46); SelectObject(dc, op); SelectObject(dc, ob); DeleteObject(p);
    for (int i = 0; i < 10; i++) { d[0] = (WCHAR)('0' + i); ovText(dc, g_digits, 96 + i * 12, 0, 12, 20, RGB(255, 255, 255), DT_CENTER, d); }
    ovFill(dc, 100, 28, 8, 8, RGB(255, 255, 255));
    static const char* const arrow[16] = { "X", "XX", "XoX", "XooX", "XoooX", "XooooX", "XoooooX", "XooooooX", "XoooooooX", "XooooooooX", "XoooooXXXX", "XooXooX", "XoX XooX", "XX  XooX", "X    XooX", "     XXX" };
    GdiFlush();
    for (int i = 0; i < 256 * 64; i++) { DWORD c = g_marks.px[i] & 0xFF; g_marks.px[i] = c << 24 | 0xFFFFFF; }   // white, brightness as alpha
    for (int j = 0; j < 16; j++) for (int i = 0; arrow[j][i]; i++) if (arrow[j][i] != ' ') g_marks.px[(j + 26) * 256 + 120 + i] = arrow[j][i] == 'X' ? 0xFF101010 : 0xFFFFF4DC;
}
static void mark(IDirect3DDevice9* d, const Row* r, int number) {
    float s = (float)g_scale / 100.0f; int digits = number > 99 ? 3 : number > 9 ? 2 : 1; DWORD c = r->coins ? 0xFFFFC83C : 0xFFE8F0F8;
    ovQuad(d, &g_marks, r->sx - 48 * s, r->sy - 24 * s, 96 * s, 48 * s, 0, 0, 96, 48, c);
    float w = (digits * 11 + 10) * s, x = r->sx - w / 2, y = r->sy - r->rise - 48 * s;
    ovQuad(d, &g_marks, x - 1, y - 1, w + 2, 22 * s + 2, 102, 30, 4, 4, 0xFFC4924A);
    ovQuad(d, &g_marks, x, y, w, 22 * s, 102, 30, 4, 4, 0xF0132033);
    int div = digits == 3 ? 100 : digits == 2 ? 10 : 1;
    for (int i = 0; i < digits; i++, div /= 10) ovQuad(d, &g_marks, x + (4.5f + i * 11) * s, y + s, 12 * s, 20 * s, 96 + number / div % 10 * 12, 0, 12, 20, 0xFFFFE09A);
}

static u32 hashOf(void) {
    u32 h = 2166136261u; const u8* p;
#define MIX(v) do { u32 q = (u32)(v); h = (h ^ q) * 16777619u; h ^= h >> 13; } while (0)
    MIX(g_tab); MIX(g_toDepot); MIX(g_tribe); MIX(g_wholeMap); MIX(g_page); MIX(g_rows); MIX(g_hover); if (g_hover) { MIX(g_mx); MIX(g_my); }
    for (int i = 0; i < g_rows; i++) {
        Row* r = &g_row[i]; MIX(r->lo); MIX(r->kind); MIX(r->linked); MIX(r->coins); MIX(r->supply | r->out << 1 | r->upgrading << 2 | r->note << 3);
        for (p = (u8*)r->rank; p < (u8*)(r->rank + 5); p += 4) MIX(*(u32*)p);
    }
    return h;
}

static HWND gameWindow(void) { DWORD pid = 0; HWND h = GetForegroundWindow(); if (h) GetWindowThreadProcessId(h, &pid); return pid == GetCurrentProcessId() ? h : NULL; }

static void __cdecl draw(IDirect3DDevice9* dev, int sw, int sh) {
    int player; u8* w;
    g_sw = sw; g_sh = sh;
    if (!g_open || !(w = world(&player))) { g_hover = 0; return; }
    if (!g_panel.px) {
        if (!g_scale) g_scale = sh >= 2000 ? 175 : sh >= 1400 ? 135 : 100;
        while (g_scale > 70 && (P(W_BASE) > sw - 20 || P(HEAD + 68 + ROW_H * PAGE_ROWS + 80) > sh - 20)) g_scale -= 5;
        int full = P(HEAD + 68 + ROW_H * PAGE_ROWS + 80) + 16;
        g_alpha = artAlloc((P(W_BASE) + 1) * full);
        if (!g_alpha || !ovInit(&g_panel, P(W_BASE), full) || !ovInit(&g_marks, 256, 64)) { g_open = 0; return; }
        g_font = ovFontNamed(P(15), 0, g_face); g_bold = ovFontNamed(P(15), 1, g_face); g_small = ovFontNamed(P(13), 0, g_face); g_title = ovFontNamed(P(17), 1, g_face); g_digits = ovFont(17, 1);
        paintMarks();
    }
    g_tribe = AT(LOCAL_PLAYER(AT(GAME(), GAME_PLAYERS, u8*)), PLAYER_TRIBE, int);
    findIcons();
    collect(w, player, sw, sh);
    HWND wnd = gameWindow(); POINT c; RECT rc;
    g_hover = 0;
    if (wnd && GetCursorPos(&c) && ScreenToClient(wnd, &c) && GetClientRect(wnd, &rc) && rc.right > 0 && rc.bottom > 0) {
        g_mx = c.x * sw / rc.right; g_my = c.y * sh / rc.bottom;
        if (g_drag) { g_x = g_mx - g_dx; g_y = g_my - g_dy; }
        if (g_x > sw - 60) g_x = sw - 60;
        if (g_y > sh - 40) g_y = sh - 40;
        if (g_x < 0) g_x = 0;
        if (g_y < 0) g_y = 0;
        g_hover = g_drag || (g_mx >= g_x && g_my >= g_y && g_mx < g_x + g_w && g_my < g_y + g_h);
    }
    u32 h = hashOf();
    if (h != g_hash || g_panel.dev != dev) { paint(); if (ovUpload(&g_panel, dev, g_h)) g_hash = h; }
    if (g_marks.dev != dev) ovUpload(&g_marks, dev, 64);
    OvState st;
    if (g_panel.dev != dev || !ovBegin(dev, &st)) return;
    for (int i = g_rows - 1; i >= 0; i--) if (g_row[i].onScreen) mark(dev, &g_row[i], i + 1);
    ovQuad(dev, &g_panel, (float)g_x, (float)g_y, (float)g_w, (float)g_h, 0, 0, g_w, g_h, 0xFFFFFFFF);
    if (g_hover && g_drawCursor) ovQuad(dev, &g_marks, (float)g_mx, (float)g_my, 20, 36, 119, 25, 12, 20, 0xFFFFFFFF);
    ovEnd(dev, &st);
}

// ---- actions, between two frames ----
// the same steps as the game's own "next military building" key ('.'): move the camera there and open the window
static void showBuilding(u8* b) {
    u8* gui = ((u8* (*)(void))0x0047C4E0)(); u8* screen = gui ? AT(gui, GUI_SCREEN, u8*) : NULL; u8* view = AT(GAME(), GAME_VIEW, u8*);
    if (!screen || !view) return;
    int* pos = &AT(b, B_POS, int);
    ((void (THISCALL*)(u8*))0x005A4E20)(view);
    ((void (THISCALL*)(u8*, u8*))0x005A4F60)(view, b);
    ((void (THISCALL*)(u8*))0x0047A760)(gui);
    ((void (THISCALL*)(u8*))0x00615E30)(screen + SCREEN_CAMERA);
    ((void (THISCALL*)(u8*, int*))0x006182F0)(screen + SCREEN_CAMERA, pos);
    ((void (THISCALL*)(u8*, int*))0x00614710)(screen + SCREEN_SELECT, pos);
    ((void (THISCALL*)(u8*, int, u8*))0x0047ACD0)(gui, 0x17, screen);
}

static void unloadAll(void) {
    int before = g_uns;
    for (int i = 0; i < g_rows; i++) addUnload(&g_row[i]);
    if (g_uns == before && !g_uns) g_host->toast(TR(L"No coins to unload", L"Nie ma monet do wyładowania"));
}
static void switchAll(u32 type, int want) {
    int n = 0;
    for (int i = 0; i < g_rows; i++) n += addSwitch(&g_row[i], type, want);
    if (!n) g_host->toast(TR(L"These buildings are already set that way", L"Te budynki są już tak ustawione"));
    char a[80]; wsprintfA(a, "%s %d: %d buildings", type == CMD_COINS ? "coins" : "move out", want, n); g_host->log("garrison_panel", a);
}
static void saveInt(const WCHAR* key, int v) { WCHAR t[16]; wsprintfW(t, L"%d", v); WritePrivateProfileStringW(L"GarrisonPanel", key, t, g_host->ini); }
static void act(u8* w, int player, int a, int arg) {
    u8* b;
    switch (a) {
    case A_TAB: g_tab = arg; g_page = g_rows = g_hits = g_hash = 0; break;      // the list is read again in the next frame
    case A_SCOPE: g_wholeMap = !g_wholeMap; g_page = g_rows = g_hits = g_hash = 0; break;
    case A_TARGET: g_toDepot = !g_toDepot; WritePrivateProfileStringW(L"GarrisonPanel", L"UnloadTo", g_toDepot ? L"warehouse" : L"flag", g_host->ini); break;
    case A_CLOSE: g_open = 0; break;
    case A_PREV: if (g_page) g_page--; break;
    case A_NEXT: if ((g_page + 1) * PAGE_ROWS < g_rows) g_page++; break;
    case A_UNLOAD_ALL: unloadAll(); break;
    case A_UNLOAD_ROW: if (arg < g_rows) addUnload(&g_row[arg]); break;
    case A_SUPPLY_ON: switchAll(CMD_COINS, 1); break;
    case A_SUPPLY_OFF: switchAll(CMD_COINS, 0); break;
    case A_EMPTY_ALL: switchAll(CMD_MOVE_OUT, 1); break;
    case A_MAN_ALL: switchAll(CMD_MOVE_OUT, 0); break;
    case A_SUPPLY_ROW: if (arg < g_rows) addSwitch(&g_row[arg], CMD_COINS, !g_row[arg].supply); break;
    case A_EMPTY_ROW: if (arg < g_rows) addSwitch(&g_row[arg], CMD_MOVE_OUT, !g_row[arg].out); break;
    case A_ROW: if (arg < g_rows && mine(b = find(w, g_row[arg].lo, g_row[arg].hi), player)) showBuilding(b); break;
    }
}

static void __cdecl frame(void) {
    int player = -1; u8* w = world(&player); int fg = gameWindow() != NULL;
    if (w != g_lastWorld) { g_lastWorld = w; g_open = w && GetPrivateProfileIntW(L"GarrisonPanel", L"Open", 0, g_host->ini); g_uns = g_switches = g_rows = g_page = g_unDone = g_unNoRoad = 0; }
    int key = pressed(g_key) && s2_alone(g_host, g_key), down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0, click = down && !g_btn;
    g_btn = down;
    if (!down) {
        if (g_drag) { g_drag = 0; saveInt(L"X", g_x); saveInt(L"Y", g_y); }
        g_held = 0;
    }
    if (!w) return;
    if (endOpened() && g_open) g_open = g_hover = 0;            // the end of the game: do not cover its window; the key opens ours again
    if (fg) {
        if (key) { g_open = !g_open; g_rows = g_hits = g_hover = g_hash = 0; }
        if (click && g_open && g_hover) {
            int x = g_mx - g_x, y = g_my - g_y, i;
            g_held = 1;
            for (i = 0; i < g_hits; i++) if (x >= g_hit[i].x && y >= g_hit[i].y && x < g_hit[i].x + g_hit[i].w && y < g_hit[i].y + g_hit[i].h) break;
            if (i < g_hits) act(w, player, g_hit[i].act, g_hit[i].arg);
            else if (y < P(HEAD)) { g_drag = 1; g_dx = x; g_dy = y; }
        }
    }
    runSwitches(w, player);
    runUnload(w, player);
}
static int __cdecl mouseIsOurs(void) { return (g_open && g_hover) || g_held; }

__declspec(dllexport) int __cdecl S2ModInit(const S2Host* host) {
    WCHAR v[16], path[MAX_PATH]; int n;
    g_host = host; endInit(host);
    langInit(host); if (host->apiVersion != S2_API_VERSION || !GetPrivateProfileIntW(L"GarrisonPanel", L"Enabled", 1, host->ini)) return 0;
    for (int i = 0; i < (int)(sizeof(SIGS) / sizeof(SIGS[0])); i++)
        if (!host->sameBytes(SIGS[i].addr, SIGS[i].bytes, SIGS[i].len)) { char t[120]; wsprintfA(t, "game code differs: %s", SIGS[i].name); host->log("garrison_panel", t); return 0; }
    g_scale = GetPrivateProfileIntW(L"GarrisonPanel", L"Scale", 0, host->ini);
    if (g_scale && (g_scale < 70 || g_scale > 250)) g_scale = 0;
    g_x = GetPrivateProfileIntW(L"GarrisonPanel", L"X", 24, host->ini);
    g_y = GetPrivateProfileIntW(L"GarrisonPanel", L"Y", 96, host->ini);
    GetPrivateProfileStringW(L"GarrisonPanel", L"Key", L"NUM1", v, 16, host->ini);
    g_key = s2_key(v, VK_NUMPAD1);
    GetPrivateProfileStringW(L"GarrisonPanel", L"Font", L"Palatino Linotype", g_face, LF_FACESIZE, host->ini);
    GetPrivateProfileStringW(L"GarrisonPanel", L"UnloadTo", L"flag", v, 16, host->ini);
    g_toDepot = lstrcmpiW(v, L"warehouse") == 0;
    // with the patch's CursorFix the game paints its own cursor, which our window would cover
    lstrcpynW(path, host->modDir, MAX_PATH - 12); n = lstrlenW(path) - 1;
    while (n > 0 && path[n - 1] != '\\') n--;
    lstrcpyW(path + n, L"d3d9.ini");
    GetPrivateProfileStringW(L"Game", L"CursorFix", L"off", v, 16, path);
    int fix = lstrcmpiW(v, L"on") == 0 || lstrcmpiW(v, L"true") == 0;
    g_drawCursor = GetPrivateProfileIntW(L"GarrisonPanel", L"DrawCursor", fix, host->ini);
    host->onFrame(frame); host->onDraw(draw); host->onCommand(command); host->onMouse(mouseIsOurs);
    char t[60]; wsprintfA(t, "ready, key %d", g_key); host->log("garrison_panel", t);
    return 1;
}
