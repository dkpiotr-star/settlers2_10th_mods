// Mod: a window with two pages. "Advice": which workshops stand still, for want of what, and what helps: another
// producer, people, or better roads. "Deposits": what is left for each of your mines and fishers, the poorest first,
// with a click to go there and a button to pull down what is exhausted.
//
// It reads what your buildings do. Pulling down is the game's own command (0x20003), as from the building's window, so
// it works in network games also when the other players do not have the mod.
// Licence: GPL-3.0-or-later
#include "panel.h"
#include "sigs_economy.h"
S2_RUNTIME
#include "lang.h"

#define CMD_DESTROY  CMD_NO(0x03)
#define B_WORKER     0xB8
#define B_RUNNING    0x260
#include "hasall.h"        // HAS_ALL: somebody works there, it is not stopped and has its goods
#define TYPE_RADIUS  0xC8
#define PLAYER_STOCK 0x114
#define IN_STOCK(p, g) (((int (THISCALL*)(u8*, const u32*))0x004621E0)((p) + PLAYER_STOCK, &(u32){ (g) }))
#define SECONDS()    AT(GAME(), GAME_SECONDS, float)
#define MAP_W        (*(int*)0x006C0BF0)
#define MAP_H        (*(int*)0x006C0BF4)
#define STEP(p, dir) (((void (THISCALL*)(int*, int, int, int))0x00539240)((p), (dir), 1, 0))
#define DISTANCE(a, b) (((int (THISCALL*)(const int*, const int*))0x00539150)((a), (b)))
#define WALKABLE(p)  (((int (THISCALL*)(u8*, const int*))0x00467D30)(AT(GAME(), 0x24, u8*), (p)))
#define COIN 0x499D4C63u
#define SWORD 0xA8483903u
#define BEER 0x58647DA3u
#define GOLD 0x4F41C633u
#define COAL 0x7068DCD3u
#define IRON 0x8198BF23u
#define ORE 0xEC5020BEu
#define WOOD 0xCD6EC133u
#define BOARDS 0xC5C945A3u
#define STONE 0x55E952D3u
#define FISH 0x4012E5A3u
#define MEAT 0xAD0D6C63u
#define BREAD 0x90AB8923u
#define FLOUR 0xE70C72D3u
#define GRAIN 0x17626A03u
#define PIG 0xBB5D0683u
#define WATER 0xA9676263u
#define FOOD 0x65CD3AFEu
enum { K_SAW, K_MILL, K_BAKERY, K_BREWERY, K_PIG, K_DONKEY, K_BUTCHER, K_SMELT, K_MINT, K_SMITH, K_LOCK, K_COAL, K_GOLD, K_ORE, K_GRANITE, WORKS, K_CUTTER = WORKS, K_FARM, K_SPRING, K_FISHER, K_HUNTER, K_PIT, KINDS };
static const struct { u32 id; const WCHAR *one[2], *many[2]; u32 need[2], makes; } KIND[KINDS] = {
    { 0x918FF373, { L"sawmill", L"Tartak" }, { L"Sawmills", L"Tartaki" }, { WOOD }, BOARDS }, { 0xF7E2ED93, { L"mill", L"Młyn" }, { L"Mills", L"Młyny" }, { GRAIN }, FLOUR }, { 0x0AF7BB13, { L"bakery", L"Piekarnia" }, { L"Bakeries", L"Piekarnie" }, { FLOUR, WATER }, BREAD },
    { 0xFBCA3A8E, { L"brewery", L"Browar" }, { L"Breweries", L"Browary" }, { GRAIN, WATER }, BEER }, { 0xA6C72EDE, { L"pig farm", L"Hodowla świń" }, { L"Pig farms", L"Hodowle świń" }, { GRAIN, WATER }, PIG }, { 0x1F0FCD1E, { L"donkey farm", L"Hodowla osłów" }, { L"Donkey farms", L"Hodowle osłów" }, { GRAIN, WATER }, 0 },
    { 0x5C5E9743, { L"slaughterhouse", L"Rzeźnia" }, { L"Slaughterhouses", L"Rzeźnie" }, { PIG }, MEAT }, { 0x154551B3, { L"smeltery", L"Huta" }, { L"Smelteries", L"Huty" }, { ORE, COAL }, IRON }, { 0xBC203663, { L"mint", L"Mennica" }, { L"Mints", L"Mennice" }, { GOLD, COAL }, COIN },
    { 0xB779AB83, { L"smithy", L"Kuźnia" }, { L"Smithies", L"Kuźnie" }, { IRON, COAL }, SWORD }, { 0xFAADA31E, { L"locksmith", L"Odlewnia" }, { L"Locksmiths", L"Odlewnie" }, { IRON, BOARDS }, 0 },
    { 0x9B027DAE, { L"coal mine", L"Kopalnia węgla" }, { L"Coal mines", L"Kopalnie węgla" }, { FOOD }, COAL }, { 0x154C1DAE, { L"gold mine", L"Kopalnia złota" }, { L"Gold mines", L"Kopalnie złota" }, { FOOD }, GOLD }, { 0x18282BD3, { L"iron mine", L"Kopalnia żelaza" }, { L"Iron mines", L"Kopalnie żelaza" }, { FOOD }, ORE }, { 0x6222A09E, { L"granite mine", L"Kopalnia kamienia" }, { L"Granite mines", L"Kopalnie kamienia" }, { FOOD }, STONE },
    { 0x5A926FA3, { L"woodcutter", L"Chata drwala" }, { L"Woodcutters", L"Chaty drwali" }, { 0 }, WOOD }, { 0x07F63873, { L"farm", L"Farma" }, { L"Farms", L"Farmy" }, { 0 }, GRAIN }, { 0xC2C7C303, { L"well", L"Studnia" }, { L"Wells", L"Studnie" }, { 0 }, WATER }, { 0x3EF3BC43, { L"fisher", L"Chata rybaka" }, { L"Fishers", L"Chaty rybaków" }, { 0 }, FISH },
    { 0x3C10E223, { L"hunter", L"Chata myśliwego" }, { L"Hunters", L"Chaty myśliwych" }, { 0 }, MEAT }, { 0x043185F3, { L"quarry", L"Kamieniołom" }, { L"Quarries", L"Kamieniołomy" }, { 0 }, STONE } };
