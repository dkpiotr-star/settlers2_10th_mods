// Mod: bridges. Drawn exactly like a waterway, but a builder makes it out of boards, field by field, and after that it is a road:
// every settler and every good may cross, and the water below stays water for boats and ships.
//
// The game keeps the bridge as an ordinary road whose fields lie on water, so it is saved, loaded and pulled down like any other road.
// While it is being built no route may use it: the three bytes +0x30 (who may use it) are 0, which no other road has. Boards already
// laid stand in +0xE0, the clock in +0xDC; both are saved with the road and mean something else only for finished land roads.
// This changes the rules: all players of a network game need the same version of this mod.
// Licence: GPL-3.0-or-later
#include "panel.h"
#include "nearest.h"
#include "overlay.h"
#include "under.h"
#include "sigs_bridge.h"
#include "gameart.h"
#include "bridge_icon.h"
S2_RUNTIME

#define PER_FIELD   4                                       // boards for every field of water
#define T_BOARD     120                                     // steps of the game for one board, see TICKS
#define G_BOARDS    0xC5C945A3u
#define STREETS()   AT(GAME(), 0x50, u8*)
#define PLAYER(i)   (AT(GAME(), GAME_PLAYERS, u8*) + 4 + (i) * PLAYER_SIZE)
#define MAP_W       (*(int*)0x006C0BF0)
#define FIELD_BITS(p) (AT(AT(AT(GAME(), 0x34, u8*), 0x18, u8*), 0x0C, u32*)[(p)[1] * MAP_W + (p)[0]])
#define WATER(p)    (FIELD_BITS(p) >> 2 & 1)
#define PATH(s)     AT(s, 0x24, int*)
#define PATH_END(s) AT(s, 0x28, int*)
#define WATERWAY(s) AT(s, 0x33, u8)
#define OPEN_FOR(s) (&AT(s, 0x30, u8))
#define LAID(s)     AT(s, 0xE0, float)
#define CLOCK(s)    AT(s, 0xDC, int)
#define SITE(s)     (!WATERWAY(s) && !OPEN_FOR(s)[0] && PATH(s) && PATH_END(s) - PATH(s) > 5 && WATER(PATH(s) + 2))        // a bridge under construction
#define REF(r)      (((u8* (THISCALL*)(u8*))0x005FE240)(r))
#define END_FLAG(r) (((u8* (THISCALL*)(u8*))0x00469C50)(r))
#define HAS(r)      (AT(r, 0x14, int) >= 0 && !(AT(r, 0x10, int) == -1 && AT(r, 0x14, int) == -1))
#define DISTANCE(a, b) (((int (THISCALL*)(const int*, const int*))0x00539150)((a), (b)))
#define CONNECTED(a, b, m) (((int (THISCALL*)(u8*, u8*, u8*, int))0x0052F070)(STREETS(), (a), (b), (m)) & 0xFF)
#define IN_DEPOT(b) (((int (THISCALL*)(u8*, const u32*))0x004621E0)((b) + B_DEPOT_STOCK, &(u32){ G_BOARDS }))
#define TAKE_BOARD(b) (((char (THISCALL*)(u8*, const u32*))0x00462560)((b) + B_DEPOT_STOCK, &(u32){ G_BOARDS }))
#define UNLINK(a, b, s) (((void (__cdecl*)(u8*, u8*, u8*))0x00466D90)((a), (b), (s)))
#define LINK(a, b, s)   (((void (__cdecl*)(u8*, u8*, u8*))0x00466D10)((a), (b), (s)))

static const S2Host* g_host; static int g_log; static u8 g_want[8]; static int g_make;
static void say(const char* t) { g_host->log("bridge", t); }

static int length(u8* s) { int n = 0; for (int* p = PATH(s); p && p < PATH_END(s); p += 2) n += WATER(p); return n; }
static int price(u8* s) { return length(s) * PER_FIELD; }

