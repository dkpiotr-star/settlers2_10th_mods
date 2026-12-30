// Mod: limits for the production. For each good the player chooses: stop all its workshops when so many are in the
// warehouses, and start them again when few are left. Example: donkeys, start below 10, stop at 30.
//
// The mod presses the game's own "stop production" button (command 0x2000B) of the player's own buildings, nothing
// else, so it works in network games also when the other players do not have it. A workshop the player stopped by
// himself stays stopped, and one he starts again by hand is left alone until the next change.
// Licence: GPL-3.0-or-later
#include "panel.h"
#include "sigs_production.h"
S2_RUNTIME
#include "lang.h"

#define CMD_VTABLE     0x00662FC8
#define CMD_PRODUCTION CMD_NO(0x0B)
#define B_RUNNING      0x260
#define PLAYER_STOCK   0x114
#define SECONDS()      AT(GAME(), GAME_SECONDS, float)
#define IN_STOCK(p, g) (((int (THISCALL*)(u8*, const u32*))0x004621E0)((p) + PLAYER_STOCK, (g)))
#define MAX_HELD       400
enum { A_SWITCH = 10, A_LOW, A_HIGH };
typedef struct { u32 vtable, type, senderId, slot, idLo, idHi; } Command;

// Donkeys count as people in the warehouses (good_donkey); the ware 2448356E is never in stock
typedef struct { const WCHAR* name[2]; const WCHAR* key; u32 id, id2; int col, row; const char* made[2]; int low, high; } Good;     // id2: the lower stock of the two counts
static const Good GOOD[] = {
    { { L"Donkeys", L"Osły" }, L"Donkeys", 0xD4157C5F, 0, 5, 3, { "Donkey Breeding" }, 10, 30 },
    { { L"Weapons", L"Broń" }, L"Weapons", 0xA8483903, 0x1EEBCF03, 8, 2, { "Smithy" }, 10, 30 },
    { { L"Coins", L"Monety" }, L"Coins", 0x499D4C63, 0, 5, 1, { "Mint" }, 10, 30 },
    { { L"Iron", L"Żelazo" }, L"Iron", 0x8198BF23, 0, 4, 1, { "Smeltery" }, 10, 30 },
    { { L"Coal", L"Węgiel" }, L"Coal", 0x7068DCD3, 0, 3, 1, { "Coal Mine" }, 20, 60 },
    { { L"Iron ore", L"Ruda żelaza" }, L"IronOre", 0xEC5020BE, 0, 1, 1, { "Iron Mine" }, 20, 60 },
    { { L"Gold", L"Złoto" }, L"Gold", 0x4F41C633, 0, 2, 1, { "Gold Mine" }, 20, 60 },
    { { L"Wood", L"Pnie" }, L"Wood", 0xCD6EC133, 0, 0, 0, { "WoodcutterHut", "ForesterHouse" }, 20, 60 },
    { { L"Boards", L"Deski" }, L"Boards", 0xC5C945A3, 0, 1, 0, { "Sawmill" }, 40, 100 },
    { { L"Stone", L"Kamień" }, L"Stone", 0x55E952D3, 0, 2, 0, { "Stone Pit", "Stone Mine" }, 40, 100 },
    { { L"Fish", L"Ryby" }, L"Fish", 0x4012E5A3, 0, 6, 0, { "FisherHut" }, 20, 60 },
    { { L"Meat", L"Mięso" }, L"Meat", 0xAD0D6C63, 0, 7, 0, { "Slaughter House", "HuntingLodge" }, 20, 60 },
    { { L"Bread", L"Chleb" }, L"Bread", 0x90AB8923, 0, 8, 0, { "Bakery" }, 20, 60 },
    { { L"Flour", L"Mąka" }, L"Flour", 0xE70C72D3, 0, 5, 0, { "Mill" }, 20, 60 },
    { { L"Grain", L"Zboże" }, L"Grain", 0x17626A03, 0, 4, 0, { "Farm" }, 30, 80 },
    { { L"Pigs", L"Świnie" }, L"Pigs", 0xBB5D0683, 0, 3, 0, { "Piggerey" }, 10, 30 },
    { { L"Beer", L"Piwo" }, L"Beer", 0x58647DA3, 0, 0, 1, { "Brewery" }, 20, 60 },
    { { L"Water", L"Woda" }, L"Water", 0xA9676263, 0, 9, 0, { "Spring" }, 20, 60 },
};
#define GOODS ((int)(sizeof(GOOD) / sizeof(GOOD[0])))
static const S2Host* g_host;
static struct { int on, low, high, hold, seen, stock, all, running; } g_set[GOODS];
enum { H_STOPPING, H_STOPPED, H_STARTING, H_FREE };     // a workshop we have to do with
static struct { u32 lo, hi; int good, state; float sent; DWORD at; } g_held[MAX_HELD]; static int g_helds;
static int g_log; static u8* g_world; static float g_next; static int g_loaded;

