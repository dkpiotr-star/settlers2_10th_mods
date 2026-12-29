// "Has all goods" of a building (0x5ED340), without a side effect of the game's own function: for a building that makes no good
// (forester) it looks up the good FFFFFFFF, and the game's list of goods then gets an empty entry, seen as one icon too many
// left of the first one in the window "Goods". Same answers as the original.
#pragma once
static inline int hasAll(u8* b) {
    if (AT(AT(b, B_TYPE, u8*), 0x44, u32) != 0xFFFFFFFFu) return ((int (THISCALL*)(u8*))0x005ED340)(b + 0x258) & 0xFF;
    if (!AT(b, 0xB8, u32) || !AT(b, 0x260, u8)) return 0;                                                   // nobody works there, or it is stopped
    if (AT(((u8* (THISCALL*)(u8*, int))0x005E93E0)(b + 0xB0, 0), 0x58, u32) != 0x59B7633Eu) return 1;
    return AT(((u8* (THISCALL*)(u8*))0x005E5390)(b + 0x3C), 0x18, int) > 0;
}
#define HAS_ALL(b) hasAll(b)