// ---- the road that is just being finished ----
__attribute__((used)) void __cdecl wants(int player, int kind) { if (player >= 0 && player < 8) g_want[player] = kind == 2; if (g_log) { char t[60]; wsprintfA(t, "player %d draws, kind %d", player, kind); say(t); } }
__asm__(".globl _brStart\n_brStart:\n movl 0x18(%esi), %eax\n pushal\n pushl %eax\n pushl 4(%edi)\n call _wants\n addl $8, %esp\n popal\n testl %eax, %eax\n ret\n");
__attribute__((used)) void __cdecl finished(int player, int waterway) { g_make = waterway && player >= 0 && player < 8 && g_want[player]; if (player >= 0 && player < 8) g_want[player] = 0; }
__asm__(".globl _brDone\n_brDone:\n " O_("movb 0x33(%eax), %cl\n pushal\n movzbl %cl, %ecx\n", "movb 0x33(%eax), %al\n pushal\n movzbl %al, %ecx\n") " pushl %ecx\n pushl 4(%edi)\n call _finished\n addl $8, %esp\n popal\n xorl %ebx, %ebx\n ret\n");
extern void brStart(void), brDone(void), brSplit(void);
static u8* THISCALL newStreet(u8* s, u32 a, u32 b, u32 c, u32 flag) {
    ((u8* (THISCALL*)(u8*, u32, u32, u32, u32))0x00534BD0)(s, a, b, c, flag);
    if (g_make && WATERWAY(s)) { WATERWAY(s) = 0; memset(OPEN_FOR(s), 0, 3); LAID(s) = 0; CLOCK(s) = 0; if (g_log) say("a bridge is wanted"); }
    g_make = 0; return s;
}
// ---- no flag may be put into an unfinished bridge (it would become two finished roads); the game itself refuses only waterways ----
__attribute__((used)) int __cdecl whole(u8* s) { return WATERWAY(s) || SITE(s); }
__asm__(".globl _brSplit\n_brSplit:\n pushl %ecx\n pushl %edx\n pushl %edi\n call _whole\n addl $4, %esp\n popl %edx\n popl %ecx\n testb %al, %al\n ret\n");

static void THISCALL manned(u8* s, u8* who) { ((void (THISCALL*)(u8*, u8*))0x00533D60)(s, who); if (SITE(s)) OPEN_FOR(s)[1] = 0; }        // the game opens a road for goods here

static u8* store(u8* s) {                                   // the nearest warehouse of the owner with boards and a way to the bridge
    u8 *w = AT(GAME(), GAME_WORLD, u8*), *best = NULL, *pl = AT(s, 0x04, u8*), *f = END_FLAG(s + 0x38); int away = 0;
    for (u8** q = AT(w, 8, u8**); q != AT(w, 0xC, u8**); q++) {
        u8* b = *q; if (AT(b, B_PLAYER, u8*) != pl || !AT(AT(b, B_TYPE, u8*), TYPE_IS_DEPOT, u8) || AT(b, B_WORK_A, float) + AT(b, B_WORK_B, float) > 0 || IN_DEPOT(b) < 1) continue;
        if (!CONNECTED(FLAG_OF(b), f, 0) && !CONNECTED(FLAG_OF(b), END_FLAG(s + 0x58), 0)) continue;
        int d = DISTANCE(&AT(b, B_POS, int), PATH(s)); if (!best || d < away) { best = b; away = d; }
    }
    return best;
}
static int atWork(u8* s) {                                  // is the settler on the bridge?
    if (!HAS(s + 0x78)) return 0;
    u8* w = REF(s + 0x78); if (!w) return 0;
    const int* at = &AT(AT(w, 0x54, u8*), 0x12C, int); for (int* p = PATH(s) + 2; p < PATH_END(s) - 2; p += 2) if (p[0] == at[0] && p[1] == at[1]) return 1;
    return 0;
}
static void open(u8* s) {                                   // finished: from now on it is a road
    u8 *a = END_FLAG(s + 0x38), *b = END_FLAG(s + 0x58);
    UNLINK(a, b, s); OPEN_FOR(s)[0] = 1; OPEN_FOR(s)[1] = HAS(s + 0x78); OPEN_FOR(s)[2] = 1; LAID(s) = 0; CLOCK(s) = 0; LINK(a, b, s);
    if (g_log) say("the bridge is open");
}
static void THISCALL after(u8* streets) {
    ((void (THISCALL*)(u8*))0x00531380)(streets);
    for (int i = 0; i < 8; i++) for (u8** q = AT(streets + i * 16, 0x0C, u8**); q && q < AT(streets + i * 16, 0x10, u8**); q++) {
        u8* s = *q; if (!SITE(s) || !HAS(s + 0x38) || !HAS(s + 0x58)) continue;
        if (CLOCK(s) > 5000) CLOCK(s) = 1000;              // the game itself counts here up to 6000
        if (CLOCK(s) < T_BOARD || !atWork(s)) continue;
        if ((int)LAID(s) >= price(s)) { open(s); continue; }
        u8* d = store(s); CLOCK(s) = 0; if (!d || !TAKE_BOARD(d)) continue;
        LAID(s) += 1; if (g_log) { char t[90]; wsprintfA(t, "%d of %d boards", (int)LAID(s), price(s)); say(t); }
    }
}

