// Mod 1: one key empties all of the player's military buildings, with the game's own command
// "Toggle Moving soldiers out" (0x20010), exactly as the button in the building's window sends it.
// Licence: GPL-3.0-or-later
#include "s2mod.h"
#include "sigs_empty_military.h"
S2_RUNTIME

#define CMD_VTABLE     0x00662FC8
#define CMD_TOGGLE_OUT CMD_NO(0x10)
#define REAR_DISTANCE  24                // the computer player's own limit in this build

typedef struct { u32 vtable, type, senderId, slot, idLo, idHi; } Command;       // as the building window sends it
typedef struct { u32 lo, hi; u8 want, sent; } Item;

#define MAX_ITEMS 4096
static Item g_job[MAX_ITEMS];      static int g_jobCount, g_jobNext;             // switches being changed
static Item g_emptied[MAX_ITEMS];  static int g_emptiedCount;                    // what this mod emptied
static DWORD g_jobStart;
static u8* g_lastWorld;
static const S2Host* g_host;
static int g_key = VK_F11, g_sound = 1, g_keyWasDown;

static void logLine(const char* fmt, int a, int b) {
    char buf[200];
    wsprintfA(buf, fmt, a, b);
    g_host->log("empty_military", buf);
}

static void beep(UINT kind) { if (g_sound) MessageBeep(kind); }

// NULL unless a game with a local player is running
static u8* world(int* player) {
    u8* game = GAME();
    if (!game) return NULL;
    u8* w = AT(game, GAME_WORLD, u8*); u8* pm = AT(game, GAME_PLAYERS, u8*);
    if (!w || !pm || !NET() || !HAS_LOCAL(pm)) return NULL;
    *player = AT(LOCAL_PLAYER(pm), PLAYER_INDEX, int);
    return w;
}

// same filter as the computer player's garrison routine: finished, no headquarters or harbour
static int usable(u8* b, int player) {
    if (!b || !AT(b, B_PLAYER, u8*) || !AT(b, B_TYPE, u8*)) return 0;
    if (AT(AT(b, B_PLAYER, u8*), PLAYER_INDEX, int) != player) return 0;
    if (AT(AT(b, B_TYPE, u8*), TYPE_IS_DEPOT, u8)) return 0;
    return !(AT(b, B_WORK_A, float) > 0.0f) && !(AT(b, B_WORK_B, float) > 0.0f);
}

static u8* find(u8* w, const Item* it) {
    UniqueId id = { 0, 0, it->lo, it->hi };
    return FIND_BUILDING(w, &id);
}

static void addJob(u32 lo, u32 hi, u8 want) {
    if (g_jobCount >= MAX_ITEMS) return;
    Item* i = &g_job[g_jobCount++];
    i->lo = lo; i->hi = hi; i->want = want; i->sent = 0;
}

static void startJob(void) { g_jobNext = 0; g_jobStart = GetTickCount(); }

static void collect(u8* w, int player, u8 want, int rearOnly) {
    u8** p = AT(w, WORLD_MIL_BEGIN, u8**); u8** e = AT(w, WORLD_MIL_END, u8**);
    for (; p != e; p++) {
        u8* b = *p;
        if (!usable(b, player) || AT(b, B_MOVE_OUT, u8) == want) continue;
        if (rearOnly && AT(b, B_ENEMY_DIST, int) <= REAR_DISTANCE) continue;
        addJob(AT(b, B_ID_LO, u32), AT(b, B_ID_HI, u32), want);
    }
}

