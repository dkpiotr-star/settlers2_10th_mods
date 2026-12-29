// Edytor+ : turns on the developers' own building and road tools in a COPY of s2dngeditor.exe (The Settlers II 10th, 11758).
// Loaded by the copy's entry point, before the editor starts. The original editor is not touched.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include <tlhelp32.h>
typedef unsigned char u8; typedef unsigned int u32;
#define AT(p, o, T) (*(T*)((u8*)(p) + (o)))
#define THISCALL __attribute__((thiscall))
#define GAME()    (*(u8**)0x7b4ff4)
#define INFO()    AT(GAME(), 0x30, u8*)
#define WORLD()   AT(GAME(), 0x08, u8*)
#define P_TYPE    0x38      // MapInfo, one u32 per player: 0 nobody, 1 computer, 2 person
#define P_TRIBE   0x58
#define P_TEAM    0x98
#define MAP_KIND  0x1C0
typedef struct { u32 a; union { char s[16]; char* p; } u; u32 len, cap; } Str;     // the game's string
static const char* text(const Str* s) { return s->cap >= 16 ? s->u.p : s->u.s; }

static int g_bad; static HMODULE g_me;
static int g_pl;                                            // 1: Polish texts. [Mods] Language in s2mods.ini: en (also without the file), pl, or auto = as Windows
#define TR(en, pl) (g_pl ? (pl) : (en))
static void language(void) {
    WCHAR p[MAX_PATH], v[8]; GetModuleFileNameW(g_me, p, MAX_PATH - 24); lstrcpyW(wcsrchr(p, L'\\') + 1, L"s2mods\\s2mods.ini");
    GetPrivateProfileStringW(L"Mods", L"Language", L"en", v, 8, p); g_pl = !lstrcmpiW(v, L"pl") || (!lstrcmpiW(v, L"auto") && PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_POLISH);
}
static void put(u32 at, const char* old, const char* now, int n) {
    DWORD o; if (memcmp((void*)at, old, n)) { g_bad++; return; }
    VirtualProtect((void*)at, n, PAGE_EXECUTE_READWRITE, &o); memcpy((void*)at, now, n); VirtualProtect((void*)at, n, o, &o);
}
static void call(u32 at, u32 was, void* f) {                // turns the call at `at` to my function
    u8 a[5] = { 0xE8 }, b[5] = { 0xE8 }; *(u32*)(a + 1) = was - at - 5; *(u32*)(b + 1) = (u32)f - at - 5; put(at, (char*)a, (char*)b, 5);
}
static int buildings(void) { u8* w = GAME() ? WORLD() : NULL; return w && AT(w, 8, u32) ? (int)(AT(w, 0xC, u32) - AT(w, 8, u32)) >> 2 : 0; }

#include "fullmap.h"
// The editor asks "is there .sav / .a2m in the name?": yes means the whole state of the game, not only the land.
static int THISCALL find(Str* s, const char* t, int from, int n) { return ((int (THISCALL*)(Str*, const char*, int, int))0x468120)(s, t, from, n); }
static char g_opened[MAX_PATH];
static int THISCALL loadAsks(Str* s, const char* t, int from, int n) { lstrcpynA(g_opened, text(s), MAX_PATH); return full(text(s)) ? 0 : find(s, t, from, n); }
static int THISCALL saveAsks(Str* s, const char* t, int from, int n) { return buildings() ? 0 : find(s, t, from, n); }