static const struct { u32 id; const WCHAR* name[2]; int col, row; } GOOD[] = {      // in Polish as the answer to "czekają na" (wait for)
    { WOOD, { L"wood", L"pnie" }, 0, 0 }, { BOARDS, { L"boards", L"deski" }, 1, 0 }, { STONE, { L"stone", L"kamień" }, 2, 0 }, { PIG, { L"pigs", L"świnie" }, 3, 0 }, { GRAIN, { L"grain", L"zboże" }, 4, 0 }, { FLOUR, { L"flour", L"mąkę" }, 5, 0 }, { FISH, { L"fish", L"ryby" }, 6, 0 }, { WATER, { L"water", L"wodę" }, 9, 0 },
    { ORE, { L"iron ore", L"rudę żelaza" }, 1, 1 }, { GOLD, { L"gold", L"złoto" }, 2, 1 }, { COAL, { L"coal", L"węgiel" }, 3, 1 }, { IRON, { L"iron", L"żelazo" }, 4, 1 }, { FOOD, { L"food", L"pożywienie" }, 2, 3 } };

static const struct { int kind; u32 id; const WCHAR* name[2]; } TOOL[] = {      // jobs.lua: what the worker needs
    { K_SAW, 0x3788FFC3, { L"saw", L"piła" } }, { K_BAKERY, 0xC2049323, { L"rolling pin", L"wałek" } }, { K_BUTCHER, 0xF2B7453E, { L"cleaver", L"tasak" } }, { K_SMELT, 0xED76AE73, { L"crucible", L"kocioł" } }, { K_MINT, 0xED76AE73, { L"crucible", L"kocioł" } },
    { K_SMITH, 0x69C15033, { L"hammer", L"młot" } }, { K_LOCK, 0x6CC2D2D3, { L"tongs", L"szczypce" } }, { K_COAL, 0x45D899E3, { L"pickaxe", L"kilof" } }, { K_GOLD, 0x45D899E3, { L"pickaxe", L"kilof" } }, { K_ORE, 0x45D899E3, { L"pickaxe", L"kilof" } }, { K_GRANITE, 0x45D899E3, { L"pickaxe", L"kilof" } },
    { K_CUTTER, 0xE1281613, { L"axe", L"siekiera" } }, { K_FARM, 0x1CEACD43, { L"scythe", L"kosa" } }, { K_FISHER, 0xF3F3DCC3, { L"fishing rod", L"wędka" } }, { K_HUNTER, 0x79F34393, { L"bow", L"włócznia" } }, { K_PIT, 0x45D899E3, { L"pickaxe", L"kilof" } } };
