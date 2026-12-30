// Mod: the lookout tower gets a job. It no longer widens the view; it costs 4 boards and 4 stones, and its owner chooses
// one of three orders for the land around it (10 fields, scouting 17):
//   Defence  - own soldiers there have one more life while they are on their own land; their rank stays the same
//   Guidance - own catapults that stand there hit as if their target were at half the distance
//   Scouting - shows how many soldiers of which rank sit in the enemy buildings there
// A new order starts to work after 3 minutes of the game. Towers of one player stand at least 17 fields apart. Where the
// ranges of two of them overlap, the land belongs to the older one, as with borders: the younger one does nothing there.
// Scouting only looks and strengthens nobody: it overlaps with everything.
// Catapults aim at towers too; the second hit brings one down and most of the material is lost.
//
// Order, time and hits lie in five numbers that every building saves with the game and that only the headquarters uses
// (its reserve of soldiers). The order travels as the game's coin command with a marked building number, see urgent.c.
// This changes the rules: all players of a network game need the same version of this mod.
// Licence: GPL-3.0-or-later
#include "panel.h"
#include "under.h"
#include "sigs_tower.h"
S2_RUNTIME

#define T_TOWER    0x281F0783u
#define T_CATAPULT 0xA1445EF3u
#define G_BOARDS   0xC5C945A3u
#define G_STONE    0x55E952D3u
#define T_HEADQUARTERS 0xF6E26CB3u
#define STOCK_OF_DEPOT(b, g) (((int (THISCALL*)(u8*, const u32*))0x004621E0)((b) + B_DEPOT_STOCK, (g)))
#define APART      17                                   // the light blue line: from here on the next own tower may stand
#define WAIT       180.0f                               // seconds of the game until a new order works
#define HITS       2
#define BOARDS     4
#define STONES     4
#define CMD_VTABLE 0x00662FC8
#define CMD_COINS  CMD_NO(0x0C)
#define MARK       0x5A5C0000u                          // in the upper half of the building number; 5A5A and 5A5B are taken
#define MAP_W      (*(int*)0x006C0BF0)
#define MAP_H      (*(int*)0x006C0BF4)
#define NOW()      AT(GAME(), GAME_SECONDS, float)
#define DISTANCE(a, b) (((int (THISCALL*)(const int*, const int*))0x00539150)((a), (b)))
#define STEP(p, dir)   (((void (THISCALL*)(int*, int, int, int))0x00539240)((p), (dir), 1, 0))
#define IS_ENEMY(p, q) (((int (THISCALL*)(u8*, u8*))0x00454A00)((p), (q)) & 0xFF)
#define B_MANNED   0x308                                // u8: its people have arrived
#define T_ORDER(b) AT(b, 0x3C8, int)
#define T_READY(b) AT(b, 0x3CC, float)
#define T_HITS(b)  AT(b, 0x3D0, int)
#define S_PLAYER   0x2C                                 // of a soldier
#define S_FIELD(s) ((const int*)(AT(s, 0x54, u8*) + 0x12C))
#define S_LIVES    0x248
#define EACH(b, w) for (u8** b = AT(w, 0x08, u8**); b != AT(w, 0x0C, u8**); b++)
enum { DEFENCE, GUIDANCE, SCOUTING, ORDERS };
static const int REACH[ORDERS] = { 10, 10, APART };     // fields around the tower; a scout sees as far as the light blue line
typedef struct { u32 vtable, type, senderId, slot, idLo, idHi; } Command;

static const S2Host* g_host; static u8* g_ruin; static int g_log, g_saved;
static void note(const char* f, int a, int b, int c) { char t[160]; if (!g_log) return; wsprintfA(t, f, a, b, c); g_host->log("tower", t); }

