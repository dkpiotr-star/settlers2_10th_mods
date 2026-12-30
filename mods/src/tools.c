// Mod: orders for tools. You say "3 shovels, 1 saw", the locksmiths make exactly these, one kind after the other. A new
// locksmith is stopped as soon as it is built, works only while there is an order, and is stopped again afterwards
// ([Tools] OnlyOnOrder = 0: it works all the time, with your normal shares between the orders). Only the buildings of the
// player at this PC are touched, never those of computer players or other people. It presses the game's own buttons "only
// this tool" and "stop production" (commands 0x20021, 0x20023, 0x2000B), so it works in network games also when the other
// players do not have the mod. Orders are not kept in savegames.
// Licence: GPL-3.0-or-later
#include "panel.h"
#include "goods.h"
#include "sigs_tools.h"
S2_RUNTIME
#include "lang.h"

#define CMD_ONLY   CMD_NO(0x21)                           // {vtable, type, sender, slot, place of the tool in the player's own list}
#define CMD_NORMAL CMD_NO(0x23)
#define CMD_PRODUCTION CMD_NO(0x0B)                       // {vtable, type, sender, slot, building}: stops or starts it, whichever it is not
#define PLAYER_ONLY 0x78                                // the place of the tool all locksmiths make now, -1: normal shares
#define PLAYER_TOOLS 0x7C                               // that list: twelve goods
#define B_WORKER   0xB8
#define B_RUNNING  0x260
#define B_MADE     0x264
#define NOTHING    0xFFFFFFFFu
#define COUNT      (GOODS - TOOLS)
#define IN_STOCK(p, g) (((int (THISCALL*)(u8*, const u32*))0x004621E0)((p) + 0x114, &(u32){ (g) }))
#define LOCKSMITH  0xFAADA31Eu
enum { A_LESS = 10, A_MORE, A_STOP };
static const S2Host* g_host; static u8* g_world; static int g_player = -1, g_order[COUNT], g_have[COUNT], g_iron, g_boards, g_smiths, g_ready, g_test, g_ours, g_done, g_rest, g_off;
static u32 g_only; static float g_next, g_sent;
typedef struct { u32 lo, hi; int made, fresh, runs, staffed; int want, settled, flying, goal; float at; DWORD tick; } Smith;     // want: 0 not decided yet, or WORK, REST
enum { WORK = 1, REST };
static Smith g_smith[64]; static float g_progress;      // when the last tool was made or the first order given
#define PATIENCE 240.0f                                 // seconds of the game without a new tool: let all locksmiths try

