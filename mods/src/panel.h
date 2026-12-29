// A window in the look of the game for one mod: frame, title, buttons, dragging, one key to open it. Painted with the
// pictures of the installed game (gameart.h). The mod gives three functions: paint, a number that changes when the
// contents change, and what a click does.
// Licence: GPL-3.0-or-later
#pragma once
#include "gameart.h"

#define P(v) ((v) * pn.scale / 100)
#define C_BACK  RGB(19, 41, 65)
#define C_LINE  RGB(56, 84, 116)
#define C_GOLD  RGB(196, 146, 74)
#define C_TITLE RGB(255, 226, 164)
#define C_TEXT  RGB(236, 238, 240)
#define C_DIM   RGB(164, 184, 204)
#define C_WARN  RGB(255, 150, 110)
#define PAD     16
#include "lang.h"
#include "endgame.h"
#define HEAD    29                                      // height of the stone title bar
#define ACT_CLOSE  1                                    // a mod's own actions start at 10
#define ACT_REPEAT 0x1000                               // added to an action: repeats while the button is held

typedef struct { int x, y, w, h, act, arg; const WCHAR* tip; } PnHit;
static struct {
    const S2Host* host; const WCHAR* section; const char* log; const WCHAR* title[2];
    int open, startOpen, key, scale, x, y, w, h, baseW, baseH;     // baseH: the highest the window can get, at 100 %
    int hover, mx, my, drag, dx, dy, btn, held, drawCursor, artTried; DWORD again; int heldAct, heldArg;
    void (*back)(int w, int h);                         // when given: no window of its own but a part of one of the game's; paints the ground, and the mod calls pnDraw itself
    int (*paint)(void);                                 // paints below the title, gives the height at 100 %
    u32 (*hash)(void); void (*act)(int act, int arg);
    PnHit hit[160]; int hits; u32 last; u8* alpha; u8* world; int player;
    OvSurface s, cur; HFONT font, bold, small, titleFont; WCHAR face[LF_FACESIZE];
    Art parts, goods, slots, round, frame;
} pn;

static int pnKey(int vk) { static u8 was[256]; int d = s2_down(vk), r = d && !was[vk]; was[vk] = (u8)d; return r; }
static u8* pnWorld(int* player) {
    u8* game = GAME();
    if (!game) return NULL;
    u8* w = AT(game, GAME_WORLD, u8*); u8* pm = AT(game, GAME_PLAYERS, u8*);
    if (!w || !pm || !NET() || !HAS_LOCAL(pm)) return NULL;
    *player = AT(LOCAL_PLAYER(pm), PLAYER_INDEX, int);
    return w;
}
static HWND pnWindow(void) { DWORD pid = 0; HWND h = GetForegroundWindow(); if (h) GetWindowThreadProcessId(h, &pid); return pid == GetCurrentProcessId() ? h : NULL; }
static void pnSave(const WCHAR* key, int v) { WCHAR t[16]; wsprintfW(t, L"%d", v); WritePrivateProfileStringW(pn.section, key, t, pn.host->ini); }

