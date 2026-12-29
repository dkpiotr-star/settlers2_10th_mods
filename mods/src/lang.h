// The language of the mods' texts: American English, or Polish when the settings ask for it.
// The game keeps the two letters of its language ("pl", "de" ...) from data\scripts\menu.cfg, and takes its texts from data\language\<letters>.
// [Mods] Language in s2mods.ini: en (the default), pl, or auto = Polish when the game itself runs in Polish. The names of buildings, goods and ranks are the ones of the game's Polish version.
// Asked anew each time, since the mods start before the game has read its settings.
// Licence: GPL-3.0-or-later
#pragma once
static int g_langSet = -1, g_langKnown;                 // -1: as the game
static void langInit(const S2Host* host) {
    static const u8 code[] = { 0xA1, 0xAC, 0x4A, 0x6C, 0x00, 0x85, 0xC0, 0x75, 0x3B }; WCHAR v[8];     // the game's own look at the object with its language
    g_langKnown = host->sameBytes(0x004FDB86, (const char*)code, sizeof(code));
    GetPrivateProfileStringW(L"Mods", L"Language", L"en", v, 8, host->ini);
    g_langSet = lstrcmpiW(v, L"pl") == 0 ? 1 : lstrcmpiW(v, L"en") == 0 ? 0 : -1;
}
static int langNow(void) {                              // 1 = Polish, 0 = English
    if (g_langSet >= 0) return g_langSet;
    u8* o = g_langKnown ? *(u8**)0x006C4AAC : NULL;     // a std::string at 0x0C: text at 0x10, length at 0x20, room at 0x24
    if (!o || AT(o, 0x20, u32) != 2 || AT(o, 0x24, u32) > 15) return 0;
    return (AT(o, 0x10, u8) | 32) == 'p' && (AT(o, 0x11, u8) | 32) == 'l';
}
#define LANG langNow()
#define TR(en, pl) (langNow() ? (pl) : (en))
static __attribute__((unused)) const WCHAR* plCount(int n, const WCHAR* one, const WCHAR* few, const WCHAR* many) {      // 1 drzewo, 2 drzewa, 5 drzew, 12 drzew, 22 drzewa
    int d = n % 10, h = n % 100; return n == 1 ? one : d >= 2 && d <= 4 && (h < 12 || h > 14) ? few : many;
}
