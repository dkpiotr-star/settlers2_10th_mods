// What the player sees of the lookout tower: the switch inside the game's own window of the tower, its range (red, or
// light blue for a scout), a mark at every building it strengthens and a thin dashed line to it, the grey range of an older tower that
// takes a part of it, the light blue line from which on the next tower may stand, the soldiers seen by a scouting tower, and the build menu that says why no second tower fits here. Nothing here changes
// the game; the switch sends a command. Included by tower.c only.
// Licence: GPL-3.0-or-later
#define GUI() (((u8* (*)(void))0x0047C4E0)())
#define WINDOW_OPEN(gui, i) (((int (THISCALL*)(u8*, int))0x0047AD00)((gui), (i)) & 0xFF)
#define BUILD_MENU   0
#define HOUSE_WINDOW 4                                  // the game's window of a house without production
#define WINDOW_RECT(w) (&AT((w), WINDOW_PLACE, float))         // [0] left, [1] top, [4] width, [5] height as parts of the screen, with a transparent edge of 8 dots
#define BUTTONS      25
#define BUTTON(w, i) ((w) + O(0xE58, 0xD68) + (i) * O(0x1F0, 0x1D8))        // of the build menu: +0x0C left edge, +0x10 top, +0x1C width, +0x20 height as parts of the screen, +0x30 type, then:
enum { BT_ON = O(0xB8, 0x9C), BT_SHOWN = O(0xC0, 0xA4), BT_HINT = O(0x16C, 0x154) };       // may be clicked; shown; its hint
#define ENABLE(b, on)  (((void (THISCALL*)(u8*, int))AT(AT(b, 0, u8*), 0x14, u32))((b), (on)))
#define HINT(b, s, tr) (((void (THISCALL*)(u8*, const void*, int))0x004FF750)((b) + BT_HINT, (s), (tr)))         // a std::string; tr: look it up in the game's texts
#define MAX_SEEN     48
static OvSurface u_pic; static int u_scale, u_failed, u_sw, u_sh, u_digit[11], u_near = -1; static HFONT u_font; static Art u_ranks;
static u8 *u_tower, *u_cross; static u32 u_last; static int u_want = -1; static DWORD u_asked;
static struct { int at[2], rank[5]; } u_seen[MAX_SEEN]; static int u_seenCount, u_seenMen; static DWORD u_looked; static int u_seeOwn;               // SeeOwn: only for testing

static u8* uWorld(u8** pl) {
    u8* game = GAME(); u8* w = game ? AT(game, GAME_WORLD, u8*) : NULL; u8* pm = game ? AT(game, GAME_PLAYERS, u8*) : NULL;
    if (!w || !pm || !NET() || !HAS_LOCAL(pm)) return NULL;
    *pl = LOCAL_PLAYER(pm); return w;
}
static u8* uSelected(u8* w, const u8* pl) {             // the player's own finished tower that is chosen now
    u8* v = AT(GAME(), GAME_VIEW, u8*); if (!v || AT(v, 4, int) != 1) return NULL;
    UniqueId id = { 0, 0, AT(v, 0x38, u32), AT(v, 0x3C, u32) }; if (id.lo == 0xFFFFFFFF) return NULL;
    u8* b = FIND_BUILDING(w, &id); return b && AT(b, B_PLAYER, u8*) == pl && isTower(b) && isBuilt(b) ? b : NULL;
}
static const int* uPlace(void) {                        // the field the open build menu belongs to
    u8* gui = GUI(); u8* screen = gui ? AT(gui, GUI_SCREEN, u8*) : NULL; if (!screen || !AT(gui, 0x14 + 4 * BUILD_MENU, u8*) || !WINDOW_OPEN(gui, BUILD_MENU)) return NULL;
    const int* p = &AT(screen, SCREEN_FLAG, int); return p[0] < 1 || p[1] < 1 || p[0] >= MAP_W - 1 || p[1] >= MAP_H - 1 ? NULL : p;
}
static int uExplored(const u8* pl, const int* p) { u8* m = AT(AT(GAME(), 0x34, u8*), 0x28, u8*); const u8* e = m ? AT(m, 0x14 + AT(pl, PLAYER_INDEX, int) * 16, const u8*) : NULL; return !e || e[p[1] * MAP_W + p[0]]; }
static int uScreen(const int* pos, float* out) {
    float at[3]; u8* cam = CAMERA(); int q[2] = { pos[0] < 0 ? 0 : pos[0] >= MAP_W ? MAP_W - 1 : pos[0], pos[1] < 0 ? 0 : pos[1] >= MAP_H ? MAP_H - 1 : pos[1] }; if (!cam) return 0;
    FIELD_TO_WORLD(q, at); PROJECT(cam, out, at); return out[2] > 0.0f && out[2] < 1.0f && out[0] > -4000 && out[0] < 8000 && out[1] > -4000 && out[1] < 8000;
}