static int pnHot(int x, int y, int w, int h) { int mx = pn.mx - pn.x, my = pn.my - pn.y; return pn.hover && mx >= x && my >= y && mx < x + w && my < y + h; }
static void pnHit(int x, int y, int w, int h, int act, int arg, const WCHAR* tip) { if (pn.hits < 160) { PnHit t = { x, y, w, h, act, arg, tip }; pn.hit[pn.hits++] = t; } }
static const WCHAR* pnTip(void) { for (int i = 0; pn.hover && i < pn.hits; i++) if (pnHot(pn.hit[i].x, pn.hit[i].y, pn.hit[i].w, pn.hit[i].h)) return pn.hit[i].tip; return NULL; }
static void pnText(HFONT f, int x, int y, int w, int h, COLORREF c, UINT fmt, const WCHAR* t) {      // text with a dark edge, as in the game
    ovText(pn.s.dc, f, x + 1, y + 1, w, h, RGB(4, 8, 14), fmt, t); ovText(pn.s.dc, f, x, y, w, h, c, fmt, t);
}
static __attribute__((unused)) void pnSlot(int x, int y, int w, int h, int on) {        // the game's dark field, with a green glow when chosen
    if (pn.slots.px) artSlice(&pn.s, &pn.slots, on ? 49 : 1, 81, 45, 42, 8, 8, 8, 8, x, y, w, h, 100, 255, 0);
    else { ovFill(pn.s.dc, x, y, w, h, RGB(12, 30, 40)); ovFrame(pn.s.dc, x, y, w, h, on ? RGB(40, 220, 160) : C_LINE); }
}
static __attribute__((unused)) void pnButton(int x, int y, int w, int h, const WCHAR* t, int act, int arg, const WCHAR* tip) {      // the game's long stone button
    int o = pnHot(x, y, w, h);
    if (pn.parts.px) artSlice(&pn.s, &pn.parts, o ? 8 : 9, o ? 264 : 185, o ? 206 : 204, o ? 25 : 23, 10, 6, 10, 6, x, y, w, h, 100, 255, 0);
    else { ovFill(pn.s.dc, x, y, w, h, o ? RGB(180, 90, 20) : RGB(84, 26, 20)); ovFrame(pn.s.dc, x, y, w, h, C_GOLD); }
    pnText(pn.font, x + P(4), y, w - P(8), h - 1, o ? RGB(255, 255, 255) : C_TITLE, DT_CENTER | DT_END_ELLIPSIS, t);
    pnHit(x, y, w, h, act, arg, tip);
}
static __attribute__((unused)) void pnArrow(int x, int y, int d, int right, int enabled, int act, int arg, const WCHAR* tip) {
    int o = enabled && pnHot(x, y, d, d);
    if (pn.parts.px) artDraw(&pn.s, &pn.parts, (right ? 104 : 8) + (o ? 64 : 0), 152, 20, 20, x, y, d, d, enabled ? 255 : 90);
    else { ovFrame(pn.s.dc, x, y, d, d, C_GOLD); pnText(pn.font, x, y, d, d, C_TITLE, DT_CENTER, right ? L">" : L"<"); }
    if (enabled) pnHit(x, y, d, d, act, arg, tip);
}
static __attribute__((unused)) void pnGood(int col, int row, int x, int y, int d, int alpha) {
    if (pn.goods.px) artDraw(&pn.s, &pn.goods, 48 * col + 3, 48 * row + 2, 42, 40, x, y, d, d, alpha);
}
static __attribute__((unused)) void pnRow(int x, int y, int w, int h) { int o = pnHot(x, y, w, h); artShade(&pn.s, x, y, w, h, o ? 0x5A86B4 : 0x000000, o ? 90 : 70); }

