// Mod: traffic map and more room at the flags.
// Num 5 lays soft bands over your roads: blue = hardly used, green = normal, yellow and red = the carriers never rest
// or goods pile up at the flags. A number above a flag tells how many goods wait there. Ctrl + Num 5 moves the camera to the worst flag, again: to the next one. With a top-row digit as the key it is Ctrl + Shift + that digit.
// This part only draws. FlagLimit is a rule: so many goods fit at one flag (the game: 6). All players of a network
// game need the same number.
// Licence: GPL-3.0-or-later
#include "gameart.h"
#include "under.h"
#include "sigs_traffic.h"
S2_RUNTIME
#include "lang.h"

#define MAP_W       (*(int*)0x006C0BF0)
#define MAP_H       (*(int*)0x006C0BF4)
#define MAX_FIELDS  400000
#define LIMIT       (*(int*)0x006C46F8)
#define SECONDS()   AT(GAME(), GAME_SECONDS, float)
#define EACH_FLAG(q, pl) for (u8 **q = AT(AT(GAME(), 0x50, u8*) + AT(pl, PLAYER_INDEX, int) * 16, 0x8C, u8**), **q##e = AT(AT(GAME(), 0x50, u8*) + AT(pl, PLAYER_INDEX, int) * 16, 0x90, u8**); q && q < q##e; q++)
#define POS(f)      (&AT(f, 0x28, int))
#define GOODS_AT(f) (AT(f, 0x8C, u8*) ? (int)(AT(f, 0x90, u8*) - AT(f, 0x8C, u8*)) / 32 : 0)
#define FIELD(p)    ((p)[1] * MAP_W + (p)[0])

static const S2Host* g_host; static int g_on, g_key, g_was, g_failed, g_scale, g_limit, g_log; static float* g_mean; static float g_last; static u8* g_world; static int g_player = -1;
static OvSurface g_pic; static HFONT g_font, g_small; static WCHAR g_face[LF_FACESIZE]; static int g_sum, g_full, g_shownSum = -1, g_shownFull = -1, g_labelW, g_turn; static DWORD g_turnAt;