static void send(const u8* b) {
    u8* n = NET(); Command c = { CMD_VTABLE, CMD_PRODUCTION, NET_SENDER_ID(n), NET_SLOT(n), AT(b, B_ID_LO, u32), AT(b, B_ID_HI, u32) };
    int ok = NET_SEND(n, &c); if (g_log) { char t[100]; wsprintfA(t, "%d s: command for %X, runs %d, sent %d", (int)SECONDS(), c.idLo, AT(b, B_RUNNING, u8), ok & 255); g_host->log("production", t); }
}
static int goodOf(u8* type) {                           // which good this kind of building makes, or -1
    static struct { u32 id; int good; } known[64]; static int n; u32 id = AT(type, TYPE_ID, u32);
    for (int i = 0; i < n; i++) if (known[i].id == id) return known[i].good;
    GameString* s = &AT(type, TYPE_NAME, GameString); const char* t = s->cap >= 16 ? s->u.ptr : s->u.buf; int good = -1;
    for (int g = 0; g < GOODS && good < 0; g++) for (int k = 0; k < 2; k++) if (GOOD[g].made[k] && lstrcmpA(t, GOOD[g].made[k]) == 0) good = g;
    if (n < 64) { known[n].id = id; known[n++].good = good; }
    return good;
}
static int heldAt(const u8* b) { for (int i = 0; i < g_helds; i++) if (g_held[i].lo == AT(b, B_ID_LO, u32) && g_held[i].hi == AT(b, B_ID_HI, u32)) return i; return -1; }

// a command shows its effect after a moment; only when it does not for 5 s of the game and 5 s of the clock is it sent again (a second one would undo the first)
#define LOST(i) (now - g_held[i].sent > 5.0f && GetTickCount() - g_held[i].at > 5000)

static void look(u8* w, int player) {                   // twice a second of game time
    u8* pl = LOCAL_PLAYER(AT(GAME(), GAME_PLAYERS, u8*)); float now = SECONDS(); static u8 alive[MAX_HELD];
    for (int g = 0; g < GOODS; g++) {
        int n = IN_STOCK(pl, &GOOD[g].id); if (GOOD[g].id2) { int m = IN_STOCK(pl, &GOOD[g].id2); if (m < n) n = m; }
        g_set[g].stock = n; g_set[g].all = g_set[g].running = 0;
    }
    u8** b = AT(w, 0x08, u8**); u8** e = AT(w, 0x0C, u8**);
    memset(alive, 0, sizeof(alive));
    for (int pass = 0; pass < 2; pass++) {
        for (u8** q = b; q != e; q++) {
            u8* t = AT(*q, B_TYPE, u8*); int g, i;
            if (!t || !AT(*q, B_PLAYER, u8*) || AT(AT(*q, B_PLAYER, u8*), PLAYER_INDEX, int) != player || (g = goodOf(t)) < 0) continue;
            if (AT(*q, B_WORK_A, float) > 0.0f || AT(*q, B_WORK_B, float) > 0.0f) continue;
            int runs = AT(*q, B_RUNNING, u8) != 0;
            if (!pass) { g_set[g].all++; g_set[g].running += runs; continue; }
            i = heldAt(*q);
            if (g_loaded && i < 0 && !runs && g_set[g].on && g_helds < MAX_HELD) {      // a loaded game: we stopped it before it was saved
                i = g_helds++; g_held[i].lo = AT(*q, B_ID_LO, u32); g_held[i].hi = AT(*q, B_ID_HI, u32); g_held[i].good = g; g_held[i].state = H_STOPPED;
            }
            int want = g_set[g].on && g_set[g].hold;
            if (i < 0 && want && runs && g_helds < MAX_HELD) {
                i = g_helds++; g_held[i].lo = AT(*q, B_ID_LO, u32); g_held[i].hi = AT(*q, B_ID_HI, u32); g_held[i].good = g; g_held[i].state = H_STOPPING; g_held[i].sent = now; g_held[i].at = GetTickCount(); send(*q);
            }
            if (i < 0) continue;
            alive[i] = 1;
            switch (g_held[i].state) {
            case H_STOPPING: if (!runs) g_held[i].state = H_STOPPED; else if (LOST(i)) alive[i] = 0; break;         // the command got lost: again
            case H_STOPPED: if (runs) g_held[i].state = H_FREE; else if (!want) { g_held[i].state = H_STARTING; g_held[i].sent = now; g_held[i].at = GetTickCount(); send(*q); } break;
            case H_STARTING: if (runs) alive[i] = 0; else if (LOST(i)) g_held[i].state = H_STOPPED; break;
            case H_FREE: if (!want) alive[i] = 0; break;                                // the player started it himself
            }
        }
        if (pass) break;
        for (int g = 0; g < GOODS; g++) {
            int was = g_set[g].hold;
            if (!g_set[g].on) { g_set[g].hold = g_set[g].seen = 0; continue; }
            if (g_set[g].stock >= g_set[g].high) g_set[g].hold = 1;
            else if (g_set[g].stock < g_set[g].low) g_set[g].hold = 0;
            else if (!g_set[g].seen) g_set[g].hold = g_loaded && g_set[g].running < g_set[g].all;    // in between: as it was when the game was saved
            g_set[g].seen = 1;
            if (was != g_set[g].hold) { char t[100]; wsprintfA(t, "%S: %d in stock, %s %d workshops", GOOD[g].name[0], g_set[g].stock, g_set[g].hold ? "stop" : "start", g_set[g].all); g_host->log("production", t); }
        }
    }
    int n = 0; for (int i = 0; i < g_helds; i++) if (alive[i]) g_held[n++] = g_held[i];
    g_helds = n; g_loaded = 0;
}

