// Drawing on the map but under every window: right after the game has drawn the world and before its first button or window.
// Several mods can do this at once: each one calls what it found there. Also soft, smooth bands for lines on the ground.
// Licence: GPL-3.0-or-later
#define UNDER_CALL 0x0049239D                           // game screen: "draw the buttons", was a call of 0x4DC100
static void (__cdecl* un_draw)(IDirect3DDevice9*, int, int); static IDirect3DDevice9* un_dev; static int un_w, un_h; static u32 un_was;
static void THISCALL underHook(u8* screen) {
    if (un_dev) un_draw(un_dev, un_w, un_h);
    ((void (THISCALL*)(u8*))un_was)(screen);
}
static void __cdecl underSeen(IDirect3DDevice9* dev, int w, int h) { un_dev = dev; un_w = w; un_h = h; }
static int underInit(const S2Host* host, void (__cdecl* draw)(IDirect3DDevice9*, int, int)) {
    u8 c[5] = { 0xE8 };
    if (!host->sameBytes(UNDER_CALL - 2, "\x8B\xCE\xE8", 3) || !host->sameBytes(UNDER_CALL + 5, "\x8B\x8E\xF8\x00\x00\x00\x6A\x0C", 8)) { host->onDraw(draw); return 0; }      // then as before, on top
    un_was = UNDER_CALL + 5 + *(u32*)(UNDER_CALL + 1); un_draw = draw; *(u32*)(c + 1) = (u32)underHook - (UNDER_CALL + 5);
    host->onDraw(underSeen); return host->writeCode(UNDER_CALL, c, 5);
}

#define BAND_STEPS 4
#define BAND_MOST  1024
typedef struct { float x, y, half; DWORD c; } BandPoint;
static inline float unRoot(float v) { float r; __asm__("fsqrt" : "=t"(r) : "0"(v)); return r; }
static DWORD unMix(DWORD a, DWORD b, float t) {
    DWORD r = 0; for (int s = 0; s < 32; s += 8) { int p = a >> s & 255, q = b >> s & 255; r |= (DWORD)(p + (int)((q - p) * t)) << s; } return r;
}
// A curve through the points as one strip without gaps or overlaps. The texture runs across it: from (u, v0) to (u, v1).
static __attribute__((unused)) void band(IDirect3DDevice9* d, const BandPoint* p, int n, int closed, float u, float v0, float v1) {
    static BandPoint q[BAND_MOST]; static OvVertex s[2 * BAND_MOST]; int k = 0, m = closed ? n : n - 1; if (n < 2) return;
    for (int i = 0; i < m && k < BAND_MOST - BAND_STEPS - 1; i++) {
#define PT(j) (closed ? &p[((j) + n) % n] : &p[(j) < 0 ? 0 : (j) >= n ? n - 1 : (j)])
        const BandPoint *a = PT(i - 1), *b = PT(i), *c = PT(i + 1), *e = PT(i + 2);
        for (int j = 0; j < BAND_STEPS; j++) {
            float t = (float)j / BAND_STEPS, t2 = t * t, t3 = t2 * t, w0 = (-t3 + 2 * t2 - t) / 2, w1 = (3 * t3 - 5 * t2 + 2) / 2, w2 = (-3 * t3 + 4 * t2 + t) / 2, w3 = (t3 - t2) / 2;
            q[k].x = a->x * w0 + b->x * w1 + c->x * w2 + e->x * w3; q[k].y = a->y * w0 + b->y * w1 + c->y * w2 + e->y * w3; q[k].half = b->half + (c->half - b->half) * t; q[k++].c = unMix(b->c, c->c, t);
        }
    }
    q[k++] = closed ? q[0] : p[n - 1];
    for (int i = 0; i < k; i++) {
        const BandPoint *a = i ? &q[i - 1] : closed ? &q[k - 2] : q, *b = i < k - 1 ? &q[i + 1] : closed ? &q[1] : &q[i]; float dx = b->x - a->x, dy = b->y - a->y, l = unRoot(dx * dx + dy * dy); if (l < 0.01f) l = 0.01f;
        float nx = -dy / l * q[i].half, ny = dx / l * q[i].half;
        OvVertex x = { q[i].x + nx, q[i].y + ny, 0, 1, q[i].c, u, v0 }, y = { q[i].x - nx, q[i].y - ny, 0, 1, q[i].c, u, v1 }; s[2 * i] = x; s[2 * i + 1] = y;
    }
    IDirect3DDevice9_DrawPrimitiveUP(d, D3DPT_TRIANGLESTRIP, 2 * k - 2, s, sizeof(OvVertex));
}