enum { A_PAGE = 10, A_GO, A_DESTROY, A_CLEAR, A_SCROLL };
#define MAX_PLACES 200
#define ROWS 12
static const S2Host* g_host; static u8* g_world; static int g_player = -1, g_page, g_first, g_test; static float g_next; static DWORD g_sure; static u32 g_sureId;
static float g_all[KINDS], g_nobody[KINDS], g_miss[KINDS][2]; static int g_n[KINDS], g_rested[KINDS], g_left[KINDS], g_seen;
static struct { u32 lo, hi; int kind, left; } g_place[MAX_PLACES]; static int g_places, g_empty;
static struct { int kind, need, share; WCHAR what[70], help[90]; } g_say[WORKS * 3]; static int g_says;

static int done(const u8* b) { return AT(b, B_WORK_A, float) <= 0.0f && AT(b, B_WORK_B, float) <= 0.0f; }
static int kindOf(const u8* b) { u8* t = AT(b, B_TYPE, u8*); if (t) for (int k = 0; k < KINDS; k++) if (KIND[k].id == AT(t, TYPE_ID, u32)) return k; return -1; }
static int goodAt(u32 id) { for (int i = 0; i < (int)(sizeof(GOOD) / sizeof(GOOD[0])); i++) if (GOOD[i].id == id) return i; return 0; }
static int inStock(u8* pl, u32 g) { return g == FOOD ? IN_STOCK(pl, FISH) + IN_STOCK(pl, MEAT) + IN_STOCK(pl, BREAD) : IN_STOCK(pl, g); }
static int has(u8* b, u32 g) { return g == FOOD ? STOCK_COUNT(b, &(u32){ FISH }) + STOCK_COUNT(b, &(u32){ MEAT }) + STOCK_COUNT(b, &(u32){ BREAD }) + STOCK_COUNT(b, &(u32){ FOOD }) : STOCK_COUNT(b, &(u32){ g }); }

