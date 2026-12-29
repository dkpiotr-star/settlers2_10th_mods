// The goods, with their place in the game's picture of icons. The twelve tools come last.
// A donkey in a warehouse is one of the "people" (good_donkey, D4157C5F). The ware "donkey" (2448356E) only gives the icon and is never in stock.
#pragma once
#define GOODS 32
#define TOOLS 20
static const struct { u32 id; const WCHAR* name[2]; int col, row; } GOOD[GOODS] = {
    { 0xCD6EC133, { L"Wood", L"Pnie" }, 0, 0 },
    { 0xC5C945A3, { L"Boards", L"Deski" }, 1, 0 },
    { 0x55E952D3, { L"Stone", L"Kamień" }, 2, 0 },
    { 0x17626A03, { L"Grain", L"Zboże" }, 4, 0 },
    { 0xE70C72D3, { L"Flour", L"Mąka" }, 5, 0 },
    { 0xA9676263, { L"Water", L"Woda" }, 9, 0 },
    { 0xBB5D0683, { L"Pigs", L"Świnie" }, 3, 0 },
    { 0x4012E5A3, { L"Fish", L"Ryby" }, 6, 0 },
    { 0xAD0D6C63, { L"Meat", L"Mięso" }, 7, 0 },
    { 0x90AB8923, { L"Bread", L"Chleb" }, 8, 0 },
    { 0x7068DCD3, { L"Coal", L"Węgiel" }, 3, 1 },
    { 0xEC5020BE, { L"Iron ore", L"Ruda żelaza" }, 1, 1 },
    { 0x8198BF23, { L"Iron", L"Żelazo" }, 4, 1 },
    { 0x4F41C633, { L"Gold", L"Złoto" }, 2, 1 },
    { 0x499D4C63, { L"Coins", L"Monety" }, 5, 1 },
    { 0x58647DA3, { L"Beer", L"Piwo" }, 0, 1 },
    { 0xA8483903, { L"Swords", L"Miecze" }, 8, 2 },
    { 0x1EEBCF03, { L"Shields", L"Tarcze" }, 9, 2 },
    { 0xD4157C5F, { L"Donkeys", L"Osły" }, 5, 3 },
    { 0xF63DE553, { L"Boats", L"Łodzie" }, 0, 3 },
    { 0x6CC2D2D3, { L"Tongs", L"Szczypce" }, 6, 1 },
    { 0xE1281613, { L"Axe", L"Siekiera" }, 7, 1 },
    { 0xF2B7453E, { L"Cleaver", L"Tasak" }, 5, 2 },
    { 0x3788FFC3, { L"Saw", L"Piła" }, 8, 1 },
    { 0x69C15033, { L"Hammer", L"Młot" }, 0, 2 },
    { 0x67C04E73, { L"Shovel", L"Łopata" }, 1, 2 },
    { 0xED76AE73, { L"Crucible", L"Kocioł" }, 2, 2 },
    { 0xF3F3DCC3, { L"Fishing rod", L"Wędka" }, 3, 2 },
    { 0x1CEACD43, { L"Scythe", L"Kosa" }, 4, 2 },
    { 0x45D899E3, { L"Pickaxe", L"Kilof" }, 9, 1 },
    { 0xC2049323, { L"Rolling pin", L"Wałek" }, 6, 2 },
    { 0x79F34393, { L"Bow", L"Włócznia" }, 7, 2 } };