// ---- the towers ----
static int isTower(const u8* b) { return AT(b, B_TYPE, u8*) && AT(AT(b, B_TYPE, u8*), TYPE_ID, u32) == T_TOWER; }
static int isBuilt(const u8* b) { return AT(b, B_WORK_A, float) <= 0.0f && AT(b, B_WORK_B, float) <= 0.0f; }
static int older(const u8* a, const u8* b) { u32 p = AT(a, B_ID_HI, u32), q = AT(b, B_ID_HI, u32); return p != q ? p < q : AT(a, B_ID_LO, u32) < AT(b, B_ID_LO, u32); }
static u8* closest(u8* w, const u8* pl, const int* at, const u8* but, int only, int* dist) {       // the player's nearest tower or site of one; only: older than `but` and built
    u8* r = NULL; EACH(b, w) if (*b != but && AT(*b, B_PLAYER, u8*) == pl && isTower(*b) && (!only || (isBuilt(*b) && older(*b, but)))) { int d = DISTANCE(at, &AT(*b, B_POS, int)); if (!r || d < *dist) { r = *b; *dist = d; } }
    return r;
}
static int inShadow(u8* w, u8* b) { int d; return closest(w, AT(b, B_PLAYER, u8*), &AT(b, B_POS, int), b, 1, &d) && d < APART; }       // old games: the older tower counts
static int works(u8* w, u8* b) { return isTower(b) && isBuilt(b) && AT(b, B_MANNED, u8) && NOW() >= T_READY(b) && !inShadow(w, b); }
static int reach(const u8* b) { int o = T_ORDER(b); return REACH[o >= 0 && o < ORDERS ? o : DEFENCE]; }
static int covers(const u8* b, const int* at) { return DISTANCE(at, &AT(b, B_POS, int)) <= reach(b); }
static int before(u8* w, u8* o, u8* b) {                // o is an older working tower of the same player and both strengthen something: a scout only looks, so it takes nothing and loses nothing
    return o != b && AT(o, B_PLAYER, u8*) == AT(b, B_PLAYER, u8*) && isTower(o) && T_ORDER(o) != SCOUTING && T_ORDER(b) != SCOUTING && older(o, b) && works(w, o);
}
static int holds(u8* w, u8* b, const int* at) {         // the field is in the tower's range, and no older one has it: so one bonus at most on every field, whatever the orders are
    if (!covers(b, at)) return 0;
    EACH(o, w) if (before(w, *o, b) && covers(*o, at)) return 0;
    return 1;
}
static u8* helper(const u8* pl, const int* at, int order) {
    u8* w = AT(GAME(), GAME_WORLD, u8*);
    EACH(b, w) if (AT(*b, B_PLAYER, u8*) == pl && isTower(*b) && T_ORDER(*b) == order && covers(*b, at) && works(w, *b) && holds(w, *b, at)) return *b;
    return NULL;
}

__declspec(dllexport) int __cdecl S2TowerHelps(const u8* pl, const int* at, int order) { return helper(pl, at, order) != NULL; }       // for tests and other mods

// ---- defence ----
static int ownLand(const u8* pl, const int* p) { const int* owner = AT(AT(AT(GAME(), 0x34, u8*), 0x1C, u8*), 0x14, int*); return p[0] >= 0 && p[1] >= 0 && p[0] < MAP_W && p[1] < MAP_H && owner[p[1] * MAP_W + p[0]] == AT(pl, PLAYER_INDEX, int); }
static int defends(const u8* s) {
    const u8* pl = AT(s, S_PLAYER, u8*); const int* p = S_FIELD(s); if (!ownLand(pl, p)) return 0;
    return helper(pl, p, DEFENCE) != NULL;
}
// One more life: the last whole one goes down to a half instead of nothing. The half is saved with the game and heals as usual.
// So a half counts as one life anywhere, and whole lives count one more while the soldier is helped: what the game shows says so too.
static float shownLives(const u8* s) { float v = AT(s, S_LIVES, float); if (v <= 0) return v; int whole = (int)v; return (float)(defends(s) || v > whole ? whole + 1 : whole); }
static float mostLives(const u32* good) { return ((float (THISCALL*)(u8*, const u32*))0x0043D320)(((u8* (*)(void))0x00435C70)() + 0xAC, good); }
u32 __cdecl __attribute__((used)) shownC(const u8* s) { union { float f; u32 u; } v = { shownLives(s) }; return v.u; }
float __cdecl __attribute__((used)) mostC(const u32* good, const u8* s) { return mostLives(good) + (AT(s, S_LIVES, float) > 0 && defends(s) ? 1.0f : 0.0f); }
// "name (lives/most)" in the hint of a soldier on the map and in the window of a military building; the soldier is in edi
extern void livesOnMap(void), livesInWindow(void), livesMost(void);
__asm__(".globl _livesOnMap\n_livesOnMap:\n pushl %eax\n pushl %edx\n pushl %edi\n call _shownC\n addl $4, %esp\n movl %eax, %ecx\n popl %edx\n popl %eax\n ret\n"
        ".globl _livesInWindow\n_livesInWindow:\n pushl %eax\n pushl %ecx\n pushl %edi\n call _shownC\n addl $4, %esp\n movl %eax, %edx\n popl %ecx\n popl %eax\n ret\n"
        ".globl _livesMost\n_livesMost:\n movl 4(%esp), %eax\n pushl %edi\n pushl %eax\n call _mostC\n addl $8, %esp\n ret $4\n");