static u8* player(void) {
    u8* game = GAME(); u8* pm = game ? AT(game, GAME_PLAYERS, u8*) : NULL;
    return pm && AT(game, GAME_WORLD, u8*) && AT(game, 0x50, u8*) && NET() && HAS_LOCAL(pm) ? LOCAL_PLAYER(pm) : NULL;
}
static void measureRoads(u8* pl, float k);
// the mean of about the last 30 seconds: a flag that is full for a moment is no jam
static void measure(u8* pl) {
    float now = SECONDS(), k, gap; if (now >= g_last && now - g_last < 1.0f) return;
    gap = now - g_last; k = now < g_last || gap > 30 ? 1.0f : gap / 30.0f; g_last = now; g_sum = g_full = 0;
    EACH_FLAG(q, pl) { int n = GOODS_AT(*q); float* m = &g_mean[FIELD(POS(*q))]; *m += (n - *m) * k; g_sum += n; g_full += n >= LIMIT; }
    measureRoads(pl, gap < 0 || gap > 12 ? 0.2f : gap / 60.0f);
}
// How busy each road is: the share of the last minute or so in which its carrier (or donkey) had a good or went for one.
#define ROADS 4096
typedef struct { u32 id; float busy; float seen; } Road;
static Road* g_road;
static Road* roadOf(u8* st, int add) {
    u32 id = AT(st, 0x18, u32); for (u32 i = id * 2654435761u >> 20, k = 0; k < ROADS; i = (i + 1) & (ROADS - 1), k++) { Road* r = &g_road[i]; if (r->id == id) return r; if (!r->id) { if (!add) return NULL; r->id = id; r->busy = 0.3f; return r; } }
    return NULL;
}
static int working(u8* m) { return m && (AT(m, 0x40, int) != -1 || AT(m, 0x1C8, int) != -1); }     // the good in the hands, the good to fetch
#define EACH_ROAD(e, q) for (u8* e = AT(*q, 0x78, u8*); e && e < AT(*q, 0x7C, u8*); e += 0x48)
static void measureRoads(u8* pl, float k) {
    static int used; if (used > ROADS / 2) { memset(g_road, 0, ROADS * sizeof(Road)); used = 0; }      // full of roads that are gone: start again
    EACH_FLAG(q, pl) EACH_ROAD(e, q) {
        u8* st = AT(e, 0x40, u8*); if (!st) continue;
        Road* r = roadOf(st, 1); if (!r || r->seen == g_last) continue;                        // each road hangs at two flags
        if (r->seen == 0) used++;
        r->seen = g_last; int w = working(AT(st, 0x90, u8*)) + working(AT(st, 0xB0, u8*)); r->busy += ((w ? 1.0f : 0.0f) - r->busy) * k;
    }
}
static float level(u8* st) {                            // 0 unused, 0.4 normal, 1 as much as it can take
    Road* r = roadOf(st, 0); float b = r ? r->busy : 0, m = 0;
    for (int i = 0x50; i <= 0x70; i += 0x20) { u8* f = AT(st, i, u8*); if (f) { float g = g_mean[FIELD(POS(f))]; if (g > m) m = g; } }
    float jam = m / (LIMIT > 0 ? LIMIT : 6), v = b * 0.8f + jam * 0.6f; return v > 1 ? 1 : v;
}
static DWORD colour(float v, u32 alpha) {               // 0 blue, 0.4 green, 0.7 yellow, 1 red
    static const DWORD c[] = { 0x3C8CF0, 0x34B4C8, (DWORD)(0x4C << 16 | 0xC850), 0xA8D040, 0xFFC820, 0xF86A18, 0xE01414 }; static const float at[] = { 0, 0.2f, 0.4f, 0.55f, 0.7f, 0.85f, 1.001f };
    if (v < 0) v = 0;
    if (v > 1) v = 1;
    int i = 0; while (v >= at[i + 1]) i++;
    return alpha << 24 | unMix(c[i], c[i + 1], (v - at[i]) / (at[i + 1] - at[i]));
}
static int onScreen(const int* pos, float* p) { float at[3]; u8* cam = CAMERA(); if (!cam) return 0; FIELD_TO_WORLD(pos, at); PROJECT(cam, p, at); return p[2] > 0.0f && p[2] < 1.0f && p[0] > -4000 && p[0] < 8000 && p[1] > -4000 && p[1] < 8000; }
#define BADGE 32
static int makePictures(IDirect3DDevice9* dev, int sh) {   // 0..13 goods: white discs with a dark number, coloured when drawn; a soft line; the label below
    int fresh = g_pic.px && g_pic.dev == dev;
    if (!g_scale) g_scale = sh >= 2000 ? 175 : sh >= 1400 ? 135 : 100;
    if (!g_pic.px) {
        if (!ovInit(&g_pic, 512, 128)) return 0;
        memset(g_pic.px, 0, 512 * 128 * 4); g_font = ovFontNamed(22, 1, g_face); g_small = ovFontNamed(16 * g_scale / 100, 1, g_face);
        for (int i = 0; i < 14; i++) { WCHAR t[8]; wsprintfW(t, L"%d", i); ovFill(g_pic.dc, i * BADGE, 0, BADGE, BADGE, RGB(255, 255, 255)); ovText(g_pic.dc, g_font, i * BADGE, 0, BADGE, BADGE - 1, RGB(20, 16, 12), DT_CENTER, t); }
        GdiFlush();
        for (int y = 0; y < BADGE; y++) for (int x = 0; x < 14 * BADGE; x++) {
            int dx = 2 * (x % BADGE) + 1 - BADGE, dy = 2 * y + 1 - BADGE, r = dx * dx + dy * dy; DWORD* q = &g_pic.px[y * 512 + x];
            *q = r > 960 ? 0 : r > 840 ? (DWORD)(960 - r) * 2 << 24 : r > 640 ? 0xFF201810 : *q | 0xFF000000;
        }
        for (int y = 0; y < 32; y++) for (int x = 448; x < 456; x++) { float d = (y < 16 ? 15.5f - y : y - 15.5f) / 15.5f, t = 1 - d * d; t = t > 0.6f ? 1 : t / 0.6f; g_pic.px[y * 512 + x] = (DWORD)(255 * t * t * (3 - 2 * t)) << 24 | 0xFFFFFF; }
        for (int y = 0; y < 48; y++) for (int x = 0; x < 48; x++) { float dx = (x - 23.5f) / 23.5f, dy = (y - 23.5f) / 23.5f, t = 1 - (dx * dx + dy * dy); if (t < 0) t = 0; g_pic.px[y * 512 + 460 + x] = (DWORD)(255 * (t * (2 - t))) << 24 | 0xFFFFFF; }
        g_shownSum = -1;
    }
    if (!fresh || g_shownSum != g_sum || g_shownFull != g_full) {
        WCHAR t[120]; SIZE sz; int h = 30 * g_scale / 100; if (h > 62) h = 62;
        wsprintfW(t, TR(L"Goods waiting at flags: %d     Full flags: %d", L"Towary czekające przy flagach: %d     Pełne flagi: %d"), g_sum, g_full);
        SelectObject(g_pic.dc, g_small); GetTextExtentPoint32W(g_pic.dc, t, lstrlenW(t), &sz); g_labelW = sz.cx + h; if (g_labelW > 512) g_labelW = 512;
        ovFill(g_pic.dc, 0, 64, 512, 64, 0); ovFill(g_pic.dc, 0, 64, g_labelW, h, RGB(19, 41, 65)); ovFrame(g_pic.dc, 0, 64, g_labelW, h, RGB(196, 146, 74));
        ovText(g_pic.dc, g_small, 0, 64, g_labelW, h - 1, g_full ? RGB(255, 150, 110) : RGB(255, 226, 164), DT_CENTER, t); GdiFlush();
        for (int y = 64; y < 64 + h; y++) for (int x = 0; x < g_labelW; x++) g_pic.px[y * 512 + x] |= 0xEB000000;
        if (!ovUpload(&g_pic, dev, 128)) return 0;
        g_shownSum = g_sum; g_shownFull = g_full;
    }
    return 1;
}
static void __cdecl draw(IDirect3DDevice9* dev, int sw, int sh) {
    u8* pl = g_on && !g_failed && g_mean ? player() : NULL; OvState st; float p[3], o[3]; if (!pl || AT(GAME(), GAME_WORLD, u8*) != g_world) return;
    if (!makePictures(dev, sh)) { g_failed = 1; return; }
    if (!ovBegin(dev, &st)) return;
    IDirect3DDevice9_SetTexture(dev, 0, (IDirect3DBaseTexture9*)g_pic.tex[g_pic.cur]);
    float most = (float)(LIMIT > 0 ? LIMIT : 6), wide = 24;
    { u8* cam = CAMERA(); float mid[2] = { 0, 0 }; int best = 1 << 30; EACH_FLAG(q, pl) if (cam && onScreen(POS(*q), p)) {        // one field on the screen, near its middle: the zoom
        int dx = (int)p[0] - sw / 2, dy = (int)p[1] - sh / 2, d = dx * dx + dy * dy, next[2] = { POS(*q)[0] + (POS(*q)[0] + 1 < MAP_W ? 1 : -1), POS(*q)[1] }; if (d < best && onScreen(next, o)) { best = d; mid[0] = o[0] - p[0]; mid[1] = o[1] - p[1]; } }
      if (best < 1 << 30) wide = unRoot(mid[0] * mid[0] + mid[1] * mid[1]); }
    float half = wide * 0.17f; if (half < 3.5f) half = 3.5f;
    static BandPoint b[BAND_MOST];
    EACH_FLAG(q, pl) EACH_ROAD(e, q) {
        u8* s = AT(e, 0x40, u8*); int* a = s ? AT(s, 0x24, int*) : NULL; int n = a ? (int)(AT(s, 0x28, int*) - a) / 2 : 0, k = 0;     // the fields of the road
        if (n < 2 || n > 240 || a[0] != POS(*q)[0] || a[1] != POS(*q)[1]) continue;                                                      // each road hangs at both flags: once is enough
        float v = level(s); DWORD c = colour(v, (u32)(0x9C + v * 0x48));
        for (int i = 0; i <= n; i++) {
            int in = i < n && onScreen(a + 2 * i, p) && p[0] > -200 && p[1] > -200 && p[0] < sw + 200 && p[1] < sh + 200;
            if (in) { b[k].x = p[0]; b[k].y = p[1]; b[k].half = half; b[k++].c = i == 0 || i == n - 1 ? c & 0xFFFFFF : c; }                // the ends fade out below the flag's own spot
            else { if (k > 1) band(dev, b, k, 0, 452.0f / 512, 0.5f / 128, 31.5f / 128); k = 0; }
        }
    }
    EACH_FLAG(q, pl) {
        float v = 0; int n = 0; EACH_ROAD(e, q) if (AT(e, 0x40, u8*)) { v += level(AT(e, 0x40, u8*)); n++; }
        if (!n || !onScreen(POS(*q), p) || p[0] < -50 || p[1] < -50 || p[0] > sw + 50 || p[1] > sh + 50) continue;
        float d = half * 3.6f; ovQuad(dev, &g_pic, p[0] - d / 2, p[1] - d * 0.4f, d, d * 0.8f, 460, 0, 48, 48, colour(v / n, (u32)(0xA8 + v / n * 0x40)));
    }
    if (wide < 18) wide = 18;
    if (wide > 40) wide = 40;
    EACH_FLAG(q, pl) {
        int n = GOODS_AT(*q); float m = g_mean[FIELD(POS(*q))]; if ((n < 3 && m < 2) || !onScreen(POS(*q), p) || p[0] < -50 || p[1] < -50 || p[0] > sw + 50 || p[1] > sh + 50) continue;
        ovQuad(dev, &g_pic, p[0] - wide / 2, p[1] - wide * 1.6f, wide, wide, (n > 13 ? 13 : n) * BADGE, 0, BADGE, BADGE, colour(0.35f + 0.65f * ((float)n > m ? (n + m) / 2 : m) / most, 0xF0));
    }
    int h = 30 * g_scale / 100; if (h > 62) h = 62;
    ovQuad(dev, &g_pic, (float)((sw - g_labelW) / 2), 8, (float)g_labelW, (float)h, 0, 64, g_labelW, h, 0xFFFFFFFF);
    ovEnd(dev, &st);
}
static void toWorst(u8* pl) {                           // the camera goes to the worst flag, with each further press to the next one
    if (GetTickCount() - g_turnAt > 15000) g_turn = 0;
    g_turnAt = GetTickCount(); float under = 1e9f; int* pos = NULL; int last = -1;
    for (int k = 0; k <= g_turn; k++) {
        float best = 0.99f; int* hit = NULL; int at = -1;
        EACH_FLAG(q, pl) { int f = FIELD(POS(*q)); float m = g_mean[f]; if ((m < under || (m == under && f > last)) && m > best) { best = m; hit = POS(*q); at = f; } }
        if (!hit) { if (k) { g_turn = 0; toWorst(pl); } else g_host->toast(TR(L"No goods waiting for long", L"Nigdzie towary nie czekają długo")); return; }
        under = best; last = at; pos = hit;
    }
    g_turn++; ((void (THISCALL*)(u8*, int*))0x006182F0)(AT(((u8* (*)(void))0x0047C4E0)(), GUI_SCREEN, u8*) + SCREEN_CAMERA, pos);
}
// The game draws the goods at a flag in 6 heaps, one for each kind of good, with 6 places in each. For a good without a place (the 7th of
// a kind, or a 7th kind) it takes the position from memory in front of its table: a random matrix, so a good as big as the map now and then.
// It never happened with the game's own limit of 6. Here such a good lies on top of its heap, or on the smallest one.
#define HEAP(v, s)     ((v) + 0x0C + 0x19C * (s))       // int kind, 6 goods, 6 matrices
#define HEAP_AT(h, p)  ((float*)((h) + 0x1C + 0x40 * (p)))
static int g_extra, g_oldPlaces;
static void THISCALL placeGood(u8* v, u8* good) {
    int s = -1, p = -1; float m[16], *to = (float*)(good + 0x18);
    ((int (THISCALL*)(u8*, u8*, int*, int*))0x00582A90)(v, good, &s, &p);
    if (s >= 0 && p >= 0) { memcpy(to, HEAP_AT(HEAP(v, s), p), 64); return; }
    g_extra++;
    if (g_log && g_extra <= 40) { char t[160]; memcpy(m, v + 0x28 - 0x19C - 0x40, 64); int bad = 0; for (int i = 0; i < 16; i++) if (!(m[i] > -100000.0f && m[i] < 100000.0f)) bad++; wsprintfA(t, "good without a place, number %d; the game would use %08X %08X %08X %08X at %08X %08X %08X, %d of 16 wild", g_extra, ((u32*)m)[0], ((u32*)m)[1], ((u32*)m)[5], ((u32*)m)[10], ((u32*)m)[12], ((u32*)m)[13], ((u32*)m)[14], bad); g_host->log("traffic", t); }
    if (g_oldPlaces) { memcpy(to, v + 0x28 - 0x19C - 0x40, 64); return; }
    int kind = AT(good, 0x0C, int), least = 7;
    for (int i = 0; i < 6; i++) { u8* h = HEAP(v, i); int n = 0; if (AT(h, 0, int) == -1) continue; while (n < 6 && AT(h, 4 + 4 * n, u8*)) n++; if (AT(h, 0, int) == kind) { s = i; least = n; break; } if (n < least) { s = i; least = n; } }
    if (s < 0) return;                                  // no heap at all: the good stays where it was put down
    u8* h = HEAP(v, s);
    if (least < 6) { memcpy(to, HEAP_AT(h, least), 64); return; }
    memcpy(m, HEAP_AT(h, 5), 64); for (int i = 12; i < 15; i++) m[i] += m[i] - HEAP_AT(h, 4)[i];
    memcpy(to, m, 64);
}
static void __cdecl frame(void) {
    int down = s2_down(g_key), press = down && !g_was, ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0, shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0; DWORD pid = 0; HWND h; u8* pl = player(); g_was = down;
    int worst = ctrl && (!s2_isDigit(g_key) || shift) && !s2_typing(g_host), key = press && (worst || s2_alone(g_host, g_key));     // a digit: Ctrl + Shift, as Ctrl alone keeps a camera place
    u8* w = pl ? AT(GAME(), GAME_WORLD, u8*) : NULL; int who = pl ? AT(pl, PLAYER_INDEX, int) : -1;
    if (!pl || MAP_W * MAP_H > MAX_FIELDS) { g_world = NULL; return; }
    if (!g_mean && !(g_mean = (float*)HeapAlloc(GetProcessHeap(), 0, MAX_FIELDS * sizeof(float)))) return;
    if (!g_road && !(g_road = (Road*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, ROADS * sizeof(Road)))) return;
    if (w != g_world || who != g_player) { g_world = w; g_player = who; memset(g_mean, 0, MAX_FIELDS * sizeof(float)); memset(g_road, 0, ROADS * sizeof(Road)); g_last = -99; g_turn = 0; }
    measure(pl);
    if (g_log) { static float next; if (SECONDS() > next || next > SECONDS() + 300) { char t[120]; int n[4] = { 0 }; EACH_FLAG(q, pl) { int k = GOODS_AT(*q); n[k > 8 ? 3 : k > 6 ? 2 : k == 6 ? 1 : 0]++; } next = SECONDS() + 300; int h[6] = { 0 }; EACH_FLAG(z, pl) EACH_ROAD(e, z) if (AT(e, 0x40, u8*)) h[(int)(level(AT(e, 0x40, u8*)) * 4.99f)]++; wsprintfA(t, "roads by load, two for each: %d %d %d %d %d", h[0], h[1], h[2], h[3], h[4]); g_host->log("traffic", t); wsprintfA(t, "%d min, limit %d: %d goods waiting, flags with 0-5 %d, 6 %d, 7-8 %d, more %d", (int)SECONDS() / 60, LIMIT, g_sum, n[0], n[1], n[2], n[3]); g_host->log("traffic", t); } }
    if (key && (h = GetForegroundWindow()) != NULL && (GetWindowThreadProcessId(h, &pid), pid == GetCurrentProcessId())) {
        if (worst) { g_on = 1; toWorst(pl); } else g_on = !g_on;
    }
}
__declspec(dllexport) int __cdecl S2ModInit(const S2Host* host) {
    WCHAR v[16]; char t[120]; g_host = host;
    langInit(host); if (host->apiVersion != S2_API_VERSION || !GetPrivateProfileIntW(L"Traffic", L"Enabled", 1, host->ini)) return 0;
    for (int i = 0; i < (int)(sizeof(SIGS) / sizeof(SIGS[0])); i++)
        if (!host->sameBytes(SIGS[i].addr, SIGS[i].bytes, SIGS[i].len)) { wsprintfA(t, "game code differs: %s", SIGS[i].name); host->log("traffic", t); return 0; }
    g_limit = GetPrivateProfileIntW(L"Traffic", L"FlagLimit", 8, host->ini); if (g_limit < 4) g_limit = 4; if (g_limit > 8) g_limit = 8;
    u8 c[3] = { 0x6A, (u8)g_limit, 0x58 };              // where a new game reads the limit from its settings: push n, pop eax
    if (g_limit != 6 && !host->writeCode(0x004EE8DF, c, 3)) return 0;
    static const u8 was[8] = { 0x83, 0xEC, 0x08, 0x56, 0x83, 0xC8, 0xFF, 0x57 }; u8 j[5] = { 0xE9 }; *(u32*)(j + 1) = (u32)placeGood - (0x00582C70 + 5);
    if (!host->sameBytes(0x00582C70, was, 8)) { if (g_limit > 6) { u8 six[3] = { 0x6A, 6, 0x58 }; g_limit = 6; host->writeCode(0x004EE8DF, six, 3); } } else if (!host->writeCode(0x00582C70, j, 5)) return 0;
    g_oldPlaces = GetPrivateProfileIntW(L"Traffic", L"OldPlaces", 0, host->ini);      // for tests only
    GetPrivateProfileStringW(L"Traffic", L"Key", L"R", v, 16, host->ini); g_key = s2_key(v, 'R');
    GetPrivateProfileStringW(L"GarrisonPanel", L"Font", L"Palatino Linotype", g_face, LF_FACESIZE, host->ini);
    g_on = GetPrivateProfileIntW(L"Traffic", L"Show", 0, host->ini); g_log = GetPrivateProfileIntW(L"Traffic", L"Log", 0, host->ini);
    host->onFrame(frame); underInit(host, draw); wsprintfA(t, "ready, %d goods at a flag", g_limit); host->log("traffic", t);
    return 1;
}
