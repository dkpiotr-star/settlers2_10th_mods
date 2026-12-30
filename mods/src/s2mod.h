// Common header for S2 mods: The Settlers II 10th Anniversary, for both programs of the Gold Edition: Vikings (S2DNG_addon.exe 11758)
// and the base game (S2DNG.exe 11757).
//
// The sources name the places of Vikings. tools/build.py builds every mod a second time for the base game, with S2_BASE defined: it
// writes the base game's address, from mods/base_11757.txt, in place of each address, and the base game's bytes in place of the
// expected ones. The program GOG sells is the same base game with its code at other places: a third build, mods/gog_11757.txt, S2_GOG. What else differs stands here or at its place as O(vikings, base). BASE_AT(address) is left as it is.
//
// A mod is a 32-bit DLL in bin\s2mods\ that exports:   int __cdecl S2ModInit(const S2Host* host);
// It is loaded by d3d9.dll in the first frame, in the game's own thread. Return 1 = active, 0 = stay off.
// Licence: GPL-3.0-or-later
#pragma once
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <d3d9.h>

typedef unsigned char u8;
typedef unsigned int u32;
#define S2_API_VERSION 2
#ifdef S2_BASE
#define O(vikings, base) (base)
#define O_(vikings, base) base
#else
#define O(vikings, base) (vikings)
#define O_(vikings, base) vikings
#endif
#define BASE_AT(address) (address)
#ifdef S2_BASE
#define MORE(...)                                           // the last arguments of some functions: only Vikings has them
#else
#define MORE(...) , __VA_ARGS__
#endif

typedef struct S2Host {
    u32 size, apiVersion;
    const WCHAR* modDir;                                    // ...\bin\s2mods\  (with the last backslash)
    const WCHAR* ini;                                       // ...\bin\s2mods\s2mods.ini
    void (__cdecl* log)(const char* mod, const char* text); // one line in s2mods.log
    void (__cdecl* onFrame)(void (__cdecl* f)(void));       // called once per frame, between two frames
    void (__cdecl* onCommand)(void (__cdecl* f)(const u8* cmd));  // called before a game command is carried out
    int  (__cdecl* sameBytes)(u32 addr, const char* bytes, int len);  // is the game's code as expected?
    void (__cdecl* onDraw)(void (__cdecl* f)(IDirect3DDevice9* dev, int width, int height));  // end of a frame, scene still open
    void (__cdecl* onMouse)(int (__cdecl* f)(void));        // return 1 while the mouse belongs to the mod: the game sees no buttons
    void (__cdecl* toast)(const WCHAR* text);               // short message at the top of the screen
    int  (__cdecl* writeCode)(u32 addr, const void* data, int len);
} S2Host;

