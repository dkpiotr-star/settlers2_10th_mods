// Reads the game's own pictures (data\gfx\*.dds, wrapped "rc00" files) from the player's installation, so that a mod
// can look like the game without carrying any of its files. A file of the same name in s2mods\data\gfx goes first.
// Licence: GPL-3.0-or-later. File format: https://github.com/S2-modders/S2-10th-Anniversary-decrypter (MIT)
#pragma once
#include "overlay.h"

typedef struct { DWORD* px; int w, h; } Art;            // A8R8G8B8, straight alpha

static u32 artCrc(const u8* p, u32 n) {
    u32 c = 0xFFFFFFFF;
    while (n--) { c ^= *p++; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320 ^ (c >> 1) : c >> 1; }
    return ~c;
}
static u32 g_artRng;
static u32 artNext(void) {                              // x * 16807 mod (2^31 - 1), without 64-bit division
    u32 lo = (g_artRng & 0xFFFF) * 16807, hi = (g_artRng >> 16) * 16807;
    lo += (hi & 0x7FFF) << 16;
    if (lo > 0x7FFFFFFF) lo = (lo & 0x7FFFFFFF) + 1;
    lo += hi >> 15;
    if (lo > 0x7FFFFFFF) lo = (lo & 0x7FFFFFFF) + 1;
    return g_artRng = lo;
}
static void artSeed(u32 seed) {
    static const u8 fix[8] = { 12, 23, 10, 25, 8, 27, 6, 29 };
    u32 s = seed & 0x7FFFFFFF; int n = 0;
    for (u32 b = s; b; b &= b - 1) n++;
    if (n < 8) for (int i = 0; i < 8 - n; i++) s |= 1u << fix[i];
    else if (n > 24) for (int i = 0; i < 32 - n && i < 8; i++) s &= ~(1u << fix[i]);
    g_artRng = s ? s : 1;
}
static u8* artAlloc(u32 n) { return (u8*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n); }
static void artFree(void* p) { if (p) HeapFree(GetProcessHeap(), 0, p); }

static u8* artUnwrap(u8* d, u32 n, const char* name, u32* size) {   // name: lower case, without folder
    static const u8 base[16] = { 0xC9, 0x59, 0x46, 0xCA, 0xD9, 0xF0, 0x4F, 0x0A, 0xA1, 0x00, 0xAA, 0xB8, 0xCB, 0xE8, 0xDB, 0x6B };
    static u8 pad[256], ring[1024];
    u8 key[16]; u32 plain = AT(d, 16, u32), nn = lstrlenA(name);
    if (n <= 20 || AT(d, 0, u32) != 0x06091812 || AT(d, 4, u32) != 0x30306372 || plain > 64u << 20) return NULL;
    artSeed(artCrc((const u8*)name, nn));
    for (int i = 0; i < 16; i++) key[i] = base[i] ^ (u8)artNext();
    if (artCrc(key, 16) != AT(d, 12, u32)) return NULL;
    u8* b = d + 20; n -= 20;
    artSeed(artCrc(key, 16));
    u32 m = (artNext() & 0x7F) + 0x80;
    for (u32 i = 0; i < m; i++) pad[i] = (u8)artNext();
    for (u32 i = 0; i < n; i++) b[i] ^= pad[i % m];
    m = (artNext() & 0x0F) + 0x11;
    for (u32 i = 0; i < m; i++) pad[i] = (u8)artNext();
    u32 pos = artNext() % n, step = (artNext() & 0x1FFF) + 0x2000;
    for (; pos < n; pos += step) b[pos] ^= pad[((u32)key[pos & 15] ^ pos) % m];
    u8* out = artAlloc(plain + 32); u32 o = 0, i = 0, cur = 0x3F0;
    if (!out) return NULL;
    memset(ring, 0x20, sizeof(ring));
    while (i < n && o < plain) {
        u32 flags = b[i++];
        for (int k = 0; k < 8 && o < plain; k++, flags >>= 1) {
            if (flags & 1) { if (i >= n) break; out[o++] = ring[cur] = b[i++]; cur = (cur + 1) & 1023; continue; }
            if (i + 1 >= n) { i = n; break; }
            u32 p = b[i] + (b[i + 1] & 0xF0) * 16, len = (b[i + 1] & 15) + 3; i += 2;
            for (u32 q = 0; q < len && o < plain; q++) { u8 v = ring[(p + q) & 1023]; out[o++] = ring[cur] = v; cur = (cur + 1) & 1023; }
        }
    }
    if (o != plain || artCrc(out, plain) != AT(d, 8, u32)) { artFree(out); return NULL; }
    *size = plain;
    return out;
}