// ---- players: without them the engine silently refuses every building ----------------------------------------------
static u8* g_given;                                         // the map that got its players from me, not from its author
#include "undo.h"
#include "players.h"
static void __cdecl players(void) {
    u8* m = INFO(); int any = 0, n = AT(m, 8, u32) ? (int)(AT(m, 0xC, u32) - AT(m, 8, u32)) >> 3 : 0;
    for (int i = 0; i < 8; i++) any |= AT(m, P_TYPE + 4 * i, int);
    forget(); g_given = NULL; readScript(g_opened); readGoals(g_opened); g_opened[0] = 0;
    for (int i = 0; any && i < MAXP; i++) if (g_seen[i][0] && !AT(m, P_TYPE + 4 * i, int)) {      // left out of the file because they had no headquarters yet
        AT(m, P_TYPE + 4 * i, int) = g_seen[i][1]; AT(m, P_TRIBE + 4 * i, int) = g_seen[i][2]; AT(m, P_TEAM + 4 * i, int) = g_seen[i][3]; AT(m, P_LEVEL + 4 * i, int) = g_seen[i][4]; AT(m, P_COLOR + 4 * i, int) = i;
    }
    if (!any) {
        n = n < 2 ? 2 : n > 6 ? 6 : n; g_given = m;
        for (int i = 0; i < n; i++) { AT(m, P_TYPE + 4 * i, int) = i ? 1 : 2; AT(m, P_TRIBE + 4 * i, int) = i % 3; AT(m, P_TEAM + 4 * i, int) = i; AT(m, P_COLOR + 4 * i, int) = i; AT(m, P_LEVEL + 4 * i, int) = 2; }
    }
    ((void (__cdecl*)(void))0x42e930)(); matchStarts();
}
// The game copy beside this editor has its own folder with maps (docs\S2\maps): a saved map with countries goes there as well,
// so that it is at once in the list of the free game. A little later, because the editor writes the picture last.
static char g_saved[MAX_PATH];
static void CALLBACK publish(HWND w, UINT msg, UINT_PTR id, DWORD t) {
    static const char* const E[3] = { ".s2m", ".bmp", ".lua" }; char dir[MAX_PATH], from[MAX_PATH], to[MAX_PATH], full[MAX_PATH]; (void)w; (void)msg; (void)t; KillTimer(NULL, id);
    GetModuleFileNameA(g_me, dir, MAX_PATH); *strrchr(dir, '\\') = 0; char* up = strrchr(dir, '\\'); if (!up) return; lstrcpyA(up, "\\docs\\S2\\maps\\"); if (GetFileAttributesA(dir) == INVALID_FILE_ATTRIBUTES) return;
    GetFullPathNameA(g_saved, MAX_PATH, full, NULL); char* name = strrchr(full, '\\'); char* dot = strrchr(full, '.'); if (!name || !dot || dot < name) return; *dot = 0;
    for (int i = 0; i < 3; i++) { wsprintfA(from, "%s%s", full, E[i]); wsprintfA(to, "%s%s%s", dir, name + 1, E[i]); if (lstrcmpiA(from, to)) CopyFileA(from, to, FALSE); }
}
static char __cdecl save(Str* path) {
    u8* m = INFO(); u32 keep[32], kind = AT(m, MAP_KIND, u32); char r; int plain = !buildings() && g_given == m;
    memcpy(keep, m + P_TYPE, 32); memcpy(keep + 8, m + P_TRIBE, 32); memcpy(keep + 16, m + P_TEAM, 32);
    if (plain) { memset(m + P_TYPE, 0, 32); memset(m + P_TRIBE, 0, 32); memset(m + P_TEAM, 0xFF, 32); }      // an ordinary map stays an ordinary map
    if (buildings()) AT(m, MAP_KIND, u32) = 10; else if (kind == 10 || kind == 0x65) AT(m, MAP_KIND, u32) = 0;
    int lone = 0, all = 0; if (buildings()) for (int i = 0; i < MAXP; i++) {
        int t = AT(m, P_TYPE + 4 * i, int), c = castle(i); all += t && c; if (t == 2 && !c) lone = i + 1; if (t && !c) { AT(m, P_TYPE + 4 * i, int) = 0; AT(m, P_TEAM + 4 * i, int) = -1; }
    }
    r = ((char (__cdecl*)(Str*))0x4d3390)(path);
    memcpy(m + P_TYPE, keep, 32); memcpy(m + P_TRIBE, keep + 8, 32); memcpy(m + P_TEAM, keep + 16, 32); AT(m, MAP_KIND, u32) = kind;
    if (r && buildings()) { int w = writeScript(text(path)); if (w > 0 && !writeGoals(text(path))) w = 0; if (w <= 0) tell(w ? TR(L"Your own lua script lies beside the map, so it stays as it is. Soldiers, goods and goals from the windows were not saved.", L"Obok mapy le\u017cy Tw\u00f3j w\u0142asny skrypt lua, wi\u0119c go nie zmieniam. Wojsko, surowce i cele z okien nie zosta\u0142y zapisane.") : TR(L"The script with soldiers and goods could not be saved.", L"Nie uda\u0142o si\u0119 zapisa\u0107 skryptu z wojskiem i surowcami.")); }
    if (r && buildings()) { lstrcpynA(g_saved, text(path), MAX_PATH); SetTimer(NULL, 0, 1500, publish); }
    if (r && buildings() && (lone || all < 2)) tell(lone ? TR(L"The map is saved, but the human player has no headquarters yet (edit mode \"start positions\", key S). The map cannot be played without it.", L"Mapa jest zapisana, ale gracz-cz\u0142owiek nie ma jeszcze ratusza (Tryb edycji > Pozycje startu). Bez niego nie da si\u0119 na niej zagra\u0107.") : TR(L"The map is saved, but only one player has a headquarters. The others will not be in the game.", L"Mapa jest zapisana, ale ratusz ma tylko jeden gracz. Pozosta\u0142ych nie b\u0119dzie w grze."));
    return r;
}

