// The window "Goals and victory": what the person has to do to win on this map and what makes them lose.
// Written to the same lua script beside the map; in the game the goals run on the quest system of the campaign.
#include "goals_lua.h"
enum { MAXGOAL = 10, MAXWIN = 6, GOALS_ID = 0x7A12, D_LIST = 100, D_ADD, D_DEL, D_KIND, D_WHO, D_GOOD, D_NUM, D_PICK, D_SPOT, D_NAME, D_EXTRA, D_MODE, D_STORY, D_NUMTEXT, D_WHOTEXT, D_GOODTEXT, D_NAMETEXT, N_WHO = 1, N_GOOD = 2, N_NUM = 4, N_SPOT = 8, N_HOUSE = 16 };
typedef struct { int k, who, x, y, good, n, extra, house; WCHAR name[36]; } Goal;     // good, house: places in GOOD, HOUSE; x -1: no place yet
typedef struct { Goal g[MAXGOAL]; int n, any; WCHAR story[601]; } Goals;
static const struct { int k; const WCHAR* t[2]; int needs; const WCHAR* num[2]; } KIND[] = {
    { 1, { L"Destroy the headquarters of player", L"Zniszcz kwater\u0119 g\u0142\u00f3wn\u0105 gracza" }, N_WHO, { 0 } }, { 2, { L"Destroy all buildings of player", L"Zniszcz wszystkie budynki gracza" }, N_WHO, { 0 } }, { 3, { L"Defeat all enemies (their headquarters)", L"Pokonaj wszystkich wrog\u00f3w (ich kwatery)" }, 0, { 0 } },
    { 4, { L"Take the chosen place", L"Zdob\u0105d\u017a wskazane miejsce" }, N_SPOT, { 0 } }, { 5, { L"Destroy or take the chosen enemy building", L"Zniszcz lub zdob\u0105d\u017a wskazany budynek wroga" }, N_SPOT | N_HOUSE, { 0 } }, { 6, { L"Collect a good", L"Zgromad\u017a towar" }, N_GOOD | N_NUM, { L"How many", L"Ile sztuk" } },
    { 7, { L"Reach a military strength (as in the statistics)", L"Osi\u0105gnij si\u0142\u0119 wojska (jak w statystykach gry)" }, N_NUM, { L"Strength", L"Si\u0142a wojska" } }, { 8, { L"Have a stronger army than player", L"Miej wojsko silniejsze ni\u017c gracz" }, N_WHO, { 0 } }, { 9, { L"Survive for a time", L"Wytrzymaj okre\u015blony czas" }, N_NUM, { L"Minutes", L"Ile minut" } },
    { 10, { L"Reach the border of player", L"Dotrzyj granic\u0105 do gracza" }, N_WHO, { 0 } }, { 11, { L"Build ships", L"Zbuduj statki" }, N_NUM, { L"Ships", L"Ile statk\u00f3w" } },
    { 21, { L"DEFEAT when time runs out", L"PRZEGRANA, gdy minie czas" }, N_NUM, { L"Minutes", L"Ile minut" } }, { 22, { L"DEFEAT when you lose the chosen building", L"PRZEGRANA, gdy stracisz wskazany budynek" }, N_SPOT | N_HOUSE, { 0 } }, { 23, { L"DEFEAT when you lose the chosen place", L"PRZEGRANA, gdy stracisz wskazane miejsce" }, N_SPOT, { 0 } },
    { 24, { L"DEFEAT when this headquarters falls: player", L"PRZEGRANA, gdy kwatera gracza zostanie zniszczona" }, N_WHO, { 0 } },
};
static const struct { const char* lua; u32 id; const WCHAR* name[2]; } HOUSE[] = {
    { "castle", 0xf6e26cb3, { L"headquarters", L"kwatera g\u0142\u00f3wna" } }, { "woodCutter", 0x5a926fa3, { L"woodcutter", L"chata drwala" } }, { "forester", 0x3ff43d23, { L"forester", L"le\u015bnicz\u00f3wka" } }, { "stonePit", 0x043185f3, { L"quarry", L"kamienio\u0142om" } }, { "fisher", 0x3ef3bc43, { L"fishery", L"chata rybaka" } },
    { "hunter", 0x3c10e223, { L"hunter", L"chata my\u015bliwego" } }, { "spring", 0xc2c7c303, { L"well", L"studnia" } }, { "barracks", 0xa7bbc573, { L"barracks", L"koszary" } }, { "guardHouse", 0x12e67603, { L"guardhouse", L"wartownia" } }, { "tower", 0x7d00b493, { L"watchtower", L"wie\u017ca" } },
    { "ironMine", 0x18282bd3, { L"iron mine", L"kopalnia \u017celaza" } }, { "goldMine", 0x154c1dae, { L"gold mine", L"kopalnia z\u0142ota" } }, { "coalMine", 0x9b027dae, { L"coal mine", L"kopalnia w\u0119gla" } }, { "stoneMine", 0x6222a09e, { L"granite mine", L"kopalnia granitu" } }, { "sawMill", 0x918ff373, { L"sawmill", L"tartak" } },
    { "mill", 0xf7e2ed93, { L"mill", L"m\u0142yn" } }, { "bakery", 0x0af7bb13, { L"bakery", L"piekarnia" } }, { "slaughterHouse", 0x5c5e9743, { L"slaughterhouse", L"rze\u017ania" } }, { "smeltery", 0x154551b3, { L"iron smelter", L"huta" } }, { "locksmithery", 0xfaada31e, { L"metalworks", L"\u015blusarnia" } }, { "depot", 0xb3965083, { L"warehouse", L"magazyn" } },
    { "shipYard", 0x78f8184e, { L"shipyard", L"stocznia" } }, { "brewery", 0xfbca3a8e, { L"brewery", L"browar" } }, { "smithy", 0xb779ab83, { L"armory", L"ku\u017ania" } }, { "mint", 0xbc203663, { L"mint", L"mennica" } }, { "catapult", 0xa1445ef3, { L"catapult", L"katapulta" } }, { "watchTower", 0x281f0783, { L"lookout tower", L"wie\u017ca obserwacyjna" } },
    { "farm", 0x07f63873, { L"farm", L"farma" } }, { "piggery", 0xa6c72ede, { L"pig farm", L"hodowla \u015bwi\u0144" } }, { "donkeyBreeding", 0x1f0fcd1e, { L"donkey breeder", L"hodowla os\u0142\u00f3w" } }, { "fortress", 0x8c137e93, { L"fortress", L"forteca" } }, { "harbor", 0xcf526ff3, { L"harbor", L"port" } },
};
enum { KINDS = sizeof(KIND) / sizeof(KIND[0]), HOUSES = sizeof(HOUSE) / sizeof(HOUSE[0]) };
static Goals g_goals, g_e; static int g_row, g_busy, g_pick; static HWND g_hint;     // g_goals: of the map; g_e: in the open window
static const char GHEAD[] = "-- Edytor+ cele poczatek (ten blok zapisuje okno Cele; zostaw go na koncu pliku)", GTAIL[] = "-- Edytor+ cele koniec";
static int kindOf(int k) { for (int i = 0; i < KINDS; i++) if (KIND[i].k == k) return i; return 0; }

