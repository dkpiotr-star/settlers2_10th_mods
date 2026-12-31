static int rankGood(int r);
#define STOCK_COUNT_(b, g) (((int (THISCALL*)(u8*, const u32*))0x004621E0)((b) + B_DEPOT_STOCK, &(u32){ (g) }))
#ifndef SEA_LOG
#define SEA_LOG 0                                           // 1: every ten minutes what each player has at sea
#endif
// ---- the sea: harbours, ships, expeditions ----
// GAME+0x34 -> +0x2C: +0x1C a number for each field, +0x2C one record of 0x40 bytes for each number: +8 water?, +0xC the number of the land or water beside it,
// +0x24 the places for harbours (x, y). Ships: GAME+0x4C -> +0x18.
enum { SHIP_WORK_A = 0x40, SHIP_WORK_B = 0x44, SHIP_POS = 0x54, SHIP_MOVES = 0x70, SHIP_TARGET = 0x108, SHIP_EXPEDITION = 0x118, SHIP_WAY = 0x140, SHIP_ON_EXPEDITION = 0x148, SHIP_PLACES = 0x14C,
       H_EXPEDITION = 0x460, H_EXPEDITION_STEP = 0x468 };
static u8* parts(void) { return AT(AT(GAME(), 0x34, u8*), 0x2C, u8*); }
static int partOf(int x, int y) { return AT(parts(), 0x1C, int*)[y * *(int*)0x006C0BF0 + x]; }
static u8* part(int n) { return AT(parts(), 0x2C, u8*) + n * 0x40; }
static int isOverseas(u8* a, const int* at) { return partOf(at[0], at[1]) != AT(a, 0x90, int); }
static int partCount(void) { return (int)(AT(parts(), 0x30, u8*) - AT(parts(), 0x2C, u8*)) / 0x40; }
#define EACH_SHIP(s, pl) u8* f_ = AT(GAME(), 0x4C, u8*); if (f_) for (u8** s = AT(f_, 0x18, u8**); s != AT(f_, 0x1C, u8**); s++) if (AT(*s, 4, u8*) == (pl))
static void sayS(const char* t) { g_host->log("sea", t); }
static struct { u32 world; float said; int harbours, ships, sailing, overForts; } g_sea[8];
static void seaMap(void) {                                  // once for each game
    static int size[4096]; int w = *(int*)0x006C0BF0, h = *(int*)0x006C0BF4, n = partCount(); char t[300]; if (n > 4096) n = 4096;
    memset(size, 0, sizeof(size)); int* id = AT(parts(), 0x1C, int*); for (int i = 0; i < w * h; i++) if (id[i] >= 0 && id[i] < n) size[id[i]]++;
    wsprintfA(t, "map %d x %d, %d parts", w, h, n); sayS(t);
    for (int i = 0; i < n; i++) {
        u8* p = part(i); int k = (AT(p, 0x28, int) - AT(p, 0x24, int)) / 8; if (!k && size[i] < 300) continue;
        int m = wsprintfA(t, "part %d: %s, beside %d, %d fields, %d harbour places:", i, AT(p, 8, u8) ? "one" : "zero", AT(p, 0xC, int), size[i], k);
        for (int j = 0; j < k && j < 12; j++) m += wsprintfA(t + m, " %d,%d", AT(p, 0x24, int*)[2 * j], AT(p, 0x24, int*)[2 * j + 1]);
        sayS(t);
    }
}
static void seaReport(u8* a, u8* pl) {
    int p = AT(pl, PLAYER_INDEX, int) & 7, harb = 0, harbS = 0, yard = 0, yardS = 0, over = 0, overS = 0, overAll = 0, ships = 0, shipS = 0, sail = 0, exp = 0, men = 0; char t[400];
    int mainPart = AT(a, 0x90, int); u8* w = AT(GAME(), GAME_WORLD, u8*);
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++) {
        if (AT(*b, B_PLAYER, u8*) != pl) continue;
        u32 k = typeOf(*b); int f = finished(*b), away_ = partOf(AT(*b, B_POS, int), AT(*b, B_POS + 4, int)) != mainPart;
        if (k == T_HARBOR) { if (f) harb++; else harbS++; if (f && AT(*b, H_EXPEDITION_STEP, int)) exp = AT(*b, H_EXPEDITION_STEP, int); }
        if (k == T_SHIPYARD) { if (f) yard++; else yardS++; }
        if (away_) overAll++;
        int kind = kindOfType(AT(*b, B_TYPE, u8*)); if (away_ && kind >= K_BARRACKS && kind <= K_FORTRESS) { if (f) over++; else overS++; if (f) for (int r = 0; r < 5; r++) men += RANK_COUNT(*b, r); }
    }
    { EACH_SHIP(s, pl) { if (AT(*s, SHIP_WORK_A, float) > 0 || AT(*s, SHIP_WORK_B, float) > 0) shipS++; else ships++; sail += AT(*s, SHIP_ON_EXPEDITION, u8); } }
    wsprintfA(t, "%d s P%d main %d: harbours %d+%d, yards %d+%d, ships %d+%d, sailing %d, loading %d, overseas: buildings %d, forts %d+%d with %d men, boards %d", (int)now(), p, mainPart, harb, harbS, yard, yardS, ships, shipS, sail, exp, overAll, over, overS, men, goods(pl, G_BOARDS)); sayS(t);
}
static u8* nodeOf(u8* b) { return ((u8* (THISCALL*)(u8*))0x005FE240)(b + 0x2D0); }
static void seaNets(u8* pl) {                               // which harbours the game takes for connected, and what lies in them
    u8* w = AT(GAME(), GAME_WORLD, u8*); char t[300]; int p = AT(pl, PLAYER_INDEX, int);
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++) {
        int depot = AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8); if (AT(*b, B_PLAYER, u8*) != pl || !finished(*b) || !(typeOf(*b) == T_HARBOR || (depot && AT(*b, B_ID_LO, u32) < 40) || (kindOfType(AT(*b, B_TYPE, u8*)) >= K_BARRACKS && isOverseas(aiOf(pl), &AT(*b, B_POS, int))))) continue;
        u8* n = nodeOf(*b); int k = wsprintfA(t, "P%d %s %d,%d part %d nets", p, depot ? "depot" : "fort", AT(*b, B_POS, int), AT(*b, B_POS + 4, int), partOf(AT(*b, B_POS, int), AT(*b, B_POS + 4, int)));
        for (int m = 0; n && m < 4; m++) k += wsprintfA(t + k, " %d", AT(n, 0x48 + 16 * m, int));
        if (depot) { int men = 0; for (int r = 0; r < 5; r++) men += STOCK_COUNT_(*b, rankGood(r)); k += wsprintfA(t + k, ", boards %d stone %d soldiers %d builders %d", STOCK_COUNT_(*b, G_BOARDS), STOCK_COUNT_(*b, G_STONE), men, STOCK_COUNT_(*b, 0xDD2DAEBEu)); }
        else wsprintfA(t + k, ", asked or coming %d", (int)(AT(*b, 0x35C, u32) - AT(*b, 0x358, u32)) >> 2);
        sayS(t);
    }
    // what is asked for: the general list of the game, and what the harbours want from the sea
    u8* list = AT(w, 0x9C, u8*); if (list) for (u8** x = AT(list, 0xC, u8**); x < AT(list, 0x10, u8**); x++) {
        u32 good = AT(*x, 0x18, u32); UniqueId f = { 0, 0, AT(*x, REQUEST_FOR_LO, u32), AT(*x, REQUEST_FOR_HI, u32) }, h = { 0, 0, AT(*x, 0x90, u32), AT(*x, 0x94, u32) };
        u8* to = (int)f.hi >= 0 ? FIND_BUILDING(w, &f) : NULL; u8* by = (int)h.hi >= 0 ? FIND_BUILDING(w, &h) : NULL;
        if (!to || AT(to, B_PLAYER, u8*) != pl || !(by || typeOf(to) == T_HARBOR || isOverseas(aiOf(pl), &AT(to, B_POS, int)))) continue;
        wsprintfA(t, "P%d request %x x%d for %d,%d by harbour %d,%d", p, good, AT(*x, 0x1C, u8), AT(to, B_POS, int), AT(to, B_POS + 4, int), by ? AT(by, B_POS, int) : -1, by ? AT(by, B_POS + 4, int) : -1); sayS(t);
    }
    EACH_SHIP(s, pl) { wsprintfA(t, "P%d ship at %d,%d state %d to %d,%d", p, AT(*s, SHIP_POS, int), AT(*s, SHIP_POS + 4, int), AT(*s, 0xC0, int), AT(*s, SHIP_TARGET, int), AT(*s, SHIP_TARGET + 4, int)); sayS(t); }
}
static void sea(u8* a, u32 tick) {
    if (!SEA_LOG) return;
    u8* pl = AT(a, AI_PLAYER, u8*); int p = AT(pl, PLAYER_INDEX, int) & 7; float t = now(); static u32 world; (void)tick;
    if (world != AT(GAME(), GAME_WORLD, u32) && t > 5) { world = AT(GAME(), GAME_WORLD, u32); seaMap(); }
    if (g_sea[p].world != AT(GAME(), GAME_WORLD, u32) || t < g_sea[p].said) { memset(&g_sea[p], 0, sizeof(g_sea[p])); g_sea[p].world = AT(GAME(), GAME_WORLD, u32); }
    if (t > g_sea[p].said + 600.0f) { g_sea[p].said = t; seaReport(a, pl); seaNets(pl); }
}
// A harbour that takes no soldiers gets none by ship, and none come to a harbour at home to be shipped. The rule for the training camp
// (drillDepots) lets only one or two warehouses take soldiers, so no fort overseas ever got anybody. Harbours overseas always take
// them, those at home only while a fort overseas waits for one: the others belong to the camp and to the border.
static int soldiersGoToSea(u8* pl, u8* depot) {
    u8* a = aiOf(pl); if (!a || PLAIN(pl) || !GENE(pl, SEA) || typeOf(depot) != T_HARBOR) return 0;
    if (isOverseas(a, &AT(depot, B_POS, int))) return 1;
    u8* w = AT(GAME(), GAME_WORLD, u8*);
    for (u8** b = AT(w, WORLD_MIL_BEGIN, u8**); b != AT(w, WORLD_MIL_END, u8**); b++)
        if (AT(*b, B_PLAYER, u8*) == pl && finished(*b) && !AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8) && AT(*b, 0x35C, u32) != AT(*b, 0x358, u32) && isOverseas(a, &AT(*b, B_POS, int))) return 1;
    return 0;
}
// ---- to new land by ship ----
// The original starts an expedition now and then, sends the ship to a place by lot and has the harbour built at the first possible place,
// most of the time on its own coast. Here (SEA, 0: off) the ship goes to the place overseas with the most free land, and as soon as
// the harbour there is finished the first barracks follow beside it, then further forts as long as there is free land.
#define SHIPS() AT(GAME(), 0x4C, u8*)
#define EXPEDITION(s) ((s) + SHIP_EXPEDITION)
static struct { u32 world; float next, tell, bad[64]; int badAt[64][2], badNext; struct { u8* ship; int x, y; float since; } trip[8]; int shown; } g_trip[8];
static int isWater(int id) { return id >= 0 && id < partCount() && AT(part(id), 8, u8); }
static int waterAt(int x, int y) {                          // the water beside a harbour place
    int w = *(int*)0x006C0BF0, h = *(int*)0x006C0BF4;
    for (int r = 1; r <= 4; r++) for (int v = y - r; v <= y + r; v++) for (int u = x - r; u <= x + r; u++) if (u >= 0 && v >= 0 && u < w && v < h && away(u, v, (int[2]){ x, y }) == r && isWater(partOf(u, v))) return partOf(u, v);
    return -1;
}
static int anchor(const int* place, int water, int* out) {  // where a ship on this water stops for that place
    out[0] = out[1] = -1; ((void (THISCALL*)(u8*, int*, int, const int*))0x00453EC0)(NULL, out, water, place); return out[0] >= 0;
}
static int harbourFits(u8* pl, const int* at) {
#ifdef S2_BASE                                              // the base game asks twice: as a ship, then as the player
    int (THISCALL* fits)(u8*, u32, const int*, u8*, int) = (int (THISCALL*)(u8*, u32, const int*, u8*, int))0x00468CF0;
    return (fits(AT(GAME(), 0x24, u8*), T_HARBOR, at, AT(GAME(), 0x14, u8*) + 0xDA4, 0) & 0xFF) || (fits(AT(GAME(), 0x24, u8*), T_HARBOR, at, pl, 0) & 0xFF);
#else
    return ((int (THISCALL*)(u8*, u32, const int*, u8*, int, u8*, int))0x00468CF0)(AT(GAME(), 0x24, u8*), T_HARBOR, at, AT(GAME(), 0x14, u8*) + 0xFA4, 0, pl, 1) & 0xFF;
#endif
}
static int badTrip(int p, const int* at) { for (int i = 0; i < 64; i++) if (g_trip[p].bad[i] > now() && g_trip[p].badAt[i][0] == at[0] && g_trip[p].badAt[i][1] == at[1]) return 1; return 0; }
static void noTrip(int p, const int* at, float time) { int i = g_trip[p].badNext++ & 63; g_trip[p].badAt[i][0] = at[0]; g_trip[p].badAt[i][1] = at[1]; g_trip[p].bad[i] = now() + time; }
// The best place for a harbour overseas that ships on this water reach; from: distances count from there. Result: how good, 0: none.
static int newLand(u8* a, u8* pl, int water, const int* from, u8* ship, int* at) {
    int p = AT(pl, PLAYER_INDEX, int) & 7, w = *(int*)0x006C0BF0, h = *(int*)0x006C0BF4, best = 0, home = AT(a, 0x90, int); const int* owner = AT(AT(AT(GAME(), 0x34, u8*), 0x1C, u8*), 0x14, int*); const int* id = AT(parts(), 0x1C, int*);
    u8* world = AT(GAME(), GAME_WORLD, u8*);
    for (int i = 0; i < partCount(); i++) {
        u8* q = part(i); if (AT(q, 8, u8) || i == home) continue;
        for (int* o = AT(q, 0x24, int*); o != AT(q, 0x28, int*); o += 2) {
            if (badTrip(p, o) || waterAt(o[0], o[1]) != water) continue;
            int taken = 0, free_ = 0, foe = 0; for (int k = 0; k < 8; k++) taken |= g_trip[p].trip[k].ship && g_trip[p].trip[k].ship != ship && away(o[0], o[1], &g_trip[p].trip[k].x) < 12;
            for (u8** b = AT(world, WORLD_BUILDINGS_BEGIN, u8**); b != AT(world, WORLD_BUILDINGS_END, u8**) && !taken; b++) taken |= AT(*b, B_PLAYER, u8*) == pl && typeOf(*b) == T_HARBOR && away(o[0], o[1], &AT(*b, B_POS, int)) < 12;
            if (taken) continue;
            for (u8** b = AT(world, WORLD_MIL_BEGIN, u8**); b != AT(world, WORLD_MIL_END, u8**); b++) foe += IS_ENEMY(pl, AT(*b, B_PLAYER, u8*)) && away(o[0], o[1], &AT(*b, B_POS, int)) < 14;
            for (int v = o[1] - 16; v <= o[1] + 16; v++) for (int u = o[0] - 16; u <= o[0] + 16; u++) if (u >= 0 && v >= 0 && u < w && v < h && id[v * w + u] == i) { int t = owner[v * w + u]; free_ += t < 0 || t > 7; }
            if (free_ < GENE(pl, SEA_LAND)) continue;
            int score = 1000 + free_ - away(o[0], o[1], from) * 2 - foe * 60; if (score <= best || score <= 0 || !harbourFits(pl, o)) continue;
            best = score; at[0] = o[0]; at[1] = o[1];
        }
    }
    return best;
}
static void sail(u8* a, u8* pl, int p) {                    // the ships that are on an expedition
    char t[160]; float n = now();
    for (int k = 0; k < 8; k++) if (g_trip[p].trip[k].ship) { int on = 0; EACH_SHIP(s, pl) on |= *s == g_trip[p].trip[k].ship && AT(*s, SHIP_ON_EXPEDITION, u8); if (!on) g_trip[p].trip[k].ship = NULL; }
    EACH_SHIP(s, pl) {
        if (!AT(*s, SHIP_ON_EXPEDITION, u8)) continue;
        int k = 0, spare = -1, at[2], stop[2]; for (; k < 8 && g_trip[p].trip[k].ship != *s; k++) if (!g_trip[p].trip[k].ship && spare < 0) spare = k;
        if (AT(*s, SHIP_MOVES, float) > 0 || AT(*s, SHIP_WAY, int) >= 0) continue;                 // sails
        int* pos = &AT(*s, SHIP_POS, int); int water = partOf(pos[0], pos[1]);
        if (k < 8) {
            at[0] = g_trip[p].trip[k].x; at[1] = g_trip[p].trip[k].y;
            if (((int (THISCALL*)(u8*))0x004540A0)(EXPEDITION(*s)) & 0xFF) {
                int there[2] = { -1, -1 }; ((void (THISCALL*)(u8*, int*))0x00453E00)(EXPEDITION(*s), there);
                if (there[0] == at[0] && there[1] == at[1]) {
                    wsprintfA(t, "sea: harbour at %d,%d after %d s", at[0], at[1], (int)(n - g_trip[p].trip[k].since)); say(pl, t, NULL);
                    g_trip[p].trip[k].ship = NULL; ((void (THISCALL*)(u8*))0x00454120)(EXPEDITION(*s)); return;                // the lists have changed
                }
            }
            if (n < g_trip[p].trip[k].since + 20.0f) continue;                                       // the ship sets off a little later
            int d = away(pos[0], pos[1], at); if (d <= 5 || n > g_trip[p].trip[k].since + 900.0f || !harbourFits(pl, at)) { wsprintfA(t, "sea: no harbour possible at %d,%d, ship at %d,%d", at[0], at[1], pos[0], pos[1]); say(pl, t, NULL); noTrip(p, at, 1200.0f); g_trip[p].trip[k].ship = NULL; }
            else if (anchor(at, water, stop)) ((void (THISCALL*)(u8*, int*))0x00453B10)(EXPEDITION(*s), stop);
            continue;
        }
        if (spare < 0) continue;
        if (!newLand(a, pl, water, pos, *s, at)) {          // taken in the meantime: any harbour is better than a ship that waits for ever
            if (((int (THISCALL*)(u8*))0x004540A0)(EXPEDITION(*s)) & 0xFF) { say(pl, "sea: no new land left, harbour here", NULL); ((void (THISCALL*)(u8*))0x00454120)(EXPEDITION(*s)); return; }
            for (int i = 0; i < 6; i++) if (AT(*s, SHIP_PLACES + 8 * i, int) >= 0) { ((void (THISCALL*)(u8*, int*))0x00453B10)(EXPEDITION(*s), &AT(*s, SHIP_PLACES + 8 * i, int)); break; }
            continue;
        }
        if (!anchor(at, water, stop)) { noTrip(p, at, 3600.0f); continue; }
        g_trip[p].trip[spare].ship = *s; g_trip[p].trip[spare].x = at[0]; g_trip[p].trip[spare].y = at[1]; g_trip[p].trip[spare].since = n;
        wsprintfA(t, "sea: ship at %d,%d sails to %d,%d, land %d", pos[0], pos[1], at[0], at[1], partOf(at[0], at[1])); say(pl, t, NULL);
        ((void (THISCALL*)(u8*, int*))0x00453B10)(EXPEDITION(*s), stop);
    }
}
static void* site(u8* pl, u32 type, int* at) { return ((void* (THISCALL*)(u8*, u8*, u32*, int*))0x005E4900)(AT(GAME(), GAME_WORLD, u8*), pl, &type, at); }
// Forts overseas. Each harbour gets its first barracks at once, whatever else is being built; further ones follow while there is free land.
#define SEA_NEAR 12
static int landFort(u8* a, u8* pl, int peace) {
    int w = *(int*)0x006C0BF0, h = *(int*)0x006C0BF4, me = AT(pl, PLAYER_INDEX, int), home = AT(a, 0x90, int), n = 0, m = 0; static int fort[400][4], port[32][5];       // fort: x, y, land, finished; port: x, y, land, forts done, sites
    const int* owner = AT(AT(AT(GAME(), 0x34, u8*), 0x1C, u8*), 0x14, int*); const int* id = AT(parts(), 0x1C, int*); u8* world = AT(GAME(), GAME_WORLD, u8*); char t[160];
    for (u8** b = AT(world, WORLD_BUILDINGS_BEGIN, u8**); b != AT(world, WORLD_BUILDINGS_END, u8**); b++) {
        if (AT(*b, B_PLAYER, u8*) != pl) continue;
        int x = AT(*b, B_POS, int), y = AT(*b, B_POS + 4, int), q = partOf(x, y), k = kindOfType(AT(*b, B_TYPE, u8*)); if (q == home) continue;
        if (k >= K_BARRACKS && k <= K_FORTRESS) { if (n < 400 && (finished(*b) || !isStuck(*b))) { fort[n][0] = x; fort[n][1] = y; fort[n][2] = q; fort[n++][3] = finished(*b); } }
        else if (k == K_HARBOR && finished(*b) && m < 32) { port[m][0] = x; port[m][1] = y; port[m][2] = q; port[m][3] = port[m][4] = 0; m++; }      // no harbour yet: nothing gets there
    }
    for (int f = 0; f < n; f++) {                           // each fort counts for the nearest harbour
        int near_ = -1, least = 1 << 30; for (int i = 0; i < m; i++) if (port[i][2] == fort[f][2]) { int d = away(port[i][0], port[i][1], fort[f]); if (d < least) { least = d; near_ = i; } }
        if (near_ >= 0) port[near_][fort[f][3] ? 3 : 4]++;
    }
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < m; i++) {
        int first = !port[i][3]; if (first != !pass || (!first && !peace) || port[i][4] >= (first ? 1 : GENE(pl, SEA_SITES)) || (!first && goods(pl, G_BOARDS) < GENE(pl, SEA_BOARDS))) continue;
        int best = -100000, at[2] = { -1, -1 }, r = first ? SEA_NEAR : 60, x0 = port[i][0] - r, x1 = port[i][0] + r, y0 = port[i][1] - r, y1 = port[i][1] + r;
        x0 = x0 < 1 ? 1 : x0; y0 = y0 < 1 ? 1 : y0; x1 = x1 > w - 2 ? w - 2 : x1; y1 = y1 > h - 2 ? h - 2 : y1;
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
            if (owner[y * w + x] != me || id[y * w + x] != port[i][2]) continue;
            int open = 0, crowd = 0, score; for (int v = y - 8; v <= y + 8; v += 2) for (int u = x - 8; u <= x + 8; u += 2) if (u >= 0 && v >= 0 && u < w && v < h) { int o = owner[v * w + u]; open += (o < 0 || o > 7) && id[v * w + u] == port[i][2]; }
            if (!first && open < 4) continue;
            for (int k = 0; k < n; k++) if (fort[k][2] == port[i][2]) { int d = away(x, y, fort[k]); if (d < 8) crowd += 8 - d; }
            score = 6 * open - 12 * crowd - 2 * away(x, y, port[i]) * (first ? 2 : 1); if (score <= best || !placeable(0xA7BBC573u, x, y, pl)) continue;
            best = score; at[0] = x; at[1] = y;
        }
        if (at[0] < 0) continue;
        wsprintfA(t, "sea: %s at %d,%d on land %d, harbour at %d,%d", first ? "first barracks" : "barracks", at[0], at[1], port[i][2], port[i][0], port[i][1]); say(pl, t, NULL);
        site(pl, 0xA7BBC573u, at); return 1;
    }
    return 0;
}
// The home harbour: which harbour place on the own land leads to new land? mine: only places on the own ground.
static int homePlace(u8* a, u8* pl, int mine, int* at) {
    static struct { u32 world; float until; int found, at[2]; } old[8]; int p = AT(pl, PLAYER_INDEX, int) & 7;       // the search is slow and the answer changes rarely
    if (!mine && old[p].world == AT(GAME(), GAME_WORLD, u32) && now() < old[p].until && old[p].until < now() + 61.0f) { if (old[p].found) { at[0] = old[p].at[0]; at[1] = old[p].at[1]; } return old[p].found; }
    int w = *(int*)0x006C0BF0, me = AT(pl, PLAYER_INDEX, int), home = AT(a, 0x90, int), best = 1 << 30, to[2]; const int* owner = AT(AT(AT(GAME(), 0x34, u8*), 0x1C, u8*), 0x14, int*); if (home < 0 || home >= partCount()) return 0;
    for (int* o = AT(part(home), 0x24, int*); o != AT(part(home), 0x28, int*); o += 2) {
        int t = owner[o[1] * w + o[0]], d = away(o[0], o[1], &AT(a, 0x14, int)); if (mine ? t != me : t >= 0 && t <= 7) continue;
        if (d >= best || (mine && !placeable(T_HARBOR, o[0], o[1], pl)) || !newLand(a, pl, waterAt(o[0], o[1]), o, NULL, to)) continue;
        best = d; at[0] = o[0]; at[1] = o[1];
    }
    if (!mine) { old[p].world = AT(GAME(), GAME_WORLD, u32); old[p].until = now() + 60.0f; old[p].found = best < 1 << 30; if (old[p].found) { old[p].at[0] = at[0]; old[p].at[1] = at[1]; } }
    return best < 1 << 30;
}
// While a neighbour at home is about as strong as we are, or a fort at the border stands empty, boards and soldiers stay at home: on Paradise Island
// five of six players who went to sea in such a war had lost everything an hour later. SEA_ODDS: tenths of the neighbour's strength we need.
static int strength(u8* pl); static int g_calm[8];
static int atPeace(u8* a, u8* pl) {
    u8* w = AT(GAME(), GAME_WORLD, u8*); int mine = strength(pl), home = AT(a, 0x90, int), seen = 0;
    for (u8** b = AT(w, WORLD_MIL_BEGIN, u8**); b != AT(w, WORLD_MIL_END, u8**); b++) {
        if (AT(*b, B_PLAYER, u8*) != pl || !finished(*b) || partOf(AT(*b, B_POS, int), AT(*b, B_POS + 4, int)) != home) continue;
        for (u8** e = AT(w, WORLD_MIL_BEGIN, u8**); e != AT(w, WORLD_MIL_END, u8**); e++) {
            u8* o = AT(*e, B_PLAYER, u8*); int bit = 1 << (AT(o, PLAYER_INDEX, int) & 7);
            if (o == pl || (seen & bit) || !IS_ENEMY(pl, o) || away(AT(*b, B_POS, int), AT(*b, B_POS + 4, int), &AT(*e, B_POS, int)) > 20) continue;
            seen |= bit; if (mine * 10 < strength(o) * GENE(pl, SEA_ODDS)) return 0;
        }
        if (AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8) || AT(*b, B_ENEMY_DIST, int) >= INLAND) continue;
        int in = 0; for (int r = 0; r < 5; r++) in += RANK_COUNT(*b, r); if (!in) return 0;
    }
    return 1;
}
static void toSea(u8* a, u8* pl) {
    int p = AT(pl, PLAYER_INDEX, int) & 7, at[2], to[2]; float n = now(); char t[160]; u8* world = AT(GAME(), GAME_WORLD, u8*);
    if (g_trip[p].world != (u32)world || g_trip[p].next > n + 10.0f) { memset(&g_trip[p], 0, sizeof(g_trip[p])); g_trip[p].world = (u32)world; }
    if (n < g_trip[p].next) return;
    g_trip[p].next = n + 3.0f; sail(a, pl, p);
    int* calm = g_calm; if (n >= g_trip[p].tell) { int c = atPeace(a, pl); if (c != calm[p] && SEA_LOG) say(pl, c ? "sea: quiet at home, on to new land" : "sea: war at home, no expeditions", NULL); calm[p] = c; }
    if (landFort(a, pl, calm[p])) return;
    if (n < g_trip[p].tell) return;                         // the rest: every ten seconds
    g_trip[p].tell = n + 10.0f; int harbours = 0, busy = 0; u8* start = NULL; if (!calm[p]) return;
    for (u8** b = AT(world, WORLD_BUILDINGS_BEGIN, u8**); b != AT(world, WORLD_BUILDINGS_END, u8**); b++) if (AT(*b, B_PLAYER, u8*) == pl && typeOf(*b) == T_HARBOR) { harbours++; busy |= AT(*b, H_EXPEDITION_STEP, int); }
    if (!harbours) { if (forts(pl, 0) >= GENE(pl, SEA_FORTS) && goods(pl, G_BOARDS) >= GENE(pl, SEA_BOARDS) && homePlace(a, pl, 1, at)) { wsprintfA(t, "sea: the first harbour, at %d,%d", at[0], at[1]); say(pl, t, NULL); site(pl, T_HARBOR, at); } return; }
    if (busy || goods(pl, G_BOARDS) < GENE(pl, SEA_BOARDS) || goods(pl, G_STONE) < GENE(pl, SEA_BOARDS)) return;
    { EACH_SHIP(s, pl) if (AT(*s, SHIP_ON_EXPEDITION, u8)) return; }                              // one after the other
    for (u8** b = AT(world, WORLD_BUILDINGS_BEGIN, u8**); b != AT(world, WORLD_BUILDINGS_END, u8**) && !start; b++) {
        if (AT(*b, B_PLAYER, u8*) != pl || typeOf(*b) != T_HARBOR || !finished(*b) || partOf(AT(*b, B_POS, int), AT(*b, B_POS + 4, int)) != AT(a, 0x90, int)) continue;
        for (u8** o = AT(*b, 0x448, u8**); o != AT(*b, 0x44C, u8**) && !start; o++) {
            u8* ship = ((u8* (THISCALL*)(u8*, u8*, void*))0x00450760)(SHIPS(), pl, *o + 0x48); if (!ship) continue;
            if (newLand(a, pl, partOf(AT(ship, SHIP_POS, int), AT(ship, SHIP_POS + 4, int)), &AT(*b, B_POS, int), NULL, to)) start = *b;
        }
    }
    if (!start) return;
    wsprintfA(t, "sea: expedition from %d,%d to %d,%d", AT(start, B_POS, int), AT(start, B_POS + 4, int), to[0], to[1]); say(pl, t, NULL);
    ((void (THISCALL*)(u8*))0x005F0060)(start + H_EXPEDITION);
}
static void THISCALL expeditionHook(u8* m) { if (PLAIN_AI(AT(m, 4, u8*)) || !GENE(AT(AT(m, 4, u8*), AI_PLAYER, u8*), SEA)) ((void (THISCALL*)(u8*))0x006111B0)(m); }