// ---- one click, one building: radius and strength of "Add object" are for plants and stones ------------------------
__attribute__((used)) static int __cdecl isBuilding(u32* id) {
    u8* t = AT(((u8* (__cdecl*)(void))0x412cd0)(), 0x24, u8*); u32 hit[2]; if (!t) return 0;
    return ((u32* (THISCALL*)(u8*, u32*, u32*))0x40c7a0)(t, hit, id)[0] != AT(t, 4, u32);
}
__attribute__((naked)) static void addKind(void) {
    __asm__("pushl 4(%esp)\n call _isBuilding\n addl $4,%esp\n testl %eax,%eax\n je 1f\n xorl %edi,%edi\n movl $0x40000000,0x18(%esp)\n 1: movl $0x40ca50,%eax\n jmp *%eax\n");
}

// "Construction" in the list is only the engine's stand-in for a building site; alone on the map it crashes the editor
static char THISCALL place(u8* t, int* pos, int* player, u32* id, int replace) {
    if (*id == 0x4A2CE4DE || *id == CASTLE) return 0;      // a headquarters comes only with its start point
    int house = isBuilding(id); if (house) before(); char r = ((char (THISCALL*)(u8*, int*, int*, u32*, int))0x407360)(t, pos, player, id, replace); if (house) after(); return r;
}
static LONG CALLBACK crash(EXCEPTION_POINTERS* e) {         // writes down where the editor broke: bin\edytor_plus_crash.txt
    static int n; WCHAR p[MAX_PATH]; char b[600]; DWORD w; u32 c = e->ExceptionRecord->ExceptionCode, *sp = (u32*)e->ContextRecord->Esp; int k;
    if ((c != 0xC0000005 && c != 0xC0000094) || n++ > 3) return EXCEPTION_CONTINUE_SEARCH;
    GetModuleFileNameW(g_me, p, MAX_PATH); lstrcpyW(wcsrchr(p, L'\\') + 1, L"edytor_plus_crash.txt");
    HANDLE h = CreateFileW(p, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, 0, NULL); if (h == INVALID_HANDLE_VALUE) return EXCEPTION_CONTINUE_SEARCH;
    k = wsprintfA(b, "%08X at %08X ecx %08X eax %08X esi %08X calls:", c, e->ContextRecord->Eip, e->ContextRecord->Ecx, e->ContextRecord->Eax, e->ContextRecord->Esi);
    for (int i = 0; i < 400 && k < 500; i++) { if (IsBadReadPtr(sp + i, 4)) break; if (sp[i] > 0x401000 && sp[i] < 0x6E3000 && ((u8*)sp[i])[-5] == 0xE8) k += wsprintfA(b + k, " %X", sp[i]); }
    WriteFile(h, b, k, &w, NULL); WriteFile(h, "\r\n", 2, &w, NULL); CloseHandle(h); return EXCEPTION_CONTINUE_SEARCH;
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID x) {
    (void)x; if (why != DLL_PROCESS_ATTACH) return TRUE; g_me = h; language(); AddVectoredExceptionHandler(1, crash);
    put(0x43fa75, "\x0f\x84\x01\x02\0\0", "\x90\x90\x90\x90\x90\x90", 6);               // the "Building" category
    { u8 s[8] = { 0x6A, 0x0A, 0xE8, 0, 0, 0, 0, 0xC3 }; *(u32*)(s + 3) = 0x435b40 - 0x43633f; put(0x436338, "\xcc\xcc\xcc\xcc\xcc\xcc\xcc\xcc", (char*)s, 8); }
    put(0x6ebfa0 + 20, "\x90\x5b\x55\0", "\x38\x63\x43\0", 4);                          // the "Roads" command
    put(0x43b85b, "\x68\x81\x80\0\0", "\x68\xf1\x7f\0\0", 5); put(0x43b897, "\x68\x81\x80\0\0", "\x68\xf1\x7f\0\0", 5);   // its menu line and button stay
    put(0x43712e, "\x74\x0f", "\xeb\x0f", 2);                                           // saving with buildings
    call(0x4d2cfb, 0x468120, loadAsks); call(0x4d34f8, 0x468120, saveAsks); call(0x4371be, 0x4d3390, save);
    call(0x402e21, 0x42e930, players); call(0x438e64, 0x42e930, players); call(0x40cc8b, 0x407360, place); call(0x407b33, 0x407360, place); call(0x412f6f, 0x40ca50, addKind);
    call(0x437dc0, 0x41a8a0, roadClick); call(0x437eaf, 0x41a8a0, roadClick); call(0x43595f, 0x41a7d0, roadDouble); call(0x43598d, 0x41a7d0, roadDouble); call(0x4359cf, 0x41a7d0, roadDouble);
    call(0x435db9, 0x41a660, startClick); call(0x435de9, 0x41a6c0, startRight); call(0x43fb35, 0x43e7e0, listAdd);
    SetTimer(NULL, 0, 300, wait);
    if (g_bad) MessageBoxW(NULL, TR(L"This is not the known version of the editor (11758). The additional tools may not work.", L"To nie jest znana wersja edytora (11758). Dodatkowe narz\u0119dzia mog\u0105 nie dzia\u0142a\u0107."), L"Edytor+", MB_ICONWARNING);
    return TRUE;
}