__declspec(dllexport) int __cdecl S2TowerLives(const u8* s, int* most) { *most = (int)mostC(&AT(s, 0x58, u32), s); return (int)shownLives(s); }       // for tests
static int g_won[9], g_lost[9];                         // for the log: fights of helped defenders, by how many ranks the other one is higher (+4)
static int trueRank(const u8* s) { return ((int (THISCALL*)(u8*, const u32*))0x0043D2C0)(((u8* (*)(void))0x00435C70)() + 0xAC, &AT(s, 0x58, u32)); }
static void fightLog(const u8* dead, const u8* by) {
    int d = defends(dead), b = defends(by), a = trueRank(dead), c = trueRank(by), n; char t[900]; if (d) g_lost[(c - a + 4) % 9]++; else if (b) g_won[(a - c + 4) % 9]++; else return;
    n = wsprintfA(t, "%d s: helped defenders won/lost:", (int)NOW()); for (int i = 0; i < 9; i++) if (g_won[i] + g_lost[i]) n += wsprintfA(t + n, " enemy %d ranks higher %d/%d,", i - 4, g_won[i], g_lost[i]);
    wsprintfA(t + n, " last lives saved %d", g_saved); g_host->log("tower", t);
}
static void THISCALL loseLife(u8* s, u8* by) {
    float was = AT(s, S_LIVES, float); int last = was >= 1.0f && was <= 1.01f;
    if (last && defends(s)) { AT(s, S_LIVES, float) = 0.5f; g_saved++; return; }
    if (g_log && was <= 1.01f) fightLog(s, by);
    ((void (THISCALL*)(u8*, u8*))0x004F65F0)(s, by);
}

// ---- catapults ----
static int THISCALL aim(const int* from, const int* to) {                  // the distance that decides whether a shot hits
    int d = DISTANCE(from, to); const u8* b = (const u8*)from - B_POS; if (!helper(AT(b, B_PLAYER, u8*), from, GUIDANCE)) return d;       // where the catapult stands counts, not the target
    return d / 2;
}
static u8* THISCALL target(u8* w, u8* pl, const int* at, int radius, int skipHome, int anyLand) {
    u8* r = ((u8* (THISCALL*)(u8*, u8*, const int*, int, int, int))0x005E10F0)(w, pl, at, radius, skipHome, anyLand); int best = r ? DISTANCE(&AT(r, B_POS, int), at) : radius + 1;
    EACH(b, w) if (isTower(*b) && isBuilt(*b) && IS_ENEMY(AT(*b, B_PLAYER, u8*), pl)) { int d = DISTANCE(&AT(*b, B_POS, int), at); if (d < best) { best = d; r = *b; } }
    return r;
}
static u8* mine(void) { u8* pm = AT(GAME(), GAME_PLAYERS, u8*); return pm && HAS_LOCAL(pm) ? LOCAL_PLAYER(pm) : NULL; }
// The explorer inside when catapults bring the tower down: in 80 of 100 cases he dies, and his spear is gone with him. Otherwise he walks home as before.
// An explorer still on his way, and one whose tower falls for any other reason, is left to the game.
#define G_EXPLORER 0xA07BF6FEu
#define LOSS       80
#define GAME_RANDOM() (((int (*)(void))0x00460720)())   // the game's own random numbers, the same on every computer of a network game
#define M_GOOD  0x58                                    // of a man: what he is, what he does, the number of the house he works in
#define M_STATE 0x5C
#define M_HOUSE 0xE8
static u8* explorerIn(const u8* b) {
    u8* people = AT(GAME(), 0x0C, u8*); if (!people || !AT(b, B_MANNED, u8)) return NULL;
    for (u8** m = AT(people, 8, u8**); m != AT(people, 0xC, u8**); m++) if (AT(*m, M_GOOD, u32) == G_EXPLORER && AT(*m, M_HOUSE, u32) == AT(b, B_ID_LO, u32) && AT(*m, M_HOUSE + 4, u32) == AT(b, B_ID_HI, u32)) return *m;
    return NULL;
}
static void THISCALL impact(u8* military, u8* by) {
    u8* b = military - B_MILITARY; if (!isTower(b)) { ((void (THISCALL*)(u8*, u8*))0x005EACF0)(military, by); return; }
    int own = AT(b, B_PLAYER, u8*) == mine(), n = ++T_HITS(b); note("tower at %d,%d hit, %d so far", AT(b, B_POS, int), AT(b, B_POS + 4, int), n);
    if (n < HITS) { if (own) g_host->toast(TR(L"A catapult has hit your lookout tower. The next hit brings it down.", L"Katapulta trafiła w twoją wieżę obserwacyjną. Następne trafienie ją zburzy.")); return; }
    u8* man = explorerIn(b); int dies = man && GAME_RANDOM() % 100 < LOSS;
    g_ruin = b; ((void (THISCALL*)(u8*, u8*))0x005EACF0)(military, by); g_ruin = NULL;
    if (dies && (dies = AT(man, M_HOUSE, u32) == 0xFFFFFFFFu && AT(man, M_HOUSE + 4, u32) == 0xFFFFFFFFu)) {                 // the house has let him go
        ((void (THISCALL*)(u8*))0x004F58F0)(man); ((void (THISCALL*)(u8*))0x004F5910)(man);                                // he roams, he dies: the game's own two steps for a man without a home
    }
    note("explorer inside %d, dies %d, state %d", man != NULL, dies, man ? AT(man, M_STATE, int) : -1);
    if (own) g_host->toast(!man ? TR(L"Catapults have destroyed your lookout tower.", L"Katapulty zburzyły twoją wieżę obserwacyjną.") : dies ? TR(L"Catapults have destroyed your lookout tower. The explorer died, his spear is lost.", L"Katapulty zburzyły twoją wieżę obserwacyjną. Zwiadowca zginął, włócznia przepadła.") : TR(L"Catapults have destroyed your lookout tower. The explorer got away.", L"Katapulty zburzyły twoją wieżę obserwacyjną. Zwiadowca ocalał."));
}
static void THISCALL refund(u8* w, u8* b) {                                // what is left for the owner: usually half of the material
    if (b != g_ruin) { ((void (THISCALL*)(u8*, u8*))0x005E4270)(w, b); return; }
    u8 *flag = FLAG_OF(b), *carriers = AT(GAME(), GAME_TRANSPORT, u8*); if (flag && carriers) { WARE_AT_FLAG(carriers, flag, G_BOARDS); WARE_AT_FLAG(carriers, flag, G_STONE); }
}

