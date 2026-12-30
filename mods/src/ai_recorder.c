// AI recorder: writes what every computer player owns, wants to build and fails at to bin\s2mods\ai_logs\*.txt, one file
// per game, and shows the game's own hidden AI display on a key. Made for improving the computer player.
// It only reads: nothing in the game changes, so it is also safe when only one player in a network game has it.
// Licence: GPL-3.0-or-later
#include "s2mod.h"
#include "sigs_ai_recorder.h"
S2_RUNTIME

enum {
    GAME_STATS = 0x28, GAME_AI = 0x58, GAME_TURN = GAME_SECONDS,
    PLAYER_STOCK = 0x114, PLAYER_USED = 0x164,
    AI_PLAYERS = 0x10,                                      // eight pointers
    AI_SETTINGS = 0x0C, AI_ACTIVE = 0x10, AI_CONSTRUCTION = 0x1C, AI_CELLS = 0x60, AI_MILITARY = 0x64,
    SET_MODE = 0x20,                                        // 0 safe, 1 normal, 2 aggressive
    CON_CELL_X = 0x18, CON_CELL_Y = 0x1C, CON_BUILDING = 0x2C, CON_PRIO = 0x30, CON_SOURCE = 0x38, CON_STATE = 0x48,
    MIL_TARGET_X = 0x94, MIL_TARGET_Y = 0x98, MIL_TARGET_PLAYER = 0xA4,
    CELL_CIVIL = 0x50, CELL_MILITARY = 0x64, CELL_WAITING = 0xBC,
    SCREEN_VIEWED_PLAYER = O(0x6118, 0x5BE8), DBG_ON = O(0xE8, 0xD0), DBG_SYSTEMS = O(0x1FA, 0x1E2), DBG_CELLS = O(0x1FB, 0x1E3)
};
#define PLAYER(i)       (AT(GAME(), GAME_PLAYERS, u8*) + 4 + (i) * PLAYER_SIZE)
#define GOODS(p, g)     (((int (THISCALL*)(u8*, const u32*))0x004621E0)((p) + PLAYER_STOCK, (g)))
#define AI_DISPLAY_CALL 0x004923C0u
#define AI_DISPLAY      0x004E4360u
#define MAX_JOBS        300
#define LIMIT           (30u * 1024 * 1024)

typedef struct { int player; u32 building; int source, tries, done, noGoods, noPlace, prio, x, y; } Job;
static Job g_job[MAX_JOBS]; static int g_jobs;
static struct { u32 building; int source, state, x, y, target; } g_last[8];
static const S2Host* g_host;
static HANDLE g_file = INVALID_HANDLE_VALUE; static DWORD g_bytes, g_next, g_start;
static u8* g_lastWorld; static int g_view, g_key, g_down, g_seconds, g_record, g_gameSeconds; static float g_nextGame;

static const char* const SOURCE[10] = { "?", "depot", "needs", "military", "forester", "catapult", "clearing", "harbor", "ship", "hunter" };
static const char* const MODE[3] = { "safe", "normal", "aggressive" };
static const struct { const char* name; u32 id; } GOOD[4] = { { "wood", 0xCD6EC133 }, { "boards", 0xC5C945A3 }, { "stone", 0x55E952D3 }, { "coins", GOOD_COIN } };

static void put(const char* s, int n) {
    DWORD w;
    if (g_file == INVALID_HANDLE_VALUE || g_bytes > LIMIT) return;
    WriteFile(g_file, s, n, &w, NULL); g_bytes += n;
}
static void name(char* out, u32 id) {                       // the building's name as the game's scripts call it
    u8* t = TYPE_BY_ID(&id);
    if (t && AT(t, TYPE_ID, u32) == id) {
        GameString* s = (GameString*)(t + TYPE_NAME); const char* c = s->cap >= 16 ? s->u.ptr : s->u.buf;
        if (s->size > 0 && s->size < 40) { lstrcpynA(out, c, s->size + 1); return; }
    }
    wsprintfA(out, "%08X", id);
}
static u8* ai(int i) {                                      // NULL: no computer player with this number
    u8* sys = AT(GAME(), GAME_AI, u8*); u8* a = sys ? AT(sys, AI_PLAYERS + i * 4, u8*) : NULL;
    return a && AT(a, AI_ACTIVE, u8) ? a : NULL;
}
static int listSize(const u8* p, int at) { return AT(p, at, u32) ? (int)(AT(p, at + 4, u32) - AT(p, at, u32)) >> 2 : 0; }

