// Logger: writes every command the game carries out (of all players, also in a network game) and this player's mouse clicks:
// one file per game, bin\s2mods\ai_logs\commands_*.txt. Games of good players are examples for the AI. It only reads.
// KeepAll = 0: only command_log.txt, for finding out how the game works.
// Licence: GPL-3.0-or-later
#include "s2mod.h"
#include "sigs_command_log.h"
#include "command_names.h"
S2_RUNTIME

#define PACKAGE "1.8.13"
static const S2Host* g_host;
static HANDLE g_file = INVALID_HANDLE_VALUE;
static DWORD g_start, g_bytes;
static int g_clicks, g_down[2], g_perGame; static u8* g_lastWorld;
#define AI_OF(i) (AT(AT(GAME(), 0x58, u8*), AI_PLAYERS + (i) * 4, u8*))
enum { AI_PLAYERS = 0x10, GAME_TURN = GAME_SECONDS };
#define LIMIT (20u * 1024 * 1024)

static int stamp(char* b) {                                // milliseconds since the start of the file, then seconds of the game
    u8* game = GAME(); int t = game && AT(game, GAME_WORLD, u8*) ? (int)(AT(game, GAME_TURN, float) * 10.0f) : 0;
    return g_perGame ? wsprintfA(b, "%9lu  t=%d.%d", GetTickCount() - g_start, t / 10, t % 10) : wsprintfA(b, "%9lu", GetTickCount() - g_start);
}

static void put(const char* s, int n) {
    DWORD w;
    if (g_file == INVALID_HANDLE_VALUE || g_bytes > LIMIT) return;
    WriteFile(g_file, s, n, &w, NULL);
    g_bytes += n;
}

static const char* typeName(u32 id) {
    switch (id) {
    case 0xF6E26CB3: return "Headquarters";
    case 0xA7BBC573: return "Barracks";
    case 0x12E67603: return "Guard House";
    case 0x7D00B493: return "Watchtower";
    case 0x8C137E93: return "Stronghold";
    }
    return NULL;
}

static void __cdecl command(const u8* cmd) {
    u32 c[12]; SIZE_T got = 0; char b[600]; int n;
    memset(c, 0, sizeof(c));
    // commands differ in length: copy safely, never past readable memory
    if (!ReadProcessMemory(GetCurrentProcess(), cmd, c, sizeof(c), &got) &&
        !ReadProcessMemory(GetCurrentProcess(), cmd, c, 24, &got)) return;
    u32 type = c[1];
    if (type == 0x20001) return;                                     // end of a turn: far too many
#ifdef S2_BASE                                             // the base game numbers its commands in another way and has six more, 0x2000F to 0x20014
    u32 k = type - 0x20000; if (k == 0x2F) type = 0x20019; else if (k == 0x30) type = 0x2002B; else if (k >= 0x0F && k <= 0x30) type = k < 0x15 ? 0 : k < 0x1F ? type - 6 : type - 5;
#endif
    const char* name = type > 0x20000 && type - 0x20001 < sizeof(NAMES) / sizeof(NAMES[0]) ? NAMES[type - 0x20001] : "?";
    n = stamp(b); n += wsprintfA(b + n, "  0x%05X %-42s slot %d  args", type, name, (int)c[3]);
    for (int i = 4; i < 12; i++) n += wsprintfA(b + n, " %08X", c[i]);
    u8* game = GAME(); u8* world = game ? AT(game, GAME_WORLD, u8*) : NULL;
    if (world) {                                                     // is the first argument a building's number?
        UniqueId id = { 0, 0, c[4], c[5] };
        u8* bl = FIND_BUILDING(world, &id);
        if (bl && AT(bl, B_TYPE, u8*) && AT(bl, B_PLAYER, u8*)) {
            u32 t = AT(AT(bl, B_TYPE, u8*), TYPE_ID, u32); const char* tn = typeName(t);
            n += wsprintfA(b + n, "  | building %u at %08X, ", c[4], (u32)bl);
            n += tn ? wsprintfA(b + n, "%s", tn) : wsprintfA(b + n, "type %08X", t);
            n += wsprintfA(b + n, ", player %d, enemy distance %d, coins %s, evacuated %s", AT(AT(bl, B_PLAYER, u8*), PLAYER_INDEX, int),
                AT(bl, B_ENEMY_DIST, int), AT(bl, B_COINS_ON, u8) ? "on" : "off", AT(bl, B_MOVE_OUT, u8) ? "yes" : "no");
        }
    }
    b[n++] = '\r'; b[n++] = '\n';
    put(b, n);
}

