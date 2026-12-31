// d3d9.dll: loader for S2 mods. Loads bin\d3d9_community.dll (the Community Patch, renamed by the player; without it the system's own) and passes all
// Direct3D calls on to it, then loads every DLL in bin\s2mods\ (Vikings) or bin\s2mods\base\ (base game) or bin\s2mods\gog\ (base game from GOG). The game's exe is not modified on disk.
// Licence: GPL-3.0-or-later
#include "overlay.h"
#include "sigs_loader.h"

// This one file serves three programs, so it knows its places in each: Vikings (S2DNG_addon.exe 11758), the base game of the Gold Edition
// (S2DNG.exe 11757) and the one GOG sells (11757 as well, but another file, which unpacks itself when it starts)
enum { VIKINGS, BASE, GOG }; static int g_prog; static u32 __attribute__((used)) g_fpuSetup;
#define PLACE(vikings, base, gog) (g_prog == GOG ? (gog) : g_prog == BASE ? (base) : (vikings))
#define MAIN_LOOP_RETURN PLACE(0x004068A1, 0x00406881, 0x004068E1)
#define IAT_PEEKMESSAGEA PLACE(0x0066027C, 0x00654278, 0x00654278)
#define DISPATCH_CALL    PLACE(0x0061C6D4, 0x006112F4, 0x00611624)      // the call of "FPU setup" at the start of the game's command dispatcher
#define END_FRAME_CALL   PLACE(0x004011D5, 0x004011C7, 0x004011C7)      // the main loop's call of "end frame": EndScene + Present
#define IAT_ASYNCKEY     PLACE(0x00660248, 0x00654244, 0x00654244)
#define IAT_CREATEFILEA  PLACE(0x006601E0, 0x006541B4, 0x006541B4)
#define IAT_GETFOLDERA   PLACE(0x006601F8, 0x006541F4, 0x006541F8)
#define IAT_CREATEMUTEXA PLACE(0x00660040, 0x00654040, 0x00654040)
#define END_FRAME        PLACE(0x005182E0, 0x0050D900, 0x0050D760)
#define FPU_SETUP        PLACE(0x00447AB0, 0x00447520, 0x006F01E1)
#define RENDERER_DEVICE  0xB0
#define MAX_HOOKS 32

void* memset(void* d, int c, size_t n) { volatile u8* p = (u8*)d; while (n--) *p++ = (u8)c; return d; }
void* memcpy(void* d, const void* s, size_t n) { volatile u8* p = (u8*)d; const u8* q = (const u8*)s; while (n--) *p++ = *q++; return d; }

static WCHAR g_bin[MAX_PATH], g_modDir[MAX_PATH], g_ini[MAX_PATH], g_log[MAX_PATH];
static void (__cdecl* g_frame[MAX_HOOKS])(void);         static int g_frames;
static void (__cdecl* g_command[MAX_HOOKS])(const u8*);  static int g_commands;
static BOOL (WINAPI* g_peek)(LPMSG, HWND, UINT, UINT, UINT);
static int g_loaded;
static void (__cdecl* g_draw[MAX_HOOKS])(IDirect3DDevice9*, int, int);  static int g_draws;
static int (__cdecl* g_mouse[MAX_HOOKS])(void);          static int g_mice;
static SHORT (WINAPI* g_asyncKey)(int);
static OvSurface g_toast; static WCHAR g_toastText[128]; static DWORD g_toastUntil; static int g_toastNew, g_toastW;