// ---- known game functions and fields ----
#define THISCALL __attribute__((thiscall))
#define AT(p, o, T) (*(T*)((u8*)(p) + (o)))
#define GAME()               (((u8* (*)(void))0x0045D9E0)())
#define NET()                (((u8* (*)(void))0x00406AD0)())
#define NET_SLOT(n)          (((u32 (THISCALL*)(u8*))0x00406B80)(n))
#define NET_SENDER_ID(n)     (((u32 (THISCALL*)(u8*))0x004072C0)(n))
#define NET_SEND(n, c)       (((char (THISCALL*)(u8*, void*))0x00407420)((n), (c)))
#define HAS_LOCAL(pm)        (((char (THISCALL*)(u8*))0x00456C00)(pm))
#define LOCAL_PLAYER(pm)     (((u8* (THISCALL*)(u8*))0x00456C30)(pm))
#define FIND_BUILDING(w, id) (((u8* (THISCALL*)(u8*, void*))0x005E1900)((w), (id)))
enum {
    GAME_WORLD = 0x08, GAME_PLAYERS = 0x14,
    WORLD_MIL_BEGIN = 0x5C, WORLD_MIL_END = 0x60,           // vector of all players' military buildings
    PLAYER_INDEX = 0x04, PLAYER_TRIBE = 0x13C,            // tribe: number of uiBuildings0..3
    B_PLAYER = 0x08, B_TYPE = 0x0C, B_ID_LO = 0x18, B_ID_HI = 0x1C,
    B_POS = 0x20,                                           // int x, y: field
    B_STOCK = 0x44, B_DEPOT_STOCK = 0x60, B_FLAG_REF = 0x2D0,
    B_MILITARY = 0x364, B_SOLDIERS = 0x36C, B_SOLDIERS_BEGIN = 0x374, B_SOLDIERS_END = 0x378,
    B_UPGRADING = O(0x544, 0x53C),
    B_DOOR = O(0x530, 0x528),                               // int x, y: field in front of it
    B_WORK_A = 0x248, B_WORK_B = 0x24C,                     // building work left, both 0 when finished
    B_ENEMY_DIST = 0x3B8, B_COINS_ON = 0x3C0, B_MOVE_OUT = 0x3DC,
    TYPE_ID = 0x00, TYPE_NAME = 0x04, TYPE_SIZE = 0x3C, TYPE_IS_DEPOT = 0x64,   // depot: headquarters, harbour, ...
    TYPE_STOCK_LIMIT = 0xD0, TYPE_ICON_X = 0xE0, TYPE_ICON_Y = 0xE4, TYPE_SOLDIER_LIMIT = 0xF4, TYPE_VIEW = O(0x10C, 0x108),
    GAME_VIEW = 0x18, GAME_TRANSPORT = 0x1C,
    FLAG_WARES_BEGIN = 0x8C, FLAG_WARES_END = 0x90,         // 32 bytes each, reserved places included
    GAME_SECONDS = O(0x70, 0x6C),                           // float: time of the game
    GAME_TICK = O(0x80, 0x7C),
    PLAYER_SIZE = O(0x1F4, 0x1B4),
    GUI_SCREEN = O(0xCC, 0xC8),                             // of the "interface": the screen of the game, and there:
    SCREEN_FLAG = O(0x2FF0, 0x2D50), SCREEN_CAMERA = O(0x3170, 0x2EB8), SCREEN_SELECT = O(0x2FE0, 0x2D40),
    WINDOW_PLACE = O(0x12C, 0x114),                         // of a window: float left, top, ?, ?, width, height as parts of the screen
    CMD_TYPE = 0x04, CMD_SENDER_ID = 0x08, CMD_SLOT = 0x0C, CMD_ARGS = 0x10
};
// The base game knows some more commands, so the later ones have other numbers there
#define CMD_NO(n) (0x20000 + O((n), (n) < 0x0F ? (n) : (n) < 0x19 ? (n) + 6 : (n) == 0x19 ? 0x2F : (n) + 5))
typedef struct { u32 vtable, pad, lo, hi; } UniqueId;
typedef struct { const char* name; u32 addr; int len; const char* bytes; } Sig;

#define GOOD_COIN 0x499D4C63
typedef struct { u32 alloc; union { char buf[16]; char* ptr; } u; u32 size, cap; } GameString;       // the game's std::string
#define STOCK_COUNT(b, g)    (((int (THISCALL*)(u8*, const u32*))0x004621E0)((b) + B_STOCK, (g)))
#define STOCK_REMOVE(b, g)   (((char (THISCALL*)(u8*, const u32*))0x00462560)((b) + B_STOCK, (g)))
#define STOCK_ADD(b, g)      (((char (THISCALL*)(u8*, const u32*))0x004624D0)((b) + B_STOCK, (g)))
#define DEPOT_ADD(b, g)      (((char (THISCALL*)(u8*, const u32*))0x004624D0)((b) + B_DEPOT_STOCK, (g)))   // depots keep their goods elsewhere
#define RANK_COUNT(b, r)     (((int (THISCALL*)(u8*, int))0x005E8150)((b) + B_SOLDIERS, (r)))        // soldiers inside, rank 0..4
#define COINS_WANTED(b)      (((char (THISCALL*)(u8*))0x005EACD0)((b) + B_MILITARY))
#define SET_COINS(b, on)     (((void (THISCALL*)(u8*, int))0x005EACC0)((b) + B_MILITARY, (on)))
#define FLAG_OF(b)           (((u8* (THISCALL*)(u8*))0x00469C50)((b) + B_FLAG_REF))
#define FLAG_LIMIT           (*(u32*)0x006C46F8)
#define WARE_AT_FLAG(m, f, g) (((void (THISCALL*)(u8*, u8*, u32))0x004EB9A0)((m), (f), (g)))         // as after a demolition
#define NEAREST_DEPOT(b, g)  (((u8* (__stdcall*)(u8*, u32, u32))0x004EC5B0)((b), (g), 0))            // changes route caches: only in commands
#define CAMERA()             (((u8* (*)(void))0x00513020)())
#define PROJECT(c, out, in)  (((char (THISCALL*)(u8*, float*, const float*))0x00514970)((c), (out), (in)))
#define FIELD_TO_WORLD(p, w) (((void (THISCALL*)(u8*, const int*, float*))0x00547740)((u8*)0x006C9E98, (p), (w)))
#define LOCALIZED(out, key)  (((GameString* (__cdecl*)(GameString*, const void*))0x0041C230)((out), (key)))
#define TYPE_BY_ID(id)       (((u8* (THISCALL*)(u8*, const u32*))0x0042F400)(((u8* (*)(void))0x00435C70)(), (id)))   // check TYPE_ID of the result
#define GAME_FREE(p)         (((void (__cdecl*)(void*))0x005A629D)(p))
#define GAME_TIME()          (((u8* (*)(void))0x00445550)())    // +0x48 float: speed