// ---- pictures: 0,0 the five ranks; 0,50 the digits; 400,0 a soft line; 420,0 plain white; 270,64 the two badges ----
#define US(v) ((v) * u_scale / 100)
#define BADGE US(36)
#define BADGE_X(k) (270 + (k) * 64)
static float uSoft(float d) { d += 0.5f; return d < 0 ? 0 : d > 1 ? 1 : d; }                        // how much of a dot lies inside an edge d dots away
static DWORD uOver(DWORD under, DWORD c, float a) {     // colour c over a dot that may still be empty
    float ua = (under >> 24) / 255.0f, oa = a + ua * (1 - a); DWORD r = (DWORD)(oa * 255 + 0.5f) << 24; if (oa <= 0) return 0;
    for (int i = 0; i < 24; i += 8) { float v = ((c >> i & 255) * a + (under >> i & 255) * ua * (1 - a)) / oa; r |= (DWORD)(v + 0.5f) << i; } return r;
}
static float uRoot(float v) { float r = v > 1 ? v : 1; for (int i = 0; i < 12; i++) r = (r + v / r) / 2; return r; }
static void uBadge(int k) {                             // a small round shield: dark blue, a golden rim, the sign of the order inside
    int n = BADGE; float c = n / 2.0f, R = c - 0.5f, rim = n * 0.085f;
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
        float dx = x + 0.5f - c, dy = y + 0.5f - c, d = uRoot(dx * dx + dy * dy), t = (float)y / n; DWORD q = 0;
        DWORD gold = (DWORD)(255 - 85 * t) << 16 | (DWORD)(212 - 98 * t) << 8 | (DWORD)(112 - 72 * t), blue = (DWORD)(34 - 18 * t) << 16 | (DWORD)(66 - 36 * t) << 8 | (DWORD)(104 - 48 * t);
        q = uOver(q, 0x120C06, uSoft(R - d)); q = uOver(q, gold, uSoft(R - 1.2f - d)); q = uOver(q, 0x120C06, uSoft(R - 1.2f - rim - d)); q = uOver(q, blue, uSoft(R - 2.2f - rim - d));
        if (k == GUIDANCE) { float ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, r = n * 0.19f, h = n * 0.035f, e = d > r ? d - r : r - d, lo = ax < ay ? ax : ay, hi = ax < ay ? ay : ax, arm = uSoft(h - lo) * uSoft(hi - n * 0.12f) * uSoft(n * 0.31f - hi), ring = uSoft(h - e), dot = uSoft(n * 0.05f - d), a = arm > ring ? arm : ring; q = uOver(q, 0xFFC24A, a > dot ? a : dot); }
        else { float ax = dx < 0 ? -dx : dx, a = 0; for (int i = 0; i < 2; i++) { float e = (dy - ax * 0.7f + n * (i ? -0.02f : 0.19f)) * 0.82f, v = uSoft(n * 0.055f - (e < 0 ? -e : e)) * uSoft(n * 0.25f - ax); if (v > a) a = v; } q = uOver(q, 0xA4F48C, a); }      // two chevrons: a rank more
        u_pic.px[(64 + y) * 512 + BADGE_X(k) + x] = q;
    }
}
static int uPictures(IDirect3DDevice9* dev, int sh) {
    if (u_pic.px && u_pic.dev == dev) return 1;
    if (!u_scale) u_scale = sh >= 2000 ? 175 : sh >= 1400 ? 135 : 100;
    if (!u_pic.px) {
        if (!ovInit(&u_pic, 512, 128)) return 0;
        memset(u_pic.px, 0, 512 * 128 * 4); u_font = ovFontNamed(US(17), 1, pn.face); artLoad(g_host, &u_ranks, "uielements4.dds");
        for (int r = 0; r < 5; r++) { int d = US(26); if (u_ranks.px) artPut(&u_pic, artSprite(&u_ranks, 194 + 48 * r, 97, 42, 40, d, d), d, d, r * US(28), 0, 255, 1); else for (int i = 0; i <= r; i++) for (int y = 0; y < 3; y++) for (int x = 0; x < d; x++) u_pic.px[(i * 5 + y) * 512 + r * US(28) + x] = 0xFFFFC040; }
        int x = 0; SIZE z; SelectObject(u_pic.dc, u_font);
        for (int i = 0; i < 10; i++) { WCHAR t[2] = { (WCHAR)('0' + i), 0 }; GetTextExtentPoint32W(u_pic.dc, t, 1, &z); u_digit[i] = x; ovText(u_pic.dc, u_font, x, 50, z.cx + 2, US(26), RGB(255, 255, 255), DT_LEFT, t); x += z.cx + 2; } u_digit[10] = x;
        GdiFlush(); for (int j = 50; j < 50 + US(26); j++) for (int i = 0; i < x; i++) { DWORD* q = &u_pic.px[j * 512 + i]; *q = (*q & 255) << 24 | 0xFFFFFF; }
        for (int y = 0; y < 32; y++) for (int i = 400; i < 408; i++) { float d = (y < 16 ? 15.5f - y : y - 15.5f) / 15.5f, t = 1 - d * d; u_pic.px[y * 512 + i] = (DWORD)(255 * t * t) << 24 | 0xFFFFFF; }
        for (int y = 0; y < 32; y++) for (int i = 420; i < 440; i++) u_pic.px[y * 512 + i] = 0xFFFFFFFF;
        uBadge(DEFENCE); uBadge(GUIDANCE);
    }
    return ovUpload(&u_pic, dev, 128);
}
static void uRing(IDirect3DDevice9* dev, const int* at, int R, DWORD line, DWORD light) {        // the border of a range with a faint light inside
    static BandPoint e[6 * APART]; static OvVertex v[6 * APART + 2]; int n = 0, p[2] = { at[0], at[1] }, next[2] = { at[0] + 1, at[1] }; float mid[3], q[3], wide = 0, u = 404.0f / 512, w = 16.0f / 128, uw = 430.0f / 512;
    if (!uScreen(at, mid)) return;
    if (uScreen(next, q)) { wide = q[0] - mid[0]; if (wide < 0) wide = -wide; } if (wide < 14) wide = 14; if (wide > 120) wide = 120;
    for (int i = 0; i < R; i++) STEP(p, 4);
    for (int d = 0; d < 6; d++) for (int i = 0; i < R; i++) { if (uScreen(p, q)) { BandPoint a = { q[0], q[1], wide * 0.13f + 1.5f, line }; e[n++] = a; } STEP(p, d); }
    IDirect3DDevice9_SetTexture(dev, 0, (IDirect3DBaseTexture9*)u_pic.tex[u_pic.cur]);
    if (n == 6 * R) {
        for (int turn = 0; turn < 2; turn++) { float x0 = e[0].x, y0 = e[0].y, px = e[n - 1].x, py = e[n - 1].y; for (int i = 0; i < n; i++) { float cx = e[i].x, cy = e[i].y, nx = i < n - 1 ? e[i + 1].x : x0, ny = i < n - 1 ? e[i + 1].y : y0; e[i].x = (px + 2 * cx + nx) / 4; e[i].y = (py + 2 * cy + ny) / 4; px = cx; py = cy; } }
        OvVertex c = { mid[0], mid[1], 0, 1, (light & 0xFFFFFF) | (light >> 26) << 24, uw, w }; v[0] = c;
        for (int i = 0; i <= n; i++) { OvVertex t = { e[i % n].x, e[i % n].y, 0, 1, light, uw, w }; v[i + 1] = t; }
        IDirect3DDevice9_DrawPrimitiveUP(dev, D3DPT_TRIANGLEFAN, n, v, sizeof(OvVertex));
    }
    if (n > 2 && (n == 6 * R || R < APART)) band(dev, e, n, n == 6 * R, u, 0.5f / 128, 31.5f / 128);
}
static void uRange(IDirect3DDevice9* dev, const u8* b) { if (T_ORDER(b) == SCOUTING) uRing(dev, &AT(b, B_POS, int), reach(b), 0x9078D2FF, 0x1A50B4FF); else uRing(dev, &AT(b, B_POS, int), reach(b), 0x90FF6A50, 0x26FF4030); }

