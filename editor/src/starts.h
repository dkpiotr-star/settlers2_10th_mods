// Start points: the same click that sets a start point also puts the headquarters of that player on it.
// The number of a point is its place in the engine's list, so a point in the middle stays (free) when later players have a headquarters.
#define CASTLE 0xF6E26CB3
static u8* house(int p) {                                   // the headquarters of player p
    u8* w = WORLD(), *pl = PLAYERAT(p); if (!w || !AT(w, 8, u8**)) return NULL;
    for (u8** b = AT(w, 8, u8**); b != AT(w, 0xC, u8**); b++) if (AT(*b, 8, u8*) == pl && AT(AT(*b, 0xC, u8*), 0, u32) == CASTLE) return *b;
    return NULL;
}
static const WCHAR* g_say; static int g_ask = -1;
static void wipe(int p);
static void CALLBACK later(HWND w, UINT msg, UINT_PTR id, DWORD t) {     // a message inside a mouse click would leave the editor with a pressed button
    (void)w; (void)msg; (void)t; KillTimer(NULL, id); if (g_say) { const WCHAR* s = g_say; g_say = NULL; tell(s); }
    if (g_ask >= 0) {
        WCHAR q[200]; int p = g_ask; g_ask = -1; wsprintfW(q, TR(L"Player %d already has roads or other buildings. Delete everything this player owns?\n\nThis cannot be undone.", L"Gracz %d ma ju\u017c drogi albo inne budynki. Usun\u0105\u0107 wszystko, co do niego nale\u017cy?\n\nTego nie da si\u0119 cofn\u0105\u0107."), p + 1);
        if (MessageBoxW(g_main, q, L"Edytor+", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES) wipe(p);
    }
}
static void say(const WCHAR* t) { g_say = t; SetTimer(NULL, 0, 20, later); }
static void addStart(const int* c) { ((void (__cdecl*)(const int*))0x41a660)(c); }          // only on a field with room for a headquarters
static void dropStart(const int* c) { ((void (THISCALL*)(u8*, const int*))0x4e8840)(INFO(), c); }
static int laterCastle(int p) { while (++p < MAXP) if (house(p)) return 1; return 0; }

static int settle(int p, const int* c) {                    // the headquarters itself; a player who was not in the game joins it
    u8* m = INFO(); if (!AT(m, P_TYPE + 4 * p, int)) {
        int person = 0; for (int i = 0; i < MAXP; i++) person |= AT(m, P_TYPE + 4 * i, int) == 2;
        AT(m, P_TYPE + 4 * p, int) = person ? 1 : 2; AT(m, P_TRIBE + 4 * p, int) = p % 3; AT(m, P_TEAM + 4 * p, int) = p; AT(m, P_COLOR + 4 * p, int) = p; AT(m, P_LEVEL + 4 * p, int) = 2;
        ((void (__cdecl*)(void))0x42e930)();
    }
    if (!castleAt(p, c)) return 0;
    PostMessageW(g_main, WM_COMMAND, 32889 + p, 0); return 1;                                // roads and houses that follow are for the same player
}
#undef near
static int near(int (*s)[2], int n, const int* c) {          // the point under the mouse or right beside it (the light hexagon around it), -1: none
    static const char N[2][7][2] = { { {0,0},{-1,0},{1,0},{-1,-1},{0,-1},{-1,1},{0,1} }, { {0,0},{-1,0},{1,0},{0,-1},{1,-1},{0,1},{1,1} } };
    for (int k = 0; k < 7; k++) for (int i = 0; i < n; i++) if (s[i][0] == c[0] + N[c[1] & 1][k][0] && s[i][1] == c[1] + N[c[1] & 1][k][1]) return i;
    return -1;
}
static void __cdecl startClick(int* c) {
    int s[MAXP][2], n = starts(s), p = 0, i; if (GetKeyState(VK_SHIFT) < 0) { before(); addStart(c); after(); return; }
    if ((i = near(s, n, c)) >= 0) { c = s[i];                                            // a point that is already there
        u8* h = house(i); if (h) { if (AT(h, 0x20, int) != c[0] || AT(h, 0x24, int) != c[1]) say(TR(L"This player already has a headquarters in another place. Only one is possible.", L"Ten gracz ma ju\u017c ratusz w innym miejscu. Mo\u017ce mie\u0107 tylko jeden.")); return; }
        before(); if (!settle(i, c)) say(TR(L"A headquarters cannot stand here. The field is taken or belongs to another player.", L"Tu nie da si\u0119 postawi\u0107 ratusza. Pole jest zaj\u0119te albo nale\u017cy do innego gracza.")); after(); return;
    }
    for (p = 0; p < n && (house(p) || !laterCastle(p)); p++) {}                              // a free number goes first
    if (p == n && n >= MAXP) { say(TR(L"The map already has six start points. The game does not support more players.", L"Na mapie jest ju\u017c sze\u015b\u0107 punkt\u00f3w startowych. Wi\u0119cej graczy gra nie obs\u0142uguje.")); return; }
    if (house(p)) { say(TR(L"The next player already has a headquarters in another place. Only one is possible.", L"Nast\u0119pny gracz ma ju\u017c ratusz w innym miejscu. Mo\u017ce mie\u0107 tylko jeden.")); return; }
    before(); if (p < n) dropStart(s[p]); int was = p < n ? n - 1 : n; int now[MAXP][2]; addStart(c); int ok = starts(now) > was;
    if (!ok) MessageBeep(MB_OK);
    else {
        if (p < n) { s[p][0] = c[0]; s[p][1] = c[1]; setStarts(s, n); }
        if (!settle(p, c)) { ok = 0; say(TR(L"A headquarters cannot stand here. The field is taken or belongs to another player.", L"Tu nie da si\u0119 postawi\u0107 ratusza. Pole jest zaj\u0119te albo nale\u017cy do innego gracza.")); }
    }
    if (!ok) setStarts(g_before.start, g_before.starts);
    after();
}
static int g_drop[2];
static void __cdecl startRight(int* c) { g_drop[0] = c[0]; g_drop[1] = c[1]; g_wait = 2; }   // done when the button comes up in the same place
static void unpoint(int p, const int* c) { int s[MAXP][2]; if (p == starts(s) - 1) dropStart(c); }
static void removeStart(void) {
    int s[MAXP][2], n = starts(s), p = near(s, n, g_drop);
    if (p < 0) return; u8* h = house(p), *t = STREETS();
    if (!h) {
        if (laterCastle(p)) { say(TR(L"Later players already have headquarters, and deleting this point would change their numbers.\n\nLeft-click another place and this player moves there.", L"Dalsi gracze maj\u0105 ju\u017c ratusze, a po usuni\u0119ciu tego punktu zmieni\u0142yby si\u0119 ich numery.\n\nKliknij lewym w innym miejscu, a ten gracz si\u0119 tam przeniesie.")); return; }
        before(); dropStart(s[p]); after(); return;
    }
    if (owned(p) > 1 || AT(t, 0x0C + 16 * p, u32) != AT(t, 0x10 + 16 * p, u32)) { g_ask = p; SetTimer(NULL, 0, 20, later); return; }
    before(); Lost* l = &g_lost; l->player = p + 1; l->x = AT(h, 0x20, int); l->y = AT(h, 0x24, int); l->id[0] = AT(h, 0x18, u32); l->id[1] = AT(h, 0x1C, u32); l->flag[0] = AT(h, 0x2E0, u32); l->flag[1] = AT(h, 0x2E4, u32);
    u32 flag[2] = { l->flag[0], l->flag[1] }, id[2] = { l->id[0], l->id[1] }; removeThing(2, id); removeThing(1, flag); unpoint(p, s[p]); after();
}
static void wipe(int p) {
    int s[MAXP][2], n = starts(s); u8* t = STREETS(), *w = WORLD(), *pl = PLAYERAT(p); u32 id[2]; u8** a; int guard = MAXTHINGS;
    while (guard-- && (a = AT(t, 0x0C + 16 * p, u8**)) != AT(t, 0x10 + 16 * p, u8**)) { id[0] = AT(*a, 0x18, u32); id[1] = AT(*a, 0x1C, u32); removeThing(0, id); }
    for (int more = 1; more && guard-- > 0;) { more = 0; for (u8** b = AT(w, 8, u8**); b != AT(w, 0xC, u8**); b++) if (AT(*b, 8, u8*) == pl) { id[0] = AT(*b, 0x18, u32); id[1] = AT(*b, 0x1C, u32); removeThing(2, id); more = 1; break; } }
    while (guard-- > 0 && (a = AT(t, 0x8C + 16 * p, u8**)) != AT(t, 0x90 + 16 * p, u8**)) { id[0] = AT(*a, 0x38, u32); id[1] = AT(*a, 0x3C, u32); removeThing(1, id); }
    if (p < n) unpoint(p, s[p]);
    forget(); if (g_view) InvalidateRect(g_view, NULL, FALSE);
}
static void matchStarts(void) {                             // older maps: the headquarters stood away from the start point
    int s[MAXP][2], n = starts(s), k = 0; for (int p = 0; p < MAXP; p++) { u8* h = house(p); if (!h || p > n) continue; if (p == n) n++; s[p][0] = AT(h, 0x20, int); s[p][1] = AT(h, 0x24, int); k = 1; }
    if (k) setStarts(s, n);
}
static void THISCALL listAdd(u8* list, u8* e) {             // "Castle" and the building site stay out of the list of objects
    u32 id = AT(e, 0xC, u32); if (id != CASTLE && id != 0x4A2CE4DE) ((void (THISCALL*)(u8*, u8*))0x43e7e0)(list, e);
}