// ---- building ----
static int THISCALL mayBuild(u8* self, u32 type, const int* at, u8* pl, int a MORE(int b, int c)) {          // when a building command is carried out, on every computer alike
    if (type == T_TOWER) {
        int d; if (closest(AT(GAME(), GAME_WORLD, u8*), pl, at, NULL, 0, &d) && d < APART) {
            WCHAR t[120]; note("tower refused: %d fields from the next", d, 0, 0);
            if (pl == mine()) { wsprintfW(t, TR(L"Too close to another lookout tower: %d fields, %d are needed.", L"Za blisko innej wieży obserwacyjnej: odległość %d, potrzeba co najmniej %d."), d, APART); g_host->toast(t); }
            return 0;
        }
    }
    return ((int (THISCALL*)(u8*, u32, const int*, u8*, int MORE(int, int)))0x00468CF0)(self, type, at, pl, a MORE(b, c));
}
static void price(void) {                                                  // the game has read its tables: other cost, no wider view
    static const u32 id = T_TOWER; u8* t = TYPE_BY_ID(&id); if (!t || AT(t, TYPE_ID, u32) != T_TOWER || AT(t, 0x70, u32) != G_BOARDS) return;
    int n = ((int (THISCALL*)(u8*))0x0043D110)(t + 0x98); u32* first = &AT(t, 0x98 + 8, u32); if (n != 1 || (first[0] != G_BOARDS && first[0] != G_STONE)) return;
    if (first[0] == G_STONE && AT(t, 0x74, int) == BOARDS) return;
    note("cost was %d + %d, view %d", AT(t, 0x74, int), first[1], AT(t, TYPE_VIEW, int));
    AT(t, 0x74, int) = BOARDS; first[0] = G_STONE; first[1] = STONES; AT(t, TYPE_VIEW, int) = 0;
}

