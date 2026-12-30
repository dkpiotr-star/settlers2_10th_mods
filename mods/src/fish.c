// Mod: 1. click on a fisher hut and see its range, where the fish are and how many the fisher can still catch. Only
// while the hut is selected, only for the player's own huts, never changes the game.
// 2. fish grow back: a field with fish gets one more now and then, up to the 7 of the start, and an emptied field gets
// fish again when there are some on a field beside it. Waters that never had fish stay without. This is a rule of the
// game: in network games all players need this mod with the same numbers.
// Licence: GPL-3.0-or-later
#include "gameart.h"
#include "under.h"
#include "sigs_fish.h"
S2_RUNTIME
#include "lang.h"

#define T_FISHER     0x3EF3BC43u
#define G_FISH       0x4012E5A3u
#define MAP_W        (*(int*)0x006C0BF0)
#define MAP_H        (*(int*)0x006C0BF4)
#define STEP(p, dir) (((void (THISCALL*)(int*, int, int, int))0x00539240)((p), (dir), 1, 0))         // to the neighbour field 0..5
#define DISTANCE(a, b) (((int (THISCALL*)(const int*, const int*))0x00539150)((a), (b)))
#define WALKABLE(p)  (((int (THISCALL*)(u8*, const int*))0x00467D30)(AT(GAME(), 0x24, u8*), (p)))
#define TYPE_RADIUS  0xC8
#define SELECTED     0x04                               // in GAME_VIEW: 1 = a building
#define SELECTED_LO  0x38
#define MAX_R        20
#define SIDE         (2 * MAX_R + 5)

static const S2Host* g_host;
static int g_anyPlayer, g_range = 1, g_scale, g_failed;
static Art g_goods; static OvSurface g_pic; static HFONT g_font; static WCHAR g_face[LF_FACESIZE];
static struct { int pos[2], amount; } g_fish[SIDE * SIDE]; static int g_fishes, g_total;
static int g_ring[6 * MAX_R + 8][2], g_rings, g_door[2]; static u32 g_shown, g_labelFor = 0xFFFFFFFF; static DWORD g_read; static int g_labelW;

static u8* selected(void) {                             // the finished fisher hut the player has clicked, or NULL
    u8* game = GAME(); u8* w = game ? AT(game, GAME_WORLD, u8*) : NULL; u8* pm = game ? AT(game, GAME_PLAYERS, u8*) : NULL; u8* v = game ? AT(game, GAME_VIEW, u8*) : NULL;
    if (!w || !pm || !v || !HAS_LOCAL(pm) || AT(v, SELECTED, int) != 1) return NULL;
    UniqueId id = { 0, 0, AT(v, SELECTED_LO, u32), AT(v, SELECTED_LO + 4, u32) };
    if (id.lo == 0xFFFFFFFF && id.hi == 0xFFFFFFFF) return NULL;
    u8* b = FIND_BUILDING(w, &id);
    if (!b || !AT(b, B_TYPE, u8*) || !AT(b, B_PLAYER, u8*) || AT(AT(b, B_TYPE, u8*), TYPE_ID, u32) != T_FISHER) return NULL;
    if (!g_anyPlayer && AT(b, B_PLAYER, u8*) != LOCAL_PLAYER(pm)) return NULL;
    return b;
}

