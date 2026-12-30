// Mod: flags along a new road. The player draws the road himself as always; when it is finished, the mod sets a flag
// on every second field where the game allows one. One key switches it on and off. The flags are the game's own
// command "set a flag" (0x20004), as if the player clicked there, so it works in network games also when the other
// players do not have the mod. Flags the player removes later stay removed: only the road just drawn is looked at.
// Licence: GPL-3.0-or-later
#include "s2mod.h"
#include "sigs_roads.h"
S2_RUNTIME
#include "lang.h"

#define CMD_VTABLE_POS 0x00662F74
#define CMD_FLAG       CMD_NO(0x04)
#define CMD_START      CMD_NO(0x06)
#define CMD_CANCEL     CMD_NO(0x07)
#define CMD_TO         CMD_NO(0x08)
#define MAP_W          (*(int*)0x006C0BF0)
#define MAP_H          (*(int*)0x006C0BF4)
#define STREETS()      AT(GAME(), 0x50, u8*)
#define FLAG_ALLOWED(at, pl) (((int (THISCALL*)(u8*, int*, u8* MORE(int)))0x00468720)(AT(GAME(), 0x24, u8*), (at), (pl) MORE(0)) & 0xFF)
#define MAX_FIELDS     400000
typedef struct { u32 vtable, type, senderId, slot; int x, y; } PosCommand;

static const S2Host* g_host; static int g_log, g_on, g_key, g_armed, g_was; static DWORD g_since, g_ends; static u8* g_road; static u8* g_world;

static u8* player(void) {
    u8* game = GAME(); u8* pm = game ? AT(game, GAME_PLAYERS, u8*) : NULL;
    return pm && AT(game, GAME_WORLD, u8*) && AT(game, 0x50, u8*) && NET() && HAS_LOCAL(pm) ? LOCAL_PLAYER(pm) : NULL;
}
// f(street) for every road of the player; each hangs at both of its flags
static int eachStreet(u8* pl, int (*f)(u8* pl, int* first, int len)) {
    u8* mine = STREETS() + AT(pl, PLAYER_INDEX, int) * 16; int n = 0;
    for (u8** q = AT(mine, 0x8C, u8**); q && q != AT(mine, 0x90, u8**); q++) for (u8* e = AT(*q, 0x78, u8*); e && e != AT(*q, 0x7C, u8*); e += 0x48) {
        u8* st = AT(e, 0x40, u8*); int* a = st ? AT(st, 0x24, int*) : NULL; int len = a ? (int)(AT(st, 0x28, int*) - a) / 2 - 1 : 0;       // len steps, len + 1 fields
        if (len > 0 && a[0] == AT(*q, 0x28, int) && a[1] == AT(*q, 0x2C, int)) n += f(pl, a, len);
    }
    return n;
}
static int remember(u8* pl, int* a, int len) { (void)pl; for (int i = 0; i <= len; i++) g_road[a[2 * i + 1] * MAP_W + a[2 * i]] = 1; return 1; }
// Each flag cuts the road at once and the game throws the old one away: first copy the fields, then send
#define MAX_NEW 600
static struct { int x, y, i, len; } g_new[MAX_NEW]; static int g_news;
static int collect(u8* pl, int* a, int len) {
    (void)pl; if (len < 4 || g_news + len > MAX_NEW) return 0;
    for (int i = 1; i < len; i++) if (g_road[a[2 * i + 1] * MAP_W + a[2 * i]]) return 0;    // an old road, cut by the new one
    for (int i = 1; i < len; i++) { g_new[g_news].x = a[2 * i]; g_new[g_news].y = a[2 * i + 1]; g_new[g_news].i = i; g_new[g_news++].len = len; }
    return 1;
}
static int addFlags(u8* pl) {
    u8* n = NET(); int sent = 0, last = 0;
    for (int k = 0; k < g_news; k++) {
        int at[2] = { g_new[k].x, g_new[k].y }; if (g_new[k].i == 1) last = 0;
        if (g_new[k].i < last + 2 || g_new[k].i > g_new[k].len - 2 || !FLAG_ALLOWED(at, pl)) continue;
        PosCommand c = { CMD_VTABLE_POS, CMD_FLAG, NET_SENDER_ID(n), NET_SLOT(n), at[0], at[1] };
        NET_SEND(n, &c); sent++; last = g_new[k].i;
    }
    return sent;
}
static int isNew(u8* pl, int* a, int len) { (void)pl; for (int i = 1; i < len; i++) if (!g_road[a[2 * i + 1] * MAP_W + a[2 * i]]) return 1; return 0; }