static void __cdecl logText(const char* mod, const char* text) {
    char buf[512]; DWORD w; SYSTEMTIME t;
    GetLocalTime(&t);
    int n = wsprintfA(buf, "%02d:%02d:%02d  [%s] ", t.wHour, t.wMinute, t.wSecond, mod);
    for (; *text && n < 500; text++) buf[n++] = *text;
    buf[n++] = '\r'; buf[n++] = '\n';
    HANDLE h = CreateFileW(g_log, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    WriteFile(h, buf, n, &w, NULL);
    CloseHandle(h);
}
static void __cdecl addFrame(void (__cdecl* f)(void)) { if (g_frames < MAX_HOOKS) g_frame[g_frames++] = f; }
static void __cdecl addCommand(void (__cdecl* f)(const u8*)) { if (g_commands < MAX_HOOKS) g_command[g_commands++] = f; }
static int __cdecl sameBytes(u32 a, const char* s, int n) {
    MEMORY_BASIC_INFORMATION i;
    if (!VirtualQuery((void*)a, &i, sizeof(i)) || i.State != MEM_COMMIT || (i.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return 0;
    if (a + n > (u32)i.BaseAddress + i.RegionSize) return 0;
    for (int k = 0; k < n; k++) if (((u8*)a)[k] != (u8)s[k]) return 0;
    return 1;
}
static void __cdecl addDraw(void (__cdecl* f)(IDirect3DDevice9*, int, int)) { if (g_draws < MAX_HOOKS) g_draw[g_draws++] = f; }
static void __cdecl addMouse(int (__cdecl* f)(void)) { if (g_mice < MAX_HOOKS) g_mouse[g_mice++] = f; }
static void __cdecl toast(const WCHAR* t) { lstrcpynW(g_toastText, t, 128); g_toastUntil = GetTickCount() + 2500; g_toastNew = 1; }
static int __cdecl writeCode(u32 addr, const void* data, int n);
static S2Host g_host = { sizeof(S2Host), S2_API_VERSION, g_modDir, g_ini, logText, addFrame, addCommand, sameBytes, addDraw, addMouse, toast, writeCode };

static void drawToast(IDirect3DDevice9* dev, int w, int h) {
    static HFONT font;
    if (!g_toastUntil || (int)(g_toastUntil - GetTickCount()) < 0) { g_toastUntil = 0; return; }
    int th = h >= 1400 ? 44 : 32;
    if (!g_toast.px) { if (!ovInit(&g_toast, 1024, 64)) return; font = ovFont(th * 5 / 9, 1); }
    if (g_toastNew) {
        SIZE sz; HDC dc = g_toast.dc;
        SelectObject(dc, font); GetTextExtentPoint32W(dc, g_toastText, lstrlenW(g_toastText), &sz);
        g_toastW = sz.cx + th; if (g_toastW > 1024) g_toastW = 1024;
        ovFill(dc, 0, 0, 1024, 64, RGB(0, 0, 0));
        ovFill(dc, 0, 0, g_toastW, th, RGB(20, 34, 54)); ovFrame(dc, 0, 0, g_toastW, th, RGB(190, 140, 70));
        ovText(dc, font, 0, 0, g_toastW, th, RGB(255, 226, 160), DT_CENTER, g_toastText);
        GdiFlush();
        for (int y = 0; y < th; y++) for (int x = 0; x < g_toastW; x++) g_toast.px[y * 1024 + x] |= 0xE6000000;
        if (!ovUpload(&g_toast, dev, 64)) return;
        g_toastNew = 0;
    }
    OvState st;
    if (g_toast.dev == dev && ovBegin(dev, &st)) { ovQuad(dev, &g_toast, (float)((w - g_toastW) / 2), h * 0.09f, (float)g_toastW, (float)th, 0, 0, g_toastW, th, 0xFFFFFFFF); ovEnd(dev, &st); }
}

// replaces the call of the renderer's "end frame" in the main loop; the scene is still open here
static void __attribute__((fastcall)) endFrameHook(u8* renderer, void* edx, int present) {
    (void)edx;
    IDirect3DDevice9* dev = AT(renderer, RENDERER_DEVICE, IDirect3DDevice9*);
    if (present && dev && (g_draws || g_toastUntil) && IDirect3DDevice9_TestCooperativeLevel(dev) == D3D_OK) {
        IDirect3DSurface9* bb = NULL; D3DSURFACE_DESC d;
        if (SUCCEEDED(IDirect3DDevice9_GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) && bb) {
            IDirect3DSurface9_GetDesc(bb, &d); IDirect3DSurface9_Release(bb);
            for (int i = 0; i < g_draws; i++) g_draw[i](dev, d.Width, d.Height);
            drawToast(dev, d.Width, d.Height);
        }
    }
    ((void (THISCALL*)(u8*, int))END_FRAME)(renderer, present);
}

static HANDLE (WINAPI* g_createFile)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
static int g_replaced;
// The game opens every file here. A file ...\data\x\y is taken from bin\s2mods\data\x\y when there is one, so that
// changed pictures, texts or scripts need not overwrite the game's own.
static HANDLE WINAPI createFileHook(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD how, DWORD flags, HANDLE like) {
    if (name && how == OPEN_EXISTING && !(access & GENERIC_WRITE)) {
        const char* at = NULL;
        for (const char* p = name; *p; p++)
            if ((p == name || p[-1] == '\\' || p[-1] == '/') && (p[0] | 32) == 'd' && (p[1] | 32) == 'a' && (p[2] | 32) == 't' && (p[3] | 32) == 'a' && (p[4] == '\\' || p[4] == '/')) at = p;
        if (at && lstrlenA(at) < MAX_PATH) {
            WCHAR path[MAX_PATH * 2]; int n = lstrlenW(g_modDir);
            lstrcpyW(path, g_modDir);
            MultiByteToWideChar(CP_ACP, 0, at, -1, path + n, MAX_PATH);
            for (WCHAR* c = path + n; *c; c++) if (*c == '/') *c = '\\';
            DWORD a = GetFileAttributesW(path);
            if (a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY)) {
                HANDLE h = CreateFileW(path, access, share, sa, how, flags, like);
                if (h != INVALID_HANDLE_VALUE) {
                    if (g_replaced++ < 200) { char line[MAX_PATH + 40]; wsprintfA(line, "from s2mods: %s", at); logText("loader", line); }
                    return h;
                }
            }
        }
    }
    return g_createFile(name, access, share, sa, how, flags, like);
}

// A separate copy of the game, for training, can keep its own documents folder: [Loader] Documents = D:\\some\\folder
static char g_documents[MAX_PATH]; static HRESULT (WINAPI* g_getFolder)(HWND, int, HANDLE, DWORD, LPSTR);
static HRESULT WINAPI getFolderHook(HWND h, int id, HANDLE token, DWORD flags, LPSTR path) {
    if ((id & 0xFF) != 0x05 && (id & 0xFF) != 0x1C) return g_getFolder(h, id, token, flags, path);
    lstrcpyA(path, g_documents);
    return S_OK;
}

// The game runs only once at a time. A copy with its own documents folder must not keep the player from starting the real one.
static HANDLE (WINAPI* g_createMutex)(LPSECURITY_ATTRIBUTES, BOOL, LPCSTR);
static HANDLE WINAPI createMutexHook(LPSECURITY_ATTRIBUTES sa, BOOL own, LPCSTR name) {
    char t[200];
    if (!name || lstrlenA(name) > 160) return g_createMutex(sa, own, name);
    wsprintfA(t, "%s copy %u", name, (unsigned)GetCurrentProcessId());
    return g_createMutex(sa, own, t);
}

static SHORT WINAPI asyncKeyHook(int k) {               // the game's own reading of keys and mouse buttons
    if (k == VK_LBUTTON || k == VK_RBUTTON || k == VK_MBUTTON)
        for (int i = 0; i < g_mice; i++) if (g_mouse[i]()) return 0;
    return g_asyncKey(k);
}

static void loadMods(void) {
    WCHAR path[MAX_PATH * 2]; WIN32_FIND_DATAW fd; char line[200];
    const WCHAR* sub = g_prog == GOG ? L"gog\\" : g_prog == BASE ? L"base\\" : L"";
    lstrcpyW(path, g_modDir); lstrcatW(path, sub); lstrcatW(path, L"*.dll");
    HANDLE h = FindFirstFileW(path, &fd);
    if (h == INVALID_HANDLE_VALUE) { logText("loader", "no mods found"); return; }
    do {
        lstrcpyW(path, g_modDir); lstrcatW(path, sub); lstrcatW(path, fd.cFileName);
        HMODULE m = LoadLibraryW(path);
        int (__cdecl* init)(const S2Host*) = m ? (void*)GetProcAddress(m, "S2ModInit") : NULL;
        if (!init) wsprintfA(line, "%S: not loaded (error %d)", fd.cFileName, m ? 0 : (int)GetLastError());
        else wsprintfA(line, "%S: %s", fd.cFileName, init(&g_host) ? "active" : "off");
        logText("loader", line);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

// The game also learns of the mouse buttons from the messages of its window. A press that belongs to a mod, and its release, must not get there.
static void hideClick(MSG* m) {
    static u8 hidden[3]; int b; if (m->message < WM_LBUTTONDOWN || m->message > WM_MBUTTONDBLCLK) return;
    b = (m->message - WM_LBUTTONDOWN) / 3;
    if ((m->message - WM_LBUTTONDOWN) % 3 == 1) { if (!hidden[b]) return; hidden[b] = 0; }       // released
    else { hidden[b] = 0; for (int i = 0; i < g_mice; i++) if (g_mouse[i]()) hidden[b] = 1; if (!hidden[b]) return; }
    m->message = WM_NULL; m->wParam = 0; m->lParam = 0;
}
static BOOL WINAPI peekHook(LPMSG m, HWND h, UINT a, UINT b, UINT r) {
    BOOL res = g_peek(m, h, a, b, r);
    if (res && (r & PM_REMOVE)) hideClick(m);
    if (!res && (u32)__builtin_return_address(0) == MAIN_LOOP_RETURN) {   // game's main loop, between two frames
        if (!g_loaded) { g_loaded = 1; loadMods(); }
        for (int i = 0; i < g_frames; i++) g_frame[i]();
    }
    return res;
}

static void __cdecl __attribute__((used)) commandSeen(const u8* cmd) { for (int i = 0; i < g_commands; i++) g_command[i](cmd); }

// replaces the call that sets up the FPU in the dispatcher; the command is the dispatcher's argument
__attribute__((naked)) static void dispatchHook(void) {
    __asm__ volatile(
        "pushal\n pushfl\n"
        "pushl 52(%esp)\n"                 // 36 saved + return address + edi + esi + dispatcher's return address
        "call _commandSeen\n addl $4, %esp\n"
        "popfl\n popal\n"
        "pushl _g_fpuSetup\n ret\n");
}

static int __cdecl writeCode(u32 addr, const void* data, int n) {
    DWORD old;
    if (!VirtualProtect((void*)addr, n, PAGE_EXECUTE_READWRITE, &old)) return 0;
    memcpy((void*)addr, data, n);
    VirtualProtect((void*)addr, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void*)addr, n);
    return 1;
}

static const char* differs(const Sig* s, int n) { for (; n > 0; n--, s++) if (!sameBytes(s->addr, s->bytes, s->len)) return s->name; return NULL; }
static void __cdecl __attribute__((used)) installHooks(void) {
    char g_iniA[MAX_PATH]; WideCharToMultiByte(CP_ACP, 0, g_ini, -1, g_iniA, MAX_PATH, NULL, NULL);
    char line[100];
    if ((u32)GetModuleHandleW(NULL) != 0x00400000) { logText("loader", "not the expected program: mods stay off"); return; }
    const char* no = differs(SIGS, sizeof(SIGS) / sizeof(SIGS[0]));
    if (no) {
        g_prog = !differs(SIGS_BASE, sizeof(SIGS_BASE) / sizeof(SIGS_BASE[0])) ? BASE : !differs(SIGS_GOG, sizeof(SIGS_GOG) / sizeof(SIGS_GOG[0])) ? GOG : -1;
        if (g_prog < 0) { wsprintfA(line, "this program is neither Vikings 11758 (Gold) nor the base game 11757 (Gold or GOG), mods stay off: %s", no); logText("loader", line); return; }
    }
    g_fpuSetup = FPU_SETUP;
    *(void**)&g_peek = *(void**)IAT_PEEKMESSAGEA;
    void* hook = (void*)peekHook;
    u8 call[5] = { 0xE8 };
    *(u32*)(call + 1) = (u32)dispatchHook - (DISPATCH_CALL + 5);
    *(void**)&g_asyncKey = *(void**)IAT_ASYNCKEY;
    *(void**)&g_createFile = *(void**)IAT_CREATEFILEA;
    void* fileHook = (void*)createFileHook;
    void* keyHook = (void*)asyncKeyHook; u8 end[5] = { 0xE8 };
    *(u32*)(end + 1) = (u32)endFrameHook - (END_FRAME_CALL + 5);
    if (!writeCode(END_FRAME_CALL, end, 5) || !writeCode(IAT_ASYNCKEY, &keyHook, 4) || !writeCode(IAT_CREATEFILEA, &fileHook, 4) || !writeCode(DISPATCH_CALL, call, 5) || !writeCode(IAT_PEEKMESSAGEA, &hook, 4)) { logText("loader", "could not install the hooks"); return; }
    if (GetPrivateProfileStringA("Loader", "Documents", "", g_documents, MAX_PATH, g_iniA)) {
        void* mutexHook = (void*)createMutexHook; *(void**)&g_createMutex = *(void**)IAT_CREATEMUTEXA; writeCode(IAT_CREATEMUTEXA, &mutexHook, 4);
        void* folderHook = (void*)getFolderHook; *(void**)&g_getFolder = *(void**)IAT_GETFOLDERA;
        logText("loader", writeCode(IAT_GETFOLDERA, &folderHook, 4) ? "own documents folder" : "could not change the documents folder");
    }
    logText("loader", g_prog == GOG ? "base game 11757 (GOG) found, hooks installed" : g_prog == BASE ? "base game 11757 (Gold) found, hooks installed" : "Vikings 11758 (Gold) found, hooks installed");
}

// The program from GOG is packed (UPX): when this DLL is loaded, its code is not there yet. Its unpacker ends with a jump to the game's
// first instruction. That jump leads here first; by then code and import table are complete.
#define GOG_JUMP  0x00723A5D
__attribute__((naked)) static void unpacked(void) {
    __asm__ volatile("pushal\n pushfl\n call _installHooks\n popfl\n popal\n pushl $0x0059D784\n ret\n");
}
static int packed(void) {
    if ((u32)GetModuleHandleW(NULL) != 0x00400000 || !sameBytes(GOG_JUMP - 3, "\x83\xEC\x80\xE9\x22\x9D\xE7\xFF", 8)) return 0;
    u32 to = (u32)unpacked - (GOG_JUMP + 5); return writeCode(GOG_JUMP + 1, &to, 4);
}

// ---- Direct3D pass-through ----
#define FORWARDS(X) X(D3DPERF_BeginEvent) X(D3DPERF_EndEvent) X(D3DPERF_GetStatus) X(D3DPERF_QueryRepeatFrame) \
    X(D3DPERF_SetMarker) X(D3DPERF_SetOptions) X(D3DPERF_SetRegion) X(DebugSetLevel) X(DebugSetMute) \
    X(Direct3D9EnableMaximizedWindowedModeShim) X(Direct3DCreate9) X(Direct3DCreate9Ex) \
    X(Direct3DShaderValidatorCreate9) X(PSGPError) X(PSGPSampleTexture)
#define X(n) FARPROC p_##n; __attribute__((naked)) void f_##n(void) { __asm__ volatile("jmp *_p_" #n); }
FORWARDS(X)
#undef X

static HMODULE g_next;
BOOL WINAPI DllMainCRTStartup(HINSTANCE self, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(self);
    WCHAR path[MAX_PATH]; char line[120];
    DWORD n = GetModuleFileNameW(self, g_bin, MAX_PATH - 40);
    if (!n || n >= MAX_PATH - 40) return FALSE;
    while (n && g_bin[n - 1] != '\\') n--;
    g_bin[n] = 0;
    lstrcpyW(g_modDir, g_bin);  lstrcatW(g_modDir, L"s2mods\\");
    lstrcpyW(g_ini, g_modDir);  lstrcatW(g_ini, L"s2mods.ini");
    lstrcpyW(g_log, g_modDir);  lstrcatW(g_log, L"s2mods");
    WCHAR copy[8]; DWORD c = GetEnvironmentVariableW(L"S2_TRAIN", copy, 8); if (c && c < 8) lstrcatW(g_log, copy);     // several copies at once, for training
    lstrcatW(g_log, L".log");
    DeleteFileW(g_log);
    logText("loader", "S2 mods 1.8.13");
    lstrcpyW(path, g_bin); lstrcatW(path, L"d3d9_community.dll");
    g_next = LoadLibraryW(path);
    if (g_next) logText("loader", "Community Patch loaded (d3d9_community.dll)");
    else {
        wsprintfA(line, "d3d9_community.dll not loaded (error %d), using the system's Direct3D", (int)GetLastError());
        logText("loader", line);
        GetSystemDirectoryW(path, MAX_PATH - 12); lstrcatW(path, L"\\d3d9.dll");
        g_next = LoadLibraryW(path);
        if (!g_next) return FALSE;
    }
#define X(n) p_##n = GetProcAddress(g_next, #n);
    FORWARDS(X)
#undef X
    if (!packed()) installHooks();
    return TRUE;
}