// The next tower may stand on this line or beyond it. Only a line; it breaks off where the map is out of sight.
static void uFar(IDirect3DDevice9* dev, const int* at) {
    static BandPoint e[6 * APART + 1]; int n = 0, p[2] = { at[0], at[1] }, next[2] = { at[0] + 1, at[1] }; float mid[3], q[3], wide = 0;
    if (uScreen(at, mid) && uScreen(next, q)) { wide = q[0] - mid[0]; if (wide < 0) wide = -wide; } if (wide < 14) wide = 14; if (wide > 120) wide = 120;
    IDirect3DDevice9_SetTexture(dev, 0, (IDirect3DBaseTexture9*)u_pic.tex[u_pic.cur]);
    for (int i = 0; i < APART; i++) STEP(p, 4);
    for (int i = 0; i <= 6 * APART; i++) {
        if (uScreen(p, q)) { BandPoint a = { q[0], q[1], wide * 0.11f + 1.5f, 0xA078D2FF }; e[n++] = a; } else { if (n > 1) band(dev, e, n, 0, 404.0f / 512, 0.5f / 128, 31.5f / 128); n = 0; }
        if (i < 6 * APART) STEP(p, i / APART);
    }
    if (n > 1) band(dev, e, n - (n == 6 * APART + 1), n == 6 * APART + 1, 404.0f / 512, 0.5f / 128, 31.5f / 128);
}