// The same search as the fisher's own: from the door over walkable fields within the radius; he can fish wherever he
// stands at the water with fish on a neighbour field (properties.cfg_setFishingDistance is 1).
static void readFish(u8* b) {
    static u8 seen[SIDE][SIDE], got[SIDE][SIDE]; static int queue[SIDE * SIDE][2]; int n = 0, r = AT(AT(b, B_TYPE, u8*), TYPE_RADIUS, int);
    u8* map = AT(GAME(), 0x34, u8*); const u32* state = AT(AT(map, 0x18, u8*), 0x0C, u32*); const int* res = AT(AT(map, 0x30, u8*), 0x14, int*);
    g_fishes = g_total = g_rings = 0; g_door[0] = AT(b, B_POS, int); g_door[1] = AT(b, B_POS + 4, int); STEP(g_door, 1);
    if (r > MAX_R) r = MAX_R;
    if (!state || !res || r < 1) return;
    memset(seen, 0, sizeof(seen)); memset(got, 0, sizeof(got));
    int x0 = g_door[0] - SIDE / 2, y0 = g_door[1] - SIDE / 2;
    queue[n][0] = g_door[0]; queue[n++][1] = g_door[1]; seen[SIDE / 2][SIDE / 2] = 1;
    for (int i = 0; i < n; i++) {
        int shore = state[queue[i][1] * MAP_W + queue[i][0]] >> 3 & 1;
        for (int d = -1; d < 6; d++) {
            int p[2] = { queue[i][0], queue[i][1] };
            if (d >= 0) STEP(p, d);
            int x = p[0] - x0, y = p[1] - y0;
            if (p[0] < 0 || p[1] < 0 || p[0] >= MAP_W || p[1] >= MAP_H || x < 0 || y < 0 || x >= SIDE || y >= SIDE) continue;
            const int* f = res + 2 * (p[1] * MAP_W + p[0]);
            if (shore && !got[y][x] && (u32)f[1] == G_FISH && f[0] > 0) { got[y][x] = 1; g_fish[g_fishes].pos[0] = p[0]; g_fish[g_fishes].pos[1] = p[1]; g_fish[g_fishes++].amount = f[0]; g_total += f[0]; }
            if (d < 0 || seen[y][x] || DISTANCE(g_door, p) > r || !WALKABLE(p)) continue;
            seen[y][x] = 1; queue[n][0] = p[0]; queue[n++][1] = p[1];
        }
    }
    int p[2] = { g_door[0], g_door[1] };                // the border of the range: r steps out, then r steps along each side
    for (int i = 0; i < r; i++) STEP(p, 4);
    for (int d = 0; d < 6; d++) for (int i = 0; i < r; i++) { g_ring[g_rings][0] = p[0]; g_ring[g_rings++][1] = p[1]; STEP(p, d); }
}

static int explored(const int* p) {                      // the game's own list of explored fields of the local player
    int me = AT(LOCAL_PLAYER(AT(GAME(), GAME_PLAYERS, u8*)), PLAYER_INDEX, int); u8* m = AT(AT(GAME(), 0x34, u8*), 0x28, u8*); const u8* e = m ? AT(m, 0x14 + me * 16, const u8*) : NULL;
    return !e || e[p[1] * MAP_W + p[0]];
}
static int onScreen(const int* pos, float* out) {
    float at[3]; u8* cam = CAMERA(); int q[2] = { pos[0], pos[1] };
    if (q[0] < 0) q[0] = 0;
    if (q[1] < 0) q[1] = 0;
    if (q[0] >= MAP_W) q[0] = MAP_W - 1;
    if (q[1] >= MAP_H) q[1] = MAP_H - 1;
    FIELD_TO_WORLD(q, at);
    if (!cam) return 0;
    PROJECT(cam, out, at);                              // also right outside of the screen, but not behind the camera
    return out[2] > 0.0f && out[2] < 1.0f && out[0] > -4000 && out[0] < 8000 && out[1] > -4000 && out[1] < 8000;
}