// ---- those who walk beside the roads (soldiers on their way to a fight, hunters, geologists ...): a finished bridge is ground to them ----
// "may one walk here?", asked for a field of water. Looks at the roads themselves, so there is nothing to keep or to save.
__attribute__((used)) int __cdecl noWay(const int* p, u32 bits) {
    if (!(bits & 2) || !GAME()) return 1;                   // no road over this water
    u8* streets = STREETS(); if (!streets) return 1;
    for (int i = 0; i < 8; i++) for (u8** q = AT(streets + i * 16, 0x0C, u8**); q && q < AT(streets + i * 16, 0x10, u8**); q++) {
        u8* s = *q; if (WATERWAY(s) || !OPEN_FOR(s)[0]) continue;
        for (int* a = PATH(s); a && a < PATH_END(s); a += 2) if (a[0] == p[0] && a[1] == p[1]) return 0;
    }
    return 1;
}
__asm__(".globl _brWalk\n_brWalk:\n testb $4, %al\n jz 1f\n pushl %eax\n pushl %eax\n pushl 0x10(%esp)\n call _noWay\n addl $8, %esp\n testl %eax, %eax\n popl %eax\n1: ret\n");
extern void brWalk(void);

// ---- how it looks: a wooden bridge drawn into the picture of the world, hidden by what stands in front of it ----
typedef struct { float x, y, z; } V3;
typedef struct { int n; float built; V3 c[8 * 16 + 1], side[8 * 16 + 1]; u8 post[8 * 16 + 1]; } Span;      // the middle of the deck, a step sideways, 1 = a pair of posts
#define STEPS     8                                         // points per field
#define SPANS     64
#define WATER_Y() (((float (THISCALL*)(u8*))0x00547100)((u8*)0x006C9E98))
#define GROUND(v) (((char (THISCALL*)(u8*, V3*, int))0x00547D90)((u8*)0x006C9E98, (v), 0))
static Span g_span[SPANS]; static int g_spans; static float g_up = 0.25f, g_half = 0.27f;      // in widths of a field, see measure()
static float g_field = 1;
static float fRoot(float v) { float r; __asm__("fsqrt" : "=t"(r) : "0"(v)); return r; }
static float curve(float a, float b, float c, float d, float t) { float t2 = t * t, t3 = t2 * t; return ((-t3 + 2 * t2 - t) * a + (3 * t3 - 5 * t2 + 2) * b + (-3 * t3 + 4 * t2 + t) * c + (t3 - t2) * d) / 2; }
static int explored(int* p) {
    u8* pm = AT(GAME(), GAME_PLAYERS, u8*); if (!HAS_LOCAL(pm)) return 1;
    u8* seen = AT(AT(AT(GAME(), 0x34, u8*), 0x28, u8*) + AT(LOCAL_PLAYER(pm), PLAYER_INDEX, int) * 16, 0x14, u8*); return !seen || seen[p[1] * MAP_W + p[0]];
}
static void shape(u8* s, Span* o) {
    int m = (int)(PATH_END(s) - PATH(s)) / 2; V3 w[16]; if (m > 16) m = 16; float deck = WATER_Y() + g_up * g_field; o->n = 0;
    for (int i = 0; i < m; i++) FIELD_TO_WORLD(PATH(s) + 2 * i, &w[i].x);
    for (int i = 0; i < (m - 1) * STEPS; i++) {
        int k = i / STEPS; float t = (float)(i % STEPS) / STEPS; const V3 *a = &w[k ? k - 1 : 0], *b = &w[k], *c = &w[k + 1], *d = &w[k + 2 < m ? k + 2 : m - 1];
        V3 p = { curve(a->x, b->x, c->x, d->x, t), 0, curve(a->z, b->z, c->z, d->z, t) }; GROUND(&p); int land = p.y > deck; if (land && (!o->n || k >= m - 2)) { if (o->n && k >= m - 2) break; continue; }
        p.y = land ? p.y : deck; o->post[o->n] = i % STEPS == 0 && k > 0; o->c[o->n++] = p;
    }
    for (int i = 0; i < o->n; i++) { const V3 *a = &o->c[i ? i - 1 : 0], *b = &o->c[i < o->n - 1 ? i + 1 : i]; float x = b->x - a->x, z = b->z - a->z, l = fRoot(x * x + z * z); if (l < 0.0001f) l = 1; V3 r = { -z / l * g_half * g_field, 0, x / l * g_half * g_field }; o->side[i] = r; }
}
static int elsewhere(u8* f) { return f && AT(f, 0x7C, u8*) - AT(f, 0x78, u8*) > 0x48; }      // has this flag another road as well?
static void look(void) {                                    // all bridges of the moment
    g_spans = 0; if (!GAME() || !AT(GAME(), GAME_WORLD, u8*) || !STREETS() || !MAP_W) return; u8* streets = STREETS();
    int a[2] = { 10, 10 }, b[2] = { 11, 10 }; V3 p, q; FIELD_TO_WORLD(a, &p.x); FIELD_TO_WORLD(b, &q.x); g_field = q.x > p.x ? q.x - p.x : p.x - q.x;
    for (int i = 0; i < 8; i++) for (u8** r = AT(streets + i * 16, 0x0C, u8**); r && r < AT(streets + i * 16, 0x10, u8**) && g_spans < SPANS; r++) {
        u8* s = *r; int n = (int)(PATH_END(s) - PATH(s)) / 2; if (n < 3 || !WATER(PATH(s) + 2) || WATERWAY(s) || !(explored(PATH(s)) || explored(PATH_END(s) - 2))) continue;
        Span* o = &g_span[g_spans++]; o->built = SITE(s) ? LAID(s) / (float)price(s) : 1; shape(s, o);
        if (o->built < 1 && !elsewhere(END_FLAG(s + 0x38)) && elsewhere(END_FLAG(s + 0x58))) for (int j = 0, k = o->n - 1; j < k; j++, k--) { V3 c = o->c[j], r = o->side[j]; u8 e = o->post[j]; o->c[j] = o->c[k]; o->side[j] = o->side[k]; o->post[j] = o->post[k]; o->c[k] = c; o->side[k] = r; o->post[k] = e; }     // it grows from the shore the builder comes from
    }
}
__attribute__((used)) int __cdecl onDeck(V3* p) {          // the point of a deck under (or over) this place
    float least = g_field * g_field * 0.2f; const Span* o = NULL; int at = 0;
    for (int i = 0; i < g_spans; i++) for (int j = 0; j < g_span[i].n; j++) { const V3* c = &g_span[i].c[j]; float x = c->x - p->x, z = c->z - p->z, d = x * x + z * z; if (d < least) { least = d; o = &g_span[i]; at = j; } }
    
    if (!o) return 0;
    if (o->built < 1) { int edge = (int)(o->built * (o->n - 1)) - 1; if (edge < 0) edge = 0; if (at > edge) { *p = o->c[edge]; return 1; } }    // the builder stands where the boards end
    V3 g = *p; GROUND(&g); p->y = g.y > o->c[at].y ? g.y : o->c[at].y; return 1;
}
// Where the game decides how high a settler stands: on a bridge that is settled here. Otherwise its own next step (edi = 2: he is in the water).
__asm__(".globl _brHeight\n_brHeight:\n pushal\n leal 0x44(%esp), %eax\n pushl %eax\n call _onDeck\n addl $4, %esp\n testl %eax, %eax\n popal\n jnz 1f\n cmpl $2, %edi\n jne 2f\n movl $0x56CCF0, (%esp)\n2: ret\n1: movl $0x56CCFE, (%esp)\n ret\n");
// "is he on the water?", asked before a settler gets a boat under his feet or sinks in: on a bridge he does not
__attribute__((used)) int __cdecl dry(const V3* p) { V3 q = *p; return onDeck(&q); }
__asm__(".globl _brDry\n_brDry:\n pushl %ecx\n leal 0x54(%ecx), %eax\n pushl %eax\n call _dry\n addl $4, %esp\n popl %ecx\n testl %eax, %eax\n jnz 1f\n movl $0x5909C0, %eax\n jmp *%eax\n1: xorl %eax, %eax\n ret\n");
extern void brHeight(void), brDry(void);