// One file per game. The heads of two players' files of the same network game differ only in "this player" and the slot:
// "game" is a number made of the size of the map and the headquarters.
static void openGame(u8* game, u8* w) {
    WCHAR path[MAX_PATH + 60]; SYSTEMTIME t; char b[300]; int n, me = -1; u32 h = 2166136261u; u8* pm = AT(game, GAME_PLAYERS, u8*);
    if (g_file != INVALID_HANDLE_VALUE) CloseHandle(g_file);
    g_bytes = 0; g_start = GetTickCount(); GetLocalTime(&t);
    lstrcpyW(path, g_host->modDir); lstrcatW(path, L"ai_logs"); CreateDirectoryW(path, NULL);
    wsprintfW(path + lstrlenW(path), L"\\commands_%04d%02d%02d_%02d%02d%02d.txt", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    g_file = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
    if (g_file == INVALID_HANDLE_VALUE) { g_host->log("command_log", "cannot write to ai_logs"); return; }
    if (HAS_LOCAL(pm)) { u8* pl = LOCAL_PLAYER(pm); if (pl) me = AT(pl, PLAYER_INDEX, int); }
    #define MIX(v) (h = (h ^ (u32)(v)) * 16777619u)
    MIX(*(int*)0x006C0BF0); MIX(*(int*)0x006C0BF4);
    for (u8** p = AT(w, 0x08, u8**); p != AT(w, 0x0C, u8**); p++)
        if (AT(*p, B_TYPE, u8*) && AT(*p, B_PLAYER, u8*) && AT(AT(*p, B_TYPE, u8*), TYPE_ID, u32) == 0xF6E26CB3) { MIX(AT(AT(*p, B_PLAYER, u8*), PLAYER_INDEX, int)); MIX(AT(*p, B_POS, int)); MIX(AT(*p, B_POS + 4, int)); }
    u8* net = NET();
    n = wsprintfA(b, "S2 command log 2, %04d-%02d-%02d %02d:%02d:%02d, pack. " PACKAGE "\r\ngame %08X, map %d x %d, this player P%d, slot %d, starts at %d s\r\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond,
                  h, *(int*)0x006C0BF0, *(int*)0x006C0BF4, me, net ? (int)NET_SLOT(net) : -1, (int)AT(game, GAME_TURN, float));
    put(b, n);
    for (u8** p = AT(w, 0x08, u8**); p != AT(w, 0x0C, u8**); p++) {
        if (!AT(*p, B_TYPE, u8*) || !AT(*p, B_PLAYER, u8*) || AT(AT(*p, B_TYPE, u8*), TYPE_ID, u32) != 0xF6E26CB3) continue;
        int i = AT(AT(*p, B_PLAYER, u8*), PLAYER_INDEX, int);
        if (i >= 0 && i < 8) put(b, wsprintfA(b, "P%d %s, people %d, headquarters at %d,%d\r\n", i, AT(game, 0x58, u8*) && AI_OF(i) && AT(AI_OF(i), 0x10, u8) ? "computer" : "human", AT(AT(*p, B_PLAYER, u8*), PLAYER_TRIBE, int), AT(*p, B_POS, int), AT(*p, B_POS + 4, int)));
    }
    static const char head[] = "times: ms since the start of this file, t = seconds of the game; arguments in hex\r\n"; put(head, sizeof(head) - 1);
}

static void __cdecl frame(void) {
    if (g_perGame) {
        u8* game = GAME(); u8* w = game ? AT(game, GAME_WORLD, u8*) : NULL;
        if (w && (!AT(game, GAME_PLAYERS, u8*) || AT(w, 0x08, u8**) == AT(w, 0x0C, u8**))) w = NULL;      // still loading
        if (w != g_lastWorld) {
            g_lastWorld = w;
            if (w) openGame(game, w); else if (g_file != INVALID_HANDLE_VALUE) { CloseHandle(g_file); g_file = INVALID_HANDLE_VALUE; }
        }
        if (!w) return;
    }
    static const int vk[2] = { VK_LBUTTON, VK_RBUTTON };
    DWORD pid = 0; HWND h = GetForegroundWindow();
    if (h) GetWindowThreadProcessId(h, &pid);
    for (int i = 0; i < 2; i++) {
        int now = (GetAsyncKeyState(vk[i]) & 0x8000) != 0;
        if (g_clicks && now && !g_down[i] && pid == GetCurrentProcessId()) {
            POINT p; char b[140]; int n = stamp(b);
            GetCursorPos(&p); ScreenToClient(h, &p);
            put(b, n + wsprintfA(b + n, "  click %s at %ld,%ld\r\n", i ? "right" : "left", p.x, p.y));
        }
        g_down[i] = now;
    }
}

__declspec(dllexport) int __cdecl S2ModInit(const S2Host* host) {
    WCHAR path[MAX_PATH]; char b[200]; SYSTEMTIME t;
    g_host = host;
    if (host->apiVersion != S2_API_VERSION || !GetPrivateProfileIntW(L"Logs", L"Enabled", 0, host->ini) || !GetPrivateProfileIntW(L"CommandLog", L"Enabled", 1, host->ini)) return 0;
    for (int i = 0; i < (int)(sizeof(SIGS) / sizeof(SIGS[0])); i++)
        if (!host->sameBytes(SIGS[i].addr, SIGS[i].bytes, SIGS[i].len)) { host->log("command_log", "game code differs"); return 0; }
    g_clicks = GetPrivateProfileIntW(L"CommandLog", L"Clicks", 1, host->ini);
    GetLocalTime(&t);
    lstrcpyW(path, host->modDir); lstrcatW(path, L"command_log_previous.txt");
    WCHAR cur[MAX_PATH]; lstrcpyW(cur, host->modDir); lstrcatW(cur, L"command_log.txt");
    g_perGame = GetPrivateProfileIntW(L"CommandLog", L"KeepAll", 1, host->ini);
    if (g_perGame) { host->onCommand(command); host->onFrame(frame); host->log("command_log", "ready, one file per game in ai_logs"); return 1; }
    MoveFileExW(cur, path, MOVEFILE_REPLACE_EXISTING);               // keep the log of the session before
    g_file = CreateFileW(cur, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
    if (g_file == INVALID_HANDLE_VALUE) { host->log("command_log", "cannot write command_log.txt"); return 0; }
    g_start = GetTickCount();
    put(b, wsprintfA(b, "S2 command log %04d-%02d-%02d %02d:%02d:%02d, times in ms, arguments in hex\r\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond));
    host->onCommand(command);
    if (g_clicks) host->onFrame(frame);
    return 1;
}