// ---- the buildings a tower has an effect on ----
#define MAX_MARKS 64
static struct { int at[2], home; } u_mark[MAX_MARKS]; static int u_marks, u_marksOf, u_shared;      // buildings, order of the tower, older towers that take a part of its range
static int uFort(const u8* b) { const u8* t = AT(b, B_TYPE, u8*); return t && (AT(t, TYPE_SOLDIER_LIMIT, int) > 0 || AT(t, TYPE_ID, u32) == T_HEADQUARTERS); }
static void uMarks(u8* w, u8* pl, u8* s) {              // also for a tower that does not work yet: what it is going to help. Our forts or our catapults; a scout has labels instead
    u_marks = u_shared = 0; u_marksOf = T_ORDER(s); if (inShadow(w, s)) return;
    EACH(b, w) {
        if (*b == s || !isBuilt(*b)) continue;
        const int* at = &AT(*b, B_POS, int); int own = AT(*b, B_PLAYER, u8*) == pl, take = 0;
        if (before(w, *b, s) && DISTANCE(at, &AT(s, B_POS, int)) <= reach(*b) + reach(s)) u_shared++;
        if (u_marksOf == DEFENCE) take = own && uFort(*b) && !isTower(*b) && ownLand(pl, at);
        else if (u_marksOf == GUIDANCE) take = own && AT(AT(*b, B_TYPE, u8*), TYPE_ID, u32) == T_CATAPULT;
        if (take && u_marks < MAX_MARKS && holds(w, s, at)) { u_mark[u_marks].home = AT(AT(*b, B_TYPE, u8*), TYPE_ID, u32) == T_HEADQUARTERS; u_mark[u_marks].at[0] = at[0]; u_mark[u_marks++].at[1] = at[1]; }
    }
}
static void uMarkDraw(IDirect3DDevice9* dev, int bright) {      // a small badge above the roof; a scout has its own labels there
    if (u_marksOf == SCOUTING) return;
    for (int m = 0; m < u_marks; m++) {
        int next[2] = { u_mark[m].at[0] + 1, u_mark[m].at[1] }; float mid[3], q[3], wide, k; if (!uScreen(u_mark[m].at, mid) || !uScreen(next, q)) continue;
        wide = q[0] - mid[0]; if (wide < 0) wide = -wide; if (wide < 8) continue; if (wide > 250) wide = 250;
        k = wide / 100; if (k > 1) k = 1; if (k < 0.75f) k = 0.75f; k *= BADGE;
        ovQuad(dev, &u_pic, (float)(int)(mid[0] - k / 2), (float)(int)(mid[1] - wide * (u_mark[m].home ? 2.1f : 0.8f) - k), k, k, BADGE_X(u_marksOf), 64, BADGE, BADGE, bright ? 0xFFFFFFFF : 0x90FFFFFF);
    }
}

// Thin dashed lines from a working tower to what it strengthens. They start and end a little away from both buildings.
#define DASHES 1600
static void uLines(IDirect3DDevice9* dev, const u8* s, int sw, int sh) {
    static OvVertex v[DASHES * 6]; int n = 0; float a[3], b[3], on = (float)US(9), step = (float)US(17), half = u_scale * 0.024f + 0.6f; DWORD c = u_marksOf == GUIDANCE ? 0xD0FFDA8C : 0xD0C4FFB0;
    if (u_marksOf == SCOUTING || !uScreen(&AT(s, B_POS, int), a)) return;
    for (int m = 0; m < u_marks; m++) {
        if (!uScreen(u_mark[m].at, b)) continue;
        float dx = b[0] - a[0], dy = b[1] - a[1], len = uRoot(dx * dx + dy * dy), end = len - US(24); if (len < US(70)) continue; dx /= len; dy /= len;
        for (float d = (float)US(24); d + on <= end && n < DASHES; d += step) {
            float x = a[0] + dx * d, y = a[1] + dy * d, X = x + dx * on, Y = y + dy * on; if ((x < 0 && X < 0) || (y < 0 && Y < 0) || (x > sw && X > sw) || (y > sh && Y > sh)) continue;
            float px = -dy * half, py = dx * half, u = 404.0f / 512, t = 0.5f / 128, w = 31.5f / 128; OvVertex q[4] = { { x + px, y + py, 0, 1, c, u, t }, { X + px, Y + py, 0, 1, c, u, t }, { x - px, y - py, 0, 1, c, u, w }, { X - px, Y - py, 0, 1, c, u, w } };
            OvVertex* o = v + 6 * n++; o[0] = q[0]; o[1] = q[1]; o[2] = q[2]; o[3] = q[2]; o[4] = q[1]; o[5] = q[3];
        }
    }
    if (!n) return;
    IDirect3DDevice9_SetTexture(dev, 0, (IDirect3DBaseTexture9*)u_pic.tex[u_pic.cur]); IDirect3DDevice9_DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, 2 * n, v, sizeof(OvVertex));
}

