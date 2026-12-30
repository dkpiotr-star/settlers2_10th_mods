// Who may attack an enemy building, and with what chance. Vikings has functions for both. The base game has not, so they are written
// here again: the same rules and the same numbers. Included by better_ai.c.
// Licence: GPL-3.0-or-later
typedef struct { int counts[8]; float odds[100]; } Odds;    // odds[n]: strength of the first n attackers against the defenders and their helpers
// counts: strength and number of the soldiers inside, of those who come to help, of the attackers from the nearest building, of all other attackers
#ifndef S2_BASE
static int oddsOf(u8* pl, u8* fort, Odds* o) { return ((int (THISCALL*)(u8*, u8*, u8*, int, int, Odds*))0x00464CC0)(AT(GAME(), 0x54, u8*), pl, fort, 1, 1, o); }
static int wayBetween(u8* to, u8* from) {                   // in fields; more than any other number: there is none
    int a[8], b[8]; void* (__cdecl* node)(int*, int, int) = (void* (__cdecl*)(int*, int, int))0x00464370;      // the way counts its fields from one
    return ((int (THISCALL*)(u8*, void*, void*))0x005F1E00)(AT(GAME(), 0x44, u8*) + 0x64, node(b, AT(to, B_POS, int), AT(to, B_POS + 4, int)), node(a, AT(from, B_POS, int), AT(from, B_POS + 4, int)));
}
#else
// The search for a way is slow, so the results are kept for a while, as Vikings does it. When they are thrown away depends only on the
// time of the game, so it is the same for all players of a network game.
static int wayBetween(u8* to, u8* from) {
    static struct { u32 key; int way; } known[4096]; static u32 world, since; int *a = &AT(to, B_DOOR, int), *b = &AT(from, B_DOOR, int), wide = *(int*)0x006C0BF0;
    u32 tick = AT(GAME(), GAME_TICK, u32), w = AT(GAME(), GAME_WORLD, u32), key = (u32)(a[1] * wide + a[0]) << 16 ^ (u32)(b[1] * wide + b[0]), i = key * 2654435761u >> 20;
    if (w != world || tick > since + 111 || tick < since) { memset(known, 0, sizeof(known)); world = w; since = tick; }
    if (known[i].key == key && key) return known[i].way;
    u8* finder = AT(AT(GAME(), 0x34, u8*), 0x3C, u8*); ((void (THISCALL*)(u8*, int*, int*, int))0x0053A330)(finder, a, b, 0);
    known[i].key = key; return known[i].way = AT(finder, 0x18, int) == 2 ? ((int (THISCALL*)(u8*))0x0053A590)(finder) : 0x7FFFFFFF;
}
static int complete(u8* b) { return AT(b, B_WORK_A, float) <= 0.0f && AT(b, B_WORK_B, float) <= 0.0f; }
static int sameLand(u8* a, u8* b) {
    int wide = *(int*)0x006C0BF0, *land = AT(AT(AT(GAME(), 0x34, u8*), 0x2C, u8*), 0x1C, int*);
    return land[AT(a, B_POS + 4, int) * wide + AT(a, B_POS, int)] == land[AT(b, B_POS + 4, int) * wide + AT(b, B_POS, int)];
}
static int reachOf(int d) { return d >= 24 ? 0 : d > 12 ? 36 - d : 24; }       // of 24 parts, those who go so far
static int fartherThan(u8* fort, u8* b, int d) { return d > 0 && wayBetween(fort, b) >= 2 * d; }
static int sendsAgainst(u8* fort, u8* b) {                  // how many of the soldiers in b may attack
    u32 at = AT(b, B_ATTACKERS, u32); int d, n = 0;
    if (AT(AT(b, B_TYPE, u8*), TYPE_IS_DEPOT, u8) || !complete(b) || (at && AT(b, B_ATTACKERS + 4, u32) - at >= 4) || !sameLand(fort, b)) return 0;
    d = ((int (THISCALL*)(int*, int*))0x00539150)(&AT(fort, B_POS, int), &AT(b, B_POS, int)); if (!reachOf(d)) return 0;
    for (u8** q = AT(b, B_SOLDIERS_BEGIN, u8**); q != AT(b, B_SOLDIERS_END, u8**); q++) n += ((int (THISCALL*)(u8*))0x004F7490)(((u8* (THISCALL*)(u8*))0x005FE240)(*q)) & 0xFF;
    n = (int)((float)(n - 1) * AT(AT(b, B_PLAYER, u8*), PLAYER_SEND, float) * (float)reachOf(d) * (1.0f / 24.0f));
    return n > 0 && !fartherThan(fort, b, d) ? n : 0;
}
static int helpsAgainst(u8* fort, u8* b) {                  // how many of the soldiers in b come to defend a neighbour
    int d, n; if (AT(AT(b, B_TYPE, u8*), TYPE_IS_DEPOT, u8) || AT(AT(b, B_TYPE, u8*), 0xF0, int) <= 0 || !complete(b) || !sameLand(fort, b)) return 0;
    d = ((int (THISCALL*)(int*, int*))0x00539150)(&AT(fort, B_POS, int), &AT(b, B_POS, int)); if (!reachOf(d)) return 0;
    n = (int)((float)(((int (THISCALL*)(u8*))0x005E7FF0)(b + B_SOLDIERS) - 1) * AT(AT(b, B_PLAYER, u8*), 0x160, float) * (float)reachOf(d) * (1.0f / 24.0f));
    return n > 0 && !fartherThan(fort, b, d) ? n : 0;
}
static float healthOf(u8* b, int rank) {                    // of all soldiers of this rank inside
    float sum = 0.0f; u8* ranks = ((u8* (*)(void))0x00435C70)() + 0xAC;
    for (u8** q = AT(b, B_SOLDIERS_BEGIN, u8**); q != AT(b, B_SOLDIERS_END, u8**); q++) {
        u8* s = ((u8* (THISCALL*)(u8*))0x005FE240)(*q);
        if ((((int (THISCALL*)(u8*))0x004F66B0)(s) & 0xFF) && ((int (THISCALL*)(u8*, const u32*))0x0043D2C0)(ranks, &AT(s, 0x58, u32)) == rank) sum += AT(s, 0x248, float);
    }
    return sum;
}
static void addMen(u8* b, int left, int strongFirst, int* one, int* two) {     // the first "left" of them, into one or two pairs of strength and number
    float* lives = (float*)(((u8* (*)(void))0x00435C70)() + 0xAC + 0x14);
    for (int i = 0; i < 5 && left > 0; i++) {
        int rank = strongFirst ? 4 - i : i, n = RANK_COUNT(b, rank); if (n <= 0) continue;
        float health = healthOf(b, rank) / ((float)n * lives[rank]), worth = (float)(rank + 1) * 0.8f; if (worth < 1.0f) worth = 1.0f;
        if (n > left) n = left;
        int s = (int)((float)n * worth * health); one[0] += s; one[1] += n; if (two) { two[0] += s; two[1] += n; }
        left -= n;
    }
}
static int oddsOf(u8* pl, u8* fort, Odds* o) {
    u8 *w = AT(GAME(), GAME_WORLD, u8*), *owner = AT(fort, B_PLAYER, u8*); int nearest = 0x7FFFFFFF, *c = o->counts; memset(o, 0, sizeof(*o));
    if (((int (THISCALL*)(u8*, u8*, u8*))BASE_AT(0x005EA0F0))(AT(GAME(), 0x44, u8*) + 0x64, fort, pl) <= 0) return 0;      // its land does not touch ours, or nobody can go
    for (u8** b = AT(w, WORLD_MIL_BEGIN, u8**); b != AT(w, WORLD_MIL_END, u8**); b++) {
        int of = AT(AT(*b, B_PLAYER, u8*), PLAYER_INDEX, int), n;
        if (of == AT(pl, PLAYER_INDEX, int)) {
            if ((n = sendsAgainst(fort, *b)) <= 0) continue;
            int d = ((int (THISCALL*)(int*, int*))0x00539150)(&AT(*b, B_POS, int), &AT(fort, B_POS, int)), first = d < nearest; if (first) { nearest = d; c[4] = c[5] = 0; }
            addMen(*b, n, 1, c + 6, first ? c + 4 : NULL);
        } else if (of == AT(owner, PLAYER_INDEX, int)) {
            int inside = *b == fort; n = inside ? ((int (THISCALL*)(u8*))0x005E7FF0)(fort + B_SOLDIERS) : helpsAgainst(fort, *b);
            if (n > 0) addMen(*b, n, AT(owner, 0x15C, int) == 1, inside ? c : c + 2, NULL);
        }
    }
    c[6] -= c[4]; c[7] -= c[5]; int all = c[5] + c[7]; if (all <= 0) return 0;
    if (c[1] + c[3] == 0) { o->odds[1] = 100.0f; if (all < 100) o->odds[all] = 100.0f; return 1; }
    float first = c[5] > 0 ? (float)c[4] / (float)c[5] : 0.0f, rest = c[7] > 0 ? (float)c[6] / (float)c[7] : 0.0f, help = c[3] > 0 ? (float)c[2] / (float)c[3] : 0.0f, attack = 0.0f, defence = (float)c[0];
    for (int i = 1; i <= all && i < 100; i++) { attack += i <= c[5] ? first : rest; if (i <= c[3]) defence += help; o->odds[i] = attack / defence; }
    return 1;
}
#endif