static int artDds(const u8* d, u32 n, Art* a) {         // DXT5 or 32 bits, first level only
    if (n < 128 || AT(d, 0, u32) != 0x20534444) return 0;
    int h = AT(d, 12, int), w = AT(d, 16, int); u32 four = AT(d, 84, u32);
    if (w < 4 || h < 4 || w > 4096 || h > 4096) return 0;
    if (four != 0x35545844 && !(four == 0 && AT(d, 88, u32) == 32)) return 0;
    if (n - 128 < (four ? (u32)(w * h) : (u32)(w * h * 4))) return 0;
    a->px = (DWORD*)artAlloc(w * h * 4); a->w = w; a->h = h;
    if (!a->px) return 0;
    if (!four) { memcpy(a->px, d + 128, w * h * 4); return 1; }
    const u8* s = d + 128;
    for (int y = 0; y < h; y += 4) for (int x = 0; x < w; x += 4, s += 16) {
        int al[8]; u32 c[4]; al[0] = s[0]; al[1] = s[1];
        if (al[0] > al[1]) for (int i = 1; i < 7; i++) al[i + 1] = ((7 - i) * al[0] + i * al[1]) / 7;
        else { for (int i = 1; i < 5; i++) al[i + 1] = ((5 - i) * al[0] + i * al[1]) / 5; al[6] = 0; al[7] = 255; }
        u32 e0 = AT(s, 8, unsigned short), e1 = AT(s, 10, unsigned short);
        int r0 = (e0 >> 11) * 255 / 31, g0 = (e0 >> 5 & 63) * 255 / 63, b0 = (e0 & 31) * 255 / 31, r1 = (e1 >> 11) * 255 / 31, g1 = (e1 >> 5 & 63) * 255 / 63, b1 = (e1 & 31) * 255 / 31;
        c[0] = r0 << 16 | g0 << 8 | b0; c[1] = r1 << 16 | g1 << 8 | b1;
        c[2] = (2 * r0 + r1) / 3 << 16 | (2 * g0 + g1) / 3 << 8 | (2 * b0 + b1) / 3; c[3] = (r0 + 2 * r1) / 3 << 16 | (g0 + 2 * g1) / 3 << 8 | (b0 + 2 * b1) / 3;
        u32 bits = AT(s, 12, u32), lo = s[2] | s[3] << 8 | s[4] << 16, hi = s[5] | s[6] << 8 | s[7] << 16;
        for (int i = 0; i < 16; i++) {
            int ai = i < 8 ? lo >> (3 * i) & 7 : hi >> (3 * (i - 8)) & 7;
            a->px[(y + i / 4) * w + x + i % 4] = (DWORD)al[ai] << 24 | c[bits >> (2 * i) & 3];
        }
    }
    return 1;
}

static int artLoad(const S2Host* host, Art* a, const char* name) {  // e.g. "uielements3.dds"
    WCHAR path[MAX_PATH * 2], file[64]; DWORD got = 0; int ok = 0;
    if (a->px) return 1;
    MultiByteToWideChar(CP_ACP, 0, name, -1, file, 64);
    for (int t = 0; t < 2 && !ok; t++) {
        lstrcpyW(path, host->modDir); lstrcatW(path, t ? L"..\\..\\data\\gfx\\" : L"data\\gfx\\"); lstrcatW(path, file);
        HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE) continue;
        u32 n = GetFileSize(h, NULL), size = n; u8* d = n > 20 && n < 64u << 20 ? artAlloc(n) : NULL; u8* p = NULL;
        if (d && ReadFile(h, d, n, &got, NULL) && got == n) {
            if (AT(d, 0, u32) == 0x20534444) ok = artDds(d, n, a);
            else if ((p = artUnwrap(d, n, name, &size)) != NULL) ok = artDds(p, size, a);
        }
        artFree(p); artFree(d); CloseHandle(h);
    }
    return ok;
}

// ---- painting into the bitmap ----
typedef struct { const Art* art; int sx, sy, sw, sh, dw, dh; DWORD* px; } ArtSprite;
static ArtSprite g_sprites[96]; static int g_spriteCount;