static void send(u32 type, u32 vtable, u32 tool) { struct { u32 v, type, id, slot, tool; } c = { vtable, type, NET_SENDER_ID(NET()), g_test ? (u32)pn.player : NET_SLOT(NET()), tool }; NET_SEND(NET(), &c); }
static int first(void) { for (int i = 0; i < COUNT; i++) if (g_order[i] > 0) return i; return -1; }
static int total(void) { int n = 0; for (int i = 0; i < COUNT; i++) n += g_order[i]; return n; }
static void press(Smith* s, float now) {
    struct { u32 v, type, id, slot, lo, hi; } c = { 0x00662FC8, CMD_PRODUCTION, NET_SENDER_ID(NET()), g_test ? (u32)pn.player : NET_SLOT(NET()), s->lo, s->hi };
    NET_SEND(NET(), &c); s->flying = 1; s->goal = !s->runs; s->at = now; s->tick = GetTickCount();
    if (g_test) { char t[100]; wsprintfA(t, "%d s: %s locksmith %X, %d ordered", (int)now, s->goal ? "start" : "stop", s->lo, total()); g_host->log("tools", t); }
}
// As many locksmiths work as tools are still ordered, so that none is made too many: one that has begun always finishes its
// tool, therefore the one that has just made one stops first. A locksmith the player stops or starts by hand stays so until
// the orders change what we want of it.
static void work(float now) {
    static int had; int need = total(), fresh = 0; for (int i = 0; i < g_smiths; i++) fresh |= g_smith[i].fresh;
    if (fresh || (need && !had) || g_progress > now) g_progress = now;
    had = need; if (need && now - g_progress > PATIENCE) need = 64;
    int ready = first() >= 0 && g_only == GOOD[TOOLS + first()].id;                 // first the right tool, then the work
    for (int pass = 0; pass < 3; pass++) for (int i = 0; i < g_smiths; i++) {       // 0: at work, 1: at work and has just made one, 2: the others
        Smith* s = &g_smith[i]; if ((s->want != WORK ? 2 : s->fresh ? 1 : 0) != pass) continue;
        if (s->want == WORK && s->settled && !s->runs && need > 0) continue;        // the player stopped it
        int want = need > 0 ? WORK : REST; if (s->staffed && need > 0) need--;      // one still without its worker takes no order from the others
        if (want == WORK && s->want != WORK && !ready) { if (s->want) continue; want = REST; }
        if (want != s->want) { s->want = want; s->settled = 0; }
    }
    for (int i = 0; i < g_smiths; i++) {
        Smith* s = &g_smith[i];
        // it takes a moment until a command shows, and a second one would undo it: only after 5 s of the game and of the clock is it given up
        if (s->flying) { if (s->runs == s->goal || (now - s->at > 5.0f && GetTickCount() - s->tick > 5000)) s->flying = 0; else continue; }
        if (s->settled) continue;
        if (s->runs == (s->want == WORK)) s->settled = 1; else press(s, now);
    }
}
static void look(u8* w, u8* pl, float now) {
    int fresh = 0, n = 0, made = 0; static Smith old[64]; int olds = g_smiths; memcpy(old, g_smith, sizeof(old));
    for (int i = 0; i < COUNT; i++) g_have[i] = IN_STOCK(pl, GOOD[TOOLS + i].id);
    g_iron = IN_STOCK(pl, 0x8198BF23u); g_boards = IN_STOCK(pl, 0xC5C945A3u); { int k = AT(pl, PLAYER_ONLY, int); g_only = k >= 0 && k < COUNT ? AT(pl, PLAYER_TOOLS + 4 * k, u32) : NOTHING; } g_ready = g_off = 0;
    for (u8** b = AT(w, 0x08, u8**); b != AT(w, 0x0C, u8**) && n < 64; b++) {
        u8* t = AT(*b, B_TYPE, u8*); if (AT(*b, B_PLAYER, u8*) != pl || !t || AT(t, 0, u32) != LOCKSMITH || AT(*b, B_WORK_A, float) > 0.0f || AT(*b, B_WORK_B, float) > 0.0f) continue;
        Smith* s = &g_smith[n]; memset(s, 0, sizeof(*s)); s->lo = AT(*b, B_ID_LO, u32); s->hi = AT(*b, B_ID_HI, u32); int is = AT(*b, B_MADE, int);
        for (int i = 0; i < olds; i++) if (old[i].lo == s->lo && old[i].hi == s->hi) { *s = old[i]; s->fresh = is > old[i].made ? is - old[i].made : 0; fresh += s->fresh; }
        s->made = is; s->runs = AT(*b, B_RUNNING, u8) != 0; s->staffed = AT(*b, B_WORKER, u32) != 0;
        g_ready += s->staffed && s->runs; g_off += s->staffed && !s->runs; made += is; n++;
    }
    g_smiths = n; int want = first();
    if (want >= 0 && fresh && g_only == GOOD[TOOLS + want].id) {       // what was made while the switch stood on this tool
        g_order[want] -= fresh < g_order[want] ? fresh : g_order[want]; g_done += fresh;
        if (!g_order[want]) { WCHAR t[80]; wsprintfW(t, TR(L"Order finished: %s", L"Zamówienie gotowe: %s"), GOOD[TOOLS + want].name[LANG]); g_host->toast(t); }
        if (g_test) { char t[200]; int k = wsprintfA(t, "made %d of %S, still %d; stock", fresh, GOOD[TOOLS + want].name[0], g_order[want]); for (int i = 0; i < COUNT; i++) k += wsprintfA(t + k, " %d", g_have[i]); g_host->log("tools", t); }
        want = first();
    }
    if (g_rest) work(now);
    if (g_test && n) { static float next; if (now >= next || next > now + 200) { next = now + 60; char t[120]; wsprintfA(t, "%d s: %d locksmiths, %d at work, %d stopped, %d tools made in all, %d ordered", (int)now, n, g_ready, g_off, made, total()); g_host->log("tools", t); } }
    if (now < g_sent) return;
    if (want >= 0 && g_only != GOOD[TOOLS + want].id) { int k = 0; while (k < COUNT && AT(pl, PLAYER_TOOLS + 4 * k, u32) != GOOD[TOOLS + want].id) k++;
        if (k == COUNT) { g_order[want] = 0; return; }       // the game does not know this tool
        send(CMD_ONLY, 0x00660860, (u32)k); g_ours = 1; g_sent = now + 2.0f; if (g_test) g_host->log("tools", "switch to the ordered tool"); }
    if (want < 0 && g_ours) { if (g_only != NOTHING) { send(CMD_NORMAL, 0x00660844, 0); g_sent = now + 2.0f; if (g_test) g_host->log("tools", "back to normal"); } else g_ours = 0; }
}
static u32 hash(void) { u32 h = 2166136261u ^ g_only ^ g_smiths << 4 ^ g_ready << 9 ^ g_off << 20 ^ (g_iron > 0) << 14 ^ (g_boards > 0) << 15; for (int i = 0; i < COUNT; i++) h = ((h ^ g_order[i]) * 16777619u ^ g_have[i]) * 16777619u; return h; }
static int paint(void) {
    int pad = P(PAD), in = P(pn.baseW) - 2 * pad, y = P(HEAD + 8), half = in / 2, now = first(); WCHAR t[120];
    for (int i = 0; i < COUNT; i++) {
        int x = pad + i % 2 * half, v = y + i / 2 * P(44), g = TOOLS + i, on = g_order[i] > 0;
        pnRow(x, v, half - P(6), P(40)); pnGood(GOOD[g].col, GOOD[g].row, x + P(4), v + P(5), P(30), 255);
        pnText(pn.bold, x + P(42), v + P(1), P(100), P(20), i == now ? RGB(150, 235, 150) : C_TEXT, DT_LEFT, GOOD[g].name[LANG]); wsprintfW(t, TR(L"%d in stock", L"zapas: %d"), g_have[i]); pnText(pn.small, x + P(42), v + P(20), P(100), P(18), C_DIM, DT_LEFT, t);
        int r = x + half - P(6); pnArrow(r - P(88), v + P(10), P(20), 0, on, A_LESS | ACT_REPEAT, i, TR(L"Shift: 5 at once", L"Shift: po 5 naraz")); wsprintfW(t, L"%d", g_order[i]); pnText(pn.bold, r - P(66), v, P(38), P(40), on ? C_TITLE : C_DIM, DT_CENTER, t); pnArrow(r - P(26), v + P(10), P(20), 1, g_order[i] < 99, A_MORE | ACT_REPEAT, i, TR(L"Shift: 5 at once", L"Shift: po 5 naraz"));
    }
    y += COUNT / 2 * P(44) + P(4); int warn = 1;
    if (!g_smiths) lstrcpyW(t, TR(L"You have no locksmith", L"Nie masz odlewni")); else if (g_rest && now < 0 && !g_ready) { warn = 0; lstrcpyW(t, TR(L"No orders: the locksmith is stopped", L"Brak zamówień: odlewnia wyłączona")); }
    else if (g_rest && now >= 0 && !g_ready && g_off) { warn = 0; lstrcpyW(t, TR(L"The locksmith is stopped or about to start", L"Odlewnia stoi albo zaraz ruszy")); }
    else if (!g_ready) lstrcpyW(t, TR(L"No locksmith is at work: check the building", L"Żadna odlewnia nie pracuje: sprawdź budynek")); else if (now >= 0 && !g_iron) lstrcpyW(t, TR(L"No iron in the warehouses", L"W spichlerzach nie ma żelaza")); else if (now >= 0 && !g_boards) lstrcpyW(t, TR(L"No boards in the warehouses", L"W spichlerzach nie ma desek"));
    else { warn = 0; if (now >= 0) wsprintfW(t, TR(L"Making now: %s", L"Teraz robią: %s"), GOOD[TOOLS + now].name[LANG]); else lstrcpyW(t, g_only == NOTHING ? TR(L"No orders: normal shares", L"Brak zamówień: zwykły podział") : TR(L"No orders, one tool chosen in the game", L"Brak zamówień, jedno narzędzie wybrane w grze")); }
    pnText(pn.font, pad, y, in - P(130), P(28), warn ? C_WARN : C_DIM, DT_LEFT, t); if (now >= 0) pnButton(pad + in - P(126), y, P(120), P(27), TR(L"Cancel all", L"Anuluj"), A_STOP, 0, NULL);
    return ((y + P(30)) * 100 + pn.scale - 1) / pn.scale + 14;
}
static void act(int a, int arg) {
    int d = GetAsyncKeyState(VK_SHIFT) & 0x8000 ? 5 : 1; if (a == A_STOP) memset(g_order, 0, sizeof(g_order)); else if (arg >= 0 && arg < COUNT) { g_order[arg] += a == A_MORE ? d : -d; if (g_order[arg] < 0) g_order[arg] = 0; if (g_order[arg] > 99) g_order[arg] = 99; }
    g_next = 0;
}
static void __cdecl frame(void) {
    u8* w = pnFrame(); if (w != g_world || g_player != pn.player) { g_world = w; g_player = pn.player; memset(g_order, 0, sizeof(g_order)); g_smiths = g_ours = 0; g_next = g_sent = 0; }
    if (!w || !AT(GAME(), 0x58, u8*)) return;
    float now = AT(GAME(), GAME_SECONDS, float); if (now < 1.0f || (now < g_next && g_next - now < 5.0f)) return;
    if (g_sent > now + 10.0f) g_sent = 0;
    g_next = now + 0.5f; look(w, LOCAL_PLAYER(AT(GAME(), GAME_PLAYERS, u8*)), now);
    if (g_test) { static int given; if (!given && (g_ready || g_off) && now > 600) { given = 1; act(A_MORE, 7); act(A_MORE, 7); act(A_MORE, 10); char t[200]; int k = wsprintfA(t, "ordered 2 fishing rods and 1 rolling pin; stock"); for (int i = 0; i < COUNT; i++) k += wsprintfA(t + k, " %d", g_have[i]); g_host->log("tools", t); } }
}
__declspec(dllexport) int __cdecl S2ModInit(const S2Host* host) {
    g_host = host;
    langInit(host); if (host->apiVersion != S2_API_VERSION || !GetPrivateProfileIntW(L"Tools", L"Enabled", 1, host->ini)) return 0;
    for (int i = 0; i < (int)(sizeof(SIGS) / sizeof(SIGS[0])); i++)
        if (!host->sameBytes(SIGS[i].addr, SIGS[i].bytes, SIGS[i].len)) { char t[120]; wsprintfA(t, "game code differs: %s", SIGS[i].name); host->log("tools", t); return 0; }
    pn.title[0] = L"Tool orders"; pn.title[1] = L"Zamówienia narzędzi"; pn.baseW = 520; pn.baseH = 370; pn.paint = paint; pn.hash = hash; pn.act = act;
    pnInit(host, "tools", L"Tools", L"NUM8", VK_NUMPAD8, 140, 200);
    g_rest = GetPrivateProfileIntW(L"Tools", L"OnlyOnOrder", 1, host->ini) != 0;
    pn.startOpen = GetPrivateProfileIntW(L"Tools", L"Open", 0, host->ini); g_test = GetPrivateProfileIntW(L"Tools", L"Log", 0, host->ini);
    host->onFrame(frame); host->log("tools", "ready");
    return 1;
}
