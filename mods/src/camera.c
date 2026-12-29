// Mod: places to come back to. Ctrl + 1..9 remembers what the camera looks at, Shift + 1..9 goes back there.
// Ctrl + Shift + a digit is left to the other mods (traffic.c). The places last as long as the game runs on this map. It only moves the camera.
// Licence: GPL-3.0-or-later
#include "s2mod.h"
#include "sigs_camera.h"
S2_RUNTIME
#include "lang.h"

static const S2Host* g_host; static u8* g_world; static int g_test;
static struct { int set; float at[6]; } g_mark[10];      // where the camera looks, and from which side
static u8* eye(void) { u8* gui = ((u8* (*)(void))0x0047C4E0)(); u8* s = gui ? AT(gui, 0xCC, u8*) : NULL; return s ? s + 0x3170 : NULL; }
static int closeTo(const u8* e, const float* at) { float x = AT(e, 0x58, float) - at[0], y = AT(e, 0x5C, float) - at[1], z = AT(e, 0x60, float) - at[2]; return x * x + y * y + z * z < 2500.0f; }
static void keep(int i) { u8* e = eye(); WCHAR t[60]; if (!e) return; memcpy(g_mark[i].at, e + 0x58, 24); g_mark[i].set = 1; wsprintfW(t, TR(L"Place %d remembered (Shift + %d goes there)", L"Miejsce %d zapamiętane (Shift + %d: powrót)"), i, i); g_host->toast(t); }
static void go(int i) { u8* e = eye(); WCHAR t[60]; if (!e) return; if (!g_mark[i].set) { wsprintfW(t, TR(L"Place %d is empty: Ctrl + %d remembers it", L"Miejsce %d jest puste (Ctrl + %d: zapamiętaj)"), i, i); g_host->toast(t); return; } memcpy(e + 0x58, g_mark[i].at, 24); AT(e, 0x28, u32) = AT(e, 0x2C, u32) = 0; }
static void __cdecl frame(void) {
    static u8 was[10]; u8* game = GAME(); u8* w = game ? AT(game, GAME_WORLD, u8*) : NULL; DWORD pid = 0; HWND h = GetForegroundWindow();
    if (w != g_world) { g_world = w; memset(g_mark, 0, sizeof(g_mark)); }
    if (g_test && w && AT(game, 0x58, u8*)) { static int n; n++; u8* e = eye(); char t[100]; if (n == 20) keep(1); if (n == 30 && e) AT(e, 0x58, float) += 300.0f; if (n == 40 && e) { wsprintfA(t, "moved away: %d", !closeTo(e, g_mark[1].at)); g_host->log("camera", t); go(1); } if (n == 50 && e) { wsprintfA(t, "back: %d", closeTo(e, g_mark[1].at)); g_host->log("camera", t); } }
    int fg = h && (GetWindowThreadProcessId(h, &pid), pid == GetCurrentProcessId()), ctrl = GetAsyncKeyState(VK_CONTROL) & 0x8000, shift = GetAsyncKeyState(VK_SHIFT) & 0x8000;
    for (int i = 1; i < 10; i++) { int d = (GetAsyncKeyState('0' + i) & 0x8000) != 0; if (d && !was[i] && fg && w) { if (ctrl && shift) ; else if (ctrl) keep(i); else if (shift) go(i); } was[i] = (u8)d; }
}
__declspec(dllexport) int __cdecl S2ModInit(const S2Host* host) {
    g_host = host;
    langInit(host); if (host->apiVersion != S2_API_VERSION || !GetPrivateProfileIntW(L"Camera", L"Enabled", 1, host->ini)) return 0;
    for (int i = 0; i < (int)(sizeof(SIGS) / sizeof(SIGS[0])); i++)
        if (!host->sameBytes(SIGS[i].addr, SIGS[i].bytes, SIGS[i].len)) { char t[120]; wsprintfA(t, "game code differs: %s", SIGS[i].name); host->log("camera", t); return 0; }
    g_test = GetPrivateProfileIntW(L"Camera", L"Test", 0, host->ini); host->onFrame(frame); host->log("camera", "ready");
    return 1;
}