// texture: 0,0 64 x 64 the fish cut out of the game's picture; 64,0 a soft white line; 0,64 the label
static int makePictures(IDirect3DDevice9* dev, int sh) {
    if (!g_pic.px) {
        if (!g_scale) g_scale = sh >= 2000 ? 175 : sh >= 1400 ? 135 : 100;
        if (!ovInit(&g_pic, 512, 128)) return 0;
        g_font = ovFontNamed(17 * g_scale / 100, 1, g_face);
        memset(g_pic.px, 0, 512 * 128 * 4);
        artLoad(g_host, &g_goods, "uielements1.dds");
        const DWORD* s = g_goods.px ? artSprite(&g_goods, 291, 3, 41, 40, 56, 56) : NULL; static u8 a[64][64]; memset(a, 0, sizeof(a));
        for (int y = 0; s && y < 56; y++) for (int x = 0; x < 56; x++) {        // the fish is red and gold, the ground a dark blue-green
            DWORD c = s[y * 56 + x]; int red = (int)(c >> 16 & 255) - (int)(c & 255) * 3 / 4 - 34, v = red * 9;
            a[y + 4][x + 4] = (u8)(v < 0 ? 0 : v > 255 ? 255 : v); g_pic.px[(y + 4) * 512 + x + 4] = c & 0xFFFFFF;
        }
        if (!s) for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) { int e = (x - 28) * (x - 28) + 4 * (y - 32) * (y - 32), t = x - 46 > 0 && x < 60 && (y - 32) * (y - 32) < (x - 46) * (x - 46); a[y][x] = e < 484 || t ? 255 : 0; g_pic.px[y * 512 + x] = 0xF08030; }
        for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {             // a dark edge of 2 pixels keeps it visible on bright water
            int m = 0; for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) if (x + i >= 0 && y + j >= 0 && x + i < 64 && y + j < 64 && i * i + j * j < 7 && a[y + j][x + i] > m) m = a[y + j][x + i];
            DWORD* q = &g_pic.px[y * 512 + x]; int o = a[y][x]; u32 r = (*q >> 16 & 255) * o / 255, g = (*q >> 8 & 255) * o / 255, b = (*q & 255) * o / 255;
            *q = (DWORD)(m * 230 / 255 > o ? m * 230 / 255 : o) << 24 | r << 16 | g << 8 | b;
        }
        for (int y = 0; y < 32; y++) for (int x = 64; x < 72; x++) { float d = (y < 16 ? 15.5f - y : y - 15.5f) / 15.5f, t = 1 - d * d; g_pic.px[y * 512 + x] = (DWORD)(255 * t * t) << 24 | 0xFFFFFF; }
        for (int y = 40; y < 56; y++) for (int x = 64; x < 80; x++) g_pic.px[y * 512 + x] = 0xFFFFFFFF;
        g_labelFor = 0xFFFFFFFF;
    }
    if (g_labelFor != (u32)g_total || g_pic.dev != dev) {
        WCHAR t[80]; SIZE sz; int h = 30 * g_scale / 100; if (h > 62) h = 62;
        if (g_total) wsprintfW(t, TR(L"Fish in reach: %d", L"Ryby w zasięgu: %d"), g_total); else lstrcpyW(t, TR(L"No fish left in reach", L"W zasięgu nie ma już ryb"));
        SelectObject(g_pic.dc, g_font); GetTextExtentPoint32W(g_pic.dc, t, lstrlenW(t), &sz); g_labelW = sz.cx + h; if (g_labelW > 512) g_labelW = 512;
        ovFill(g_pic.dc, 0, 64, 512, 64, 0); ovFill(g_pic.dc, 0, 64, g_labelW, h, RGB(19, 41, 65)); ovFrame(g_pic.dc, 0, 64, g_labelW, h, RGB(196, 146, 74));
        ovText(g_pic.dc, g_font, 0, 64, g_labelW, h - 1, g_total ? RGB(255, 226, 164) : RGB(255, 150, 110), DT_CENTER, t); GdiFlush();
        for (int y = 64; y < 64 + h; y++) for (int x = 0; x < g_labelW; x++) g_pic.px[y * 512 + x] |= 0xEB000000;
        if (!ovUpload(&g_pic, dev, 128)) return 0;
        g_labelFor = g_total;
    }
    return 1;
}

static void __cdecl draw(IDirect3DDevice9* dev, int sw, int sh) {
    u8* b = g_failed ? NULL : selected(); OvState st; float p[3], q[3];
    if (!b) { g_shown = 0; return; }
    u32 id = AT(b, B_ID_LO, u32); DWORD now = GetTickCount();
    if (id != g_shown || now - g_read > 500) { readFish(b); g_shown = id; g_read = now; }
    if (!makePictures(dev, sh)) { g_failed = 1; return; }
    if (!ovBegin(dev, &st)) return;
    IDirect3DDevice9_SetTexture(dev, 0, (IDirect3DBaseTexture9*)g_pic.tex[g_pic.cur]);
    float wide = 0; int next[2] = { g_door[0] + 1, g_door[1] };                 // one field on the screen: the zoom
    if (onScreen(g_door, p) && onScreen(next, q)) { wide = q[0] - p[0]; if (wide < 0) wide = -wide; }
    if (wide < 14) wide = 14;
    if (wide > 120) wide = 120;
    if (g_range && g_rings > 2) {                       // a faint light over the range, a little stronger towards its soft border
        static BandPoint e[200]; static OvVertex v[202]; int n = 0; float mid[3], u = 68.0f / 512, w = 48.0f / 128;
        for (int i = 0; i < g_rings && i < 200; i++) if (onScreen(g_ring[i], q)) { BandPoint a = { q[0], q[1], wide * 0.13f + 1.5f, 0x70C8F4FF }; e[n++] = a; }
        if (n == g_rings && onScreen(g_door, mid)) {
            for (int turn = 0; turn < 2; turn++) { float x0 = e[0].x, y0 = e[0].y, px = e[n - 1].x, py = e[n - 1].y; for (int i = 0; i < n; i++) { float cx = e[i].x, cy = e[i].y, nx = i < n - 1 ? e[i + 1].x : x0, ny = i < n - 1 ? e[i + 1].y : y0; e[i].x = (px + 2 * cx + nx) / 4; e[i].y = (py + 2 * cy + ny) / 4; px = cx; py = cy; } }
            OvVertex c = { mid[0], mid[1], 0, 1, 0x0AB0ECFF, u, w }; v[0] = c;
            for (int i = 0; i <= n; i++) { OvVertex t = { e[i % n].x, e[i % n].y, 0, 1, 0x34B0ECFF, u, w }; v[i + 1] = t; }
            IDirect3DDevice9_DrawPrimitiveUP(dev, D3DPT_TRIANGLEFAN, n, v, sizeof(OvVertex));
        }
        if (n > 2) band(dev, e, n, n == g_rings, u, 0.5f / 128, 31.5f / 128);
    }
    for (int i = 0; i < g_fishes; i++) {
        if (!explored(g_fish[i].pos) || !onScreen(g_fish[i].pos, p) || p[0] < -99 || p[1] < -99 || p[0] > sw + 99 || p[1] > sh + 99) continue;
        float s = wide * (g_fish[i].amount <= 2 ? 0.45f : g_fish[i].amount <= 4 ? 0.70f : 1.0f);
        ovQuad(dev, &g_pic, p[0] - s / 2, p[1] - s / 2, s, s, 0, 0, 64, 64, 0xFFFFFFFF);
    }
    if (onScreen(&AT(b, B_POS, int), p)) { int h = 30 * g_scale / 100; if (h > 62) h = 62; ovQuad(dev, &g_pic, (float)(int)(p[0] - g_labelW / 2), (float)(int)(p[1] - wide * 1.6f - h), (float)g_labelW, (float)h, 0, 64, g_labelW, h, 0xFFFFFFFF); }
    ovEnd(dev, &st);
}


