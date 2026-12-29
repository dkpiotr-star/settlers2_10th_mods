// Roads: right click removes one, Ctrl+Z takes back the last road, flag or building.
// Every step is found by comparing what stands on the map before and after a click, so one step may be several things
// (a flag in the middle of a road makes two roads out of one).
#define STREETS() AT(GAME(), 0x50, u8*)
#define PLAYERAT(p) (AT(GAME(), 0x14, u8*) + 4 + (p) * 0x1F4)
#define VEC(b) (AT(b, 0, u8**)), (AT(b, 4, u8**))
enum { MAXTHINGS = 4000, STEPS = 200, UNDO_ID = 0x7A11 };
typedef struct { u8* p; u32 lo, hi; short player, n; int* way; } Road;        // way: only kept for a removed road
typedef struct { Road* road; int roads; u32 (*flag)[2]; int flags; u32 (*house)[2]; int houses, start[6][2], starts; } Shot;
typedef struct { int player, x, y; u32 id[2], flag[2]; } Lost;                 // a removed headquarters; player 0: none
typedef struct { Road* gone; int ngone; u32 (*road)[2], (*flag)[2], (*house)[2]; int nroad, nflag, nhouse, start[6][2], starts, moved; Lost lost; } Step;
static Shot g_before; static Step g_step[STEPS]; static int g_steps, g_inside; static HWND g_view; static Lost g_lost;
static int starts(int (*o)[2]) { u8* m = INFO(); int* a = AT(m, 8, int*), n = a ? (int)(AT(m, 0xC, int*) - a) / 2 : 0; if (n > 6) n = 6; memcpy(o, a, n * 8); return n; }
static void setStarts(int (*s)[2], int n) { int o[6][2], k; while ((k = starts(o)) > 0) ((void (THISCALL*)(u8*, int*))0x4e8840)(INFO(), o[k - 1]); for (int i = 0; i < n; i++) ((void (THISCALL*)(u8*, int*))0x4e8f90)(INFO(), s[i]); }
static int castleAt(int p, const int* c) { u32 id = 0xF6E26CB3; int at[2] = { c[0], c[1] }; return ((char (THISCALL*)(u8*, int*, int*, u32*, int))0x407360)(((u8* (__cdecl*)(void))0x412cd0)(), at, &p, &id, 0); }

