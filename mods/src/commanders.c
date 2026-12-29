// Mod: the strongest computer player (the fourth choice of Better AI) gets its own figure in the menu, a commander of its nation.
// The game takes the picture at "nation, strength" and knows three strengths. For the fourth it went on to the right and showed
// the weakest man of the next nation. The commanders lie in s2mods\data\gfx\uiElements0.dds, which looks\commanders.py makes.
// This mod only shows something else, nothing of the rules changes.
// Licence: GPL-3.0-or-later
#include "gameart.h"
#include "sigs_commanders.h"
S2_RUNTIME

#define FIGURE_X 0x00489560                             // int __cdecl (nation, strength)
static const u32 CALLS[] = { 0x004EA07E, 0x004A62A2 };  // menu, list of the players
static const struct { u32 at; int lit; } ROWS[] = { { 0x004EA0D8, 0 }, { 0x004EA16B, 1 }, { 0x004EA1EB, 1 }, { 0x004A630F, 0 }, { 0x004A63D3, 0 } };       // "y = 512" or "y = 600" in the code behind these calls
#define ROW_COUNT ((int)(sizeof(ROWS) / sizeof(ROWS[0])))
static const S2Host* g_host; static int g_have = -1;

static int __cdecl figure(int nation, int strength) {
    int mine = strength == 3 && nation >= 0 && nation < 4, y = 0;
    if (mine && g_have < 0) {                           // is the picture with the commanders there?
        static Art a; g_have = artLoad(g_host, &a, "uielements0.dds") && a.px && a.w == 1024 && a.px[48 * 1024 + 896 + 24] >> 24 && a.px[224 * 1024 + 956 + 24] >> 24;
        artFree(a.px); a.px = NULL; g_host->log("commanders", g_have ? "pictures found" : "no pictures, the strongest of the normal figures is shown");
    }
    if (mine && !g_have) { mine = 0; strength = 2; }
    if (mine) y = 8 + nation / 2 * 176;
    for (int i = 0; i < ROW_COUNT; i++) { float v = (float)(mine ? y + ROWS[i].lit * 88 : ROWS[i].lit ? 600 : 512); if (*(float*)ROWS[i].at != v) *(float*)ROWS[i].at = v; }
    return mine ? 896 + nation % 2 * 60 : ((int (__cdecl*)(int, int))FIGURE_X)(nation, strength);
}
__declspec(dllexport) int __cdecl S2ModInit(const S2Host* host) {
    char t[120]; DWORD old; g_host = host;
    if (host->apiVersion != S2_API_VERSION || !GetPrivateProfileIntW(L"Commanders", L"Enabled", 1, host->ini)) return 0;
    for (int i = 0; i < (int)(sizeof(SIGS) / sizeof(SIGS[0])); i++)
        if (!host->sameBytes(SIGS[i].addr, SIGS[i].bytes, SIGS[i].len)) { wsprintfA(t, "game code differs: %s", SIGS[i].name); host->log("commanders", t); return 0; }
    for (int i = 0; i < ROW_COUNT; i++) {
        if (*(float*)ROWS[i].at != (ROWS[i].lit ? 600.0f : 512.0f)) { wsprintfA(t, "game code differs: row %d", i); host->log("commanders", t); return 0; }
        if (!VirtualProtect((void*)ROWS[i].at, 4, PAGE_EXECUTE_READWRITE, &old)) return 0;
    }
    for (int i = 0; i < 2; i++) { u8 c[5] = { 0xE8 }; *(u32*)(c + 1) = (u32)figure - (CALLS[i] + 5); if (!host->writeCode(CALLS[i], c, 5)) return 0; }
    host->log("commanders", "ready"); return 1;
}