// ---- scouting ----
static void uLook(u8* w, u8* pl) {
    const u32* good = &AT(((u8* (*)(void))0x00435C70)(), 0xAC, u32); u_seenCount = u_seenMen = 0;
    EACH(b, w) {
        u8* t = AT(*b, B_TYPE, u8*); int home = t && AT(t, TYPE_ID, u32) == T_HEADQUARTERS; if (!t || u_seenCount == MAX_SEEN || (AT(t, TYPE_SOLDIER_LIMIT, int) <= 0 && !home) || !isBuilt(*b) || !(IS_ENEMY(AT(*b, B_PLAYER, u8*), pl) || u_seeOwn)) continue;
        const int* at = &AT(*b, B_POS, int); if (!helper(pl, at, SCOUTING) || !uExplored(pl, at)) continue;
        u_seen[u_seenCount].at[0] = at[0]; u_seen[u_seenCount].at[1] = at[1];
        for (int r = 0; r < 5; r++) { int n = RANK_COUNT(*b, r); if (home) n += STOCK_OF_DEPOT(*b, &good[r]); u_seen[u_seenCount].rank[r] = n; u_seenMen += n; }
        u_seenCount++;
    }
}
static void uNumber(IDirect3DDevice9* dev, int n, float* x, float y, DWORD c) {
    char t[12]; wsprintfA(t, "%d", n); for (int i = 0; t[i]; i++) { int k = t[i] - '0', wd = u_digit[k + 1] - u_digit[k]; if (dev) { ovQuad(dev, &u_pic, *x + 1, y + 1, (float)wd, (float)US(26), u_digit[k], 50, wd, US(26), 0xFF04080E); ovQuad(dev, &u_pic, *x, y, (float)wd, (float)US(26), u_digit[k], 50, wd, US(26), c); } *x += wd - 1; }
}
static void uLabels(IDirect3DDevice9* dev, int sw, int sh) {
    for (int i = 0; i < u_seenCount; i++) {
        float p[3], wd = 0; int men = 0; if (!uScreen(u_seen[i].at, p) || p[0] < -200 || p[1] < -50 || p[0] > sw + 200 || p[1] > sh + 200) continue;
        for (int r = 0; r < 5; r++) if (u_seen[i].rank[r]) { wd += US(26) + US(9); uNumber(NULL, u_seen[i].rank[r], &wd, 0, 0); men++; }
        if (!men) uNumber(NULL, 0, &wd, 0, 0); else wd -= US(6);
        float h = (float)US(30), x = (float)(int)(p[0] - wd / 2), y = (float)(int)(p[1] - US(96) - h), m = (float)US(7);
        ovQuad(dev, &u_pic, x - m - 1, y - 1, wd + 2 * m + 2, h + 2, 424, 4, 8, 8, 0xFFC4924A); ovQuad(dev, &u_pic, x - m, y, wd + 2 * m, h, 424, 4, 8, 8, 0xF0132941);
        if (!men) uNumber(dev, 0, &x, y + US(2), 0xFFA4B8CC);
        for (int r = 4; r >= 0; r--) if (u_seen[i].rank[r]) { ovQuad(dev, &u_pic, x, y + US(2), (float)US(26), (float)US(26), r * US(28), 0, US(26), US(26), 0xFFFFFFFF); x += US(26) + US(2); uNumber(dev, u_seen[i].rank[r], &x, y + US(2), 0xFFFFE2A4); x += US(7); }
    }
}
static void __cdecl uUnder(IDirect3DDevice9* dev, int sw, int sh) {     // on the map, under all windows
    u8 *pl, *w = u_failed ? NULL : uWorld(&pl); OvState st; if (!w) { u_seenCount = 0; return; }
    u8* s = uSelected(w, pl); const int* at = uPlace(); DWORD now = GetTickCount(); static u8* seenOf; if (now - u_looked > 400 || s != seenOf) { u_looked = now; seenOf = s; uLook(w, pl); if (s) uMarks(w, pl, s); else u_marks = u_shared = 0; }
    if (!s && !at && !u_seenCount) return;
    if (!uPictures(dev, sh)) { u_failed = 1; return; }
    if (!ovBegin(dev, &st)) return;
    if (s) {
        if (u_shared) EACH(b, w) if (before(w, *b, s) && DISTANCE(&AT(*b, B_POS, int), &AT(s, B_POS, int)) <= reach(*b) + reach(s)) uRing(dev, &AT(*b, B_POS, int), reach(*b), 0x90D8D8D8, 0x30A0A0A0);
        uRange(dev, s); uFar(dev, &AT(s, B_POS, int)); if (works(w, s)) uLines(dev, s, sw, sh); uMarkDraw(dev, works(w, s));
    }
    if (at) EACH(b, w) if (*b != s && AT(*b, B_PLAYER, u8*) == pl && isTower(*b) && DISTANCE(at, &AT(*b, B_POS, int)) < 2 * APART) { uFar(dev, &AT(*b, B_POS, int)); if (DISTANCE(at, &AT(*b, B_POS, int)) < APART + reach(*b)) uRange(dev, *b); }
    if (u_seenCount) uLabels(dev, sw, sh);
    ovEnd(dev, &st);
}