// ---- what gets built, by everybody ----
// One line when a building site appears, is finished or is gone, for the person too: the pace of a good game to compare with.
#define MAX_SEEN 2000
static struct { u32 id, type; float since; short x, y; u8 player, done, there; } g_seen[MAX_SEEN]; static float g_nextLook;

static void openLog(void) {
    WCHAR path[MAX_PATH + 60]; SYSTEMTIME t; char b[600]; int n;
    if (g_file != INVALID_HANDLE_VALUE) { CloseHandle(g_file); g_file = INVALID_HANDLE_VALUE; }
    g_jobs = 0; g_bytes = 0; g_next = 0; g_nextLook = 0.0f; memset(g_seen, 0, sizeof(g_seen)); g_start = GetTickCount(); memset(g_last, 0, sizeof(g_last));
    for (int i = 0; i < 8; i++) g_last[i].target = -1;
    lstrcpyW(path, g_host->modDir); lstrcatW(path, L"ai_logs"); CreateDirectoryW(path, NULL);
    GetLocalTime(&t);
    wsprintfW(path + lstrlenW(path), L"\\ai_%04d%02d%02d_%02d%02d%02d.txt", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    g_file = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
    if (g_file == INVALID_HANDLE_VALUE) { g_host->log("ai_recorder", "cannot write to ai_logs"); return; }
    n = wsprintfA(b, "S2 AI log 3, one line per event\r\n"
        "status: player, civil and military buildings, soldiers per rank in military buildings, goods, statistics 0..7 (4 = military strength)\r\n"
        "orders: what the AI tried to build since the last report and how it ended\r\n");
    put(b, n);
}

static Job* job(int player, u32 building, int source) {
    for (int i = 0; i < g_jobs; i++) if (g_job[i].player == player && g_job[i].building == building && g_job[i].source == source) return &g_job[i];
    if (g_jobs == MAX_JOBS) return NULL;
    Job* j = &g_job[g_jobs++]; memset(j, 0, sizeof(*j)); j->player = player; j->building = building; j->source = source;
    return j;
}

static int stamp(char* b) {
    DWORD s = (GetTickCount() - g_start) / 1000; u8* time = GAME_TIME();
    int g = (int)AT(GAME(), GAME_TURN, float);                  // seconds of game time
    return wsprintfA(b, "%02d:%02d:%02d game=%d:%02d:%02d speed=%d ", (int)(s / 3600), (int)(s / 60 % 60), (int)(s % 60), g / 3600, g / 60 % 60, g % 60, time ? (int)AT(time, 0x48, float) : 0);
}

static void watch(int i, u8* a) {                           // follows the building order the AI is working on
    u8* c = AT(a, AI_CONSTRUCTION, u8*); char b[300], t[48]; int n;
    if (c) {
        u32 building = AT(c, CON_BUILDING, u32); int source = AT(c, CON_SOURCE, int), state = building == 0xFFFFFFFF ? 0 : AT(c, CON_STATE, int), x = AT(c, CON_CELL_X, int), y = AT(c, CON_CELL_Y, int);
        int fresh = building != g_last[i].building || source != g_last[i].source || x != g_last[i].x || y != g_last[i].y;
        if (state >= 1 && state <= 6 && (fresh || state != g_last[i].state)) {
            Job* j = job(i, building, source);
            if (j) {
                if (fresh || state < g_last[i].state) j->tries++;
                j->prio = AT(c, CON_PRIO, int); j->x = x; j->y = y;
            }
        }
        g_last[i].building = building; g_last[i].source = source; g_last[i].state = state; g_last[i].x = x; g_last[i].y = y;
    }
    u8* m = AT(a, AI_MILITARY, u8*);
    if (m) {
        int target = AT(m, MIL_TARGET_X, int) >= 0 ? AT(m, MIL_TARGET_PLAYER, int) : -1;
        if (target != g_last[i].target) {
            n = stamp(b);
            if (target >= 0) wsprintfA(t, "%d at cell %d,%d", target, AT(m, MIL_TARGET_X, int), AT(m, MIL_TARGET_Y, int)); else lstrcpyA(t, "none");
            put(b, n += wsprintfA(b + n, "target: P%d -> %s\r\n", i, t));
            g_last[i].target = target;
        }
    }
}

// The results last only for a moment, so they are taken down right after the AI's own step.
static void THISCALL stepHook(u8* s) {
    ((void (THISCALL*)(u8*))0x0060DCA0)(s);
    u8* c = s - 0x3C; int state = AT(c, CON_STATE, int); u8* a = AT(c, 4, u8*); u8* pl = a ? AT(a, 4, u8*) : NULL;
    if (state < 4 || state > 6 || !pl) return;
    Job* j = job(AT(pl, PLAYER_INDEX, int), AT(c, CON_BUILDING, u32), AT(c, CON_SOURCE, int));
    if (!j) return;
    if (state == 4) j->noGoods++; else if (state == 5) j->noPlace++; else j->done++;
    j->prio = AT(c, CON_PRIO, int); j->x = AT(c, CON_CELL_X, int); j->y = AT(c, CON_CELL_Y, int);
}

static void buildings(u8* w) {                              // how many of each kind everybody has, building sites included
    static struct { u32 type; int n; } k[60]; char b[1024], t[48];
    for (int i = 0; i < 8; i++) {
        u8* pl = PLAYER(i); int kinds = 0, ships = 0, sites = 0, n;
        if (!AT(pl, PLAYER_USED, u8)) continue;
        for (u8** p = AT(w, 0x08, u8**); p != AT(w, 0x0C, u8**); p++) {
            if (AT(*p, B_PLAYER, u8*) != pl) continue;
            sites += AT(*p, B_WORK_A, float) > 0.0f || AT(*p, B_WORK_B, float) > 0.0f;
            u32 type = AT(AT(*p, B_TYPE, u8*), TYPE_ID, u32); int q = 0;
            while (q < kinds && k[q].type != type) q++;
            if (q == kinds) { if (kinds == 60) continue; k[kinds].type = type; k[kinds++].n = 0; }
            k[q].n++;
        }
        u8* fleet = AT(GAME(), 0x4C, u8*);
        if (fleet) for (u8** p = AT(fleet, 0x18, u8**); p != AT(fleet, 0x1C, u8**); p++) ships += AT(*p, 4, u8*) == pl;
        n = stamp(b); n += wsprintfA(b + n, "buildings: P%d ships=%d sites=%d", i, ships, sites);
        for (int q = 0; q < kinds && n < 900; q++) { name(t, k[q].type); n += wsprintfA(b + n, ", %s=%d", t, k[q].n); }
        n += wsprintfA(b + n, "\r\n"); put(b, n);
    }
}

static void event(int i, const char* what) {
    char b[200], t[48]; int n = stamp(b); name(t, g_seen[i].type);
    put(b, n + wsprintfA(b + n, "%s: P%d %s at %d,%d after %d s\r\n", what, g_seen[i].player, t, g_seen[i].x, g_seen[i].y, (int)(AT(GAME(), GAME_TURN, float) - g_seen[i].since)));
}
static void look(u8* w) {
    float now = AT(GAME(), GAME_TURN, float);
    for (int i = 0; i < MAX_SEEN; i++) g_seen[i].there = 0;
    for (u8** p = AT(w, 0x08, u8**); p != AT(w, 0x0C, u8**); p++) {
        u8* o = AT(*p, B_PLAYER, u8*); u32 id = AT(*p, B_ID_LO, u32); int spare = -1, i;
        if (!o || !id) continue;
        int done = AT(*p, B_WORK_A, float) <= 0.0f && AT(*p, B_WORK_B, float) <= 0.0f;
        for (i = 0; i < MAX_SEEN && g_seen[i].id != id; i++) if (!g_seen[i].id && spare < 0) spare = i;
        if (i == MAX_SEEN) {
            if ((i = spare) < 0) return;
            g_seen[i].id = id; g_seen[i].type = AT(AT(*p, B_TYPE, u8*), TYPE_ID, u32); g_seen[i].since = now; g_seen[i].done = 0;
            g_seen[i].x = (short)AT(*p, B_POS, int); g_seen[i].y = (short)AT(*p, B_POS + 4, int); g_seen[i].player = (u8)AT(o, PLAYER_INDEX, int);
            if (!done) event(i, "site");
        }
        if (g_seen[i].player != (u8)AT(o, PLAYER_INDEX, int)) { event(i, "taken over from"); g_seen[i].player = (u8)AT(o, PLAYER_INDEX, int); event(i, "taken over by"); }
        g_seen[i].there = 1;
        if (done && !g_seen[i].done) { g_seen[i].done = 1; event(i, "built"); }
    }
    for (int i = 0; i < MAX_SEEN; i++) if (g_seen[i].id && !g_seen[i].there) { event(i, g_seen[i].done ? "gone" : "site gone"); g_seen[i].id = 0; }
}
// Where the soldiers are: every military building with its distance to the nearest enemy and its soldiers per rank.
static void garrisons(u8* w) {
    char b[1024];
    for (int k = 0; k < 8; k++) {
        u8* pl = PLAYER(k); int n = 0;
        if (!AT(pl, PLAYER_USED, u8)) continue;
        for (u8** p = AT(w, WORLD_MIL_BEGIN, u8**); p != AT(w, WORLD_MIL_END, u8**); p++) {
            if (AT(*p, B_PLAYER, u8*) != pl || AT(*p, B_WORK_A, float) > 0.0f || AT(*p, B_WORK_B, float) > 0.0f) continue;
            if (!n) { n = stamp(b); n += wsprintfA(b + n, "garrisons: P%d", k); }
            n += wsprintfA(b + n, " %d,%d:enemy=%d:%d/%d/%d/%d/%d", AT(*p, B_POS, int), AT(*p, B_POS + 4, int), AT(*p, B_ENEMY_DIST, int), RANK_COUNT(*p, 0), RANK_COUNT(*p, 1), RANK_COUNT(*p, 2), RANK_COUNT(*p, 3), RANK_COUNT(*p, 4));
            if (n > 900) { n += wsprintfA(b + n, "\r\n"); put(b, n); n = 0; }
        }
        if (n) { n += wsprintfA(b + n, "\r\n"); put(b, n); }
    }
}

static void report(u8* w) {
    char b[1024], t[48]; int n, rank[8][5], mil[8], linked[8], full[8];
    memset(rank, 0, sizeof(rank)); memset(mil, 0, sizeof(mil)); memset(linked, 0, sizeof(linked)); memset(full, 0, sizeof(full));
    for (u8** p = AT(w, WORLD_MIL_BEGIN, u8**); p != AT(w, WORLD_MIL_END, u8**); p++) {
        u8* o = AT(*p, B_PLAYER, u8*); int k = o ? AT(o, PLAYER_INDEX, int) : -1;
        if (k < 0 || k > 7 || AT(*p, B_WORK_A, float) > 0.0f || AT(*p, B_WORK_B, float) > 0.0f) continue;
        mil[k]++; full[k] += AT(*p, B_COINS_ON, u8) != 0;
        linked[k] += (int)(AT(*p, B_SOLDIERS_END, u32) - AT(*p, B_SOLDIERS_BEGIN, u32)) >> 2;
        for (int r = 0; r < 5; r++) rank[k][r] += RANK_COUNT(*p, r);
    }
    for (int i = 0; i < 8; i++) {
        u8* pl = PLAYER(i); u8* a = ai(i);
        if (!AT(pl, PLAYER_USED, u8)) continue;
        n = stamp(b); n += wsprintfA(b + n, "status: P%d ", i);
        if (a) {
            u8* set = AT(a, AI_SETTINGS, u8*); int mode = set ? AT(set, SET_MODE, int) : -1, civil = 0, military = 0, cells = 0, waiting = 0;
            u8* cs = AT(a, AI_CELLS, u8*);
            if (cs && AT(cs, 0x10, u8**)) for (u8** c = AT(cs, 0x10, u8**); c != AT(cs, 0x14, u8**); c++) {
                cells++; civil += listSize(*c, CELL_CIVIL); military += listSize(*c, CELL_MILITARY); waiting += AT(*c, CELL_WAITING, u8) != 0;
            }
            GameString* p = set ? (GameString*)(set + 4) : NULL; char profile[24] = "?";
            if (p && p->size > 0 && p->size < 24) lstrcpynA(profile, p->cap >= 16 ? p->u.ptr : p->u.buf, p->size + 1);
            n += wsprintfA(b + n, "ai=%s profile=%d:%s cells=%d waiting=%d civil=%d planned_military=%d ", mode >= 0 && mode < 3 ? MODE[mode] : "?", set ? AT(set, 0, int) : -1, profile, cells, waiting, civil, military);
        } else n += wsprintfA(b + n, "human ");
        n += wsprintfA(b + n, "military=%d coins_on=%d soldiers=%d ranks=%d/%d/%d/%d/%d", mil[i], full[i], linked[i], rank[i][0], rank[i][1], rank[i][2], rank[i][3], rank[i][4]);
        for (int g = 0; g < 4; g++) n += wsprintfA(b + n, " %s=%d", GOOD[g].name, GOODS(pl, &GOOD[g].id));
        u8* stats = AT(GAME(), GAME_STATS, u8*);
        if (stats) {
            u8* s = stats + 0x20 + i * 0x17C;
            n += wsprintfA(b + n, " stats=");
            for (int k = 0; k < 8; k++) {
                int* from = AT(s, k * 16 + 0x0C, int*); int* to = AT(s, k * 16 + 0x10, int*);
                n += wsprintfA(b + n, k ? "/%d" : "%d", from && to > from ? to[-1] : 0);
            }
        }
        n += wsprintfA(b + n, "\r\n"); put(b, n);
    }
    for (int i = 0; i < g_jobs; i++) {
        Job* j = &g_job[i];
        if (!j->tries && !j->done && !j->noGoods && !j->noPlace) continue;
        name(t, j->building); n = stamp(b);
        n += wsprintfA(b + n, "orders: P%d %s from=%s tries=%d done=%d no_goods=%d no_place=%d prio=%d last_cell=%d,%d\r\n", j->player, t,
                       j->source > 0 && j->source < 10 ? SOURCE[j->source] : "?", j->tries, j->done, j->noGoods, j->noPlace, j->prio, j->x, j->y);
        put(b, n);
    }
    g_jobs = 0;
    static int turn; if (!(turn & 1)) buildings(w);
    if (!(turn++ & 7)) garrisons(w);
}

// ---- the game's own AI display ----
// It is complete in this version, but its button is hidden and it always shows the local player. For the time of the
// call it gets the chosen computer player; afterwards everything is put back.
static void __attribute__((fastcall)) displayHook(u8* d, void* edx) {
    (void)edx;
    void (THISCALL* show)(u8*) = (void (THISCALL*)(u8*))AI_DISPLAY;
    int i = (g_view - 1) / 2; u8* screen = AT(d, 0, u8*);
    if (!g_view || !screen || !GAME() || !AT(GAME(), GAME_PLAYERS, u8*) || !ai(i)) { show(d); return; }
    u8* viewed = AT(screen, SCREEN_VIEWED_PLAYER, u8*); u8 on = AT(d, DBG_ON, u8), sys = AT(d, DBG_SYSTEMS, u8), cells = AT(d, DBG_CELLS, u8);
    AT(screen, SCREEN_VIEWED_PLAYER, u8*) = PLAYER(i); AT(d, DBG_ON, u8) = 1; AT(d, DBG_SYSTEMS, u8) = g_view & 1; AT(d, DBG_CELLS, u8) = !(g_view & 1);
    show(d);
    AT(screen, SCREEN_VIEWED_PLAYER, u8*) = viewed; AT(d, DBG_ON, u8) = on; AT(d, DBG_SYSTEMS, u8) = sys; AT(d, DBG_CELLS, u8) = cells;
}
static void nextView(int off) {
    WCHAR t[80];
    do g_view = off || g_view >= 16 ? 0 : g_view + 1; while (g_view && !ai((g_view - 1) / 2));
    if (g_view) wsprintfW(t, L"AI display: player %d, %s", (g_view - 1) / 2 + 1, g_view & 1 ? L"plans" : L"areas"); else lstrcpyW(t, L"AI display off");
    g_host->toast(t);
}

static void __cdecl frame(void) {
    u8* game = GAME(); u8* w = game ? AT(game, GAME_WORLD, u8*) : NULL;
    int down = (GetAsyncKeyState(g_key) & 0x8000) != 0, pressed = down && !g_down; DWORD pid = 0; HWND h;
    g_down = down;
    if (w && (!AT(game, GAME_PLAYERS, u8*) || !AT(game, GAME_AI, u8*))) return;
    if (w != g_lastWorld) {
        g_lastWorld = w; g_view = 0; g_nextGame = 0.0f;
        if (g_file != INVALID_HANDLE_VALUE) { CloseHandle(g_file); g_file = INVALID_HANDLE_VALUE; }
        g_next = 1;
    }
    if (!w) return;
    if (pressed && (h = GetForegroundWindow()) != NULL && (GetWindowThreadProcessId(h, &pid), pid == GetCurrentProcessId())) nextView(GetAsyncKeyState(VK_SHIFT) & 0x8000);
    if (!g_record) return;
    int any = 0;
    for (int i = 0; i < 8; i++) { u8* a = ai(i); if (a) { if (g_file == INVALID_HANDLE_VALUE && g_next == 1) openLog(); any = 1; watch(i, a); } }
    if (!any && HAS_LOCAL(AT(game, GAME_PLAYERS, u8*))) { if (g_file == INVALID_HANDLE_VALUE && g_next == 1) openLog(); any = 1; }      // a game between people only
    if (any && g_file != INVALID_HANDLE_VALUE && (AT(game, GAME_TURN, float) >= g_nextLook)) { look(w); g_nextLook = AT(game, GAME_TURN, float) + 4.0f; }
    if (any && g_file != INVALID_HANDLE_VALUE && (g_gameSeconds ? g_next == 1 || AT(game, GAME_TURN, float) >= g_nextGame : !g_next || (int)(GetTickCount() - g_next) >= 0)) { report(w); g_next = GetTickCount() + g_seconds * 1000; if (g_next < 2) g_next = 2; g_nextGame = AT(game, GAME_TURN, float) + (float)g_gameSeconds; }
}

__declspec(dllexport) void __cdecl S2AINote(const char* text) {    // a line from another mod, for example why an AI changed its plans
    char b[320]; put(b, wsprintfA(b, "plan: %.280s\r\n", text));
}

__declspec(dllexport) int __cdecl S2ModInit(const S2Host* host) {
    WCHAR v[16]; char t[80]; u8 call[5] = { 0xE8 };
    g_host = host;
    if (host->apiVersion != S2_API_VERSION || !GetPrivateProfileIntW(L"Logs", L"Enabled", 0, host->ini) || !GetPrivateProfileIntW(L"AIRecorder", L"Enabled", 1, host->ini)) return 0;
    for (int i = 0; i < (int)(sizeof(SIGS) / sizeof(SIGS[0])); i++)
        if (!host->sameBytes(SIGS[i].addr, SIGS[i].bytes, SIGS[i].len)) { wsprintfA(t, "game code differs: %s", SIGS[i].name); host->log("ai_recorder", t); return 0; }
    g_record = GetPrivateProfileIntW(L"AIRecorder", L"Log", 1, host->ini);
    g_seconds = GetPrivateProfileIntW(L"AIRecorder", L"Seconds", 15, host->ini);
    if (g_seconds < 1) g_seconds = 1;
    g_gameSeconds = GetPrivateProfileIntW(L"AIRecorder", L"GameSeconds", 0, host->ini);      // for turbo: reports by game time
    GetPrivateProfileStringW(L"AIRecorder", L"DisplayKey", L"F12", v, 16, host->ini);
    g_key = s2_key(v, VK_F12);
    AT(call, 1, u32) = (u32)displayHook - (AI_DISPLAY_CALL + 5);
    if (!host->writeCode(AI_DISPLAY_CALL, call, 5)) return 0;
    AT(call, 1, u32) = (u32)stepHook - (0x00603317 + 5);
    if (g_record && !host->writeCode(0x00603317, call, 5)) return 0;
    host->onFrame(frame);
    host->log("ai_recorder", "ready");
    return 1;
}
