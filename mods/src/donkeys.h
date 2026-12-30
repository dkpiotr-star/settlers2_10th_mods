// The game counts what a building has made at +0x264, but not for a donkey farm: a donkey walks out as one of the "people".
// This counts it there too, at the one place where the farm sends a donkey out. The game itself reads the number only for
// buildings that make two goods in turn, so nothing else changes. Included by stats.c and report.c: whoever comes first sets it.
// Licence: GPL-3.0-or-later
#define DONKEY_CALL 0x004F9214                          // the farm's worker: "a donkey appears at the door of the building"
static u8* THISCALL donkeyMade(u8* people, u8* player, int* door, const u32* what) {
    AT(door, 0x264 - B_DOOR, int)++;                     // the door is at B_DOOR of the building, +0x530 in Vikings
    return ((u8* (THISCALL*)(u8*, u8*, int*, const u32*))0x004F53F0)(people, player, door, what);
}
static void donkeysInit(const S2Host* host) {
    u8 c[5] = { 0xE8 }; *(u32*)(c + 1) = (u32)donkeyMade - (DONKEY_CALL + 5);
    if (host->sameBytes(0x004F920C, "\x81\xC7\x30\x05\x00\x00\x57\x52\xE8\xD7\xC1\xFF\xFF", 13)) host->writeCode(DONKEY_CALL, c, 5);
}