// ---- the build menu ----
static void uHint(u8* b, const WCHAR* t) {              // our own text in the hint of a button, in the letters of the game's language
    struct { u32 a; union { char s[16]; const char* p; } u; u32 len, room; } s; char c[200]; memset(&s, 0, sizeof(s)); c[0] = 0;
    s.len = (u32)WideCharToMultiByte(langNow() ? 1250 : 1252, 0, t, -1, c, sizeof(c), NULL, NULL) - 1; if (s.len > 198) return;
    if (s.len > 15) { s.u.p = c; s.room = 199; } else { lstrcpyA(s.u.s, c); s.room = 15; }
    HINT(b, &s, 0);
}
static void uMenu(u8* w, const u8* pl) {
    static u8* shut; const int* at = uPlace(); int d = 999; u_cross = NULL; if (!at) { shut = NULL; u_near = -1; return; }
    u8 *menu = AT(GUI(), 0x14 + 4 * BUILD_MENU, u8*), *b = NULL; for (int i = 0; i < BUTTONS && !b; i++) if (AT(BUTTON(menu, i), 0x30, u32) == T_TOWER && AT(BUTTON(menu, i), BT_SHOWN, u8)) b = BUTTON(menu, i);
    int close = closest(w, pl, at, NULL, 0, &d) && d < APART; u_near = close ? d : -1; if (!b) { shut = NULL; return; }
    if (close) {
        if (AT(b, BT_ON, u8)) {
            WCHAR t[120]; wsprintfW(t, TR(L"Too close to another lookout tower: %d fields, %d are needed", L"Za blisko innej wieży: %d pól, potrzeba %d"), d, APART); if (langNow()) wsprintfW(t, L"Za blisko innej wieży: %d %s, potrzeba %d", d, plCount(d, L"pole", L"pola", L"pól"), APART);
            ENABLE(b, 0); uHint(b, t); shut = b; { const u8* q = b + BT_HINT + 0x0C; note("build menu: tower shut, %d fields, hint of %d: %s", d, AT(q, 0x14, int), (int)(AT(q, 0x18, u32) > 15 ? AT(q, 4, const char*) : (const char*)q + 4)); }
        }
        if (shut == b) u_cross = b;
    } else if (shut == b && !AT(b, BT_ON, u8)) { static const u32 id = T_TOWER; u8* type = TYPE_BY_ID(&id); ENABLE(b, 1); if (type) HINT(b, type + TYPE_NAME, 1); shut = NULL; }
}
static void uCross(IDirect3DDevice9* dev, int sw, int sh) {     // a red cross over the icon, not while the mouse is there to read the hint
    u8* b = u_cross; if (!b || !uPlace() || !AT(b, BT_SHOWN, u8) || AT(b, 0x30, u32) != T_TOWER) return;
    float w = AT(b, 0x1C, float) * sw, h = AT(b, 0x20, float) * sh, x = AT(b, 0x0C, float) * sw, y = AT(b, 0x10, float) * sh, m = w * 0.16f; OvState st; POINT c; RECT rc; HWND f = pnWindow();
    if (w < 20 || h < 20 || w > 200 || h > 200) return;
    w *= 0.875f; h *= 0.875f;                           // the picture itself
    if (f && GetCursorPos(&c) && ScreenToClient(f, &c) && GetClientRect(f, &rc) && rc.right > 0 && rc.bottom > 0) { float mx = (float)c.x * sw / rc.right, my = (float)c.y * sh / rc.bottom; if (mx >= x && my >= y && mx < x + w && my < y + h) return; }
    if (!uPictures(dev, sh) || !ovBegin(dev, &st)) return;
    IDirect3DDevice9_SetTexture(dev, 0, (IDirect3DBaseTexture9*)u_pic.tex[u_pic.cur]);
    for (int k = 0; k < 4; k++) { DWORD col = k < 2 ? 0xC0200808 : 0xFFE03020; float half = w * (k < 2 ? 0.10f : 0.07f); BandPoint a[2] = { { x + m, k & 1 ? y + h - m : y + m, half, col }, { x + w - m, k & 1 ? y + m : y + h - m, half, col } }; band(dev, a, 2, 0, 404.0f / 512, 0.5f / 128, 31.5f / 128); }
    ovEnd(dev, &st);
}