static IDirect3DTexture9* g_wood; static IDirect3DDevice9* g_woodDev; static float g_m[16]; static D3DVIEWPORT9 g_vp;
static int wood(IDirect3DDevice9* d) {                      // 64 x 64: four boards side by side (v), grain along u
    if (g_wood && g_woodDev == d) return 1;
    D3DLOCKED_RECT r; g_woodDev = d; if (FAILED(IDirect3DDevice9_CreateTexture(d, 64, 64, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &g_wood, NULL))) { g_wood = NULL; return 0; }
    if (FAILED(IDirect3DTexture9_LockRect(g_wood, 0, &r, NULL, 0))) return 0;
    u32 seed = 7; static const int TONE[4] = { 0, -14, 9, -6 };
    for (int y = 0; y < 64; y++) { int grain = 0; for (int x = 0; x < 64; x++) {
        seed = seed * 1103515245u + 12345u; if (x % 9 == 0) grain = (int)(seed >> 16 & 31) - 15; int e = y & 15, l = TONE[y >> 4] + grain + (int)(seed >> 20 & 7), gap = e == 0 || e == 15;
        int R = 158 + l, G = 112 + l, B = 66 + l * 2 / 3; if (gap) { R = R * 2 / 5; G = G * 2 / 5; B = B * 2 / 5; } if ((x < 3 || x > 60) && (e == 7 || e == 8)) { R = 60; G = 48; B = 40; }
        ((u32*)((u8*)r.pBits + y * r.Pitch))[x] = 0xFF000000u | (u32)R << 16 | (u32)G << 8 | (u32)B; } }
    IDirect3DTexture9_UnlockRect(g_wood, 0); return 1;
}
#define VERTS 6000
static OvVertex g_v[VERTS]; static int g_n, g_lost;
static OvVertex eye(V3 p, DWORD c, float u, float v) {
    const float* m = g_m; float x = p.x * m[0] + p.y * m[4] + p.z * m[8] + m[12], y = p.x * m[1] + p.y * m[5] + p.z * m[9] + m[13], z = p.x * m[2] + p.y * m[6] + p.z * m[10] + m[14], w = p.x * m[3] + p.y * m[7] + p.z * m[11] + m[15];
    if (w < 0.01f) { g_lost = 1; w = 0.01f; }
    OvVertex o = { g_vp.X + (1 + x / w) * g_vp.Width / 2, g_vp.Y + (1 - y / w) * g_vp.Height / 2, z / w, 1 / w, c, u, v }; return o;
}
static void quad(V3 a, V3 b, V3 c, V3 d, DWORD col, float u, float v0, float v1) {    // a-b one edge, d-c the opposite one
    if (g_n > VERTS - 6) return;
    g_lost = 0; OvVertex p = eye(a, col, 0, v0), q = eye(b, col, u, v0), r = eye(c, col, u, v1), s = eye(d, col, 0, v1); if (g_lost) return;
    OvVertex* o = g_v + g_n; o[0] = p; o[1] = q; o[2] = r; o[3] = p; o[4] = r; o[5] = s; g_n += 6;
}
static V3 add(V3 a, V3 b, float k, float up) { V3 r = { a.x + b.x * k, a.y + b.y * k + up, a.z + b.z * k }; return r; }
static void beam(V3 a, V3 b, V3 side, float w, float h) {   // a square beam from a to b, w half as wide, h high (upwards from a and b)
    quad(add(a, side, w, h), add(b, side, w, h), add(b, side, -w, h), add(a, side, -w, h), 0xFFE8E0D8, 1, 0.27f, 0.47f);
    quad(add(a, side, w, 0), add(b, side, w, 0), add(b, side, w, h), add(a, side, w, h), 0xFFA8A098, 1, 0.27f, 0.47f);
    quad(add(a, side, -w, 0), add(b, side, -w, 0), add(b, side, -w, h), add(a, side, -w, h), 0xFF989088, 1, 0.27f, 0.47f);
}
static void post(V3 at, V3 side, float low, float high, float w) {
    V3 f = { -side.z, 0, side.x }; V3 k[4] = { add(add(at, side, w, 0), f, w, 0), add(add(at, side, w, 0), f, -w, 0), add(add(at, side, -w, 0), f, -w, 0), add(add(at, side, -w, 0), f, w, 0) }; static const DWORD C[4] = { 0xFFB0A8A0, 0xFF908880, 0xFFA09890, 0xFFC8C0B8 };
    for (int i = 0; i < 4; i++) { V3 a = k[i], b = k[(i + 1) & 3], c = b, d = a; a.y = b.y = low; c.y = d.y = high; quad(a, d, c, b, C[i], 1, 0.27f, 0.47f); }
    for (int i = 0; i < 4; i++) k[i].y = high; quad(k[0], k[1], k[2], k[3], 0xFFF0E8E0, 0.3f, 0.27f, 0.47f);
}
static void build(const Span* o) {
    float thick = 0.07f * g_field, rail = 0.30f * g_field, low = WATER_Y() - 0.02f * g_field, done = o->built * (o->n - 1); int last = -1;
    for (int i = 0; i + 1 < o->n; i++) {
        V3 a = o->c[i], b = o->c[i + 1], s = o->side[i], t = o->side[i + 1];
        if (i < done) {
            quad(add(a, s, 1, 0), add(a, s, -1, 0), add(b, t, -1, 0), add(b, t, 1, 0), 0xFFFFF8F0, 1, (i & 1) * 0.5f, (i & 1) * 0.5f + 0.5f);
            quad(add(a, s, 1, 0), add(b, t, 1, 0), add(b, t, 1, -thick), add(a, s, 1, -thick), 0xFF8C847C, 1, 0.3f, 0.45f); quad(add(a, s, -1, 0), add(b, t, -1, 0), add(b, t, -1, -thick), add(a, s, -1, -thick), 0xFF7C746C, 1, 0.3f, 0.45f);
        }
    }
    for (int i = 0; i < o->n; i++) if (o->post[i] || i == 0 || i == o->n - 1) {
        for (int k = -1; k <= 1; k += 2) post(add(o->c[i], o->side[i], k, 0), o->side[i], low < o->c[i].y - rail ? low : o->c[i].y - rail, o->c[i].y + rail, 0.13f);
        if (last >= 0 && done >= i - 0.01f) for (int k = -1; k <= 1; k += 2) for (int j = last; j < i; j++) beam(add(o->c[j], o->side[j], k, rail * 0.72f), add(o->c[j + 1], o->side[j + 1], k, rail * 0.72f), o->side[j], 0.06f, 0.05f * g_field);
        last = i;
    }
}
static IDirect3DDevice9* g_dev; static int g_sw, g_sh, g_hover;
static void __cdecl draw(IDirect3DDevice9* d, int w, int h) {
    g_dev = d; g_sw = w; g_sh = h; g_hover = 0; look(); if (!g_spans || !wood(d)) return;
    u8* cam = CAMERA(); if (!cam) return; const float *v = &AT(cam, 0x1B4, float), *q = &AT(cam, 0x1F4, float); memcpy(&g_vp, cam + 0xD8, sizeof(g_vp));
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) { float f = 0; for (int k = 0; k < 4; k++) f += v[i * 4 + k] * q[k * 4 + j]; g_m[i * 4 + j] = f; }
    g_n = 0; for (int i = 0; i < g_spans; i++) build(&g_span[i]); if (!g_n) return;
    OvState st; if (!ovBegin(d, &st)) return;
    if (st.rt) IDirect3DDevice9_SetRenderTarget(d, 0, st.rt); if (st.ds) IDirect3DDevice9_SetDepthStencilSurface(d, st.ds); IDirect3DDevice9_SetViewport(d, &st.vp);
    if (g_log > 1) { static int told; if (!told) { D3DSURFACE_DESC a, b; memset(&a, 0, sizeof(a)); memset(&b, 0, sizeof(b)); if (st.rt) IDirect3DSurface9_GetDesc(st.rt, &a); if (st.ds) IDirect3DSurface9_GetDesc(st.ds, &b); char t[200]; wsprintfA(t, "picture %dx%d ms %d, depth %dx%d format %d, view %d,%d %dx%d z %d-%d, field %d/1000", a.Width, a.Height, a.MultiSampleType, b.Width, b.Height, b.Format, g_vp.X, g_vp.Y, g_vp.Width, g_vp.Height, (int)(g_vp.MinZ * 100), (int)(g_vp.MaxZ * 100), (int)(g_field * 1000)); say(t); told = 1; } }
    IDirect3DDevice9_SetRenderState(d, D3DRS_ZENABLE, 1); IDirect3DDevice9_SetRenderState(d, D3DRS_ZWRITEENABLE, 1); IDirect3DDevice9_SetRenderState(d, D3DRS_ZFUNC, D3DCMP_LESSEQUAL); IDirect3DDevice9_SetRenderState(d, D3DRS_ALPHABLENDENABLE, 0);
    IDirect3DDevice9_SetSamplerState(d, 0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP); IDirect3DDevice9_SetTexture(d, 0, (IDirect3DBaseTexture9*)g_wood);
    IDirect3DDevice9_DrawPrimitiveUP(d, D3DPT_TRIANGLELIST, g_n / 3, g_v, sizeof(OvVertex)); ovEnd(d, &st);
}