static void pnPaint(void) {
    HDC dc = pn.s.dc; int W = P(pn.baseW), H, head = P(HEAD);
    if (!pn.artTried) {
        pn.artTried = 1;
        int n = artLoad(pn.host, &pn.parts, "uielements0.dds") + artLoad(pn.host, &pn.goods, "uielements1.dds") + artLoad(pn.host, &pn.slots, "uielements3.dds") + artLoad(pn.host, &pn.round, "uielements5.dds") + artLoad(pn.host, &pn.frame, "uimedium2dialog.dds");
        if (n < 5) pn.host->log(pn.log, "some pictures of the game are missing");
    }
    for (int pass = 0; pass < 2; pass++) {              // the first time only to learn the height
        H = P(pn.h ? pn.h : pn.baseH); if (H > pn.s.h) H = pn.s.h;
        if (pn.back) { GdiFlush(); memset(pn.s.px, 0, pn.s.w * H * 4); pn.back(W, H); GdiFlush(); }
        else if (pn.frame.px) {
            for (int i = 0; i < pn.s.w * H; i++) pn.s.px[i] = 0;
            artSlice(&pn.s, &pn.frame, 8, 8, 464, 267, 20, 28, 20, 20, 0, 0, W, H, pn.scale * 6 / 5, 255, 1);
        } else {
            ovFill(dc, 0, 0, W, H, C_BACK); ovFill(dc, 0, 0, W, head, RGB(66, 56, 50)); ovFrame(dc, 0, 0, W, H, C_GOLD); GdiFlush();
            for (int i = 0; i < pn.s.w * H; i++) pn.s.px[i] |= 0xFF000000;
        }
        // GDI clears the alpha of what it touches: remember the frame's own, a little less transparent for the sake of the text
        for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) { u32 a = pn.s.px[j * pn.s.w + i] >> 24; pn.alpha[j * W + i] = (u8)(!pn.back && a >= 200 && a < 238 ? 238 : a); }
        pn.hits = 0; if (!pn.back) {
        int cd = P(21), cx = W - cd - P(8), cy = P(4), o = pnHot(cx, cy, cd, cd);
        if (pn.slots.px) artDraw(&pn.s, &pn.slots, o ? 441 : 417, 32, 18, 17, cx, cy, cd, cd, 255); else pnText(pn.bold, cx, cy, cd, cd, C_TITLE, DT_CENTER, L"\u00D7");
        pnHit(cx, cy, cd, cd, ACT_CLOSE, 0, NULL);
        pnText(pn.titleFont, P(PAD), P(2), W - 2 * P(PAD), head - P(4), C_TITLE, DT_CENTER, pn.title[LANG]); }
        int h = pn.paint(); if (h > pn.baseH) h = pn.baseH;
        if (h == pn.h) break;
        pn.h = h; if (pass) { pn.last = 0; break; }
    }
    GdiFlush();
    for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) { DWORD* q = &pn.s.px[j * pn.s.w + i]; *q = (*q & 0xFFFFFF) | (DWORD)pn.alpha[j * W + i] << 24; }
}
static void pnCursor(void) {                            // our own arrow, where the game paints its cursor under our window
    static const char* const arrow[16] = { "X", "XX", "XoX", "XooX", "XoooX", "XooooX", "XoooooX", "XooooooX", "XoooooooX", "XooooooooX", "XoooooXXXX", "XooXooX", "XoX XooX", "XX  XooX", "X    XooX", "     XXX" };
    memset(pn.cur.px, 0, 32 * 32 * 4);
    for (int j = 0; j < 16; j++) for (int i = 0; arrow[j][i]; i++) if (arrow[j][i] != ' ') pn.cur.px[(j + 1) * 32 + 1 + i] = arrow[j][i] == 'X' ? 0xFF101010 : 0xFFFFF4DC;
}
static void __cdecl pnDraw(IDirect3DDevice9* dev, int sw, int sh) {
    if (!pn.open || !pnWorld(&pn.player)) { pn.hover = 0; return; }
    if (!pn.s.px) {
        if (!pn.scale) pn.scale = sh >= 2000 ? 175 : sh >= 1400 ? 135 : 100;
        while (pn.scale > 60 && (P(pn.baseW) > sw - 20 || P(pn.baseH) > sh - 20)) pn.scale -= 5;
        pn.alpha = artAlloc((P(pn.baseW) + 1) * (P(pn.baseH) + 1));
        if (!pn.alpha || !ovInit(&pn.s, P(pn.baseW), P(pn.baseH)) || !ovInit(&pn.cur, 32, 32)) { pn.open = 0; return; }
        pn.font = ovFontNamed(P(15), 0, pn.face); pn.bold = ovFontNamed(P(15), 1, pn.face); pn.small = ovFontNamed(P(13), 0, pn.face); pn.titleFont = ovFontNamed(P(17), 1, pn.face);
        pnCursor();
    }
    HWND wnd = pnWindow(); POINT c; RECT rc; int H = P(pn.h);
    pn.hover = 0;
    if (wnd && GetCursorPos(&c) && ScreenToClient(wnd, &c) && GetClientRect(wnd, &rc) && rc.right > 0 && rc.bottom > 0) {
        pn.mx = c.x * sw / rc.right; pn.my = c.y * sh / rc.bottom;
        if (pn.drag) { pn.x = pn.mx - pn.dx; pn.y = pn.my - pn.dy; }
        if (pn.x > sw - 60) pn.x = sw - 60;
        if (pn.y > sh - 40) pn.y = sh - 40;
        if (pn.x < 0) pn.x = 0;
        if (pn.y < 0) pn.y = 0;
        pn.hover = pn.drag || (pn.mx >= pn.x && pn.my >= pn.y && pn.mx < pn.x + pn.s.w && pn.my < pn.y + H);
    }
    u32 h = pn.hash(); h = (h ^ (pn.hover ? (u32)((pn.mx - pn.x) << 16 ^ (pn.my - pn.y)) + 1 : 0)) * 16777619u | 1;
    if (h != pn.last || pn.s.dev != dev) { pn.last = h; pnPaint(); if (!ovUpload(&pn.s, dev, P(pn.h))) pn.last = 0; }
    if (pn.cur.dev != dev) ovUpload(&pn.cur, dev, 32);
    OvState st; H = P(pn.h);
    if (pn.s.dev != dev || !ovBegin(dev, &st)) return;
    ovQuad(dev, &pn.s, (float)pn.x, (float)pn.y, (float)pn.s.w, (float)H, 0, 0, pn.s.w, H, 0xFFFFFFFF);
    if (pn.hover && pn.drawCursor && !pn.back) ovQuad(dev, &pn.cur, (float)pn.mx, (float)pn.my, 20, 36, 0, 0, 12, 20, 0xFFFFFFFF);
    ovEnd(dev, &st);
}
static u8* pnFrame(void) {                              // between two frames: key, clicks, dragging; gives the world or NULL
    int player = -1; u8* w = pnWorld(&player); int fg = pnWindow() != NULL, key = pnKey(pn.key) && s2_alone(pn.host, pn.key), down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0, click = down && !pn.btn;
    if (w != pn.world) { pn.open = w && pn.startOpen; pn.last = 0; }
    pn.world = w; pn.player = player; pn.btn = down;
    if (!down) { if (pn.drag) { pn.drag = 0; pnSave(L"X", pn.x); pnSave(L"Y", pn.y); } pn.held = pn.heldAct = 0; }
#ifndef PN_STAY                                         // a mod that opens and closes its window by itself
    if (w && !pn.back && endOpened() && pn.open) { pn.open = pn.hover = pn.heldAct = 0; pn.last = 0; }      // the end of the game: do not cover its window; the key opens ours again
#endif
    if (!w || !fg) return w;
    if (key) { pn.open = !pn.open; pn.hover = 0; pn.last = 0; }
    if (click && pn.open && pn.hover) {
        int i; pn.held = 1;
        for (i = 0; i < pn.hits; i++) if (pnHot(pn.hit[i].x, pn.hit[i].y, pn.hit[i].w, pn.hit[i].h)) break;
        if (i < pn.hits) {
            int a = pn.hit[i].act, g = pn.hit[i].arg; pn.last = 0;
            if (a == ACT_CLOSE) pn.open = 0; else pn.act(a & ~ACT_REPEAT, g);
            if (a & ACT_REPEAT) { pn.heldAct = a & ~ACT_REPEAT; pn.heldArg = g; pn.again = GetTickCount() + 450; }
        } else if (!pn.back && pn.my - pn.y < P(HEAD)) { pn.drag = 1; pn.dx = pn.mx - pn.x; pn.dy = pn.my - pn.y; }
    } else if (pn.heldAct && pn.open && (int)(GetTickCount() - pn.again) >= 0) { pn.again = GetTickCount() + 70; pn.last = 0; pn.act(pn.heldAct, pn.heldArg); }
    return w;
}
static int __cdecl pnMouse(void) { return (pn.open && pn.hover) || pn.held; }

