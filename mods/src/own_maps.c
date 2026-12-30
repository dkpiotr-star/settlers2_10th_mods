// Own maps with ready countries, made with Edytor+: starts them from the menu "free game" with all their buildings, roads and goods.
// Such a map lies where every own map lies (Documents\S2\maps or data\maps\freeGameMaps): name.s2m, name.bmp, name.lua.
// The engine loads ready countries only as "add-on campaign" (kind 101; the base game: "campaign", 1), so the kind is changed when the game starts and
// the file is found again where it really is. Ordinary maps are not touched.
// Licence: GPL-3.0-or-later
#include "s2mod.h"
#include "lang.h"
S2_RUNTIME
int memcmp(const void* a, const void* b, size_t n) { const u8 *p = a, *q = b; for (; n--; p++, q++) if (*p != *q) return *p - *q; return 0; }
unsigned long long __umoddi3(unsigned long long a, unsigned long long b) { unsigned long long r = 0; for (int i = 63; i >= 0; i--) { r = r << 1 | (a >> i & 1); if (r >= b) r -= b; } return r; }
#include "fullmap.h"
#define LOADER(app) (AT(app, GUI_SCREEN, u8*) + O(0x2DA4, 0x2B04))
#define INFO_READ(name, kind, i) (((char (__cdecl*)(GameString*, int, u8*, int))0x0044A720)((name), (kind), (i), 1))
enum { FREE = 0, READY = O(101, 1), INFO = 0x2C, I_TYPE = 0x38, I_TRIBE = 0x58, I_TEAM = 0x98, I_LEVEL = 0xB8 };
typedef struct { int kind; GameString s; } Path;            // the game's "file of a map"
static const S2Host* g_host;
static void say(const char* t) { g_host->log("own_maps", t); }
static const char* text(const GameString* s) { return s->cap >= 16 ? s->u.ptr : s->u.buf; }
static int exists(const GameString* s) { return ((char (__cdecl*)(const GameString*))0x005F6470)(s); }
#define MAP_W (*(int*)0x006C0BF0)
#define MAP_H (*(int*)0x006C0BF4)
#define FREE_PATH(p) (((void (THISCALL*)(Path*))0x00558610)(p))
__attribute__((naked)) static Path* THISCALL makePath(Path* p, int kind, const GameString* name) {
    (void)p; (void)kind; (void)name; __asm__("pushl $-1\n pushl $0x632C53\n pushl $0x461017\n ret\n");
}
static int realKind(const GameString* name) {               // where a map with countries lies; -1: it is one of the game's own campaign maps
    static const int K[4] = { 0, 0x14, 0x78, 3 }; Path p; if (!memcmp(text(name), "campaign", 8)) return -1;
    for (int i = 0; i < 4; i++) { makePath(&p, K[i], name); int yes = exists(&p.s); FREE_PATH(&p); if (yes) return K[i]; }
    return -1;
}
static int fileKind(int real, const GameString* name) {      // what the menu knows about the file's place, otherwise the place where it is found
    int k; if (real == 0x14 || real == 0x78 || real == 3 || !memcmp(text(name), "campaign", 8)) return real == 0x14 || real == 0x78 || real == 3 ? real : 0;
    k = realKind(name); return k < 0 ? 0 : k;
}
static Path* THISCALL pathHook(Path* p, int kind, const GameString* name) {
    int k = kind == READY ? realKind(name) : -1; makePath(p, k < 0 ? kind : k, name); p->kind = kind; return p;
}
static int g_level[6] = { -1, -1, -1, -1, -1, -1 };          // the opponents chosen in the menu, -1: not a computer player there
static int g_open;                                          // "fog of war: off" was chosen for the map that is being started
static void THISCALL fogHook(u8* view) {                    // countries that are ready are not made by the game, so it forgets to show them the map
    if (g_open) {
        g_open = 0; int w = MAP_W, h = MAP_H, mid[2] = { w / 2, h / 2 }; u8 *g = GAME(), *m = AT(g, 0x30, u8*);
        for (int i = 0; i < 6; i++) if (AT(m, 0x38 + 4 * i, int)) {
            void* player = ((void* (THISCALL*)(u8*, const int*))0x00456BE0)(AT(g, 0x14, u8*), &i);
            if (player) ((void (THISCALL*)(u8*, const int*, int, void*))0x00538BC0)(view, mid, 2 * (w > h ? w : h), player);
        }
        say("fog of war off");
    }
    for (int i = 0; i < 6; i++) if (g_level[i] >= 0) {      // the opponent comes with the country from the map: give him the settings chosen in the menu
        u8* all = AT(GAME(), 0x58, u8*); u8* a = all ? AT(all, 0x10 + 4 * i, u8*) : NULL; int number = g_level[i] + 1; char t[80]; g_level[i] = -1;
        if (!a || !AT(a, 0x10, u8)) continue;
        u8* set = ((u8* (THISCALL*)(void*, const int*))0x0042F620)(((void* (__cdecl*)(void))0x00435C70)(), &number);
        if (set) { AT(a, 0x0C, u8*) = set; wsprintfA(t, "player %d: opponent %d", i + 1, number); say(t); }
    }
    ((void (THISCALL*)(u8*))0x005373D0)(view);
}
static void THISCALL startHook(u8* app) {                   // "start" in the free game, everything is chosen
    u8* l = LOADER(app); GameString* name = (GameString*)(l + 4); int k = AT(l, 0, int); char line[300]; g_open = 0; for (int i = 0; i < 6; i++) g_level[i] = -1;
    if (k == FREE || k == 0x78 || k == 0x14) {
        Path p; int real = AT(l, INFO + 0x1C0, int); makePath(&p, fileKind(real, name), name); int yes = memcmp(text(name), "campaign", 8) && full(text(&p.s));
        wsprintfA(line, "%s kind %d/%d: %s", text(&p.s), k, real, yes ? "ready countries" : "ordinary map"); say(line); FREE_PATH(&p);
        if (yes) {
            for (int i = 0; i < 6; i++) g_level[i] = AT(l, INFO + I_TYPE + 4 * i, int) == 1 ? AT(l, INFO + I_LEVEL + 4 * i, int) : -1;
            if (INFO_READ(name, READY, l + INFO)) {
                AT(l, 0, int) = READY; g_open = AT(l, 0x28, int) == 1;
            } else say("the map cannot be read");
        }
    }
    ((void (THISCALL*)(u8*))0x0047B340)(app);
}
#ifdef S2_BASE
// The base game has no Vikings and crashes on a map with one of their countries. Asked just before the start of the game: 1 = stay in the menu.
static __attribute__((used)) int __cdecl vikings(u8* menu) {
    u8* l = LOADER(AT(menu, 0xE0, u8*)); GameString* name = (GameString*)(l + 4); int yes = 0; Path p;
    ((void (THISCALL*)(u8*))BASE_AT(0x004CD3B0))(menu);     // the game notes the chosen map (and does it again when the game starts)
    int k = AT(l, 0, int), real = AT(l, INFO + 0x1C0, int); if (k != FREE && k != 0x78 && k != 0x14) return 0;
    makePath(&p, fileKind(real, name), name); yes = memcmp(text(name), "campaign", 8) && full(text(&p.s)); FREE_PATH(&p);
    if (!yes || !INFO_READ(name, READY, l + INFO)) return 0;
    yes = 0; for (int i = 0; i < 6; i++) if (AT(l, INFO + I_TYPE + 4 * i, int) && AT(l, INFO + I_TRIBE + 4 * i, int) > 2) yes = 1;
    if (!yes) return 0;
    say("the map has a Viking country, which only the Vikings add-on knows: not started");
    MessageBoxW(NULL, TR(L"This map has a Viking country.\nPlay it with the Vikings add-on (S2DNG_addon.exe).", L"Na tej mapie jest kraj Wiking\u00F3w.\nZagraj na niej w dodatku Wikingowie (S2DNG_addon.exe)."), L"The Settlers II", MB_ICONINFORMATION | MB_TOPMOST | MB_SETFOREGROUND);
    u8* session = ((u8* (THISCALL*)(u8*))BASE_AT(0x00406D00))(((u8* (__cdecl*)(void))BASE_AT(0x00406AB0))());
    for (int i = 0; i < 6; i++) if (AT(session, 0x10 + 0x42 * i + 0x3B, u8) == 1) AT(session, 0x10 + 0x42 * i + 0x40, u8) = 0;      // "start" was not clicked: another map can be chosen
    return 1;
}
static __attribute__((used)) u32 g_go = BASE_AT(0x0040ED60), g_stop = BASE_AT(0x004CDC0A);
__attribute__((naked)) static void vikingHook(void) {       // instead of "start" of the network part; the menu lies at esp + 0x24 of the caller
    __asm__("pushl %ecx\n pushl 0x2C(%esp)\n call _vikings\n addl $4, %esp\n popl %ecx\n testl %eax, %eax\n jnz 1f\n pushl _g_go\n ret\n 1: addl $4, %esp\n pushl _g_stop\n ret\n");
}
#endif
static int __cdecl leave(void) {                            // which question the "leave" button asks: 0x21 of the campaign, 7 of all other games
    u8* m = AT(GAME(), 0x30, u8*); int k = AT(m, 0x1C0, int);
    return (READY != 1 && k == 1) || (k == READY && realKind((GameString*)(m + 0x14)) < 0) ? 0x21 : 7;
}
// The game's scripts are packed; the script of an own map may be plain text, so that it can be read and changed by hand.
static void __cdecl scriptHook(const GameString* path, u8** data, int* size) {
    ((void (__cdecl*)(const GameString*, u8**, int*))0x0059DCB0)(path, data, size);
    if (*data && *size > 8 && !memcmp(*data + 4, "rc00", 4)) ((void (__cdecl*)(const GameString*, u8**, int*))0x0059D780)(path, data, size);
}
static int jump(u32 at, void* f, int op) { u8 b[5]; b[0] = (u8)op; *(u32*)(b + 1) = (u32)f - at - 5; return g_host->writeCode(at, b, 5); }
__declspec(dllexport) int __cdecl S2ModInit(const S2Host* host) {
    g_host = host;
    if (host->apiVersion != S2_API_VERSION || !GetPrivateProfileIntW(L"OwnMaps", L"Enabled", 1, host->ini)) return 0;
    if (!host->sameBytes(0x00461010, "\x6A\xFF\x68\x53\x2C\x63\x00", 7) || !host->sameBytes(0x004D7878, "\xE8\xC3\x3A\xFA\xFF", 5) || !host->sameBytes(0x0046AF8B, "\xE8\xE0\x33\x13\x00", 5) || !host->sameBytes(0x0044BB4B, "\xE8\x80\xB8\x0E\x00", 5) || !host->sameBytes(0x00491BAB, "\xE8\x30\xBE\xFC\xFF\x8B\x48\x30", 8)) { say("unknown version"); return 0; }
    #ifdef S2_BASE
    static const u8 rest[] = { 0x50, 0x8B, 0xCE, 0xEB, 0x0E };      // push eax; mov ecx, esi; jmp 489A99
#else
    static const u8 rest[] = { 0x50, 0xEB, 0x1F };      // push eax; jmp 491BD2
#endif
#ifdef S2_BASE
    langInit(host); if (host->sameBytes(BASE_AT(0x004CDAA2), "\xE8\xB9\x12\xF4\xFF", 5)) jump(BASE_AT(0x004CDAA2), vikingHook, 0xE8); else say("a map with a Viking country will crash the base game");
#endif
    return jump(0x00461010, pathHook, 0xE9) && jump(0x004D7878, startHook, 0xE8) && jump(0x0046AF8B, scriptHook, 0xE8) && host->writeCode(0x00491BB0, rest, sizeof(rest)) && jump(0x0044BB4B, fogHook, 0xE8) && jump(0x00491BAB, leave, 0xE8);
}