// ---- the button: a small box at the right edge of the game's window of a flag, which has no room for a sixth picture ----
// It starts the drawing of a waterway, only the kind sent with the order is 2 instead of 1.
#define FLAG_DRAW   0x00669AE0                              // how the game draws the window of a flag
#define SCREEN(win) AT(win, O(0x688, 0x5FC), u8*)
#define PICKED(win) (&AT(SCREEN(win), SCREEN_FLAG, int))         // the field of the flag
#define START_ROAD(win, kind) (((void (THISCALL*)(u8*, int))0x00489D60)(SCREEN(win), (kind)))
#define CLOSE_FLAG(win) (((void (THISCALL*)(u8*))0x004C4B70)(win))
#define FIELD_STEP(p, dir) (((void (THISCALL*)(int*, int, int, int))0x00539240)((p), (dir), 1, 0))
static u32 g_flagDraw; static int g_kind, g_ready, g_btn, g_held, g_size, g_state = -1; static u8* g_win; static OvSurface g_pic; static HFONT g_font; static WCHAR g_face[LF_FACESIZE];
__attribute__((used)) int __cdecl kindOf(int waterway) { int k = waterway & 255 ? g_kind ? 2 : 1 : 0; g_kind = 0; return k; }
__asm__(".globl _brKind\n_brKind:\n pushl %ecx\n pushl %edx\n movzbl %cl, %ecx\n pushl %ecx\n call _kindOf\n addl $4, %esp\n popl %edx\n popl %ecx\n ret\n");
extern void brKind(void);
static int atShore(const int* f) {                          // can a bridge begin here: is there water next to the flag?
    if (f[0] < 1 || f[1] < 1 || f[0] >= MAP_W - 1 || f[1] >= *(int*)0x006C0BF4 - 1) return 0;
    for (int d = 0; d < 6; d++) { int p[2] = { f[0], f[1] }; FIELD_STEP(p, d); if (p[0] >= 0 && p[1] >= 0 && p[0] < MAP_W && p[1] < *(int*)0x006C0BF4 && WATER(p)) return 1; }
    return 0;
}
#define Z(v) ((v) * g_size / 100)
#define BOX_W 62
#define BOX_H 64
#define TIP_W 330
#define TIP_H 50
static int paintBox(void) {                                 // 0 no water, 1 ready, 2 with the mouse on it; below: the words
    int want = g_ready ? g_hover ? 2 : 1 : 0; if (g_pic.px && g_pic.dev == g_dev && g_state == want) return 1;
    if (!g_pic.px) { if (!ovInit(&g_pic, 1024, 512)) return 0; g_font = ovFontNamed(Z(15), 0, g_face); }
    static Art icon = { NULL, 88, 88 }; icon.px = (DWORD*)BRIDGE_ICON; GdiFlush(); memset(g_pic.px, 0, 1024 * 512 * 4); g_state = want;
    int w = Z(BOX_W), h = Z(BOX_H), th = Z(TIP_H), tw = Z(TIP_W), y = h + 2; static const COLORREF LINE[3] = { RGB(90, 40, 0), RGB(255, 227, 198), RGB(145, 99, 66) };
    for (int k = 0; k < 2; k++) { int W = k ? tw : w, H = k ? th : h, Y = k ? y : 0; ovFill(g_pic.dc, 0, Y, W, H, RGB(12, 28, 51)); for (int i = 0; i < 3; i++) ovFrame(g_pic.dc, i, Y + i, W - 2 * i, H - 2 * i, LINE[i]); }
    artDraw(&g_pic, &icon, 0, 0, 88, 88, Z(9), Z(8), Z(44), Z(44), 255); if (want != 1) artShade(&g_pic, Z(9), Z(8), Z(44), Z(44), want ? 0xFFFFFF : 0x0C1C33, want ? 40 : 150);
    ovText(g_pic.dc, g_font, Z(10), y + Z(6), tw - Z(20), Z(19), RGB(255, 226, 164), DT_LEFT | DT_END_ELLIPSIS, TR(L"Build a bridge", L"Zbuduj most"));
    ovText(g_pic.dc, g_font, Z(10), y + Z(25), tw - Z(20), Z(19), RGB(236, 238, 240), DT_LEFT | DT_END_ELLIPSIS, want ? TR(L"4 boards for every field of water, all may cross", L"4 deski na każde pole wody, przejdzie każdy") : TR(L"There is no water next to this flag", L"Przy tej fladze nie ma wody"));
    GdiFlush(); for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) g_pic.px[j * 1024 + i] |= i < 3 || j < 3 || i >= w - 3 || j >= h - 3 ? 0xFF000000u : 0xF0000000u;
    for (int j = y; j < y + th; j++) for (int i = 0; i < tw; i++) g_pic.px[j * 1024 + i] |= 0xF0000000u;
    return ovUpload(&g_pic, g_dev, y + th);
}
static void THISCALL drawFlag(u8* win) {
    ((void (THISCALL*)(u8*))g_flagDraw)(win); g_win = NULL;
    if (!g_dev || !GAME() || !AT(GAME(), GAME_WORLD, u8*) || !SCREEN(win) || !MAP_W) return;
    float* r = &AT(win, WINDOW_PLACE, float); if (!g_size) { g_size = (int)(r[4] * g_sw / 304 * 100 + 0.5f); if (g_size < 40) g_size = 40; if (g_size > 300) g_size = 300; }
    int x = (int)(r[0] * g_sw + 0.5f) + Z(286), y = (int)(r[1] * g_sh + 0.5f) + Z(23), w = Z(BOX_W), h = Z(BOX_H); if (x + w > g_sw) x = (int)(r[0] * g_sw + 0.5f) - w + 1;
    HWND f = GetForegroundWindow(); DWORD pid = 0; POINT c; RECT rc; g_win = win; g_ready = atShore(PICKED(win));
    if (f && (GetWindowThreadProcessId(f, &pid), pid == GetCurrentProcessId()) && GetCursorPos(&c) && ScreenToClient(f, &c) && GetClientRect(f, &rc) && rc.right > 0 && rc.bottom > 0) { int mx = c.x * g_sw / rc.right, my = c.y * g_sh / rc.bottom; g_hover = mx >= x && my >= y && mx < x + w && my < y + h; }
    OvState st; if (!paintBox() || !ovBegin(g_dev, &st)) return;
    ovQuad(g_dev, &g_pic, (float)x, (float)y, (float)w, (float)h, 0, 0, w, h, 0xFFFFFFFF);
    if (g_hover) { int tx = x, ty = (int)(r[1] * g_sh + 0.5f) - Z(TIP_H) - Z(6); if (tx + Z(TIP_W) > g_sw) tx = g_sw - Z(TIP_W); if (ty < 0) ty = y + h + Z(6); ovQuad(g_dev, &g_pic, (float)tx, (float)ty, (float)Z(TIP_W), (float)Z(TIP_H), 0, h + 2, Z(TIP_W), Z(TIP_H), 0xFFFFFFFF); }
    ovEnd(g_dev, &st);
}
static void walkers(void) {                                 // only now: other mods (fish.dll) compare this place with the original game when they load
    static int done; if (done) return;
    done = 1; u8 c[6] = { 0xE8, 0, 0, 0, 0, 0x90 }; *(u32*)(c + 1) = (u32)brWalk - (0x00467D5B + 5);
    if (!g_host->writeCode(0x00467D5B, c, 6)) say("bridges carry roads only"); else if (g_log) say("walkers may cross");
}
static void __cdecl frame(void) {
    walkers();
    int down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0, click = down && !g_btn; g_btn = down; if (!down) g_held = 0;
    if (!click || !g_hover || !g_win || !GAME() || !AT(GAME(), GAME_WORLD, u8*)) return;
    g_held = 1; if (!g_ready) return;
    u8* win = g_win; g_hover = 0; g_win = NULL; g_kind = 1; START_ROAD(win, 2); g_kind = 0; CLOSE_FLAG(win); if (g_log) say("button: draw a bridge");
}
static int __cdecl mouseIsOurs(void) { return g_hover || g_held; }