// ---- fish grow back ----
// Everything happens inside the simulation step and depends only on the number of the step and on the map, so it is
// the same on every computer and after loading. An emptied field keeps a mark in its amount, which the game ignores
// (it looks at the kind of deposit first) and saves with the game.
#define EMPTIED   0x0F15
#define MOST      7
#define STEP_TIME (AT(((u8* (*)(void))0x00435C70)(), 0x40, float))
static int g_seconds, g_log; static u32 g_grown;

// the game takes a fish in two places; at zero it clears the kind of deposit there
#define STUB(name, more, done) __asm__(".globl _" name "\n_" name ":\n jnz 1f\n cmpl $0x4012E5A3, (%esi)\n jne 2f\n movl $0x0F15, (%edx,%eax,8)\n2: movl $-1, (%esi)\n pushl $" done "\n ret\n1: pushl $" more "\n ret\n")
STUB("emptyStub", "0x0053888B", "0x0053888B"); STUB("emptyStub2", "0x00538813", "0x0053880D");
extern void emptyStub(void); extern void emptyStub2(void);

static void grow(void) {
    u8* game = GAME(); u8* map = AT(game, 0x34, u8*); int* res = map ? AT(AT(map, 0x30, u8*), 0x14, int*) : NULL; u32 n = (u32)(MAP_W * MAP_H), step = AT(game, GAME_TICK, u32); float len = STEP_TIME;
    if (!res || !n || n > 400000 || !(len > 0.001f)) return;
    u32 round = (u32)((float)g_seconds / len); if (round < 1) round = 1;        // steps until every field had its turn
    u32 s = step % round, a = 0, b = 0;                 // this step's part of the fields: from s*n/round to (s+1)*n/round, without 64-bit numbers
    u32 whole = n / round, rest = n % round;
    a = s * whole + (rest ? s * rest / round : 0); b = (s + 1) * whole + (rest ? (s + 1) * rest / round : 0);
    for (u32 k = a; k < b; k++) {
        u32 i = k * 10007u % n; int* f = res + 2 * i;   // 10007 is prime and longer than any map side: every field once, spread over the map
        if ((u32)f[1] == G_FISH) { if (f[0] > 0 && f[0] < MOST) { f[0]++; g_grown++; } continue; }
        if (f[1] != -1 || f[0] != EMPTIED) continue;
        for (int d = 0; d < 6; d++) {
            int p[2] = { (int)(i % (u32)MAP_W), (int)(i / (u32)MAP_W) }; STEP(p, d);
            if (p[0] < 0 || p[1] < 0 || p[0] >= MAP_W || p[1] >= MAP_H) continue;
            const int* q = res + 2 * (p[1] * MAP_W + p[0]);
            if ((u32)q[1] == G_FISH && q[0] > 0) { f[1] = (int)G_FISH; f[0] = 1; g_grown++; break; }
        }
    }
}
static void report(void) {                              // for measuring: what is in the water
    int n = MAP_W * MAP_H, fish = 0, fields = 0, empty = 0, huts = 0; const int* res = AT(AT(AT(GAME(), 0x34, u8*), 0x30, u8*), 0x14, int*); u8* w = AT(GAME(), GAME_WORLD, u8*); char t[200];
    for (int i = 0; i < n; i++) { if ((u32)res[2 * i + 1] == G_FISH) { fish += res[2 * i]; fields++; } else empty += res[2 * i] == EMPTIED; }
    int c = wsprintfA(t, "%d min: %d fish on %d fields, %d empty, %d grown; huts:", (int)(AT(GAME(), GAME_SECONDS, float) / 60), fish, fields, empty, g_grown);
    for (u8** b = AT(w, 8, u8**); b != AT(w, 0xC, u8**); b++) if (AT(AT(*b, B_TYPE, u8*), TYPE_ID, u32) == T_FISHER && AT(*b, B_WORK_A, float) <= 0 && AT(*b, B_WORK_B, float) <= 0 && huts++ < 16) { readFish(*b); c += wsprintfA(t + c, " %d", g_total); }
    g_host->log("fish", t);
}
static void THISCALL stepHook(u8* self) {
    ((void (THISCALL*)(u8*))0x005D2890)(self);
    grow();
    if (g_log) { static int last; int m = (int)(AT(GAME(), GAME_SECONDS, float) / 60) / g_log; if (m != last) { last = m; report(); } }
}
static int writeRule(void) {
    u8 c[8] = { 0xE9, 0, 0, 0, 0, 0x90, 0x90, 0x90 }, d[5] = { 0xE8 };
    if (!g_host->sameBytes(0x00538883, "\x75\x06\xc7\x06\xff\xff\xff\xff", 8) || !g_host->sameBytes(0x0045EDD6, "\xe8\xb5\x3a\x17\x00", 5)) return 0;
    if (!g_host->sameBytes(0x00538805, "\x75\x0c\xc7\x06\xff\xff\xff\xff", 8)) return 0;
    *(u32*)(c + 1) = (u32)emptyStub2 - (0x00538805 + 5); if (!g_host->writeCode(0x00538805, c, 8)) return 0;
    *(u32*)(c + 1) = (u32)emptyStub - (0x00538883 + 5); *(u32*)(d + 1) = (u32)stepHook - (0x0045EDD6 + 5);
    return g_host->writeCode(0x00538883, c, 8) && g_host->writeCode(0x0045EDD6, d, 5);
}

