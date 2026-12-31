// Better AI: changes how the game's own computer player decides, without giving it any bonus.
//   - goals follow the map: gold and coal first when there is gold, weapons first when there is none
//   - expands toward the deposits it lacks, at any distance, and without pauses while it has material
//   - spreads its buildings and claims new land instead of packing one area
//   - trains recruits in a few full buildings behind the border and sends the generals to the front
//   - attacks as soon as it has generals; with what it has when it sees no way to train any
// In a network game every computer works out all AI players itself. So everything here depends only on the state of the
// game and on the settings, never on the clock, the screen or random numbers of its own. All players need the same mod
// version and the same [BetterAI] settings; the check code shown at the start of a game tells whether they match.
// Licence: GPL-3.0-or-later
#include "s2mod.h"
#include "sigs_better_ai.h"
#include "lang.h"
S2_RUNTIME

#define RULES_VERSION 140                                    // raise whenever a decision changes: part of the check code

enum {
    GAME_AI = 0x58, WORLD_BUILDINGS_BEGIN = 0x08, WORLD_BUILDINGS_END = 0x0C,
    PLAYER_USED = 0x164, PLAYER_STOCK = 0x114, PLAYER_STRONG_FIRST = 0x15C,
    AI_MAP = 0x08, AI_SETTINGS = 0x0C, AI_CELL_SYSTEM = 0x60, AI_VISITS = 0x6C, AI_REGIONS = 0x8C, AI_PLAYER = 0x04, AI_PLAYERS = 0x10, AI_ACTIVE = 0x10, AI_CONSTRUCTION = 0x1C, AI_CELLS = 0x60, AI_MILITARY = 0x64,
    CON_SOURCE = 0x38, CON_STEP = 0x254,
    MOD_AI = 0x04, EXPAND_WAIT = 0x4C,
    ATTACK_TARGET = 0x08, ATTACK_RUNNING_X = 0x10, TARGET_CELL_X = 0x14, TARGET_PLAYER = 0x24,
    REQUEST_FOR_LO = 0x30, REQUEST_FOR_HI = 0x34,
    INLAND = 25                                             // fields to the nearest enemy from which the AI empties its buildings
};
#define T_QUARRY    0x043185F3u
#define T_WOODCUT   0x5A926FA3u
#define T_HUNTER    0x3C10E223u
#define T_FISHER    0x3EF3BC43u
#define T_FORESTER  0x3FF43D23u
#define T_SAWMILL   0x918FF373u
#define T_DEPOT     0xB3965083u
#define T_HARBOR    0xCF526FF3u
#define T_SHIPYARD  0x78F8184Eu
#define G_WOOD      0xCD6EC133u
#define G_BOARDS    0xC5C945A3u
#define G_STONE     0x55E952D3u
#define G_GRANITE   0x55E952D2u                             // only here: the stone inside the mountains; G_STONE in the map is then the rocks on the ground
#define G_COAL      0x7068DCD3u
#define G_GOLD      0x4F41C633u
#define G_IRON      0xEC5020BEu
#define G_WEAPON    0xA8483903u
#define G_BEER      0x58647DA3u
#define G_DONKEY    0x2448356Eu
#define G_FISH      0x4012E5A3u
#define T_CATAPULT  0xA1445EF3u
#define B_WORKING   0x260                                   // 0: the production (or the bombardment) is stopped

static const S2Host* g_host;
static struct { int goals, expand, area, orders, sites, camps, attack, generals, crush, patience, roads, march; } C;
// Numbers that decide how one computer player plays. Training changes them, one set per player.
#define GENES(X) X(AREA,8,4,20) X(SITES,5,3,10) X(FORT_SITES,2,1,4) X(FORT_BOARDS,40,10,80) X(FIRST_WOODCUTTERS,2,1,5) X(WOODCUTTERS_PER_SAWMILL,2,1,6) \
    X(SAWMILLS,3,1,5) X(SAWMILL2_AT,2,1,8) X(SAWMILL3_AT,5,3,12) X(FORESTERS_RICH,40,0,150) X(FORESTERS_POOR,50,10,200) X(TREES_POOR,8,2,40) X(WOOD_ENOUGH,80,20,300) \
    X(FISHERS_EARLY,2,0,5) X(FISHERS_LATE,5,1,8) X(FORTS_PER_HUNTER,8,3,30) X(INDUSTRY_BOARDS,6,0,25) X(INDUSTRY_TIME,1500,300,2700) X(INDUSTRY_READY,8,4,25) \
    X(MINTS,2,1,3) X(SMITHIES,3,1,4) X(SMELTERS,4,1,6) X(GOLD_MINES,3,1,5) X(COAL_MINES,6,2,10) X(IRON_MINES,4,1,6) X(FARMS,8,2,14) X(FARMS_FIRST,2,1,5) \
    X(MILLS,2,1,3) X(BREWERIES,2,1,3) X(PIGS,2,0,3) X(BAKERIES,3,1,4) X(WELLS,4,1,6) X(FORTS_PER_DEPOT,4,2,20) \
    X(QUARRY_STONE,40,10,100) X(STONE_LOW,15,5,60) X(EXPAND_BOARDS,6,2,20) X(EXPAND_TICKS,62,31,311) X(EXPAND_TICKS_BUSY,155,62,622) \
    X(WEAPONS_BOARDS,30,8,80) X(DONKEY_TIME,1200,600,3000) X(LARGE_FORT_BOARDS,8,4,40) X(BORDER,32,16,48) \
    X(CAMPS,3,1,8) X(RECRUITS_PER_CAMP,20,5,60) X(GENERALS,3,1,15) X(CRUSH,25,11,60) X(PATIENCE,8,3,30) X(WOOD_NEEDS,4,2,10) X(WOOD_MIN,12,2,60) X(WOOD_PRIO,25,5,60) X(FORESTER_PRIO,15,5,60) X(FORT_NEW,4,1,12) X(FORT_GOAL,5,0,20) X(FORT_CROWD,12,0,60) X(FORT_ENEMY,0,0,1) X(WOOD_FAR,3,0,12) X(WOOD_CROWD,12,0,60) X(PACE_BOARDS,15,5,40) X(FORT_CHASE,5,1,10) X(RICH_BOARDS,40,6,120) X(RICH_SITES,5,0,15) X(MARCH_GENERALS,8,2,40) X(MARCH_ODDS,13,8,30) X(AHEAD_BOARDS,24,10,80) X(CLEAR_GAIN,90,20,300) X(CLEAR_FROM,300,0,1500) X(CLEAR_PAUSE,120,20,600) X(QUARRIES_EARLY,4,1,6) X(SAWMILL_FAR,28,18,60) X(SAWMILL_MOVE,50,30,150) X(PLACE_ANY,1,0,1) X(AHEAD_MORE,1,0,1) X(BACKOFF,90,0,180) X(DROP_WOOD,120,20,999) X(RICH_STEP,15,2,30) X(GOLD_FIRST,8,4,99) X(FOOD_FIRST,8,4,99) X(TOOLS_FIRST,2,0,9) X(LOG_JAM,10,4,99) X(SAWMILLS_MOST,4,3,4) X(ROOM,1,0,1) X(ROOM_FAR,40,14,60) X(ROOM_KEEP,60,0,300) X(ASSAULT,8,0,40) X(FORTS_APART,3,0,8) X(COAL_LOW,8,0,40) X(COAL_SHARE,15,5,40) X(DEPOT_FAR,26,0,60) X(DEPOT_BOARDS,12,4,60) X(ORIGINAL,0,0,1) X(QUEUE,1,0,1) X(DONKEYS_BOARDS,12,0,60) X(SCALE,10,0,30) X(SCALE_BOARDS,25,5,100) X(WEAKEST,4,0,20) X(DEPOT_MANY,4,1,10) X(FOCUS,14,0,30) X(FOCUS_GENERALS,8,2,40) X(CATAPULTS,10,0,10) X(CATAPULT_STONE,25,10,200) X(DEFEND,12,0,30) X(DEFEND_NEAR,18,8,30) X(STEADY,60,0,300) X(REST,10,0,40) X(SITES_SIZE,40,0,200) X(HOLD,16,0,40) X(COINS_FIRST,20,0,60) X(CATAPULT_FORTS,2,0,20) X(CATAPULT_EACH,1,0,50) X(FLOW,2,0,10) X(FARM_SHARE,13,5,30) X(CHAIN_BOARDS,20,6,60) X(QUARRY_BOARDS,10,6,40) X(ARMS,30,0,60) X(WOOD_SIZE,60,0,200) X(BOOM,18,0,99) X(WOOD_KEEP,8,0,30) X(COINS_OUT,12,0,99) X(FRONT,4,0,12) X(SEND,100,100,1000) X(SHARE,0,0,100) X(MEAT,3,0,40) X(FOOD,20,10,30) X(GRAIN,1,0,1) X(FIELDS,6,0,15) X(SOIL,5,0,12) X(ORE_LOW,200,0,900) X(LODE,1,0,1) X(PREY,60,0,300) X(SPARE,1,0,1) X(MATCH,8,0,40) X(DEAL,1,0,1) X(EMPTY,0,0,25) X(LOOKOUT,1,0,1) X(WIDE,1,0,1) X(POOR_SOIL,2,0,12) X(WATER,20,0,100) X(AVAIL,0,0,1) X(GRANITE_FORTS,14,5,99) X(GATHER,12,0,40) X(CATAPULT_REACH,14,0,20) X(FORT_NEAR,9,5,20) X(FORT_CONTEST,40,0,200) X(WAVES,8,0,8) X(WAVE_ODDS,12,10,40) X(WAVE_AGAIN,5,0,30) X(BLIND,1,0,1) X(RAID,13,0,60) X(DRILL,1,0,1) X(DRILL_FROM,18,12,25) X(DRILL_REAR,25,14,25) X(FOREST,0,0,6) X(FOREST_EVERY,10,3,30) X(MINT_RUSH,0,0,60) X(MARCH_IDLE,8,0,60) X(MARCH_WEAK,60,0,120) X(WOOD_HUNGER,0,0,10) X(CUT_MOVE,0,0,60) X(MARCH_FIRST,0,0,40) X(BASE_APART,10,4,20) X(BASE_SIZE,2,1,3) X(FRONT_UP,0,0,1) X(FINISH,20,0,60) X(FINISH_ODDS,12,8,30) X(NO_REACH,1,0,1) X(ATTACK_PACE,160,0,640) X(CATAPULT_FRONT,3,0,4) X(CATAPULT_START,15,5,100) X(FLAG_REACH,1,0,1) X(CATAPULT_CLEAR,0,0,1) X(FOOD_STOCK,6,0,40) X(GATHER_TIME,240,60,1200) X(BEST_DEPOT,1,0,1) X(FILL,20,0,30) X(AIM,12,0,30) X(ROAD_TRIES,5,0,7) X(CROWD,0,0,60) X(FULL,1,0,1) X(MASS,12,0,40) X(LEAST,5,0,20) X(LINK,1,0,1) X(FRONT_IDLE,4,0,20) X(HUNGRY,1,0,1) X(AWAY,1,0,1) X(JOIN,5,0,40) X(BRIDGE,1,0,1) X(BASE_BOARDS,40,5,200) X(SEA,1,0,1) X(SEA_LAND,80,20,400) X(SEA_SITES,2,1,5) X(SEA_BOARDS,8,2,40) X(SEA_FORTS,5,1,30) X(SEA_SHIPS,4,1,12) X(SEA_ODDS,12,0,30) X(DOOR,2,0,3) X(CALM,1,0,1) X(FIRST,2,0,2) X(KEEP,40,0,60)
#define X(n, d, lo, hi) G_##n,
enum { GENES(X) GENE_COUNT };
#undef X
static short g_gene[8][GENE_COUNT], g_learned[GENE_COUNT];     // g_learned: what training found, for the opponent "Learned"
static short g_plain[GENE_COUNT]; static int g_onlyLearned;   // 1: the other computer players stay exactly as the game made them (the trainer switches this off)
static const short* genesOf(u8* pl);
enum { BRAIN_NONE, BRAIN_RULES, BRAIN_BEST, BRAIN_TRIES };       // the rules alone; the same with records; the trained network; the network with chance
static u8 g_brain[8]; static int g_brainTraining;
static int usesNet(u8* pl);
#define GENE(pl, n) (genesOf(pl)[G_##n])
#define PLAIN(pl) GENE(pl, ORIGINAL)                       // for measuring: this computer player thinks as the original does
#define PLAIN_AI(a) PLAIN(AT((a), AI_PLAYER, u8*))
static u32 g_code; static u8* g_world; static int g_toastIn;

// ---- what the rules look at ----
static u8* player(int i) { return AT(GAME(), GAME_PLAYERS, u8*) + 4 + i * PLAYER_SIZE; }
static u8* aiOf(u8* pl) {                                   // NULL: not a computer player
    if (!pl) return NULL;
    int i = AT(pl, PLAYER_INDEX, int); u8* s = AT(GAME(), GAME_AI, u8*);
    if (i < 0 || i > 7 || !s) return NULL;
    u8* a = AT(s, AI_PLAYERS + 4 * i, u8*);
    return a && AT(a, AI_ACTIVE, u8) ? a : NULL;
}
#define LEARNED 4                                            // number of this opponent in s2mods\\data\\scripts\\properties\\ai.lua; saved with the game
#define LEARNS(a) (AT(a, AI_SETTINGS, u8*) && AT(AT(a, AI_SETTINGS, u8*), -4, int) == LEARNED)
static const short* genesOf(u8* pl) {
    u8* a = aiOf(pl); u8* set = a ? AT(a, AI_SETTINGS, u8*) : NULL;
    return set && AT(set, -4, int) == LEARNED && !usesNet(pl) ? g_learned : g_onlyLearned ? g_plain : g_gene[AT(pl, PLAYER_INDEX, int) & 7];      // in front of the settings: their number
}
static int goods(u8* pl, u32 g) { return ((int (THISCALL*)(u8*, const u32*))0x004621E0)(pl + PLAYER_STOCK, &g); }
static int strength(u8* pl) { return ((int (__stdcall*)(u8*))0x00464B80)(pl); }     // all soldiers, weighted by rank
static int finished(u8* b) { return AT(b, B_WORK_A, float) <= 0.0f && AT(b, B_WORK_B, float) <= 0.0f; }
static u32 typeOf(u8* b) { return AT(AT(b, B_TYPE, u8*), TYPE_ID, u32); }
static int isNamed(u8* b, const char* name) {               // the type's internal name
    GameString* s = (GameString*)(AT(b, B_TYPE, u8*) + TYPE_NAME); const char* c = s->cap >= 16 ? s->u.ptr : s->u.buf;
    for (u32 i = 0; i < s->size; i++) if (!name[i] || c[i] != name[i]) return 0;
    return s->size && !name[s->size];
}
static int has(u8* pl, const char* name, int alsoSites) {   // number of buildings with this name
    u8* w = AT(GAME(), GAME_WORLD, u8*); int n = 0;
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++) n += AT(*b, B_PLAYER, u8*) == pl && isNamed(*b, name) && (alsoSites || finished(*b));
    return n;
}
static int count(u8* pl, u32 type) {                        // building sites included
    u8* w = AT(GAME(), GAME_WORLD, u8*); int n = 0;
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++) n += AT(*b, B_PLAYER, u8*) == pl && typeOf(*b) == type;
    return n;
}
#define EACH_FORT(b, pl) u8* w_ = AT(GAME(), GAME_WORLD, u8*); for (u8** b = AT(w_, WORLD_MIL_BEGIN, u8**); b != AT(w_, WORLD_MIL_END, u8**); b++) if (AT(*b, B_PLAYER, u8*) == (pl))
static int forts(u8* pl, int sitesOnly) { int n = 0; EACH_FORT(b, pl) n += !sitesOnly || !finished(*b); return n; }

// ---- deposits ----
// The AI has two maps of the deposits: squares of 4 x 4 and of 16 x 16 fields. It knows all of them from the start.
typedef struct { u32 vtable; int x, y; } Square;
typedef struct { int own, open, taken, failures; } Deposits; // amounts on own land, on nobody's land, on land of other players
#define LOST 12                                              // so many failed attempts for each deposit: cannot be reached
#define VISITS(a, sq)   AT(((u8* (THISCALL*)(u8*, Square*))0x005F9A90)(AT((a), AI_VISITS, u8*), (sq)), 4, u32)   // failed attempts to get there
static int reachable(u8* a, int region) {                   // land that this player can reach
    u8* set = AT(a, AI_REGIONS, u8*); u8* found = NULL;     // the game fills this list only after about two minutes
    int x = AT(a, 0x14, int), y = AT(a, 0x18, int), width = *(int*)0x006C0BF0, height = *(int*)0x006C0BF4;
    if (x >= 0 && y >= 0 && x < width && y < height && AT(AT(AT(GAME(), 0x34, u8*), 0x2C, u8*), 0x1C, int*)[y * width + x] == region) return 1;   // the headquarters' land
    ((void (THISCALL*)(u8*, u8**, int*))0x00604600)(set + 0xC, &found, &region);
    return found != AT(set, 0x10, u8*);
}
static Deposits deposits(u8* a, u32 good) {
    Deposits d = { 0, 0, 0, 1000 };
    u8* grid = AT(AT(a, AI_MAP, u8*), 0x7C, u8*); int w = AT(grid, 0x1C, int), h = AT(grid, 0x20, int), me = AT(AT(a, AI_PLAYER, u8*), PLAYER_INDEX, int);
    int* owner = AT(AT(AT(GAME(), 0x34, u8*), 0x1C, u8*), 0x14, int*); int width = *(int*)0x006C0BF0, height = *(int*)0x006C0BF4;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        u8* sq = AT(grid, 0x10, u8*) + (y * w + x) * 0x14;
        for (u8* e = AT(sq, 8, u8*); e != AT(sq, 0xC, u8*); e += 0x14) {
            if (AT(e, 4, u32) != good || AT(e, 0xC, int) <= 0 || !reachable(a, AT(e, 0x10, int))) continue;
            int fx = x * 4 + 2 < width ? x * 4 + 2 : width - 1, fy = y * 4 + 2 < height ? y * 4 + 2 : height - 1, o = owner[fy * width + fx];
            if (o == me) d.own += AT(e, 0xC, int);
            else if (o >= 0 && o < 8) d.taken += AT(e, 0xC, int);
            else {
                Square big = { 0x00699C94, x / 4, y / 4 }; int f = (int)VISITS(a, &big);
                d.open += AT(e, 0xC, int); if (f < d.failures) d.failures = f;
            }
        }
    }
    return d;
}
// Mines run dry after two or three hours. A deposit is looked for when the own land has at most ORE_LOW of it left, not only when
// there is none at all; what is missing completely comes first. ORE_LOW 0: as before.
static int missing(u8* a, const Deposits* d, int pass) { return !d->own || (pass && d->own <= GENE(AT(a, AI_PLAYER, u8*), ORE_LOW)); }
// ---- what a country has ----
enum { K_QUARRY, K_WOODCUTTER, K_FORESTER, K_SAWMILL, K_HUNTER, K_FISHER, K_FARM, K_MILL, K_BAKERY, K_WELL, K_BREWERY, K_PIGS, K_BUTCHER, K_DONKEYS, K_COAL,
       K_GOLD, K_IRON, K_STONE, K_SMELTER, K_MINT, K_SMITH, K_LOCKSMITH, K_DEPOT, K_HARBOR, K_CATAPULT, K_BARRACKS, K_GUARDHOUSE, K_TOWER, K_FORTRESS, KINDS };
static const char* const KIND[KINDS] = { "Stone Pit", "WoodcutterHut", "ForesterHouse", "Sawmill", "HuntingLodge", "FisherHut", "Farm", "Mill", "Bakery", "Spring",
    "Brewery", "Piggerey", "Slaughter House", "Donkey Breeding", "Coal Mine", "Gold Mine", "Iron Mine", "Stone Mine", "Smeltery", "Mint", "Smithy", "Locksmithery",
    "Depot", "Harbor", "Catapult", "Barracks", "GuardHouse", "Tower", "Fortress" };
static int kindOfType(u8* type) {                           // -1: none of these (headquarters, shipyard)
    static struct { u32 id; int kind; } known[64];          // id -> kind never changes
    u32 id = AT(type, TYPE_ID, u32); int slot = (int)((id >> 4 ^ id >> 14) & 63);
    if (known[slot].id == id) return known[slot].kind;
    GameString* s = (GameString*)(type + TYPE_NAME); const char* c = s->cap >= 16 ? s->u.ptr : s->u.buf; int k;
    for (k = KINDS - 1; k >= 0; k--) { u32 i = 0; while (i < s->size && KIND[k][i] && KIND[k][i] == c[i]) i++; if (i == s->size && !KIND[k][i]) break; }
    known[slot].id = id; known[slot].kind = k;
    return k;
}
typedef struct { int all[KINDS], done[KINDS], sites, fortSites, ready; } Census;     // building sites are in `all`, not in `done`; stuck ones not in `sites`
static int isStuck(u8* b);
static void census(u8* pl, Census* c) {
    memset(c, 0, sizeof(*c));
    u8* w = AT(GAME(), GAME_WORLD, u8*);
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++) {
        if (AT(*b, B_PLAYER, u8*) != pl) continue;
        int k = kindOfType(AT(*b, B_TYPE, u8*)), f = finished(*b);
        int s = !f && !isStuck(*b);
        c->ready += f; c->sites += s; c->fortSites += s && k >= K_BARRACKS;
        if (k >= 0) { c->all[k]++; c->done[k] += f; }
    }
}

// ---- progress of the training ----
// What an AI has achieved toward generals. Without any progress for some minutes it sees no chance and fights with what
// it has. Not in savegames: starts again after loading, on all computers of a network game alike.
static struct { u32 world; float when, seen; int score; } g_progress[8]; static int g_reset;
static float now(void) { return AT(GAME(), GAME_SECONDS, float); }
static int soldiersInStock(u8* pl, int rank) { return goods(pl, ((u32* (THISCALL*)(u8*, int))0x0043D300)(((u8* (*)(void))0x00435C70)() + 0xAC, rank)[0]); }
static int coins(u8* pl) { int n = goods(pl, GOOD_COIN); EACH_FORT(b, pl) n += STOCK_COUNT(*b, &(u32){ GOOD_COIN }); return n; }
static void watchSites(u8* pl, int fresh);
static void result(u8* pl, Census* c);
static void watchWork(u8* pl); 
#define SOIL_OF(x, y) ((float (THISCALL*)(u8*, int*))0x00464550)(AT(GAME(), 0x54, u8*), (int[2]){ x, y })       // fields around on which a farmer can sow, 0..12
static void noRoom(u8* a, u32 type); static void goodsFirst(u8* pl, int fresh); static u8* aiOf(u8* pl); static int hungry(u8* pl, const Census* c); static void sayFarmGround(u8* pl); static int recruits(u8* pl); static void sayRoads(u8* pl); static int away(int x, int y, const int* at); static void sayWork(u8* pl); static void linkForts(u8* pl, int fresh); static int isIsland(u8* pl, u8* b); static int limitOf(u8* b); static void say(u8* pl, const char* text, const Deposits* g);
static void watchProgress(u8* pl) {
    Census c; census(pl, &c);
    int i = AT(pl, PLAYER_INDEX, int), score = coins(pl) + 10 * (c.all[K_MINT] + c.all[K_GOLD] + c.all[K_COAL]) + forts(pl, 0);
    EACH_FORT(b, pl) for (int r = 1; r < 5; r++) score += 3 * r * RANK_COUNT(*b, r);
    for (int r = 1; r < 5; r++) score += 3 * r * soldiersInStock(pl, r);
    float t = now(); u32 world = AT(GAME(), GAME_WORLD, u32);
    int fresh = g_progress[i].world != world || t < g_progress[i].seen || t > g_progress[i].seen + 60.0f;
    if (fresh || score > g_progress[i].score) g_progress[i].when = t;
    if (!fresh && (int)(t / 600.0f) != (int)(g_progress[i].seen / 600.0f)) { result(pl, &c); sayWork(pl); sayRoads(pl); sayFarmGround(pl); }     // every ten minutes of game time
    g_progress[i].world = world; g_progress[i].seen = t; g_progress[i].score = score;
    linkForts(pl, fresh); goodsFirst(pl, fresh); watchSites(pl, fresh); watchWork(pl);
}
static float since(int player) {                            // seconds without progress; 0 right after a start or loading, on every computer alike
    player &= 7;
    return g_reset || g_progress[player].world != AT(GAME(), GAME_WORLD, u32) ? 0.0f : now() - g_progress[player].when;
}
static int canTrain(u8* a) {                                // is there a way to get coins?
    u8* pl = AT(a, AI_PLAYER, u8*); int i = AT(pl, PLAYER_INDEX, int);
    if (coins(pl)) return 1;
    Deposits g = deposits(a, G_GOLD), c = deposits(a, G_COAL);
    if ((!g.own && (!g.open || g.failures >= LOST)) || (!c.own && (!c.open || c.failures >= LOST))) return 0;   // none left, or enemies hold it
    return since(i) < GENE(pl, PATIENCE) * 60.0f;
}

// ---- what to build when ----
// The way experienced players build: wood and stone first and new land from the start; more wood; industry only on land with
// deposits; never more than a few building sites at a time, because every one takes boards and carriers from the others.
static int fishNearby(u8* a) {                              // water with fish at the own coast
    u8* grid = AT(AT(a, AI_MAP, u8*), 0x7C, u8*); int w = AT(grid, 0x1C, int), h = AT(grid, 0x20, int), me = AT(AT(a, AI_PLAYER, u8*), PLAYER_INDEX, int);
    int* owner = AT(AT(AT(GAME(), 0x34, u8*), 0x1C, u8*), 0x14, int*); int width = *(int*)0x006C0BF0, height = *(int*)0x006C0BF4;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        u8* sq = AT(grid, 0x10, u8*) + (y * w + x) * 0x14;
        for (u8* e = AT(sq, 8, u8*); e != AT(sq, 0xC, u8*); e += 0x14) {
            if (AT(e, 4, u32) != G_FISH || AT(e, 0xC, int) <= 0) continue;
            for (int k = 0; k < 5; k++) {
                int fx = x * 4 + 2 + (k == 1 ? 4 : k == 2 ? -4 : 0), fy = y * 4 + 2 + (k == 3 ? 4 : k == 4 ? -4 : 0);
                if (fx >= 0 && fy >= 0 && fx < width && fy < height && owner[fy * width + fx] == me) return 1;
            }
        }
    }
    return 0;
}
static int hasGold(const Deposits* g) { return g->own || (g->open && g->failures < LOST); }
static int industryOpen(u8* a, const Census* c) {
    if (c->all[K_GOLD] + c->all[K_COAL] + c->all[K_IRON] + c->all[K_MINT] + c->all[K_SMELTER] > 0) return 1;
    if (c->done[K_SAWMILL] < 1 || c->done[K_WOODCUTTER] < GENE(AT(a, AI_PLAYER, u8*), FIRST_WOODCUTTERS)) return 0;
    Deposits g = deposits(a, G_GOLD), k = deposits(a, G_COAL), e = deposits(a, G_IRON);
    if (hasGold(&g) ? g.own : k.own + e.own) return 1;       // on land with deposits: gold, or coal and iron where no gold can be had
    return (!hasGold(&g) && !hasGold(&k) && !hasGold(&e) && c->ready >= GENE(AT(a, AI_PLAYER, u8*), INDUSTRY_READY)) || now() >= (float)GENE(AT(a, AI_PLAYER, u8*), INDUSTRY_TIME);     // nothing to be had, or it takes too long: use the land there is
}
static int trees(u8* a) {
    u8* cells = AT(a, AI_CELL_SYSTEM, u8*); int n = 0;
    for (u8** c = AT(cells, 0x10, u8**); c != AT(cells, 0x14, u8**); c++) n += ((int (THISCALL*)(u8*, u8*, u32))0x00604CD0)(cells, *c, G_WOOD);
    return n;
}
static int bare(u8* pl);
static int richSites(u8* pl) {                              // boards pile up: so many more sites at once
    int boards = goods(pl, G_BOARDS), more = boards >= GENE(pl, RICH_BOARDS) ? 1 + (boards - GENE(pl, RICH_BOARDS)) / GENE(pl, RICH_STEP) : 0;
    return more > GENE(pl, RICH_SITES) ? GENE(pl, RICH_SITES) : more;
}
static int boom(u8* pl) {                                   // BOOM (0: off): with so many boards in stock and more, the limits below go up
    int boards = goods(pl, G_BOARDS), from = GENE(pl, BOOM), n = from && boards >= from ? 1 + (boards - from) / 7 : 0; return n > 12 ? 12 : n;
}
static int siteLimit(u8* pl, const Census* c) {             // SITES_SIZE: a large country works at one more site for so many buildings; 0: it does not
    int size = GENE(pl, SITES_SIZE); return GENE(pl, SITES) + (boom(pl) > richSites(pl) ? boom(pl) : richSites(pl)) + (size && goods(pl, G_BOARDS) >= 20 ? c->ready / size : 0);
}
// How the buildings of each kind are doing: the mean of the last minutes, in 16ths of a building. Not in savegames.
#define B_WORKER      0xB8                                  // the one who works there, 0: nobody
#include "hasall.h"                                        // HAS_ALL: somebody works there, it is not stopped and has its goods
static struct { u32 world; float next; int done[KINDS], nobody[KINDS], waits[KINDS], made[KINDS]; } g_work[8];
static void watchWork(u8* pl) {
    int p = AT(pl, PLAYER_INDEX, int) & 7, n[3][KINDS]; u32 world = AT(GAME(), GAME_WORLD, u32); float t = now(); u8* w = AT(GAME(), GAME_WORLD, u8*);
    if (g_work[p].world == world && t < g_work[p].next && g_work[p].next < t + 60.0f) return;
    int fresh = g_work[p].world != world || g_work[p].next > t + 60.0f || t > g_work[p].next + 60.0f; if (fresh) memset(&g_work[p], 0, sizeof(g_work[p]));
    g_work[p].world = world; g_work[p].next = t + 15.0f; memset(n, 0, sizeof(n)); memset(g_work[p].made, 0, sizeof(g_work[p].made));
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++) {
        if (AT(*b, B_PLAYER, u8*) != pl || !finished(*b)) continue;
        int k = kindOfType(AT(*b, B_TYPE, u8*)); if (k < 0 || k >= K_DEPOT) continue;
        n[0][k]++; g_work[p].made[k] += AT(*b, 0x264, int);
        if (!AT(*b, B_WORKER, u32)) n[1][k]++; else if (AT(*b, B_WORKING, u8) && !HAS_ALL(*b)) n[2][k]++;
    }
    for (int k = 0; k < K_DEPOT; k++) { int* v[3] = { &g_work[p].done[k], &g_work[p].nobody[k], &g_work[p].waits[k] }; for (int i = 0; i < 3; i++) *v[i] = fresh ? 16 * n[i][k] : (*v[i] * 7 + 16 * n[i][k] + 4) / 8; }
}
// FLOW (0: off): more than one of so many buildings of a kind waits for goods. Then not more of the same helps, but more of
// what they wait for: mines wait for food, bakeries for mills, and in the end everything waits for the grain of the farms.
static int waiting(u8* pl, int k) {
    int p = AT(pl, PLAYER_INDEX, int) & 7, flow = GENE(pl, FLOW);
    return flow && !g_reset && g_work[p].world == AT(GAME(), GAME_WORLD, u32) && g_work[p].done[k] >= 8 && g_work[p].waits[k] * flow > g_work[p].done[k];
}
// Where goods wait: flags, full ones, goods on them; and for each farm what it made, what waits at its flag and what stands around.
static int garrisonOf(u8* b, int real); static int rankGood(int r);
static void sayRoads(u8* pl) {
    u8* list = AT(GAME(), 0x50, u8*); if (!list) return;
    list += AT(pl, PLAYER_INDEX, int) * 16; char t[280]; int flags = 0, full = 0, sum = 0, at = 0; u8* w = AT(GAME(), GAME_WORLD, u8*); u8 **f = AT(list, 0x8C, u8**), **e = AT(list, 0x90, u8**);
    for (u8** q = f; q && q < e; q++) { int n = AT(*q, 0x8C, u8*) ? (int)(AT(*q, 0x90, u8*) - AT(*q, 0x8C, u8*)) / 32 : 0; flags++; sum += n; full += n >= *(int*)0x006C46F8; }
    wsprintfA(t, "roads: %d flags, %d full, %d goods wait", flags, full, sum);    say(pl, t, NULL);
    static const struct { u32 id; const char* name; } STOCK[] = { { 0x17626A03u, "grain" }, { 0xE70C72D3u, "flour" }, { 0xA9676263u, "water" }, { 0x90AB8923u, "bread" }, { 0xAD0D6C63u, "meat" }, { G_FISH, "fish" }, { G_COAL, "coal" }, { G_IRON, "ore" },
        { 0x8198BF23u, "iron" }, { G_GOLD, "gold" }, { G_BEER, "beer" }, { G_WEAPON, "swords" }, { 0x1EEBCF03u, "shields" }, { G_DONKEY, "donkeys" }, { G_BOARDS, "boards" }, { G_WOOD, "logs" }, { G_STONE, "stones" } };
    at = wsprintfA(t, "stock: privates to train %d,", recruits(pl)); for (int i = 0; i < (int)(sizeof(STOCK) / sizeof(STOCK[0])); i++) at += wsprintfA(t + at, " %s %d", STOCK[i].name, goods(pl, STOCK[i].id)); { u8* a = aiOf(pl); if (a) { Deposits k = deposits(a, G_COAL), o = deposits(a, G_IRON), g = deposits(a, G_GOLD); say(pl, t, NULL); wsprintfA(t, "ground: own/free coal %d/%d ore %d/%d gold %d/%d", k.own, k.open, o.own, o.open, g.own, g.open); } }
    say(pl, t, NULL);
    { int g[3] = { 0, 0, soldiersInStock(pl, 4) }, all[3] = { 0, 0, 0 }, empty = 0, border = 0; for (int r = 0; r < 5; r++) all[2] += soldiersInStock(pl, r);
      EACH_FORT(b, pl) if (!AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8)) { int i = AT(*b, B_ENEMY_DIST, int) >= INLAND, in = 0; for (int r = 0; r < 5; r++) in += RANK_COUNT(*b, r); all[i] += in; g[i] += RANK_COUNT(*b, 4); if (!i) { border++; empty += !in; } }
      Census shooters; census(pl, &shooters);
      wsprintfA(t, "army: generals/all at the border %d/%d in %d forts (%d empty), behind it %d/%d, in warehouses %d/%d, coins %d, catapults %d/%d, stone %d", g[0], all[0], border, empty, g[1], all[1], g[2], all[2], coins(pl), shooters.done[K_CATAPULT], shooters.all[K_CATAPULT], goods(pl, G_STONE)); }
    say(pl, t, NULL);
    if (GENE(pl, DRILL)) {
        static char q[560]; int n = wsprintfA(q, "posts:");
        for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**) && n < 500; b++) if (AT(*b, B_PLAYER, u8*) == pl && AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8) && finished(*b)) {
            int low = 0; for (int r = 0; r < 4; r++) low += ((int (THISCALL*)(u8*, const u32*))0x004621E0)(*b + B_DEPOT_STOCK, &(u32){ rankGood(r) });
            n += wsprintfA(q + n, " depot %d,%d %d+%d", AT(*b, B_POS, int), AT(*b, B_POS + 4, int), low, ((int (THISCALL*)(u8*, const u32*))0x004621E0)(*b + B_DEPOT_STOCK, &(u32){ rankGood(4) })); }
        EACH_FORT(b, pl) if (n < 520 && finished(*b) && !AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8) && AT(*b, B_ENEMY_DIST, int) < INLAND) {
            int in = 0; for (int r = 0; r < 5; r++) in += RANK_COUNT(*b, r);
            n += wsprintfA(q + n, " %d,%d:%d/%d+%d/%d~%d%s", AT(*b, B_POS, int), AT(*b, B_POS + 4, int), RANK_COUNT(*b, 4), in, (int)(AT(*b, 0x35C, u32) - AT(*b, 0x358, u32)) >> 2, garrisonOf(*b, 0), limitOf(*b), isIsland(pl, *b) ? "!" : ""); }
        say(pl, q, NULL); extern int g_fullOf_(int, int); int p = AT(pl, PLAYER_INDEX, int) & 7;
        wsprintfA(t, "border: %d soldiers for %d places in %d forts, %d privates kept for the camps, %d times asked for a fort outside the list", g_fullOf_(p, 0), g_fullOf_(p, 3), g_fullOf_(p, 2), g_fullOf_(p, 4), g_fullOf_(p, 5)); say(pl, t, NULL);
    }
    at = wsprintfA(t, "farms:");
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++) {
        if (AT(*b, B_PLAYER, u8*) != pl || typeOf(*b) != 0x07F63873u || !finished(*b)) continue;
        int x = AT(*b, B_POS, int), y = AT(*b, B_POS + 4, int), near4 = 0, wait = -1, least = 3;
        for (u8** o = AT(w, WORLD_BUILDINGS_BEGIN, u8**); o != AT(w, WORLD_BUILDINGS_END, u8**); o++) near4 += o != b && away(AT(*o, B_POS, int), AT(*o, B_POS + 4, int), (int[2]){ x, y }) < 5;
        for (u8** q = f; q && q < e; q++) { int d = away(AT(*q, 0x28, int), AT(*q, 0x2C, int), (int[2]){ x, y }); if (d < least) { least = d; wait = AT(*q, 0x8C, u8*) ? (int)(AT(*q, 0x90, u8*) - AT(*q, 0x8C, u8*)) / 32 : 0; } }
        if (at > 230) { say(pl, t, NULL); at = wsprintfA(t, "farms:"); }
        at += wsprintfA(t + at, " %d,%d=%d/%d/%d/%d", x, y, AT(*b, 0x264, int), wait, near4, (int)SOIL_OF(x, y));
    }
    say(pl, t, NULL);
    // each woodcutter: position = logs made so far / goods waiting at its flag / wood the AI's map has around it (two cells each way)
    { u8* a = aiOf(pl); static char q[700]; int n = wsprintfA(q, "cutters:");
      if (a) for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++) {
        if (AT(*b, B_PLAYER, u8*) != pl || (typeOf(*b) != T_WOODCUT && typeOf(*b) != T_FORESTER) || !finished(*b)) continue;
        u8* grid = AT(AT(a, AI_MAP, u8*), 0x7C, u8*); int gw = AT(grid, 0x1C, int), gh = AT(grid, 0x20, int), x = AT(*b, B_POS, int), y = AT(*b, B_POS + 4, int), wood = 0, wait = -1, least = 3;
        for (int v = y / 4 - 2; v <= y / 4 + 2; v++) for (int u = x / 4 - 2; u <= x / 4 + 2; u++) if (u >= 0 && v >= 0 && u < gw && v < gh) {
            u8* sq = AT(grid, 0x10, u8*) + (v * gw + u) * 0x14;
            for (u8* g = AT(sq, 8, u8*); g != AT(sq, 0xC, u8*); g += 0x14) if (AT(g, 4, u32) == G_WOOD && AT(g, 0xC, int) > 0) wood += AT(g, 0xC, int); }
        for (u8** z = f; z && z < e; z++) { int d = away(AT(*z, 0x28, int), AT(*z, 0x2C, int), (int[2]){ x, y }); if (d < least) { least = d; wait = AT(*z, 0x8C, u8*) ? (int)(AT(*z, 0x90, u8*) - AT(*z, 0x8C, u8*)) / 32 : 0; } }
        if (n > 500) { say(pl, q, NULL); n = wsprintfA(q, "cutters:"); }
        n += wsprintfA(q + n, " %s%d,%d=%d/%d/%d", typeOf(*b) == T_FORESTER ? "F" : "", x, y, AT(*b, 0x264, int), wait, wood); }
      say(pl, q, NULL); }
}
static void sayWork(u8* pl) {                               // kind working:nobody there:waits for goods (made)
    int p = AT(pl, PLAYER_INDEX, int) & 7; char t[280]; int at = wsprintfA(t, "work:");
    for (int k = 0; k < K_DEPOT; k++) if (g_work[p].done[k] >= 8) { if (at > 190) { say(pl, t, NULL); at = wsprintfA(t, "work:"); } at += wsprintfA(t + at, " %s %d:%d:%d(%d)", KIND[k], (g_work[p].done[k] + 8) / 16, (g_work[p].nobody[k] + 8) / 16, (g_work[p].waits[k] + 8) / 16, g_work[p].made[k]); }
    say(pl, t, NULL);
}
static struct { u32 world; float until[KINDS]; } g_noPlace[8];      // the construction serves one order at a time: nothing is tried again at once
static struct { u32 world; int x, y; float until, looked; } g_room[8];      // no place for a workshop or farm: where to clear, and until when no new trees
static int cramped(u8* pl) { int p = AT(pl, PLAYER_INDEX, int) & 7; return GENE(pl, ROOM) && !g_reset && g_room[p].world == AT(GAME(), GAME_WORLD, u32) && now() < g_room[p].until && g_room[p].until < now() + 400.0f; }
static int logJam(u8* pl) { return GENE(pl, LOG_JAM) < 99 && goods(pl, G_WOOD) >= GENE(pl, LOG_JAM); }      // logs wait in the warehouses: the sawmills are the narrow point, not the forest
static int finishedAll(const Census* c) { int n = 0; for (int k = 0; k < KINDS; k++) n += c->done[k]; return n; }
static int woodSize(u8* pl, const Census* c) {              // WOOD_SIZE (0: off): one more sawmill for so many buildings, while boards are short
    return GENE(pl, WOOD_SIZE) && goods(pl, G_BOARDS) < 40 ? finishedAll(c) / GENE(pl, WOOD_SIZE) : 0;
}
static int moreSawmills(u8* pl, const Census* c) {          // one more than usual, while there is somebody to work in it
    return logJam(pl) && c->done[K_SAWMILL] == c->all[K_SAWMILL] && c->all[K_SAWMILL] && c->all[K_SAWMILL] < GENE(pl, SAWMILLS_MOST) && goods(pl, 0x2195BC53u) + goods(pl, 0x3788FFC3u) > 0;
}
// Smelters, mints and smithies all burn coal. The number of coal mines follows from how many of them there are and from the
// stock: more mines while it is low, none while it is plenty. COAL_SHARE: mines for ten users; COAL_LOW 0: a fixed number.
static int coalUsers(const Census* c) { return c->all[K_SMELTER] + c->all[K_MINT] + c->all[K_SMITH]; }
static int coalMines(u8* pl, const Census* c) {
    int coal = goods(pl, G_COAL), users = coalUsers(c); if (!GENE(pl, COAL_LOW)) return GENE(pl, COAL_MINES);
    return coal < GENE(pl, COAL_LOW) ? 1 + (users * GENE(pl, COAL_SHARE) + 9) / 10 : coal < 4 * GENE(pl, COAL_LOW) ? 1 + users / 2 : 1;
}
static int coalShort(u8* pl, const Census* c) { return GENE(pl, COAL_LOW) && goods(pl, G_COAL) < GENE(pl, COAL_LOW) && c->done[K_COAL] < coalUsers(c); }
// SCALE (0: off): the fixed upper limits end every growth after two hours, while iron, coins and boards pile up. Here the food
// follows from the number of mines (SCALE farms for ten mines and one for each other user of grain), and the rest from the stock.
static int mostOf(u8* pl, const Census* c, int k) {
    int share = GENE(pl, SCALE), mines = c->all[K_COAL] + c->all[K_GOLD] + c->all[K_IRON], farms = c->all[K_FARM], n = 0, fixed = 0;
    switch (k) {
    case K_FARM: fixed = GENE(pl, FARMS); n = (mines * share + 9) / 10 + c->all[K_BREWERY] + c->all[K_PIGS] + c->all[K_DONKEYS]; break;
    case K_MILL: fixed = GENE(pl, MILLS); n = 1 + farms / (GENE(pl, FLOW) ? 2 : 4); break;
    case K_BAKERY: fixed = GENE(pl, BAKERIES); n = 1 + farms / (GENE(pl, FLOW) ? 2 : 3); break;
    case K_WELL: fixed = GENE(pl, WELLS); n = c->all[K_BAKERY] + c->all[K_BREWERY] + c->all[K_PIGS]; break;
    case K_BREWERY: fixed = GENE(pl, BREWERIES); n = goods(pl, G_BEER) < 10 ? 1 + c->all[K_SMITH] / 2 : 0; break;
    case K_SMELTER: fixed = GENE(pl, SMELTERS); n = goods(pl, G_IRON) >= 8 ? c->all[k] + 1 : 0; break;
    case K_SMITH: fixed = GENE(pl, SMITHIES); n = goods(pl, 0x8198BF23u) >= 6 || c->done[K_SMELTER] > 2 * c->all[k] ? c->all[k] + 1 : 0; break;
    case K_IRON: fixed = GENE(pl, IRON_MINES); n = goods(pl, G_IRON) < 5 ? 1 + c->all[K_SMELTER] : 0; break;
    case K_GOLD: fixed = GENE(pl, GOLD_MINES); n = coins(pl) < 10 && goods(pl, G_GOLD) < 5 ? 2 + 2 * c->all[K_MINT] : 0; break;
    }
    if (n > 40) n = 40;
    return share && n > fixed ? n : fixed;
}
// The whole way from the grain to the miner grows evenly (FLOW). One mine eats what one bakery makes, a bakery needs one mill,
// and that one FARM_SHARE tenths of a farm; four fishers work out as half of that. Counted from recorded games.
// MEAT (0: off): one more piggery with its butcher for so many mines. From one piggery comes about three times as much food as
// from one bakery, out of the same grain, without a mill.
static int piggeries(u8* pl, const Census* c) {
    int n = GENE(pl, MEAT) ? 1 + (c->all[K_COAL] + c->all[K_GOLD] + c->all[K_IRON] + c->all[K_STONE]) / GENE(pl, MEAT) : 1; return n > 9 ? 9 : n;
}
// FOOD: tenths of a bakery for each mine. A mine at work eats about 65 pieces an hour; a farm, a mill and a bakery make 35 each,
// a piggery with its butcher 50.
static int bread(u8* pl, const Census* c) {                         // so many bakeries for the mines there are
    int n = GENE(pl, FOOD) * (c->all[K_COAL] + c->all[K_GOLD] + c->all[K_IRON] + c->all[K_STONE]) - 4 * c->done[K_FISHER] - 2 * c->done[K_HUNTER] - 15 * c->done[K_BUTCHER];
    return n <= 10 ? 1 : (n + 9) / 10;
}
static int linkOf(u8* pl, const Census* c, int k) {
    if (k == K_PIGS) return piggeries(pl, c);
    if (k == K_BUTCHER) return c->done[K_PIGS] ? c->done[K_PIGS] : 1;
    int b = bread(pl, c), other = c->all[K_BREWERY] + (GENE(pl, MEAT) ? 3 * c->all[K_PIGS] / 2 : c->all[K_PIGS]); if (k == K_FARM && waiting(pl, K_MILL)) { int idle = g_work[AT(pl, PLAYER_INDEX, int) & 7].waits[K_MILL] / (GENE(pl, GRAIN) ? 16 : 32); b += idle < 2 ? 2 : idle > (GENE(pl, GRAIN) ? 10 : 6) ? (GENE(pl, GRAIN) ? 10 : 6) : idle; }      // grain is what the mills wait for
    return k == K_FARM ? (b * (GENE(pl, FOOD) > 12 ? 10 : GENE(pl, FARM_SHARE)) + 9) / 10 + other + c->all[K_DONKEYS] : k == K_WELL ? (3 * (b + other + c->all[K_DONKEYS]) + 3) / 4 : b;
}
// FOOD_STOCK (0: off): the bakeries were counted, not the bread. After three hours 40 breads and 100 pieces of meat lay in the
// warehouses while there was no coal at all, and no coal mine was allowed because there were "too few" bakeries. With so many pieces
// in stock for each mine the mines do not wait for bakeries, and with three times as many there are no more farms, mills and bakeries.
static int foodStock(u8* pl, const Census* c) {             // 0: short, 1: enough, 3: more than enough
    int mines = c->all[K_COAL] + c->all[K_GOLD] + c->all[K_IRON] + c->all[K_STONE], want = GENE(pl, FOOD_STOCK) * (mines > 2 ? mines : 2), have = goods(pl, 0x90AB8923u) + goods(pl, 0xAD0D6C63u) + goods(pl, G_FISH);
    return !want || have < want ? 0 : have < 3 * want ? 1 : 3;
}
static struct { u32 world; int on; } g_onMarch[8];           // bestFort looks for land toward an enemy
static int wanted(u8* pl, u8* a, u32 type) {                // would the rules start such a building now? a: NULL for people
    Census c; census(pl, &c);
    u8* t = TYPE_BY_ID(&type); int k = t && AT(t, TYPE_ID, u32) == type ? kindOfType(t) : -1, limit = siteLimit(pl, &c);
    int p = AT(pl, PLAYER_INDEX, int) & 7;
    if (k >= 0 && a && g_noPlace[p].world == AT(GAME(), GAME_WORLD, u32) && now() < g_noPlace[p].until[k] && g_noPlace[p].until[k] < now() + 200.0f) return 0;
    int more = boom(pl), stone = goods(pl, G_STONE), boards = goods(pl, G_BOARDS), wood = goods(pl, G_WOOD), n = k >= 0 ? c.all[k] : count(pl, type), military = forts(pl, 0);
    int rich = richSites(pl);
    if ((k == K_GOLD || k == K_COAL || k == K_MINT) && !n && GENE(pl, GOLD_FIRST) < 99) limit += 2;
    // Without woodcutters and without boards for one nothing is ever built again. WOOD_KEEP: while fewer than three of them work,
    // so many boards beyond those for the open sites stay for woodcutters, foresters and the sawmill.
    if (GENE(pl, WOOD_KEEP) && now() > 300.0f && c.done[K_WOODCUTTER] < 3 && k != K_WOODCUTTER && k != K_FORESTER && k != K_SAWMILL && boards - 2 * c.sites < GENE(pl, WOOD_KEEP)) return 0;
    // MARCH_FIRST (0: off): on the march, with fewer boards than this, a fort under construction gets them: no other new sites
    // but what makes boards, stone and coal. Forts at the front used to wait four to nine minutes for their first board.
    if (GENE(pl, MARCH_FIRST) && g_onMarch[p].on && g_onMarch[p].world == AT(GAME(), GAME_WORLD, u32) && now() > 1800.0f && c.fortSites && k < K_BARRACKS && boards < GENE(pl, MARCH_FIRST)
        && k != K_WOODCUTTER && k != K_FORESTER && k != K_SAWMILL && k != K_QUARRY && k != K_COAL && k != K_GOLD) return 0;
    if (GENE(pl, FORTS_APART)) {                            // new land does not wait for the other sites; each further one needs boards for it
        if (k >= K_BARRACKS && c.fortSites && boards < 15 && c.done[K_MINT] && !c.done[K_COAL]) return 0;       // the mines come first
        if (k >= K_BARRACKS) return c.fortSites < 1 || (c.fortSites < GENE(pl, FORTS_APART) + (rich > more ? rich : more) / 2 && boards >= 4);
        if (c.sites - c.fortSites >= limit - 1) return 0;
    }
    if (!GENE(pl, FORTS_APART) && c.sites >= limit) return 0;
    if (k >= K_BARRACKS) return c.fortSites < GENE(pl, FORT_SITES) + rich / 2 + (boards >= GENE(pl, FORT_BOARDS));
    if (!GENE(pl, FORTS_APART) && !c.fortSites && c.sites >= limit - 1) return 0;               // one place is kept for new land
    int W = c.all[K_WOODCUTTER], S = c.all[K_SAWMILL], first = ((c.done[K_QUARRY] || c.done[K_STONE] || stone >= GENE(pl, STONE_LOW)) && c.done[K_WOODCUTTER] >= GENE(pl, FIRST_WOODCUTTERS) && c.done[K_SAWMILL]) || now() >= 600.0f;
    switch (k) {
    case K_QUARRY: return !n || (first && n < GENE(pl, QUARRIES_EARLY) && boards >= 6 && goods(pl, 0x8A3AA1EEu) > 0) || (first && n < 2 + c.all[K_CATAPULT] / 2 && n < 8 && stone < 2 * GENE(pl, CATAPULT_STONE)) || (first && n < 2 && stone < GENE(pl, QUARRY_STONE)) || (n < 6 && stone < GENE(pl, STONE_LOW));
    case K_WOODCUTTER: if (first && n >= 4 && logJam(pl)) return 0; return n < (first ? 1 + GENE(pl, WOODCUTTERS_PER_SAWMILL) * (c.done[K_SAWMILL] > 1 ? c.done[K_SAWMILL] : 1) + (now() > 1800.0f && boards < 25 && waiting(pl, K_SAWMILL) ? GENE(pl, WOOD_HUNGER) : 0) : GENE(pl, FIRST_WOODCUTTERS));      // 2, 4, 7, 10
    case K_SAWMILL: return !n || (first && n < 2 && n < GENE(pl, SAWMILLS) && c.done[K_WOODCUTTER] >= GENE(pl, SAWMILL2_AT)) || (n >= 2 && c.done[K_SAWMILL] == n && c.done[K_WOODCUTTER] >= GENE(pl, SAWMILL3_AT) + 3 * (n - 2) && n < GENE(pl, SAWMILLS)) || (first && moreSawmills(pl, &c));
    case K_FORESTER:                                        // two for five woodcutters, earlier where there is little forest
        // FOREST (0: off): the first forest is gone after forty minutes, and then there was not one board for the next fifty: trees need
        // time. So there is one forester early and one more every FOREST_EVERY minutes up to FOREST, however full the warehouses are.
        if (GENE(pl, FOREST) && W && S && first && n < GENE(pl, FOREST) && n * GENE(pl, FOREST_EVERY) * 60 < now()) return 1;
        if (W && (logJam(pl) || (cramped(pl) && wood + boards >= 15))) return 0;
        if ((wood + boards >= GENE(pl, WOOD_ENOUGH) && W) || (boards >= GENE(pl, DROP_WOOD) - 15 && W) || (!W && !bare(pl))) return 0;
        if (now() > 3600.0f && W >= 4 && boards < 25 && waiting(pl, K_SAWMILL)) return n < W;      // the sawmills stand still: trees for them
        if (!W) return n < 2;                                // nothing to cut anywhere: trees first
        if (GENE(pl, WOOD_KEEP) && now() > 300.0f && c.done[K_WOODCUTTER] < 3 && n < 2 && boards + wood < 30) return 1;
        if (woodSize(pl, &c) && n < 1 + S / 2 + woodSize(pl, &c)) return 1;      // the first forest is cut down by now
        return (a ? trees(a) : 100000) < GENE(pl, TREES_POOR) * (W + 1) ? 100 * n <= GENE(pl, FORESTERS_POOR) * W : first && 100 * n < GENE(pl, FORESTERS_RICH) * W;
    case K_FISHER: return first && n < (c.all[K_GOLD] + c.all[K_COAL] + c.all[K_IRON] ? GENE(pl, FISHERS_LATE) + (GENE(pl, MINT_RUSH) ? 2 : 0) + 3 * hungry(pl, &c) : GENE(pl, FISHERS_EARLY));
    case K_HUNTER: return first && n < 1 + military / GENE(pl, FORTS_PER_HUNTER);
    }
    // MINT_RUSH (0: off): fifty privates need two hundred coins, and one gold mine digs thirty in the first hour. While at least so
    // many privates wait for coins, the second gold mine and mint come right after the first, with two more fishermen to feed them.
    int rush = GENE(pl, MINT_RUSH) && S >= 1 && first && c.done[K_GOLD] && c.done[K_MINT] && c.done[K_COAL] && recruits(pl) >= GENE(pl, MINT_RUSH);
    if (rush && ((k == K_GOLD && n < 2 && goods(pl, G_GOLD) < 6) || (k == K_MINT && n < 2 && c.done[K_GOLD] > 1) || (k == K_COAL && n < 3 && c.done[K_COAL] == n && goods(pl, G_COAL) < 6))) return 1;
    if (S < 1 || !first || (a && !industryOpen(a, &c)) || (boards < GENE(pl, INDUSTRY_BOARDS) && k != K_MINT)) return 0;
    if (GENE(pl, FLOW)) {
        if (n > 2 && (k == K_MILL || k == K_BAKERY) && waiting(pl, k)) return 0;       // half of them wait for grain or flour: more of them bring nothing
        // GRAIN: mills follow the farms at work and bakeries the mills; while mills stand still, more farms are begun at once
        int hungry = GENE(pl, GRAIN) && waiting(pl, K_MILL), grain = c.done[K_FARM] - c.all[K_BREWERY] - c.all[K_PIGS] - c.all[K_DONKEYS];
        if (GENE(pl, GRAIN) && n > 1 && ((k == K_MILL && n >= 2 + (grain > 0 ? grain * 2 / 3 : 0)) || (k == K_BAKERY && n > c.done[K_MILL]))) return 0;
        // WATER (0: off): wells were counted for the bakeries the mines would need; twenty of them stood around three bakeries
        if (GENE(pl, WATER) && k == K_WELL && n > 1 && n > c.all[K_BAKERY] + c.all[K_BREWERY] + c.all[K_PIGS] + c.all[K_DONKEYS] && goods(pl, 0xA9676263u) >= GENE(pl, WATER)) return 0;
        int food = foodStock(pl, &c); if (n > 1 && food == 3 && (k == K_FARM || k == K_MILL || k == K_BAKERY || k == K_PIGS)) return 0;
        if (k == K_FARM || k == K_MILL || k == K_BAKERY || k == K_WELL) return n < 1 || (n < linkOf(pl, &c, k) + more / 2 && n < 40 && n - c.done[k] < 2 + more + (k == K_FARM && hungry ? 2 : 0));
        if (n && (k == K_COAL || k == K_GOLD || k == K_IRON) && (k == K_COAL ? n > 1 : 1) && !food && c.done[K_BAKERY] < bread(pl, &c) * 10 / GENE(pl, FOOD) - 1 - more / 2) return 0;    // first food for the mines there are
        if (n && (k == K_SMELTER || k == K_SMITH || k == K_MINT || k == K_BREWERY || (k == K_PIGS && n >= 3)) && waiting(pl, k)) return 0;
    }
    switch (k) {                                            // enough of each kind; before the second one the first must work
    case K_MINT: return n < 1 || (n < GENE(pl, MINTS) + (goods(pl, G_GOLD) >= 8 ? 2 : 0) && c.done[K_MINT] == n && c.done[K_GOLD]);
    case K_SMITH: if (n && coalShort(pl, &c)) return 0; return n < 1 || (n < mostOf(pl, &c, k) && c.done[K_SMITH] == n && c.done[K_SMELTER] > (GENE(pl, QUEUE) ? n - 1 : n));     // QUEUE 1: a second smithy with one smelter
    case K_SMELTER: if (n && coalShort(pl, &c)) return 0; return n < 1 || (n < mostOf(pl, &c, k) && c.done[K_SMELTER] == n && (GENE(pl, QUEUE) ? c.all[K_IRON] : c.done[K_IRON]) >= n);
    case K_GOLD: return n < mostOf(pl, &c, k);
    case K_COAL: return n < coalMines(pl, &c) + more / 3;
    case K_IRON: return n < mostOf(pl, &c, k) + (goods(pl, G_IRON) < 5 ? more / 4 : 0);
    case K_STONE: return stone < 50 && n < 1 + military / GENE(pl, GRANITE_FORTS) && c.done[K_STONE] == n;
    case K_FARM: return n < GENE(pl, FARMS_FIRST) || (n < mostOf(pl, &c, k) && c.done[K_FARM] >= n - 1 - more);
    case K_MILL: case K_BREWERY: case K_PIGS: if (k == K_PIGS && !GENE(pl, PIGS)) return 0; return n < 1 || (n < (k == K_PIGS ? (GENE(pl, MEAT) ? piggeries(pl, &c) : GENE(pl, PIGS)) : mostOf(pl, &c, k)) && c.done[k] == n && c.done[K_FARM] >= 3);
    case K_BAKERY: return n < 1 || (n < mostOf(pl, &c, k) && c.done[K_BAKERY] == n && c.done[K_MILL]);
    case K_WELL: return n < 1 || (n < mostOf(pl, &c, k) && c.done[K_WELL] == n);
    case K_BUTCHER: return n < 1 || (GENE(pl, MEAT) && n < c.done[K_PIGS] && c.done[K_BUTCHER] == n);
    case K_LOCKSMITH: case K_DONKEYS: return n < 1;
    case K_DEPOT: return n < 1 + military / GENE(pl, FORTS_PER_DEPOT);
    case K_HARBOR: return n < 1 + military / 6;
    case K_CATAPULT: if (GENE(pl, CATAPULT_FRONT))
            return (c.done[K_MINT] || now() > 3000.0f) && c.all[k] - c.done[k] < GENE(pl, CATAPULT_FRONT) && n < GENE(pl, CATAPULTS) + military / 2 && stone >= GENE(pl, CATAPULT_START) + n * GENE(pl, CATAPULT_EACH) && boards >= 10;
        return c.done[K_MINT] && c.done[K_COAL] && c.all[K_SMITH] && n < GENE(pl, CATAPULTS) + (GENE(pl, CATAPULT_FORTS) ? military / GENE(pl, CATAPULT_FORTS) : 0) && stone >= GENE(pl, CATAPULT_STONE) + n * GENE(pl, CATAPULT_EACH) && boards >= 15;
    }
    return n < 1;                                           // shipyard
}
static int allowed(u8* a, u32 type) {                       // may this computer player start such a building now?
    return wanted(AT(a, AI_PLAYER, u8*), a, type);
}

// ---- building sites that get nowhere ----
// The AI connects its flags one after the other and gives up after some attempts: a site behind trees, water or other
// roads then waits for ever. The original does not mind, because it keeps ordering. Here such a site is pulled down after
// two minutes, and nothing is built near that place for a while.
#define SITES 48
#define BAD   32
static struct { u32 id; float since, wait, road_at; int x, y; u32 type; u8 road, told; } g_site[8][SITES];    // since: first seen; wait: material available but none arrives
static struct { int x, y; float until; } g_bad[8][BAD]; static int g_badNext[8];
static int siteSlot(u8* b) {
    int p = AT(AT(b, B_PLAYER, u8*), PLAYER_INDEX, int) & 7; u32 id = AT(b, B_ID_LO, u32);
    for (int i = 0; i < SITES; i++) if (g_site[p][i].id == id) return i;
    return -1;
}
static int isStuck(u8* b) {                                 // connected, but nothing happens: does not take a place from the others
    int p = AT(AT(b, B_PLAYER, u8*), PLAYER_INDEX, int) & 7, i = g_reset ? -1 : siteSlot(b);
    return i >= 0 && now() - g_site[p][i].since >= 360.0f;
}
static int roadCanReach(u8* pl, int x, int y); static int worthwhile(u32 type, int* at, u8* pl);
static int badPlace(u8* pl, const int* at) {
    int p = AT(pl, PLAYER_INDEX, int) & 7; float t = now();
    if (g_reset) return 0;
    for (int i = 0; i < BAD; i++) {
        int dx = g_bad[p][i].x - at[0], dy = g_bad[p][i].y - at[1];
        if (g_bad[p][i].until > t && g_bad[p][i].until < t + 601.0f && dx >= -2 && dx <= 2 && dy >= -2 && dy <= 2) return 1;
    }
    return 0;
}
static void say(u8* pl, const char* text, const Deposits* g);
static void typeName(char* out, u8* b) {
    GameString* s = (GameString*)(AT(b, B_TYPE, u8*) + TYPE_NAME); const char* c = s->cap >= 16 ? s->u.ptr : s->u.buf; u32 i;
    for (i = 0; i < s->size && i < 30; i++) out[i] = c[i];
    out[i] = 0;
}
static const char* typeNameOf(u32 type) {
    static char n[32]; u8* t = TYPE_BY_ID(&type); n[0] = 0;
    if (t && AT(t, TYPE_ID, u32) == type) { GameString* s = (GameString*)(t + TYPE_NAME); lstrcpynA(n, s->cap >= 16 ? s->u.ptr : s->u.buf, 31); }
    return n;
}
// ---- roads for new buildings ----
// The original goes through its flags one by one, refuses every road that is more than twice as long as the straight line
// and so leaves many sites without a road for minutes or for ever. Here a new site gets its road at once: to that flag
// or road field from which the way to a warehouse is short, the new road included.
#define STREETS()           AT(GAME(), 0x50, u8*)
#define FLAG_ALLOWED(at, pl) (((int (THISCALL*)(u8*, int*, u8* MORE(int)))0x00468720)(AT(GAME(), 0x24, u8*), (at), (pl) MORE(0)) & 0xFF)
#define ROAD_ALLOWED(at, pl) (((int (THISCALL*)(u8*, int*, u8* MORE(int)))0x00468200)(AT(GAME(), 0x24, u8*), (at), (pl) MORE(0)) & 0xFF)
#define SET_FLAG(pl, at)    (((u8* (THISCALL*)(u8*, u8*, int*))0x00531800)(STREETS(), (pl), (at)))
#define ROAD_FIELDS 65536
#define MAX_FLAGS   1500
#define MAX_ROAD    45                                      // fields
#define FAR_AWAY    0x3FFF
static short g_flagAt[ROAD_FIELDS], g_goal[ROAD_FIELDS], g_steps[ROAD_FIELDS];
static void neighbors(int x, int y, int out[6][2]) {        // odd rows lie half a field to the right
    int side = x + (y & 1) - 1, n[6][2] = { { x - 1, y }, { x + 1, y }, { side, y - 1 }, { side + 1, y - 1 }, { side, y + 1 }, { side + 1, y + 1 } };
    memcpy(out, n, sizeof(n));
}
// The way from every field of the own roads to the nearest warehouse, in fields; fields without a flag only where one is allowed.
static int roadNet(u8* pl, int width, int height) {
    static int queue[MAX_FLAGS], dist[MAX_FLAGS]; static u8 waits[MAX_FLAGS]; int n, head = 0, tail = 0, held = 0, me = AT(pl, PLAYER_INDEX, int);
    u8** flags = AT(STREETS() + me * 16, 0x8C, u8**); n = flags ? (int)(AT(STREETS() + me * 16, 0x90, u8**) - flags) : 0;
    if (n > MAX_FLAGS) n = MAX_FLAGS;
    for (int i = 0; i < width * height; i++) { g_flagAt[i] = -1; g_goal[i] = FAR_AWAY; }
    for (int i = 0; i < n; i++) { dist[i] = FAR_AWAY; waits[i] = 0; g_flagAt[AT(flags[i], 0x2C, int) * width + AT(flags[i], 0x28, int)] = (short)i; }
    u8* w = AT(GAME(), GAME_WORLD, u8*);
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++) {
        if (AT(*b, B_PLAYER, u8*) != pl || !AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8) || !finished(*b)) continue;
        u8* f = FLAG_OF(*b); int i = f ? g_flagAt[AT(f, 0x2C, int) * width + AT(f, 0x28, int)] : -1;
        if (i >= 0 && !waits[i] && held < MAX_FLAGS) { dist[i] = 0; waits[i] = 1; queue[tail] = i; tail = (tail + 1) % MAX_FLAGS; held++; }
    }
    #define EACH_STREET(f, st) for (u8* e_ = AT(f, 0x78, u8*); e_ && e_ != AT(f, 0x7C, u8*); e_ += 0x48) for (u8* st = AT(e_, 0x40, u8*); st; st = NULL)
    while (held) {
        int i = queue[head]; head = (head + 1) % MAX_FLAGS; held--; waits[i] = 0;
        EACH_STREET(flags[i], st) {
            int *a = AT(st, 0x24, int*), *z = AT(st, 0x28, int*) - 2, len = (int)(z - a) / 2; if (!a || len < 1) continue;
            int f = g_flagAt[a[1] * width + a[0]], g = g_flagAt[z[1] * width + z[0]], to = f == i ? g : f;
            if (to < 0 || to == i || dist[i] + len >= dist[to]) continue;
            dist[to] = dist[i] + len;
            if (!waits[to] && held < MAX_FLAGS) { waits[to] = 1; queue[tail] = to; tail = (tail + 1) % MAX_FLAGS; held++; }
        }
    }
    for (int i = 0; i < n; i++) {
        if (dist[i] >= FAR_AWAY) continue;
        g_goal[AT(flags[i], 0x2C, int) * width + AT(flags[i], 0x28, int)] = (short)dist[i];
        EACH_STREET(flags[i], st) {
            int *a = AT(st, 0x24, int*), *z = AT(st, 0x28, int*) - 2, len = (int)(z - a) / 2; if (!a || len < 2) continue;
            int f = g_flagAt[a[1] * width + a[0]], g = g_flagAt[z[1] * width + z[0]]; if (f != i || g < 0 || dist[g] >= FAR_AWAY) continue;
            for (int k = 1; k < len; k++) {
                int d = dist[f] + k < dist[g] + len - k ? dist[f] + k : dist[g] + len - k;
                if (FLAG_ALLOWED(a + 2 * k, pl)) g_goal[a[2 * k + 1] * width + a[2 * k]] = (short)(d + 1);
            }
        }
    }
    return n;
}
static int g_why, g_len, g_plan, g_tries;                              // why a road was not built: 1 no flag, 2 no way to the net, 3 search, 4 length, 5 refused
static int connectOnce(u8* pl, u8* b, int avoid[][2], int avoids) {     // 1: the building has a road now
    static int queue[ROAD_FIELDS]; int width = *(int*)0x006C0BF0, height = *(int*)0x006C0BF4, n = 0, best = FAR_AWAY, to[2] = { -1, -1 };
    u8* flag = FLAG_OF(b); g_why = 1; if (!flag || width * height > ROAD_FIELDS || AT(flag, 4, u8*) != pl) return 0;
    int* from = &AT(flag, 0x28, int); roadNet(pl, width, height);
    for (int i = 0; i < avoids; i++) g_goal[avoid[i][1] * width + avoid[i][0]] = FAR_AWAY;
    for (int i = 0; i < width * height; i++) g_steps[i] = -1;
    queue[n++] = from[1] * width + from[0]; g_steps[queue[0]] = 0;
    for (int k = 0; k < n; k++) {
        int s = g_steps[queue[k]], around[6][2]; if (s >= MAX_ROAD || s + 1 >= best) break;
        neighbors(queue[k] % width, queue[k] / width, around);
        for (int j = 0; j < 6; j++) {
            int u = around[j][0], v = around[j][1], i = v * width + u; if (u < 0 || v < 0 || u >= width || v >= height || g_steps[i] >= 0) continue;
            if (g_goal[i] < FAR_AWAY) { int cost = s + 1 + g_goal[i] / 2; if (cost < best) { best = cost; to[0] = u; to[1] = v; } g_steps[i] = (short)(s + 1); continue; }
            if (!ROAD_ALLOWED(around[j], pl)) continue;
            g_steps[i] = (short)(s + 1); queue[n++] = i;
        }
    }
    g_why = 2; if (!avoids) g_plan = n; if (to[0] < 0) return 0;
    avoid[avoids][0] = to[0]; avoid[avoids][1] = to[1];
    g_why = 3; g_plan = g_steps[to[1] * width + to[0]];
    u8* finder = AT(AT(GAME(), GAME_AI, u8*), 0x50, u8*); int limit = 2 * g_steps[to[1] * width + to[0]] + 6;      // the game's own search knows slopes
    ((void (THISCALL*)(u8*, u8*, int*, int))0x005337A0)(finder, pl, from, 0);
    if (AT(finder, 0x10, int) == -1 && AT(finder, 0x14, int) == -1) { g_why = 31; return 0; }
    ((void (THISCALL*)(u8*, int*))0x005339B0)(finder, to);
    { int* z = ((int* (THISCALL*)(u8*))0x00533860)(finder); if (!z || z[0] != to[0] || z[1] != to[1]) { g_why = 32; return 0; } }
    if (!(((int (THISCALL*)(u8*))0x005335E0)(finder) & 0xFF)) return 0;
    struct { u32 a; int *first, *end, *room; } way = { 0, NULL, NULL, NULL }; int ok = 0;
    ((void (THISCALL*)(u8*, void*))0x00533B30)(finder, &way);
    int len = way.first ? (int)(way.end - way.first) / 2 - 1 : 0;
    g_why = 4; g_len = len;
    if (len >= 1 && len <= limit) {
        g_why = 5; u32* kind = AT(((u8* (*)(void))0x00435C70)(), 0x1C, u32*);
        ok = ((u8* (THISCALL*)(u8*, u8*, u8*, void*, int))0x00531E20)(STREETS(), pl, (u8*)kind[0] + 0xC, &way, 0) != NULL;
        if (ok) for (int k = 2; k < len - 1; k++) if (FLAG_ALLOWED(way.first + 2 * k, pl)) { SET_FLAG(pl, way.first + 2 * k); k++; }     // many short roads: more carriers
    }
    if (way.first) ((void (__cdecl*)(void*))0x005A629D)(way.first);
    return ok;
}
// The game's own search refuses some of the flags that look free. Then the next best one is tried: a site kept asking for the same
// flag for two minutes and was given up without a road.
static int connect(u8* pl, u8* b) { int avoid[8][2]; for (int i = 0; i <= GENE(pl, ROAD_TRIES); i++) { if (connectOnce(pl, b, avoid, i)) { g_tries = i; return 1; } if (g_why == 1 || g_why == 2 || g_why == 31) return 0; } return 0; }
#ifndef FLOW_LOG
#define FLOW_LOG 0                                          // 1: much more in the log: who is asked for, who left the warehouses, what each site waits for
#endif
static u8* g_requests[8]; static float g_requestsAt[8];     // the list of the game, good for a few seconds
static struct { u32 world; int n; float since; struct { u32 id; int x, y; } at[64]; } g_island[8];      // own forts near the enemy without a way to a warehouse
static int isIsland(u8* pl, u8* b) { int p = AT(pl, PLAYER_INDEX, int) & 7; if (g_island[p].world == AT(GAME(), GAME_WORLD, u32)) for (int i = 0; i < g_island[p].n; i++) if (g_island[p].at[i].id == AT(b, B_ID_LO, u32)) return 1; return 0; }
// LINK (0: off): only building sites got a road from us. A captured fort is finished, so it stood without one, and nobody was sent there.
static void linkForts(u8* pl, int fresh) {
    static struct { u32 id; float since, told, again; } g[8][64]; static float next[8];
    int p = AT(pl, PLAYER_INDEX, int) & 7, width = *(int*)0x006C0BF0, height = *(int*)0x006C0BF4, tried = 0; float t = now(); if (fresh) { memset(g[p], 0, sizeof(g[p])); next[p] = 0.0f; }
    if (!GENE(pl, LINK) || !C.roads || PLAIN(pl) || !aiOf(pl) || width * height > ROAD_FIELDS || (t < next[p] && next[p] < t + 6.0f)) return;
    next[p] = t + 3.0f; roadNet(pl, width, height); u8 seen[64]; memset(seen, 0, sizeof(seen)); u8* todo = NULL; int at = -1, best = 1000; g_island[p].world = AT(GAME(), GAME_WORLD, u32); g_island[p].n = 0;
    EACH_FORT(b, pl) {
        if (!finished(*b) || AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8) || AT(*b, B_ENEMY_DIST, int) >= INLAND) continue;
        u8* f = FLAG_OF(*b); if (f && g_goal[AT(f, 0x2C, int) * width + AT(f, 0x28, int)] < FAR_AWAY) continue;
        u32 id = AT(*b, B_ID_LO, u32); int i = 0, free_ = -1; for (; i < 64 && g[p][i].id != id; i++) if (!g[p][i].id && free_ < 0) free_ = i;
        if (i == 64) { if (free_ < 0) continue; i = free_; g[p][i].id = id; g[p][i].since = t; g[p][i].told = g[p][i].again = 0.0f; }
        if (t - g[p][i].since > 10.0f) { int k = g_island[p].n++; g_island[p].at[k].id = id; g_island[p].at[k].x = AT(*b, B_POS, int); g_island[p].at[k].y = AT(*b, B_POS + 4, int); }
        seen[i] = 1; if (g[p][i].again <= t && AT(*b, B_ENEMY_DIST, int) < best) { best = AT(*b, B_ENEMY_DIST, int); todo = *b; at = i; }
    }
    char s[120];
    for (int i = 0; i < 64; i++) if (g[p][i].id && !seen[i]) { wsprintfA(s, "fort without a road: over after %d s", (int)(t - g[p][i].since)); say(pl, s, NULL); g[p][i].id = 0; }      // linked, lost or empty land now
    if (todo) { tried = connect(pl, todo); g[p][at].again = t + 8.0f; if (tried || t - g[p][at].since >= g[p][at].told) { wsprintfA(s, "fort %d,%d without a road for %d s: %s %d", AT(todo, B_POS, int), AT(todo, B_POS + 4, int), (int)(t - g[p][at].since), tried ? "built" : "failed", g_why); say(pl, s, NULL); g[p][at].told = t - g[p][at].since + 120.0f; } }
}
// KEEP (0: off): after twelve minutes a site without a board in it was pulled down as one that nothing reaches. But the boards were used
// up at once or still on their long way: half finished farms, warehouses and catapults disappeared, three or four each hour. Now a site
// stays while it is being built or its goods are on the way, up to KEEP minutes.
static int onTheWay(u8* pl, u8* b, float age) {
    if (age >= 60.0f * (float)GENE(pl, KEEP)) return 0;
    if (AT(b, B_WORK_A, float) < 1.0f) return 1;
    for (u8** q = AT(b, 0x7C + 0xC, u8**); q && q != AT(b, 0x7C + 0x10, u8**); q++) { u32 good = AT(*q, 4, u32); if ((good == G_BOARDS || good == G_STONE) && AT(*q, 0x18, u32) != 0xFFFFFFFFu) return 1; }
    return 0;
}
// FIRST (0: off): the order in which goods leave a flag, as in the player's transport menu: boards and stones first, 2: food after them.
static void goodsFirst(u8* pl, int fresh) {                // the goods lie in groups of the same rank, and a group moves as one: all food with the bread
    if (!fresh || !GENE(pl, FIRST) || (aiOf(pl) && PLAIN(pl))) return;
    u8 *a = AT(pl, 0xB8, u8*), *z = AT(pl, 0xBC, u8*);
    if (!a || z <= a || (z - a) % 12 || (z - a) / 12 > 60) { say(pl, "transport order: not found", NULL); return; }
    static const u32 TOP[5] = { G_FISH, 0xAD0D6C63u, 0x90AB8923u, G_STONE, G_BOARDS }; int top = 0; for (u8* e = a; e < z; e += 12) if (e == a || AT(e, 8, int) < top) top = AT(e, 8, int);
    for (int i = GENE(pl, FIRST) > 1 ? 0 : 3; i < 5; i++) for (u8* e = a; e < z; e += 12) if (AT(e, 4, u32) == TOP[i]) { int was = AT(e, 8, int); for (u8* x = a; x < z; x += 12) if (AT(x, 8, int) >= top && AT(x, 8, int) < was) AT(x, 8, int)++; else if (x != e && AT(x, 8, int) == was) AT(x, 8, int) = top; AT(e, 8, int) = top; break; }
}
static int isOverseas(u8* a, const int* at);
static void watchSites(u8* pl, int fresh) {
    if (aiOf(pl) && PLAIN(pl)) return;
    int p = AT(pl, PLAYER_INDEX, int) & 7; float t = now(); u8* w = AT(GAME(), GAME_WORLD, u8*); u8* drop = NULL; char text[150], name[32];
    if (fresh) { for (int i = 0; i < SITES; i++) g_site[p][i].id = 0; for (int i = 0; i < BAD; i++) g_bad[p][i].until = 0; }
    u8 seen[SITES]; memset(seen, 0, sizeof(seen)); int roads = 0, linked = 0, net = 0;
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++) {
        if (AT(*b, B_PLAYER, u8*) != pl) continue;
        if (finished(*b)) { if (roads < 1 && !AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8)) roads += NEAREST_DEPOT(*b, G_BOARDS) != NULL; continue; }
        if (AT(*b, B_UPGRADING, u8)) continue;
        int i = siteSlot(*b);
        if (i < 0) {
            for (i = 0; i < SITES && (g_site[p][i].id || seen[i]); i++);
            if (i == SITES) continue;
            g_site[p][i].id = AT(*b, B_ID_LO, u32); g_site[p][i].since = t; g_site[p][i].told = 0; g_site[p][i].road_at = t + 1.0f; g_site[p][i].type = typeOf(*b);
            g_site[p][i].x = AT(*b, B_POS, int); g_site[p][i].y = AT(*b, B_POS + 4, int);
        }
        seen[i] = 1; g_site[p][i].road = NEAREST_DEPOT(*b, G_BOARDS) != NULL;
        if (!g_site[p][i].road && C.roads) {                // the game's answer comes late or not at all: look at the roads themselves
            u8* f = FLAG_OF(*b); int width = *(int*)0x006C0BF0, height = *(int*)0x006C0BF4;
            if (!net && width * height <= ROAD_FIELDS) { roadNet(pl, width, height); net = 1; }
            if (net && f && g_goal[AT(f, 0x2C, int) * width + AT(f, 0x28, int)] < FAR_AWAY) g_site[p][i].road = 2;
        }
        // A harbour that a ship builds brings its goods along and has no road: it was pulled down after two minutes, every time.
        int byShip = GENE(pl, SEA) && !g_site[p][i].road && typeOf(*b) == T_HARBOR && t - g_site[p][i].since < 1200.0f && aiOf(pl) && isOverseas(aiOf(pl), &AT(*b, B_POS, int));
        if (!byShip && !g_site[p][i].road && C.roads && !linked && (t >= g_site[p][i].road_at || g_site[p][i].road_at > t + 60.0f)) { linked = 1; net = 0; g_site[p][i].road_at = t + 8.0f; g_len = 0; int ok = connect(pl, *b); wsprintfA(text, "road for %d,%d after %d s: %s %d, planned %d, built %d, at flag %d,%d", g_site[p][i].x, g_site[p][i].y, (int)(t - g_site[p][i].since), ok ? "built" : "failed", g_why, g_plan, g_len, FLAG_OF(*b) ? AT(FLAG_OF(*b), 0x28, int) : -1, FLAG_OF(*b) ? AT(FLAG_OF(*b), 0x2C, int) : -1); say(pl, text, NULL); }
        float age = t - g_site[p][i].since; int boards = STOCK_COUNT(*b, &(u32){ G_BOARDS }), stone = STOCK_COUNT(*b, &(u32){ G_STONE });
        if (age >= 60.0f * (g_site[p][i].told + 1) * (g_site[p][i].told + 1)) {      // after 1, 4, 9, 16 minutes
            typeName(name, *b); g_site[p][i].told++;
            wsprintfA(text, "site: %s at %d,%d for %d s, road %s, boards %d, stone %d, work left %d/%d", name, g_site[p][i].x, g_site[p][i].y, (int)age,
                      g_site[p][i].road == 2 ? "yes, no warehouse" : g_site[p][i].road ? "yes" : "NO", boards, stone, (int)(AT(*b, B_WORK_A, float) * 100), (int)(AT(*b, B_WORK_B, float) * 100));
            say(pl, text, NULL);
            if (FLOW_LOG) { char q[300]; int n = wsprintfA(q, "tools/idle workers: boards in stock %d,", goods(pl, G_BOARDS)); static const u32 IDS[][3] = { { 0x69C15033u, 0xDD2DAEBEu, 0 }, { 0x67C04E73u, 0x2740000Eu, 0x6EBA970Eu }, { 0xE1281613u, 0xF0622D7Eu, 0 }, { 0xC2049323u, 0x862797A3u, 0 }, { 0x79F34393u, 0xAB43100Eu, 0 } };
              for (int i = 0; i < 5; i++) n += wsprintfA(q + n, " %d/%d/%d", goods(pl, IDS[i][0]), goods(pl, IDS[i][1]), IDS[i][2] ? goods(pl, IDS[i][2]) : -1);
              int come[2] = { 0, 0 }, ask[2] = { 0, 0 }, others = 0; static const u32 JOB[2] = { 0x2740000Eu, 0xDD2DAEBEu }; for (int i = 0; i < 2; i++) come[i] = ((int (THISCALL*)(u8*, u32))0x005E9E70)(*b + 0x350, JOB[i]);
              others = (int)(AT(*b, 0x35C, u32) - AT(*b, 0x358, u32)) >> 2; u8* m = g_requests[p];
              if (m && now() >= g_requestsAt[p] && now() < g_requestsAt[p] + 5.0f) for (u8** x = AT(m, 0xC, u8**); x < AT(m, 0x10, u8**); x++) if (AT(*x, REQUEST_FOR_LO, u32) == AT(*b, B_ID_LO, u32)) for (int i = 0; i < 2; i++) ask[i] += AT(*x, 0x18, u32) == JOB[i];
              n += wsprintfA(q + n, ", coming: leveller %d builder %d all %d, asked for: %d %d", come[0], come[1], others, ask[0], ask[1]); say(pl, q, NULL); }
        }
        if (!drop && !byShip && !boards && !stone && goods(pl, G_BOARDS) >= 6 && (g_site[p][i].road ? age >= (GENE(pl, SEA) && typeOf(*b) == T_HARBOR ? 2400.0f : 720.0f) && !onTheWay(pl, *b, age) : age >= 120.0f)) drop = *b;
    }
    for (int i = 0; i < SITES; i++) if (!seen[i] && g_site[p][i].id) {
        g_site[p][i].id = 0; int there = 0;                 // gone: finished, or pulled down by the game because no road got there
        for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**) && !there; b++) there = AT(*b, B_POS, int) == g_site[p][i].x && AT(*b, B_POS + 4, int) == g_site[p][i].y;
        if (there) continue;
        int n = g_badNext[p]++ & (BAD - 1); g_bad[p][n].x = g_site[p][i].x; g_bad[p][n].y = g_site[p][i].y; g_bad[p][n].until = t + 600.0f;
        wsprintfA(text, "lost site %s at %d,%d after %d s, road %s", typeNameOf(g_site[p][i].type), g_site[p][i].x, g_site[p][i].y, (int)(t - g_site[p][i].since), g_site[p][i].road ? "yes" : "NO"); say(pl, text, NULL);
    }
    if (!drop || !roads) return;                            // one at a time, outside the loop over the buildings; not before any road works
    int i = siteSlot(drop), n = g_badNext[p]++ & (BAD - 1), at[2] = { AT(drop, B_POS, int), AT(drop, B_POS + 4, int) };
    typeName(name, drop); wsprintfA(text, "gives up %s at %d,%d: %s", name, at[0], at[1], i >= 0 && g_site[p][i].road ? "nothing arrives" : "no road");
    say(pl, text, NULL);
    g_bad[p][n].x = at[0]; g_bad[p][n].y = at[1]; g_bad[p][n].until = t + 600.0f;
    u8* next; ((void (THISCALL*)(u8*, void*, void*, int))0x005E4680)(w, &next, drop + 0x10, 1);     // as the game's own AI does it
}
static int THISCALL placeHook(u8* w, u32 type, int* at, u8* pl) {    // may this be built here?
    if (aiOf(pl) && PLAIN(pl)) return ((int (THISCALL*)(u8*, u32, int*, u8*))0x00467C20)(w, type, at, pl);
    if (aiOf(pl) && (badPlace(pl, at) || (type != T_HARBOR && !roadCanReach(pl, at[0], at[1])))) return 0;
    return (((int (THISCALL*)(u8*, u32, int*, u8*))0x00467C20)(w, type, at, pl) & 0xFF) && (!aiOf(pl) || worthwhile(type, at, pl));
}

// ---- places for woodcutters and foresters ----
// The original looks at one area at a time and often finds no place there for minutes. Here the best place of the whole
// country counts: many trees within reach, not too far from a warehouse, not next to other woodcutters.
#define FINDER_FIELD 0x64                                   // int x, y: the place found; -1: none
static struct { u32 world; float woodcutter, forester, ahead, sawmill, tools, drop, gold, quarry; int bare; } g_try[8];      // bare: no place with trees for a woodcutter
// Fields that a new road can get to: from the own roads over free fields of the own land. A building site anywhere else
// never gets anything, and the original finds that out only after minutes.
static u8 g_reach[8][ROAD_FIELDS]; static struct { u32 world; float when; } g_flood[8];
static int roadCanReach(u8* pl, int x, int y) {
    static int queue[ROAD_FIELDS]; int p = AT(pl, PLAYER_INDEX, int) & 7, width = *(int*)0x006C0BF0, height = *(int*)0x006C0BF4; u8* reach = g_reach[p]; float t = now();
    if (width * height > ROAD_FIELDS) return 1;
    if (g_flood[p].world != AT(GAME(), GAME_WORLD, u32) || t < g_flood[p].when || t > g_flood[p].when + 3.0f) {
        g_flood[p].world = AT(GAME(), GAME_WORLD, u32); g_flood[p].when = t;
        int n = 0, me = AT(pl, PLAYER_INDEX, int); u8* layers = AT(GAME(), 0x34, u8*); u8* rules = AT(GAME(), 0x24, u8*);
        const int* owner = AT(AT(layers, 0x1C, u8*), 0x14, int*); const u32* state = AT(AT(layers, 0x18, u8*), 0x0C, u32*);
        memset(reach, 0, width * height);
        // FLAG_REACH (0: off): only roads that lead to a warehouse count. A lost piece of road made hundreds of sites that never got one.
        if (GENE(pl, FLAG_REACH)) { roadNet(pl, width, height); for (int i = 0; i < width * height; i++) if (g_goal[i] < FAR_AWAY) { reach[i] = 2; queue[n++] = i; } }
        if (!n) for (int i = 0; i < width * height; i++) if (owner[i] == me && (state[i] & 2)) { reach[i] = 1; queue[n++] = i; }        // 2: road or flag
        u8* w = AT(GAME(), GAME_WORLD, u8*);                // at the start there is none yet: from the warehouses
        for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++) {
            if (AT(*b, B_PLAYER, u8*) != pl || !AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8) || !finished(*b)) continue;
            int bx = AT(*b, B_POS, int), by = AT(*b, B_POS + 4, int);
            for (int v = by - 2; v <= by + 2; v++) for (int u = bx - 2; u <= bx + 2; u++) {
                int at[2] = { u, v }, i = v * width + u;
                if (u < 0 || v < 0 || u >= width || v >= height || reach[i] || !(((int (THISCALL*)(u8*, int*, u8* MORE(int)))0x00468200)(rules, at, pl MORE(0)) & 0xFF)) continue;
                reach[i] = 1; queue[n++] = i;
            }
        }
        for (int k = 0; k < n; k++) {
            int fx = queue[k] % width, fy = queue[k] / width, side = fx + (fy & 1) - 1;       // odd rows lie half a field to the right
            int near6[6][2] = { { fx - 1, fy }, { fx + 1, fy }, { side, fy - 1 }, { side + 1, fy - 1 }, { side, fy + 1 }, { side + 1, fy + 1 } };
            for (int j = 0; j < 6; j++) {
                int u = near6[j][0], v = near6[j][1], i = v * width + u;
                if (u < 0 || v < 0 || u >= width || v >= height || reach[i] || owner[i] != me) continue;
                if (!(((int (THISCALL*)(u8*, int*, u8* MORE(int)))0x00468200)(rules, near6[j], pl MORE(0)) & 0xFF)) continue;
                reach[i] = 1; queue[n++] = i;
            }
        }
    }
    if (GENE(pl, FLAG_REACH)) {                             // the road starts at the flag, and the building itself is in the way
        int fx = x + (y & 1), fy = y - 1, near6[6][2]; if (fx < 0 || fy < 0 || fx >= width || fy >= height) return 0;
        if (reach[fy * width + fx] == 2) return 1;
        neighbors(fx, fy, near6);
        for (int j = 0; j < 6; j++) { int u = near6[j][0], v = near6[j][1]; if (u >= 0 && v >= 0 && u < width && v < height && !(u == x && v == y) && reach[v * width + u]) return 1; }
        return 0;
    }
    int side = x + (y & 1) - 1, around[6][2] = { { x - 1, y }, { x + 1, y }, { side, y - 1 }, { side + 1, y - 1 }, { side, y + 1 }, { side + 1, y + 1 } };
    for (int j = 0; j < 6; j++) if (around[j][0] >= 0 && around[j][1] >= 0 && around[j][0] < width && around[j][1] < height && reach[around[j][1] * width + around[j][0]]) return 1;
    return 0;
}
// The original places producers by a coarse map and pulls them down again seconds later when nothing is within their reach.
static int worthwhile(u32 type, int* at, u8* pl) {
    if (type != T_WOODCUT && type != T_QUARRY && type != T_HUNTER && type != T_FISHER) return 1;
    return ((float (THISCALL*)(u8*, u8*, u32, int*))0x00465B70)(AT(GAME(), 0x54, u8*), pl, type, at) > 0.0f;
}
static int placeable(u32 type, int x, int y, u8* pl) {
    int at[2] = { x, y };
    return !badPlace(pl, at) && roadCanReach(pl, x, y) && (((int (THISCALL*)(u8*, u32, int*, u8*))0x00467C20)(AT(GAME(), 0x24, u8*), type, at, pl) & 0xFF) && worthwhile(type, at, pl);
}
static int away(int x, int y, const int* at) { int dx = x - at[0], dy = y - at[1]; if (dx < 0) dx = -dx; if (dy < 0) dy = -dy; return dx > dy ? dx : dy; }
static int farmsOf(u8* pl, int (*farm)[2]);
static int bestPlace(u8* a, u32 type, int* at) {
    u8* pl = AT(a, AI_PLAYER, u8*); int me = AT(pl, PLAYER_INDEX, int), best = 0, plant = type == T_FORESTER, found = 0;
    u8* grid = AT(AT(a, AI_MAP, u8*), 0x7C, u8*); int w = AT(grid, 0x1C, int), h = AT(grid, 0x20, int), width = *(int*)0x006C0BF0, height = *(int*)0x006C0BF4;
    int* owner = AT(AT(AT(GAME(), 0x34, u8*), 0x1C, u8*), 0x14, int*); int* region = AT(AT(AT(GAME(), 0x34, u8*), 0x2C, u8*), 0x1C, int*); int land = region[AT(a, 0x18, int) * width + AT(a, 0x14, int)]; static u8 trees[256 * 256]; int cut[40][2], cuts = 0, grow[40][2], grows = 0, depot[24][2], depots = 0; static int farm[60][2]; int farms = plant && GENE(pl, FIELDS) ? farmsOf(pl, farm) : 0;
    if (w * h > (int)sizeof(trees)) return 0;
    u8* world = AT(GAME(), GAME_WORLD, u8*);
    for (u8** b = AT(world, WORLD_BUILDINGS_BEGIN, u8**); b != AT(world, WORLD_BUILDINGS_END, u8**); b++) {
        if (AT(*b, B_PLAYER, u8*) != pl) continue;
        u32 t = typeOf(*b); int x = AT(*b, B_POS, int), y = AT(*b, B_POS + 4, int);
        if (t == T_WOODCUT && cuts < 40) { cut[cuts][0] = x; cut[cuts++][1] = y; }
        else if (t == T_FORESTER && grows < 40) { grow[grows][0] = x; grow[grows++][1] = y; }
        else if (AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8) && finished(*b) && depots < 24) { depot[depots][0] = x; depot[depots++][1] = y; }
    }
    for (int i = 0; i < w * h; i++) {
        u8* sq = AT(grid, 0x10, u8*) + i * 0x14; int n = 0;
        for (u8* e = AT(sq, 8, u8*); e != AT(sq, 0xC, u8*); e += 0x14) if (AT(e, 4, u32) == G_WOOD && AT(e, 0xC, int) > 0) n += AT(e, 0xC, int);
        trees[i] = (u8)(n > 16 ? 16 : n);
    }
    for (int gy = 0; gy < h; gy++) for (int gx = 0; gx < w; gx++) {
        int wood = 0, looked = 0;
        for (int fy = gy * 4; fy < gy * 4 + 4 && fy < height; fy++) for (int fx = gx * 4; fx < gx * 4 + 4 && fx < width; fx++) {
            if (owner[fy * width + fx] != me || region[fy * width + fx] != land) continue;
            if (!looked) {
                looked = 1;
                for (int y = gy - 2; y <= gy + 2; y++) for (int x = gx - 2; x <= gx + 2; x++) {
                    if (x < 0 || y < 0 || x >= w || y >= h) continue;
                    int d = away(x, y, (int[2]){ gx, gy }); wood += trees[y * w + x] * (d == 2 ? 1 : 3);
                }
            }
            int score, remote = 1000, beside = 0, green = 0;
            for (int i = 0; i < depots; i++) { int d = away(fx, fy, depot[i]); if (d < remote) remote = d; }
            for (int i = 0; i < cuts; i++) { int d = away(fx, fy, cut[i]); if (d < 8) beside += 8 - d; }
            for (int i = 0; i < grows; i++) { int d = away(fx, fy, grow[i]); if (d < 8) green += 8 - d; }
            if (plant) score = 200 + 20 * beside - 25 * green - wood - 4 * remote;                          // where trees will be cut
            else { if (wood < GENE(pl, WOOD_MIN) && !green) continue; score = 100 + 3 * wood + 20 * green - GENE(pl, WOOD_CROWD) * beside - GENE(pl, WOOD_FAR) * remote; }
            if (plant && !beside) score -= 60;
            for (int i = 0; i < farms; i++) if (away(fx, fy, farm[i]) < 7) { score -= 60; break; }                   // and not on the fields of a farm
            if (GENE(pl, ROOM_KEEP) && (!found || score > best) && (((int (THISCALL*)(u8*, u32, int*, u8*))0x00467C20)(AT(GAME(), 0x24, u8*), T_SAWMILL, (int[2]){ fx, fy }, pl) & 0xFF)) score -= GENE(pl, ROOM_KEEP);    // room for a workshop
            if ((!found || score > best) && placeable(type, fx, fy, pl)) { best = score; found = 1; at[0] = fx; at[1] = fy; }
        }
    }
    return found;
}
// A sawmill close to a warehouse, but not where the forest is.
// Later the building goes on far from the headquarters: the next sawmill stands there, and one of the old ones goes.
static int remoteDepot(u8* a, int* at) {
    u8* pl = AT(a, AI_PLAYER, u8*); u8* w = AT(GAME(), GAME_WORLD, u8*); int home[2] = { AT(a, 0x14, int), AT(a, 0x18, int) }, dist = GENE(pl, SAWMILL_FAR) - 1;
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++) {
        if (AT(*b, B_PLAYER, u8*) != pl || !AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8) || !finished(*b)) continue;
        int x = AT(*b, B_POS, int), y = AT(*b, B_POS + 4, int), d = away(x, y, home), served = 0; if (d <= dist) continue;
        for (u8** s = AT(w, WORLD_BUILDINGS_BEGIN, u8**); s != AT(w, WORLD_BUILDINGS_END, u8**); s++)
            if (AT(*s, B_PLAYER, u8*) == pl && typeOf(*s) == T_SAWMILL && away(x, y, &AT(*s, B_POS, int)) < 16) served = 1;
        if (!served) { dist = d; at[0] = x; at[1] = y; }
    }
    return dist >= GENE(pl, SAWMILL_FAR);
}
static void dropOldSawmill(u8* a) {                         // one more than needed stands at the headquarters while boards pile up
    u8* pl = AT(a, AI_PLAYER, u8*); u8* w = AT(GAME(), GAME_WORLD, u8*); int home[2] = { AT(a, 0x14, int), AT(a, 0x18, int) }, all = 0, best = 16; u8* old = NULL;
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++) {
        if (AT(*b, B_PLAYER, u8*) != pl || typeOf(*b) != T_SAWMILL || !finished(*b)) continue;
        int d = away(AT(*b, B_POS, int), AT(*b, B_POS + 4, int), home); all++;
        if (d < best) { best = d; old = *b; }
    }
    if (!old || all <= GENE(pl, SAWMILLS) || goods(pl, G_BOARDS) < GENE(pl, SAWMILL_MOVE)) return;
    say(pl, "pulls down a sawmill at the headquarters: there is one farther out now", NULL);
    u8* next; ((void (THISCALL*)(u8*, void*, void*, int))0x005E4680)(w, &next, old + 0x10, 1);
}
static void dropWood(u8* a) {                               // far more boards than needed: foresters first, then woodcutters without trees make room for farms
    u8* pl = AT(a, AI_PLAYER, u8*); u8* w = AT(GAME(), GAME_WORLD, u8*); int home[2] = { AT(a, 0x14, int), AT(a, 0x18, int) }, best = 1000; u8* old = NULL; Census c; census(pl, &c);
    int tight = cramped(pl) && goods(pl, G_BOARDS) + goods(pl, G_WOOD) >= 20 && c.done[K_FORESTER] > (GENE(pl, FOREST) > 1 ? GENE(pl, FOREST) : 1);
    if (!tight && (goods(pl, G_BOARDS) < GENE(pl, DROP_WOOD) || c.done[K_FORESTER] <= 3 || !c.done[K_FARM])) return;
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++) {
        if (AT(*b, B_PLAYER, u8*) != pl || typeOf(*b) != T_FORESTER || !finished(*b)) continue;
        int d = away(AT(*b, B_POS, int), AT(*b, B_POS + 4, int), home); if (d < best) { best = d; old = *b; }
    }
    if (!old) return;
    say(pl, "pulls down a forester: enough boards, the land is worth more", NULL);
    u8* next; ((void (THISCALL*)(u8*, void*, void*, int))0x005E4680)(w, &next, old + 0x10, 1);
}
// CUT_MOVE (0: off): a woodcutter with less wood than this around it and no forester near by goes; the next one is built where a
// forest stands. A hut in a forest makes twice as many logs as one among stumps. One at a time, and only if there is such a forest.
static int woodAround(u8* a, int x, int y) {
    u8* grid = AT(AT(a, AI_MAP, u8*), 0x7C, u8*); int gw = AT(grid, 0x1C, int), gh = AT(grid, 0x20, int), wood = 0;
    for (int v = y / 4 - 2; v <= y / 4 + 2; v++) for (int u = x / 4 - 2; u <= x / 4 + 2; u++) if (u >= 0 && v >= 0 && u < gw && v < gh) {
        u8* sq = AT(grid, 0x10, u8*) + (v * gw + u) * 0x14;
        for (u8* g = AT(sq, 8, u8*); g != AT(sq, 0xC, u8*); g += 0x14) if (AT(g, 4, u32) == G_WOOD && AT(g, 0xC, int) > 0) wood += AT(g, 0xC, int); }
    return wood;
}
static void moveCutter(u8* a) {
    u8* pl = AT(a, AI_PLAYER, u8*); int poor = GENE(pl, CUT_MOVE), at[2]; if (!poor || now() < 1800.0f) return;
    Census c; census(pl, &c); if (c.all[K_WOODCUTTER] != c.done[K_WOODCUTTER] || c.done[K_WOODCUTTER] < 4 || logJam(pl)) return;
    u8* w = AT(GAME(), GAME_WORLD, u8*); u8* old = NULL; int least = poor;
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++) {
        if (AT(*b, B_PLAYER, u8*) != pl || typeOf(*b) != T_WOODCUT || !finished(*b) || AT(*b, 0x264, int) < 10) continue;
        int x = AT(*b, B_POS, int), y = AT(*b, B_POS + 4, int), planted = 0, wood;
        for (u8** o = AT(w, WORLD_BUILDINGS_BEGIN, u8**); o != AT(w, WORLD_BUILDINGS_END, u8**) && !planted; o++) planted = AT(*o, B_PLAYER, u8*) == pl && typeOf(*o) == T_FORESTER && away(AT(*o, B_POS, int), AT(*o, B_POS + 4, int), (int[2]){ x, y }) <= 8;
        if (!planted && (wood = woodAround(a, x, y)) < least) { least = wood; old = *b; }
    }
    if (!old || !bestPlace(a, T_WOODCUT, at) || woodAround(a, at[0], at[1]) < 3 * poor) return;
    char t[120]; wsprintfA(t, "pulls down the woodcutter at %d,%d: wood %d around it, %d at %d,%d", AT(old, B_POS, int), AT(old, B_POS + 4, int), least, woodAround(a, at[0], at[1]), at[0], at[1]); say(pl, t, NULL);
    u8* next; ((void (THISCALL*)(u8*, void*, void*, int))0x005E4680)(w, &next, old + 0x10, 1);
}
static void noRoom(u8* a, u32 type);
// Farmers need open land for their fields. Farms used to stand as close to the warehouse as possible, between workshops and
// roads: each made half as much grain as the farms of the original AI. A farmer sows
// on the 12 fields two steps away: FIELDS (0: off) is the weight of each one of them on which something grows, SOIL the least number.
#define T_FARM 0x07F63873u
static int farmsOf(u8* pl, int (*farm)[2]) {
    u8* w = AT(GAME(), GAME_WORLD, u8*); int n = 0;
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**) && n < 60; b++)
        if (AT(*b, B_PLAYER, u8*) == pl && typeOf(*b) == T_FARM) { farm[n][0] = AT(*b, B_POS, int); farm[n++][1] = AT(*b, B_POS + 4, int); }
    return n;
}
// POOR_SOIL (12: off): where no place has SOIL fields, one with fewer is better than no farm at all.
static int standing(u8* a, u32 good, int x, int y);
static int g_farmLooks[8][3];                               // since the last report: looked for a place, none found, hungry at that time
static void sayFarmGround(u8* pl) {                         // why a hungry country has no more farms
    int width = *(int*)0x006C0BF0, height = *(int*)0x006C0BF4, me = AT(pl, PLAYER_INDEX, int), own = 0, near_[3] = { 0, 0, 0 }, far_[3] = { 0, 0, 0 }, depot[24][2], depots = 0; u8* w = AT(GAME(), GAME_WORLD, u8*);
    int* owner = AT(AT(AT(GAME(), 0x34, u8*), 0x1C, u8*), 0x14, int*); Census c; census(pl, &c);
    u8* a = aiOf(pl); int* region = AT(AT(AT(GAME(), 0x34, u8*), 0x2C, u8*), 0x1C, int*); int land = a ? region[AT(a, 0x18, int) * width + AT(a, 0x14, int)] : 0, blocked[5] = { 0, 0, 0, 0, 0 };      // of every fourth field
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++)
        if (AT(*b, B_PLAYER, u8*) == pl && AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8) && finished(*b) && depots < 24) { depot[depots][0] = AT(*b, B_POS, int); depot[depots++][1] = AT(*b, B_POS + 4, int); }
    for (int y = 0; y < height; y++) for (int x = 0; x < width; x++) {
        if (owner[y * width + x] != me) continue;
        own++; if (!placeable(T_FARM, x, y, pl)) { if (a && !((x | y) & 1)) { int why = region[y * width + x] != land ? 0 : standing(a, G_STONE, x, y) ? 1 : standing(a, G_WOOD, x, y) > 5 ? 2 : 4; if (why == 4) for (u8** o = AT(w, WORLD_BUILDINGS_BEGIN, u8**); o != AT(w, WORLD_BUILDINGS_END, u8**) && why == 4; o++) if (away(x, y, &AT(*o, B_POS, int)) <= 2) why = 3; blocked[why]++; } continue; }
        int d = 1000, soil = (int)SOIL_OF(x, y); for (int i = 0; i < depots; i++) { int e = away(x, y, depot[i]); if (e < d) d = e; }
        (d <= 26 ? near_ : far_)[soil >= GENE(pl, SOIL) ? 0 : soil >= GENE(pl, POOR_SOIL) ? 1 : 2]++;
    }
    char t[300]; wsprintfA(t, "farm ground: %d own fields, places good/poor/bare %d/%d/%d, far from a warehouse %d/%d/%d; farms %d of %d, wanted %d, looked %d times, no place %d, hungry %d", own, near_[0], near_[1], near_[2], far_[0], far_[1], far_[2],
        c.done[K_FARM], c.all[K_FARM], linkOf(pl, &c, K_FARM), g_farmLooks[me & 7][0], g_farmLooks[me & 7][1], hungry(pl, &c)); say(pl, t, NULL);
    wsprintfA(t, "no farm there (every fourth field): %d other ground, %d rocks, %d trees, %d beside buildings, %d roads, slopes or fields", blocked[0], blocked[1], blocked[2], blocked[3], blocked[4]); say(pl, t, NULL); memset(g_farmLooks[me & 7], 0, sizeof(g_farmLooks[0]));
}
static int bestFarm(u8* a, int* at, int least) {
    static int farm[60][2]; int depot[24][2], depots = 0, found = 0, best = 0, bestRoom = 0;
    u8* pl = AT(a, AI_PLAYER, u8*); u8* w = AT(GAME(), GAME_WORLD, u8*); int width = *(int*)0x006C0BF0, height = *(int*)0x006C0BF4, me = AT(pl, PLAYER_INDEX, int), farms = farmsOf(pl, farm);
    int* owner = AT(AT(AT(GAME(), 0x34, u8*), 0x1C, u8*), 0x14, int*);
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++)
        if (AT(*b, B_PLAYER, u8*) == pl && AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8) && finished(*b) && depots < 24) { depot[depots][0] = AT(*b, B_POS, int); depot[depots++][1] = AT(*b, B_POS + 4, int); }
    for (int y = 0; y < height; y++) for (int x = 0; x < width; x++) {
        if (owner[y * width + x] != me) continue;
        int d = 1000; for (int i = 0; i < depots; i++) { int e = away(x, y, depot[i]); if (e < d) d = e; }
        if (d < 4 || d > 26 || (found && 12 * GENE(pl, FIELDS) - 2 * d <= best) || !placeable(T_FARM, x, y, pl)) continue;
        int room = (int)SOIL_OF(x, y), score = GENE(pl, FIELDS) * room - 2 * d; if (room < least) continue;
        for (int i = 0; i < farms; i++) { int e = away(x, y, farm[i]); if (e < 5) score -= 2 * GENE(pl, FIELDS) * (5 - e); }
        if (!found || score > best) { found = 1; best = score; bestRoom = room; at[0] = x; at[1] = y; }
    }
    if (found) { char t[80]; wsprintfA(t, "farm place %d,%d: %d open fields around", at[0], at[1], bestRoom); say(pl, t, NULL); }
    return found;
}
static int bestSawmill(u8* a, u32 type, int* at) {
    if (type == T_FARM && GENE(AT(a, AI_PLAYER, u8*), FIELDS)) { int good = GENE(AT(a, AI_PLAYER, u8*), SOIL), poor = GENE(AT(a, AI_PLAYER, u8*), POOR_SOIL), p_ = AT(AT(a, AI_PLAYER, u8*), PLAYER_INDEX, int) & 7; g_farmLooks[p_][0]++; if (bestFarm(a, at, good)) return 1; noRoom(a, type); if (poor < good && bestFarm(a, at, poor)) return 1; g_farmLooks[p_][1]++; return 0; }
    u8* pl = AT(a, AI_PLAYER, u8*); u8* w = AT(GAME(), GAME_WORLD, u8*); int found = 0, best = 0, width = *(int*)0x006C0BF0, height = *(int*)0x006C0BF4, me = AT(pl, PLAYER_INDEX, int);
    int* owner = AT(AT(AT(GAME(), 0x34, u8*), 0x1C, u8*), 0x14, int*); int out[2], farms = 0, remote = type == T_SAWMILL && C.roads && count(pl, T_SAWMILL) >= GENE(pl, SAWMILLS) && remoteDepot(a, out);
    static int farm[60][2]; if (GENE(pl, FIELDS) && type != T_FARM) farms = farmsOf(pl, farm);        // and no workshop in the fields of a farm
    for (int wide = 14; !found; wide = GENE(pl, ROOM_FAR)) {     // near a warehouse, otherwise anywhere in the country
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++) {
        if (AT(*b, B_PLAYER, u8*) != pl || !AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8) || !finished(*b)) continue;
        int bx = AT(*b, B_POS, int), by = AT(*b, B_POS + 4, int); if (remote && (bx != out[0] || by != out[1])) continue;
        for (int y = by - wide; y <= by + wide; y++) for (int x = bx - wide; x <= bx + wide; x++) {
            if (x < 0 || y < 0 || x >= width || y >= height || owner[y * width + x] != me) continue;
            int d = away(x, y, (int[2]){ bx, by }); if (d < 3 || (found && d >= best) || !placeable(type, x, y, pl)) continue;
            for (int i = 0; i < farms; i++) if (away(x, y, farm[i]) < 4) { d += 8; break; }
            if (found && d >= best) continue;
            found = 1; best = d; at[0] = x; at[1] = y;
        }
    }
    if (wide >= GENE(pl, ROOM_FAR)) break;
    }
    if (!found) noRoom(a, type);
    return found;
}
// New land: the place inside the own border from which most free land is won, in the direction of the deposits that are missing.
static int nearest(u8* a, u32 good, Square* at);
// The way on foot from every field to the goal: the straight line would lead into bays and to the foot of cliffs.
static short g_way[ROAD_FIELDS];
static int wayTo(const int* goal, const int* region, int land, int width, int height) {
    static int queue[ROAD_FIELDS]; int n = 0;
    if (width * height > ROAD_FIELDS) return 0;
    for (int i = 0; i < width * height; i++) g_way[i] = FAR_AWAY;
    for (int y = goal[1] - 5; y <= goal[1] + 5; y++) for (int x = goal[0] - 5; x <= goal[0] + 5; x++)
        if (x >= 0 && y >= 0 && x < width && y < height && region[y * width + x] == land) { g_way[y * width + x] = 0; queue[n++] = y * width + x; }
    for (int k = 0; k < n; k++) {
        int around[6][2]; neighbors(queue[k] % width, queue[k] / width, around);
        for (int j = 0; j < 6; j++) {
            int u = around[j][0], v = around[j][1], i = v * width + u;
            if (u < 0 || v < 0 || u >= width || v >= height || g_way[i] != FAR_AWAY || region[i] != land) continue;
            g_way[i] = (short)(g_way[queue[k]] + 1); queue[n++] = i;
        }
    }
    return n > 0;
}
// ---- rocks and trees in the way ----
// The best place for new land is often under rocks or trees. A stonecutter or woodcutter beside it makes the room; the
// pickaxes and axes that are lying in the headquarters are worth more there, and the locksmith makes new ones.
#define J_STONECUTTER 0x8A3AA1EEu
#define J_WOODCUTTER  0x2C50533Eu
#define G_PICKAXE     0x45D899E3u
#define G_HATCHET     0xF2B7453Eu
static struct { u32 world; int x, y, stuck, n, old[48][3]; float until[48], next; u32 type; int at[2]; } g_clear[8];
static int standing(u8* a, u32 good, int x, int y) {        // how much of it stands around a field
    u8* grid = AT(AT(a, AI_MAP, u8*), 0x7C, u8*); int w = AT(grid, 0x1C, int), h = AT(grid, 0x20, int), n = 0;
    int kind = good == G_GRANITE ? 1 : good == G_STONE ? 2 : 0; if (kind == 1) good = G_STONE;       // granite mines next to rocks found nothing and were pulled down
    for (int v = (y - 3) / 4; v <= (y + 3) / 4; v++) for (int u = (x - 3) / 4; u <= (x + 3) / 4; u++) {
        if (u < 0 || v < 0 || u >= w || v >= h) continue;
        u8* sq = AT(grid, 0x10, u8*) + (v * w + u) * 0x14;
        for (u8* e = AT(sq, 8, u8*); e != AT(sq, 0xC, u8*); e += 0x14) if (AT(e, 4, u32) == good && AT(e, 0xC, int) > 0 && (!kind || AT(e, 8, int) == kind)) n += AT(e, 0xC, int);
    }
    return n;
}
static int clearedBefore(int p, int x, int y) {
    float t = now();                                        // for a while only: what still stands there later may be cleared again
    for (int i = 0; i < 48 && i < g_clear[p].n; i++) if (g_clear[p].until[i] > t && away(x, y, g_clear[p].old[i]) < g_clear[p].old[i][2]) return 1;
    return 0;
}
static int strength(u8* pl);
// With enough generals and clearly stronger than the nearest enemy, the new land leads to that enemy: soldiers attack only
// from buildings close to the target, and the AI used to sit at home with dozens of generals.
#define IS_ENEMY(p, q)      (((int (THISCALL*)(u8*, u8*))0x00454A00)((p), (q)) & 0xFF)     // another player who is not in the same team
static int marchTo(u8* pl, const int* region, int land, int width, int* goal) {
    // MARCH_IDLE (0: off): so many generals without a post in the warehouses are reason enough to go to an enemy who is no stronger:
    // equal neighbours never met, each with fifty idle generals. Whether an attack pays is decided at each fort later on.
    static u8 told[8]; int generals = soldiersInStock(pl, 4), odds = GENE(pl, MARCH_IDLE) && generals >= GENE(pl, MARCH_IDLE) ? 9 : GENE(pl, MARCH_ODDS), best = 1 << 30, p = AT(pl, PLAYER_INDEX, int) & 7; u8* w = AT(GAME(), GAME_WORLD, u8*); u8* enemy = NULL;
    EACH_FORT(b, pl) generals += RANK_COUNT(*b, 4);
    g_onMarch[p].world = AT(GAME(), GAME_WORLD, u32); g_onMarch[p].on = 0;
    if (!C.march || generals < GENE(pl, MARCH_GENERALS)) { told[p] = 0; return 0; }
    for (u8** b = AT(w, WORLD_MIL_BEGIN, u8**); b != AT(w, WORLD_MIL_END, u8**); b++) {
        u8* other = AT(*b, B_PLAYER, u8*); int x = AT(*b, B_POS, int), y = AT(*b, B_POS + 4, int), close = 1 << 30;
        if (!IS_ENEMY(pl, other) || region[y * width + x] != land || strength(pl) * 10 < strength(other) * (odds < GENE(pl, MARCH_ODDS) ? odds : GENE(pl, MARCH_ODDS))) continue;
        EACH_FORT(o, pl) { int d = away(x, y, &AT(*o, B_POS, int)); if (d < close) close = d; }
        if (GENE(pl, WEAKEST)) close += GENE(pl, MARCH_WEAK) * strength(other) / (strength(pl) + 1);     // rather the weak one than the next one
        if (close < best) { best = close; goal[0] = x; goal[1] = y; enemy = other; }
    }
    if (enemy && told[p] != 1 + (AT(enemy, PLAYER_INDEX, int) & 7)) { char t[80]; told[p] = (u8)(1 + (AT(enemy, PLAYER_INDEX, int) & 7)); wsprintfA(t, "marches toward P%d: %d generals, %d fields away", AT(enemy, PLAYER_INDEX, int), generals, best); say(pl, t, NULL); }
    return g_onMarch[p].on = enemy != NULL;
}
#include "sea.h"
static u8 g_front[8];                                       // on the march and nothing close to the target yet: clearing the way there comes first
static int bestFort(u8* a, u32 type, int* at) {
    u8* pl = AT(a, AI_PLAYER, u8*); int me = AT(pl, PLAYER_INDEX, int), found = 0, best = 0, width = *(int*)0x006C0BF0, height = *(int*)0x006C0BF4, goal[2] = { -1, -1 };
    int* owner = AT(AT(AT(GAME(), 0x34, u8*), 0x1C, u8*), 0x14, int*); int* region = AT(AT(AT(GAME(), 0x34, u8*), 0x2C, u8*), 0x1C, int*); int land = region[AT(a, 0x18, int) * width + AT(a, 0x14, int)];
    static const u32 wanted[] = { G_GOLD, G_COAL, G_IRON }; static int fort[400][2], foe[400][2]; int n = 0, foes = 0;
    if (width < 8 || height < 8 || land < 0) return 0;
    int march = marchTo(pl, region, land, width, goal);
    for (int j = 0; j < 6 && goal[0] < 0; j++) {
        int i = j % 3; Deposits d = deposits(a, wanted[i]); Square q = { 0, 0, 0 };
        if (!missing(a, &d, j / 3) || !d.open || d.failures >= LOST || nearest(a, wanted[i], &q) == 1 << 30) continue;
        goal[0] = q.x * 4 + 2; goal[1] = q.y * 4 + 2;
    }
    u8* w = AT(GAME(), GAME_WORLD, u8*);
    // BRIDGE (0: off): a captured fort out there gets no road as long as foreign or free land lies between: the next fort goes there
    if (goal[0] < 0 && GENE(pl, SEA) && g_calm[AT(pl, PLAYER_INDEX, int) & 7] && !march && !count(pl, T_HARBOR)) homePlace(a, pl, 0, goal);      // SEA: to the coast from which new land can be reached
    int bridge = 0, me_ = me & 7; if (GENE(pl, BRIDGE) && g_island[me_].world == (u32)w) for (int i = 0, least = 26; i < g_island[me_].n; i++) { EACH_FORT(o, pl) {
        int d = away(g_island[me_].at[i].x, g_island[me_].at[i].y, &AT(*o, B_POS, int)); if (d >= least || !finished(*o) || isIsland(pl, *o)) continue;
        least = d; bridge = 1; goal[0] = g_island[me_].at[i].x; goal[1] = g_island[me_].at[i].y;
    } }
    for (u8** b = AT(w, WORLD_MIL_BEGIN, u8**); b != AT(w, WORLD_MIL_END, u8**); b++) {
        int mine = AT(*b, B_PLAYER, u8*) == pl; if (!mine && !IS_ENEMY(pl, AT(*b, B_PLAYER, u8*))) continue;     // an ally is no danger
        int (*list)[2] = mine ? fort : foe; int* k = mine ? &n : &foes;
        if (*k < 400) { list[*k][0] = AT(*b, B_POS, int); list[(*k)++][1] = AT(*b, B_POS + 4, int); }
    }
    int p = AT(pl, PLAYER_INDEX, int) & 7, dream = 0, want[2] = { -1, -1 };
    if (g_clear[p].world != AT(GAME(), GAME_WORLD, u32)) { memset(&g_clear[p], 0, sizeof(g_clear[p])); g_clear[p].world = AT(GAME(), GAME_WORLD, u32); g_clear[p].x = -1; }
    int walk = goal[0] >= 0 && wayTo(goal, region, land, width, height), weight = GENE(pl, FORT_GOAL) * ((bridge || march || n % 2) && C.roads ? GENE(pl, FORT_CHASE) : 1);     // every second one straight for the goal
    int fields = 0, free_ = 0, front = 0, seen = 0, risky = 0, rocky = 0, woody = 0, bad = 0, noWay = 0; for (int i = 0; march && i < n; i++) front += away(goal[0], goal[1], fort[i]) <= 18;
    // FRONT_IDLE (0: off): fifty generals waited in the warehouses while two small forts faced the enemy. For so many of them one more
    // is wanted there, whatever its size: only soldiers in forts near the target can attack.
    int posts = GENE(pl, FRONT); if (GENE(pl, FRONT) && GENE(pl, FRONT_IDLE)) { posts += soldiersInStock(pl, 4) / GENE(pl, FRONT_IDLE); if (posts > 16) posts = 16; }
    g_front[p] = march && front < posts;
    int built = 0, alone = 0, tight = 0;                    // WIDE: every second field is enough as a rule; when none of them will do, the others are tried as well
    for (int pass = 0; pass < (GENE(pl, WIDE) ? 2 : 1) && !found; pass++) for (int y = 1; y < height - 1; y++) for (int x = 1 + ((y + pass) & 1); x < width - 1; x += 2) {
        if (owner[y * width + x] != me || region[y * width + x] != land) continue;
        int open = 0, score, crowd = 0, danger = 0;
        for (int v = y - 8; v <= y + 8; v += 2) for (int u = x - 8; u <= x + 8; u += 2) if (u >= 0 && v >= 0 && u < width && v < height) { int o = owner[v * width + u]; open += (o < 0 || o > 7) && region[v * width + u] == land; }
        // On the march the border of the enemy is no end: soldiers attack only from forts close to the target. Until FRONT of them
        // (0: off) stand within 18 fields of it, forts are built there even if they win no new land.
        if (open < 4 && !(bridge && away(x, y, goal) <= 24) && !(march && front < posts && away(x, y, goal) <= 30)) continue;
        for (int i = 0; i < n; i++) { int d = away(x, y, fort[i]); if (d < 8) crowd += 8 - d; }
        int contest = 0; for (int i = 0; i < foes; i++) { int d = away(x, y, foe[i]); danger |= d < GENE(pl, FORT_NEAR); contest |= d < 24; }
        seen++; if (danger && !march && !bridge && !GENE(pl, FORT_ENEMY)) { risky++; continue; }
        score = 1000 + GENE(pl, FORT_NEW) * open - GENE(pl, FORT_CROWD) * crowd + (contest && open >= 8 ? GENE(pl, FORT_CONTEST) : 0);
        if (goal[0] >= 0) score -= weight * (walk && g_way[y * width + x] < FAR_AWAY ? g_way[y * width + x] : 2 * away(x, y, goal));
        int near_ = march && away(x, y, goal) <= 30; fields += near_; if (near_ && placeable(type, x, y, pl)) free_++;
        if (found && score <= best) continue;
        if (placeable(type, x, y, pl)) { found = 1; best = score; at[0] = x; at[1] = y; }
        else {
            int rocks = standing(a, G_STONE, x, y) > 0, trees = !rocks && standing(a, G_WOOD, x, y) > 5; rocky += rocks; woody += trees; if (!rocks && !trees) { if (badPlace(pl, (int[2]){ x, y })) bad++; else if (!roadCanReach(pl, x, y)) noWay++; else { int own = 0; for (u8** o = AT(w, WORLD_BUILDINGS_BEGIN, u8**); o != AT(w, WORLD_BUILDINGS_END, u8**) && !own; o++) own = away(x, y, &AT(*o, B_POS, int)) <= 2; if (own) built++; else if (crowd > 6) tight++; else alone++; } }
            if ((want[0] < 0 || score > dream) && !clearedBefore(p, x, y) && (rocks || trees)) { dream = score; want[0] = x; want[1] = y; }
        }
    }
    if (want[0] >= 0 && (!found || dream - best >= GENE(pl, CLEAR_GAIN))) { g_clear[p].x = want[0]; g_clear[p].y = want[1]; g_clear[p].stuck = !found; }
    else g_clear[p].x = -1;
    static float none[8]; if (!found && (now() > none[p] + 120.0f || now() < none[p])) { char t[279]; none[p] = now(); wsprintfA(t, "no place for a fort: %d fields at free land, %d too close to an enemy, %d with rocks, %d with trees, %d given up before, %d without a way, %d beside buildings, %d beside forts, %d others, %s, goal %d,%d, to clear %d,%d", seen, risky, rocky, woody, bad, noWay, built, tight, alone, typeNameOf(type), goal[0], goal[1], want[0], want[1]); say(pl, t, NULL); }
    static float toldB[8]; if (bridge && (now() > toldB[p] + 120.0f || now() < toldB[p])) { char t[120]; toldB[p] = now(); wsprintfA(t, "bridge to the fort at %d,%d: %s %d,%d", goal[0], goal[1], found ? "best place" : "no place", at[0], at[1]); say(pl, t, NULL); }
    static float told[8]; if (march && (now() > told[p] + 300.0f || now() < told[p])) { char t[160]; told[p] = now(); wsprintfA(t, "front at %d,%d: %d forts of %d, %d fields, %d free, best %d at %d,%d way %d, wanted %d,%d", goal[0], goal[1], front, posts, fields, free_, found, at[0], at[1], found ? g_way[at[1] * width + at[0]] : -1, want[0], want[1]); say(pl, t, NULL); }
    return found;
}
static int nearestPlace(u32 type, u8* pl, int x, int y, int radius, int* at) {
    int width = *(int*)0x006C0BF0, height = *(int*)0x006C0BF4, me = AT(pl, PLAYER_INDEX, int), best = radius + 1; int* owner = AT(AT(AT(GAME(), 0x34, u8*), 0x1C, u8*), 0x14, int*);
    for (int v = y - radius; v <= y + radius; v++) for (int u = x - radius; u <= x + radius; u++) {
        if (u < 0 || v < 0 || u >= width || v >= height || owner[v * width + u] != me) continue;
        int d = away(u, v, (int[2]){ x, y }); if (d < best && placeable(type, u, v, pl)) { best = d; at[0] = u; at[1] = v; }
    }
    return best <= radius;
}
// An order names an area of 16 x 16 fields. The AI knows only some areas (not those of which it has just a corner), and an
// order for another one is lost. The place is chosen here anyway, so such an order goes to the area of the headquarters.
static Square areaOf(u8* a, const int* at) {
    Square q = { 0x00699C94, at[0] / 16, at[1] / 16 };
    if (!((u8* (THISCALL*)(u8*, Square*))0x00604E40)(AT(a, AI_CELL_SYSTEM, u8*), &q)) { q.x = AT(a, 0x14, int) / 16; q.y = AT(a, 0x18, int) / 16; }
    return q;
}
// No place for a workshop or a farm: the rocks or trees nearest to a warehouse go, and for a while nobody plants new trees.
static void noRoom(u8* a, u32 type) {
    u8* pl = AT(a, AI_PLAYER, u8*); int p = AT(pl, PLAYER_INDEX, int) & 7, me = p, width = *(int*)0x006C0BF0, height = *(int*)0x006C0BF4, best = -1000, depot[24][2], depots = 0; float t = now();
    u8* q = TYPE_BY_ID(&type); int k = q && AT(q, TYPE_ID, u32) == type ? kindOfType(q) : -1; u32 world = AT(GAME(), GAME_WORLD, u32);
    if (!GENE(pl, ROOM) || !(k == K_SAWMILL || (k >= K_FARM && k <= K_BUTCHER && k != K_WELL) || (k >= K_SMELTER && k <= K_LOCKSMITH))) return;
    if (g_noPlace[p].world != world) { memset(&g_noPlace[p], 0, sizeof(g_noPlace[p])); g_noPlace[p].world = world; }
    g_noPlace[p].until[k] = t + (float)GENE(pl, BACKOFF);
    if (g_room[p].world != world || g_room[p].looked > t) { memset(&g_room[p], 0, sizeof(g_room[p])); g_room[p].world = world; g_room[p].x = -1; g_room[p].looked = -100.0f; }
    g_room[p].until = t + 240.0f;
    if (t < g_room[p].looked + 30.0f) return;
    g_room[p].looked = t; g_room[p].x = -1;
    int cutters = goods(pl, J_STONECUTTER) + goods(pl, G_PICKAXE) > 0, axes = goods(pl, J_WOODCUTTER) + goods(pl, G_HATCHET) > 0;
    int* owner = AT(AT(AT(GAME(), 0x34, u8*), 0x1C, u8*), 0x14, int*); int* region = AT(AT(AT(GAME(), 0x34, u8*), 0x2C, u8*), 0x1C, int*); int land = region[AT(a, 0x18, int) * width + AT(a, 0x14, int)]; u8* w = AT(GAME(), GAME_WORLD, u8*);
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++)
        if (AT(*b, B_PLAYER, u8*) == pl && AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8) && finished(*b) && depots < 24) { depot[depots][0] = AT(*b, B_POS, int); depot[depots++][1] = AT(*b, B_POS + 4, int); }
    for (int y = 2; y < height; y += 4) for (int x = 2; x < width; x += 4) {
        if (owner[y * width + x] != me || region[y * width + x] != land || (g_clear[p].world == world && clearedBefore(p, x, y))) continue;
        int rocks = standing(a, G_STONE, x, y), trees = standing(a, G_WOOD, x, y), d = 1000;
        if (!(rocks && cutters) && !(!rocks && trees > 5 && axes)) continue;
        for (int i = 0; i < depots; i++) { int e = away(x, y, depot[i]); if (e < d) d = e; }
        int score = (rocks ? 8 * (rocks > 16 ? 16 : rocks) + 30 : 2 * (trees > 16 ? 16 : trees)) - 3 * d;
        if (score > best) { best = score; g_room[p].x = x; g_room[p].y = y; }
    }
}
// Shut in by rocks and every stonecutter is at work: the one with the fewest rocks left comes home, so that he can clear the way.
static void freeCutter(u8* a, int x, int y) {
    static struct { u32 world; float next; } wait[8]; u8* pl = AT(a, AI_PLAYER, u8*); int p = AT(pl, PLAYER_INDEX, int) & 7, n = 0, least = 1 << 30, spare = goods(pl, G_STONE) >= 15; float t = now(); u8* w = AT(GAME(), GAME_WORLD, u8*), *old = NULL;
    if (wait[p].world != AT(GAME(), GAME_WORLD, u32) || wait[p].next > t + 100.0f) { wait[p].world = AT(GAME(), GAME_WORLD, u32); wait[p].next = 0.0f; }
    if (t < wait[p].next) return;
    wait[p].next = t + 60.0f;
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++) {
        if (AT(*b, B_PLAYER, u8*) != pl || typeOf(*b) != T_QUARRY || !finished(*b)) continue;
        int bx = AT(*b, B_POS, int), by = AT(*b, B_POS + 4, int), rocks = standing(a, G_STONE, bx, by); n++;
        if (away(bx, by, (int[2]){ x, y }) < 9 || clearedBefore(p, bx, by) || (rocks && !spare)) continue;      // he clears the way already, or the stone is needed
        if (rocks < least) { least = rocks; old = *b; }
    }
    if (!old || (least && n < 2)) return;
    char s[100]; wsprintfA(s, "calls a stonecutter home (%d rocks left there): shut in at %d,%d", least, x, y); say(pl, s, NULL);
    u8* next; ((void (THISCALL*)(u8*, void*, void*, int))0x005E4680)(w, &next, old + 0x10, 1);
}
static int clearWay(u8* a, u8* order) {                     // orders the stonecutter or woodcutter; order: a free place for orders
    u8* pl = AT(a, AI_PLAYER, u8*); int p = AT(pl, PLAYER_INDEX, int) & 7, at[2]; float t = now();
    int room = cramped(pl) && g_room[p].x >= 0, pause = GENE(pl, CLEAR_PAUSE) / (g_front[p] || (g_clear[p].x >= 0 && g_clear[p].stuck) ? 3 : 1);
    if (room && g_clear[p].world != AT(GAME(), GAME_WORLD, u32)) { memset(&g_clear[p], 0, sizeof(g_clear[p])); g_clear[p].world = AT(GAME(), GAME_WORLD, u32); g_clear[p].x = -1; }
    if (g_clear[p].world != AT(GAME(), GAME_WORLD, u32) || (g_clear[p].x < 0 && !room) || (t < g_clear[p].next - (room ? pause / 2 : 0) && g_clear[p].next < t + 700.0f)) return 0;
    if (room && (g_clear[p].x < 0 || !g_clear[p].stuck)) { g_clear[p].x = g_room[p].x; g_clear[p].y = g_room[p].y; g_clear[p].stuck = 1; g_room[p].x = -1; } else room = 0;
    if (!g_clear[p].stuck && t < (float)GENE(pl, CLEAR_FROM)) return 0;      // at the start every board counts, except where nothing else is possible
    int x = g_clear[p].x, y = g_clear[p].y, rocks = standing(a, G_STONE, x, y); u32 type = rocks ? T_QUARRY : T_WOODCUT;
    if (goods(pl, rocks ? J_STONECUTTER : J_WOODCUTTER) + goods(pl, rocks ? G_PICKAXE : G_HATCHET) < 1) { if (rocks && g_clear[p].stuck) freeCutter(a, x, y); return 0; }
    Census c; census(pl, &c); if (c.sites >= siteLimit(pl, &c) + (g_front[p] ? 3 : g_clear[p].stuck ? 2 : 0)) return 0;
    // No room for the stonecutter there: only this spot waits. It used to count as cleared for good, and after 16 of them nothing
    // was cleared any more: a country between rocks never grew.
    int i = g_clear[p].n++ % 48, fits = nearestPlace(type, pl, x, y, 7, at); if (g_clear[p].n >= 96) g_clear[p].n -= 48;
    g_clear[p].old[i][0] = x; g_clear[p].old[i][1] = y; g_clear[p].old[i][2] = fits ? 8 : 3; g_clear[p].until[i] = t + (fits ? 600.0f : 240.0f); g_clear[p].x = -1;
    if (!fits) { char d[120]; int far_ = nearestPlace(type, pl, x, y, 25, at) ? away(at[0], at[1], (int[2]){ x, y }) : -1; wsprintfA(d, "cannot clear %s at %d,%d: nearest place %d away", rocks ? "rocks" : "trees", x, y, far_); say(pl, d, NULL); return 0; }
    char s[90]; wsprintfA(s, "clears %s at %d,%d for a %s: %s at %d,%d", rocks ? "rocks" : "trees", x, y, room ? "workshop" : "fort", rocks ? "stonecutter" : "woodcutter", at[0], at[1]); say(pl, s, NULL);
    g_clear[p].next = t + (float)pause; g_clear[p].type = type; g_clear[p].at[0] = at[0]; g_clear[p].at[1] = at[1];
    Square q = areaOf(a, at); ((void (THISCALL*)(u8*, void*, u32, int))0x0060DB20)(order, &q, type, 40);
    return 1;
}
// Builders and boards walk from the nearest warehouse: far from it every building site waits for minutes. The next warehouse
// stands where many buildings are far from all the others.
static struct { u32 world; float next; int x, y, open; } g_depot[8];
static int orderDepot(u8* a, u8* order) {
    u8* pl = AT(a, AI_PLAYER, u8*); int p = AT(pl, PLAYER_INDEX, int) & 7, n = 0, depots = 0, best = 0, at[2], wide = GENE(pl, DEPOT_FAR); float t = now(); static int pos[400][2], depot[40][2];
    if (!wide || goods(pl, G_BOARDS) < GENE(pl, DEPOT_BOARDS) || goods(pl, G_STONE) < 10) return 0;
    if (g_depot[p].world != AT(GAME(), GAME_WORLD, u32) || g_depot[p].next > t + 200.0f) { memset(&g_depot[p], 0, sizeof(g_depot[p])); g_depot[p].world = AT(GAME(), GAME_WORLD, u32); }
    if (t < g_depot[p].next) return 0;
    g_depot[p].next = t + 20.0f; u8* w = AT(GAME(), GAME_WORLD, u8*);
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++) {
        if (AT(*b, B_PLAYER, u8*) != pl) continue;
        if (AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8)) { if (!finished(*b)) return 0; if (depots < 40) { depot[depots][0] = AT(*b, B_POS, int); depot[depots++][1] = AT(*b, B_POS + 4, int); } }
        else if (n < 400 && finished(*b)) { pos[n][0] = AT(*b, B_POS, int); pos[n++][1] = AT(*b, B_POS + 4, int); }
    }
    for (int i = 0; i < n; i++) {
        int d = 1000, around = 0; for (int k = 0; k < depots; k++) { int e = away(pos[i][0], pos[i][1], depot[k]); if (e < d) d = e; }
        if (d < wide) continue;
        for (int k = 0; k < n; k++) around += away(pos[i][0], pos[i][1], pos[k]) < 14;
        if (around >= GENE(pl, DEPOT_MANY) && around > best && nearestPlace(T_DEPOT, pl, pos[i][0], pos[i][1], 8, at)) { best = around; g_depot[p].x = at[0]; g_depot[p].y = at[1]; }
    }
    if (!best) return 0;
    char s[90]; wsprintfA(s, "a warehouse for %d buildings far from the others, at %d,%d", best, g_depot[p].x, g_depot[p].y); say(pl, s, NULL);
    g_depot[p].open = 1; g_depot[p].next = t + 120.0f; at[0] = g_depot[p].x; at[1] = g_depot[p].y;
    Square q = areaOf(a, at); ((void (THISCALL*)(u8*, void*, u32, int))0x0060DB20)(order, &q, T_DEPOT, 45);
    return 1;
}
static int depotPlace(u8* a, u32 type, int* at) {           // the search for that order
    u8* pl = AT(a, AI_PLAYER, u8*); int p = AT(pl, PLAYER_INDEX, int) & 7;
    if (type != T_DEPOT || g_depot[p].world != AT(GAME(), GAME_WORLD, u32) || !g_depot[p].open) return 0;
    g_depot[p].open = 0; at[0] = g_depot[p].x; at[1] = g_depot[p].y;
    return placeable(type, at[0], at[1], pl);
}
// LOOKOUT (0: off), only with tower.dll: a lookout tower helps the 8 fields around it. New towers have the order "defence": own
// soldiers fight there as if one rank higher, on their own land. The AI keeps to that order and uses no other.
// Towers of one player stand 17 fields apart, and catapults bring them down.
#define T_LOOKOUT 0x281F0783u
#define FIELDS_APART(p, q) (((int (THISCALL*)(const int*, const int*))0x00539150)((p), (q)))
static struct { u32 world; float next; int x, y, open; } g_lookout[8];
static int nearness(u8* b); static int limitOf(u8* b); static int hostile(u8* pl, u8* enemy);
static int hasLookouts(void) { static const u32 id = T_LOOKOUT; u8* t = TYPE_BY_ID(&id); return t && AT(t, TYPE_ID, u32) == T_LOOKOUT && AT(t, 0x74, int) == 4 && AT(t, 0xA0, u32) == G_STONE; }      // the price of tower.dll
static int guardValue(u8* pl, const int* at) {              // what the own forts around are worth, by how close the enemy is
    int v = 0; EACH_FORT(b, pl) if (finished(*b) && typeOf(*b) != T_LOOKOUT && AT(*b, B_ENEMY_DIST, int) < 16 && FIELDS_APART(at, &AT(*b, B_POS, int)) <= 8) v += nearness(*b) * (2 + limitOf(*b));
    return v;
}
static int orderLookout(u8* a, u8* order) {
    u8* pl = AT(a, AI_PLAYER, u8*); int p = AT(pl, PLAYER_INDEX, int) & 7, n = 0, best = 0, at[2]; float t = now(); static int tower[60][2]; u8* w = AT(GAME(), GAME_WORLD, u8*);
    if (!GENE(pl, LOOKOUT) || !hasLookouts()) return 0;
    if (g_lookout[p].world != AT(GAME(), GAME_WORLD, u32) || g_lookout[p].next > t + 200.0f) { memset(&g_lookout[p], 0, sizeof(g_lookout[p])); g_lookout[p].world = AT(GAME(), GAME_WORLD, u32); }
    if (t < g_lookout[p].next || goods(pl, G_BOARDS) < 14 || goods(pl, G_STONE) < 10 || !has(pl, "Mint", 0)) return 0;
    g_lookout[p].next = t + 25.0f;
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++) {
        if (AT(*b, B_PLAYER, u8*) != pl || typeOf(*b) != T_LOOKOUT) continue;
        if (!finished(*b)) return 0;
        if (n < 60) { tower[n][0] = AT(*b, B_POS, int); tower[n++][1] = AT(*b, B_POS + 4, int); }
    }
    EACH_FORT(f, pl) {
        if (!finished(*f) || typeOf(*f) == T_LOOKOUT || AT(*f, B_ENEMY_DIST, int) < 0 || AT(*f, B_ENEMY_DIST, int) >= 16) continue;
        int v = guardValue(pl, &AT(*f, B_POS, int)), bad = 0; if (v < 16 || v <= best) continue;
        if (!nearestPlace(T_LOOKOUT, pl, AT(*f, B_POS, int), AT(*f, B_POS + 4, int), 5, at)) continue;
        for (int i = 0; i < n && !bad; i++) bad = FIELDS_APART(at, tower[i]) < 17;
        for (u8** e = AT(w, WORLD_BUILDINGS_BEGIN, u8**); !bad && e != AT(w, WORLD_BUILDINGS_END, u8**); e++) bad = typeOf(*e) == T_CATAPULT && hostile(pl, AT(*e, B_PLAYER, u8*)) && FIELDS_APART(at, &AT(*e, B_POS, int)) <= 12;
        if (bad) continue;
        v = guardValue(pl, at); if (v > best) { best = v; g_lookout[p].x = at[0]; g_lookout[p].y = at[1]; }
    }
    if (best < 16) return 0;
    char s[90]; wsprintfA(s, "a lookout tower at %d,%d, worth %d", g_lookout[p].x, g_lookout[p].y, best); say(pl, s, NULL);
    g_lookout[p].open = 1; g_lookout[p].next = t + 90.0f; at[0] = g_lookout[p].x; at[1] = g_lookout[p].y;
    Square q = areaOf(a, at); ((void (THISCALL*)(u8*, void*, u32, int))0x0060DB20)(order, &q, T_LOOKOUT, 40);
    return 1;
}
static int lookoutPlace(u8* a, u32 type, int* at) {         // the search for that order
    u8* pl = AT(a, AI_PLAYER, u8*); int p = AT(pl, PLAYER_INDEX, int) & 7;
    if (type != T_LOOKOUT || g_lookout[p].world != AT(GAME(), GAME_WORLD, u32) || !g_lookout[p].open) return 0;
    g_lookout[p].open = 0; at[0] = g_lookout[p].x; at[1] = g_lookout[p].y;
    return placeable(type, at[0], at[1], pl);
}
static int guarded(u8* b) {                                 // does an enemy tower with the order "defence" help this building?
    u8* w = AT(GAME(), GAME_WORLD, u8*); if (!hasLookouts()) return 0;
    for (u8** e = AT(w, WORLD_BUILDINGS_BEGIN, u8**); e != AT(w, WORLD_BUILDINGS_END, u8**); e++)
        if (AT(*e, B_PLAYER, u8*) == AT(b, B_PLAYER, u8*) && typeOf(*e) == T_LOOKOUT && finished(*e) && !AT(*e, 0x3C8, int) && now() >= AT(*e, 0x3CC, float) && FIELDS_APART(&AT(*e, B_POS, int), &AT(b, B_POS, int)) <= 8) return 1;
    return 0;
}
static int clearPlace(u8* a, u32 type, int* at) {           // the search for that order: the place chosen before
    u8* pl = AT(a, AI_PLAYER, u8*); int p = AT(pl, PLAYER_INDEX, int) & 7;
    if (g_clear[p].world != AT(GAME(), GAME_WORLD, u32) || g_clear[p].type != type || !type) return 0;
    g_clear[p].type = 0; at[0] = g_clear[p].at[0]; at[1] = g_clear[p].at[1];
    return placeable(type, at[0], at[1], pl);
}
static int bestSource(u8* a, u32 type, u32 good, int* at) { // stonecutters, fishers and mines: much of it around, not too far from a warehouse
    int lode = GENE(AT(a, AI_PLAYER, u8*), LODE) && (good == G_COAL || good == G_IRON || good == G_GOLD);
    u8* pl = AT(a, AI_PLAYER, u8*); int me = AT(pl, PLAYER_INDEX, int), width = *(int*)0x006C0BF0, height = *(int*)0x006C0BF4, best = 0, found = 0, depot[24][2], depots = 0, same[24][2], sames = 0;
    int* owner = AT(AT(AT(GAME(), 0x34, u8*), 0x1C, u8*), 0x14, int*); u8* w = AT(GAME(), GAME_WORLD, u8*);
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++) {
        if (AT(*b, B_PLAYER, u8*) != pl) continue;
        if (typeOf(*b) == type && sames < 24) { same[sames][0] = AT(*b, B_POS, int); same[sames++][1] = AT(*b, B_POS + 4, int); }
        if (AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8) && finished(*b) && depots < 24) { depot[depots][0] = AT(*b, B_POS, int); depot[depots++][1] = AT(*b, B_POS + 4, int); }
    }
    for (int cy = 0; cy < height; cy += 4) for (int cx = 0; cx < width; cx += 4) {
        int around = -1;
        for (int y = cy; y < cy + 4 && y < height; y++) for (int x = cx; x < cx + 4 && x < width; x++) {
            if (owner[y * width + x] != me) continue;
            // LODE 1: a mine goes where the most is left and not to a remnant that lasts for ten minutes
            if (around < 0) { around = standing(a, good, cx + 2, cy + 2); if (lode && around < 12) around = 0; if (around > (lode ? 120 : 24)) around = lode ? 120 : 24; }
            if (!around) continue;
            int d = 1000, score = 300 + (around > 24 ? 120 + around : 6 * around); for (int i = 0; i < depots; i++) { int q = away(x, y, depot[i]); if (q < d) d = q; }
            for (int i = 0; i < sames; i++) { int q = away(x, y, same[i]); if (q < 5) score -= 8 * (5 - q); }
            score -= 3 * d; if ((!found || score > best) && placeable(type, x, y, pl)) { found = 1; best = score; at[0] = x; at[1] = y; }
        }
    }
    return found;
}
static int bestHunt(u8* a, u32 type, int* at) {             // where the most animals are; without any the AI would pull the lodge down again
    u8* pl = AT(a, AI_PLAYER, u8*); int width = *(int*)0x006C0BF0, height = *(int*)0x006C0BF4, me = AT(pl, PLAYER_INDEX, int), found = 0; float best = 0; int* owner = AT(AT(AT(GAME(), 0x34, u8*), 0x1C, u8*), 0x14, int*);
    for (int y = 1; y < height; y += 3) for (int x = 1; x < width; x += 3) {
        if (owner[y * width + x] != me) continue;
        int q[2] = { x, y }; float v = ((float (THISCALL*)(u8*, u8*, u32, int*))0x00465B70)(AT(GAME(), 0x54, u8*), pl, type, q);
        if (v > best && placeable(type, x, y, pl)) { best = v; found = 1; at[0] = x; at[1] = y; }
    }
    return found;
}
// The original looks only in the one area of 16 x 16 fields that asked: three of four orders for a farm or a smithy end there
// without a place. Then any place will do that is near a warehouse, or for mines and fishers where the most is to be had.
// CATAPULT_FRONT (0: off, else how many are built at once): catapults go where they reach the most enemy buildings. A catapult shoots
// at the nearest one within 12 fields and hits with (13 - distance) / 19, so the nearest one counts most; the others come next.
// Not closer than 4 fields, and not all in one heap: three on one building are enough.
static int g_near, g_free;                                  // fields that reach an enemy building, and those where one may be built
static int catapultPlace(u8* a, int* at) {
    g_near = g_free = 0;
    static short sum[256 * 256], top[256 * 256]; static u8 heap[256 * 256];
    u8* pl = AT(a, AI_PLAYER, u8*); u8* w = AT(GAME(), GAME_WORLD, u8*); int width = *(int*)0x006C0BF0, height = *(int*)0x006C0BF4, me = AT(pl, PLAYER_INDEX, int), any = 0, best = 0, found = 0;
    int* owner = AT(AT(AT(GAME(), 0x34, u8*), 0x1C, u8*), 0x14, int*);
    if (width * height > 256 * 256) return 0;
    memset(sum, 0, sizeof(sum)); memset(top, 0, sizeof(top)); memset(heap, 0, sizeof(heap));
    for (u8** b = AT(w, WORLD_MIL_BEGIN, u8**); b != AT(w, WORLD_MIL_END, u8**); b++) {
        if (!finished(*b) || AT(*b, B_ENEMY_DIST, int) > 30 || !hostile(pl, AT(*b, B_PLAYER, u8*))) continue;
        int bx = AT(*b, B_POS, int), by = AT(*b, B_POS + 4, int), g = RANK_COUNT(*b, 4) / 2; any = 1;
        for (int y = by - 11; y <= by + 11; y++) for (int x = bx - 11; x <= bx + 11; x++) {
            if (x < 1 || y < 1 || x >= width - 1 || y >= height - 1 || owner[y * width + x] != me) continue;
            int d = away(bx, by, (int[2]){ x, y }), v; if (d > 11) continue;
            v = d < 4 ? -40 : 13 - d; sum[y * width + x] += (short)(v + (d < 4 ? 0 : g)); if (v > top[y * width + x]) top[y * width + x] = (short)v;
        }
    }
    if (!any) return 0;
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++) {
        if (AT(*b, B_PLAYER, u8*) != pl || typeOf(*b) != T_CATAPULT) continue;
        int bx = AT(*b, B_POS, int), by = AT(*b, B_POS + 4, int);
        for (int y = by - 6; y <= by + 6; y++) for (int x = bx - 6; x <= bx + 6; x++) if (x >= 0 && y >= 0 && x < width && y < height && away(bx, by, (int[2]){ x, y }) <= 6) heap[y * width + x]++;
    }
    for (int y = 1; y < height - 1; y++) for (int x = 1; x < width - 1; x++) {
        int i = y * width + x; if (!top[i] || heap[i] > 2) continue;
        int v = sum[i] + 2 * top[i] - 8 * heap[i]; g_near++; if ((g_near & 7) == 0) g_free += placeable(T_CATAPULT, x, y, pl); if (v > best && placeable(T_CATAPULT, x, y, pl) && !badPlace(pl, (int[2]){ x, y }) && roadCanReach(pl, x, y)) { best = v; found = 1; at[0] = x; at[1] = y; }
    }
    // Nothing free where they reach the enemy: the trees or rocks of the best place go, unless a fort needs that more.
    int p = me & 7;
    if (!found && GENE(pl, CATAPULT_CLEAR) && g_clear[p].world == AT(GAME(), GAME_WORLD, u32) && g_clear[p].x < 0) {
        int want[2] = { -1, -1 };
        for (int y = 2; y < height - 1; y += 2) for (int x = 2; x < width - 1; x += 2) {
            int i = y * width + x, v = sum[i] + 2 * top[i]; if (!top[i] || heap[i] || v <= best || clearedBefore(p, x, y) || !roadCanReach(pl, x, y)) continue;
            if (standing(a, G_STONE, x, y) > 0 || standing(a, G_WOOD, x, y) > 5) { best = v; want[0] = x; want[1] = y; }
        }
        if (want[0] >= 0) { g_clear[p].x = want[0]; g_clear[p].y = want[1]; g_clear[p].stuck = 1; }
    }
    return found;
}
static int anyPlace(u8* a, u32 type, int k, int* at) {
    switch (k) {
    case K_COAL: return bestSource(a, type, G_COAL, at);
    case K_GOLD: return bestSource(a, type, G_GOLD, at);
    case K_IRON: return bestSource(a, type, G_IRON, at);
    case K_STONE: return bestSource(a, type, G_GRANITE, at);
    case K_QUARRY: return bestSource(a, type, G_STONE, at);
    case K_FISHER: return bestSource(a, type, G_FISH, at);
    case K_HUNTER: return bestHunt(a, type, at);
    case K_FARM: case K_MILL: case K_BAKERY: case K_WELL: case K_BREWERY: case K_PIGS: case K_BUTCHER: case K_SMELTER: case K_MINT: case K_SMITH: case K_LOCKSMITH: case K_DONKEYS: return bestSawmill(a, type, at);
    }
    return 0;
}
static void THISCALL foundHook(u8* finder) {                // the end of the search for a place in one area
    ((void (THISCALL*)(u8*))0x00613300)(finder);
    if (PLAIN_AI(AT(finder - 0x3C, 4, u8*))) return;
    u8* step = finder - 0x3C; u8* a = AT(step, 4, u8*); u32 type = AT(step, 0x30, u32); int at[2];
    u8* t = TYPE_BY_ID(&type); int k = t && AT(t, TYPE_ID, u32) == type ? kindOfType(t) : -1;
    if (clearPlace(a, type, at) || depotPlace(a, type, at) || lookoutPlace(a, type, at) || (k == K_CATAPULT && GENE(AT(a, AI_PLAYER, u8*), CATAPULT_FRONT) && catapultPlace(a, at)) || (k >= K_BARRACKS && bestFort(a, type, at)) || (k == K_SAWMILL && bestSawmill(a, type, at)) || ((type == T_WOODCUT || type == T_FORESTER) && bestPlace(a, type, at)) || (AT(finder, FINDER_FIELD, int) < 0 && k >= 0 && GENE(AT(a, AI_PLAYER, u8*), PLACE_ANY) && anyPlace(a, type, k, at))) { AT(finder, FINDER_FIELD, int) = at[0]; AT(finder, FINDER_FIELD + 4, int) = at[1]; }
    else if (k >= 0 && AT(finder, FINDER_FIELD, int) < 0) {
        int p = AT(AT(a, AI_PLAYER, u8*), PLAYER_INDEX, int) & 7; float wait = (float)GENE(AT(a, AI_PLAYER, u8*), BACKOFF);
        if (g_noPlace[p].world != AT(GAME(), GAME_WORLD, u32)) { memset(&g_noPlace[p], 0, sizeof(g_noPlace[p])); g_noPlace[p].world = AT(GAME(), GAME_WORLD, u32); }
        g_noPlace[p].until[k] = now() + (k >= K_BARRACKS ? wait / 4 : wait);
    }
}
static int allowed(u8* a, u32 type);
static int bare(u8* pl) { int p = AT(pl, PLAYER_INDEX, int) & 7; return !g_reset && g_try[p].world == AT(GAME(), GAME_WORLD, u32) && g_try[p].bare; }
static void say(u8* pl, const char* text, const Deposits* g);
#include "brain.h"
static int usesNet(u8* pl) { return g_netReady && g_brain[AT(pl, PLAYER_INDEX, int) & 7] >= BRAIN_BEST; }
// ---- tools ----
// The locksmith's sliders stay where the game puts them for everybody: 70 % for fishing rods. Here the tools count of which
// the fewest are left, idle workers who could take a building included.
#define TOOL_SHARE(pl, i) AT(pl, 0x18 + 4 * (i), float)
#define TOOL_ID(pl, i)    AT(pl, 0x7C + 4 * (i), u32)
static void say(u8* pl, const char* text, const Deposits* g);
static void chooseTools(u8* a, u8* pl) {
    static const struct { u32 tool, worker, other; int want; } TOOLS[12] = { { 0x6CC2D2D3u, 0x9C0AE313u, 0, 2 }, { 0xE1281613u, 0xF0622D7Eu, 0, 1 }, { 0x3788FFC3u, 0x2195BC53u, 0, 2 }, { G_PICKAXE, J_STONECUTTER, 0x59B7633Eu, 4 },
        { 0x69C15033u, 0xDD2DAEBEu, 0, 3 }, { 0x67C04E73u, 0x2740000Eu, 0x6EBA970Eu, 2 }, { 0xED76AE73u, 0, 0, 0 }, { 0xF3F3DCC3u, 0x4AC589CEu, 0, 1 }, { 0x1CEACD43u, 0x8D0BA75Eu, 0, 2 }, { G_HATCHET, J_WOODCUTTER, 0, 3 },
        { 0xC2049323u, 0x862797A3u, 0, 1 }, { 0x79F34393u, 0xAB43100Eu, 0, 0 } };
    (void)a; for (int i = 0; i < 12; i++) if (TOOL_ID(pl, i) != TOOLS[i].tool) { if (now() < 60.0f) say(pl, "WARNING: unknown tool table", NULL); return; }
    for (int i = 0; i < 12; i++) {
        int have = goods(pl, TOOLS[i].tool) + (TOOLS[i].worker ? goods(pl, TOOLS[i].worker) : 0) + (TOOLS[i].other ? goods(pl, TOOLS[i].other) : 0), lack = TOOLS[i].want + (TOOLS[i].want == 1 && now() > 3600.0f) + (TOOLS[i].tool == G_PICKAXE && g_clear[AT(pl, PLAYER_INDEX, int) & 7].x >= 0 && g_clear[AT(pl, PLAYER_INDEX, int) & 7].stuck && g_clear[AT(pl, PLAYER_INDEX, int) & 7].world == AT(GAME(), GAME_WORLD, u32) ? 3 : 0) - have;
        TOOL_SHARE(pl, i) = lack <= 0 ? 0.03125f : lack == 1 ? 0.5f : 1.0f;
    }
}
static int recruits(u8* pl);
static void notNow(u8* pl, int k, float wait) {             // no place: the search costs time, so not again at once
    int p = AT(pl, PLAYER_INDEX, int) & 7; u32 world = AT(GAME(), GAME_WORLD, u32);
    if (g_noPlace[p].world != world) { memset(&g_noPlace[p], 0, sizeof(g_noPlace[p])); g_noPlace[p].world = world; }
    g_noPlace[p].until[k] = now() + wait;
}
// Half of the mines and more wait and there is nothing to eat in the warehouses.
static int hungry(u8* pl, const Census* c) { return GENE(pl, HUNGRY) && c->done[K_COAL] + c->done[K_IRON] + c->done[K_GOLD] > 1 && !foodStock(pl, c) && (waiting(pl, K_COAL) || waiting(pl, K_IRON) || waiting(pl, K_GOLD)); }
// The link of the food chain that lags most behind the mines, one after the other.
static int orderFood(u8* a, u8* con, const Census* c, int urgent) {
    u8* pl = AT(a, AI_PLAYER, u8*); int at[2];
    static const int CHAIN[] = { K_MILL, K_BAKERY, K_FARM, K_WELL, K_PIGS, K_BUTCHER }; int tried = 0, links = GENE(pl, MEAT) && c->done[K_FARM] >= 3 ? 6 : 4;
    for (int j = 0; j < links; j++) {
        int link = -1, least = 100;
        for (int i = 0; i < links; i++) { int part = c->all[CHAIN[i]] * 100 / linkOf(pl, c, CHAIN[i]); if (CHAIN[i] == K_FARM && GENE(pl, GRAIN) && waiting(pl, K_MILL)) part /= 2; if (!(tried >> i & 1) && part < least) { least = part; link = i; } }
        if (link < 0) break;
        int k = CHAIN[link]; tried |= 1 << link;
        if (!allowed(a, KIND_ID[k])) continue;
        if (!anyPlace(a, KIND_ID[k], k, at)) { notNow(pl, k, 60.0f); continue; }
        Square q = areaOf(a, at); ((void (THISCALL*)(u8*, void*, u32, int))0x0060DB20)(con, &q, KIND_ID[k], urgent); return 1;
    }
    return 0;
}
static void orderWood(u8* a) {                              // orders for both, through the modules that ordered them in the original
    u8* pl = AT(a, AI_PLAYER, u8*); int p = AT(pl, PLAYER_INDEX, int) & 7, at[2]; float t = now();
    u8* cells = AT(a, AI_CELLS, u8*) + 0xC8; u8* con = AT(a, AI_CONSTRUCTION, u8*) + 0x154; u32 world = AT(GAME(), GAME_WORLD, u32);
    if (g_try[p].world != world || g_try[p].woodcutter > t + 60.0f || g_try[p].forester > t + 60.0f) { g_try[p].world = world; if (!g_brainTraining) g_brain[p] = LEARNS(a) && g_netReady ? BRAIN_BEST : g_keepSteps ? BRAIN_RULES : BRAIN_NONE; g_try[p].quarry = g_try[p].woodcutter = g_try[p].forester = g_try[p].ahead = g_try[p].sawmill = g_try[p].drop = g_try[p].gold = 0.0f; g_try[p].bare = 0; }
    if (C.roads && (t >= g_try[p].tools || g_try[p].tools > t + 60.0f)) { g_try[p].tools = t + 30.0f; chooseTools(a, pl); }
    if (g_keepSteps) {                                      // people and the rules as examples; the first computer player writes down the people
        if (!usesNet(pl)) example(pl);
        for (int i = 0; i < 8 && !g_brainTraining && someAI() == a; i++) if (AT(player(i), PLAYER_USED, u8) && !aiOf(player(i))) example(player(i));
    }
    if (C.roads && (t >= g_try[p].drop || g_try[p].drop > t + 100.0f)) { g_try[p].drop = t + 45.0f; dropWood(a); moveCutter(a); }
    if (usesNet(pl)) plan(a);                               // sets the numbers of the rules for the next two minutes
    if (t >= g_try[p].woodcutter && AT(cells, 0x20, u32) == 0xFFFFFFFF && allowed(a, T_WOODCUT)) {
        g_try[p].woodcutter = t + 5.0f;
        int any = bestPlace(a, T_WOODCUT, at);
        if (g_try[p].bare != !any) { g_try[p].bare = !any; say(pl, any ? "has a place for a woodcutter" : "no place for a woodcutter", NULL); }
        if (any) { Square q = areaOf(a, at); ((void (THISCALL*)(u8*, void*, u32, int))0x0060DB20)(cells, &q, T_WOODCUT, GENE(pl, WOOD_PRIO)); }
    }
    if (t >= g_try[p].forester && AT(con, 0x20, u32) == 0xFFFFFFFF && !count(pl, T_SAWMILL) && allowed(a, T_SAWMILL)) {   // the original orders it only once
        g_try[p].forester = t + 5.0f;
        if (bestSawmill(a, T_SAWMILL, at)) { Square q = areaOf(a, at); ((void (THISCALL*)(u8*, void*, u32, int))0x0060DB20)(con, &q, T_SAWMILL, 50); }
    }
    // The original orders a farm only when a finished mine is hungry, then a well, then a mill: half an hour after the first gold.
    // While boards lie around, the whole chain is built before the mines need it.
    static const struct { u32 type; int kind, n; } AHEAD[] = { { 0x07F63873u, K_FARM, 1 }, { 0xC2C7C303u, K_WELL, 1 }, { 0xF7E2ED93u, K_MILL, 1 }, { 0x0AF7BB13u, K_BAKERY, 1 }, { 0xBC203663u, K_MINT, 1 },
        { 0x07F63873u, K_FARM, 2 }, { 0x154551B3u, K_SMELTER, 1 }, { 0xFAADA31Eu, K_LOCKSMITH, 1 }, { 0xFBCA3A8Eu, K_BREWERY, 1 }, { 0xB779AB83u, K_SMITH, 1 },
        // and then more of it, step by step, as long as boards pile up: mines stand still without food, smelters without coal
        { 0x9B027DAEu, K_COAL, 2 }, { 0x07F63873u, K_FARM, 3 }, { T_FISHER, K_FISHER, 3 }, { 0x154C1DAEu, K_GOLD, 2 }, { 0xC2C7C303u, K_WELL, 2 }, { 0x0AF7BB13u, K_BAKERY, 2 }, { 0x9B027DAEu, K_COAL, 3 }, { 0x07F63873u, K_FARM, 5 },
        { 0xF7E2ED93u, K_MILL, 2 }, { T_HUNTER, K_HUNTER, 2 }, { 0xBC203663u, K_MINT, 2 }, { 0x154551B3u, K_SMELTER, 2 }, { 0xB779AB83u, K_SMITH, 2 }, { 0x9B027DAEu, K_COAL, 5 }, { 0x07F63873u, K_FARM, 7 }, { 0xFBCA3A8Eu, K_BREWERY, 2 }, { 0x154C1DAEu, K_GOLD, 3 } };
    if (C.roads && AT(con, 0x20, u32) == 0xFFFFFFFF && (clearWay(a, con) || orderDepot(a, con) || orderLookout(a, con))) return;
    if (C.roads && t >= g_try[p].sawmill && AT(con, 0x20, u32) == 0xFFFFFFFF) {
        Census c; census(pl, &c); int out[2]; g_try[p].sawmill = t + 15.0f;
        if (c.done[K_SAWMILL] == c.all[K_SAWMILL] && c.done[K_SAWMILL] > GENE(pl, SAWMILLS) && !logJam(pl)) dropOldSawmill(a);
        else if (moreSawmills(pl, &c) && allowed(a, T_SAWMILL) && bestSawmill(a, T_SAWMILL, at)) {
            say(pl, "one more sawmill: logs pile up", NULL);
            Square q = areaOf(a, at); ((void (THISCALL*)(u8*, void*, u32, int))0x0060DB20)(con, &q, T_SAWMILL, 60); return;
        }
        else if (c.done[K_SAWMILL] == c.all[K_SAWMILL] && c.done[K_SAWMILL] == GENE(pl, SAWMILLS) && goods(pl, G_BOARDS) >= GENE(pl, SAWMILL_MOVE) && c.sites < siteLimit(pl, &c)
                 && remoteDepot(a, out) && bestSawmill(a, T_SAWMILL, at)) {
            Square q = areaOf(a, at); ((void (THISCALL*)(u8*, void*, u32, int))0x0060DB20)(con, &q, T_SAWMILL, 20); return;
        }
    }
    // Who has a gold mine and a mint after 40 minutes has the strongest army after 60: these come before everything else.
    if (C.roads && t >= g_try[p].gold && AT(con, 0x20, u32) == 0xFFFFFFFF && goods(pl, G_BOARDS) >= GENE(pl, GOLD_FIRST)) {
        static const struct { u32 type; int kind; } FIRST[] = { { 0x154C1DAEu, K_GOLD }, { 0x9B027DAEu, K_COAL }, { 0xBC203663u, K_MINT } };
        Census c; census(pl, &c); g_try[p].gold = t + 5.0f;
        if (deposits(a, G_GOLD).own) for (int i = 0; i < 3; i++) {
            if (c.all[FIRST[i].kind] || !allowed(a, FIRST[i].type) || !anyPlace(a, FIRST[i].type, FIRST[i].kind, at)) continue;
            Square q = areaOf(a, at); ((void (THISCALL*)(u8*, void*, u32, int))0x0060DB20)(con, &q, FIRST[i].type, 80); return;
        }
        // the next coal mine as soon as the last one works and the stock is low
        if (GENE(pl, COAL_LOW) && c.done[K_COAL] && c.done[K_COAL] == c.all[K_COAL] && c.all[K_MINT] && goods(pl, G_COAL) < GENE(pl, COAL_LOW) && allowed(a, 0x9B027DAEu) && anyPlace(a, 0x9B027DAEu, K_COAL, at)) {
            Square q = areaOf(a, at); ((void (THISCALL*)(u8*, void*, u32, int))0x0060DB20)(con, &q, 0x9B027DAEu, 60); return;
        }
        // without a miner or a pickaxe no further mine works: the locksmith comes while there is still iron
        if (!c.all[K_LOCKSMITH] && c.all[K_GOLD] && c.all[K_COAL] && c.all[K_MINT] && goods(pl, 0x59B7633Eu) + goods(pl, G_PICKAXE) <= GENE(pl, TOOLS_FIRST) - 1 && goods(pl, 0x8198BF23u) > 0
            && allowed(a, 0xFAADA31Eu) && anyPlace(a, 0xFAADA31Eu, K_LOCKSMITH, at)) {
            Square q = areaOf(a, at); ((void (THISCALL*)(u8*, void*, u32, int))0x0060DB20)(con, &q, 0xFAADA31Eu, 70); return;
        }
        // miners do not work without food: as soon as the gold mine stands, food comes before everything but the three above
        static const struct { u32 type; int kind, n; } FOOD[] = { { T_FISHER, K_FISHER, 2 }, { 0x07F63873u, K_FARM, 1 }, { 0xC2C7C303u, K_WELL, 1 }, { 0xF7E2ED93u, K_MILL, 1 }, { 0x0AF7BB13u, K_BAKERY, 1 }, { 0x07F63873u, K_FARM, 2 }, { T_FISHER, K_FISHER, 4 } };
        if (c.done[K_GOLD] && goods(pl, G_BOARDS) >= GENE(pl, FOOD_FIRST) && GENE(pl, FOOD_FIRST) < 99) for (int i = 0; i < (int)(sizeof(FOOD) / sizeof(FOOD[0])); i++) {
            if (c.all[FOOD[i].kind] >= FOOD[i].n || !allowed(a, FOOD[i].type) || !anyPlace(a, FOOD[i].type, FOOD[i].kind, at)) continue;
            Square q = areaOf(a, at); ((void (THISCALL*)(u8*, void*, u32, int))0x0060DB20)(con, &q, FOOD[i].type, 60); return;
        }
        // The rocks are used up and so is the stock: no fort, mill or smithy without stone, so the granite mine comes at once
        if (c.done[K_FARM] && goods(pl, G_STONE) < 50 && c.done[K_QUARRY] < 5 && c.all[K_STONE] == c.done[K_STONE] && c.all[K_STONE] < 1 + forts(pl, 0) / GENE(pl, GRANITE_FORTS) && !(now() < 1800.0f) && allowed(a, KIND_ID[K_STONE])) {
            if (anyPlace(a, KIND_ID[K_STONE], K_STONE, at)) { Square q = areaOf(a, at); ((void (THISCALL*)(u8*, void*, u32, int))0x0060DB20)(con, &q, KIND_ID[K_STONE], 62); return; }
            notNow(pl, K_STONE, 60.0f);
        }
        // HUNGRY: most mines of half the countries stood without food while the mills waited for grain, and farms were only begun with
        // twenty boards in the warehouses, which such a country never has. No food, no coal, no swords, no soldiers.
        if (hungry(pl, &c) && goods(pl, G_BOARDS) >= GENE(pl, FOOD_FIRST) && orderFood(a, con, &c, 60)) return;
        // Coins need somebody to spend them on. ARMS: with fewer soldiers left to train the way to new swords begins (iron, smelter,
        // smithy, beer), with half of that a second one, with a quarter of it a third one.
        int left = recruits(pl), arms = GENE(pl, ARMS), sets = (left < arms) + (left < arms / 2) + (left < arms / 4);
        if (sets && c.done[K_MINT] && goods(pl, G_BOARDS) >= GENE(pl, FOOD_FIRST)) {
            static const int ARMY[] = { K_IRON, K_SMELTER, K_SMITH, K_BREWERY };
            for (int n = 1; n <= sets; n++) for (int i = 0; i < 4; i++) {
                int k = ARMY[i]; if (c.all[k] >= n || c.all[k] > c.done[k] || (k == K_BREWERY && n == 3) || !allowed(a, KIND_ID[k])) continue;
                if (!anyPlace(a, KIND_ID[k], k, at)) { notNow(pl, k, 60.0f); continue; }
                Square q = areaOf(a, at); ((void (THISCALL*)(u8*, void*, u32, int))0x0060DB20)(con, &q, KIND_ID[k], 58); return;
            }
        }
        // the link that lags most behind the mines, one after the other
        if (GENE(pl, FLOW) && c.done[K_GOLD] + c.done[K_COAL] && goods(pl, G_BOARDS) >= GENE(pl, CHAIN_BOARDS)) {
            if (orderFood(a, con, &c, 55)) return;
        }
    }
    // The stonecutters of the headquarters work from the start: they make room and fill the stock for towers and catapults.
    if (C.roads && t >= 240.0f && t >= g_try[p].quarry && AT(con, 0x20, u32) == 0xFFFFFFFF && goods(pl, G_BOARDS) >= GENE(pl, QUARRY_BOARDS)) {
        g_try[p].quarry = t + 20.0f;
        if (goods(pl, J_STONECUTTER) + goods(pl, G_PICKAXE) > (goods(pl, J_STONECUTTER) ? 0 : 2) && allowed(a, T_QUARRY)) {
            if (!anyPlace(a, T_QUARRY, K_QUARRY, at)) { notNow(pl, K_QUARRY, 90.0f); return; }
            Square q = areaOf(a, at); ((void (THISCALL*)(u8*, void*, u32, int))0x0060DB20)(con, &q, T_QUARRY, 30); return;
        }
    }
    if (C.roads && t >= g_try[p].ahead && AT(con, 0x20, u32) == 0xFFFFFFFF && goods(pl, G_BOARDS) >= GENE(pl, AHEAD_BOARDS)) {
        Census c; census(pl, &c); g_try[p].ahead = t + 5.0f;
        // donkeys shorten all transport: the breeder as soon as the first mint stands and boards are left
        if (GENE(pl, DONKEYS_BOARDS) && !c.all[K_DONKEYS] && c.done[K_MINT] && c.done[K_FARM] && goods(pl, G_BOARDS) >= GENE(pl, DONKEYS_BOARDS) && allowed(a, 0x1F0FCD1Eu) && anyPlace(a, 0x1F0FCD1Eu, K_DONKEYS, at)) {
            Square q = areaOf(a, at); ((void (THISCALL*)(u8*, void*, u32, int))0x0060DB20)(con, &q, 0x1F0FCD1Eu, 14); return;
        }
        for (int i = 0; i < (int)(sizeof(AHEAD) / sizeof(AHEAD[0])); i++) {
            if (i >= 10 && !GENE(pl, AHEAD_MORE)) break;
            if (c.all[AHEAD[i].kind] >= AHEAD[i].n) continue;
            if (c.all[AHEAD[i].kind] == c.done[AHEAD[i].kind] && allowed(a, AHEAD[i].type) && (anyPlace(a, AHEAD[i].type, AHEAD[i].kind, at) || (AHEAD[i].kind == K_HUNTER && bestSawmill(a, AHEAD[i].type, at)))) {
                Square q = areaOf(a, at); ((void (THISCALL*)(u8*, void*, u32, int))0x0060DB20)(con, &q, AHEAD[i].type, 12); break;
            }
        }
        // the list is done: from now on whatever is short, as long as there are boards
        static const int GROW[] = { K_COAL, K_FARM, K_MILL, K_BAKERY, K_WELL, K_IRON, K_SMELTER, K_SMITH, K_BREWERY, K_GOLD, K_MINT };
        if (GENE(pl, SCALE) && c.done[K_FARM] >= 3 && c.done[K_SMITH] && goods(pl, G_BOARDS) >= GENE(pl, SCALE_BOARDS) && AT(con, 0x20, u32) == 0xFFFFFFFF)
            for (int i = 0; i < (int)(sizeof(GROW) / sizeof(GROW[0])); i++) {
                int k = GROW[i]; if (c.all[k] - c.done[k] > (k == K_FARM) + boom(pl) / 3 || !allowed(a, KIND_ID[k]) || !anyPlace(a, KIND_ID[k], k, at)) continue;
                Square q = areaOf(a, at); ((void (THISCALL*)(u8*, void*, u32, int))0x0060DB20)(con, &q, KIND_ID[k], 13); break;
            }
    }
    if (t >= g_try[p].forester && AT(con, 0x20, u32) == 0xFFFFFFFF && allowed(a, T_FORESTER)) {
        g_try[p].forester = t + 5.0f;
        if (bestPlace(a, T_FORESTER, at)) { Square q = areaOf(a, at); ((void (THISCALL*)(u8*, void*, u32, int))0x0060DB20)(con, &q, T_FORESTER, GENE(pl, FORESTER_PRIO)); }
    }
}

// ---- goals ----
// The original AI follows a clock: stone and boards, weapons and beer after 5 minutes, donkeys after 13, coins after 20.
// Now each goal follows from the state of the country. Module: +4 AI, +0xC step (part of savegames; 0..4 are the game's own).
enum { STEP_BASICS = 1, STEP_WEAPONS = 2, STEP_DONKEYS = 3, STEP_DONE = 4, STEP_COINS = 5, STEP_ARMED = 6, STEP_ARMED_NO_GOLD = 7, STEP_DONE_NO_GOLD = 8 };
#define AI_SWITCH(a, at) O(AT((a), (at), u8), 1)            // orders for wood, coins, goals: scripts of the campaign of Vikings can switch them off
static u8* home(u8* a) {                                    // the headquarters' place in the AI's tree of needs
    u8* cells = AT(a, AI_CELL_SYSTEM, u8*); u8** first = AT(cells, 0x10, u8**);
    if (first == AT(cells, 0x14, u8**)) return NULL;
    u8** v = AT(*first, 0x3C, u8**);
    return v && v != AT(*first, 0x40, u8**) ? ((u8* (THISCALL*)(u8*))0x005FE250)(*v) : NULL;
}
static void need(u8* a, u8* top, u32 good) {
    u8* n = ((u8* (THISCALL*)(u8*, u32))0x005F93C0)(a, good);
    ((void (__cdecl*)(u8*, u8*))0x00608400)(top, n);
}
static int needs(u8* a, u32 good) {                         // needs for this good in the tree, met or not; each becomes one building
    u8* head = AT(a, 0x40, u8*); int n = 0;                 // std::map: left +0, parent +4, right +8, value +0x20, end +0x29
    for (u8* p = AT(head, 0, u8*); p != head;) {
        n += AT(AT(p, 0x20, u8*), 0x20, u32) == good;
        if (!AT(AT(p, 8, u8*), 0x29, u8)) { p = AT(p, 8, u8*); while (!AT(AT(p, 0, u8*), 0x29, u8)) p = AT(p, 0, u8*); }
        else { u8* q = AT(p, 4, u8*); while (!AT(q, 0x29, u8) && p == AT(q, 8, u8*)) { p = q; q = AT(q, 4, u8*); } p = q; }
    }
    return n;
}
static void atLeast(u8* a, u8* top, u32 good, int n) { if (needs(a, good) < n) need(a, top, good); }
static void say(u8* pl, const char* text, const Deposits* g) {  // one line in s2mods.log and in the AI log; does not influence the game
    static void (__cdecl* note)(const char*); static int asked;
    char t[600]; int s = (int)now();
    if (g) wsprintfA(t, "%d:%02d:%02d P%d %s (gold: own %d, free %d, taken %d)", s / 3600, s / 60 % 60, s % 60, AT(pl, PLAYER_INDEX, int), text, g->own, g->open, g->taken);
    else wsprintfA(t, "%d:%02d:%02d P%d %s", s / 3600, s / 60 % 60, s % 60, AT(pl, PLAYER_INDEX, int), text);
    g_host->log("better_ai", t);
    if (!asked) { HMODULE m = GetModuleHandleA("ai_recorder.dll"); asked = 1; if (m) note = (void (__cdecl*)(const char*))(void*)GetProcAddress(m, "S2AINote"); }
    if (note) note(t);
}
static void result(u8* pl, Census* c) {                     // how well this player does: the measure for later training
    char t[260]; int rank[5] = { 0 }, all = 0;
    EACH_FORT(b, pl) for (int r = 0; r < 5; r++) rank[r] += RANK_COUNT(*b, r);
    for (int r = 0; r < 5; r++) rank[r] += soldiersInStock(pl, r);
    for (int k = 0; k < KINDS; k++) all += c->done[k];
    wsprintfA(t, "result: strength %d, soldiers %d/%d/%d/%d/%d, forts %d, buildings %d, sites %d, sawmills %d, woodcutters %d, gold mines %d, coal mines %d, mints %d, smithies %d, coins %d, tools (pickaxe, hatchet, saw, gripper, rod) %d/%d/%d/%d/%d",
              strength(pl), rank[0], rank[1], rank[2], rank[3], rank[4], forts(pl, 0) - forts(pl, 1), all, c->sites, c->done[K_SAWMILL], c->done[K_WOODCUTTER], c->done[K_GOLD], c->done[K_COAL], c->done[K_MINT], c->done[K_SMITH], coins(pl), goods(pl, 0x45D899E3u), goods(pl, 0xF2B7453Eu), goods(pl, 0x3788FFC3u), goods(pl, 0x6CC2D2D3u), goods(pl, 0xF3F3DCC3u));
    say(pl, t, NULL);
}
static void nextGoal(u8* a, int* step) {
    u8 *pl = AT(a, AI_PLAYER, u8*), *top = home(a), *set = AT(a, AI_SETTINGS, u8*); float t = now(); Census c;
    if (!top) return;
    census(pl, &c);
    int first = c.done[K_SAWMILL] && c.done[K_WOODCUTTER] >= GENE(pl, FIRST_WOODCUTTERS), open = industryOpen(a, &c);
    if (first) {                                            // the AI alone wants one woodcutter for the whole country
        atLeast(a, top, G_WOOD, GENE(pl, WOOD_NEEDS) + 2 * (c.done[K_SAWMILL] - 1)); atLeast(a, top, G_BOARDS, 3);
        if (fishNearby(a)) atLeast(a, top, G_FISH, 2);
    } else atLeast(a, top, G_WOOD, GENE(pl, FIRST_WOODCUTTERS));
    if (*step == STEP_DONE) return;
    int boards = goods(pl, G_BOARDS), wantsCoins = AT(set, 0x28, int) != 0 && AI_SWITCH(a, 0x95), gold = 0, weapons = 0; Deposits g = { 0, 0, 0, 0 };
    if (wantsCoins && *step != STEP_ARMED) { g = deposits(a, G_GOLD); gold = hasGold(&g); }
    switch (*step) {
    case STEP_BASICS:
        if (!open) return;                                  // first wood, stone and land; see depositHook for the direction
        if (gold) { say(pl, "industry: coins first", &g); need(a, top, GOOD_COIN); *step = STEP_COINS; } else { weapons = 1; *step = STEP_ARMED_NO_GOLD; }
        break;
    case STEP_COINS:                                        // new soldiers once the training works, or with material to spare
        weapons = !gold || (c.done[K_MINT] && c.done[K_GOLD] && c.done[K_COAL]) || (boards >= GENE(pl, WEAPONS_BOARDS) && c.done[K_MINT]);
        if (weapons) *step = STEP_ARMED;
        break;
    case STEP_WEAPONS:                                      // a savegame from before this mod: weapons ordered, coins missing
        *step = STEP_ARMED_NO_GOLD;
        break;
    case STEP_DONKEYS:
        *step = STEP_DONE_NO_GOLD;
        break;
    case STEP_ARMED: case STEP_ARMED_NO_GOLD:
        if (t >= (float)GENE(pl, DONKEY_TIME) && boards >= 20) { need(a, top, G_DONKEY); *step = *step == STEP_ARMED ? STEP_DONE : STEP_DONE_NO_GOLD; }
        break;
    }
    if (weapons) { say(pl, "industry: weapons and beer", &g); if (AT(set, 0x24, int)) { need(a, top, G_WEAPON); need(a, top, G_BEER); } }
    if (gold && open && (*step == STEP_ARMED_NO_GOLD || *step == STEP_DONE_NO_GOLD)) {      // for example after an enemy has lost the land
        say(pl, "industry: coins", &g); need(a, top, GOOD_COIN); *step = *step == STEP_ARMED_NO_GOLD ? STEP_ARMED : STEP_DONE;
    }
}
static void THISCALL goalsHook(u8* m) {
    u8* a = AT(m, MOD_AI, u8*); int* step = &AT(m, 0xC, int);
    if (g_reset) { for (int i = 0; i < 8; i++) { g_progress[i].world = 0; g_try[i].world = 0; g_flood[i].world = 0; for (int k = 0; k < SITES; k++) g_site[i][k].id = 0; for (int k = 0; k < BAD; k++) g_bad[i][k].until = 0; } g_reset = 0; }
    watchProgress(AT(a, AI_PLAYER, u8*));
    if (PLAIN_AI(a)) { if (g_keepSteps) example(AT(a, AI_PLAYER, u8*)); ((void (THISCALL*)(u8*))0x006021E0)(m); return; }
    if (C.orders && AI_SWITCH(a, 0x94)) orderWood(a);
    if (AI_SWITCH(a, 0x96) && *step >= STEP_BASICS) nextGoal(a, step);
    int keep = *step;
    if (keep >= STEP_BASICS) *step = STEP_DONE;             // the rest of the original: more stone and boards when they run low
    ((void (THISCALL*)(u8*))0x006021E0)(m);
    if (keep >= STEP_BASICS) *step = keep;
}

static void THISCALL watchHook(u8* m) {                     // only the progress of the training: the attack needs it
    if (g_reset) { for (int i = 0; i < 8; i++) { g_progress[i].world = 0; for (int k = 0; k < SITES; k++) g_site[i][k].id = 0; for (int k = 0; k < BAD; k++) g_bad[i][k].until = 0; } g_reset = 0; }
    watchProgress(AT(AT(m, MOD_AI, u8*), AI_PLAYER, u8*));
    ((void (THISCALL*)(u8*))0x006021E0)(m);
}

// ---- deposits the AI lacks ----
// When no own area has a deposit it needs, the AI claims land in that direction. The original rates a deposit with
// 1200 - 30 x distance and ignores everything below 0: gold more than 40 fields away was never a goal.
static u8* needOf(u8* ref) { return ((u8* (THISCALL*)(u8*))0x005FE170)(ref); }
static int urgency(u8* a, u32 good) {                       // small = first
    u8* pl = AT(a, AI_PLAYER, u8*);
    if (good == G_STONE && goods(pl, G_STONE) < 10) return 0;
    int r = good == G_GOLD ? 1 : good == G_COAL ? 2 : good == G_IRON ? 3 : 9;
    return r < 9 && deposits(a, good).failures >= LOST / 2 ? 9 : r;    // does not get there: waits its turn like the others
}
// The original looks for gold only after it has decided to build a mine, and that only after it has food. The land comes
// first: as long as an own gold, coal or iron deposit is missing, the nearest one is the direction of the expansion.
static int nearest(u8* a, u32 good, Square* at) {           // distance to the nearest own fort; failed attempts count as distance
    u8* pl = AT(a, AI_PLAYER, u8*); u8* grid = AT(AT(a, AI_MAP, u8*), 0x7C, u8*); int w = AT(grid, 0x1C, int), h = AT(grid, 0x20, int), best = 1 << 30;
    int* owner = AT(AT(AT(GAME(), 0x34, u8*), 0x1C, u8*), 0x14, int*); int width = *(int*)0x006C0BF0, height = *(int*)0x006C0BF4;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        u8* sq = AT(grid, 0x10, u8*) + (y * w + x) * 0x14; int here = 0;
        for (u8* e = AT(sq, 8, u8*); e != AT(sq, 0xC, u8*); e += 0x14) here |= AT(e, 4, u32) == good && AT(e, 0xC, int) > 0 && reachable(a, AT(e, 0x10, int));
        int fx = x * 4 + 2 < width ? x * 4 + 2 : width - 1, fy = y * 4 + 2 < height ? y * 4 + 2 : height - 1;
        if (!here || (owner[fy * width + fx] >= 0 && owner[fy * width + fx] < 8)) continue;
        Square big = { 0x00699C94, x / 4, y / 4 }; int f = (int)VISITS(a, &big), d = 1 << 20;
        if (f >= LOST) continue;
        EACH_FORT(b, pl) { int dx = AT(*b, B_POS, int) - fx, dy = AT(*b, B_POS + 4, int) - fy; if (dx < 0) dx = -dx; if (dy < 0) dy = -dy; if (dx < dy) dx = dy; if (dx < d) d = dx; }
        d += 8 * f;
        if (d < best) { best = d; at->x = x; at->y = y; }
    }
    return best;
}
static int headFor(u8* a, u8* m) {
    if (goods(AT(a, AI_PLAYER, u8*), G_STONE) < 10) return 0;       // stone is more urgent: see urgency()
    static const u32 wanted[] = { G_GOLD, G_COAL, G_IRON }; static const char* const WHERE[] = { "heads for gold", "heads for coal", "heads for iron" }; static u8 told[8];
    for (int j = 0; j < 6; j++) {
        int i = j % 3; Deposits d = deposits(a, wanted[i]); Square at = { 0, 0, 0 };
        if (!missing(a, &d, j / 3) || !d.open || d.failures >= LOST || nearest(a, wanted[i], &at) == 1 << 30) continue;
        int field[2] = { at.x * 4, at.y * 4 }; u8* pl = AT(a, AI_PLAYER, u8*); int p = AT(pl, PLAYER_INDEX, int) & 7;
        ((void (THISCALL*)(u8*, int, int*))0x006114D0)(m + 0x20, 1, field);
        AT(m, 0x34, u32) = wanted[i]; AT(m, 0x30, float) = (float)i - 10.0f;
        if (told[p] != i + 1) { told[p] = (u8)(i + 1); say(pl, WHERE[i], &d); }
        return 1;
    }
    return 0;
}
static void THISCALL depositHook(u8* m) {                   // m: +0x14 list of needs, +0x24 proposal (kind, x, y, time), +0x34 good
    u8* a = AT(m, MOD_AI, u8*); u8 **v = AT(m, 0x14, u8**), **e = AT(m, 0x18, u8**);
    if (PLAIN_AI(a)) { ((void (THISCALL*)(u8*))0x00604670)(m); return; }
    if (AT(m, 0x24, int) || headFor(a, m) || !v || v == e) return;
    int best = 0, bestRank = 100;
    for (int i = 0; i < e - v; i++) { int r = urgency(a, AT(needOf(v[i]), 0x20, u32)); if (r < bestRank) { bestRank = r; best = i; } }
    u8* first = v[best]; for (int i = best; i > 0; i--) v[i] = v[i - 1];
    v[0] = first;
    ((void (THISCALL*)(u8*))0x00604670)(m);
    if (AT(m, 0x24, int) && bestRank < 9) AT(m, 0x30, float) = (float)bestRank - 10.0f;     // the oldest proposal is carried out first
}
static float THISCALL scoreHook(u8* m, Square* sq, u32 good) {
    float r = ((float (THISCALL*)(u8*, Square*, u32))0x006042B0)(m, sq, good);
    if (r == -1000.0f || r >= 600.0f || PLAIN_AI(AT(m, MOD_AI, u8*))) return r;             // -1000: nothing there
    return 360000.0f / (1200.0f - r);                       // same order, but never below 0
}

// ---- where to build ----
// Up to 20 buildings went into one area of 16 x 16 fields. With fewer the AI asks for new land instead; when it gets none,
// unused boards pile up and raise the limit again.
static int crowd(u8* cell) { return (int)(AT(cell, 0xB0, u8**) - AT(cell, 0xAC, u8**)); }
static int THISCALL roomHook(u8* cell, u8* n) {
    int ok = ((int (THISCALL*)(u8*, u8*))0x005FF740)(cell, n) & 0xFF; u8* pl = NULL;
    if (!ok) return 0;
    u8* s = AT(GAME(), GAME_AI, u8*);
    for (int i = 0; i < 8 && !pl; i++) {
        u8* a = AT(s, AI_PLAYERS + 4 * i, u8*); if (!a || !AT(a, AI_ACTIVE, u8)) continue;
        u8* cells = AT(a, AI_CELL_SYSTEM, u8*);
        for (u8** c = AT(cells, 0x10, u8**); c != AT(cells, 0x14, u8**); c++) if (*c == cell) { pl = AT(a, AI_PLAYER, u8*); break; }
    }
    if (!pl || PLAIN(pl)) return ok;
    u32 good = AT(n, 0x20, u32);
    return crowd(cell) < GENE(pl, AREA) + goods(pl, G_BOARDS) / (GENE(pl, BOOM) ? 5 : 10) + (good == G_BOARDS || good == G_WOOD || good == G_STONE ? 4 : 0);
}
static int THISCALL costHook(u8* cell, u32 good) {          // the game takes 50 points per building of the same kind
    int n = ((int (THISCALL*)(u8*, u32))0x005FFB40)(cell, good), x = AT(cell, 0x2C, int), y = AT(cell, 0x30, int), nearest = 1000; u8* pl = NULL;
    u8* s = AT(GAME(), GAME_AI, u8*);
    for (int i = 0; i < 8 && !pl; i++) {
        u8* a = AT(s, AI_PLAYERS + 4 * i, u8*); if (!a || !AT(a, AI_ACTIVE, u8)) continue;
        u8* cells = AT(a, AI_CELL_SYSTEM, u8*);
        for (u8** c = AT(cells, 0x10, u8**); c != AT(cells, 0x14, u8**); c++) if (*c == cell) { pl = AT(a, AI_PLAYER, u8*); break; }
    }
    if (!pl || PLAIN(pl)) return n;
    u8* w = AT(GAME(), GAME_WORLD, u8*);
    for (u8** b = AT(w, WORLD_MIL_BEGIN, u8**); b != AT(w, WORLD_MIL_END, u8**); b++) {
        if (AT(*b, B_PLAYER, u8*) == pl) continue;
        int dx = AT(*b, B_POS, int) - x, dy = AT(*b, B_POS + 4, int) - y; if (dx < 0) dx = -dx; if (dy < 0) dy = -dy;
        int d = dx > dy ? dx : dy; if (d < nearest) nearest = d;
    }
    return n + crowd(cell) / 5 + (nearest < 20 ? 3 : nearest < 32 ? 1 : 0);     // not all in one place, not next to an enemy
}

// ---- building orders ----
// Every module of the AI announces what it wants through one function. An order that is not taken down is simply not
// there: the module looks at the next area the next time.
#define ORDER(o, c, t, p) (((void (THISCALL*)(u8*, void*, u32, int))0x0060DB20)((o), (c), (t), (p)))
static u8* ownerOf(u8* order) {
    u8* s = AT(GAME(), GAME_AI, u8*);
    for (int i = 0; s && i < 8; i++) {
        u8* a = AT(s, AI_PLAYERS + 4 * i, u8*);
        if (!a || !AT(a, AI_ACTIVE, u8)) continue;
        u8 *con = AT(a, AI_CONSTRUCTION, u8*), *cells = AT(a, AI_CELLS, u8*);
        if (order == cells + 0xC8 || order == cells + 0x54 || order == cells + O(0x104, 0x100) || order == con + 0x154 || order == con + 0x1DC || order == con + 0x224) return AT(a, AI_PLAYER, u8*);
    }
    return NULL;
}
// The K. Rebalance Patch asks for limits the game does not know: 2 foresters, 5 sawmills and 3 smelters for the opponent "Strong".
// [BetterAI] KPatchLimits = 1 adds them. (Its "no foresters at the start" is what the original does anyway.)
static int g_kpatch;
static int overLimit(u8* pl, u32 type) {
    u8* a = aiOf(pl); u8* set = a ? AT(a, AI_SETTINGS, u8*) : NULL; Census c;
    int most = type == T_FORESTER ? 2 : type == T_SAWMILL ? 5 : type == 0x154551B3u ? 3 : 0;
    if (!most || !g_kpatch || !g_onlyLearned || !set || AT(set, -4, int) != 3) return 0;
    census(pl, &c); return c.all[type == T_FORESTER ? K_FORESTER : type == T_SAWMILL ? K_SAWMILL : K_SMELTER] >= most;
}
static int needless(u8* pl, u32 type) { u8* a = aiOf(pl); return a && !PLAIN(pl) && !allowed(a, type); }
static void THISCALL orderHook(u8* order, void* cell, u32 type, int prio) {
    u8* pl = ownerOf(order);
    if (pl && (needless(pl, type) || overLimit(pl, type))) return;
    if (pl && (type == T_FORESTER || type == T_WOODCUT) && C.goals && !PLAIN(pl)) return;      // see orderWood
    ORDER(order, cell, type, prio);
}

// The game looks for a woodcutter's place only when it did not order a quarry: go on there when the quarry is not wanted.
int __stdcall quarryWanted(u8* order) { u8* pl = ownerOf(order); return !pl || !needless(pl, T_QUARRY); }
__asm__(".globl _quarryStub\n_quarryStub:\n pushl %ecx\n pushl %ecx\n call _quarryWanted@4\n popl %ecx\n testl %eax,%eax\n jz 1f\n"
        " movl $0x0060DB20,%eax\n jmp *%eax\n1:\n addl $16,%esp\n movl $0x0060E2C1,%eax\n jmp *%eax\n");
extern void quarryStub(void);

// The needs of the economy: the AI chooses the most urgent good and builds what makes it. Goods whose building has to
// wait are not up for choice, so that they do not keep back the others.
static int THISCALL choiceHook(u8* m, u32 good) {
    int known = 0, ok = ((int (THISCALL*)(u8*, u32))0x006061A0)(m, good) & 0xFF;
    if (!ok) return 0;
    int plain = PLAIN_AI(AT(m, MOD_AI, u8*)); if (plain && !g_kpatch) return ok;
    for (int at = 0x48; at <= 0x54; at += 0xC) {            // two lists good -> building: +0x48 ordinary, +0x54 mines
        u8* out[2] = { NULL, NULL }; u32 key = good;
        ((void (THISCALL*)(u8*, void*, u32*))0x004550D0)(m + at, out, &key);
        if (out[0] == AT(m, at + 4, u8*)) continue;
        u32 type = AT(out[0], 0x10, u32);
        if (type == 0xFFFFFFFF) return ok;
        known = 1; if (plain ? !overLimit(AT(AT(m, MOD_AI, u8*), AI_PLAYER, u8*), type) : allowed(AT(m, MOD_AI, u8*), type)) return ok;
    }
    return known ? 0 : ok;
}
// An order waits in its module until the construction takes it. By then there may be enough sites.
static void THISCALL pickHook(u8* con, u8* order, int source, float* best) {
    u32 type = AT(order, 0x20, u32); u8* a = AT(con, MOD_AI, u8*);
    if (type != 0xFFFFFFFF && !PLAIN_AI(a)) { Census c; u8* pl = AT(a, AI_PLAYER, u8*); census(pl, &c); if (c.sites >= siteLimit(pl, &c) + (GENE(pl, GOLD_FIRST) < 99 && ((type == 0x154C1DAEu && !c.all[K_GOLD]) || (type == 0x9B027DAEu && !c.all[K_COAL]) || (type == 0xBC203663u && !c.all[K_MINT])) ? 2 : 0)) return; }
    ((void (THISCALL*)(u8*, u8*, int, float*))0x00603060)(con, order, source, best);
}
// Coal is the narrow point of every large country, and all users get their share of it: the mints burn it for coins nobody
// is left to spend, while iron ore piles up and no soldier gets a sword. So whoever has worked ahead rests, with the switch
// from the window of the building, until the stock is used up: that leaves the coal, and the food of the mines, to the others.
static int campCount(u8* pl); static int recruits(u8* pl);
static int rests(u8* pl, int k, int works) {                // should buildings of this kind rest? REST: coins per spare soldier kept in stock, 0: never
    int have, much, few, keep = GENE(pl, REST);
    switch (k) {
    case K_MINT: have = coins(pl) - recruits(pl); much = keep; few = keep / 3; break;
    case K_GOLD: have = goods(pl, G_GOLD); much = 8; few = 3; break;
    case K_IRON: have = goods(pl, G_IRON); much = 15; few = 6; break;
    case K_BREWERY: have = goods(pl, G_BEER); much = 20; few = 8; break;
    // COINS_FIRST (0: off): the other way round, with so many soldiers to train and no coins it is the weapons that wait.
    case K_SMITH: case K_SMELTER:
        keep = GENE(pl, COINS_FIRST); much = keep; few = keep * 2 / 3; have = 0;
        if (keep && count(pl, 0xBC203663u) && goods(pl, G_COAL) < 8 && coins(pl) < 5 && since(AT(pl, PLAYER_INDEX, int)) < 300.0f && (k == K_SMITH || goods(pl, 0x8198BF23u) >= 4)) {
            Census c; census(pl, &c); if (c.done[K_MINT] && c.done[K_GOLD]) have = recruits(pl);
        }
        break;
    default: return 0;
    }
    return keep && have >= (works ? much : few);
}
// The game keeps one order of each part of the AI. The one for buildings is busy most of the time, so catapults use that of the
// military part, as the original does.
static Square areaOf(u8* a, const int* at);
static void orderCatapults(u8* a, u8* slot) {
    u8* pl = AT(a, AI_PLAYER, u8*); int p = AT(pl, PLAYER_INDEX, int) & 7, at[2]; float t = now(); u32 world = AT(GAME(), GAME_WORLD, u32);
    static struct { u32 world; float next; } shots[8];
    if (GENE(pl, CATAPULT_FRONT) && (shots[p].world != world || shots[p].next > t + 21.0f)) { shots[p].world = world; shots[p].next = 0.0f; }
    static struct { u32 world; float told; int asked, busy, sites, stone, boards, other, none, ordered; } why[8];
    if (why[p].world != world || why[p].told > t) { memset(&why[p], 0, sizeof(why[p])); why[p].world = world; why[p].told = t; }
    if (GENE(pl, CATAPULT_FRONT) && t >= shots[p].next) {
        shots[p].next = t + 10.0f; why[p].asked++;
        if (AT(slot, 0x20, u32) != 0xFFFFFFFF) { why[p].busy++; shots[p].next = t + 1.0f; }
        else if (!allowed(a, T_CATAPULT)) {
            Census c; census(pl, &c);
            if (c.sites - c.fortSites >= siteLimit(pl, &c) - 1) why[p].sites++; else if (goods(pl, G_STONE) < GENE(pl, CATAPULT_START) + c.all[K_CATAPULT] * GENE(pl, CATAPULT_EACH)) why[p].stone++; else if (goods(pl, G_BOARDS) < 10) why[p].boards++; else why[p].other++;
        }
        else if (!catapultPlace(a, at)) why[p].none++;
        else { Square q = areaOf(a, at); why[p].ordered++; shots[p].next = t + 20.0f; ((void (THISCALL*)(u8*, void*, u32, int))0x0060DB20)(slot, &q, T_CATAPULT, 65); return; }
    }
    if (GENE(pl, CATAPULT_FRONT) && t > why[p].told + 600.0f) {
        char s[200]; wsprintfA(s, "catapult orders: %d looks, %d other order first, %d too many sites, %d stone, %d boards, %d other, %d no place (last: %d fields in reach, %d of every eighth free), %d ordered", why[p].asked, why[p].busy, why[p].sites, why[p].stone, why[p].boards, why[p].other, why[p].none, g_near, g_free, why[p].ordered);
        say(pl, s, NULL); memset(&why[p], 0, sizeof(why[p])); why[p].world = world; why[p].told = t;
    }
}
static void THISCALL catapultHook(u8* m) {                  // m: a part of the military module, AI at +4
    u8* a = AT(m, MOD_AI, u8*); u8* pl = AT(a, AI_PLAYER, u8*); u8* set = AT(a, AI_SETTINGS, u8*); u8* w = AT(GAME(), GAME_WORLD, u8*);
    if (PLAIN(pl)) { ((void (THISCALL*)(u8*))0x0060E940)(m); return; }
    // They eat the stone of the building sites: below half of the wanted stock they rest, as with the button in their window.
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++) {
        if (AT(*b, B_PLAYER, u8*) != pl || !finished(*b)) continue;
        int k = kindOfType(AT(*b, B_TYPE, u8*));
        if (k == K_MINT || k == K_GOLD || k == K_IRON || k == K_BREWERY || k == K_SMITH || k == K_SMELTER) {
            int on = AT(*b, B_WORKING, u8), rest = rests(pl, k, on);
            if (on == rest) { char t[80]; ((void (THISCALL*)(u8*, int))0x005ED3F0)(*b + 0x258, !rest); wsprintfA(t, "%s %s", typeNameOf(AT(AT(*b, B_TYPE, u8*), TYPE_ID, u32)), rest ? (k == K_SMITH || k == K_SMELTER ? "rests: the coal is for coins" : "rests: enough in stock") : "works again"); say(pl, t, NULL); }
            continue;
        }
        if (AT(AT(*b, B_TYPE, u8*), TYPE_ID, u32) != T_CATAPULT) continue;
        int stone = goods(pl, G_STONE), works = AT(*b, B_WORKING, u8);
        if (works ? stone < GENE(pl, CATAPULT_STONE) / 2 : stone >= GENE(pl, CATAPULT_STONE)) { ((void (THISCALL*)(u8*, int))0x005ED3F0)(*b + 0x258, !works); say(pl, !works ? "catapult: enough stone again" : "catapult rests: stone is short", NULL); }
    }
    if (GENE(pl, CATAPULT_FRONT)) { orderCatapults(a, m + 0x30); return; }
    if (!GENE(pl, CATAPULTS) || !allowed(a, T_CATAPULT)) return;
    u8 old = AT(set, 0x32, u8); AT(set, 0x32, u8) = 1;       // in case the opponent's script switches catapults off
    ((void (THISCALL*)(u8*))0x0060E940)(m); AT(set, 0x32, u8) = old;
}
// The original chooses guardhouses and larger for new land. Barracks are finished in half the time: far from enemies they do,
// until the training needs a large building. Result: 0 barracks to 3 fortress, less one for each place that was too small.
static int generalsOf(u8* pl); static int limitOf(u8* b);
static int THISCALL sizeOfFort(u8* m, int* at, int upgrade, int failed) {
    int r = ((int (THISCALL*)(u8*, int*, int, int))0x00613950)(m, at, upgrade, failed); u8* a = AT(m, 0, u8*); u8* pl = AT(a, AI_PLAYER, u8*); Census c;
    if (PLAIN(pl)) return r;
    u8* w = AT(GAME(), GAME_WORLD, u8*); int border = 0, building = 0, front = 0, base = 0;
    // CROWD (0: off): so many generals wait in the warehouses because the forts at the border are full: twice as many large ones there
    int crowd = GENE(pl, CROWD) && soldiersInStock(pl, 4) >= GENE(pl, CROWD), apart = crowd ? GENE(pl, BASE_APART) / 2 : GENE(pl, BASE_APART);
    for (u8** b = AT(w, WORLD_MIL_BEGIN, u8**); b != AT(w, WORLD_MIL_END, u8**); b++) {
        if (AT(*b, B_PLAYER, u8*) == pl) { building |= AT(*b, B_UPGRADING, u8); base |= limitOf(*b) >= 6 && away(at[0], at[1], &AT(*b, B_POS, int)) < apart; continue; }
        front |= away(at[0], at[1], &AT(*b, B_POS, int)) < 16; int dx = AT(*b, B_POS, int) - at[0], dy = AT(*b, B_POS + 4, int) - at[1]; if (dx < 0) dx = -dx; if (dy < 0) dy = -dy;
        border |= (dx > dy ? dx : dy) < GENE(pl, BORDER);
    }
    if (front && !base && !upgrade && GENE(pl, ASSAULT) && generalsOf(pl) >= GENE(pl, ASSAULT) && goods(pl, G_BOARDS) >= GENE(pl, BASE_BOARDS)) return GENE(pl, BASE_SIZE) - failed;    // a base for the attack
    if (front && !base && upgrade && !building && (crowd || GENE(pl, FRONT_UP)) && generalsOf(pl) >= GENE(pl, ASSAULT) && goods(pl, G_BOARDS) >= GENE(pl, BASE_BOARDS)) return 2;      // or a small one there becomes one
    if (border) return r;                                     // at a border the original decides
    census(pl, &c);
    int large = c.all[K_MINT] && !(c.all[K_TOWER] + c.all[K_FORTRESS]) && goods(pl, G_BOARDS) >= GENE(pl, LARGE_FORT_BOARDS) && !building;
    if (upgrade) return large ? 2 : -1;                     // no material for larger buildings where no enemy is
    return (large ? 2 : 0) - failed;
}

// ---- pace ----
// After each building the original AI waits twice as long as before (up to a minute), whatever it has in stock.
static void THISCALL doneHook(u8* con) {
    int source = AT(con, CON_SOURCE, int); u8* pl = AT(AT(con, MOD_AI, u8*), AI_PLAYER, u8*);
    ((void (THISCALL*)(u8*))0x00602CE0)(con);
    if (PLAIN(pl)) return;
    int boards = goods(pl, G_BOARDS), stone = goods(pl, G_STONE);
    if ((source == 3 && boards >= 4) || (boards >= GENE(pl, PACE_BOARDS) && stone >= 5)) AT(con, CON_STEP, int) = -1;   // the game doubles this and adds 2
    else if (boards >= 8) AT(con, CON_STEP, int) = 0;
}
// The original looks for a place every 311 ticks and rests three times after each success: some minutes per building.
void __stdcall expand(u8* m, u32 tick) {
    sea(AT(m, MOD_AI, u8*), tick); if (!PLAIN_AI(AT(m, MOD_AI, u8*)) && GENE(AT(AT(m, MOD_AI, u8*), AI_PLAYER, u8*), SEA)) toSea(AT(m, MOD_AI, u8*), AT(AT(m, MOD_AI, u8*), AI_PLAYER, u8*));
    u8* pl = AT(AT(m, MOD_AI, u8*), AI_PLAYER, u8*); int boards = goods(pl, G_BOARDS), rich = boards >= GENE(pl, EXPAND_BOARDS);
    if (PLAIN(pl)) { if (tick % 311 == 0) ((void (THISCALL*)(u8*))0x0060FA50)(m); return; }
    // The game thinks about attacks once in 641 ticks, about a minute, and starts one fight at a time: too slow for a large army.
    int pace = GENE(pl, ATTACK_PACE); if (pace >= 20 && C.attack && tick % pace == 0 && tick % 641) ((void (THISCALL*)(u8*))0x00610A00)(m + 0x68);      // ATTACK_PACE (0: off): more often
    int sites = forts(pl, 1);                               // new land comes with a finished building: no hurry while one is under way
    if (tick % 311 != 0 && !(rich && tick % (sites ? GENE(pl, EXPAND_TICKS_BUSY) : GENE(pl, EXPAND_TICKS)) == 0)) return;
    if (C.orders && !allowed(AT(m, MOD_AI, u8*), 0xA7BBC573u)) return;       // barracks stand for all military buildings here
    if (!C.orders && rich && sites >= 1 + boards / 25) return;
    if (rich && AT(m, EXPAND_WAIT, int) > 0) AT(m, EXPAND_WAIT, int) = 0;
    ((void (THISCALL*)(u8*))0x0060FA50)(m);
}
__asm__(".globl _expandStub\n_expandStub:\n pushl %edi\n pushl %ecx\n call _expand@8\n ret\n");      // edi: the AI's tick
extern void expandStub(void);
static int THISCALL shipsHook(u8* m) { int n = ((int (THISCALL*)(u8*))0x0060A950)(m); if (PLAIN_AI(AT(m, 4, u8*))) return 2 * n; u8* pl = AT(AT(m, 4, u8*), AI_PLAYER, u8*); if (!GENE(pl, SEA)) return n; n += n > 0; return n > GENE(pl, SEA_SHIPS) ? GENE(pl, SEA_SHIPS) : n; }   // one ship for each harbor (was: two)

// ---- training behind the border ----
// The original AI empties every building more than 24 fields from an enemy and keeps the recruits in the headquarters,
// where they never see a coin. Now the largest of these buildings stay manned as training camps.
static int limitOf(u8* b) { return AT(AT(b, B_TYPE, u8*), TYPE_SOLDIER_LIMIT, int); }
static int suits(u8* b) { return (AT(b, B_ENEMY_DIST, int) >= INLAND || (GENE(AT(b, B_PLAYER, u8*), DRILL) && AT(b, B_ENEMY_DIST, int) >= GENE(AT(b, B_PLAYER, u8*), DRILL_FROM))) && !AT(AT(b, B_TYPE, u8*), TYPE_IS_DEPOT, u8) && limitOf(b) > 1 && finished(b); }
static int recruits(u8* pl) {                               // soldiers that still need coins
    int n = 0;
    EACH_FORT(b, pl) for (int r = 0; r < 4; r++) n += RANK_COUNT(*b, r);
    for (int r = 0; r < 4; r++) n += soldiersInStock(pl, r);
    return n;
}
// CALM (0: off): soldiers on their way are not counted as recruits. So when three men left for the third camp there were too few for
// three camps, they were called back, and then there were enough again: one man every five seconds through a door that lets out one
// person or good every three, while mines had no food and sites no leveller. Now a camp is only given up with clearly fewer recruits.
static int campCount(u8* pl) {
    static struct { u32 world; float next; int n; } had[8]; int per = GENE(pl, RECRUITS_PER_CAMP), most = GENE(pl, CAMPS), p = AT(pl, PLAYER_INDEX, int) & 7;
    if (!GENE(pl, CALM)) { int n = 1 + recruits(pl) / per; return n > most ? most : n; }
    float t = now(); u32 world = AT(GAME(), GAME_WORLD, u32);
    if (had[p].world != world || t >= had[p].next || had[p].next > t + 11.0f) {
        int all = recruits(pl), n = 1 + all / per; if (n > most) n = most;
        if (had[p].world == world && n < had[p].n && all + 12 >= (had[p].n - 1) * per) n = had[p].n;
        had[p].world = world; had[p].next = t + 10.0f; had[p].n = n;
    }
    return had[p].n;
}
// DRILL (0: off), as good players do it: all privates wait in one warehouse far from the enemy, all coins go to the one or two large
// forts next to it, and nobody lies about in the other forts behind the border. That warehouse takes no generals. When everybody
// in a camp is a general, the whole camp is emptied at once and filled with privates again; the generals go to the forts at the
// border, or to the warehouse nearest to it, which takes only generals.
#define DEPOT_RESERVE 0x3C8                                 // int[5]: soldiers of each rank that stay in a headquarters
#ifdef S2_BASE                                              // the base game does this inside its command
#define TURN_AWAY(w, b, good, on) turnAway((b), (good), (on))
static void turnAway(u8* b, u32 good, int on) { AT(((u8* (THISCALL*)(u8*, const u32*))BASE_AT(0x005E20F0))(b + 0x3E0, &good), 5, u8) = (u8)on; if (on == 1) AT(b, 0xAC, u8) = 0; }
#else
#define TURN_AWAY(w, b, good, on) (((void (THISCALL*)(u8*, u8*, u32, int))0x005E0D20)((w), (b), (good), (on)))      // the warehouse takes no more of it and sends away what it has
#endif
#define CAN_UPGRADE(b) (((int (THISCALL*)(u8*))0x005EB520)((b) + O(0x53C, 0x534)) & 0xFF)
#define UPGRADE(b)     (((void (THISCALL*)(u8*))0x005EB230)((b) + O(0x53C, 0x534)))
static struct { u32 world; float next, upgraded; int home[2], ahead[2], gold; struct { int x, y; float since; } out[8]; } g_drill[8];
static int rankGood(int r) { return (int)((u32* (THISCALL*)(u8*, int))0x0043D300)(((u8* (*)(void))0x00435C70)() + 0xAC, r)[0]; }
static int campWorth(u8* pl, u8* b) { int p = AT(pl, PLAYER_INDEX, int) & 7, d = g_drill[p].world == AT(GAME(), GAME_WORLD, u32) ? away(g_drill[p].home[0], g_drill[p].home[1], &AT(b, B_POS, int)) : 0; return limitOf(b) * 8 - d; }
static int isAmongLargest(u8* pl, u8* camp) {               // of equal ones the older counts as larger
    int larger = 0, before = 1;
    if (GENE(pl, DRILL)) {                                  // a large one near the warehouse of the privates
        int mine = campWorth(pl, camp);
        EACH_FORT(b, pl) { if (*b == camp) before = 0; else if (suits(*b) && !AT(*b, B_UPGRADING, u8)) { int w = campWorth(pl, *b); larger += w > mine || (before && w == mine); } }
        return larger < campCount(pl);
    }
    EACH_FORT(b, pl) { if (*b == camp) before = 0; else if (suits(*b)) larger += limitOf(*b) > limitOf(camp) || (before && limitOf(*b) == limitOf(camp)); }
    return larger < campCount(pl);
}
static int isCamp(u8* b) { return C.camps && b && !PLAIN(AT(b, B_PLAYER, u8*)) && !AT(b, B_MOVE_OUT, u8) && suits(b) && aiOf(AT(b, B_PLAYER, u8*)) && isAmongLargest(AT(b, B_PLAYER, u8*), b); }
static int givesUp(u8* b);
static int hostile(u8* pl, u8* enemy);
static int enemyNear(u8* pl, const int* at) {               // fields to the nearest enemy fort, 99: far
    u8* w = AT(GAME(), GAME_WORLD, u8*); int least = 99;
    for (u8** b = AT(w, WORLD_MIL_BEGIN, u8**); b != AT(w, WORLD_MIL_END, u8**); b++) { u8* e = AT(*b, B_PLAYER, u8*); if (e && hostile(pl, e)) { int d = away(at[0], at[1], &AT(*b, B_POS, int)); if (d < least) least = d; } }
    return least;
}
static void drillDepots(u8* pl) {
    int p = AT(pl, PLAYER_INDEX, int) & 7; float t = now(); u8 *w = AT(GAME(), GAME_WORLD, u8*), *home = NULL, *ahead = NULL, *depot[24]; int n = 0, far_[24], best = -999, least = 999, homeFar = 0;
    if (g_drill[p].world != (u32)w || g_drill[p].next > t + 11.0f) { memset(&g_drill[p], 0, sizeof(g_drill[p])); g_drill[p].world = (u32)w; g_drill[p].home[0] = g_drill[p].ahead[0] = -1; }
    if (g_drill[p].next > t) return;
    g_drill[p].next = t + 10.0f;
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++) {
        if (AT(*b, B_PLAYER, u8*) != pl || !AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8) || !finished(*b) || n == 24) continue;
        depot[n] = *b; far_[n] = enemyNear(pl, &AT(*b, B_POS, int)); n++;
    }
    for (int i = 0; i < n; i++) {                           // the present one stays while it is safe; else the headquarters, else the safest
        int v = (far_[i] > 40 ? 40 : far_[i]) + (AT(depot[i], B_POS, int) == g_drill[p].home[0] && AT(depot[i], B_POS + 4, int) == g_drill[p].home[1] ? 15 : 0) + (AT(AT(depot[i], B_TYPE, u8*), TYPE_ID, u32) == 0xF6E26CB3u ? 8 : 0);
        if (v > best) { best = v; home = depot[i]; homeFar = far_[i]; }
    }
    if (!home) return;
    for (int i = 0; i < n; i++) {
        int v = far_[i] - (AT(depot[i], B_POS, int) == g_drill[p].ahead[0] && AT(depot[i], B_POS + 4, int) == g_drill[p].ahead[1] ? 4 : 0);
        if (depot[i] != home && far_[i] >= 9 && far_[i] < homeFar && v < least) { least = v; ahead = depot[i]; }
    }
    int a[2] = { ahead ? AT(ahead, B_POS, int) : -1, ahead ? AT(ahead, B_POS + 4, int) : -1 };
    if (g_drill[p].home[0] != AT(home, B_POS, int) || g_drill[p].home[1] != AT(home, B_POS + 4, int) || a[0] != g_drill[p].ahead[0] || a[1] != g_drill[p].ahead[1]) {
        char s[100]; wsprintfA(s, "privates wait at %d,%d (enemy %d), generals at %d,%d", AT(home, B_POS, int), AT(home, B_POS + 4, int), homeFar, a[0], a[1]); say(pl, s, NULL);
        g_drill[p].home[0] = AT(home, B_POS, int); g_drill[p].home[1] = AT(home, B_POS + 4, int); g_drill[p].ahead[0] = a[0]; g_drill[p].ahead[1] = a[1];
    }
    for (int i = 0; i < n; i++) {
        for (int r = 0; r < 5; r++) TURN_AWAY(w, depot[i], rankGood(r), soldiersGoToSea(pl, depot[i]) ? 0 : depot[i] == home ? r == 4 && ahead : depot[i] == ahead ? r < 4 : 1);
        if (AT(AT(depot[i], B_TYPE, u8*), TYPE_ID, u32) == 0xF6E26CB3u) for (int r = 0; r < 5; r++) AT(depot[i], DEPOT_RESERVE + 4 * r, int) = far_[i] < INLAND && r == 4 ? 3 : 0;
    }
    // no large fort to train in: the nearest smaller one grows
    int large = 0, building = 0; u8* small = NULL; least = 999;
    EACH_FORT(b, pl) {
        if (AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8)) continue;
        building |= AT(*b, B_UPGRADING, u8) != 0; if (!finished(*b) || AT(*b, B_ENEMY_DIST, int) < GENE(pl, DRILL_FROM)) continue;
        int d = away(g_drill[p].home[0], g_drill[p].home[1], &AT(*b, B_POS, int)); if (d > 40) continue;
        if (limitOf(*b) >= 6) large++; else if (d - 4 * limitOf(*b) < least && !AT(*b, B_UPGRADING, u8) && CAN_UPGRADE(*b)) { least = d - 4 * limitOf(*b); small = *b; }
    }
    if (small && !building && large < campCount(pl) && (has(pl, "Mint", 1) || goods(pl, GOOD_COIN)) && goods(pl, G_BOARDS) >= 12 && goods(pl, G_STONE) >= 8 && (t > g_drill[p].upgraded + 60.0f || !g_drill[p].upgraded)) {
        g_drill[p].upgraded = t; char s[100]; wsprintfA(s, "a fort to train in: %d,%d with %d places grows", AT(small, B_POS, int), AT(small, B_POS + 4, int), limitOf(small)); UPGRADE(small); say(pl, s, NULL);
    }
}
// Why generals stay in a warehouse: once a minute the forts that miss soldiers, those of them with a way to the warehouse, and
// whether the exit of the warehouse is taken (one person at a time).
#define NODE(b) (((u8* (THISCALL*)(u8*))0x005FE240)((b) + 0x2D0))
static int g_asked[8][8];                                   // supplierHook since the last "waiting:" line: asked, none has any, empty fort, no general free, general, exit busy, camp, not at the border
static struct { u32 good; int looked, busy, served, nobody; } g_flow[8][40]; static struct { u32 depot; int looked, busy, x, y; } g_exit[8][24];
static void sayRequests(u8* pl, int p) {                    // what is asked for and not sent yet, and what left the warehouses in the last minute
    u8* m = g_requests[p]; if (!m || now() < g_requestsAt[p] || now() > g_requestsAt[p] + 5.0f) { memset(g_flow[p], 0, sizeof(g_flow[p])); memset(g_exit[p], 0, sizeof(g_exit[p])); return; }
    static char q[700]; int n = 0, all = 0; u8 **a = AT(m, 0xC, u8**), **e = AT(m, 0x10, u8**); static struct { u32 good; int n; } h[60]; int hs = 0;
    for (u8** x = a; x && x < e; x++) { u32 g = AT(*x, 0x18, u32); int i = 0; while (i < hs && h[i].good != g) i++; if (i == hs) { if (hs == 60) continue; h[hs].good = g; h[hs++].n = 0; } h[i].n++; all++; }
    n = wsprintfA(q, "asked for and not sent: %d:", all);
    for (int k = 0; k < 9; k++) { int b = -1; for (int i = 0; i < hs; i++) if (h[i].n > 0 && (b < 0 || h[i].n > h[b].n)) b = i; if (b < 0) break; n += wsprintfA(q + n, " %x=%d", h[b].good, h[b].n); h[b].n = -h[b].n; }
    say(pl, q, NULL); n = wsprintfA(q, "sent (looked at/exit busy/nobody has it):");
    for (int k = 0; k < 11; k++) { int b = -1; for (int i = 0; i < 40; i++) if (g_flow[p][i].looked > 0 && (b < 0 || g_flow[p][i].served > g_flow[p][b].served)) b = i; if (b < 0) break;
        n += wsprintfA(q + n, " %x=%d(%d/%d/%d)", g_flow[p][b].good, g_flow[p][b].served, g_flow[p][b].looked, g_flow[p][b].busy, g_flow[p][b].nobody); g_flow[p][b].looked = 0; }
    say(pl, q, NULL); n = wsprintfA(q, "exits (busy/looked at):"); for (int i = 0; i < 24 && g_exit[p][i].depot; i++) n += wsprintfA(q + n, " %d,%d=%d/%d", g_exit[p][i].x, g_exit[p][i].y, g_exit[p][i].busy, g_exit[p][i].looked);
    say(pl, q, NULL); memset(g_flow[p], 0, sizeof(g_flow[p])); memset(g_exit[p], 0, sizeof(g_exit[p]));
}
static void noteRequest(int p, u8* m, u32 good, u8* b) {
    g_requests[p] = m; g_requestsAt[p] = now(); int i = 0; while (i < 39 && g_flow[p][i].good && g_flow[p][i].good != good) i++;
    int busy = b && AT(b, 0x2F8, int); g_flow[p][i].good = good; g_flow[p][i].looked++; g_flow[p][i].busy += busy != 0; g_flow[p][i].served += b && !busy; g_flow[p][i].nobody += !b;
    if (b) { for (i = 0; i < 23 && g_exit[p][i].depot && g_exit[p][i].depot != (u32)b; i++); g_exit[p][i].depot = (u32)b; g_exit[p][i].x = AT(b, B_POS, int); g_exit[p][i].y = AT(b, B_POS + 4, int); g_exit[p][i].looked++; g_exit[p][i].busy += busy != 0; }
}
#define BELONG(b) ((int)(AT(b, B_SOLDIERS_END, u32) - AT(b, B_SOLDIERS_BEGIN, u32)) >> 2)     // inside and out on an attack
static void sayWaiting(u8* pl) {
    static float next[8]; int p = AT(pl, PLAYER_INDEX, int) & 7; float t = now(); u8* w = AT(GAME(), GAME_WORLD, u8*);
    if (next[p] > t && next[p] < t + 61.0f) return;
    next[p] = t + 60.0f;
    { int* q = g_asked[p]; char s[200]; wsprintfA(s, "soldier requests: %d looked at, %d nobody anywhere, %d empty forts, %d no general free, %d get a general, %d wait for the exit, %d for camps", q[0], q[1], q[2], q[3], q[4], q[5], q[6]); if (q[0] && FLOW_LOG) { say(pl, s, NULL); sayRequests(pl, p); } memset(q, 0, sizeof(g_asked[p])); }
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++) {
        if (AT(*b, B_PLAYER, u8*) != pl || !AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8) || !finished(*b)) continue;
        int in = 0, miss = 0, way = 0, forts = 0, coming = 0; for (int r = 0; r < 5; r++) in += ((int (THISCALL*)(u8*, const u32*))0x004621E0)(*b + B_DEPOT_STOCK, &(u32){ rankGood(r) });
        if (in < 5) continue;
        EACH_FORT(o, pl) if (finished(*o) && !AT(AT(*o, B_TYPE, u8*), TYPE_IS_DEPOT, u8)) {
            int c = (int)(AT(*o, 0x35C, u32) - AT(*o, 0x358, u32)) >> 2, m = garrisonOf(*o, 0) - c - BELONG(*o);
            coming += c; if (m > 0 || c) { u8 *x = NODE(*b), *y = NODE(*o); forts++; miss += m > 0 ? m : 0; way += x && y && AT(x, 0x68, u32) == AT(y, 0x68, u32) && AT(x, 0x6C, u32) == AT(y, 0x6C, u32); } }
        char s[200]; wsprintfA(s, "waiting: %d soldiers in %d,%d, exit %x, %d forts want: %d on the way or asked for, %d not asked, a way to %d", in, AT(*b, B_POS, int), AT(*b, B_POS + 4, int), AT(*b, 0x2F8, u32), forts, coming, miss, way); say(pl, s, NULL);
    }
}
static void drillCamp(u8* pl, u8* b) {                      // all of them generals: the camp is emptied, then filled again
    int p = AT(pl, PLAYER_INDEX, int) & 7, k = -1, free_ = -1, in = 0, low = 0, x = AT(b, B_POS, int), y = AT(b, B_POS + 4, int), coming = (int)(AT(b, 0x35C, u32) - AT(b, 0x358, u32)) >> 2; float t = now();
    for (int r = 0; r < 5; r++) { int c = RANK_COUNT(b, r); in += c; if (r < 4) low += c; }
    for (int i = 0; i < 8; i++) if (g_drill[p].out[i].since > 0.0f) { if (g_drill[p].out[i].x == x && g_drill[p].out[i].y == y) k = i; else if (t > g_drill[p].out[i].since + 90.0f) { g_drill[p].out[i].since = 0.0f; free_ = i; } } else free_ = i;
    if (k >= 0) { if (in && t < g_drill[p].out[k].since + 80.0f) { AT(b, B_MOVE_OUT, u8) = 1; return; } g_drill[p].out[k].since = 0.0f; }
    else if (in && !low && !coming && free_ >= 0 && (!GENE(pl, CALM) || (int)(AT(b, B_SOLDIERS_END, u32) - AT(b, B_SOLDIERS_BEGIN, u32)) >> 2 <= in)) {      // CALM: not while privates are on their way to it
        g_drill[p].out[free_].x = x; g_drill[p].out[free_].y = y; g_drill[p].out[free_].since = t; AT(b, B_MOVE_OUT, u8) = 1;
        char s[80]; wsprintfA(s, "camp %d,%d: %d generals leave for the border", x, y, in); say(pl, s, NULL); return;
    }
    AT(b, B_MOVE_OUT, u8) = 0; SET_COINS(b, 1);
}
static void THISCALL soldiersHook(u8* m, u8* depot, int on) {       // the original decides which warehouses take soldiers: not for an AI that drills
    u8* pl = AT(depot, B_PLAYER, u8*); if (!pl || PLAIN(pl) || !GENE(pl, DRILL) || !aiOf(pl)) ((void (THISCALL*)(u8*, u8*, int))0x006010E0)(m, depot, on);
}
static struct { u32 world; float until; int x, y; } g_focus[8];
// EMPTY (0: off, every fort at the border has to be full; one border fort in six stood empty because of this rule): the game empties the forts from INLAND fields to the enemy on. A small army of twelve generals stood one by one in
// fourteen forts, and from a fort with one soldier nobody can attack. So while there are fewer than two soldiers for each fort
// nearer than that, those more than EMPTY fields away are emptied too, the farthest first, but none near the next target.
static void emptyMore(u8* pl) {
    int have = 0, forts = 0, least = GENE(pl, EMPTY), p = AT(pl, PLAYER_INDEX, int) & 7; if (!least) return;
    for (int r = 0; r < 5; r++) have += soldiersInStock(pl, r);
    EACH_FORT(b, pl) if (finished(*b) && !AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8)) { for (int r = 0; r < 5; r++) have += RANK_COUNT(*b, r); if (AT(*b, B_ENEMY_DIST, int) < INLAND) forts++; }
    for (int d = INLAND - 1; d >= least && have < 2 * forts; d--) { EACH_FORT(b, pl) {
        if (AT(*b, B_ENEMY_DIST, int) != d || have >= 2 * forts || !finished(*b) || AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8)) continue;
        if (g_focus[p].world == AT(GAME(), GAME_WORLD, u32) && now() < g_focus[p].until && away(g_focus[p].x, g_focus[p].y, &AT(*b, B_POS, int)) <= GENE(pl, FOCUS)) continue;
        AT(*b, B_MOVE_OUT, u8) = 1; forts--;
    } }
}
static void THISCALL campsHook(u8* m) {
    u8* pl = AT(AT(m, MOD_AI, u8*), AI_PLAYER, u8*);
    ((void (THISCALL*)(u8*))0x0060FE60)(m);                 // the original decides about all buildings first
    if (PLAIN(pl)) return;
    emptyMore(pl);
    if (GENE(pl, DRILL)) {
        drillDepots(pl); sayWaiting(pl); int gold = goods(pl, GOOD_COIN) || has(pl, "Mint", 1); g_drill[AT(pl, PLAYER_INDEX, int) & 7].gold = gold;
        EACH_FORT(b, pl) if (finished(*b) && !AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8)) {
            if (AT(*b, B_ENEMY_DIST, int) >= GENE(pl, DRILL_REAR)) AT(*b, B_MOVE_OUT, u8) = 1;
            int camp = gold && suits(*b) && isAmongLargest(pl, *b); if (camp) drillCamp(pl, *b); else if (!givesUp(*b)) SET_COINS(*b, 0);
        }
        int from = GENE(pl, COINS_OUT), left = from ? (coins(pl) - from) / 2 : 0;
        for (u8** b = AT(w_, WORLD_MIL_BEGIN, u8**); left > 0 && b != AT(w_, WORLD_MIL_END, u8**); b++)
            if (AT(*b, B_PLAYER, u8*) == pl && finished(*b) && !AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8) && !isCamp(*b) && !givesUp(*b) && RANK_COUNT(*b, 0) + RANK_COUNT(*b, 1) + RANK_COUNT(*b, 2) + RANK_COUNT(*b, 3)) { SET_COINS(*b, 1); left--; }
        return;
    }
    if (!goods(pl, GOOD_COIN) && (!has(pl, "Mint", 1) || (GENE(pl, EMPTY) && !goods(pl, G_GOLD) && !has(pl, "Gold Mine", 0)))) return;   // without gold twenty privates waited far behind the border   // full of recruits before the first coin arrives
    EACH_FORT(b, pl) if (suits(*b) && isAmongLargest(pl, *b)) { AT(*b, B_MOVE_OUT, u8) = 0; SET_COINS(*b, 1); }
    // A large country has one private in each of eighty forts and nobody left for the camps, while the coins pile up. With more
    // than COINS_OUT of them (0: off) they go to the privates in their forts, one fort for two coins.
    int from = GENE(pl, COINS_OUT), left = from ? (coins(pl) - from) / 2 : 0;        // also those that lie in full camps
    for (u8** b = AT(w_, WORLD_MIL_BEGIN, u8**); left > 0 && b != AT(w_, WORLD_MIL_END, u8**); b++)
        if (AT(*b, B_PLAYER, u8*) == pl && finished(*b) && !AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8) && !isCamp(*b) && !givesUp(*b) && RANK_COUNT(*b, 0) + RANK_COUNT(*b, 1) + RANK_COUNT(*b, 2) + RANK_COUNT(*b, 3)) { SET_COINS(*b, 1); left--; }
}
// How many soldiers a camp should have now: room for the next recruits, so generals leave. Only "limit minus generals" stopped for
// good with three generals in a tower for six, while eighty privates waited in the warehouses. So once nobody is left to train the
// generals go one by one, and the last one goes when the first recruit is there.
static int campSize(u8* b) {
    int generals = RANK_COUNT(b, 4), inside = generals, coming = (int)(AT(b, 0x35C, u32) - AT(b, 0x358, u32)) >> 2, most = limitOf(b), n = most - generals, waiting = 0;
    for (int r = 0; r < 4; r++) { inside += RANK_COUNT(b, r); waiting += soldiersInStock(AT(b, B_PLAYER, u8*), r); }
    // CALM: when the last private had left the warehouse, the camp wanted only those inside, and all who were on their way turned back
    if (GENE(AT(b, B_PLAYER, u8*), CALM) && GENE(AT(b, B_PLAYER, u8*), DRILL) && !waiting) { int own = (int)(AT(b, B_SOLDIERS_END, u32) - AT(b, B_SOLDIERS_BEGIN, u32)) >> 2; if (own > most) own = most; return own > inside + coming ? own : inside + coming; }
    if (GENE(AT(b, B_PLAYER, u8*), DRILL)) return waiting ? most : inside + coming;       // drillCamp empties it
    if (inside > generals || !generals) return n < 1 ? 1 : n;
    if (coming) return inside + coming;
    if (inside > 1) return inside - 1;
    return waiting ? most : 1;
}
static int __stdcall sizeHook(u8* b) { return isCamp(b) ? campSize(b) : ((int (__stdcall*)(u8*))0x005F51F0)(b); }
// With one or two generals in each of forty towers no attack gets through: only what stands next to the target may attack. So the
// forts around the target (FOCUS fields, 0: off) fill up, and the others at the border keep two, or one where the enemy is far.
// A border with a stronger neighbour (DEFEND tenths of the own strength, 0: off) keeps full garrisons, and not everybody attacks.
static int power(u8* pl) {                                  // the strength, counted every ten seconds
    static struct { u32 world; float when; int n; } seen[8]; int p = AT(pl, PLAYER_INDEX, int) & 7; float t = now();
    if (seen[p].world != AT(GAME(), GAME_WORLD, u32) || t >= seen[p].when + 10.0f || seen[p].when > t) { seen[p].world = AT(GAME(), GAME_WORLD, u32); seen[p].when = t; seen[p].n = strength(pl); }
    return seen[p].n;
}
static u8 g_danger[8];                                      // in danger: a little less is enough to stay so, or it changes every minute
static int threatened(u8* b) {
    u8* pl = AT(b, B_PLAYER, u8*); u8* w = AT(GAME(), GAME_WORLD, u8*); int reach = GENE(pl, DEFEND_NEAR);
    if (!GENE(pl, DEFEND) || AT(b, B_ENEMY_DIST, int) > reach) return 0;
    for (u8** e = AT(w, WORLD_MIL_BEGIN, u8**); e != AT(w, WORLD_MIL_END, u8**); e++) {
        u8* other = AT(*e, B_PLAYER, u8*); if (other == pl || away(AT(b, B_POS, int), AT(b, B_POS + 4, int), &AT(*e, B_POS, int)) > reach) continue;
        if (IS_ENEMY(pl, other) && power(other) * 10 > power(pl) * (GENE(pl, DEFEND) - 3 * g_danger[AT(pl, PLAYER_INDEX, int) & 7])) return 1;
    }
    return 0;
}
// Enemy catapults shoot a fort empty, one soldier after the other, and an attack on them at once is what the enemy waits for. So a
// fort in their reach (CATAPULT_REACH fields, 0: off) with nothing that matters around it, no other fort, warehouse, mine or
// workshop of the coins and weapons, keeps only its weakest soldier. The others train or wait, and the place is attacked later,
// when the own army is strong enough.
static int hostile(u8* pl, u8* enemy) { return enemy != pl && (((int (THISCALL*)(u8*))0x004549F0)(enemy) & 0xFF) && (((int (THISCALL*)(u8*, u8*))0x00454A00)(pl, enemy) & 0xFF); }
static struct { u32 world; float next, until; int n, at[24][2], x, y, who; } g_shots[8];
static int underFire(u8* b) {
    u8* pl = AT(b, B_PLAYER, u8*); int p = AT(pl, PLAYER_INDEX, int) & 7, reach = GENE(pl, CATAPULT_REACH); float t = now(); u32 world = AT(GAME(), GAME_WORLD, u32); u8* w = AT(GAME(), GAME_WORLD, u8*);
    if (!reach) return 0;
    if (g_shots[p].world != world || t >= g_shots[p].next || g_shots[p].next > t + 30.0f) {
        if (g_shots[p].world != world || g_shots[p].next > t + 30.0f) memset(&g_shots[p], 0, sizeof(g_shots[p]));
        g_shots[p].world = world; g_shots[p].next = t + 10.0f; g_shots[p].n = 0;
        for (u8** c = AT(w, WORLD_BUILDINGS_BEGIN, u8**); c != AT(w, WORLD_BUILDINGS_END, u8**) && g_shots[p].n < 24; c++)
            if (typeOf(*c) == T_CATAPULT && finished(*c) && hostile(pl, AT(*c, B_PLAYER, u8*))) { int i = g_shots[p].n++; g_shots[p].at[i][0] = AT(*c, B_POS, int); g_shots[p].at[i][1] = AT(*c, B_POS + 4, int); }
    }
    for (int i = 0; i < g_shots[p].n; i++) if (away(AT(b, B_POS, int), AT(b, B_POS + 4, int), g_shots[p].at[i]) <= reach) {
        if (g_shots[p].until < t) { char s[80]; wsprintfA(s, "a catapult at %d,%d reaches the fort at %d,%d", g_shots[p].at[i][0], g_shots[p].at[i][1], AT(b, B_POS, int), AT(b, B_POS + 4, int)); say(pl, s, NULL); }
        g_shots[p].x = g_shots[p].at[i][0]; g_shots[p].y = g_shots[p].at[i][1]; g_shots[p].until = t + 2400.0f;     // remembered for later
        return 1;
    }
    return 0;
}
static int matters(u8* b) {
    u8* pl = AT(b, B_PLAYER, u8*); u8* w = AT(GAME(), GAME_WORLD, u8*);
    for (u8** c = AT(w, WORLD_BUILDINGS_BEGIN, u8**); c != AT(w, WORLD_BUILDINGS_END, u8**); c++) {
        if (*c == b || AT(*c, B_PLAYER, u8*) != pl || !finished(*c) || away(AT(*c, B_POS, int), AT(*c, B_POS + 4, int), &AT(b, B_POS, int)) > 8) continue;
        u8* type = AT(*c, B_TYPE, u8*); int k = kindOfType(type);
        if (AT(type, TYPE_IS_DEPOT, u8) || k >= K_BARRACKS || k == K_COAL || k == K_GOLD || k == K_IRON || k == K_SMELTER || k == K_MINT || k == K_SMITH) return 1;
    }
    EACH_FORT(c, pl) if (*c != b && finished(*c) && away(AT(*c, B_POS, int), AT(*c, B_POS + 4, int), &AT(b, B_POS, int)) <= 8) return 1;
    return 0;
}
// Catapults that reach a fort with something that matters around it: no more giving way, or the enemy moves them on for ever. The
// player who owns them is attacked there at once, also when he is stronger. Returns his number, -1: nobody.
static struct { u32 world; float next; int who, x, y; } g_defend[8];
static int mustDefend(u8* pl) {
    int p = AT(pl, PLAYER_INDEX, int) & 7; float t = now(); u32 world = AT(GAME(), GAME_WORLD, u32); u8* w = AT(GAME(), GAME_WORLD, u8*);
    if (g_defend[p].world == world && t < g_defend[p].next && g_defend[p].next < t + 30.0f) return g_defend[p].who;
    int was = g_defend[p].world == world ? g_defend[p].who : -1, best = 1000;
    g_defend[p].world = world; g_defend[p].next = t + 10.0f; g_defend[p].who = -1;
    EACH_FORT(b, pl) if (finished(*b) && underFire(*b) && matters(*b))
        for (u8** c = AT(w, WORLD_BUILDINGS_BEGIN, u8**); c != AT(w, WORLD_BUILDINGS_END, u8**); c++) {
            if (typeOf(*c) != T_CATAPULT || !finished(*c) || !hostile(pl, AT(*c, B_PLAYER, u8*))) continue;
            int d = away(AT(*c, B_POS, int), AT(*c, B_POS + 4, int), &AT(*b, B_POS, int)); if (d >= best || d > GENE(pl, CATAPULT_REACH)) continue;
            best = d; g_defend[p].who = AT(AT(*c, B_PLAYER, u8*), PLAYER_INDEX, int) & 7; g_defend[p].x = AT(*c, B_POS, int); g_defend[p].y = AT(*c, B_POS + 4, int);
        }
    if (g_defend[p].who >= 0 && was < 0) { char s[90]; wsprintfA(s, "defends itself: catapults of P%d at %d,%d reach what matters", g_defend[p].who, g_defend[p].x, g_defend[p].y); say(pl, s, NULL); }
    return g_defend[p].who;
}
static int givesUp(u8* b) { return b && !PLAIN(AT(b, B_PLAYER, u8*)) && aiOf(AT(b, B_PLAYER, u8*)) && !AT(AT(b, B_TYPE, u8*), TYPE_IS_DEPOT, u8) && finished(b) && underFire(b) && !matters(b); }
// SPARE (0: off): the borders where no attack is prepared got one or two generals, while fifty more sat in the warehouses. So many
// more go into each of those forts as there are left over. Counted from all generals, not from those in stock: no coming and going.
static int spareGenerals(u8* pl) {
    static struct { u32 world; float next; int each; } had[8]; int p = AT(pl, PLAYER_INDEX, int) & 7, left = generalsOf(pl), n = 0; float t = now(); u32 world = AT(GAME(), GAME_WORLD, u32);
    if (!GENE(pl, SPARE)) return 0;
    if (had[p].world == world && t < had[p].next && had[p].next < t + 30.0f) return had[p].each;
    EACH_FORT(b, pl) {
        if (!finished(*b) || AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8) || AT(*b, B_ENEMY_DIST, int) >= 24) continue;
        if (away(g_focus[p].x, g_focus[p].y, &AT(*b, B_POS, int)) <= GENE(pl, FOCUS)) { left -= limitOf(*b); continue; }
        left -= AT(*b, B_ENEMY_DIST, int) < 12 ? 2 : 1; n += AT(*b, B_ENEMY_DIST, int) < 12 ? 2 : 1;
    }
    had[p].world = world; had[p].next = t + 20.0f; had[p].each = left > 0 && n ? left / n : 0; return had[p].each;
}
static int focused(u8* b, int n) {
    if (threatened(b)) { int most = limitOf(b); return most > n ? most : n; }
    u8* pl = AT(b, B_PLAYER, u8*); int p = AT(pl, PLAYER_INDEX, int) & 7, enemy = AT(b, B_ENEMY_DIST, int); float t = now();
    if (!GENE(pl, FOCUS) || g_focus[p].world != AT(GAME(), GAME_WORLD, u32) || t > g_focus[p].until || g_focus[p].until > t + 400.0f || AT(AT(b, B_TYPE, u8*), TYPE_IS_DEPOT, u8)) return n;
    if (away(g_focus[p].x, g_focus[p].y, &AT(b, B_POS, int)) <= GENE(pl, FOCUS)) return limitOf(b);
    int most = enemy < 12 ? 2 + 2 * spareGenerals(pl) : enemy < 24 ? 1 + spareGenerals(pl) : 1; return n > most ? most : n;
}
static void focusOn(u8* pl, int x, int y) {                 // the field in the middle of the target
    int p = AT(pl, PLAYER_INDEX, int) & 7; if (!GENE(pl, FOCUS) || generalsOf(pl) < GENE(pl, FOCUS_GENERALS)) return;
    if (g_focus[p].world != AT(GAME(), GAME_WORLD, u32) || g_focus[p].until < now() || away(x, y, (int[2]){ g_focus[p].x, g_focus[p].y }) > 8) { char s[80]; wsprintfA(s, "gathers its generals for %d,%d", x, y); say(pl, s, NULL); }
    g_focus[p].world = AT(GAME(), GAME_WORLD, u32); g_focus[p].x = x; g_focus[p].y = y; g_focus[p].until = now() + 300.0f;
}
// DEAL (0: off): with few soldiers the first forts were full, nine in one of them, while the newest ones at the border stood empty
// and were lost without a fight. While all forts together want more than there are, one stays in each and the others are dealt
// out by how close the enemy is.
static int nearness(u8* b) { int e = AT(b, B_ENEMY_DIST, int); return e < 0 || e >= INLAND ? 0 : e < 10 ? 6 : e < 15 ? 4 : e < 20 ? 2 : 1; }
static int dealt(u8* b, int n) {
    static struct { u32 world; float next; int spare, weight; } had[8]; u8* pl = AT(b, B_PLAYER, u8*); int p = AT(pl, PLAYER_INDEX, int) & 7; float t = now(); u32 world = AT(GAME(), GAME_WORLD, u32);
    if (!GENE(pl, DEAL) || n < 2 || AT(AT(b, B_TYPE, u8*), TYPE_IS_DEPOT, u8)) return n;
    if (had[p].world != world || t >= had[p].next || had[p].next > t + 60.0f) {
        int wants = 0, have = 0, forts = 0, weight = 0; for (int r = 0; r < 5; r++) have += soldiersInStock(pl, r);
        EACH_FORT(f, pl) {
            for (int r = 0; r < 5; r++) have += RANK_COUNT(*f, r);
            if (!finished(*f) || AT(AT(*f, B_TYPE, u8*), TYPE_IS_DEPOT, u8)) continue;
            wants += ((int (__stdcall*)(u8*))0x005F51F0)(*f); forts++; weight += nearness(*f) * limitOf(*f);
        }
        had[p].world = world; had[p].next = t + 30.0f; had[p].weight = weight; had[p].spare = wants > have && weight ? (have > forts ? have - forts : 0) : -1;
    }
    if (had[p].spare < 0) return n;
    int most = 1 + (had[p].spare * nearness(b) * limitOf(b) + had[p].weight / 2) / had[p].weight; return n > most ? most : n;
}
// With DRILL the border does not swallow the privates before they are trained: six of them in each new fort left none for the
// camps. One or two are enough where no strong neighbour threatens. A general who stands there stays, unless they are gathered
// for an attack elsewhere, and while generals wait in the warehouses there is room for two more in each fort.
static int drilled(u8* b, int n) {
    u8* pl = AT(b, B_PLAYER, u8*); int p = AT(pl, PLAYER_INDEX, int) & 7, most = limitOf(b), in = RANK_COUNT(b, 4), few = AT(b, B_ENEMY_DIST, int) < 12 ? 2 : 1;
    if (!GENE(pl, DRILL) || AT(b, B_MOVE_OUT, u8) || g_drill[p].world != AT(GAME(), GAME_WORLD, u32) || !g_drill[p].gold) return n;
    int gather = g_focus[p].world == AT(GAME(), GAME_WORLD, u32) && now() < g_focus[p].until && g_focus[p].until < now() + 400.0f;
    if (gather && away(g_focus[p].x, g_focus[p].y, &AT(b, B_POS, int)) <= GENE(pl, FOCUS)) return n;
    if (threatened(b)) return n;
    if (n > (in > few ? in : few)) n = in > few ? in : few;
    if (!gather && n < in) n = in;
    if (soldiersInStock(pl, 4) > 2 && n < in + 2) n = in + 2;
    return n > most ? most : n;
}
// FILL (0: off): against a human player forty generals waited in a warehouse while eleven forts at his border held thirteen soldiers:
// two or three could go, the odds were bad, and nobody ever attacked. So while more than two generals wait, every fort less than
// FILL fields from an enemy takes as many as it has room for.
static int filled(u8* b, int n) {
    u8* pl = AT(b, B_PLAYER, u8*); int d = AT(b, B_ENEMY_DIST, int), most = limitOf(b);
    if (!GENE(pl, FILL) || d < 0 || d >= GENE(pl, FILL) || AT(b, B_MOVE_OUT, u8) || n >= most) return n;
    if (soldiersInStock(pl, 4) > 2) return most;
    int in = RANK_COUNT(b, 4) + ((int)(AT(b, 0x35C, u32) - AT(b, 0x358, u32)) >> 2);      // who is there or on the way stays: no coming and going
    return n < in ? (in < most ? in : most) : n;
}
// FULL (0: off), as good players do it: every fort near the enemy is always full. "drilled", "focused" and "dealt" had left one or two
// in each to have more elsewhere, and from a fort with one soldier nobody can attack. Now all soldiers but one load for the camps
// belong to the border. While there are fewer than places, each fort gets one, and then those nearest to the enemy are filled first.
static int g_fullOf[8][6];                                  // for the log: soldiers there, given out, forts in the list, room, privates for the camps, asked but not in the list
// AWAY: soldiers out on an attack still belong to their fort, and the game asks for nobody in their place. They were not counted among
// the soldiers to share out, so the forts that attacked kept the wishes of all, and the generals for the others stayed in the warehouse.
static int full(u8* b, int n) {
    static struct { u32 world; float next; int have, n; struct { u32 id; int key, most, want, own; } f[128]; } h[8];
    u8* pl = AT(b, B_PLAYER, u8*); int p = AT(pl, PLAYER_INDEX, int) & 7; float t = now(); u32 world = AT(GAME(), GAME_WORLD, u32);
    if (h[p].world != world || t >= h[p].next || h[p].next > t + 11.0f) {
        int have = 0, low = 0, camps = 0; int old = h[p].world == world ? h[p].have : 0; h[p].world = world; h[p].next = t + 10.0f; h[p].n = 0;
        for (int r_ = 0; r_ < 5; r_++) { int k = soldiersInStock(pl, r_); have += k; if (r_ < 4) low += k; }
        EACH_FORT(f, pl) {
            if (!finished(*f) || AT(AT(*f, B_TYPE, u8*), TYPE_IS_DEPOT, u8)) continue;
            int in = 0; for (int r_ = 0; r_ < 5; r_++) in += RANK_COUNT(*f, r_); int own = GENE(pl, AWAY) && BELONG(*f) > in ? BELONG(*f) : in;
            if (isCamp(*f)) { camps += limitOf(*f); continue; }
            if (isIsland(pl, *f)) continue;                 // nobody can get there: it keeps whom it has, the game's own number counts
            have += own; if (AT(*f, B_ENEMY_DIST, int) >= INLAND || AT(*f, B_MOVE_OUT, u8) || givesUp(*f) || h[p].n == 128) continue;
            int key = AT(*f, B_ENEMY_DIST, int) * 4 - in, i = h[p].n++;
            for (; i > 0 && h[p].f[i - 1].key > key; i--) h[p].f[i] = h[p].f[i - 1];
            h[p].f[i].id = AT(*f, B_ID_LO, u32); h[p].f[i].key = key; h[p].f[i].most = limitOf(*f); h[p].f[i].want = 1; h[p].f[i].own = own;
        }
        if (low > camps) low = camps;
        if (low > have / 3) low = have / 3;
        have -= g_drill[p].world == world && g_drill[p].gold ? low : 0;
        old -= 1 + old / 10; if (have < old) have = old;                  // those on the way are neither here nor there
        h[p].have = have; g_fullOf[p][0] = have; g_fullOf[p][2] = h[p].n; g_fullOf[p][3] = 0; g_fullOf[p][4] = low; for (int i = 0; i < h[p].n; i++) g_fullOf[p][3] += h[p].f[i].most;
        // who belongs to a fort already stays there, so only the rest can be given to the others
        if (GENE(pl, AWAY)) for (int i = 0; i < h[p].n; i++) if (h[p].f[i].own > 1) { h[p].f[i].want = h[p].f[i].own < h[p].f[i].most ? h[p].f[i].own : h[p].f[i].most; have -= h[p].f[i].want - 1; }
        have -= h[p].n;
        for (int i = h[p].n - 1; i >= 0 && have < 0 && GENE(pl, AWAY); i--) { int k = h[p].f[i].want - 1; if (k > -have) k = -have; h[p].f[i].want -= k; have += k; }      // an empty fort comes first: the farthest from the enemy gives
        for (int i = 0; i < h[p].n && have > 0; i++) { int k = h[p].f[i].most - h[p].f[i].want; if (k > have) k = have; h[p].f[i].want += k; have -= k; }
    }
    for (int i = 0; i < h[p].n; i++) if (h[p].f[i].id == AT(b, B_ID_LO, u32)) return h[p].f[i].want;
    g_fullOf[p][5]++;
    if (isIsland(pl, b)) { int in = 0; for (int r_ = 0; r_ < 5; r_++) in += RANK_COUNT(b, r_); return in ? in : 1; }      // ninety requests that nobody could meet held up all others
    return n;
}
int g_fullOf_(int p, int i) { return g_fullOf[p][i]; }
// CALM: a full fort lets a private go for a general who waits in some warehouse, but the next man comes from the nearest one, and that
// has only privates: he was sent back before he arrived, and so on for hours. If no general came, not again for five minutes.
static int swaps(u8* b, int real) {
    static struct { u32 world, id; int generals; float at; } had[512]; u32 world = AT(GAME(), GAME_WORLD, u32), id = AT(b, B_ID_LO, u32); int i = id & 511, in = RANK_COUNT(b, 4); float t = now();
    if (!GENE(AT(b, B_PLAYER, u8*), CALM)) return 1;
    if (had[i].world == world && had[i].id == id && had[i].at <= t && t - had[i].at < 300.0f && in <= had[i].generals) return t - had[i].at < 4.0f;
    if (real) { had[i].world = world; had[i].id = id; had[i].generals = in; had[i].at = t; }
    return 1;
}
static int garrisonOf(u8* b, int real) {                    // how many soldiers a building should have now; real 0: only asked for the log
    if (givesUp(b)) return 1;
    if (isCamp(b)) return campSize(b);
    int n = ((int (__stdcall*)(u8*))0x005F51F0)(b);
    int fills = !PLAIN(AT(b, B_PLAYER, u8*)) && aiOf(AT(b, B_PLAYER, u8*)) && GENE(AT(b, B_PLAYER, u8*), FULL) && !AT(b, B_MOVE_OUT, u8) && !AT(AT(b, B_TYPE, u8*), TYPE_IS_DEPOT, u8);
    if (fills && AT(b, B_ENEMY_DIST, int) < INLAND) n = full(b, n);
    else if (!PLAIN(AT(b, B_PLAYER, u8*)) && aiOf(AT(b, B_PLAYER, u8*))) n = dealt(b, n);
    if (!fills && !PLAIN(AT(b, B_PLAYER, u8*)) && aiOf(AT(b, B_PLAYER, u8*)) && AT(b, B_ENEMY_DIST, int) < INLAND) n = filled(b, drilled(b, focused(b, n)));
    // At the border: while a general waits in a warehouse, a full garrison lets its weakest soldier go and gets the general.
    if (PLAIN(AT(b, B_PLAYER, u8*)) || !C.camps || n < 2 || AT(b, B_ENEMY_DIST, int) >= INLAND || !aiOf(AT(b, B_PLAYER, u8*)) || AT(AT(b, B_PLAYER, u8*), PLAYER_STRONG_FIRST, int) != 1) return n;
    if ((int)(AT(b, B_SOLDIERS_END, u32) - AT(b, B_SOLDIERS_BEGIN, u32)) >> 2 != n || !(RANK_COUNT(b, 0) + RANK_COUNT(b, 1) + RANK_COUNT(b, 2))) return n;
    u32* general = ((u32* (THISCALL*)(u8*, int))0x0043D300)(((u8* (*)(void))0x00435C70)() + 0xAC, 4);
    return goods(AT(b, B_PLAYER, u8*), *general) > 0 && swaps(b, real) ? n - 1 : n;
}
static int __stdcall garrisonHook(u8* b) { return garrisonOf(b, 1); }
int __stdcall campLeaves(u8* b) { return isCamp(b) || givesUp(b); }       // 1: the best soldier goes, else as the game's setting says
__asm__(".globl _leaveStub\n_leaveStub:\n pushl %esi\n call _campLeaves@4\n testl %eax,%eax\n jnz 1f\n movl 8(%esi),%ecx\n cmpl $1,0x15C(%ecx)\n ret\n1:\n ret\n");
extern void leaveStub(void);

// BEST_DEPOT (0: off): the game sends every soldier from the nearest warehouse that has any, one at a time. The forts at the border
// got privates from there for hours, sent them back for a general who was waiting in another warehouse, and got the next private,
// while forty generals never left. Now a fort gets its soldier from the nearest warehouse with a general, a camp from one with lower ranks.
// DOOR (0: off): the game looks at four requests for people every half second, and most of them find the door of their warehouse
// busy, because goods leave through it as well. Levellers waited minutes for their next turn with six of them idle inside. Now the
// requests whose warehouse is just sending somebody are passed over, so the four looks go to those that can be met. 2: workers first, 3: levellers first of all.
static struct { u32 key, depot; float at; } g_door[1024]; static u32 g_doorWorld, g_looking; static struct { float at; int n; u32 id[96]; u8 busy[96]; } g_doors;
static u32 requestKey(u8* q) { u32 k = AT(q, 0x18, u32);      // no address in it: in a network game every computer must decide the same
    k = k * 31 + AT(q, REQUEST_FOR_LO, u32); k = k * 31 + AT(q, 0x50, u32); k = k * 31 + AT(q, 0x70, u32); return k ? k : 1; }
static u8* doorSeen(u8* b) {                                // which warehouse the request just looked at would be met from
    if (g_looking) { int i = g_looking & 1023; g_door[i].key = g_looking; g_door[i].depot = b ? AT(b, B_ID_LO, u32) : 0; g_door[i].at = now(); g_looking = 0; }
    return b;
}
static int doorOf(u8* q) {                                  // 1: its warehouse is sending somebody, 0: free, -1: not known
    u32 k = requestKey(q); int i = k & 1023; float t = now(), age = t - g_door[i].at;
    if (g_door[i].key != k || age < 0.0f || age > 20.0f) return -1;
    if (!g_door[i].depot) return -1;
    if (g_doors.at != t) {
        u8* w = AT(GAME(), GAME_WORLD, u8*); g_doors.at = t; g_doors.n = 0;
        for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**) && g_doors.n < 96; b++)
            if (AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8)) { g_doors.id[g_doors.n] = AT(*b, B_ID_LO, u32); g_doors.busy[g_doors.n++] = AT(*b, 0x2F8, int) != 0; }
    }
    for (int j = 0; j < g_doors.n; j++) if (g_doors.id[j] == g_door[i].depot) return g_doors.busy[j];
    return -1;
}
static u8* THISCALL supplierHook(u8* m, u8* pl, u32 good, u8* pos, u8* fort) {
    u8* b = ((u8* (THISCALL*)(u8*, u8*, u32, u8*, u8*))0x005E8310)(m, pl, good, pos, fort), *best = NULL; doorSeen(b); int least = 1 << 30, camp;
    if (FLOW_LOG) noteRequest(AT(pl, PLAYER_INDEX, int) & 7, m, good, b);
    int* q = g_asked[AT(pl, PLAYER_INDEX, int) & 7]; if (good == 0x15E86843u && fort) { q[0]++; q[1] += !b; q[5] += b && AT(b, 0x2F8, int); }
    if (!b || !fort || good != 0x15E86843u || !C.camps || PLAIN(pl) || !GENE(pl, BEST_DEPOT) || !aiOf(pl) || AT(fort, B_PLAYER, u8*) != pl || givesUp(fort)) return b;
    camp = isCamp(fort); if (!camp) { int in = 0; for (int r = 0; r < 5; r++) in += RANK_COUNT(fort, r); if (!in) { q[2]++; return b; } } else q[6]++;      // an empty one takes whoever is near
    u8 *w = AT(GAME(), GAME_WORLD, u8*), *to = NODE(fort); if (!to) return b;
    for (u8** d = AT(w, WORLD_BUILDINGS_BEGIN, u8**); d != AT(w, WORLD_BUILDINGS_END, u8**); d++) {
        if (AT(*d, B_PLAYER, u8*) != pl || !AT(AT(*d, B_TYPE, u8*), TYPE_IS_DEPOT, u8) || !finished(*d)) continue;
        int n = 0; for (int r = camp ? 0 : 4; r < (camp ? 4 : 5); r++) { int k = ((int (THISCALL*)(u8*, const u32*))0x004621E0)(*d + B_DEPOT_STOCK, &(u32){ rankGood(r) }) - (AT(AT(*d, B_TYPE, u8*), TYPE_ID, u32) == 0xF6E26CB3u ? AT(*d, DEPOT_RESERVE + 4 * r, int) : 0); if (k > 0) n += k; }
        u8* from = NODE(*d); if (n <= 0 || !from || AT(from, 0x68, u32) != AT(to, 0x68, u32) || AT(from, 0x6C, u32) != AT(to, 0x6C, u32)) continue;
        int far_ = away(AT(*d, B_POS, int), AT(*d, B_POS + 4, int), &AT(fort, B_POS, int)); if (far_ < least) { least = far_; best = *d; }
    }
    if (best) { q[4] += !camp; q[5] += !!AT(best, 0x2F8, int) - !!AT(b, 0x2F8, int); } else q[3] += !camp;
    return best ? best : b;
}
// The game keeps one list with all people that somebody asked for: carriers, builders, soldiers, donkeys, of all players together.
// Every half second it looks at four of them, in turn, and passes over those whose warehouse is just sending somebody else out.
// Each busy road asks for a donkey, and nobody has any: after an hour two of three places in the list were taken by such donkeys,
// and builders and carriers left minutes late, for every player. A request for a donkey that no warehouse has is not looked at now.
#define J_DONKEY 0xD4157C5Fu
static int donkeyAt(u8* pl) {
    u8* w = AT(GAME(), GAME_WORLD, u8*);
    for (u8** b = AT(w, WORLD_BUILDINGS_BEGIN, u8**); b != AT(w, WORLD_BUILDINGS_END, u8**); b++)
        if (AT(*b, B_PLAYER, u8*) == pl && AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8) && finished(*b))
            if (((int (THISCALL*)(u8*, const u32*))0x004621E0)(*b + B_DEPOT_STOCK, &(u32){ J_DONKEY }) > 0 || ((int (THISCALL*)(u8*, const u32*))0x004621E0)(*b + B_DEPOT_STOCK, &(u32){ G_DONKEY }) > 0) return 1;
    return 0;
}
static u8* pickOther(u8* m, u8* request) {
    if (AT(request, 0x18, u32) != J_DONKEY) return request;
    u8** a = AT(m, 0xC, u8**); int n = (int)(AT(m, 0x10, u8**) - a), i = AT(m, 0x18, int), known = 0; u8* who[8]; int has_[8];
    for (int k = 0; k < n; k++, i++) {
        if (i >= n) i = 0;
        u8* q = a[i];
        if (AT(q, 0x54, int) < 0 && AT(q, 0x34, int) < 0 && AT(q, 0x74, int) < 0) { AT(m, 0x18, int) = i - 1; return request; }      // out of date: the game looks at it next and throws it away
        if (AT(q, 0x18, u32) == J_DONKEY) {
            if (AT(q, 0x54, int) < 0 && AT(q, 0x34, int) < 0 && !((u8* (THISCALL*)(u8*))0x0046A440)(q + 0x60)) { AT(m, 0x18, int) = i - 1; return request; }      // the road is gone
            u8* pl = ((u8* (THISCALL*)(u8*))0x005F0FF0)(q); int j = 0; while (j < known && who[j] != pl) j++;
            if (j == known) { if (known == 8) return request; who[known] = pl; has_[known++] = donkeyAt(pl); }
            if (!has_[j]) continue;
        }
        AT(m, 0x18, int) = i; return q;
    }
    return request;
}
static int doorGene(u8* q) { u8* pl = ((u8* (THISCALL*)(u8*))0x005F0FF0)(q); return pl && !(aiOf(pl) && PLAIN(pl)) ? GENE(pl, DOOR) : 0; }
static int gone(u8* q) { return AT(q, 0x54, int) < 0 && AT(q, 0x34, int) < 0 && AT(q, 0x74, int) < 0; }
u8* __stdcall pickRequest(u8* m, u8* request) {
    u32 world = AT(GAME(), GAME_WORLD, u32); if (g_doorWorld != world) { memset(g_door, 0, sizeof(g_door)); g_doors.at = -1.0f; g_doorWorld = world; }
    u8* q = request = pickOther(m, request); g_looking = 0; if (gone(q)) return q;
    u8** a = AT(m, 0xC, u8**); int n = (int)(AT(m, 0x10, u8**) - a), i = AT(m, 0x18, int); float t = now();
    if (i < 0 || i >= n || a[i] != q) { g_looking = requestKey(q); return q; }
    for (int first = 1; first >= 0; first--) for (int k = 0; k < n; k++) {      // workers whose warehouse is free at this moment, each at most every three seconds; 3: levellers before all others, since a site cannot begin without
        u8* x = a[k]; u32 job = AT(x, 0x18, u32); if (job == 0x15E86843u || job == J_DONKEY || (first && job != 0x2740000Eu) || gone(x)) continue;
        u32 key = requestKey(x); if (g_door[key & 1023].key != key || t - g_door[key & 1023].at < (first ? 0.4f : 3.0f) || doorOf(x) || doorGene(x) < 2 + first) continue;
        g_looking = key; return x;
    }
    for (int k = 0; k < n; k++, i++) {
        if (i >= n) i = 0;
        u8* x = a[i]; if (gone(x)) break;
        if ((AT(x, 0x18, u32) == J_DONKEY && x != request) || (doorOf(x) == 1 && doorGene(x))) continue;
        AT(m, 0x18, int) = i; g_looking = requestKey(x); return x;
    }
    g_looking = requestKey(q); return q;
}
__asm__(".globl _requestStub\n_requestStub:\n pushl %ecx\n pushl %esi\n pushl %ecx\n call _pickRequest@8\n popl %ecx\n movl %eax,%esi\n movl %eax,4(%esp)\n movl $0x5E8920,%eax\n jmp *%eax\n");
extern void requestStub(void);
// a warehouse sends its best soldier first; a camp gets the worst one
u32 __stdcall dispatchSoldier(u8* part, u8* request) {
    u32 (THISCALL* send)(u8*) = (u32 (THISCALL*)(u8*))0x005ECBE0;
    UniqueId id = { 0, 0, AT(request, REQUEST_FOR_LO, u32), AT(request, REQUEST_FOR_HI, u32) };
    u8* b = (int)id.hi >= 0 ? FIND_BUILDING(AT(GAME(), GAME_WORLD, u8*), &id) : NULL;
    if (!isCamp(b) && !givesUp(b)) return send(part);
    u8* pl = AT(AT(part, 4, u8*), B_PLAYER, u8*); int old = AT(pl, PLAYER_STRONG_FIRST, int);
    AT(pl, PLAYER_STRONG_FIRST, int) = 0;
    u32 r = send(part);
    AT(pl, PLAYER_STRONG_FIRST, int) = old;
    return r;
}
__asm__(".globl _dispatchStub\n_dispatchStub:\n leal -0x18(%esi),%eax\n pushl %eax\n pushl %ecx\n call _dispatchSoldier@8\n ret\n");
extern void dispatchStub(void);

// ---- attack ----
// The game itself works out the odds for each target. This only decides whether to fight now or to train first.
// HOLD tenths of the own strength (0: off): attacking a stronger one only costs the generals who should guard the border.
static int generalsOf(u8* pl);
static int tooStrong(u8* a, u8* pl, u8* enemy) { int hold = GENE(pl, HOLD); return hold && strength(enemy) * 10 > strength(pl) * hold && canTrain(a); }
// GATHER (0: off): two or three soldiers change nothing. The attack waits until so many generals, or half of all, stand near the
// target; after GATHER_TIME seconds it starts with those who are there, if they are at least two thirds of that number.
// Who can go is counted as the game does it: one soldier of each fort stays, all others come from up to 12 fields away, half of
// them from 24. A tower with one general gives nobody, no matter how close it is.
// MATCH (0: off, then GATHER counts): how many are wanted follows from who stands there: tenths of a general for each general of
// the enemy within ten fields of the target, and a little for the lower ranks. Where too few could come, not again for ten minutes.
static struct { u32 world; float since, told; int x, y; } g_gather[8];
static struct { u32 world; int n, at[6][2]; float until[6]; } g_vain[8];
static int inVain(int p, int x, int y) {
    float t = now(); if (g_vain[p].world != AT(GAME(), GAME_WORLD, u32)) return 0;
    for (int i = 0; i < 6; i++) if (g_vain[p].until[i] > t && g_vain[p].until[i] < t + 700.0f && away(x, y, g_vain[p].at[i]) < 8) return 1;
    return 0;
}
static int guards(u8* pl, int x, int y) {                   // enemy soldiers near a field, five for a general
    int n = 0, at[2] = { x, y }; u8* w = AT(GAME(), GAME_WORLD, u8*);
    for (u8** b = AT(w, WORLD_MIL_BEGIN, u8**); b != AT(w, WORLD_MIL_END, u8**); b++)
        if (IS_ENEMY(pl, AT(*b, B_PLAYER, u8*)) && finished(*b) && away(AT(*b, B_POS, int), AT(*b, B_POS + 4, int), at) <= 10) { int twice = guarded(*b) ? 2 : 1; for (int r = 0; r < 5; r++) n += twice * (r + 1) * RANK_COUNT(*b, r); }     // helped by a tower they win five of six equal fights
    return n;
}
static int available(u8* pl, int x, int y) {
    int n = 0, at[2] = { x, y };
    EACH_FORT(b, pl) if (finished(*b) && !AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8)) {
        int d = away(AT(*b, B_POS, int), AT(*b, B_POS + 4, int), at), k = -1; if (d >= 24) continue;
        for (int r = 0; r < 5; r++) k += RANK_COUNT(*b, r);
        if (k > 0) n += d <= 12 ? k : k * (36 - d) / 24;
    }
    return n;
}
static void giveUp(int p, int x, int y) {                   // not this target again for ten minutes
    float t = now(); u32 world = AT(GAME(), GAME_WORLD, u32);
    if (g_vain[p].world != world) { memset(&g_vain[p], 0, sizeof(g_vain[p])); g_vain[p].world = world; }
    int i = g_vain[p].n++ % 6; if (g_vain[p].n >= 12) g_vain[p].n -= 6;
    g_vain[p].at[i][0] = x; g_vain[p].at[i][1] = y; g_vain[p].until[i] = t + 600.0f; if (g_focus[p].world == world) g_focus[p].until = t;
}
static int gathered(u8* pl, int x, int y, int urgent) {     // 1: attack, 0: wait, -1: look for another target
    int p = AT(pl, PLAYER_INDEX, int) & 7, here = 0, need = GENE(pl, GATHER), all = generalsOf(pl) / 2, most = all * 2 / 5; float t = now(); u32 world = AT(GAME(), GAME_WORLD, u32);
    if (!need) return 1;
    if (all < need) need = all < 3 ? 3 : all;
    if (most > need) need = most;                            // a large army comes in large groups
    if (GENE(pl, MATCH)) { need = 2 + (guards(pl, x, y) * GENE(pl, MATCH) + 49) / 50; if (need > 30) need = 30; }
    if (urgent) need = (need + 1) / 2;
    if (g_gather[p].world != world || g_gather[p].since > t || away(x, y, &g_gather[p].x) > 8) { g_gather[p].world = world; g_gather[p].since = t; g_gather[p].told = 0.0f; g_gather[p].x = x; g_gather[p].y = y; }
    int at[2] = { x, y };
    if (GENE(pl, AVAIL)) here = available(pl, x, y);
    else { EACH_FORT(b, pl) if (finished(*b) && away(AT(*b, B_POS, int), AT(*b, B_POS + 4, int), at) <= 20) here += RANK_COUNT(*b, 3) + RANK_COUNT(*b, 4); }
    int late = t - g_gather[p].since > (urgent ? 60.0f : (float)GENE(pl, GATHER_TIME)), go = here >= need || (late && (urgent ? here > 0 : (GENE(pl, AVAIL) ? here * 2 >= need : here * 3 >= need * 2)));
    if (go ? g_gather[p].told != -1.0f : g_gather[p].told == 0.0f) { char s[90]; wsprintfA(s, go ? "attack at %d,%d with %d who can go, wanted %d" : "gathers for %d,%d: %d can go, wanted %d", x, y, here, need); say(pl, s, NULL); g_gather[p].told = go ? -1.0f : 1.0f; }
    if (go) return 1;
    if (late && GENE(pl, MATCH) && !urgent) giveUp(p, x, y);
    if (late) { g_gather[p].since = t; g_gather[p].told = 0.0f; return -1; }
    return 0;
}
static int mayAttack(u8* a, u8* enemy) {
    static const char* const WHY[] = { "trains first", "attacks: has generals", "attacks: far stronger", "attacks: sees no way to train", "holds: the enemy is stronger", "attacks: has to stop the catapults" };
    static u8 last[8];
    u8* pl = AT(a, AI_PLAYER, u8*); int generals = 0, i = AT(pl, PLAYER_INDEX, int) & 7;
    EACH_FORT(b, pl) if (finished(*b) && AT(*b, B_ENEMY_DIST, int) < INLAND) generals += RANK_COUNT(*b, 3) + RANK_COUNT(*b, 4);
    int why = generals >= GENE(pl, GENERALS) ? 1 : strength(pl) * 10 >= strength(enemy) * GENE(pl, CRUSH) ? 2 : canTrain(a) ? 0 : 3;
    if (why != 3 && tooStrong(a, pl, enemy)) why = 4;
    if ((why == 0 || why == 4) && generalsOf(pl) > 0 && mustDefend(pl) == (AT(enemy, PLAYER_INDEX, int) & 7)) why = 5;
    if (last[i] != why + 1) { last[i] = (u8)(why + 1); say(pl, WHY[why], NULL); }
    return why == 4 ? 0 : why;
}
// How full the buildings near an enemy are and how many of their soldiers may attack: the sliders of the military window. People
// push them up before an attack; the original AI leaves them alone and attacks with two or three soldiers, or not at all.
#define PLAYER_NEAR   0x154                                 // float: share of the places that are manned, enemy within 18 fields
#define PLAYER_MEDIUM 0x150                                 // within 24 fields
#define PLAYER_SEND   0x158                                 // share of the garrison that may attack
static int generalsOf(u8* pl) { int n = soldiersInStock(pl, 4); /* all of them */ EACH_FORT(b, pl) n += RANK_COUNT(*b, 4); return n; }
static void sliders(u8* pl) {
    static u32 told[8]; int p = AT(pl, PLAYER_INDEX, int) & 7; if (!GENE(pl, ASSAULT)) return;
    if (told[p] != AT(GAME(), GAME_WORLD, u32)) {
        char t[90]; told[p] = AT(GAME(), GAME_WORLD, u32);
        wsprintfA(t, "sliders were: far %d, medium %d, near %d, attack %d %%", (int)(AT(pl, 0x14C, float) * 100), (int)(AT(pl, PLAYER_MEDIUM, float) * 100), (int)(AT(pl, PLAYER_NEAR, float) * 100), (int)(AT(pl, PLAYER_SEND, float) * 100)); say(pl, t, NULL);
    }
    int danger = 0; EACH_FORT(b, pl) danger |= finished(*b) && threatened(*b);
    if (g_danger[p] != danger) { g_danger[p] = (u8)danger; say(pl, danger ? "defends: a stronger neighbour at the border" : "defends no more", NULL); }
    AT(pl, PLAYER_NEAR, float) = 1.0f; AT(pl, PLAYER_SEND, float) = danger && !GENE(pl, FULL) ? 0.6f : 1.0f;
    if (GENE(pl, FULL) || generalsOf(pl) >= GENE(pl, ASSAULT)) AT(pl, PLAYER_MEDIUM, float) = 1.0f;
}
// The original attacks the cell with the strongest enemy next to its own headquarters. Two equal neighbours then fight for hours,
// and a weak player close by is left alone. Here the weak player counts (WEAKEST, 0: off), then a short way from the own generals.
typedef struct { u32 vtable; int x, y; } AICell;
// AIM (0: off): half of the chosen cells could not be attacked at all: the own forts near them are on the other side of a mountain or
// give one or two men. Here each enemy fort is worth more the more men the own forts could send to it once they are full, counted by
// the rule of the game (same land, the way at most twice the distance), against those who guard it. Also: raids go on against the
// player whose catapults have to be stopped.
#define B_ATTACKERS 0x390
#include "attack.h"
static int couldSend(u8* pl, u8* f) {
    int n = 0, wide = *(int*)0x006C0BF0; int* land = AT(AT(AT(GAME(), 0x34, u8*), 0x2C, u8*), 0x1C, int*), *to = &AT(f, B_POS, int);
    EACH_FORT(b, pl) if (finished(*b) && !AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8)) {
        int* at = &AT(*b, B_POS, int); int d = ((int (THISCALL*)(int*, int*))0x00539150)(to, at), most = limitOf(*b) - 1; if (d >= 24 || most < 1 || land[at[1] * wide + at[0]] != land[to[1] * wide + to[0]]) continue;
        if (wayBetween(f, *b) > 2 * d) continue;
        n += d <= 12 ? most : most * (36 - d) / 24;
    }
    return n;
}
typedef struct { int n; struct { int x, y, worth; } at[96]; } Aims;
static void aims(u8* pl, Aims* o) {
    u8* w = AT(GAME(), GAME_WORLD, u8*); o->n = 0;
    for (u8** b = AT(w, WORLD_MIL_BEGIN, u8**); b != AT(w, WORLD_MIL_END, u8**) && o->n < 96; b++) {
        if (!IS_ENEMY(pl, AT(*b, B_PLAYER, u8*)) || !finished(*b) || AT(*b, B_ENEMY_DIST, int) > 30) continue;
        int x = AT(*b, B_POS, int), y = AT(*b, B_POS + 4, int), men = couldSend(pl, *b); if (men < 3) continue;
        int worth = men * 50 / (guards(pl, x, y) + 5); o->at[o->n].x = x; o->at[o->n].y = y; o->at[o->n++].worth = worth > 30 ? 30 : worth;
    }
}
static int aimAt(const Aims* o, int x, int y) { int best = -1; for (int i = 0; i < o->n; i++) if (away(x, y, &o->at[i].x) <= 8 && o->at[i].worth > best) best = o->at[i].worth; return best; }
static void THISCALL chooseHook(u8* target) {               // +4 the AI, +0xC the target
    u8* a = AT(target, 4, u8*); u8* pl = AT(a, AI_PLAYER, u8*); u8* cells = AT(a, 0x28, u8*); AICell c = { 0x699C94, 0, 0 }, found = c; float best = 0.0f; int who = -1, own = strength(pl);
    if (PLAIN(pl) || !GENE(pl, WEAKEST)) { ((void (THISCALL*)(u8*))0x00613FA0)(target); return; }
    if (AT(target, 0x14, int) >= 0) return;                  // there is one
    int urgent = mustDefend(pl), prey = GENE(pl, PREY); u32 lacks[3]; int lack = 0; static const u32 ORES[] = { G_COAL, G_IRON, G_GOLD };
    for (int i = 0; prey && i < 3; i++) { Deposits d = deposits(a, ORES[i]); if (missing(a, &d, 1)) lacks[lack++] = ORES[i]; }
    u8* mine = ((u8* (THISCALL*)(u8*, int))0x005F6CC0)(AT(a, 8, u8*), AT(pl, PLAYER_INDEX, int));
    static Aims aim; if (GENE(pl, AIM)) aims(pl, &aim);
    for (int e = 0; e < 8; e++) {
        u8* enemy = player(e); if (enemy == pl || !(((int (THISCALL*)(u8*))0x004549F0)(enemy) & 0xFF) || !(((int (THISCALL*)(u8*, u8*))0x00454A00)(pl, enemy) & 0xFF)) continue;
        u8* theirs = ((u8* (THISCALL*)(u8*, int))0x005F6CC0)(AT(a, 8, u8*), e); int hers = strength(enemy); if (tooStrong(a, pl, enemy) && e != urgent) continue; int weak = own * 100 / (own + hers + 1);
        for (c.x = 0; c.x < AT(cells, 0x20, int); c.x++) for (c.y = 0; c.y < AT(cells, 0x24, int); c.y++) {
            if (!AT(((u8* (THISCALL*)(u8*, AICell*))0x005FD640)(theirs, &c), 0xC, int) || !(((int (THISCALL*)(u8*, AICell*))0x005FD6D0)(mine, &c) & 0xFF)) continue;
            u8* info = ((u8* (THISCALL*)(u8*, AICell*))0x005FC8A0)(cells, &c); int failed = AT(info, 0x24, int) + AT(info, 0x1C, int), close = 60;
            EACH_FORT(b, pl) if (finished(*b) && RANK_COUNT(*b, 4)) { int d = away(c.x * 8 + 4, c.y * 8 + 4, &AT(*b, B_POS, int)) - RANK_COUNT(*b, 4); if (d < close) close = d; }
            float score = (float)(weak * GENE(pl, WEAKEST) + 2 * (60 - close) + 1) / (1.0f + (failed > 0 ? failed : 0) * 0.1f);
            int go = GENE(pl, AVAIL) ? available(pl, c.x * 8 + 4, c.y * 8 + 4) : 0; score += (float)(4 * (go > 25 ? 25 : go));       // where most can go at once
            // PREY: coal, iron or gold that the own land has run out of is worth a longer way
            if (lack) { int much = 0; for (int i = 0; i < lack; i++) much += standing(a, lacks[i], c.x * 8 + 2, c.y * 8 + 2) + standing(a, lacks[i], c.x * 8 + 6, c.y * 8 + 6); score += (float)(prey * (much > 100 ? 100 : much)) / 100.0f; }
            // the target of the last minutes stays the better one: the generals are on their way there
            int p = AT(pl, PLAYER_INDEX, int) & 7; if (g_focus[p].world == AT(GAME(), GAME_WORLD, u32) && now() < g_focus[p].until && away(c.x * 8 + 4, c.y * 8 + 4, &g_focus[p].x) <= 8) score += (float)GENE(pl, STEADY);
            if (g_shots[p].world == AT(GAME(), GAME_WORLD, u32) && now() < g_shots[p].until && away(c.x * 8 + 4, c.y * 8 + 4, &g_shots[p].x) <= 12) score += 100.0f;     // strong enough by now: back to the catapults
            if (inVain(AT(pl, PLAYER_INDEX, int) & 7, c.x * 8 + 4, c.y * 8 + 4)) score *= 0.2f;
            if (GENE(pl, AIM)) { int worth = aimAt(&aim, c.x * 8 + 4, c.y * 8 + 4); if (worth < 0) score *= 0.2f; else score += (float)(GENE(pl, AIM) * worth); }
            if (e == urgent && away(c.x * 8 + 4, c.y * 8 + 4, &g_defend[p].x) <= 14) score += 1000.0f;
            if (score > best) { best = score; found = c; who = e; }
        }
    }
    if (who >= 0) { ((void (THISCALL*)(u8*, AICell*, int, int))0x00614380)(target + 0xC, &found, 0xC, who); if (mayAttack(a, player(who))) focusOn(pl, found.x * 8 + 4, found.y * 8 + 4); }
}
static float g_retarget[8];
// WAVES (0: off): the game lets a computer player attack one building at a time and waits until that fight is over, three minutes
// for each building, while dozens of generals look on. Here the attack starts with the building that is easiest to win, and while
// it runs up to WAVES more of the same enemy nearby are attacked as well, each only with WAVE_ODDS tenths of the strength of those
// who defend it. A building that was attacked in the last twenty minutes and still stands needs WAVE_AGAIN tenths more each time.
static struct { u32 world; float next, told, raid; int n; struct { int x, y, times; float at; } tried[16]; } g_waves[8];
static int attackersAt(u8* b) { return (int)(AT(b, B_ATTACKERS + 4, u32) - AT(b, B_ATTACKERS, u32)) >> 2; }
static int triedAt(int p, u8* b, int again) {               // how often this building was attacked lately; again: once more now
    int x = AT(b, B_POS, int), y = AT(b, B_POS + 4, int); float t = now();
    for (int i = 0; i < 16; i++) if (g_waves[p].tried[i].times && g_waves[p].tried[i].x == x && g_waves[p].tried[i].y == y) {
        if (t - g_waves[p].tried[i].at > 1200.0f) g_waves[p].tried[i].times = 0;
        if (again) { g_waves[p].tried[i].times++; g_waves[p].tried[i].at = t; }
        return g_waves[p].tried[i].times;
    }
    if (again) { int i = g_waves[p].n++ & 15; g_waves[p].tried[i].x = x; g_waves[p].tried[i].y = y; g_waves[p].tried[i].times = 1; g_waves[p].tried[i].at = t; }
    return 0;
}
// MASS (0: off): of 1700 attacks nine of ten were made by three soldiers or fewer, because the smallest number that should win was
// sent. Now up to MASS go together. LEAST (0: off): with fewer than that at hand only a building with nobody inside is attacked.
static int massed(u8* pl, int k, int all) { int m = GENE(pl, MASS); if (k < m) k = m; return k > all ? all : k; }
static int tooFew(u8* pl, const Odds* o, int all) { return all < GENE(pl, LEAST) && o->odds[1] < 99.0f; }
static int g_noReach[8];                                    // NO_REACH: nothing at the last target could be reached at all: another target right away
static int strike(u8* pl, u8* enemy, int x, int y, int reach, int most, int* first) {      // how many buildings are attacked now
    static Odds o; u8 *w = AT(GAME(), GAME_WORLD, u8*), *fort[24]; int dist[24], n = 0, begun = 0, p = AT(pl, PLAYER_INDEX, int) & 7, unseen = 0, none = 0, weak = 0, there = 0, best = 0, can = 0;
    u8* seen = AT(AT(AT(GAME(), 0x34, u8*), 0x28, u8*) + AT(pl, PLAYER_INDEX, int) * 16, 0x14, u8*);
    if (!enemy || !IS_ENEMY(pl, enemy)) return 0;
    for (u8** b = AT(w, WORLD_MIL_BEGIN, u8**); b != AT(w, WORLD_MIL_END, u8**); b++) {
        if (AT(*b, B_PLAYER, u8*) != enemy || !(((int (THISCALL*)(u8*))0x005EAC50)(*b + 0x364) & 0xFF)) continue;
        int d = away(x, y, &AT(*b, B_POS, int)), i; if (d > reach) continue;
        there++; if (attackersAt(*b)) { most--; continue; }
        if (!GENE(pl, BLIND) && !seen[AT(*b, B_POS + 4, int) * *(int*)0x006C0BF0 + AT(*b, B_POS, int)] && AT(*b, B_ENEMY_DIST, int) > 12) { unseen++; continue; }     // as the game does it; BLIND: a player without the fog sees every building within reach
        if (n == 24 && d >= dist[23]) continue;
        for (i = n < 24 ? n++ : 23; i > 0 && dist[i - 1] > d; i--) { dist[i] = dist[i - 1]; fort[i] = fort[i - 1]; }
        dist[i] = d; fort[i] = *b;
    }
    for (int i = 0; i < n && begun < most; i++) {
        int all, k = 1; if (!(oddsOf(pl, fort[i], &o) & 0xFF)) { none++; continue; }
        all = o.counts[5] + o.counts[7]; if (all > 99) all = 99;
        float want = (float)(GENE(pl, WAVE_ODDS) + triedAt(p, fort[i], 0) * GENE(pl, WAVE_AGAIN)) * 0.1f;
        while (k <= all && o.odds[k] < want) k++;
        if (k > all) { weak++; int q = all > 0 ? (int)(o.odds[all] * 10.0f) : 0; if (q > best) { best = q; can = all; } continue; }
        if (k < 3 && o.odds[1] < 99.0f) { if (all < 3) { weak++; continue; } k = 3; }     // one or two are lost to the first bad luck
        if (tooFew(pl, &o, all)) { weak++; continue; }
        if (o.odds[1] < 99.0f) k = massed(pl, k, all);
        ((void (THISCALL*)(u8*, u8*, int, u8*, int))0x005F2370)(AT(GAME(), 0x44, u8*) + 0x64, fort[i], k, pl, 1);
        if (!begun++ && first) { first[0] = AT(fort[i], B_POS, int); first[1] = AT(fort[i], B_POS + 4, int); }
        char s[100]; wsprintfA(s, "%s %d,%d: sends %d of %d, odds %d/10, attacked %d times before", first && begun == 1 ? "strikes" : "also attacks", AT(fort[i], B_POS, int), AT(fort[i], B_POS + 4, int), k, all, o.odds[k] > 99.0f ? 990 : (int)(o.odds[k] * 10.0f), triedAt(p, fort[i], 0)); say(pl, s, NULL);
        triedAt(p, fort[i], 1);
    }
    if (first) g_noReach[p] = !begun && there && none + unseen >= there;
    if (first && !begun && (g_waves[p].told < now() - 120.0f || g_waves[p].told > now())) {
        g_waves[p].told = now(); char s[160]; wsprintfA(s, "no strike at %d,%d: %d forts, %d unseen, %d out of reach, %d too strong (best %d/10 with %d)", x, y, there, unseen, none, weak, best, can); say(pl, s, NULL);
    }
    return begun;
}
static void waves(u8* m, u8* pl) {
    int p = AT(pl, PLAYER_INDEX, int) & 7, run[2] = { AT(m, ATTACK_RUNNING_X, int), AT(m, ATTACK_RUNNING_X + 4, int) }; float t = now(); u32 world = AT(GAME(), GAME_WORLD, u32); u8 *w = (u8*)world, *enemy = NULL;
    if (g_waves[p].world != world || g_waves[p].next > t + 11.0f) { memset(&g_waves[p], 0, sizeof(g_waves[p])); g_waves[p].world = world; }
    if (!GENE(pl, WAVES) || run[0] < 0 || mustDefend(pl) >= 0 || g_waves[p].next > t) return;
    g_waves[p].next = t + 10.0f;
    for (u8** b = AT(w, WORLD_MIL_BEGIN, u8**); b != AT(w, WORLD_MIL_END, u8**); b++) if (AT(*b, B_POS, int) == run[0] && AT(*b, B_POS + 4, int) == run[1]) enemy = AT(*b, B_PLAYER, u8*);
    strike(pl, enemy, run[0], run[1], 24, GENE(pl, WAVES) + 1, NULL);
}
// RAID (0: off): the AI chooses one cell, gathers there and goes on to the next, and half of these cells have no own soldiers near
// them at all. Meanwhile a weakly held building elsewhere is left alone. Here every enemy building the own soldiers can reach is
// looked at four times a minute, and the best one with RAID tenths of the strength of its defenders on the own side is attacked.
// FINISH (0: off): the same, but only against players who have less than 10/FINISH of the own strength: a weak player is finished
// off along the whole border at once, with FINISH_ODDS tenths of the strength of the defenders at each building.
static void raid(u8* pl) {
    int prey[8] = { 0 }, any = 0, finish = GENE(pl, FINISH), own = finish ? strength(pl) : 0;
    static struct { u32 world; int bits; } told[8];
    static Odds o; int p = AT(pl, PLAYER_INDEX, int) & 7, busy = 0, send = 0, all = 0, need, basic = GENE(pl, RAID); float t = now(), top = 0.0f, odds = 0.0f; u8 *w = AT(GAME(), GAME_WORLD, u8*), *best = NULL;
    u8* seen = AT(AT(AT(GAME(), 0x34, u8*), 0x28, u8*) + AT(pl, PLAYER_INDEX, int) * 16, 0x14, u8*);
    if (!basic && !finish) return;
    if (g_waves[p].world != (u32)w || g_waves[p].next > t + 11.0f || g_waves[p].raid > t + 16.0f) { memset(&g_waves[p], 0, sizeof(g_waves[p])); g_waves[p].world = (u32)w; }
    if (g_waves[p].raid > t) return;
    g_waves[p].raid = t + 15.0f; int stop = mustDefend(pl); if (stop >= 0 && !GENE(pl, AIM)) return;
    for (int i = 0; i < 16; i++) busy += g_waves[p].tried[i].times && t - g_waves[p].tried[i].at < 120.0f;
    if (busy > GENE(pl, WAVES)) return;
    for (int i = 0; finish && i < 8; i++) { u8* e = player(i); if (e && e != pl && IS_ENEMY(pl, e) && own * 10 >= strength(e) * finish) { prey[i] = 1; any |= 1 << i; } }
    if (finish && (told[p].world != (u32)w || told[p].bits != any)) { told[p].world = (u32)w; told[p].bits = any; char s[60]; wsprintfA(s, "finishes off (players as bits): %d", any); say(pl, s, NULL); }
    if (!basic && !any) return;
    u8* nearShots = NULL; int nearest = 13;                  // the fort that holds the land of the catapult: it falls with it
    for (u8** b = AT(w, WORLD_MIL_BEGIN, u8**); GENE(pl, FULL) && stop >= 0 && b != AT(w, WORLD_MIL_END, u8**); b++) {
        if (!AT(*b, B_PLAYER, u8*) || AT(AT(*b, B_PLAYER, u8*), PLAYER_INDEX, int) != stop || !finished(*b)) continue;
        int d = away(g_defend[p].x, g_defend[p].y, &AT(*b, B_POS, int)); if (d < nearest) { nearest = d; nearShots = *b; }
    }
    for (u8** b = AT(w, WORLD_MIL_BEGIN, u8**); b != AT(w, WORLD_MIL_END, u8**); b++) {
        u8* e = AT(*b, B_PLAYER, u8*); if (!e || e == pl || !IS_ENEMY(pl, e) || (stop >= 0 && stop != AT(e, PLAYER_INDEX, int))) continue;
        need = prey[AT(e, PLAYER_INDEX, int) & 7] ? GENE(pl, FINISH_ODDS) : basic; if (!need || AT(*b, B_ENEMY_DIST, int) > 30 || attackersAt(*b) || !(((int (THISCALL*)(u8*))0x005EAC50)(*b + 0x364) & 0xFF)) continue;
        if (!GENE(pl, BLIND) && !seen[AT(*b, B_POS + 4, int) * *(int*)0x006C0BF0 + AT(*b, B_POS, int)] && AT(*b, B_ENEMY_DIST, int) > 12) continue;
        if (!(oddsOf(pl, *b, &o) & 0xFF)) continue;
        int k = 1, n = o.counts[5] + o.counts[7], tried = triedAt(p, *b, 0); if (n > 99) n = 99;
        if (n < 1) continue;
        float want = (float)(need + tried * GENE(pl, WAVE_AGAIN)) * 0.1f, value;
        while (k <= n && o.odds[k] < want) k++;
        if (k > n || (n < 3 && o.odds[1] < 99.0f)) continue;
        if (k < 3 && o.odds[1] < 99.0f) k = 3;
        if (tooFew(pl, &o, n)) continue;
        if (o.odds[1] < 99.0f) k = massed(pl, k, n);
        int far_ = 99; if (GENE(pl, JOIN)) { EACH_FORT(f, pl) if (finished(*f) && !isIsland(pl, *f)) { int d = away(AT(*b, B_POS, int), AT(*b, B_POS + 4, int), &AT(*f, B_POS, int)); if (d < far_) far_ = d; } } else far_ = 0;
        far_ -= 14; if (far_ < 0) far_ = 0;                  // JOIN: tenths for each field: farther than that the new land is an island, and no road gets there
        value = -(float)((far_ > 20 ? 20 : far_) * GENE(pl, JOIN)) * 0.1f + (GENE(pl, MASS) ? (float)(n > 15 ? 15 : n) * 0.3f : 0.0f) + (*b == nearShots ? 20.0f : 0.0f) + (o.odds[n] > 8.0f ? 8.0f : o.odds[n]) + (AT(AT(*b, B_TYPE, u8*), TYPE_IS_DEPOT, u8) ? 4.0f : 0.0f) - (float)tried;
        if (!best || value > top) { best = *b; top = value; send = k; all = n; odds = o.odds[k]; }
    }
    if (!best) return;
    ((void (THISCALL*)(u8*, u8*, int, u8*, int))0x005F2370)(AT(GAME(), 0x44, u8*) + 0x64, best, send, pl, 1); triedAt(p, best, 1);
    char s[130]; wsprintfA(s, "raids %d,%d: sends %d of %d, odds %d/10%s", AT(best, B_POS, int), AT(best, B_POS + 4, int), send, all, odds > 99.0f ? 990 : (int)(odds * 10.0f), best == nearShots ? ", against the catapult" : ""); say(pl, s, NULL);
}
static void THISCALL attackHook(u8* m) {
    if (PLAIN_AI(AT(m, MOD_AI, u8*))) { ((void (THISCALL*)(u8*))0x006120C0)(m); return; }
    sliders(AT(AT(m, MOD_AI, u8*), AI_PLAYER, u8*));
    u8* target = AT(m, ATTACK_TARGET, u8*); u8* a = AT(m, MOD_AI, u8*); int e = AT(target, TARGET_PLAYER, int);
    if (AT(target, TARGET_CELL_X, int) >= 0 && AT(m, ATTACK_RUNNING_X, int) == -1 && e >= 0 && e < 8 && !mayAttack(a, player(e))) {
        ((void (THISCALL*)(u8*, int))0x00613E40)(target, 0);    // drop the target; the AI looks for another one next time
        return;
    }
    u8* pl = AT(a, AI_PLAYER, u8*); int x = AT(target, TARGET_CELL_X, int);
    waves(m, pl); raid(pl);
    if (x >= 0 && AT(m, ATTACK_RUNNING_X, int) == -1 && e >= 0 && e < 8) {
        int y = AT(target, TARGET_CELL_X + 4, int), urgent = mustDefend(pl);
        if (urgent >= 0 && (urgent != e || away(x * 8 + 4, y * 8 + 4, &g_defend[AT(pl, PLAYER_INDEX, int) & 7].x) > 14) && (g_retarget[AT(pl, PLAYER_INDEX, int) & 7] < now() || g_retarget[AT(pl, PLAYER_INDEX, int) & 7] > now() + 61.0f)) {
            g_retarget[AT(pl, PLAYER_INDEX, int) & 7] = now() + 60.0f; ((void (THISCALL*)(u8*, int))0x00613E40)(target, 0); return;      // this comes first; not again for a minute if there is no target near them
        }
        int ready = gathered(pl, x * 8 + 4, y * 8 + 4, urgent == e);
        if (ready < 0) { ((void (THISCALL*)(u8*, int))0x00613E40)(target, 0); return; }
        if (!ready) { focusOn(pl, x * 8 + 4, y * 8 + 4); return; }
        int first[2]; if (GENE(pl, WAVES) && strike(pl, player(e), x * 8 + 4, y * 8 + 4, 16, 1, first)) { AT(m, ATTACK_RUNNING_X, int) = first[0]; AT(m, ATTACK_RUNNING_X + 4, int) = first[1]; return; }
        int p = AT(pl, PLAYER_INDEX, int) & 7;
        if (GENE(pl, NO_REACH) && GENE(pl, WAVES) && g_noReach[p] && urgent != e) { giveUp(p, x * 8 + 4, y * 8 + 4); ((void (THISCALL*)(u8*, int))0x00613E40)(target, 0); return; }
    }
    ((void (THISCALL*)(u8*))0x006120C0)(m);
}

// The game knows the odds for one, two, three... attackers and sends the smallest number that should just do. With twenty-six
// generals at the target four of them went, and the next four ten minutes later. But all at once is a waste as well: the own forts
// stand empty and the way back is long. SEND: so many percent of the number that should do (100: as the game, 1000: nearly all).
extern void sendStub(void);
int __stdcall attackers(u8* m, int enough, int all) {
    u8* a = AT(m, MOD_AI, u8*); if (enough > all) enough = all;
    if (PLAIN_AI(a)) return enough;
    int n = (enough * GENE(AT(a, AI_PLAYER, u8*), SEND) + 99) / 100;
    int part = all * GENE(AT(a, AI_PLAYER, u8*), SHARE) / 100; if (n < part) n = part;     // SHARE (0: off): so many percent of all who can go, privates too
    n = massed(AT(a, AI_PLAYER, u8*), n, all);
    char t[70]; wsprintfA(t, "sends %d of %d, %d would do", n, all, enough); say(AT(a, AI_PLAYER, u8*), t, NULL);
    return n;
}
#ifdef S2_BASE                                              // ebx: the number that would do, eax: all, edi: 0 sends that number, 1 twice as many, 2 all of them
__attribute__((used)) int __stdcall attackersBase(u8* m, int enough, int all, int mode) {
    int n = mode == 0 ? enough : mode == 1 ? 2 * enough : all; if (n > all) n = all;
    return PLAIN_AI(AT(m, MOD_AI, u8*)) ? n : attackers(m, enough, all);
}
__asm__(".globl _sendStub\n_sendStub:\n pushl %edi\n pushl %eax\n pushl %ebx\n pushl %ebp\n call _attackersBase@16\n ret\n");
static int sendMore(void) {
    u8 c[24]; memset(c, 0x90, sizeof(c)); c[0] = 0xE8; AT(c, 1, u32) = (u32)sendStub - (BASE_AT(0x00605682) + 5); c[5] = 0xEB; c[6] = 17;
    return g_host->sameBytes(BASE_AT(0x00605682), "\x75\x08\x3B\xD8\x73\x12\x8B\xC3\xEB\x0E\x83\xFF\x01\x75\x09\x8D\x0C\x1B\x3B\xC8\x73\x02\x8B\xC1", 24) && g_host->writeCode(BASE_AT(0x00605682), c, 24);
}
#else
__asm__(".globl _sendStub\n_sendStub:\n pushl %esi\n pushl %ecx\n pushl %ebx\n call _attackers@12\n movl %eax,%ecx\n ret\n");
static int sendMore(void) {
    u8 c[6] = { 0xE8, 0, 0, 0, 0, 0x90 }; AT(c, 1, u32) = (u32)sendStub - (0x0061259D + 5);
    return g_host->sameBytes(0x0061259D, "\x3B\xCE\x72\x02\x8B\xCE", 6) && g_host->writeCode(0x0061259D, c, 6);
}
#endif

// ---- start ----
static void __cdecl frame(void) {                           // shows the check code: must be the same for everyone in a network game
    u8* game = GAME(); u8* w = game ? AT(game, GAME_WORLD, u8*) : NULL;
    if (!w) g_reset = 1;                                    // between two games, when no computer calculates anything: never during a game
    if (w != g_world) { g_world = w; g_toastIn = w ? 120 : 0; }
    if (g_toastIn && !--g_toastIn && AT(game, GAME_PLAYERS, u8*) && AT(game, GAME_AI, u8*)) {
        int any = 0; WCHAR t[60];
        for (int i = 0; i < 8; i++) any |= aiOf(player(i)) != NULL;
        if (any) { wsprintfW(t, TR(L"Better AI, check code %04X", L"Better AI, kod kontrolny %04X"), g_code); g_host->toast(t); }
    }
}
static int patchCall(u32 at, u32 old, void* to, u8 op) {    // redirects a call (E8) or jump (E9) that goes to `old`
    u8 c[5] = { op };
    if (*(u8*)at != op) return 0;
    u32 to_ = at + 5 + AT(at, 1, u32);
#ifdef S2_GOG                                               // functions that lie elsewhere there have a jump to them at their old place
    if (to_ != old && g_host->sameBytes(to_, "\xE9", 1)) to_ += 5 + AT(to_, 1, u32);
#endif
    if (to_ != old) return 0;
    AT(c, 1, u32) = (u32)to - (at + 5);
    return g_host->writeCode(at, c, 5);
}
// Two crashes of the game itself: a person whose road is gone, and a flag whose building is gone. Both are passed over now.
static int THISCALL noRoadHook(u8* m, u8* person, u8* road) { return road ? ((int (THISCALL*)(u8*, u8*, u8*))0x004EC260)(m, person, road) : 1; }
// Who works beside the lower or upper edge of the map looks one row beyond it, and the game reads memory that is not the map:
// mostly garbage, sometimes a crash at 0x005E1C84 (50_Eldorado, a woodcutter at y = 2). There is no building outside the map.
static u8* THISCALL edgeHook(u8* world, void* what, const int* pos) {
    return pos[1] < 0 || pos[1] >= *(int*)0x006C0BF4 ? NULL : ((u8* (THISCALL*)(u8*, void*, const int*))0x005E1C60)(world, what, pos);
}
// A building site is taken off the list of its area, but the computer player has given up that area: crash at 0x006096D3 (MegaWege
// after 18 minutes). An empty area stands in for it, so that everything else about the site is still tidied up.
static void THISCALL noAreaHook(u8* area, u8* site) {
    static u8 none[0x100]; ((void (THISCALL*)(u8*, u8*))0x005FF860)(area ? area : none, site);
}
// A sound that belongs to a person or building on the screen asks for it every frame. When that is just gone (map The Second Wave, after
// 2 h 10 min) the game read address 0x30: crash at 0x0056C306. The sound is let go now, as when it belongs to something else.
u8* __stdcall soundOwner(u8* shown) {
    static u8 none[0x40]; u32 f = **(u32**)shown; if (!AT(none, 0x10, u32)) memset(none + 0x10, 0xFE, 8);      // an id that nothing has
    u8* o = f == 0x0056C300 && !AT(shown, 0x8C, u32) ? NULL : ((u8* (THISCALL*)(u8*))f)(shown); return o ? o : none;
}
void soundStub(void);
__asm__(".globl _soundStub\n_soundStub:\n pushl %ecx\n call _soundOwner@4\n movl 0x10(%eax),%ecx\n ret\n");
static u8* THISCALL noHouseHook(u8* at) { return (u32)at < 0x1000 ? NULL : ((u8* (THISCALL*)(u8*))0x005FE240)(at); }
static int option(const WCHAR* key, int standard, int lo, int hi) {
    int v = GetPrivateProfileIntW(L"BetterAI", key, standard, g_host->ini);
    v = v < lo ? lo : v > hi ? hi : v;
    g_code = (g_code ^ (u32)v) * 16777619u;
    return v;
}

static const short GENE_INFO[GENE_COUNT][3] = {
#define X(n, d, lo, hi) { d, lo, hi },
    GENES(X)
#undef X
};
static void standardGenes(int p) {                          // the built-in numbers, with the settings of the ini where there are any
    for (int i = 0; i < GENE_COUNT; i++) g_gene[p][i] = GENE_INFO[i][0];
    g_gene[p][G_AREA] = (short)C.area; g_gene[p][G_SITES] = (short)C.sites; g_gene[p][G_CAMPS] = (short)C.camps;
    g_gene[p][G_GENERALS] = (short)C.generals; g_gene[p][G_CRUSH] = (short)C.crush; g_gene[p][G_PATIENCE] = (short)C.patience;
}
__declspec(dllexport) void __cdecl S2AIGenes(int p, const char* s) {     // from the trainer: "8,5,2,..."; empty: standard
    // "S123;8,5,..." the network with chance, 123 the start of the random numbers; "B;" the network; "R;" the rules with records
    int mode = *s == 'S' ? BRAIN_TRIES : *s == 'B' ? BRAIN_BEST : *s == 'R' ? BRAIN_RULES : BRAIN_NONE; u32 seed = 0; standardGenes(p &= 7); g_brainTraining = 1; g_onlyLearned = 0;
    if (mode) { while (*++s >= '0' && *s <= '9') seed = seed * 10 + (u32)(*s - '0'); if (*s == ';') s++; g_keepSteps = 1; readNet(L"train\\brain.net"); }
    g_brain[p] = (u8)mode; g_plan2[p].seed = seed; g_plan2[p].world = 0;
    if (!*s && mode >= BRAIN_BEST) for (int i = 0; i < GENE_COUNT; i++) g_gene[p][i] = g_learned[i];
    for (int i = 0; i < GENE_COUNT && *s; i++) {
        int n = 0; while (*s >= '0' && *s <= '9') n = n * 10 + *s++ - '0';
        g_gene[p][i] = (short)(n < GENE_INFO[i][1] ? GENE_INFO[i][1] : n > GENE_INFO[i][2] ? GENE_INFO[i][2] : n);
        if (*s == ',') s++; else break;
    }
}

// ---- the learned opponent in the menu ----
// A 4th choice next to weak, normal and strong. Needs two changed data files, which lie in s2mods\data: the opponent's
// script and the picture with its icon. The numbers it plays with are in s2mods\learned_ai.ini.
__asm__(".globl _iconStub\n_iconStub:\n cmpl $3, %eax\n movl $748, %edx\n je 1f\n leal (%eax,%eax,2), %edx\n shll $4, %edx\n addl $520, %edx\n1:" O_("", " movl %edx, %eax\n") " ret\n");      // eax: choice; x of the icon: edx, in the base game eax
extern void iconStub(void);
static void readLearned(void) {
    static const WCHAR* const names[GENE_COUNT] = {
#define X(n, d, lo, hi) L"" #n,
        GENES(X)
#undef X
    };
    WCHAR path[MAX_PATH * 2]; lstrcpyW(path, g_host->modDir); lstrcatW(path, L"learned_ai.ini");
    for (int i = 0; i < GENE_COUNT; i++) {
        int v = GetPrivateProfileIntW(L"Learned", names[i], GENE_INFO[i][0], path);
        g_learned[i] = (short)(v < GENE_INFO[i][1] ? GENE_INFO[i][1] : v > GENE_INFO[i][2] ? GENE_INFO[i][2] : v);
        g_code = (g_code ^ (u32)g_learned[i]) * 16777619u;
    }
}
static int isFile(const WCHAR* name) {
    WCHAR path[MAX_PATH * 2]; lstrcpyW(path, g_host->modDir); lstrcatW(path, name);
    DWORD a = GetFileAttributesW(path); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
#ifdef S2_BASE
#define ICON_AT  BASE_AT(0x004DFE52)
#define ICON_WAS "\x8D\x04\x40\xC1\xE0\x04\x6A\x0B\x05\x08\x02\x00\x00"
#else
#define ICON_AT  0x004EA23C
#define ICON_WAS "\x8D\x14\x40\xC1\xE2\x04\x6A\x0B\x81\xC2\x08\x02\x00\x00"
#endif
static int addOpponent(void) {
    static const u8 level[] = { 0x8B, 0x00, 0x40, 0x83, 0xF8, 0x04, 0x76, 0x05, 0xB8, 0x01, 0, 0, 0, 0xEB, 0x16 };        // number = choice + 1, was: 1 for all unknown choices
    u8 c[14] = { 0xE8, 0, 0, 0, 0, 0x6A, 0x0B, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90 }; AT(c, 1, u32) = (u32)iconStub - (ICON_AT + 5);
    if (!g_host->sameBytes(ICON_AT, ICON_WAS, sizeof(ICON_WAS) - 1) || !g_host->sameBytes(0x004E97A7, "\xB9\x03\x00\x00\x00\xF7\xF9", 7) ||
        !g_host->sameBytes(0x0044B946, "\x8B\x08\x83\xE9\x00\xB8\x01\x00\x00\x00\x74\x14\x49\x74\x0A\x49", 16)) return 0;
    return g_host->writeCode(0x0044B946, level, sizeof(level)) && g_host->writeCode(ICON_AT, c, sizeof(ICON_WAS) - 1) && g_host->writeCode(0x004E97A8, "\x04", 1);
}

__declspec(dllexport) int __cdecl S2ModInit(const S2Host* host) {
    static const u32 orders[] = { 0x0060E2F5, 0x0060C0B5, 0x0060A6C3, 0x0060AA7D, 0x0060FDBA, 0x0060E1E0 };
    char t[100]; int ok = 1;
    g_host = host;
    langInit(host);
    if (host->apiVersion != S2_API_VERSION || !GetPrivateProfileIntW(L"BetterAI", L"Enabled", 1, host->ini)) return 0;
    for (int i = 0; i < (int)(sizeof(SIGS) / sizeof(SIGS[0])); i++)
        if (!host->sameBytes(SIGS[i].addr, SIGS[i].bytes, SIGS[i].len)) { wsprintfA(t, "game code differs: %s", SIGS[i].name); host->log("better_ai", t); return 0; }
    g_code = 2166136261u ^ RULES_VERSION;
    C.goals = option(L"SmartGoals", 1, 0, 1); C.expand = option(L"FasterExpansion", 1, 0, 1);
    C.area = option(L"BuildingsPerArea", 8, 0, 20); C.orders = option(L"BuildOrder", 1, 0, 1); C.sites = option(L"BuildingSites", 5, 2, 50);
    C.camps = option(L"TrainingCamps", 3, 0, 8); C.roads = option(L"Roads", 1, 0, 1); C.march = option(L"March", 1, 0, 1);
    C.attack = option(L"SmartAttack", 1, 0, 1); C.generals = option(L"GeneralsForAttack", 3, 1, 50);
    C.crush = option(L"AttackCrush", 25, 10, 1000); C.patience = option(L"TrainingPatience", 8, 1, 1000);
    for (int p = 0; p < 8; p++) standardGenes(p);
    for (int i = 0; i < GENE_COUNT; i++) g_plain[i] = GENE_INFO[i][0];
    g_plain[G_ORIGINAL] = 1; g_onlyLearned = option(L"OnlyNewOpponent", 1, 0, 1); g_kpatch = option(L"KPatchLimits", 1, 0, 1);
    readLearned(); g_code = (g_code ^ (u32)readNet(L"learned_ai.net")) * 16777619u;
    g_keepSteps = GetPrivateProfileIntW(L"BetterAI", L"Examples", 0, host->ini);      // write down what people build, for the training
    int opponent = GetPrivateProfileIntW(L"BetterAI", L"LearnedOpponent", 1, host->ini) && isFile(L"data\\scripts\\properties\\ai.lua") && isFile(L"data\\gfx\\uiElements0.dds");
    // the rules of the other mods must also be the same for everyone, so they are part of the check code
    static const struct { const WCHAR *file, *section, *key; int normal; } RULE[] = { { L"0_traffic.dll", L"Traffic", L"Enabled", 1 }, { L"0_traffic.dll", L"Traffic", L"FlagLimit", 8 },
        { L"fish.dll", L"Fish", L"Enabled", 1 }, { L"fish.dll", L"Fish", L"GrowBack", 1 }, { L"fish.dll", L"Fish", L"GrowBackMinutes", 15 }, { L"tower.dll", L"Lookout", L"Enabled", 1 } };
    for (int i = 0; i < (int)(sizeof(RULE) / sizeof(RULE[0])); i++) g_code = (g_code ^ (u32)(isFile(RULE[i].file) ? (int)GetPrivateProfileIntW(RULE[i].section, RULE[i].key, RULE[i].normal, host->ini) : -1)) * 16777619u;
    g_code = (g_code ^ g_code >> 16) & 0xFFFF;

    ok &= patchCall(0x005F7577, 0x006021E0, (void*)(C.goals ? goalsHook : watchHook), 0xE8);
    if (C.goals) ok &= patchCall(0x005F753C, 0x00604670, (void*)depositHook, 0xE8) && patchCall(0x006047C9, 0x006042B0, (void*)scoreHook, 0xE8);
    if (C.area) ok &= patchCall(0x006072D0, 0x005FF740, (void*)roomHook, 0xE8) && patchCall(0x006072F4, 0x005FFB40, (void*)costHook, 0xE8);
    if (C.orders) {
        for (int i = 0; i < 6; i++) ok &= patchCall(orders[i], 0x0060DB20, (void*)orderHook, 0xE8);
        ok &= patchCall(0x0060E2B7, 0x0060DB20, (void*)quarryStub, 0xE8);
        ok &= patchCall(0x0060AAF4, 0x0060A950, (void*)shipsHook, 0xE8) && host->writeCode(0x0060AAFD, "\x90\x90", 2);
        static const u32 picks[] = { 0x00603233, 0x0060324B, 0x00603263, 0x00603278, 0x00603292, 0x006032AC, 0x006032C6, 0x006032DB, 0x006032F0 };
        for (int i = 0; i < 9; i++) ok &= patchCall(picks[i], 0x00603060, (void*)pickHook, 0xE8);
        ok &= patchCall(0x0061357A, 0x00467C20, (void*)placeHook, 0xE8) && patchCall(0x0060DCED, 0x00467C20, (void*)placeHook, 0xE8);
        ok &= patchCall(0x00606635, 0x006061A0, (void*)choiceHook, 0xE8) && patchCall(0x0060385C, 0x0060E940, (void*)catapultHook, 0xE8);
        ok &= patchCall(0x0060EEB2, 0x00613950, (void*)sizeOfFort, 0xE8) && patchCall(0x0060F26C, 0x00613950, (void*)sizeOfFort, 0xE8) && patchCall(0x0061107C, 0x00613950, (void*)sizeOfFort, 0xE8);
        ok &= patchCall(0x0060DD7B, 0x00613300, (void*)foundHook, 0xE8);
    }
    if (C.expand) ok &= patchCall(0x006033ED, 0x00602CE0, (void*)doneHook, 0xE8) && patchCall(0x006037FA, 0x0060FA50, (void*)expandStub, 0xE8) && host->writeCode(0x006037ED, "\x01\x00\x00\x00", 4);
    if (C.camps) {
        u8 c[10] = { 0xE8, 0, 0, 0, 0, 0x90, 0x90, 0x90, 0x90, 0x90 }; AT(c, 1, u32) = (u32)leaveStub - (0x005F540B + 5);
        ok &= patchCall(0x006038C4, 0x0060FE60, (void*)campsHook, 0xE8) && patchCall(0x005F5313, 0x005F51F0, (void*)garrisonHook, 0xE8) && patchCall(0x005F5488, 0x005F51F0, (void*)sizeHook, 0xE8) &&
              patchCall(0x005E8482, 0x005ECBE0, (void*)dispatchStub, 0xE8) && patchCall(0x005E8986, 0x005E8310, (void*)supplierHook, 0xE8) && patchCall(0x005E8F10, 0x005E8920, (void*)requestStub, 0xE8) && patchCall(0x006013F7, 0x006010E0, (void*)soldiersHook, 0xE8) && patchCall(0x00601417, 0x006010E0, (void*)soldiersHook, 0xE8) && host->writeCode(0x005F540B, c, 10);
    }
    ok &= patchCall(0x005DBFDF, 0x004EC260, (void*)noRoadHook, 0xE8) && patchCall(0x005E1D33, 0x005FE240, (void*)noHouseHook, 0xE8);
    if (host->sameBytes(0x00584D4F, "\x8B\x01\xFF\x10\x8B\x48\x10", 7)) {
        u8 c[7] = { 0xE8, 0, 0, 0, 0, 0x66, 0x90 }; AT(c, 1, u32) = (u32)soundStub - (0x00584D4F + 5); ok &= host->writeCode(0x00584D4F, c, 7);
    } else host->log("better_ai", "WARNING: no guard for sounds without an owner, game code differs");
    if (C.expand) ok &= patchCall(0x0060409A, 0x006111B0, (void*)expeditionHook, 0xE8);
    ok &= patchCall(0x006085D2, 0x005FF860, (void*)noAreaHook, 0xE8);
    ok &= patchCall(0x005E1D77, 0x005E1C60, (void*)edgeHook, 0xE8) && patchCall(0x005E1ED7, 0x005E1C60, (void*)edgeHook, 0xE8) && patchCall(0x005E203C, 0x005E1C60, (void*)edgeHook, 0xE8) && patchCall(0x005E22D4, 0x005E1C60, (void*)edgeHook, 0xE8) && patchCall(0x005E23EE, 0x005E1C60, (void*)edgeHook, 0xE8);
    if (C.attack) ok &= patchCall(0x00610A1C, 0x006120C0, (void*)attackHook, 0xE9) && patchCall(0x00610A13, 0x00613FA0, (void*)chooseHook, 0xE8);
    if (C.attack) ok &= sendMore();
    if (opponent) { opponent = addOpponent(); host->log("better_ai", opponent ? "learned opponent: 4th choice in the menu" : "WARNING: no learned opponent, game code differs"); }
    // A bug of the original game: the search for the ground under an object also reads the row above the last one. An object at the
    // upper edge of a large map then crashes the game. The loop ends one row earlier now, as it does for the columns.
    if (host->sameBytes(0x00576EE7, "\x0F\x8F\xEB\x00\x00\x00", 6) && host->sameBytes(0x00576FD2, "\x0F\x8E\x18\xFF\xFF\xFF", 6)) {
        host->writeCode(0x00576EE8, "\x8D", 1); host->writeCode(0x00576FD3, "\x8C", 1);
    } else host->log("better_ai", "WARNING: no correction for the upper edge of the map, game code differs");
    host->onFrame(frame);
    wsprintfA(t, "%s, check code %04X (must be the same for all players in a network game)", ok ? "ready" : "WARNING: not all changes could be made", g_code);
    host->log("better_ai", t);
    return 1;
}