static void onKey(u8* w, int player, int shift, int ctrl) {
    if (g_jobCount) { logLine("key ignored: the last change is still running", 0, 0); return; }
    if (ctrl) {                                          // man everything again
        collect(w, player, 0, 0);
        g_emptiedCount = 0;
        logLine("man all: %d buildings", g_jobCount, 0);
    } else {
        if (!shift) {                                    // second press: undo what this mod emptied
            for (int i = 0; i < g_emptiedCount; i++) {
                u8* b = find(w, &g_emptied[i]);
                if (usable(b, player) && AT(b, B_MOVE_OUT, u8)) addJob(g_emptied[i].lo, g_emptied[i].hi, 0);
            }
        }
        if (g_jobCount) {
            g_emptiedCount = 0;
            logLine("man again: %d buildings", g_jobCount, 0);
        } else {
            if (!shift) g_emptiedCount = 0;
            collect(w, player, 1, shift);
            for (int i = 0; i < g_jobCount && g_emptiedCount < MAX_ITEMS; i++) g_emptied[g_emptiedCount++] = g_job[i];
            logLine(shift ? "empty rear: %d buildings" : "empty all: %d buildings", g_jobCount, 0);
        }
    }
    if (g_jobCount) { startJob(); beep(MB_OK); } else beep(MB_ICONHAND);
}

static int sendToggle(const Item* it) {
    u8* n = NET();
    Command c;
    c.vtable = CMD_VTABLE; c.type = CMD_TOGGLE_OUT;
    c.slot = NET_SLOT(n); c.senderId = NET_SENDER_ID(n);
    c.idLo = it->lo; c.idHi = it->hi;
    return NET_SEND(n, &c) != 0;
}

static void runJob(u8* w, int player) {
    for (int k = 0; k < 2 && g_jobNext < g_jobCount; k++) {              // two commands a frame
        Item* it = &g_job[g_jobNext];
        u8* b = find(w, it);
        if (usable(b, player) && AT(b, B_MOVE_OUT, u8) != it->want) {
            if (!sendToggle(it)) return;                                 // the game takes no commands now: try next frame
            it->sent = 1;
        }
        g_jobNext++;
    }
    if (g_jobNext < g_jobCount) return;
    int open = 0, done = 0;                                              // wait until the game has carried them out
    for (int i = 0; i < g_jobCount; i++) {
        u8* b = find(w, &g_job[i]);
        if (g_job[i].sent && usable(b, player)) { if (AT(b, B_MOVE_OUT, u8) != g_job[i].want) open++; else done++; }
    }
    if (open && GetTickCount() - g_jobStart < 120000) return;
    logLine("done: %d switched, %d without effect", done, open);
    g_jobCount = 0;
}

static int foreground(void) {
    DWORD pid = 0; HWND h = GetForegroundWindow();
    if (!h) return 0;
    GetWindowThreadProcessId(h, &pid);
    return pid == GetCurrentProcessId();
}

// once per frame from the game's main loop, between two frames
static void __cdecl frame(void) {
    int down = (GetAsyncKeyState(g_key) & 0x8000) != 0;
    int pressed = down && !g_keyWasDown;
    g_keyWasDown = down;
    int player = -1;
    u8* w = world(&player);
    if (w != g_lastWorld) { g_lastWorld = w; g_jobCount = g_emptiedCount = 0; }
    if (!w) return;
    if (pressed && foreground())
        onKey(w, player, GetAsyncKeyState(VK_SHIFT) & 0x8000, GetAsyncKeyState(VK_CONTROL) & 0x8000);
    if (g_jobCount) runJob(w, player);
}

__declspec(dllexport) int __cdecl S2ModInit(const S2Host* host) {
    WCHAR v[16];
    g_host = host;
    if (host->apiVersion != S2_API_VERSION || !GetPrivateProfileIntW(L"EmptyMilitary", L"Enabled", 1, host->ini)) return 0;
    for (int i = 0; i < (int)(sizeof(SIGS) / sizeof(SIGS[0])); i++)
        if (!host->sameBytes(SIGS[i].addr, SIGS[i].bytes, SIGS[i].len)) { logLine("game code differs (check %d)", i, 0); return 0; }
    g_sound = GetPrivateProfileIntW(L"EmptyMilitary", L"Sound", 1, host->ini);
    GetPrivateProfileStringW(L"EmptyMilitary", L"Key", L"F11", v, 16, host->ini);
    g_key = s2_key(v, VK_F11);
    logLine("ready on F%d (Shift: only far from enemies, Ctrl: man all)", g_key - VK_F1 + 1, 0);
    host->onFrame(frame);
    return 1;
}