static void freeShot(Shot* s) { for (int i = 0; i < s->roads; i++) free(s->road[i].way); free(s->road); free(s->flag); free(s->house); memset(s, 0, sizeof(*s)); }
static void freeStep(Step* s) { for (int i = 0; i < s->ngone; i++) free(s->gone[i].way); free(s->gone); free(s->road); free(s->flag); free(s->house); memset(s, 0, sizeof(*s)); }
static void forget(void) { while (g_steps) freeStep(g_step + --g_steps); freeShot(&g_before); }
static void look2(Shot* s) {
    u8* t = STREETS(), *w = WORLD(); memset(s, 0, sizeof(*s)); s->starts = starts(s->start); s->road = calloc(MAXTHINGS, sizeof(Road)); s->flag = calloc(MAXTHINGS, 8); s->house = calloc(MAXTHINGS, 8);
    for (int p = 0; t && p < 8; p++) {
        for (u8** q = AT(t, 0x0C + 16 * p, u8**); q && q != AT(t, 0x10 + 16 * p, u8**) && s->roads < MAXTHINGS; q++) {
            Road* r = s->road + s->roads++; int* a = AT(*q, 0x24, int*), *b = AT(*q, 0x28, int*); r->p = *q; r->lo = AT(*q, 0x18, u32); r->hi = AT(*q, 0x1C, u32); r->player = p; r->n = (b - a) / 2; r->way = malloc((b - a) * 4 + 4); memcpy(r->way, a, (b - a) * 4);
        }
        for (u8** q = AT(t, 0x8C + 16 * p, u8**); q && q != AT(t, 0x90 + 16 * p, u8**) && s->flags < MAXTHINGS; q++) { s->flag[s->flags][0] = AT(*q, 0x38, u32); s->flag[s->flags++][1] = AT(*q, 0x3C, u32); }
    }
    if (w) for (u8** b = AT(w, 8, u8**); b && b != AT(w, 0xC, u8**) && s->houses < MAXTHINGS; b++) { s->house[s->houses][0] = AT(*b, 0x18, u32); s->house[s->houses++][1] = AT(*b, 0x1C, u32); }
}
static int has(u32 (*a)[2], int n, const u32* x) { for (int i = 0; i < n; i++) if (a[i][0] == x[0] && a[i][1] == x[1]) return 1; return 0; }
static int fresh(u32 (*now)[2], int n, u32 (*was)[2], int m, u32 (**out)[2]) { int k = 0; for (int i = 0; i < n; i++) if (!has(was, m, now[i])) { *out = realloc(*out, (k + 1) * 8); memcpy((*out)[k++], now[i], 8); } return k; }
static void before(void) { if (g_inside || !GAME()) return; freeShot(&g_before); look2(&g_before); }
static void after(void) {
    Shot n; Step s; int i, j; if (g_inside || !GAME()) return; look2(&n); memset(&s, 0, sizeof(s));
    for (i = 0; i < n.roads; i++) { for (j = 0; j < g_before.roads && (g_before.road[j].lo != n.road[i].lo || g_before.road[j].hi != n.road[i].hi); j++) {} if (j == g_before.roads) { s.road = realloc(s.road, (s.nroad + 1) * 8); s.road[s.nroad][0] = n.road[i].lo; s.road[s.nroad++][1] = n.road[i].hi; } }
    for (j = 0; j < g_before.roads; j++) { for (i = 0; i < n.roads && (g_before.road[j].lo != n.road[i].lo || g_before.road[j].hi != n.road[i].hi); i++) {} if (i == n.roads) { s.gone = realloc(s.gone, (s.ngone + 1) * sizeof(Road)); s.gone[s.ngone++] = g_before.road[j]; g_before.road[j].way = NULL; } }
    s.nflag = fresh(n.flag, n.flags, g_before.flag, g_before.flags, &s.flag); s.nhouse = fresh(n.house, n.houses, g_before.house, g_before.houses, &s.house);
    s.moved = n.starts != g_before.starts || memcmp(n.start, g_before.start, n.starts * 8); s.starts = g_before.starts; memcpy(s.start, g_before.start, sizeof(s.start)); s.lost = g_lost; g_lost.player = 0;
    freeShot(&g_before); g_before = n;
    if (!s.ngone && !s.nroad && !s.nflag && !s.nhouse && !s.moved && !s.lost.player) { freeStep(&s); return; }
    if (g_steps == STEPS) { freeStep(g_step); memmove(g_step, g_step + 1, (STEPS - 1) * sizeof(Step)); g_steps--; }
    g_step[g_steps++] = s;
}
static void removeThing(int what, const u32* id) {          // 0 road, 1 flag, 2 building; the engine wants its own kind of id object
    u32 o[4] = { 0x6f44f4, 0, id[0], id[1] }, r[4] = { 0 }; Shot n; look2(&n); int there = 0;
    if (what == 0) for (int i = 0; i < n.roads; i++) there |= n.road[i].lo == id[0] && n.road[i].hi == id[1];
    if (what == 1) there = has(n.flag, n.flags, id); if (what == 2) there = has(n.house, n.houses, id); freeShot(&n); if (!there) return;
    if (what == 0) ((void* (THISCALL*)(u8*, u32*, u32*))0x5b48d0)(STREETS(), r, o);
    if (what == 1) ((void* (THISCALL*)(u8*, u32*, u32*))0x5b5280)(STREETS(), r, o);
    if (what == 2) ((void* (THISCALL*)(u8*, u32*, u32*, int))0x4963c0)(WORLD(), r, o, 1);
}
static u8* TOOL(void) { return AT(0x7b0ed4, 0, u8*); }      // (only to know that the editor has started)
static u8* g_tool;                                          // the road tool; +0x74: a road is being drawn
static int drawing(void) { return g_tool && AT(g_tool, 0x74, u8); }
static void undo(void) {
    if (!GAME() || !TOOL()) return;
    if (drawing()) { u32 pos[2] = { 0, 0 }; ((void (THISCALL*)(u8*, u32*, int))0x41a8a0)(g_tool, pos, 1); before(); return; }
    if (!g_steps) { MessageBeep(MB_OK); return; } Step s = g_step[--g_steps]; memset(g_step + g_steps, 0, sizeof(Step)); g_inside = 1;
    for (int i = 0; i < s.nroad; i++) removeThing(0, s.road[i]);
    for (int i = 0; i < s.nhouse; i++) removeThing(2, s.house[i]);
    for (int i = 0; i < s.nflag; i++) removeThing(1, s.flag[i]);
    if (s.moved) setStarts(s.start, s.starts);
    if (s.lost.player) {                                    // the headquarters comes back under a new number
        int c[2] = { s.lost.x, s.lost.y }; castleAt(s.lost.player - 1, c); u8* w = WORLD();
        for (u8** b = AT(w, 8, u8**); b && b != AT(w, 0xC, u8**); b++) if (AT(*b, 0x20, int) == c[0] && AT(*b, 0x24, int) == c[1]) for (int k = 0; k < g_steps; k++) {
            Step* o = g_step + k; for (int j = 0; j < o->nhouse; j++) if (!memcmp(o->house[j], s.lost.id, 8)) memcpy(o->house[j], *b + 0x18, 8);
            for (int j = 0; j < o->nflag; j++) if (!memcmp(o->flag[j], s.lost.flag, 8)) memcpy(o->flag[j], *b + 0x2E0, 8);
        }
    }
    for (int i = 0; i < s.ngone; i++) {
        Road* r = s.gone + i; if (r->n < 2) continue; u32 way[4] = { 0, (u32)r->way, (u32)(r->way + 2 * r->n), (u32)(r->way + 2 * r->n) };
        u8* kind = *AT(((u8* (__cdecl*)(void))0x489f90)(), 0x1C, u8**); u8* now = ((u8* (THISCALL*)(u8*, u8*, u8*, void*, int))0x5b5f20)(STREETS(), PLAYERAT(r->player), kind + 0xC, way, 0);
        if (now) for (int k = 0; k < g_steps; k++) for (int j = 0; j < g_step[k].nroad; j++) if (g_step[k].road[j][0] == r->lo && g_step[k].road[j][1] == r->hi) { g_step[k].road[j][0] = AT(now, 0x18, u32); g_step[k].road[j][1] = AT(now, 0x1C, u32); }   // the same road under a new number
    }
    freeStep(&s); g_inside = 0; before(); if (g_view) InvalidateRect(g_view, NULL, FALSE);
}