// ---- saved games ----
// The game saves a building's military numbers (order, ready, hits) only for real forts. A tower's go into the upper bits of
// another number that is saved for every building: a counter from 0 to 100 at +0x40C. In old saves these bits are 0.
#define B_COUNTER  O(0x40C, 0x408)
static void THISCALL saveBuilding(u8* b, void* stream) {
    int tower = isTower(b), n = AT(b, B_COUNTER, int);
    if (tower) AT(b, B_COUNTER, u32) = (u32)(n & 0xFF) | (u32)(T_ORDER(b) & 3) << 8 | (u32)(T_HITS(b) & 3) << 10 | (u32)(T_READY(b) > 0 ? (int)T_READY(b) : 0) << 12;
    ((void (THISCALL*)(u8*, void*))0x005ED850)(b, stream);
    if (tower) AT(b, B_COUNTER, int) = n;
}
static void THISCALL loadBuilding(u8* b, void* stream) {
    ((void (THISCALL*)(u8*, void*))0x005EDA10)(b, stream); if (!isTower(b)) return;
    u32 v = AT(b, B_COUNTER, u32); AT(b, B_COUNTER, u32) = v & 0xFF; T_ORDER(b) = v >> 8 & 3; T_HITS(b) = v >> 10 & 3; T_READY(b) = (float)(int)(v >> 12);
    if (T_ORDER(b) >= ORDERS) T_ORDER(b) = DEFENCE;
    note("tower loaded: order %d, hits %d, ready at %d s", T_ORDER(b), T_HITS(b), (int)T_READY(b));
}

// ---- orders ----
static void __cdecl command(const u8* c) {
    if (AT(c, CMD_TYPE, u32) != CMD_COINS || (AT(c, CMD_ARGS + 4, u32) & 0xFFFFFFF0) != MARK || !GAME()) return;
    int order = AT(c, CMD_ARGS + 4, u32) & 15; UniqueId id = { 0, 0, AT(c, CMD_ARGS, u32), 0 }; u8* b = FIND_BUILDING(AT(GAME(), GAME_WORLD, u8*), &id);
    if (!b || !isTower(b) || order >= ORDERS || T_ORDER(b) == order) return;
    T_ORDER(b) = order; T_READY(b) = (float)(int)(NOW() + WAIT); note("tower %X: order %d from %d s", id.lo, order, (int)T_READY(b));
}
static void send(u32 lo, int order) { u8* n = NET(); Command c = { CMD_VTABLE, CMD_COINS, NET_SENDER_ID(n), NET_SLOT(n), lo, MARK | (u32)order }; NET_SEND(n, &c); }

#include "tower_ui.h"
static void __cdecl frame(void) { if (GAME()) price(); uFrame(); }
static int call(u32 at, void* to) { u8 c[5] = { 0xE8 }; *(u32*)(c + 1) = (u32)to - (at + 5); return g_host->writeCode(at, c, 5); }
static int call6(u32 at, void* to) { u8 c[6] = { 0xE8, 0, 0, 0, 0, 0x90 }; *(u32*)(c + 1) = (u32)to - (at + 5); return g_host->writeCode(at, c, 6); }      // over an instruction of six bytes
__declspec(dllexport) int __cdecl S2ModInit(const S2Host* host) {
    char t[120]; g_host = host; langInit(host); if (host->apiVersion != S2_API_VERSION || !GetPrivateProfileIntW(L"Lookout", L"Enabled", 1, host->ini)) return 0;
    for (int i = 0; i < (int)(sizeof(SIGS) / sizeof(SIGS[0])); i++)
        if (!host->sameBytes(SIGS[i].addr, SIGS[i].bytes, SIGS[i].len)) { wsprintfA(t, "game code differs: %s", SIGS[i].name); host->log("tower", t); return 0; }
    g_log = GetPrivateProfileIntW(L"Lookout", L"Log", 0, host->ini);
    if (!call(0x005F3467, loseLife) || !call(0x0048F384, livesMost) || !call(0x004A98D3, livesMost) || !call6(0x0048F36A, livesOnMap) || !call6(0x004A98B9, livesInWindow) || !call(0x005ECE91, aim) || !call(0x005ECE53, target)
        || !call(0x005ECF38, impact) || !call(0x005E472A, refund) || !call(0x0061A15A, mayBuild)) return 0;
    static const u32 was[2] = { 0x005ED850, 0x005EDA10 }; u32 now[2] = { (u32)saveBuilding, (u32)loadBuilding };      // the building's own functions for saving and loading
    if (!host->sameBytes(0x00699524, (const u8*)was, 8)) { host->log("tower", "saving is changed by another mod"); return 0; }
    if (!host->writeCode(0x00699524, (const u8*)now, 8)) return 0;
    uInit(host); host->onFrame(frame); host->onCommand(command); host->log("tower", "ready");
    return 1;
}
