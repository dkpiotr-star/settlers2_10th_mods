// From the game's own patterns.lua and deposits.lua: the grounds where trees and grain can grow, and how many stones are in each kind of rock.
#pragma once
static const u32 PLANTABLE[] = { 0x4545FAC1, 0x4545FAC2, 0x4545FAC3, 0x4545FAC4, 0x4545FAC5, 0x4545FAC6, 0x4545FAC7, 0x4545FAC9, 0x680004E6, 0xBFE4E8E3, 0xCA56701A, 0xDE5E1110, 0xF67ADB70, 0xFA1CA560, 0xFA1CA561, 0xFA1CA562, 0xFA1CA563, 0xFA1CA571 };
static const struct { u32 id; int stones; } ROCK[] = { { 0x9F1BD60E, 1 }, { 0x5BB1115E, 2 }, { 0x21EF5BEE, 3 }, { 0x1946CD8E, 4 }, { 0x5D936A9E, 5 }, { 0xE42BA2FE, 6 }, { 0x1DAB7FD0, 1 }, { 0x1DAB7FD1, 2 }, { 0x1DAB7FD2, 3 }, { 0x1DAB7FD3, 4 }, { 0x1DAB7FD4, 5 }, { 0x1DAB7FD5, 6 } };