// ---- the script ------------------------------------------------------------------------------------------------------
static char* ansi(const WCHAR* w, char* o, int n) { if (!WideCharToMultiByte(1250, 0, w, -1, o, n, NULL, NULL)) o[0] = 0; return o; }
static int quote(char* o, const WCHAR* w) {                 // as a lua string
    char b[1300], *p = b; int n = 1; ansi(w, b, sizeof(b)); o[0] = '"';
    for (; *p; p++) { if (*p == '\r') continue; if (*p == '\n') { o[n++] = '\\'; o[n++] = 'n'; continue; } if (*p == '"' || *p == '\\') o[n++] = '\\'; o[n++] = *p; }
    o[n++] = '"'; o[n] = 0; return n;
}
static void readGoals(const char* map) {
    char f[MAX_PATH], q[1300]; memset(&g_goals, 0, sizeof(g_goals)); if (!map[0]) return; luaName(map, f); char* b = readAll(f); if (!b) return;
    char* s = strstr(b, GHEAD), *e = s ? strstr(s, GTAIL) : NULL; if (!e) { free(b); return; } *e = 0;
    for (; s && *s; s = strchr(s, '\n'), s = s ? s + 1 : s) {
        Goal g; int at = 0; memset(&g, 0, sizeof(g));
        if (!strncmp(s, "-- jeden", 8)) g_goals.any = 1;
        else if (sscanf(s, "-- cel %d %d %d %d %d %d %d %d |%n", &g.k, &g.who, &g.x, &g.y, &g.good, &g.n, &g.extra, &g.house, &at) == 8 && at && g_goals.n < MAXGOAL && KIND[kindOf(g.k)].k == g.k) {
            int n = 0; for (s += at; s[n] && s[n] != '\r' && s[n] != '\n' && n < 35; n++) q[n] = s[n]; q[n] = 0; MultiByteToWideChar(1250, 0, q, -1, g.name, 36); g.name[35] = 0;
            if (g.who < 0 || g.who >= MAXP) g.who = 0; if (g.good < 0 || g.good >= GOODS) g.good = 0; if (g.house < 0 || g.house >= HOUSES) g.house = 0; g_goals.g[g_goals.n++] = g;
        } else if (!strncmp(s, "-- opis |", 9)) {
            int n = 0; for (s += 9; *s && *s != '\r' && *s != '\n' && n < 1290; s++) { if (*s == '\\' && s[1] == 'n') { q[n++] = '\r'; q[n++] = '\n'; s++; } else if (*s == '\\' && s[1]) q[n++] = *++s; else q[n++] = *s; }
            q[n] = 0; MultiByteToWideChar(1250, 0, q, -1, g_goals.story, 600); g_goals.story[600] = 0;
        }
    }
    free(b);
}
static int writeGoals(const char* map) {                    // the block of goals at the end of the script, or none
    char f[MAX_PATH], q[2700]; luaName(map, f); char* old = readAll(f); if (!old) return 0; char* s = strstr(old, GHEAD), *e = s ? strstr(s, GTAIL) : NULL; DWORD w;
    if (s && !e) { free(old); return 0; } if (!s && !g_goals.n) { free(old); return 1; }
    char* o = malloc(strlen(old) + sizeof(RUN) + 40000); int n = s ? (int)(s - old) : (int)strlen(old), person = 0; memcpy(o, old, n); const char* rest = e ? e + strlen(GTAIL) : "";
    while (*rest == '\r' || *rest == '\n') rest++;
    if (g_goals.n) {
        u8* m = INFO(); int mains = 0; if (!s) n += sprintf(o + n, "\r\n"); n += sprintf(o + n, "%s\r\nep_pl = %s\r\n", GHEAD, g_pl ? "true" : "false"); if (g_goals.any) n += sprintf(o + n, "-- jeden\r\n");
        for (int i = 0; i < g_goals.n; i++) { Goal* g = g_goals.g + i; mains += g->k < 20 && !g->extra; n += sprintf(o + n, "-- cel %d %d %d %d %d %d %d %d |%s\r\n", g->k, g->who, g->x, g->y, g->good, g->n, g->extra, g->house, ansi(g->name, q, sizeof(q))); }
        quote(q, g_goals.story); q[strlen(q) - 1] = 0; n += sprintf(o + n, "-- opis |%s\r\n", q + 1);
        for (int p = 0; p < MAXP; p++) if (AT(m, P_TYPE + 4 * p, int) == 2) person = p;
        n += sprintf(o + n, "ep_czlowiek = %d\r\nep_druzyny = {}\r\n", person);
        for (int p = 0; p < MAXP; p++) if (AT(m, P_TYPE + 4 * p, int)) n += sprintf(o + n, "ep_druzyny[%d] = %d\r\n", p, AT(m, P_TEAM + 4 * p, int));
        quote(q, g_goals.story); n += sprintf(o + n, "ep_jeden = %s\r\nep_opis = %s\r\nep_cele = {\r\n", g_goals.any ? "true" : "false", q);
        if (!mains) n += sprintf(o + n, "\t{ k = 3, nazwa = \"\" },\r\n");      // only ways to lose: then the usual way to win
        for (int i = 0; i < g_goals.n; i++) {
            Goal* g = g_goals.g + i; int need = KIND[kindOf(g->k)].needs; quote(q, g->name); n += sprintf(o + n, "\t{ k = %d, s = %d, nazwa = %s", g->k, g->k < 20 && g->extra, q);
            if (need & (N_WHO | N_HOUSE)) n += sprintf(o + n, ", g = %d", g->who); if (need & N_SPOT) n += sprintf(o + n, ", x = %d, y = %d", g->x, g->y); if (need & N_NUM) n += sprintf(o + n, ", n = %d", g->n);
            if (need & N_GOOD) { quote(q, GOOD[g->good].name[g_pl]); n += sprintf(o + n, ", t = %s, tn = %s", GOOD[g->good].lua, q); } if (need & N_HOUSE) { quote(q, HOUSE[g->house].name[g_pl]); n += sprintf(o + n, ", b = %s, bn = %s", HOUSE[g->house].lua, q); }
            n += sprintf(o + n, " },\r\n");
        }
        n += sprintf(o + n, "}\r\n"); memcpy(o + n, RUN, sizeof(RUN) - 1); n += sizeof(RUN) - 1; n += sprintf(o + n, "%s\r\n", GTAIL);
    }
    memcpy(o + n, rest, strlen(rest)); n += strlen(rest);
    HANDLE h = CreateFileA(f, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); int ok = h != INVALID_HANDLE_VALUE && WriteFile(h, o, n, &w, NULL) && (int)w == n; if (h != INVALID_HANDLE_VALUE) CloseHandle(h); free(old); free(o); return ok;
}

