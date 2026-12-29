// ---- the trained player ----
// A small neural network looks at the state of the country every two minutes and turns 16 knobs of the rules above: less, as
// it is, or more building sites, new land, mines, attacks and so on. So the same rules play differently on every map and in
// every situation. Training: learn\brain.py. All numbers are integers, so that every computer of a network game gets the
// same result.
//   s2mods\learned_ai.net   "S2N1", number of inputs, of hidden 1, hidden 2, outputs (int each), then for every layer
//                           the weights (short, 1024 = 1.0; one row per output) and the biases (int, 262144 = 1.0)
//   s2mods\train\steps.bin  while training: one record per decision, see step()
enum { KNOBS = 16, ACTIONS = 3 * KNOBS, BRAIN_GOODS = 26, FEATURES = 3 * KINDS + BRAIN_GOODS + 6 * 2 + 3 + 16, H1 = 64, H2 = 32 };
static struct { char id[4]; int in, h1, h2, out; short w1[H1][FEATURES]; int b1[H1]; short w2[H2][H1]; int b2[H2]; short w3[ACTIONS][H2]; int b3[ACTIONS]; } g_net;
static int g_netReady, g_keepSteps;                         // g_keepSteps: records are wanted
static struct { u32 world, seed; float next; short base[GENE_COUNT]; } g_plan2[8];
static const u32 KIND_ID[KINDS] = { T_QUARRY, T_WOODCUT, T_FORESTER, T_SAWMILL, T_HUNTER, T_FISHER, 0x07F63873u, 0xF7E2ED93u, 0x0AF7BB13u, 0xC2C7C303u, 0xFBCA3A8Eu, 0xA6C72EDEu, 0x5C5E9743u, 0x1F0FCD1Eu,
    0x9B027DAEu, 0x154C1DAEu, 0x18282BD3u, 0x6222A09Eu, 0x154551B3u, 0xBC203663u, 0xB779AB83u, 0xFAADA31Eu, T_DEPOT, T_HARBOR, T_CATAPULT, 0xA7BBC573u, 0x12E67603u, 0x7D00B493u, 0x8C137E93u };