__declspec(dllexport) int __cdecl S2ModInit(const S2Host* host) {
    g_host = host; if (host->apiVersion < 2 || !GetPrivateProfileIntW(L"Bridge", L"Enabled", 1, host->ini)) return 0;
    g_log = GetPrivateProfileIntW(L"Bridge", L"Log", 0, host->ini);
    for (int i = 0; i < (int)(sizeof(SIGS_bridge) / sizeof(*SIGS_bridge)); i++) if (!host->sameBytes(SIGS_bridge[i].addr, SIGS_bridge[i].bytes, SIGS_bridge[i].len)) { say("this is another version of the game: bridges stay off"); return 0; }
    static const struct { u32 at; void* to; int len; } HOOK[] = { { 0x0061B8C7, brStart, 5 }, { 0x0045EB23, brDone, 5 }, { 0x00531EAD, newStreet, 5 }, { 0x00533CF3, brSplit, 5 }, { 0x0045EDB6, after, 5 }, { 0x00466FC6, manned, 5 }, { 0x0056CCC4, brHeight, 5 }, { 0x00593DF3, brDry, 5 }, { 0x0061A886, brKind, 7 } };
    for (int i = 0; i < 9; i++) { u8 c[8] = { 0xE8, 0, 0, 0, 0, 0x90, 0x90, 0x90 }; *(u32*)(c + 1) = (u32)HOOK[i].to - (HOOK[i].at + 5); if (!host->writeCode(HOOK[i].at, c, HOOK[i].len)) { say("could not change the game"); return 0; } }
    u32 now = (u32)drawFlag; g_flagDraw = *(u32*)FLAG_DRAW; if (!host->writeCode(FLAG_DRAW, &now, 4)) return 0;
    GetPrivateProfileStringW(L"GarrisonPanel", L"Font", L"Palatino Linotype", g_face, LF_FACESIZE, host->ini); langInit(host); host->onFrame(frame); host->onMouse(mouseIsOurs);
    underInit(host, draw); say("ready"); return 1;
}
