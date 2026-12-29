// Mod: the game speed key (V) goes on to x4 and x5. The game computes "speed mod 3 + 1"; this changes the 3.
// The speed itself is a normal game command, so nothing else has to change.
// Licence: GPL-3.0-or-later
#include "s2mod.h"
#include "sigs_game_speed.h"
S2_RUNTIME
#include "lang.h"

#define SPEED_COUNT 0x0061B594           // operand of "mov ecx, 3" in the sender of GE_Logic_SpeedUp
#define ICON_ROW    0x004916B3           // operand of "row = 704": the icon's row in uiGame.dds for every speed but 2
static const S2Host* g_host;
static int g_last, g_icons, g_message;

// uiGame.dds has a row of 64 pixels per speed: 640 for x2, 704 for x3; ours adds 768 for x4 .. 960 for x7
static void setIcon(int speed) {
    float row = (float)(640 + 64 * (speed < 3 ? 1 : speed > 7 ? 5 : speed - 2));
    if (g_icons && AT(ICON_ROW, 0, float) != row) g_host->writeCode(ICON_ROW, &row, 4);
}

static void __cdecl frame(void) {
    if (!GAME()) { g_last = 0; setIcon(3); return; }
    float f = AT(GAME_TIME(), 0x48, float);
    int now = (int)(f + 0.5f);
    if (now == g_last) return;
    if (now >= 1) setIcon(now);
    if (g_last && now >= 1 && g_message) {
        WCHAR t[40];
        wsprintfW(t, TR(L"Game speed \u00D7%d", L"Szybkość gry \u00D7%d"), now);
        g_host->toast(t);
    }
    if (now >= 1) g_last = now;
}

__declspec(dllexport) int __cdecl S2ModInit(const S2Host* host) {
    g_host = host;
    langInit(host); if (host->apiVersion != S2_API_VERSION || !GetPrivateProfileIntW(L"GameSpeed", L"Enabled", 1, host->ini)) return 0;
    for (int i = 0; i < (int)(sizeof(SIGS) / sizeof(SIGS[0])); i++)
        if (!host->sameBytes(SIGS[i].addr, SIGS[i].bytes, SIGS[i].len)) { host->log("game_speed", "game code differs"); return 0; }
    u32 max = GetPrivateProfileIntW(L"GameSpeed", L"Max", 5, host->ini);
    if (max < 3) max = 3;
    if (max > 7) max = 7;
    g_icons = GetPrivateProfileIntW(L"GameSpeed", L"Icons", 1, host->ini);
    g_message = GetPrivateProfileIntW(L"GameSpeed", L"Message", 0, host->ini);
    if (!host->writeCode(SPEED_COUNT, &max, 4)) return 0;
    char b[60]; wsprintfA(b, "speed key goes up to x%d", max); host->log("game_speed", b);
    host->onFrame(frame);
    return 1;
}