static short lg(int n) {                                    // 0: 0, 1: 64, 3: 128, 15: 256, 255: 512
    if (n <= 0) return 0;
    u32 v = (u32)n + 1; int b = 31; while (!(v >> b)) b--;
    u32 frac = b > 8 ? (v >> (b - 8)) - 256 : (v << (8 - b)) - 256;
    return (short)((b * 256 + (int)frac) / 4);
}
static u8* someAI(void) { for (int i = 0; i < 8; i++) { u8* a = aiOf(player(i)); if (a) return a; } return NULL; }
static void features(u8* pl, const Census* c, short* f) {   // the same for computer players and for people
    static const u32 GOODS_SEEN[BRAIN_GOODS] = { G_BOARDS, G_STONE, G_WOOD, G_FISH, GOOD_COIN, G_GOLD, G_COAL, G_IRON, 0x8198BF23u, G_WEAPON, G_BEER, G_PICKAXE, G_HATCHET, 0x3788FFC3u, 0x69C15033u, 0x67C04E73u, 0x1CEACD43u,
        0xC2049323u, 0x6CC2D2D3u, 0xF3F3DCC3u, J_STONECUTTER, J_WOODCUTTER, 0x59B7633Eu, 0xDD2DAEBEu, 0x7BFF15CEu, 0x15E86843u };
    static const u32 RES[6] = { G_WOOD, G_STONE, G_FISH, G_GOLD, G_COAL, G_IRON };
    int n = 0, me = AT(pl, PLAYER_INDEX, int), width = *(int*)0x006C0BF0, height = *(int*)0x006C0BF4, p = me & 7;
    for (int k = 0; k < KINDS; k++) { f[n++] = lg(c->all[k]); f[n++] = lg(c->done[k]); }
    for (int i = 0; i < BRAIN_GOODS; i++) f[n++] = lg(goods(pl, GOODS_SEEN[i]));
    u8* a = aiOf(pl); u8* eyes = a ? a : someAI(); int own[6] = { 0 }, open[6] = { 0 }, dist[3] = { 255, 255, 255 }, land = 0, fort[96][2], fortCount = 0, foe = 255;
    int* owner = AT(AT(AT(GAME(), 0x34, u8*), 0x1C, u8*), 0x14, int*);
    { EACH_FORT(b, pl) if (fortCount < 96) { fort[fortCount][0] = AT(*b, B_POS, int); fort[fortCount++][1] = AT(*b, B_POS + 4, int); } }
    u8* w = AT(GAME(), GAME_WORLD, u8*);
    for (u8** b = AT(w, WORLD_MIL_BEGIN, u8**); b != AT(w, WORLD_MIL_END, u8**); b++) {
        u8* q = AT(*b, B_PLAYER, u8*); if (!q || q == pl || !IS_ENEMY(pl, q)) continue;
        for (int i = 0; i < fortCount; i++) { int d = away(AT(*b, B_POS, int), AT(*b, B_POS + 4, int), fort[i]); if (d < foe) foe = d; }
    }
    if (eyes) {
        u8* grid = AT(AT(eyes, AI_MAP, u8*), 0x7C, u8*); int gw = AT(grid, 0x1C, int), gh = AT(grid, 0x20, int);
        for (int y = 0; y < gh; y++) for (int x = 0; x < gw; x++) {
            u8* sq = AT(grid, 0x10, u8*) + (y * gw + x) * 0x14; int fx = x * 4 + 2 < width ? x * 4 + 2 : width - 1, fy = y * 4 + 2 < height ? y * 4 + 2 : height - 1, o = owner[fy * width + fx];
            land += o == me; if (o >= 0 && o < 8 && o != me) continue;
            for (u8* e = AT(sq, 8, u8*); e != AT(sq, 0xC, u8*); e += 0x14) {
                int amount = AT(e, 0xC, int); if (amount <= 0) continue;
                for (int r = 0; r < 6; r++) if (AT(e, 4, u32) == RES[r]) {
                    if (o == me) { own[r] += amount; continue; }
                    if (r < 3) { open[r] += amount; continue; }
                    if (!reachable(eyes, AT(e, 0x10, int))) continue;
                    open[r] += amount; for (int i = 0; i < fortCount; i++) { int d = away(fx, fy, fort[i]); if (d < dist[r - 3]) dist[r - 3] = d; }
                }
            }
        }
    }
    for (int r = 0; r < 6; r++) { f[n++] = lg(own[r]); f[n++] = lg(open[r]); }
    for (int r = 0; r < 3; r++) f[n++] = (short)(dist[r] * 2);
    int most = 0, least = 1 << 20, mine = strength(pl), generals = soldiersInStock(pl, 4); { EACH_FORT(b, pl) generals += RANK_COUNT(*b, 4); }
    for (int i = 0; i < 8; i++) { u8* q = player(i); if (!AT(q, PLAYER_USED, u8) || q == pl || !IS_ENEMY(pl, q)) continue; int s = strength(q); if (s > most) most = s; if (s < least) least = s; }
    int t = (int)now(), clearing = g_clear[p].world == AT(GAME(), GAME_WORLD, u32) && g_clear[p].x >= 0;
    f[n++] = lg(t / 60); f[n++] = (short)(t < 600 ? 256 - t * 256 / 600 : 0); f[n++] = lg(land); f[n++] = lg(c->sites); f[n++] = lg(c->fortSites); f[n++] = lg(c->ready);
    f[n++] = lg(mine); f[n++] = lg(most); f[n++] = lg(least); f[n++] = lg(generals); f[n++] = lg(coins(pl)); f[n++] = (short)(foe * 2);
    f[n++] = clearing ? 256 : 0; f[n++] = clearing && g_clear[p].stuck ? 256 : 0; f[n++] = lg(width * height / 1024); f[n++] = 256;
    for (int k = 0; k < KINDS; k++) f[n++] = wanted(pl, a, KIND_ID[k]) ? 256 : 0;      // what the rules would start now
}
static void think(const short* f, int* out) {               // out: 1024 = 1.0
    int h1[H1], h2[H2];                                     // 1024 = 1.0
    for (int i = 0; i < H1; i++) { int s = g_net.b1[i]; for (int k = 0; k < FEATURES; k++) s += g_net.w1[i][k] * f[k]; h1[i] = s > 0 ? s >> 8 : 0; if (h1[i] > 32767) h1[i] = 32767; }
    for (int i = 0; i < H2; i++) { long long s = (long long)g_net.b2[i] * 4; for (int k = 0; k < H1; k++) s += (long long)g_net.w2[i][k] * h1[k]; h2[i] = s > 0 ? (int)(s >> 10) : 0; if (h2[i] > 32767) h2[i] = 32767; }
    for (int i = 0; i < ACTIONS; i++) { long long s = (long long)g_net.b3[i] * 4; for (int k = 0; k < H2; k++) s += (long long)g_net.w3[i][k] * h2[k]; out[i] = (int)(s >> 10); }
}
static void step(int p, const short* f, u32 did) {          // player + 256 * mode, choices (low), second, choices (high), 0, 0, inputs
    static HANDLE h; static int tried;
    if (!tried) {
        WCHAR path[MAX_PATH * 2]; tried = 1; lstrcpyW(path, g_host->modDir); lstrcatW(path, g_brainTraining ? L"train\\steps.bin" : L"ai_logs\\steps.bin");
        h = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_ALWAYS, 0, NULL); if (h == INVALID_HANDLE_VALUE) h = NULL;
    }
    if (!h) return;
    short r[6 + FEATURES]; DWORD done; r[0] = (short)(p | g_brain[p] << 8); r[1] = (short)(did & 0xFFFF); r[2] = (short)(int)now(); r[3] = (short)(did >> 16); r[4] = r[5] = 0;
    memcpy(r + 6, f, sizeof(short) * FEATURES); WriteFile(h, r, sizeof(r), &done, NULL);
}
static void freshPlan(int p) {
    u32 seed = g_plan2[p].seed; memset(&g_plan2[p], 0, sizeof(g_plan2[p])); g_plan2[p].seed = seed; g_plan2[p].world = AT(GAME(), GAME_WORLD, u32);
}
static int chosen(int p, const int* out, u32* seed) {      // one of three: 0 as the rules have it, 1 less, 2 more
    if (g_brain[p] == BRAIN_BEST) return out[1] > out[0] && out[1] >= out[2] ? 1 : out[2] > out[0] ? 2 : 0;
    int top = out[0] > out[1] ? out[0] : out[1]; if (out[2] > top) top = out[2];
    u32 e[3], sum = 0, r;                                   // by chance, the better the more often
    for (int k = 0; k < 3; k++) {
        int x = top - out[k]; x = x > 14000 ? 1 << 20 : (int)((x * 5909u) >> 12);     // e^-x = 2^-(1.4427 x)
        u32 u = 1023 - (x & 1023), whole = (u32)x >> 10; e[k] = whole > 21 ? 0 : (((1u << 20) + u * 672 + ((u * u * 352) >> 10)) << 5) >> (whole + 1); sum += e[k];
    }
    *seed = *seed * 1664525u + 1013904223u; r = (u32)(((unsigned long long)(*seed) * sum) >> 32);
    return r < e[0] ? 0 : r < e[0] + e[1] ? 1 : 2;
}
static void plan(u8* a) {                                   // looks at the country every two minutes
    static const struct { u8 knob, gene; short less, more; } EFFECT[] = {
        { 0, G_SITES, 3, 8 }, { 0, G_RICH_SITES, 2, 8 },                                                              // building sites at once
        { 1, G_FORT_SITES, 1, 4 }, { 1, G_EXPAND_TICKS, 124, 31 }, { 1, G_EXPAND_TICKS_BUSY, 311, 62 }, { 1, G_FORT_BOARDS, 80, 15 },     // new land
        { 2, G_WOODCUTTERS_PER_SAWMILL, 2, 5 }, { 3, G_SAWMILLS, 2, 5 },
        { 4, G_FORESTERS_RICH, 15, 100 }, { 4, G_FORESTERS_POOR, 20, 120 },
        { 5, G_FISHERS_EARLY, 0, 4 }, { 5, G_FISHERS_LATE, 2, 8 }, { 5, G_FORTS_PER_HUNTER, 20, 4 },
        { 6, G_QUARRIES_EARLY, 1, 4 }, { 6, G_QUARRY_STONE, 15, 80 },
        { 7, G_INDUSTRY_BOARDS, 15, 0 }, { 7, G_AHEAD_BOARDS, 60, 10 }, { 7, G_INDUSTRY_TIME, 2700, 300 },             // when the industry starts
        { 8, G_GOLD_MINES, 2, 5 }, { 8, G_COAL_MINES, 4, 10 }, { 8, G_IRON_MINES, 2, 6 },
        { 9, G_SMELTERS, 2, 6 }, { 9, G_MINTS, 1, 3 }, { 9, G_SMITHIES, 2, 4 },
        { 10, G_FARMS, 5, 14 }, { 10, G_FARMS_FIRST, 1, 5 }, { 10, G_MILLS, 1, 3 }, { 10, G_BAKERIES, 2, 4 }, { 10, G_PIGS, 0, 3 },
        { 11, G_BREWERIES, 1, 3 }, { 11, G_WEAPONS_BOARDS, 80, 8 },
        { 12, G_FORT_GOAL, 1, 12 }, { 13, G_FORT_NEW, 2, 9 }, { 13, G_FORT_CROWD, 30, 2 },                            // where new land is taken
        { 14, G_CRUSH, 40, 13 }, { 14, G_GENERALS, 8, 1 },                                                            // more: attacks sooner
        { 15, G_MARCH_GENERALS, 20, 3 }, { 15, G_MARCH_ODDS, 20, 9 }, { 15, G_CAMPS, 1, 6 },                           // more: goes for the enemy sooner, trains in more places
    };
    u8* pl = AT(a, AI_PLAYER, u8*); int p = AT(pl, PLAYER_INDEX, int) & 7, out[ACTIONS]; float t = now(); u32 did = 0;
    if (g_plan2[p].world != AT(GAME(), GAME_WORLD, u32) || g_plan2[p].next > t + 200.0f) { freshPlan(p); if (!g_brainTraining) for (int i = 0; i < GENE_COUNT; i++) g_gene[p][i] = g_learned[i]; memcpy(g_plan2[p].base, g_gene[p], sizeof(g_gene[p])); }
    if (t < g_plan2[p].next) return;
    g_plan2[p].next = t + 120.0f; memcpy(g_gene[p], g_plan2[p].base, sizeof(g_gene[p]));      // the state as the rules see it
    Census c; census(pl, &c); short f[FEATURES]; features(pl, &c, f); think(f, out);
    for (int k = 0; k < KNOBS; k++) did |= (u32)chosen(p, out + 3 * k, &g_plan2[p].seed) << (2 * k);
    for (int i = 0; i < (int)(sizeof(EFFECT) / sizeof(EFFECT[0])); i++) { int way = did >> (2 * EFFECT[i].knob) & 3; if (way) g_gene[p][EFFECT[i].gene] = way == 1 ? EFFECT[i].less : EFFECT[i].more; }
    if (g_keepSteps) step(p, f, did);
}
static void example(u8* pl) {                               // the same record for the rules and for people, without a decision
    int p = AT(pl, PLAYER_INDEX, int) & 7; float t = now();
    if (g_plan2[p].world != AT(GAME(), GAME_WORLD, u32) || g_plan2[p].next > t + 200.0f) freshPlan(p);
    if (t < g_plan2[p].next) return;
    g_plan2[p].next = t + 120.0f; Census c; census(pl, &c); short f[FEATURES]; features(pl, &c, f); step(p, f, 0);
}
static int readNet(const WCHAR* name) {                     // checksum, 0: none
    WCHAR path[MAX_PATH * 2]; DWORD got = 0; u32 sum = 2166136261u; lstrcpyW(path, g_host->modDir); lstrcatW(path, name); g_netReady = 0;
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) return 0;
    ReadFile(h, &g_net, sizeof(g_net), &got, NULL); CloseHandle(h);
    if (got != sizeof(g_net) || AT(g_net.id, 0, u32) != 0x314E3253u || g_net.in != FEATURES || g_net.h1 != H1 || g_net.h2 != H2 || g_net.out != ACTIONS) return 0;
    for (u32 i = 0; i < got; i++) sum = (sum ^ ((u8*)&g_net)[i]) * 16777619u;
    g_netReady = 1; return (int)(sum | 1);
}
