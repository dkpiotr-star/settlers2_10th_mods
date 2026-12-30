// Mod: the strongest computer player (the fourth choice of Better AI) gets its own figure in the menu, a commander of its nation.
// The game takes the picture at "nation, strength" and knows three strengths. For the fourth it went on to the right and showed
// the weakest man of the next nation. The commanders lie in s2mods\data\gfx\uiElements0.dds, which looks\commanders.py makes.
// This mod only shows something else, nothing of the rules changes.
// Licence: GPL-3.0-or-later
#include "gameart.h"
#include "sigs_commanders.h"
S2_RUNTIME

#ifdef S2_BASE                                          // the base game works the place out itself, and its list of players shows no strengths
#define NATIONS 3
static int __cdecl gameFigure(int nation, int strength) { return (nation * 3 + strength) * 56 + 16; }
static const struct { u32 at; int lit; } ROWS[] = { { BASE_AT(0x004DFCF9), 0 }, { BASE_AT(0x004DFD87), 1 }, { BASE_AT(0x004DFE04), 1 } };
#else
#define NATIONS 4
#define gameFigure ((int (__cdecl*)(int, int))0x00489560)
static const u32 CALLS[] = { 0x004EA07E, 0x004A62A2 };  // menu, list of the players
static const struct { u32 at; int lit; } ROWS[] = { { 0x004EA0D8, 0 }, { 0x004EA16B, 1 }, { 0x004EA1EB, 1 }, { 0x004A630F, 0 }, { 0x004A63D3, 0 } };       // "y = 512" or "y = 600" in the code behind these calls
#endif
#define ROW_COUNT ((int)(sizeof(ROWS) / sizeof(ROWS[0])))
static const S2Host* g_host; static int g_have = -1;

static int __cdecl figure(int nation, int strength) {
    int mine = strength == 3 && nation >= 0 && nation < NATIONS, y = 0;
    if (mine && g_have < 0) {                           // is the picture with the commanders there?
        static Art a; g_have = artLoad(g_host, &a, "uielements0.dds") && a.px && a.w == 1024 && a.px[48 * 1024 + 896 + 24] >> 24 && a.px[224 * 1024 + 956 + 24] >> 24;
        artFree(a.px); a.px = NULL; g_host->log("commanders", g_have ? "pictures found" : "no pictures, the strongest of the normal figures is shown");
    }
    if (mine && !g_have) { mine = 0; strength = 2; }
    if (mine) y = 8 + nation / 2 * 176;
    for (int i = 0; i < ROW_COUNT; i++) { float v = (float)(mine ? y + ROWS[i].lit * 88 : ROWS[i].lit ? 600 : 512); if (*(float*)ROWS[i].at != v) *(float*)ROWS[i].at = v; }
    return mine ? 896 + nation % 2 * 60 : gameFigure(nation, strength);
}
#ifdef S2_BASE                                          // eax nation, ecx strength; wanted: edx
__asm__(".globl _figureStub\n_figureStub:\n pushl %eax\n pushl %ecx\n pushl %ecx\n pushl %eax\n call _figureC\n addl $8, %esp\n movl %eax, %edx\n popl %ecx\n popl %eax\n ret\n");
extern void figureStub(void); __attribute__((used)) int __cdecl figureC(int nation, int strength) { return figure(nation, strength); }
static int patch(const S2Host* host) {
    u8 c[14] = { 0xE8, 0, 0, 0, 0, 0x57, 0x6A, 0x0B, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90 }; *(u32*)(c + 1) = (u32)figureStub - (BASE_AT(0x004DFC9B) + 5);
    return host->sameBytes(BASE_AT(0x004DFC9B), "\x8D\x14\x41\x03\xD0\x6B\xD2\x38\x57\x6A\x0B\x83\xC2\x10", 14) && host->writeCode(BASE_AT(0x004DFC9B), c, 14);
}
#else
static int patch(const S2Host* host) {
    for (int i = 0; i < 2; i++) { u8 c[5] = { 0xE8 }; *(u32*)(c + 1) = (u32)figure - (CALLS[i] + 5); if (!host->writeCode(CALLS[i], c, 5)) return 0; }
    return 1;
}
#endif
__declspec(dllexport) int __cdecl S2ModInit(const S2Host* host) {
    char t[120]; DWORD old; g_host = host;
    if (host->apiVersion != S2_API_VERSION || !GetPrivateProfileIntW(L"Commanders", L"Enabled", 1, host->ini)) return 0;
    for (int i = 0; i < (int)(sizeof(SIGS) / sizeof(SIGS[0])); i++)
        if (!host->sameBytes(SIGS[i].addr, SIGS[i].bytes, SIGS[i].len)) { wsprintfA(t, "game code differs: %s", SIGS[i].name); host->log("commanders", t); return 0; }
    for (int i = 0; i < ROW_COUNT; i++) {
        if (*(float*)ROWS[i].at != (ROWS[i].lit ? 600.0f : 512.0f)) { wsprintfA(t, "game code differs: row %d", i); host->log("commanders", t); return 0; }
        if (!VirtualProtect((void*)ROWS[i].at, 4, PAGE_EXECUTE_READWRITE, &old)) return 0;
    }
    if (!patch(host)) { host->log("commanders", "game code differs: figure"); return 0; }
    host->log("commanders", "ready"); return 1;
}