// what lies in reach: a mine takes from all fields within its radius, a fisher from the water beside every field he can walk to
#define MAX_R 20
#define SIDE  (2 * MAX_R + 5)
static int reach(u8* b, int k) {
    static u8 seen[SIDE][SIDE], got[SIDE][SIDE]; static int queue[SIDE * SIDE][2]; int n = 0, sum = 0, r = AT(AT(b, B_TYPE, u8*), TYPE_RADIUS, int), fisher = k == K_FISHER; u32 good = KIND[k].makes;
    u8* map = AT(GAME(), 0x34, u8*); const u32* state = AT(AT(map, 0x18, u8*), 0x0C, u32*); const int* res = AT(AT(map, 0x30, u8*), 0x14, int*);
    int at[2] = { AT(b, B_POS, int), AT(b, B_POS + 4, int) }; if (fisher) STEP(at, 1);
    if (r > MAX_R) r = MAX_R;
    if (!state || !res || r < 1) return 0;
    memset(seen, 0, sizeof(seen)); memset(got, 0, sizeof(got)); int x0 = at[0] - SIDE / 2, y0 = at[1] - SIDE / 2;
    queue[n][0] = at[0]; queue[n++][1] = at[1]; seen[SIDE / 2][SIDE / 2] = 1;
    for (int i = 0; i < n; i++) {
        int shore = !fisher || (state[queue[i][1] * MAP_W + queue[i][0]] >> 3 & 1);
        for (int d = -1; d < 6; d++) {
            int p[2] = { queue[i][0], queue[i][1] }; if (d >= 0) STEP(p, d);
            int x = p[0] - x0, y = p[1] - y0; if (p[0] < 0 || p[1] < 0 || p[0] >= MAP_W || p[1] >= MAP_H || x < 0 || y < 0 || x >= SIDE || y >= SIDE) continue;
            const int* f = res + 2 * (p[1] * MAP_W + p[0]);
            if ((fisher ? shore : d < 0) && !got[y][x] && (u32)f[1] == good && f[0] > 0) { got[y][x] = 1; sum += f[0]; }
            if (d < 0 || seen[y][x] || DISTANCE(at, p) > r || (fisher && !WALKABLE(p))) continue;
            seen[y][x] = 1; queue[n][0] = p[0]; queue[n++][1] = p[1];
        }
    }
    return sum;
}
static int producer(u32 g) { for (int k = 0; k < KINDS; k++) if (KIND[k].makes == g && k != K_GRANITE) return k; return -1; }
// The advice names the keys of other windows as "Num 5"; when s2mods.ini gives a window another key, say that one.
static void keyNames(WCHAR* t, int room) {
    static const WCHAR* SECTION[10] = { L"Site", L"GarrisonPanel", L"Production", L"Roads", L"Presets", L"Traffic", L"Economy", L"Stock", L"Tools", L"Stats" }; static WCHAR name[10][8]; static int known;
    if (!known) { known = 1; for (int i = 0; i < 10; i++) { WCHAR d[8]; wsprintfW(d, L"NUM%d", i); GetPrivateProfileStringW(SECTION[i], L"Key", d, name[i], 8, g_host->ini); } }
    for (int i = 0; t[i]; i++) {
        if (t[i] != 'N' || t[i + 1] != 'u' || t[i + 2] != 'm' || t[i + 3] != ' ' || t[i + 4] < '0' || t[i + 4] > '9') continue;
        const WCHAR* k = name[t[i + 4] - '0']; WCHAR rest[90], put[20];
        if (!k[0]) continue;
        if (k[1] && (k[0] | 32) == 'n') { t[i + 4] = k[3]; continue; }
        lstrcpynW(rest, t + i + 5, 90); wsprintfW(put, k[1] ? L"%s" : TR(L"key %s", L"klaw. %s"), k);
        if (i + lstrlenW(put) + lstrlenW(rest) >= room) return;
        lstrcpyW(t + i, put); lstrcatW(t + i, rest); i += lstrlenW(put) - 1;
    }
}
static void advise(u8* pl) {
    g_says = 0; int pl_ = LANG;
    for (int k = 0; k < WORKS; k++) for (int i = 0; i < 2; i++) {
        u32 g = KIND[k].need[i]; if (!g || !g_n[k] || g_all[k] < 0.1f) continue;
        int share = (int)(g_miss[k][i] / g_all[k] * 100 + 0.5f); if (share < 25) continue;
        int stock = inStock(pl, g), p = g == FOOD ? K_FISHER : producer(g), have = p < 0 ? 0 : g_n[p], at = g_says++; const WCHAR* name = GOOD[goodAt(g)].name[pl_];
        while (at > 0 && g_say[at - 1].share < share) { g_say[at] = g_say[at - 1]; at--; }
        g_say[at].kind = k; g_say[at].need = goodAt(g); g_say[at].share = share;
        wsprintfW(g_say[at].what, TR(L"%s wait for %s, %d%% of the time", L"%s czekają na %s, %d%% czasu"), KIND[k].many[pl_], name, share);
        WCHAR* h = g_say[at].help;
        if (stock >= 5) wsprintfW(h, TR(L"%d in the warehouses: check roads (Num 5) and priorities (Num 4)", L"W spichlerzach: %d. Sprawdź drogi (Num 5), priorytety (Num 4)"), stock);
        else if (g == FOOD) lstrcpyW(h, TR(L"Build another fisher, hunter, bakery or slaughterhouse", L"Postaw chatę rybaka lub myśliwego, piekarnię albo rzeźnię"));
        else if (p < 0) h[0] = 0;
        else if (!have) wsprintfW(h, TR(L"You have no %s: build one", L"Nie masz takiego budynku, postaw go: %s"), KIND[p].one[pl_]);
        else if (g_rested[p]) { if (pl_) wsprintfW(h, L"%s: stoi %d z %d, włącz je", KIND[p].many[pl_], g_rested[p], have); else wsprintfW(h, L"%d of %d %s are stopped: start them", g_rested[p], have, KIND[p].many[0]); }
        else if (p >= K_COAL && p <= K_GRANITE && g_left[p] < 10 * have) wsprintfW(h, TR(L"%s are nearly empty: look for a new deposit", L"%s są prawie puste: poszukaj nowego złoża"), KIND[p].many[pl_]);
        else if (p < WORKS && g_miss[p][0] + g_miss[p][1] > 0.4f * g_all[p]) wsprintfW(h, TR(L"%s wait too: help them first", L"%s też czekają: najpierw pomóż im"), KIND[p].many[pl_]);
        else if (g_nobody[p] > 0.4f * g_all[p]) wsprintfW(h, TR(L"%s have no workers: order tools (Num 8)", L"%s bez pracowników: zamów narzędzia (Num 8)"), KIND[p].many[pl_]);
        else wsprintfW(h, TR(L"Build another %s (you have %d)", L"Postaw kolejny budynek: %s (masz %d)"), KIND[p].one[pl_], have);
    }
    for (int k = 0; k < KINDS && g_says < WORKS * 3 - 1; k++) if (g_n[k] && g_all[k] > 0.1f && g_nobody[k] > 0.3f * g_all[k]) {
        int at = g_says++; g_say[at].kind = k; g_say[at].need = -1; g_say[at].share = 0; wsprintfW(g_say[at].what, TR(L"%s have nobody to work there", L"%s nie mają pracowników"), KIND[k].many[pl_]); const WCHAR* tool = NULL; int have = 0; for (int i = 0; i < (int)(sizeof(TOOL) / sizeof(TOOL[0])); i++) if (TOOL[i].kind == k) { tool = TOOL[i].name[pl_]; have = IN_STOCK(pl, TOOL[i].id); }
        if (tool && !have) wsprintfW(g_say[at].help, TR(L"Order the tool: %s (Num 8)", L"Zamów narzędzie: %s (Num 8)"), tool); else lstrcpyW(g_say[at].help, TR(L"The worker cannot get there: look at the road", L"Pracownik nie może tam dojść: sprawdź drogę"));
    }
    for (int i = 0; i < g_says; i++) keyNames(g_say[i].help, 90);
}
static void look(u8* w, u8* pl) {
    int nobody[KINDS] = { 0 }, miss[KINDS][2] = { { 0 } }; float share = g_seen++ < 1 ? 1.0f : 0.03f;       // the mean of about the last two minutes
    memset(g_n, 0, sizeof(g_n)); memset(g_rested, 0, sizeof(g_rested)); memset(g_left, 0, sizeof(g_left)); g_places = g_empty = 0;
    for (u8** q = AT(w, 0x08, u8**); q != AT(w, 0x0C, u8**); q++) {
        int k; if (AT(*q, B_PLAYER, u8*) != pl || !done(*q) || (k = kindOf(*q)) < 0) continue;
        int runs = AT(*q, B_RUNNING, u8) != 0; g_n[k]++; g_rested[k] += !runs;
        if (!AT(*q, B_WORKER, u32)) nobody[k]++; else if (runs && k < WORKS && !HAS_ALL(*q)) for (int i = 0; i < 2; i++) if (KIND[k].need[i] && !has(*q, KIND[k].need[i])) miss[k][i]++;
        if (((k >= K_COAL && k <= K_GRANITE) || k == K_FISHER) && g_places < MAX_PLACES) {
            int left = reach(*q, k), at = g_places++; while (at > 0 && g_place[at - 1].left > left) { g_place[at] = g_place[at - 1]; at--; }
            g_place[at].lo = AT(*q, B_ID_LO, u32); g_place[at].hi = AT(*q, B_ID_HI, u32); g_place[at].kind = k; g_place[at].left = left; g_left[k] += left; g_empty += !left && k != K_FISHER;
        }
    }
    for (int k = 0; k < KINDS; k++) { g_all[k] += (g_n[k] - g_all[k]) * share; g_nobody[k] += (nobody[k] - g_nobody[k]) * share; for (int i = 0; i < 2; i++) g_miss[k][i] += (miss[k][i] - g_miss[k][i]) * share; }
    advise(pl); if (g_first > g_places - ROWS) g_first = g_places > ROWS ? g_places - ROWS : 0;
}
static u8* find(int i) { UniqueId id = { 0, 0, g_place[i].lo, g_place[i].hi }; return i < g_places && g_world ? FIND_BUILDING(g_world, &id) : NULL; }
static void show(u8* b) {                               // as the game's own key "next military building": camera there, window open
    u8* gui = ((u8* (*)(void))0x0047C4E0)(); u8* screen = gui ? AT(gui, GUI_SCREEN, u8*) : NULL; u8* view = AT(GAME(), GAME_VIEW, u8*); int* pos = &AT(b, B_POS, int); if (!screen || !view) return;
    ((void (THISCALL*)(u8*))0x005A4E20)(view); ((void (THISCALL*)(u8*, u8*))0x005A4F60)(view, b); ((void (THISCALL*)(u8*))0x0047A760)(gui); ((void (THISCALL*)(u8*))0x00615E30)(screen + SCREEN_CAMERA);
    ((void (THISCALL*)(u8*, int*))0x006182F0)(screen + SCREEN_CAMERA, pos); ((void (THISCALL*)(u8*, int*))0x00614710)(screen + SCREEN_SELECT, pos); ((void (THISCALL*)(u8*, int, u8*))0x0047ACD0)(gui, 0x17, screen);
}
static void destroy(u32 lo, u32 hi) { struct { u32 v, type, id, slot, lo, hi; } c = { 0x00662FC8, CMD_DESTROY, NET_SENDER_ID(NET()), NET_SLOT(NET()), lo, hi }; NET_SEND(NET(), &c); }