static u32 hash(void) { u32 h = 2166136261u; for (int g = 0; g < GOODS; g++) for (int i = 0; i < (int)sizeof(g_set[0]) / 4; i++) h = (h ^ ((u32*)&g_set[g])[i]) * 16777619u; return h; }
static void number(int x, int y, int h, int v, int g, int act, int lit) {
    WCHAR t[16]; int d = P(18); wsprintfW(t, L"%d", v);
    pnArrow(x, y + (h - d) / 2, d, 0, 1, act | ACT_REPEAT, g * 2, TR(L"One less (hold: faster, Shift: ten less)", L"O jeden mniej (przytrzymaj: szybciej, Shift: o dziesięć)"));
    pnText(pn.bold, x + d, y, P(40), h, lit ? C_TITLE : C_DIM, DT_CENTER, t);
    pnArrow(x + d + P(40), y + (h - d) / 2, d, 1, 1, act | ACT_REPEAT, g * 2 + 1, TR(L"One more (hold: faster, Shift: ten more)", L"O jeden więcej (przytrzymaj: szybciej, Shift: o dziesięć)"));
}
static int paint(void) {
    int pad = P(PAD), in = P(pn.baseW) - 2 * pad, y = P(HEAD + 6), rh = P(30); WCHAR t[80];
    pnText(pn.small, pad + P(130), y, P(56), P(20), C_DIM, DT_CENTER, TR(L"In stock", L"Zapas"));
    pnText(pn.small, pad + P(188), y, P(80), P(20), C_DIM, DT_CENTER, TR(L"Working", L"Pracuje"));
    pnText(pn.small, pad + P(272), y, P(76), P(20), C_DIM, DT_CENTER, TR(L"Start below", L"Start przy"));
    pnText(pn.small, pad + P(364), y, P(76), P(20), C_DIM, DT_CENTER, TR(L"Stop at", L"Stop przy"));
    y += P(20);
    for (int g = 0; g < GOODS; g++, y += rh) {
        int h = rh - P(2), on = g_set[g].on;
        pnRow(pad, y, in, h);
        pnGood(GOOD[g].col, GOOD[g].row, pad + P(3), y + P(1), h - P(2), on ? 255 : 150);
        pnText(pn.bold, pad + P(36), y, P(94), h, on ? C_TEXT : C_DIM, DT_LEFT | DT_END_ELLIPSIS, GOOD[g].name[LANG]);
        wsprintfW(t, L"%d", g_set[g].stock); pnText(pn.bold, pad + P(130), y, P(56), h, C_TEXT, DT_CENTER, t);
        if (g_set[g].all) wsprintfW(t, TR(L"%d of %d", L"%d z %d"), g_set[g].running, g_set[g].all); else lstrcpyW(t, L"\u2013");
        pnText(pn.font, pad + P(188), y, P(80), h, on && g_set[g].hold && g_set[g].all ? C_WARN : C_DIM, DT_CENTER, t);
        number(pad + P(272), y, h, g_set[g].low, g, A_LOW, on); number(pad + P(364), y, h, g_set[g].high, g, A_HIGH, on);
        pnButton(pad + in - P(58), y + P(3), P(54), h - P(6), on ? TR(L"On", L"Wł.") : TR(L"Off", L"Wył."), A_SWITCH, g, on ? TR(L"Limit is on. Click: no limit, the workshops always work", L"Limit działa. Kliknij: bez limitu, warsztaty zawsze pracują") : TR(L"No limit. Click: stop and start the workshops by the stock", L"Bez limitu. Kliknij: praca warsztatów zależna od zapasu"));
    }
    const WCHAR* tip = pnTip();
    pnText(pn.font, pad, y + P(2), in, P(24), tip ? C_TITLE : C_DIM, DT_LEFT | DT_END_ELLIPSIS, tip ? tip : TR(L"Workshops stop and start by the stock in your warehouses", L"Warsztaty stają i ruszają zależnie od zapasu w spichlerzach"));
    return HEAD + 6 + 20 + GOODS * 30 + 2 + 24 + 14;
}
static void save(int g) {
    WCHAR k[40]; pnSave(GOOD[g].key, g_set[g].on);
    lstrcpyW(k, GOOD[g].key); lstrcatW(k, L"StartBelow"); pnSave(k, g_set[g].low);
    lstrcpyW(k, GOOD[g].key); lstrcatW(k, L"StopAt"); pnSave(k, g_set[g].high);
}
static void act(int a, int arg) {
    int g = a == A_SWITCH ? arg : arg / 2, d = (GetAsyncKeyState(VK_SHIFT) & 0x8000 ? 10 : 1) * (arg & 1 ? 1 : -1);
    if (a == A_SWITCH) g_set[g].on = !g_set[g].on;
    if (a == A_LOW) { g_set[g].low += d; if (g_set[g].low < 1) g_set[g].low = 1; if (g_set[g].low > 998) g_set[g].low = 998; if (g_set[g].high <= g_set[g].low) g_set[g].high = g_set[g].low + 1; }
    if (a == A_HIGH) { g_set[g].high += d; if (g_set[g].high < 2) g_set[g].high = 2; if (g_set[g].high > 999) g_set[g].high = 999; if (g_set[g].low >= g_set[g].high) g_set[g].low = g_set[g].high - 1; }
    save(g); g_next = 0;
}
static void __cdecl frame(void) {
    u8* w = pnFrame();
    static int player; if (w != g_world || player != pn.player) { g_world = w; player = pn.player; g_helds = 0; g_next = 0; g_loaded = 1; for (int g = 0; g < GOODS; g++) g_set[g].hold = g_set[g].seen = 0; }
    if (!w || !AT(GAME(), 0x58, u8*)) return;
    float now = SECONDS(); if (now < 0.5f) return;
    if (now < g_next && g_next - now < 1.0f) return;
    g_next = now + 0.5f; look(w, pn.player);
}
__declspec(dllexport) int __cdecl S2ModInit(const S2Host* host) {
    g_host = host;
    langInit(host); if (host->apiVersion != S2_API_VERSION || !GetPrivateProfileIntW(L"Production", L"Enabled", 1, host->ini)) return 0;
    for (int i = 0; i < (int)(sizeof(SIGS) / sizeof(SIGS[0])); i++)
        if (!host->sameBytes(SIGS[i].addr, SIGS[i].bytes, SIGS[i].len)) { char t[120]; wsprintfA(t, "game code differs: %s", SIGS[i].name); host->log("production", t); return 0; }
    for (int g = 0; g < GOODS; g++) {
        WCHAR k[40]; g_set[g].on = GetPrivateProfileIntW(L"Production", GOOD[g].key, 0, host->ini) != 0;
        lstrcpyW(k, GOOD[g].key); lstrcatW(k, L"StartBelow"); g_set[g].low = GetPrivateProfileIntW(L"Production", k, GOOD[g].low, host->ini);
        lstrcpyW(k, GOOD[g].key); lstrcatW(k, L"StopAt"); g_set[g].high = GetPrivateProfileIntW(L"Production", k, GOOD[g].high, host->ini);
        if (g_set[g].low < 1 || g_set[g].high <= g_set[g].low || g_set[g].high > 999) { g_set[g].low = GOOD[g].low; g_set[g].high = GOOD[g].high; }
    }
    pn.title[0] = L"Production Limits"; pn.title[1] = L"Limity produkcji"; pn.baseW = 540; pn.baseH = 640; pn.paint = paint; pn.hash = hash; pn.act = act;
    pnInit(host, "production", L"Production", L"NUM2", VK_NUMPAD2, 60, 120);
    pn.startOpen = GetPrivateProfileIntW(L"Production", L"Open", 0, host->ini);      // for tests: open from the start
    g_log = GetPrivateProfileIntW(L"Production", L"Log", 0, host->ini);
    host->onFrame(frame); host->log("production", "ready");
    return 1;
}