// small replacements: the mods use no C runtime
static inline int  s2_key(const WCHAR* v, int fallback) {   // "F1".."F24", "NUM0".."NUM9", one letter or digit -> virtual key
    if ((v[0] | 32) == 'n' && (v[1] | 32) == 'u' && (v[2] | 32) == 'm' && v[3] >= '0' && v[3] <= '9') return VK_NUMPAD0 + v[3] - '0';
    if (v[0] && !v[1] && ((v[0] >= '0' && v[0] <= '9') || ((v[0] | 32) >= 'a' && (v[0] | 32) <= 'z'))) return v[0] <= '9' ? v[0] : (v[0] & ~32);
    if (v[0] != 'F' && v[0] != 'f') return fallback;
    int n = v[1] >= '0' && v[1] <= '9' ? v[1] - '0' : 0;
    if (v[2] >= '0' && v[2] <= '9') n = n * 10 + v[2] - '0';
    return n >= 1 && n <= 24 ? VK_F1 + n - 1 : fallback;
}
// A mod's key may be a digit: the one above the letters and the one of the numeric keypad are the same key. Such a digit counts only on its own: Ctrl and
// Shift with 1..9 belong to the camera places, and a digit typed into one of the game's text fields (chat, name of a saved
// game) is text. [Mods] DigitsWhileTyping = 1 switches the second rule off. A letter follows the same rules. Other keys always count.
static __attribute__((unused)) int s2_twin(int vk) { return vk >= '0' && vk <= '9' ? VK_NUMPAD0 + vk - '0' : vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9 ? '0' + vk - VK_NUMPAD0 : vk; }
static __attribute__((unused)) int s2_down(int vk) { return ((GetAsyncKeyState(vk) | GetAsyncKeyState(s2_twin(vk))) & 0x8000) != 0; }
#define TEXT_FIELD   (*(u8**)0x006C4B8C)                // the text field with the cursor, or NULL; +0xB8: it is shown
static __attribute__((unused)) int s2_isDigit(int vk) { return vk >= '0' && vk <= '9'; }
static __attribute__((unused)) int s2_typing(const S2Host* host) {
    static int any = -1; u8* f = TEXT_FIELD;
    if (any < 0) any = GetPrivateProfileIntW(L"Mods", L"DigitsWhileTyping", 0, host->ini) != 0;
    return !any && f && host->sameBytes((u32)f, (const char*)&(u32){ 0x0066BC60 }, 4) && host->sameBytes((u32)f + 0xB8, "\x01", 1);
}
static __attribute__((unused)) int s2_alone(const S2Host* host, int vk) {
    if (vk >= 'A' && vk <= 'Z') return !((GetAsyncKeyState(VK_CONTROL) | GetAsyncKeyState(VK_MENU)) & 0x8000) && !s2_typing(host);       // a letter is text as well
    if (s2_twin(vk) == vk) return 1;                    // not a digit
    return !((GetAsyncKeyState(VK_CONTROL) | GetAsyncKeyState(VK_SHIFT) | GetAsyncKeyState(VK_MENU)) & 0x8000) && !s2_typing(host);
}
#define S2_RUNTIME \
    void* memset(void* d, int c, size_t n) { volatile u8* p = (u8*)d; while (n--) *p++ = (u8)c; return d; } \
    void* memcpy(void* d, const void* s, size_t n) { volatile u8* p = (u8*)d; const u8* q = (const u8*)s; while (n--) *p++ = *q++; return d; } \
    BOOL WINAPI DllMainCRTStartup(HINSTANCE h, DWORD r, LPVOID x) { (void)h; (void)r; (void)x; return TRUE; }