// ---- the switch ----
#define A_ORDER 10
static int uOrder(void) { return u_want >= 0 ? u_want : T_ORDER(u_tower); }
static int uLeft(void) { int s = (int)(T_READY(u_tower) - NOW() + 0.999f); return s < 0 ? 0 : s; }
static u32 uHash(void) {
    if (!u_tower) return 1;
    u8* w = AT(GAME(), GAME_WORLD, u8*); return (u32)(uOrder() | uLeft() << 2 | AT(u_tower, B_MANNED, u8) << 12 | inShadow(w, u_tower) << 13 | T_HITS(u_tower) << 14 | u_seenCount << 16 | u_seenMen << 22) * 16777619u ^ (u32)(u_marks << 8 | u_shared << 16 | u_marksOf << 24);
}
// The game's window of the tower gets longer: its frame is drawn without the lowest rows, and our part with the border goes there.
#define CUT 200                                         // of the 224 rows of the frame's picture (uiMediumDialog.dds) that the game still draws
#define FRAME_ROWS(w) (&AT((w), O(0x214, 0x1E4), float))          // [0] rows of the picture, [3] the same as the picture's own size
static Art u_frame; static u8* u_cut; static float u_wasHigh, u_high;       // height as the game had it, height that it draws now
static void uCut(u8* win) {                             // the window that is cut now, or NULL: all as the game had it
    if (u_cut && u_cut != win) { if (FRAME_ROWS(u_cut)[0] == CUT) { FRAME_ROWS(u_cut)[0] = FRAME_ROWS(u_cut)[3] = 224; WINDOW_RECT(u_cut)[5] = u_wasHigh; } u_cut = NULL; }
    if (win && FRAME_ROWS(win)[0] == 224) { u_wasHigh = WINDOW_RECT(win)[5]; FRAME_ROWS(win)[0] = FRAME_ROWS(win)[3] = CUT; WINDOW_RECT(win)[5] = u_high = u_wasHigh * CUT / 224; u_cut = win; }
}
static void uBack(int w, int h) {
    if (artLoad(g_host, &u_frame, "uimediumdialog.dds")) artSlice(&pn.s, &u_frame, 8, 8 + 150, 480, 74, 24, 2, 24, 26, 0, 0, w, h, pn.scale, 255, 1);
    else { ovFill(pn.s.dc, 0, 0, w - P(16), h - P(8), C_BACK); GdiFlush(); for (int i = 0; i < pn.s.w * h; i++) if (pn.s.px[i]) pn.s.px[i] |= 0xFF000000; }
}
static int uPaint(void) {
    static const WCHAR* const name[ORDERS][2] = { { L"Defence", L"Obrona" }, { L"Guiding catapults", L"Naprowadzanie katapult" }, { L"Scouting", L"Zwiad" } };
    static const WCHAR* const what[ORDERS][2] = {
        { L"Your soldiers have one more life here on your own land", L"Twoi żołnierze mają tu na własnej ziemi 1 życie więcej" },
        { L"Your catapults in this range hit far more often", L"Twoje katapulty w tym zasięgu dużo częściej trafiają" },
        { L"Shows the number and ranks of nearby enemy soldiers", L"Pokazuje liczbę i stopnie żołnierzy we wrogich budynkach" } };
    static Art ranks; int pad = P(PAD), in = P(464) - 2 * pad, y = P(10); WCHAR t[160]; if (!u_tower) return 60;
    ovFill(pn.s.dc, P(5), P(2), P(454), 1, C_LINE);
    artLoad(g_host, &ranks, "uielements4.dds");
    for (int k = 0; k < ORDERS; k++, y += P(48)) {
        int on = uOrder() == k; pnRow(pad, y, in, P(46)); pnSlot(pad + P(2), y + P(2), P(42), P(42), on);
        if (k == DEFENCE) { if (ranks.px) artDraw(&pn.s, &ranks, 194 + 48 * 3, 97, 42, 40, pad + P(6), y + P(6), P(34), P(34), on ? 255 : 170); } else pnGood(k == GUIDANCE ? 2 : 7, k == GUIDANCE ? 0 : 2, pad + P(6), y + P(6), P(34), on ? 255 : 170);
        pnText(pn.bold, pad + P(54), y + P(4), in - P(58), P(20), on ? RGB(150, 235, 150) : C_TITLE, DT_LEFT, name[k][LANG]);
        if (on) pnText(pn.small, pad + P(54), y + P(4), in - P(62), P(20), RGB(150, 235, 150), DT_RIGHT, TR(L"chosen", L"wybrane"));
        pnText(pn.small, pad + P(54), y + P(23), in - P(58), P(18), on ? C_TEXT : C_DIM, DT_LEFT | DT_END_ELLIPSIS, what[k][LANG]);
        pnHit(pad, y, in, P(46), A_ORDER, k, NULL);
    }
    u8* w = AT(GAME(), GAME_WORLD, u8*); COLORREF c = C_WARN; int left = uLeft();
    if (inShadow(w, u_tower)) lstrcpyW(t, TR(L"Does not work: too close to your older lookout tower", L"Nie działa: za blisko starszej wieży obserwacyjnej"));
    else if (!AT(u_tower, B_MANNED, u8)) lstrcpyW(t, TR(L"Does not work yet: waiting for its explorer", L"Jeszcze nie działa: czeka na zwiadowcę"));
    else if (left) wsprintfW(t, TR(L"Changing the order, works in %d:%02d", L"Zmiana rozkazu, zacznie działać za %d:%02d"), left / 60, left % 60);
    else if (T_ORDER(u_tower) == SCOUTING && LANG) { c = RGB(150, 235, 150); wsprintfW(t, L"Działa. W zasięgu %d %s i %d %s", u_seenCount, plCount(u_seenCount, L"wrogi budynek", L"wrogie budynki", L"wrogich budynków"), u_seenMen, plCount(u_seenMen, L"żołnierz", L"żołnierze", L"żołnierzy")); }
    else if (T_ORDER(u_tower) == SCOUTING) { c = RGB(150, 235, 150); wsprintfW(t, L"Works. In range: enemy buildings %d, soldiers %d", u_seenCount, u_seenMen); }
    else {
        int guide = T_ORDER(u_tower) == GUIDANCE; c = RGB(150, 235, 150);
        if (!u_marks) lstrcpyW(t, guide ? TR(L"Works. None of your catapults in the red range", L"Działa. W czerwonym zasięgu nie masz katapult") : TR(L"Works. None of your military buildings in the red range", L"Działa. W czerwonym zasięgu nie masz strażnic"));
        else if (LANG) wsprintfW(t, guide ? L"Działa. Pomaga %d %s, z ikonką na mapie" : L"Działa. Wzmacnia %d %s, z ikonką na mapie", u_marks, guide ? plCount(u_marks, L"katapulcie", L"katapultom", L"katapultom") : plCount(u_marks, L"strażnicę", L"strażnice", L"strażnic"));
        else wsprintfW(t, guide ? L"Works. Helps %d of your catapults, marked on the map" : L"Works. Helps %d of your forts, marked on the map", u_marks);
    }
    pnText(pn.font, pad + P(2), y + P(2), in - P(4), P(20), c, DT_LEFT | DT_END_ELLIPSIS, t);
    lstrcpyW(t, TR(L"A new order takes 3 minutes of the game", L"Zmiana rozkazu trwa 3 minuty gry")); if (T_HITS(u_tower)) lstrcatW(t, TR(L". Damaged: the next hit brings it down", L". Uszkodzona: następne trafienie ją zburzy"));
    pnText(pn.small, pad + P(2), y + P(22), in - P(4), P(18), C_DIM, DT_LEFT | DT_END_ELLIPSIS, t);
    pnText(pn.small, pad + P(2), y + P(40), in - P(4), P(18), RGB(140, 212, 255), DT_LEFT | DT_END_ELLIPSIS, TR(L"Your next lookout tower may stand from the blue line on", L"Następną wieżę możesz postawić od niebieskiej linii"));
    if (u_shared) { pnText(pn.small, pad + P(2), y + P(58), in - P(4), P(18), RGB(214, 214, 214), DT_LEFT | DT_END_ELLIPSIS, TR(L"The part in the grey line belongs to your older tower", L"Część w szarej linii należy do Twojej starszej wieży")); y += P(18); }
    return ((y + P(60)) * 100 + pn.scale - 1) / pn.scale + 18;
}
static void uAct(int a, int arg) { if (a == A_ORDER && u_tower && uOrder() != arg) { u_want = arg; u_asked = GetTickCount(); send(AT(u_tower, B_ID_LO, u32), arg); } }
static void uFrame(void) {
    u8 *pl = NULL, *w = pnFrame(); if (w) w = uWorld(&pl); if (!w) { u_tower = u_cross = NULL; pn.open = 0; u_cut = NULL; return; }
    u8 *b = uSelected(w, pl), *gui = GUI(), *win = gui ? AT(gui, 0x14 + 4 * HOUSE_WINDOW, u8*) : NULL; if (!win || !WINDOW_OPEN(gui, HOUSE_WINDOW)) b = NULL;
    u32 id = b ? AT(b, B_ID_LO, u32) : 0; if (id != u_last) { u_want = -1; pn.last = 0; } u_last = id; u_tower = b;
    if (b && u_want >= 0 && (T_ORDER(b) == u_want || GetTickCount() - u_asked > 5000)) u_want = -1;
    uCut(b ? win : NULL); pn.open = b != NULL;
    if (b && u_sh) {                                    // all of it on the screen
        float* r = WINDOW_RECT(win); pn.scale = pn.s.px ? pn.scale : (int)(r[4] * u_sw / 480 * 100 + 0.5f); float most = 1.0f - u_high - (float)P(pn.h ? pn.h : pn.baseH) / u_sh;
        if (r[1] > most + 0.0005f && most > 0) { float at[2] = { r[0], most }; ((void (THISCALL*)(u8*, float*))0x00505980)(win + O(0x250, 0x220), at); ((void (THISCALL*)(u8*))0x004DC120)(win); }
    }
    uMenu(w, pl);
}
// The game draws its window, our part comes right after it, so other windows still cover both. Between two drawings the window's height
// is that of both parts: for the game the mouse on our part is then in the window, not on the map behind it.
static void THISCALL uWindow(u8* win) {
    float* r = WINDOW_RECT(win); if (win == u_cut) r[5] = u_high;
    ((void (THISCALL*)(u8*))0x004CFD60)(win); if (win != u_cut || !u_tower || !un_dev) return;
    r[5] = u_high + (float)P(pn.h ? pn.h : pn.baseH) / u_sh;
    pn.x = (int)(r[0] * u_sw + 0.5f); pn.y = (int)((r[1] + u_high) * u_sh + 0.5f); pnDraw(un_dev, u_sw, u_sh);
}
static void __cdecl uTop(IDirect3DDevice9* dev, int sw, int sh) { u_sw = sw; u_sh = sh; if (!u_failed) uCross(dev, sw, sh); }
static void uInit(const S2Host* host) {
    u_seeOwn = GetPrivateProfileIntW(L"Lookout", L"SeeOwn", 0, host->ini);
    pn.baseW = 480; pn.baseH = 300; pn.back = uBack; pn.paint = uPaint; pn.hash = uHash; pn.act = uAct;
    static const u32 was = 0x004CFD60; const u32 now = (u32)uWindow;                                     // how the game draws windows of this kind
    if (!host->sameBytes(0x00669B78, (const char*)&was, 4) || !host->writeCode(0x00669B78, &now, 4)) host->log("tower", "the window of the tower stays as it was");
    host->onDraw(uTop); underInit(host, uUnder); pnInit(host, "tower", L"Lookout", L"", 0, 4, 600); pn.key = 0;
}