static u32 hash(void) {
    u32 h = 2166136261u ^ g_page ^ g_first << 4 ^ g_says << 8 ^ g_empty << 16 ^ (GetTickCount() - g_sure < 4000 ? 0x80000000u ^ g_sureId : 0);
    for (int i = 0; i < g_says; i++) for (const WCHAR* c = g_say[i].what; *c; c++) h = (h ^ *c) * 16777619u;
    for (int i = 0; i < g_says; i++) for (const WCHAR* c = g_say[i].help; *c; c++) h = (h ^ *c) * 16777619u;
    for (int i = 0; i < g_places; i++) h = ((h ^ g_place[i].lo) * 16777619u ^ (u32)g_place[i].left) * 16777619u;
    return h;
}
static int paint(void) {
    int pad = P(PAD), in = P(pn.baseW) - 2 * pad, y = P(HEAD + 8), sure = GetTickCount() - g_sure < 4000; WCHAR t[120];
    for (int p = 0; p < 2; p++) { int x = pad + p * P(124); pnSlot(x, y, P(118), P(28), g_page == p); pnText(pn.bold, x, y, P(118), P(27), g_page == p ? C_TITLE : C_DIM, DT_CENTER, p ? TR(L"Deposits", L"Złoża") : TR(L"Advice", L"Porady")); pnHit(x, y, P(118), P(28), A_PAGE, p, NULL); }
    if (g_page && g_empty) { wsprintfW(t, sure && !g_sureId ? TR(L"Really? Click again", L"Na pewno? Kliknij") : TR(L"Pull down %d empty", L"Zburz puste: %d"), g_empty); pnButton(pad + in - P(170), y, P(170), P(27), t, A_CLEAR, 0, TR(L"All mines with nothing left. Fishers stay, fish can grow back", L"Wszystkie wyczerpane kopalnie. Rybacy zostają, ryby mogą wrócić")); }
    y += P(36);
    if (!g_page) {
        int n = g_says < 9 ? g_says : 9;
        for (int i = 0; i < n; i++, y += P(46)) {
            pnRow(pad, y, in, P(44)); if (g_say[i].need >= 0) pnGood(GOOD[g_say[i].need].col, GOOD[g_say[i].need].row, pad + P(4), y + P(5), P(34), 255);
            pnText(pn.bold, pad + P(46), y + P(2), in - P(50), P(21), g_say[i].share >= 60 ? C_WARN : C_TEXT, DT_LEFT | DT_END_ELLIPSIS, g_say[i].what);
            pnText(pn.font, pad + P(46), y + P(21), in - P(50), P(21), C_TITLE, DT_LEFT | DT_END_ELLIPSIS, g_say[i].help);
        }
        if (!n) { pnText(pn.font, pad, y, in, P(44), C_DIM, DT_CENTER, TR(L"All workshops have what they need", L"Wszystkie warsztaty mają to, czego potrzebują")); y += P(46); }
        return (y * 100 + pn.scale - 1) / pn.scale + 16;
    }
    for (int i = g_first; i < g_places && i < g_first + ROWS; i++, y += P(30)) {
        int k = g_place[i].kind, h = P(28), ask = sure && g_sureId == g_place[i].lo; int o = goodAt(KIND[k].makes);
        pnRow(pad, y, in, h); pnGood(GOOD[o].col, GOOD[o].row, pad + P(4), y + P(1), P(26), 255);
        lstrcpyW(t, LANG ? KIND[k].one[1] : KIND[k].many[0]); int l = lstrlenW(t); if (!LANG && l && t[l - 1] == 's') t[l - 1] = 0;
        pnText(pn.bold, pad + P(40), y, P(150), h, C_TEXT, DT_LEFT, t);
        if (g_place[i].left) wsprintfW(t, TR(L"%d left", L"zostało %d"), g_place[i].left); else lstrcpyW(t, k == K_FISHER ? TR(L"no fish now", L"teraz brak ryb") : TR(L"exhausted", L"wyczerpana"));
        pnText(pn.bold, pad + P(190), y, P(130), h, g_place[i].left < 10 ? C_WARN : C_DIM, DT_LEFT, t);
        pnButton(pad + in - P(170), y + P(2), P(60), h - P(4), TR(L"Show", L"Pokaż"), A_GO, i, TR(L"Go there and open its window", L"Przejdź tam i otwórz okno budynku"));
        pnButton(pad + in - P(106), y + P(2), P(102), h - P(4), ask ? TR(L"Really?", L"Na pewno?") : TR(L"Pull down", L"Zburz"), A_DESTROY, i, TR(L"Click twice to pull it down", L"Kliknij dwa razy, aby zburzyć"));
    }
    if (!g_places) { pnText(pn.font, pad, y, in, P(30), C_DIM, DT_CENTER, TR(L"No mines or fishers yet", L"Nie masz jeszcze kopalń ani rybaków")); y += P(30); }
    if (g_places > ROWS) {
        pnArrow(pad + in / 2 - P(70), y + P(4), P(20), 0, g_first > 0, A_SCROLL | ACT_REPEAT, -1, NULL); pnArrow(pad + in / 2 + P(50), y + P(4), P(20), 1, g_first + ROWS < g_places, A_SCROLL | ACT_REPEAT, 1, NULL);
        wsprintfW(t, TR(L"%d \u2013 %d of %d", L"%d \u2013 %d z %d"), g_first + 1, g_first + ROWS, g_places); pnText(pn.small, pad + in / 2 - P(50), y + P(4), P(100), P(20), C_DIM, DT_CENTER, t); y += P(28);
    }
    return (y * 100 + pn.scale - 1) / pn.scale + 16;
}
static void act(int a, int arg) {
    int again = GetTickCount() - g_sure < 4000; u8* b;
    if (a == A_PAGE) g_page = arg;
    if (a == A_GO && (b = find(arg)) != NULL) show(b);
    if (a == A_SCROLL) { g_first += arg; if (g_first > g_places - ROWS) g_first = g_places - ROWS; if (g_first < 0) g_first = 0; }
    if (a == A_DESTROY && arg < g_places) { if (again && g_sureId == g_place[arg].lo) { destroy(g_place[arg].lo, g_place[arg].hi); g_sure = 0; g_next = 0; } else { g_sure = GetTickCount(); g_sureId = g_place[arg].lo; } }
    if (a == A_CLEAR) { if (again && !g_sureId) { for (int i = 0; i < g_places; i++) if (!g_place[i].left && g_place[i].kind != K_FISHER) destroy(g_place[i].lo, g_place[i].hi); g_sure = 0; g_next = 0; } else { g_sure = GetTickCount(); g_sureId = 0; } }
}
static void __cdecl frame(void) {
    u8* w = pnFrame(); if (w != g_world || g_player != pn.player) { g_world = w; g_player = pn.player; g_next = 0; g_seen = 0; g_says = g_places = g_first = 0; g_sure = GetTickCount() - 9999; memset(g_all, 0, sizeof(g_all)); memset(g_nobody, 0, sizeof(g_nobody)); memset(g_miss, 0, sizeof(g_miss)); }
    if (!w || !AT(GAME(), 0x58, u8*)) return;
    if (g_test == 2) g_page = GetTickCount() / 1000 & 1;                                  // for tests: both pages in turn
    float now = SECONDS(); if (now < 1.0f || (now < g_next && g_next - now < 10.0f)) return;

    g_next = now + 4.0f; look(w, LOCAL_PLAYER(AT(GAME(), GAME_PLAYERS, u8*)));
    if (g_test == 3 && now > 1500) { static int c; if (c < 2 && g_places) { char t[90]; g_host->log("economy", "click on Pull down"); act(A_DESTROY, 0); c++; wsprintfA(t, "before: %d places, first id %X", g_places, g_place[0].lo); g_host->log("economy", t); } else if (c++ == 4) { char t[90]; wsprintfA(t, "after: %d places, first id %X", g_places, g_place[0].lo); g_host->log("economy", t); } }     // for tests
    if (g_test) { static int last; int m = (int)now / 600; if (m != last) { last = m; char t[300]; for (int i = 0; i < g_says; i++) { wsprintfA(t, "%d min: %S | %S", m * 10, g_say[i].what, g_say[i].help); g_host->log("economy", t); } int n = wsprintfA(t, "%d places, %d empty, left:", g_places, g_empty); for (int i = 0; i < g_places && i < 20; i++) n += wsprintfA(t + n, " %S %d", KIND[g_place[i].kind].one[0], g_place[i].left); g_host->log("economy", t); } }
}
__declspec(dllexport) int __cdecl S2ModInit(const S2Host* host) {
    g_host = host;
    langInit(host); if (host->apiVersion != S2_API_VERSION || !GetPrivateProfileIntW(L"Economy", L"Enabled", 1, host->ini)) return 0;
    for (int i = 0; i < (int)(sizeof(SIGS) / sizeof(SIGS[0])); i++)
        if (!host->sameBytes(SIGS[i].addr, SIGS[i].bytes, SIGS[i].len)) { char t[120]; wsprintfA(t, "game code differs: %s", SIGS[i].name); host->log("economy", t); return 0; }
    pn.title[0] = L"Economy"; pn.title[1] = L"Gospodarka"; pn.baseW = 520; pn.baseH = 520; pn.paint = paint; pn.hash = hash; pn.act = act;
    pnInit(host, "economy", L"Economy", L"NUM6", VK_NUMPAD6, 100, 160);
    pn.startOpen = GetPrivateProfileIntW(L"Economy", L"Open", 0, host->ini); g_page = GetPrivateProfileIntW(L"Economy", L"Page", 0, host->ini) & 1; g_test = GetPrivateProfileIntW(L"Economy", L"Log", 0, host->ini);
    host->onFrame(frame); host->log("economy", "ready");
    return 1;
}