// ---- the window --------------------------------------------------------------------------------------------------------
static void describe(const Goal* g, WCHAR* o) {             // one line of the list
    int k = kindOf(g->k), need = KIND[k].needs; lstrcpyW(o, KIND[k].t[g_pl]);
    if (need & N_WHO) wsprintfW(o + lstrlenW(o), L" %d", g->who + 1); if (need & N_GOOD) wsprintfW(o + lstrlenW(o), L": %s", GOOD[g->good].name[g_pl]); if (need & N_NUM) wsprintfW(o + lstrlenW(o), L" (%d)", g->n);
    if (need & N_HOUSE) { if (g->x >= 0) wsprintfW(o + lstrlenW(o), TR(L": %s of player %d", L": %s gracza %d"), HOUSE[g->house].name[g_pl], g->who + 1); else lstrcatW(o, TR(L" (not chosen yet)", L" (jeszcze nie wskazany)")); }
    else if (need & N_SPOT) { if (g->x >= 0) wsprintfW(o + lstrlenW(o), L" (%d, %d)", g->x, g->y); else lstrcatW(o, TR(L" (not chosen yet)", L" (jeszcze nie wskazane)")); }
    if (g->k < 20 && g->extra) lstrcatW(o, TR(L" - optional", L" - dodatkowy"));
}
static void on(int id, int yes) { EnableWindow(GetDlgItem(g_win, id), yes); }
static void line(int i, int fresh) {                        // writes line i again (or adds it) and keeps it chosen
    WCHAR t[200]; describe(g_e.g + i, t); HWND l = GetDlgItem(g_win, D_LIST); if (!fresh) SendMessageW(l, LB_DELETESTRING, i, 0); SendMessageW(l, LB_INSERTSTRING, i, (LPARAM)t);
}
static void fields(void) {                                  // from the chosen goal to the controls
    int has = g_row >= 0 && g_row < g_e.n; Goal* g = g_e.g + (has ? g_row : 0); int k = has ? kindOf(g->k) : 0, need = has ? KIND[k].needs : 0; WCHAR t[120]; g_busy = 1;
    SendDlgItemMessageW(g_win, D_LIST, LB_SETCURSEL, has ? g_row : -1, 0); setSel(D_KIND, has ? k : -1); setSel(D_WHO, need & N_WHO ? g->who : -1); setSel(D_GOOD, need & N_GOOD ? g->good : -1);
    if (need & N_NUM) SetDlgItemInt(g_win, D_NUM, g->n, FALSE); else SetDlgItemTextW(g_win, D_NUM, L""); SetDlgItemTextW(g_win, D_NUMTEXT, need & N_NUM ? KIND[k].num[g_pl] : TR(L"Amount", L"Ile")); SetDlgItemTextW(g_win, D_NAME, has && g->k < 20 ? g->name : L"");
    CheckDlgButton(g_win, D_EXTRA, has && g->k < 20 && g->extra); t[0] = 0;
    if (need & N_SPOT) { if (g->x < 0) lstrcpyW(t, need & N_HOUSE ? TR(L"No building chosen yet", L"Budynek nie jest jeszcze wskazany") : TR(L"No place chosen yet", L"Miejsce nie jest jeszcze wskazane")); else if (need & N_HOUSE) wsprintfW(t, TR(L"%s of player %d, field %d, %d", L"%s gracza %d, pole %d, %d"), HOUSE[g->house].name[g_pl], g->who + 1, g->x, g->y); else wsprintfW(t, TR(L"field %d, %d", L"pole %d, %d"), g->x, g->y); }
    SetDlgItemTextW(g_win, D_SPOT, t); SetDlgItemTextW(g_win, D_PICK, need & N_HOUSE ? TR(L"Choose building...", L"Wska\u017c budynek...") : TR(L"Choose place...", L"Wska\u017c miejsce..."));
    on(D_KIND, has); on(D_WHO, need & N_WHO); on(D_GOOD, need & N_GOOD); on(D_NUM, need & N_NUM); on(D_PICK, need & N_SPOT); on(D_NAME, has && g->k < 20); on(D_EXTRA, has && g->k < 20); on(D_DEL, has); on(D_ADD, g_e.n < MAXGOAL); g_busy = 0;
}
static void changed(int id) {                               // a control was used
    if (g_busy || g_row < 0 || g_row >= g_e.n) return; Goal* g = g_e.g + g_row;
    if (id == D_KIND) { g->k = KIND[sel(D_KIND)].k; g->x = g->y = -1; g->n = g->k == 9 ? 30 : g->k == 21 ? 60 : g->k == 11 ? 1 : 20; if (g->k == 24) for (int p = 0; p < MAXP; p++) if (AT(INFO(), P_TYPE + 4 * p, int) == 2) g->who = p; }
    if (id == D_WHO) g->who = sel(D_WHO); if (id == D_GOOD) g->good = sel(D_GOOD); if (id == D_NUM) { int n = (int)GetDlgItemInt(g_win, D_NUM, NULL, FALSE); g->n = n > 9999 ? 9999 : n; } if (id == D_NAME) { GetDlgItemTextW(g_win, D_NAME, g->name, 36); return; } if (id == D_EXTRA) g->extra = IsDlgButtonChecked(g_win, D_EXTRA) != 0;
    g_busy = 1; line(g_row, 0); SendDlgItemMessageW(g_win, D_LIST, LB_SETCURSEL, g_row, 0); g_busy = 0; if (id == D_KIND) fields();
}
static void endPick(void) { g_pick = 0; if (g_hint) DestroyWindow(g_hint); g_hint = NULL; EnableWindow(g_main, FALSE); ShowWindow(g_win, SW_SHOW); SetForegroundWindow(g_win); fields(); }
static void startPick(void) {
    RECT r; GetWindowRect(g_main, &r); g_pick = 1; ShowWindow(g_win, SW_HIDE); EnableWindow(g_main, TRUE); SetForegroundWindow(g_main);
    g_hint = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", KIND[kindOf(g_e.g[g_row].k)].needs & N_HOUSE ? TR(L"Click a building on the map. Esc: cancel.", L"Kliknij budynek na mapie. Esc: anuluj.") : TR(L"Click a place on the map. Esc: cancel.", L"Kliknij miejsce na mapie. Esc: anuluj."), WS_POPUP | WS_BORDER | SS_CENTER | SS_CENTERIMAGE, (r.left + r.right) / 2 - 170, r.top + 70, 340, 30, g_main, NULL, g_me, NULL);
    SendMessageW(g_hint, WM_SETFONT, (WPARAM)g_font, 1); ShowWindow(g_hint, SW_SHOWNA);
}
static int cursorCell(int* c) {                             // the field of the map under the mouse
    u8* a = AT(0x7b52ec, 0, u8*); a = a ? AT(a, 0xCC, u8*) : NULL; if (!a) return 0; u32 d[2] = { AT(a, 0x2fe0 + 0x18, u32), AT(a, 0x2fe0 + 0x1C, u32) };
    ((void (THISCALL*)(int*, u32*))0x5bb6a0)(c, d); return c[0] >= 0 && c[1] >= 0 && c[0] < AT(0x7aafa0, 0, int) && c[1] < AT(0x7aafa4, 0, int);
}
static void picked(void) {
    int c[2]; Goal* g = g_e.g + g_row; if (!cursorCell(c)) return;
    if (!(KIND[kindOf(g->k)].needs & N_HOUSE)) { g->x = c[0]; g->y = c[1]; }
    else {
        u8* w = WORLD(), *best = NULL; int reach = 40, h = -1; if (w && AT(w, 8, u8**)) for (u8** b = AT(w, 8, u8**); b != AT(w, 0xC, u8**); b++) {      // the nearest one; its picture stands above its field
            int dx = 4 * (AT(*b, 0x20, int) - c[0]) + 2 * ((AT(*b, 0x24, int) & 1) - (c[1] & 1)), dy = 4 * (AT(*b, 0x24, int) - c[1]), d; if (dy < 0) dy = -dy / 2; d = dx * dx + dy * dy; if (d < reach) { reach = d; best = *b; }
        }
        if (best) for (int i = 0; i < HOUSES; i++) if (HOUSE[i].id == AT(AT(best, 0xC, u8*), 0, u32)) h = i;
        if (h < 0) { MessageBeep(MB_OK); return; } g->x = AT(best, 0x20, int); g->y = AT(best, 0x24, int); g->house = h; g->who = (int)(AT(best, 8, u8*) - AT(GAME(), 0x14, u8*) - 4) / 0x1F4;
    }
    line(g_row, 0); endPick();
}
static int pickKeys(MSG* m) {                               // while a place is being chosen: the click and Esc are mine
    if (m->message == WM_KEYDOWN && m->wParam == VK_ESCAPE) { endPick(); return 1; }
    if (m->message != WM_LBUTTONDOWN && m->message != WM_LBUTTONUP && m->message != WM_LBUTTONDBLCLK) return 0;      // moving over the map stays possible
    RECT r; GetClientRect(m->hwnd, &r); if (m->message == WM_LBUTTONUP && r.right > 400 && r.bottom > 300) picked(); return 1;       // only the big view of the map
}
static int acceptGoals(void) {
    WCHAR t[200]; u8* m = INFO(); int wins = 0; g_e.any = sel(D_MODE) == 1; GetDlgItemTextW(g_win, D_STORY, g_e.story, 600);
    for (int i = 0; i < g_e.n; i++) {
        Goal* g = g_e.g + i; int need = KIND[kindOf(g->k)].needs, kind = need & (N_WHO | N_HOUSE) ? AT(m, P_TYPE + 4 * g->who, int) : 1; const WCHAR* bad = NULL; wins += g->k < 20;
        if (need & N_SPOT && g->x < 0) bad = need & N_HOUSE ? TR(L"choose a building on the map.", L"wska\u017c budynek na mapie.") : TR(L"choose a place on the map.", L"wska\u017c miejsce na mapie."); else if (need & N_NUM && g->n < 1) bad = TR(L"enter a number above zero.", L"wpisz liczb\u0119 wi\u0119ksz\u0105 od zera.");
        else if (!kind) bad = TR(L"this player is not on this map.", L"takiego gracza nie ma na tej mapie."); else if (kind == 2 && g->k < 20 && need & (N_WHO | N_HOUSE)) bad = TR(L"choose an opponent, not the human player.", L"wybierz przeciwnika, a nie gracza-cz\u0142owieka."); else if (kind != 2 && g->k == 22) bad = TR(L"choose a building of the human player.", L"wska\u017c budynek gracza-cz\u0142owieka.");
        if (bad) { wsprintfW(t, TR(L"Goal %d: %s", L"Cel %d: %s"), i + 1, bad); g_row = i; fields(); tell(t); return 0; }
    }
    if (wins > MAXWIN) { tell(TR(L"The scroll in the game has room for 6 goals at most. Ways to lose do not count.", L"Na zwoju w grze mie\u015bci si\u0119 najwy\u017cej 6 cel\u00f3w. Warunki przegranej si\u0119 do nich nie licz\u0105.")); return 0; }
    g_goals = g_e; return 1;
}
static LRESULT CALLBACK goalsProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    int id = LOWORD(wp), code = HIWORD(wp);
    if (msg == WM_COMMAND) {
        if (id == D_LIST && code == LBN_SELCHANGE && !g_busy) { g_row = (int)SendDlgItemMessageW(w, D_LIST, LB_GETCURSEL, 0, 0); fields(); }
        else if (id == D_ADD && g_e.n < MAXGOAL) { Goal* g = g_e.g + g_e.n; memset(g, 0, sizeof(*g)); g->k = 1; g->x = g->y = -1; g->n = 20; g->good = 5; for (int p = MAXP - 1; p >= 0; p--) if (AT(INFO(), P_TYPE + 4 * p, int) == 1) g->who = p; g_row = g_e.n++; line(g_row, 1); fields(); SetFocus(GetDlgItem(w, D_KIND)); }
        else if (id == D_DEL && g_row >= 0 && g_row < g_e.n) { memmove(g_e.g + g_row, g_e.g + g_row + 1, (g_e.n - g_row - 1) * sizeof(Goal)); g_e.n--; SendDlgItemMessageW(w, D_LIST, LB_DELETESTRING, g_row, 0); if (g_row >= g_e.n) g_row = g_e.n - 1; fields(); }
        else if ((id == D_KIND || id == D_WHO || id == D_GOOD) && code == CBN_SELCHANGE) changed(id); else if ((id == D_NUM || id == D_NAME) && code == EN_CHANGE) changed(id); else if (id == D_EXTRA) changed(id);
        else if (id == D_PICK && g_row >= 0) startPick();
        else if (id == IDOK) { if (acceptGoals()) { ((void (__cdecl*)(void))0x42e930)(); DestroyWindow(w); } }
        else if (id == IDCANCEL) DestroyWindow(w);
        return 0;
    }
    if (msg == WM_CLOSE) { DestroyWindow(w); return 0; }
    if (msg == WM_DESTROY) { g_win = NULL; g_pick = 0; EnableWindow(g_main, TRUE); SetForegroundWindow(g_main); return 0; }
    return DefWindowProcW(w, msg, wp, lp);
}
static void openGoals(void) {
    static const WCHAR* const who[2][7] = { { L"Player 1", L"Player 2", L"Player 3", L"Player 4", L"Player 5", L"Player 6", 0 }, { L"Gracz 1", L"Gracz 2", L"Gracz 3", L"Gracz 4", L"Gracz 5", L"Gracz 6", 0 } }, *const mode[2][3] = { { L"all main goals", L"any one of the main goals", 0 }, { L"wszystkie g\u0142\u00f3wne cele", L"dowolny jeden z g\u0142\u00f3wnych cel\u00f3w", 0 } }; static const WCHAR* kinds[KINDS + 1], *goods[GOODS + 1];
    RECT r = { 0, 0, 600, 566 }, o; static int ready; if (g_win || !GAME()) return; if (!buildings()) { tell(TR(L"First give the players their headquarters (edit mode \"start positions\", key S). Custom goals work on maps with ready countries.", L"Najpierw postaw graczom ratusze (Tryb edycji > Pozycje startu). W\u0142asne cele dzia\u0142aj\u0105 na mapach z gotowymi pa\u0144stwami.")); return; }
    if (!ready) { WNDCLASSW c = { 0 }; c.lpfnWndProc = goalsProc; c.hInstance = g_me; c.hCursor = LoadCursor(NULL, IDC_ARROW); c.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); c.lpszClassName = L"EdytorPlusCele"; RegisterClassW(&c); font(); ready = 1; for (int i = 0; i < KINDS; i++) kinds[i] = KIND[i].t[g_pl]; for (int i = 0; i < GOODS && GOOD[i].group < 3; i++) goods[i] = GOOD[i].name[g_pl]; }
    g_e = g_goals; g_row = g_e.n ? 0 : -1; AdjustWindowRect(&r, WS_POPUPWINDOW | WS_CAPTION, FALSE); GetWindowRect(g_main, &o); int W = r.right - r.left, H = r.bottom - r.top;
    g_win = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT, L"EdytorPlusCele", TR(L"Goals and victory", L"Cele i zwyci\u0119stwo"), WS_POPUPWINDOW | WS_CAPTION, (o.left + o.right - W) / 2, (o.top + o.bottom - H) / 2, W, H, g_main, NULL, g_me, NULL); if (!g_win) return; g_busy = 1;
    add(L"STATIC", TR(L"Goals on this map (empty list: the usual victory from the game's menu)", L"Cele na tej mapie (pusta lista: zwyk\u0142e zwyci\u0119stwo z menu gry)"), 0, 12, 10, 460, 18, 0); SendMessageW(add(L"LISTBOX", L"", WS_BORDER | WS_VSCROLL | WS_TABSTOP | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT, 12, 30, 460, 150, D_LIST), LB_SETHORIZONTALEXTENT, 0, 0);
    add(L"BUTTON", TR(L"Add goal", L"Dodaj cel"), WS_TABSTOP, 484, 30, 104, 28, D_ADD); add(L"BUTTON", TR(L"Delete goal", L"Usu\u0144 cel"), WS_TABSTOP, 484, 64, 104, 28, D_DEL);
    add(L"BUTTON", TR(L"Selected goal", L"Zaznaczony cel"), BS_GROUPBOX, 12, 188, 576, 190, 0); add(L"STATIC", TR(L"What to do", L"Co trzeba zrobi\u0107"), 0, 24, 214, 110, 18, 0); combo(D_KIND, 140, 210, 436, kinds); SendDlgItemMessageW(g_win, D_KIND, 0x1701, KINDS, 0);
    add(L"STATIC", TR(L"Player", L"Kto"), 0, 24, 246, 110, 18, D_WHOTEXT); combo(D_WHO, 140, 242, 110, who[g_pl]); add(L"STATIC", TR(L"Good", L"Towar"), 0, 268, 246, 50, 18, D_GOODTEXT); combo(D_GOOD, 318, 242, 120, goods); add(L"STATIC", TR(L"Amount", L"Ile"), SS_RIGHT, 440, 246, 80, 18, D_NUMTEXT);
    SendMessageW(add(L"EDIT", L"", ES_NUMBER | ES_RIGHT | WS_TABSTOP, 526, 242, 50, 23, D_NUM), EM_LIMITTEXT, 4, 0); add(L"BUTTON", TR(L"Choose place...", L"Wska\u017c miejsce..."), WS_TABSTOP, 140, 274, 140, 28, D_PICK); add(L"STATIC", L"", SS_ENDELLIPSIS, 290, 280, 286, 18, D_SPOT);
    add(L"STATIC", TR(L"Custom name", L"W\u0142asna nazwa"), 0, 24, 316, 110, 18, D_NAMETEXT); SendMessageW(add(L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, 140, 312, 270, 23, D_NAME), EM_LIMITTEXT, 34, 0); add(L"STATIC", TR(L"(empty: automatic)", L"(puste: u\u0142o\u017cy si\u0119 sama)"), 0, 418, 316, 160, 18, 0);
    add(L"BUTTON", TR(L"Optional goal (not needed to win)", L"Cel dodatkowy (nie jest potrzebny do wygranej)"), BS_AUTOCHECKBOX | WS_TABSTOP, 140, 344, 380, 22, D_EXTRA);
    add(L"STATIC", TR(L"Needed to win", L"Do wygranej potrzeba"), 0, 12, 394, 130, 18, 0); combo(D_MODE, 152, 390, 250, mode[g_pl]); setSel(D_MODE, g_e.any);
    add(L"STATIC", TR(L"Mission text, shown on the scroll at the start of the game (may be empty)", L"Opis misji, pokazywany na zwoju na pocz\u0105tku gry (mo\u017ce by\u0107 pusty)"), 0, 12, 424, 500, 18, 0); SendMessageW(add(L"EDIT", g_e.story, ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL | WS_VSCROLL | WS_TABSTOP, 12, 444, 576, 74, D_STORY), EM_LIMITTEXT, 400, 0);
    add(L"BUTTON", L"OK", WS_TABSTOP | BS_DEFPUSHBUTTON, 392, 528, 94, 28, IDOK); add(L"BUTTON", TR(L"Cancel", L"Anuluj"), WS_TABSTOP, 494, 528, 94, 28, IDCANCEL);
    for (int i = 0; i < g_e.n; i++) line(i, 1); g_busy = 0; fields(); EnableWindow(g_main, FALSE); ShowWindow(g_win, SW_SHOWNA);
}