// ---- the mouse with the road tool --------------------------------------------------------------------------------
static int g_down[2], g_wait; static u32 g_pos[2];          // the right button also moves the view: a road goes only when it comes up where it went down
static u8* roadAt(const int* c) { return ((u8* (THISCALL*)(u8*, const int*))0x5b40a0)(STREETS(), c); }
static u8* flagAt(const int* c) { return ((u8* (THISCALL*)(u8*, const int*))0x5b4040)(STREETS(), c); }
static void __fastcall roadClick(u8* tool, int edx, u32* pos, int button) {
    (void)edx; g_tool = tool; if (button == 1 && !drawing()) { g_pos[0] = pos[0]; g_pos[1] = pos[1]; g_wait = 1; return; }
    if (!drawing()) before();
    ((void (THISCALL*)(u8*, u32*, int))0x41a8a0)(tool, pos, button); if (!drawing()) after();
}
static void __fastcall roadDouble(u8* tool, int edx, u32* pos, int button) {
    (void)edx; g_tool = tool; if (!drawing()) before();
    ((void (THISCALL*)(u8*, u32*, int))0x41a7d0)(tool, pos, button); if (!drawing()) after();
}
static void removeStart(void);
static void removeRoad(void) {                              // the road under the mouse, or right beside it
    int c[2], d[2]; ((void (THISCALL*)(int*, u32*))0x5bb6a0)(c, g_pos); u8* r = roadAt(c);
    if (!r && flagAt(c)) return;                            // a flag may hold several roads: which one is not clear
    static const char N[2][6][2] = { { {-1,0},{1,0},{-1,-1},{0,-1},{-1,1},{0,1} }, { {-1,0},{1,0},{0,-1},{1,-1},{0,1},{1,1} } };
    for (int i = 0; !r && i < 6; i++) { d[0] = c[0] + N[c[1] & 1][i][0]; d[1] = c[1] + N[c[1] & 1][i][1]; r = roadAt(d); }
    if (!r) return; u32 id[2] = { AT(r, 0x18, u32), AT(r, 0x1C, u32) }; before(); removeThing(0, id); after(); if (g_view) InvalidateRect(g_view, NULL, FALSE);
}
static int mouse(MSG* m) {                                  // sees every mouse message of the editor before it does
    if (m->message == WM_RBUTTONDOWN) { g_down[0] = (short)LOWORD(m->lParam); g_down[1] = (short)HIWORD(m->lParam); g_wait = 0; }
    if (m->message == WM_RBUTTONUP && g_wait) { int what = g_wait; g_wait = 0; g_view = m->hwnd; if (abs((short)LOWORD(m->lParam) - g_down[0]) < 6 && abs((short)HIWORD(m->lParam) - g_down[1]) < 6) { if (what == 2) removeStart(); else removeRoad(); } }
    return 0;
}
