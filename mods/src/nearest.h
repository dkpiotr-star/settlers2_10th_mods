// The nearest warehouse a building can send goods to by road. The game's own search (NEAREST_DEPOT) is made for fetching: it only
// finds a warehouse that has the wanted good in stock, so with none left it says "no road". This one asks for the road alone.
// It fills the game's route caches: only in the command step.
#pragma once
static u8* nearestStore(u8* b) {
    u8 *w = AT(GAME(), GAME_WORLD, u8*), *roads = AT(GAME(), 0x50, u8*), *from = FLAG_OF(b), *best = NULL; int least = -1; if (!roads || !from) return NULL;
    for (u8** q = AT(w, 0x40, u8**); q != AT(w, 0x44, u8**); q++) {
        if (*q == b || AT(*q, B_PLAYER, u8*) != AT(b, B_PLAYER, u8*) || AT(*q, B_WORK_A, float) > 0.0f || AT(*q, B_WORK_B, float) > 0.0f) continue;
        u8* to = FLAG_OF(*q); if (!to || !(((int (THISCALL*)(u8*, u8*, u8*, int))0x0052F070)(roads, from, to, 1) & 0xFF)) continue;
        int far_ = ((int (THISCALL*)(u8*, u8*, u8*, int))0x00532E30)(roads, from, to, 1); if (!best || (far_ >= 0 && (least < 0 || far_ < least))) { best = *q; least = far_; }
    }
    return best;
}
