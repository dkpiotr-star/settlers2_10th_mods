// The parchment at the end of a game (window 7: victory or defeat; 0x21 and 0x25: the end of a campaign mission) opens in the
// middle of the screen. endOpened() says once that it has just appeared, so that a mod's window can close and not cover it.
#pragma once
static int g_endWas, g_endOk;
static void endInit(const S2Host* host) { g_endOk = host->sameBytes(0x0047AD00, "\x8b\x44\x24\x04\x8b\x4c\x81\x14\x8b\x11\xff\x52\x0c\xc2\x04\x00", 16) && host->sameBytes(0x0047C4E0, "\x6a\xff\x68", 3); }
static int endOpened(void) {
    static const int end[3] = { 7, 0x21, 0x25 }; int now = 0, was = g_endWas; if (!g_endOk) return 0;
    u8* gui = ((u8* (*)(void))0x0047C4E0)();
    if (gui) for (int i = 0; i < 3; i++) if (AT(gui, 0x14 + 4 * end[i], u8*) && ((int (THISCALL*)(u8*, int))0x0047AD00)(gui, end[i]) & 0xFF) now = 1;
    g_endWas = now; return now && !was;
}