static void __cdecl command(const u8* c) {
    u8* pl; u32 t = AT(c, CMD_TYPE, u32);
    if (!g_on || t < CMD_START || t > CMD_TO || !(pl = player()) || AT(c, CMD_SLOT, u32) != NET_SLOT(NET())) return;
    if (g_log) { char m[60]; wsprintfA(m, "command %X, armed %d", t, g_armed); g_host->log("roads", m); }
    if (t == CMD_CANCEL) { if (g_armed) g_ends = GetTickCount() + 2500; return; }     // it also comes when a road is finished
    if (t != CMD_TO || MAP_W * MAP_H > MAX_FIELDS) return;
    if (!g_road && !(g_road = (u8*)HeapAlloc(GetProcessHeap(), 0, MAX_FIELDS))) return;
    if (!g_armed) { memset(g_road, 0, MAP_W * MAP_H); eachStreet(pl, remember); }           // the roads before this one
    g_armed = 1; g_ends = 0; g_since = GetTickCount();
}
static void __cdecl frame(void) {
    int down = s2_down(g_key), key = down && !g_was && s2_alone(g_host, g_key); DWORD pid = 0; HWND h; u8* pl = player(); g_was = down;
    u8* w = pl ? AT(GAME(), GAME_WORLD, u8*) : NULL; if (w != g_world) { g_world = w; g_armed = 0; }
    if (!pl) return;
    if (key && (h = GetForegroundWindow()) != NULL && (GetWindowThreadProcessId(h, &pid), pid == GetCurrentProcessId())) {
        g_on = !g_on; g_armed = 0; WritePrivateProfileStringW(L"Roads", L"AutoFlags", g_on ? L"1" : L"0", g_host->ini);
        g_host->toast(g_on ? TR(L"Flags along new roads: on", L"Flagi na nowych drogach: włączone") : TR(L"Flags along new roads: off", L"Flagi na nowych drogach: wyłączone"));
    }
    if (!g_armed) return;
    if (g_ends && (int)(GetTickCount() - g_ends) > 0) { g_armed = 0; return; }
    if (GetTickCount() - g_since < 100) return;
    g_since = GetTickCount();
    if (g_log) { static int last = -1; int n = eachStreet(pl, isNew), all = 0; u8* mine = STREETS() + AT(pl, PLAYER_INDEX, int) * 16; char t[200]; int k = 0; for (u8** q = AT(mine, 0x8C, u8**); q != AT(mine, 0x90, u8**); q++) { k += wsprintfA(t + k, " flag %d,%d:", AT(*q, 0x28, int), AT(*q, 0x2C, int)); for (u8* e = AT(*q, 0x78, u8*); e && e != AT(*q, 0x7C, u8*) && k < 150; e += 0x48) { u8* st = AT(e, 0x40, u8*); all++; int* a = st ? AT(st, 0x24, int*) : 0; if (a) k += wsprintfA(t + k, " %d,%d+%d", a[0], a[1], (int)(AT(st, 0x28, int*) - a)); } } if (all * 100 + n != last) { last = all * 100 + n; g_host->log("roads", t); } }
    if (!eachStreet(pl, isNew)) return;                 // the player still draws, piece by piece, or the game looks for the way
    char t[60]; g_armed = 0; g_news = 0; int roads = eachStreet(pl, collect);
    wsprintfA(t, "%d new roads, %d flags", roads, addFlags(pl)); g_host->log("roads", t);
}
__declspec(dllexport) int __cdecl S2ModInit(const S2Host* host) {
    WCHAR v[16]; char t[120]; g_host = host;
    langInit(host); if (host->apiVersion != S2_API_VERSION || !GetPrivateProfileIntW(L"Roads", L"Enabled", 1, host->ini)) return 0;
    for (int i = 0; i < (int)(sizeof(SIGS) / sizeof(SIGS[0])); i++)
        if (!host->sameBytes(SIGS[i].addr, SIGS[i].bytes, SIGS[i].len)) { wsprintfA(t, "game code differs: %s", SIGS[i].name); host->log("roads", t); return 0; }
    g_log = GetPrivateProfileIntW(L"Roads", L"Log", 0, host->ini); g_on = GetPrivateProfileIntW(L"Roads", L"AutoFlags", 0, host->ini) != 0;
    GetPrivateProfileStringW(L"Roads", L"Key", L"NUM3", v, 16, host->ini); g_key = s2_key(v, VK_NUMPAD3);
    host->onFrame(frame); host->onCommand(command); host->log("roads", g_on ? "ready, on" : "ready, off");
    return 1;
}