static void pnInit(const S2Host* host, const char* log, const WCHAR* section, const WCHAR* key, int vk, int x, int y) {
    WCHAR v[16], path[MAX_PATH]; int n;
    pn.host = host; pn.log = log; pn.section = section; endInit(host);
    GetPrivateProfileStringW(section, L"Key", key, v, 16, host->ini); pn.key = s2_key(v, vk);
    pn.scale = GetPrivateProfileIntW(section, L"Scale", GetPrivateProfileIntW(L"GarrisonPanel", L"Scale", 0, host->ini), host->ini);
    if (pn.scale && (pn.scale < 60 || pn.scale > 250)) pn.scale = 0;
    pn.x = GetPrivateProfileIntW(section, L"X", x, host->ini); pn.y = GetPrivateProfileIntW(section, L"Y", y, host->ini);
    GetPrivateProfileStringW(L"GarrisonPanel", L"Font", L"Palatino Linotype", pn.face, LF_FACESIZE, host->ini);
    // with the patch's CursorFix the game paints its own cursor, which our window would cover
    lstrcpynW(path, host->modDir, MAX_PATH - 12); n = lstrlenW(path) - 1;
    while (n > 0 && path[n - 1] != '\\') n--;
    lstrcpyW(path + n, L"d3d9.ini"); GetPrivateProfileStringW(L"Game", L"CursorFix", L"off", v, 16, path);
    int fix = lstrcmpiW(v, L"on") == 0 || lstrcmpiW(v, L"true") == 0;
    pn.drawCursor = GetPrivateProfileIntW(L"GarrisonPanel", L"DrawCursor", fix, host->ini);
    if (!pn.back) host->onDraw(pnDraw); host->onMouse(pnMouse);
}