static DWORD artSample(const Art* a, int x0, int y0, int x1, int y1) {   // average of a source area, 1/256 pixels
    u32 A = 0, R = 0, G = 0, B = 0, W = 0;
    for (int y = y0 >> 8; y <= (y1 - 1) >> 8; y++) {
        int t = y << 8, wy = (y1 < t + 256 ? y1 : t + 256) - (y0 > t ? y0 : t);
        for (int x = x0 >> 8; x <= (x1 - 1) >> 8; x++) {
            int l = x << 8, wx = (x1 < l + 256 ? x1 : l + 256) - (x0 > l ? x0 : l); u32 w = (u32)(wx * wy) >> 6;
            if (x < 0 || y < 0 || x >= a->w || y >= a->h) { W += w; continue; }
            DWORD p = a->px[y * a->w + x]; u32 al = (p >> 24) * w >> 4;
            W += w; A += al; R += (p >> 16 & 255) * al >> 8; G += (p >> 8 & 255) * al >> 8; B += (p & 255) * al >> 8;
        }
    }
    if (!A || !W) return 0;
    u32 al = (A << 4) / W; if (al > 255) al = 255;
    R = (R << 8) / A; G = (G << 8) / A; B = (B << 8) / A;
    return al << 24 | (R > 255 ? 255 : R) << 16 | (G > 255 ? 255 : G) << 8 | (B > 255 ? 255 : B);
}
static const DWORD* artSprite(const Art* a, int sx, int sy, int sw, int sh, int dw, int dh) {
    for (int i = 0; i < g_spriteCount; i++) { ArtSprite* s = &g_sprites[i]; if (s->art == a && s->sx == sx && s->sy == sy && s->sw == sw && s->sh == sh && s->dw == dw && s->dh == dh) return s->px; }
    if (!a->px || dw < 1 || dh < 1) return NULL;
    if (g_spriteCount == 96) { while (g_spriteCount) artFree(g_sprites[--g_spriteCount].px); }
    ArtSprite s = { a, sx, sy, sw, sh, dw, dh, (DWORD*)artAlloc(dw * dh * 4) };
    if (!s.px) return NULL;
    for (int y = 0; y < dh; y++) for (int x = 0; x < dw; x++) {
        int x0 = (sx << 8) + x * (sw << 8) / dw, x1 = (sx << 8) + (x + 1) * (sw << 8) / dw, y0 = (sy << 8) + y * (sh << 8) / dh, y1 = (sy << 8) + (y + 1) * (sh << 8) / dh;
        s.px[y * dw + x] = artSample(a, x0, y0, x1 > x0 ? x1 : x0 + 1, y1 > y0 ? y1 : y0 + 1);
    }
    g_sprites[g_spriteCount] = s;
    return g_sprites[g_spriteCount++].px;
}
static void artPut(OvSurface* o, const DWORD* s, int dw, int dh, int dx, int dy, int alpha, int replace) {
    if (!s) return;
    GdiFlush();
    for (int y = 0; y < dh; y++) {
        if (dy + y < 0 || dy + y >= o->h) continue;
        for (int x = 0; x < dw; x++) {
            if (dx + x < 0 || dx + x >= o->w) continue;
            DWORD c = s[y * dw + x], *d = &o->px[(dy + y) * o->w + dx + x]; u32 a = (c >> 24) * alpha / 255, i = 255 - a;
            if (replace) { *d = c; continue; }
            if (a) *d = (*d & 0xFF000000) | ((c >> 16 & 255) * a + (*d >> 16 & 255) * i) / 255 << 16 | ((c >> 8 & 255) * a + (*d >> 8 & 255) * i) / 255 << 8 | ((c & 255) * a + (*d & 255) * i) / 255;
        }
    }
}
static void artDraw(OvSurface* o, const Art* a, int sx, int sy, int sw, int sh, int dx, int dy, int dw, int dh, int alpha) {
    artPut(o, artSprite(a, sx, sy, sw, sh, dw, dh), dw, dh, dx, dy, alpha, 0);
}
// stretches the middle only; l, t, r, b: border in the picture, scaled by s/100 in the result
static void artSlice(OvSurface* o, const Art* a, int sx, int sy, int sw, int sh, int l, int t, int r, int b, int dx, int dy, int dw, int dh, int s, int alpha, int replace) {
    int X[4] = { 0, l * s / 100, dw - r * s / 100, dw }, Y[4] = { 0, t * s / 100, dh - b * s / 100, dh }, U[4] = { 0, l, sw - r, sw }, V[4] = { 0, t, sh - b, sh };
    for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) {
        int w = X[i + 1] - X[i], h = Y[j + 1] - Y[j];
        if (w > 0 && h > 0 && U[i + 1] > U[i] && V[j + 1] > V[j]) artPut(o, artSprite(a, sx + U[i], sy + V[j], U[i + 1] - U[i], V[j + 1] - V[j], w, h), w, h, dx + X[i], dy + Y[j], alpha, replace);
    }
}
static void artShade(OvSurface* o, int x, int y, int w, int h, DWORD rgb, int a) {
    GdiFlush();
    for (int j = y; j < y + h && j < o->h; j++) for (int i = x; i < x + w && i < o->w; i++) {
        if (i < 0 || j < 0) continue;
        DWORD* d = &o->px[j * o->w + i]; u32 n = 255 - a;
        *d = (*d & 0xFF000000) | ((rgb >> 16 & 255) * a + (*d >> 16 & 255) * n) / 255 << 16 | ((rgb >> 8 & 255) * a + (*d >> 8 & 255) * n) / 255 << 8 | ((rgb & 255) * a + (*d & 255) * n) / 255;
    }
}