__declspec(dllexport) int __cdecl S2ModInit(const S2Host* host) {
    int show = GetPrivateProfileIntW(L"Fish", L"ShowFish", 1, host->ini), back = GetPrivateProfileIntW(L"Fish", L"GrowBack", 1, host->ini); char t[120];
    g_host = host;
    langInit(host); if (host->apiVersion != S2_API_VERSION || (!show && !back)) return 0;
    for (int i = 0; i < (int)(sizeof(SIGS) / sizeof(SIGS[0])); i++)
        if (!host->sameBytes(SIGS[i].addr, SIGS[i].bytes, SIGS[i].len)) { wsprintfA(t, "game code differs: %s", SIGS[i].name); host->log("fish", t); return 0; }
    g_range = GetPrivateProfileIntW(L"Fish", L"ShowRange", 1, host->ini);
    g_anyPlayer = GetPrivateProfileIntW(L"Fish", L"AnyPlayer", 0, host->ini);
    g_log = GetPrivateProfileIntW(L"Fish", L"Log", 0, host->ini);
    g_seconds = GetPrivateProfileIntW(L"Fish", L"GrowBackMinutes", 15, host->ini); g_seconds = (g_seconds < 1 ? 1 : g_seconds > 1000 ? 1000 : g_seconds) * 60;
    GetPrivateProfileStringW(L"GarrisonPanel", L"Font", L"Palatino Linotype", g_face, LF_FACESIZE, host->ini);
    if (show) underInit(host, draw);
    if (back) { wsprintfA(t, writeRule() ? "fish grow back, one per field in %d minutes" : "fish cannot grow back: game code differs (%d)", g_seconds / 60); host->log("fish", t); }
    host->log("fish", "ready");
    return 1;
}
