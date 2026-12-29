// The window "Players, soldiers and goods": who plays each country and what its headquarters holds when the game starts.
// The numbers go to a lua script beside the map (land.s2m -> land.lua), which add-on campaign maps run at the start.
#include <stdio.h>
#include <stdlib.h>
enum { MAXP = 6, MENU_ID = 0x7A10 };
typedef struct { const char* lua; u32 id; const WCHAR* name[2]; short start; char group; } Good;   // start: what the game gives in a free game
static const Good GOOD[] = {
    { "good_soldier0", 0x15e86843, { L"Private", L"Szeregowiec" }, 26, 0 }, { "good_soldier1", 0xba0e7f83, { L"Corporal", L"Kapral" }, 0, 0 }, { "good_soldier2", 0x466c6c23, { L"Sergeant", L"Sier\u017cant" }, 0, 0 },
    { "good_soldier3", 0x906014f3, { L"Officer", L"Oficer" }, 0, 0 }, { "good_soldier4", 0x559ddea3, { L"General", L"Genera\u0142" }, 0, 0 },
    { "wood", 0xcd6ec133, { L"Wood", L"Pnie" }, 12, 1 }, { "plank", 0xc5c945a3, { L"Boards", L"Deski" }, 22, 1 }, { "stone", 0x55e952d3, { L"Stone", L"Kamie\u0144" }, 34, 1 }, { "coal", 0x7068dcd3, { L"Coal", L"W\u0119giel" }, 8, 1 },
    { "ironOre", 0xec5020be, { L"Iron ore", L"Ruda \u017celaza" }, 0, 1 }, { "iron", 0x8198bf23, { L"Iron", L"\u017belazo" }, 8, 1 }, { "gold", 0x4f41c633, { L"Gold", L"Z\u0142oto" }, 0, 1 }, { "coin", 0x499d4c63, { L"Coins", L"Monety" }, 0, 1 },
    { "sword", 0xa8483903, { L"Swords", L"Miecze" }, 0, 1 }, { "shield", 0x1eebcf03, { L"Shields", L"Tarcze" }, 0, 1 }, { "beer", 0x58647da3, { L"Beer", L"Piwo" }, 0, 1 }, { "water", 0xa9676263, { L"Water", L"Woda" }, 0, 1 },
    { "corn", 0x17626a03, { L"Grain", L"Zbo\u017ce" }, 0, 1 }, { "flour", 0xe70c72d3, { L"Flour", L"M\u0105ka" }, 0, 1 }, { "bread", 0x90ab8923, { L"Bread", L"Chleb" }, 4, 1 }, { "fish", 0x4012e5a3, { L"Fish", L"Ryby" }, 2, 1 },
    { "pig", 0xbb5d0683, { L"Pigs", L"\u015awinie" }, 0, 1 }, { "flesh", 0xad0d6c63, { L"Meat", L"Mi\u0119so" }, 3, 1 }, { "boat", 0xf63de553, { L"Boats", L"\u0141odzie" }, 6, 1 },
    { "gripper", 0x6cc2d2d3, { L"Tongs", L"Szczypce" }, 0, 2 }, { "axe", 0xe1281613, { L"Axes", L"Siekiery" }, 3, 2 }, { "saw", 0x3788ffc3, { L"Saws", L"Pi\u0142y" }, 1, 2 }, { "hammer", 0x69c15033, { L"Hammers", L"M\u0142oty" }, 8, 2 },
    { "shovel", 0x67c04e73, { L"Shovels", L"\u0141opaty" }, 2, 2 }, { "pot", 0xed76ae73, { L"Crucibles", L"Kot\u0142y" }, 2, 2 }, { "fishingRod", 0xf3f3dcc3, { L"Fishing rods", L"W\u0119dki" }, 3, 2 }, { "scythe", 0x1ceacd43, { L"Scythes", L"Kosy" }, 4, 2 },
    { "pickaxe", 0x45d899e3, { L"Pickaxes", L"Kilofy" }, 1, 2 }, { "rollingPin", 0xc2049323, { L"Rolling pins", L"Wa\u0142ki" }, 1, 2 }, { "spear", 0x79f34393, { L"Bows", L"W\u0142\u00f3cznie" }, 1, 2 }, { "hatchet", 0xf2b7453e, { L"Cleavers", L"Tasaki" }, 1, 2 },
    { "good_helper", 0x7bff15ce, { L"Helpers", L"Pomocnicy" }, 28, 3 }, { "good_constructor", 0xdd2daebe, { L"Builders", L"Budowniczy" }, 5, 3 }, { "good_bulldozer", 0x2740000e, { L"Planers", L"Kopacze" }, 3, 3 },
    { "good_woodcutter", 0x2c50533e, { L"Woodcutters", L"Drwale" }, 4, 3 }, { "good_forester", 0x6eba970e, { L"Foresters", L"Le\u015bnicy" }, 2, 3 }, { "good_stonecutter", 0x8a3aa1ee, { L"Stonemasons", L"Kamieniarze" }, 2, 3 },
    { "good_cabinetmaker", 0x2195bc53, { L"Carpenters", L"Cie\u015ble" }, 2, 3 }, { "good_fisher", 0x4ac589ce, { L"Fishers", L"Rybacy" }, 0, 3 }, { "good_hunter", 0xab43100e, { L"Hunters", L"My\u015bliwi" }, 1, 3 },
    { "good_farmer", 0x8d0ba75e, { L"Farmers", L"Rolnicy" }, 0, 3 }, { "good_miller", 0x290e6b9e, { L"Millers", L"M\u0142ynarze" }, 0, 3 }, { "good_baker", 0x862797a3, { L"Bakers", L"Piekarze" }, 0, 3 }, { "good_slaughter", 0xf0622d7e, { L"Butchers", L"Rze\u017anicy" }, 0, 3 },
    { "good_pigfarmer", 0x360b16e3, { L"Pig breeders", L"Hodowcy \u015bwi\u0144" }, 0, 3 }, { "good_brewer", 0x0eaffece, { L"Brewers", L"Piwowarzy" }, 0, 3 }, { "good_miner", 0x59b7633e, { L"Miners", L"G\u00f3rnicy" }, 5, 3 },
    { "good_smelter", 0x9c0ae313, { L"Smelters", L"Hutnicy" }, 0, 3 }, { "good_coiner", 0xfdf21163, { L"Minters", L"Mennicy" }, 0, 3 }, { "good_smith", 0x03a2b9f3, { L"Armorers", L"Kowale" }, 2, 3 }, { "good_locksmith", 0xe59a65ce, { L"Metalworkers", L"Rzemie\u015blnicy" }, 1, 3 },
    { "good_scholar", 0x3355c25e, { L"Geologists", L"Geolodzy" }, 3, 3 }, { "good_explorer", 0xa07bf6fe, { L"Scouts", L"Zwiadowcy" }, 1, 3 }, { "good_shipBuilder", 0xae71fbf3, { L"Shipwrights", L"Szkutnicy" }, 0, 3 },
    { "good_donkeyBreeder", 0x35a82813, { L"Donkey breeders", L"Hodowcy os\u0142\u00f3w" }, 0, 3 }, { "good_donkey", 0xd4157c5f, { L"Donkeys", L"Os\u0142y" }, 4, 3 },
};
enum { GOODS = sizeof(GOOD) / sizeof(GOOD[0]), C_PLAYER = 100, C_TYPE, C_TRIBE, C_TEAM, C_LEVEL, C_START, C_ZERO, C_COPY, C_GOOD = 200, P_COLOR = 0x78, P_LEVEL = 0xB8 };
typedef struct { int type, tribe, team, level, n[GOODS]; } Country;
static Country g_c[MAXP]; static int g_stock[MAXP][GOODS];   // g_c: while the window is open
static HWND g_main, g_win; static HFONT g_font; static int g_at; static WNDPROC g_old;
static const char HEAD[] = "-- Edytor+ poczatek (ten blok zapisuje okno Gracze; reszte pliku mozna zmieniac recznie)", TAIL[] = "-- Edytor+ koniec";

static void startGoods(int p) { for (int k = 0; k < GOODS; k++) g_stock[p][k] = GOOD[k].start; }
static void luaName(const char* map, char* out) { lstrcpynA(out, map, MAX_PATH - 5); char* d = strrchr(out, '.'); if (d && !strpbrk(d, "\\/")) *d = 0; lstrcatA(out, ".lua"); }
static char* readAll(const char* path) {
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) return NULL;
    DWORD n = GetFileSize(h, NULL), got = 0; char* b = n < 1u << 22 ? malloc(n + 1) : NULL; if (b) { ReadFile(h, b, n, &got, NULL); b[got] = 0; } CloseHandle(h); return b;
}
static int castle(int p) {                                  // has player p a headquarters? without one the game cannot start them
    u8* w = WORLD(), *pl = AT(GAME(), 0x14, u8*) + 4 + p * 0x1F4; if (!w || !AT(w, 8, u8**)) return 0;
    for (u8** b = AT(w, 8, u8**); b != AT(w, 0xC, u8**); b++) if (AT(*b, 8, u8*) == pl && AT(AT(*b, 0xC, u8*), 0, u32) == 0xF6E26CB3) return 1;
    return 0;
}
static int g_seen[MAXP][5];                                 // players of the script: known, type, tribe, team, level
static void readScript(const char* map) {                   // the numbers of a map that is being opened
    char f[MAX_PATH], w[40]; int p, n; for (p = 0; p < MAXP; p++) startGoods(p); memset(g_seen, 0, sizeof(g_seen));
    if (!map[0]) return; luaName(map, f); char* b = readAll(f); if (!b) return;
    char* s = strstr(b, HEAD), *e = s ? strstr(s, TAIL) : NULL; if (!e) { free(b); return; } *e = 0;
    for (; s && *s; s = strchr(s, '\n'), s = s ? s + 1 : s) {
        while (*s == '-') s++;                              // players without a headquarters are only remarks
        int a[5]; if (sscanf(s, " gracz %d: %d %d %d %d", &p, a + 1, a + 2, a + 3, a + 4) == 5 && p > 0 && p <= MAXP) { a[0] = 1; memcpy(g_seen[p - 1], a, sizeof(a)); }
        else if (sscanf(s, " menu.clearResources(%d", &p) == 1 && p >= 0 && p < MAXP) memset(g_stock[p], 0, sizeof(g_stock[p]));
        else if (sscanf(s, " menu.addResource(%d, %39[^,], %d", &p, w, &n) == 3 && p >= 0 && p < MAXP) for (int k = 0; k < GOODS; k++) if (!strcmp(w, GOOD[k].lua)) g_stock[p][k] = n;
    }
    free(b);
}
static int writeScript(const char* map) {
    static const char REST[] = "\r\nfunction onLoaded()\r\nend\r\n\r\nfunction onStarted()\r\n\tedytorPlusStart()\r\nend\r\n\r\nfunction onLogicTick(ticks)\r\nend\r\n\r\nfunction onTriggerIsActive(name)\r\nend\r\n\r\nfunction openBriefing()\r\nend\r\n";
    char f[MAX_PATH]; luaName(map, f); char* old = readAll(f), *o = malloc(200000 + (old ? strlen(old) : 0)), *s = old ? strstr(old, HEAD) : NULL, *e = s ? strstr(s, TAIL) : NULL; int n = 0; DWORD w; u8* m = INFO();
    if (old && !e) { free(old); free(o); return -1; }        // somebody's own script: never touched
    if (e) { memcpy(o, old, s - old); n = (int)(s - old); }
    n += sprintf(o + n, "%s\r\nfunction edytorPlusStart()\r\n", HEAD);
    for (int p = 0; p < MAXP; p++) {
        if (!AT(m, P_TYPE + 4 * p, int)) continue;
        const char* q = castle(p) ? "" : "--"; n += sprintf(o + n, "-- gracz %d: %d %d %d %d\r\n", p + 1, AT(m, P_TYPE + 4 * p, int), AT(m, P_TRIBE + 4 * p, int), AT(m, P_TEAM + 4 * p, int), AT(m, P_LEVEL + 4 * p, int));
        n += sprintf(o + n, "%s\tmenu.clearResources(%d)\r\n", q, p);
        for (int k = 0; k < GOODS; k++) if (g_stock[p][k] > 0) n += sprintf(o + n, "%s\tmenu.addResource(%d, %s, %d)\r\n", q, p, GOOD[k].lua, g_stock[p][k]);
    }
    n += sprintf(o + n, "end\r\n%s", TAIL); n += sprintf(o + n, "%s", e ? e + strlen(TAIL) : "\r\n"); if (!e) n += sprintf(o + n, "%s", REST);
    HANDLE h = CreateFileA(f, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); int ok = h != INVALID_HANDLE_VALUE && WriteFile(h, o, n, &w, NULL) && (int)w == n; if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    free(old); free(o); return ok;
}
static int owned(int p) {                                   // buildings of player p
    u8* w = WORLD(), *pl = AT(GAME(), 0x14, u8*) + 4 + p * 0x1F4; int n = 0; if (!w || !AT(w, 8, u8**)) return 0;
    for (u8** b = AT(w, 8, u8**); b != AT(w, 0xC, u8**); b++) n += AT(*b, 8, u8*) == pl; return n;
}

// ---- the window itself -------------------------------------------------------------------------------------------
static HWND add(const WCHAR* cls, const WCHAR* t, DWORD style, int x, int y, int w, int h, int id) {
    HWND c = CreateWindowExW(!lstrcmpW(cls, L"EDIT") ? WS_EX_CLIENTEDGE : 0, cls, t, WS_CHILD | WS_VISIBLE | style, x, y, w, h, g_win, (HMENU)(INT_PTR)id, g_me, NULL); SendMessageW(c, WM_SETFONT, (WPARAM)g_font, 1); return c;
}
static void combo(int id, int x, int y, int w, const WCHAR* const* items) { HWND c = add(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, x, y, w, 220, id); for (; *items; items++) SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)*items); }
static int sel(int id) { return (int)SendDlgItemMessageW(g_win, id, CB_GETCURSEL, 0, 0); }
static void setSel(int id, int n) { SendDlgItemMessageW(g_win, id, CB_SETCURSEL, n, 0); }
static void take(void) {                                     // from the controls
    Country* c = g_c + g_at; c->type = sel(C_TYPE); c->tribe = sel(C_TRIBE); c->team = sel(C_TEAM); c->level = sel(C_LEVEL);
    for (int k = 0; k < GOODS; k++) { int n = (int)GetDlgItemInt(g_win, C_GOOD + k, NULL, FALSE); c->n[k] = n > 9999 ? 9999 : n; }
}
static void state(void) {
    int t = sel(C_TYPE); for (int k = 0; k < GOODS; k++) EnableWindow(GetDlgItem(g_win, C_GOOD + k), t > 0);
    EnableWindow(GetDlgItem(g_win, C_TRIBE), t > 0); EnableWindow(GetDlgItem(g_win, C_TEAM), t > 0); EnableWindow(GetDlgItem(g_win, C_LEVEL), t == 1);
}
static void show(void) {
    Country* c = g_c + g_at; setSel(C_PLAYER, g_at); setSel(C_TYPE, c->type); setSel(C_TRIBE, c->tribe); setSel(C_TEAM, c->team); setSel(C_LEVEL, c->level);
    for (int k = 0; k < GOODS; k++) SetDlgItemInt(g_win, C_GOOD + k, c->n[k], FALSE); state();
}
static void tell(const WCHAR* t) { MessageBoxW(g_win ? g_win : g_main, t, L"Edytor+", MB_ICONINFORMATION); }
static int accept(void) {
    u8* m = INFO(); int people = 0, all = 0; WCHAR t[200]; take();
    for (int p = 0; p < MAXP; p++) {
        Country* c = g_c + p; people += c->type == 2; all += c->type > 0;
        if (owned(p) && (c->type == 0 || c->tribe != AT(m, P_TRIBE + 4 * p, int))) { wsprintfW(t, TR(L"Player %d already has buildings. Delete them first to turn this player off or to change the nation.", L"Gracz %d ma ju\u017c budynki. \u017beby go wy\u0142\u0105czy\u0107 albo zmieni\u0107 mu nacj\u0119, najpierw usu\u0144 jego budynki."), p + 1); g_at = p; show(); tell(t); return 0; }
    }
    if (people != 1) { tell(TR(L"Exactly one player must be human.", L"Dok\u0142adnie jeden gracz musi by\u0107 cz\u0142owiekiem.")); return 0; }
    if (all < 2) { tell(TR(L"At least two players are needed.", L"Potrzebnych jest co najmniej dw\u00f3ch graczy.")); return 0; }
    for (int p = 0; p < MAXP; p++) {
        Country* c = g_c + p; AT(m, P_TYPE + 4 * p, int) = c->type; AT(m, P_TRIBE + 4 * p, int) = c->tribe; AT(m, P_TEAM + 4 * p, int) = c->type ? c->team : -1; AT(m, P_LEVEL + 4 * p, int) = c->level;
        memcpy(g_stock[p], c->n, sizeof(c->n));
    }
    g_given = NULL; ((void (__cdecl*)(void))0x42e930)(); return 1;
}
static LRESULT CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    int id = LOWORD(wp), code = HIWORD(wp);
    if (msg == WM_COMMAND) {
        if (id == C_PLAYER && code == CBN_SELCHANGE) { int to = sel(C_PLAYER); take(); g_at = to; show(); }
        else if (id == C_TYPE && code == CBN_SELCHANGE) state();
        else if (id == C_START) { for (int k = 0; k < GOODS; k++) SetDlgItemInt(w, C_GOOD + k, GOOD[k].start, FALSE); }
        else if (id == C_ZERO) { for (int k = 0; k < GOODS; k++) SetDlgItemInt(w, C_GOOD + k, 0, FALSE); }
        else if (id == C_COPY) { take(); for (int p = 0; p < MAXP; p++) if (p != g_at) memcpy(g_c[p].n, g_c[g_at].n, sizeof(g_c[p].n)); }
        else if (id == IDOK) { if (accept()) DestroyWindow(w); }
        else if (id == IDCANCEL) DestroyWindow(w);
        return 0;
    }
    if (msg == WM_CLOSE) { DestroyWindow(w); return 0; }
    if (msg == WM_DESTROY) { g_win = NULL; EnableWindow(g_main, TRUE); SetForegroundWindow(g_main); return 0; }
    return DefWindowProcW(w, msg, wp, lp);
}
static void font(void);
#include "goals.h"
#include "starts.h"
static HHOOK g_keys;
static LRESULT CALLBACK keys(int code, WPARAM wp, LPARAM lp) {   // Tab, Enter and Esc work as in every window; the editor's shortcuts stay out
    MSG* m = (MSG*)lp; if (code >= 0 && wp == PM_REMOVE && g_pick && g_win && pickKeys(m)) m->message = WM_NULL;
    if (code >= 0 && wp == PM_REMOVE && !g_win) {
        if (m->message >= WM_MOUSEFIRST && m->message <= WM_MOUSELAST && mouse(m)) m->message = WM_NULL;
        if (m->message == WM_KEYDOWN && m->wParam == 'Z' && GetKeyState(VK_CONTROL) < 0) { WCHAR c[16]; GetClassNameW(m->hwnd, c, 16); if (lstrcmpiW(c, L"Edit")) { undo(); m->message = WM_NULL; } }
    }
    if (code >= 0 && wp == PM_REMOVE && g_win && (m->hwnd == g_win || IsChild(g_win, m->hwnd)) && m->message >= WM_KEYFIRST && m->message <= WM_KEYLAST && IsDialogMessageW(g_win, m)) m->message = WM_NULL;
    return CallNextHookEx(g_keys, code, wp, lp);
}
static void font(void) { if (!g_font) g_font = CreateFontW(-13, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI"); }
static void openWindow(void) {
    static const WCHAR* const who[2][7] = { { L"Player 1", L"Player 2", L"Player 3", L"Player 4", L"Player 5", L"Player 6", 0 }, { L"Gracz 1", L"Gracz 2", L"Gracz 3", L"Gracz 4", L"Gracz 5", L"Gracz 6", 0 } }, *const type[2][4] = { { L"nobody", L"computer", L"human", 0 }, { L"nikt", L"komputer", L"cz\u0142owiek", 0 } };
    static const WCHAR* const tribe[2][5] = { { L"Romans", L"Nubians", L"Chinese", L"Vikings", 0 }, { L"Rzymianie", L"Nubijczycy", L"Chi\u0144czycy", L"Wikingowie", 0 } }, *const team[] = { L"1", L"2", L"3", L"4", L"5", L"6", 0 }, *const level[2][4] = { { L"easy", L"medium", L"hard", 0 }, { L"\u0142atwy", L"\u015bredni", L"trudny", 0 } };
    static const struct { const WCHAR* t[2]; int x, y, rows, cols, h; } G[4] = { { { L"Soldiers", L"Wojsko" }, 12, 76, 5, 1, 156 }, { { L"Goods", L"Towary" }, 176, 76, 10, 2, 290 }, { { L"Tools", L"Narz\u0119dzia" }, 494, 76, 10, 2, 290 }, { { L"People", L"Ludzie" }, 12, 374, 5, 5, 156 } };
    u8* m = GAME() ? INFO() : NULL; RECT r = { 0, 0, 812, 584 }, o; static int ready; if (g_win || !m) return;
    if (!ready) { WNDCLASSW c = { 0 }; c.lpfnWndProc = proc; c.hInstance = g_me; c.hCursor = LoadCursor(NULL, IDC_ARROW); c.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); c.lpszClassName = L"EdytorPlusGracze"; RegisterClassW(&c); font(); ready = 1; }
    for (int p = 0; p < MAXP; p++) {
        Country* c = g_c + p; c->type = AT(m, P_TYPE + 4 * p, int); c->tribe = AT(m, P_TRIBE + 4 * p, int); c->team = AT(m, P_TEAM + 4 * p, int); c->level = AT(m, P_LEVEL + 4 * p, int); memcpy(c->n, g_stock[p], sizeof(c->n));
        if (c->type < 0 || c->type > 2) c->type = 0; if (c->tribe < 0 || c->tribe > 3) c->tribe = 0; if (c->team < 0 || c->team > 5) c->team = p; if (c->level < 0 || c->level > 2) c->level = 2;
    }
    AdjustWindowRect(&r, WS_POPUPWINDOW | WS_CAPTION, FALSE); GetWindowRect(g_main, &o); int W = r.right - r.left, H = r.bottom - r.top;
    g_win = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT, L"EdytorPlusGracze", TR(L"Players, soldiers and goods", L"Gracze, wojsko i surowce"), WS_POPUPWINDOW | WS_CAPTION, (o.left + o.right - W) / 2, (o.top + o.bottom - H) / 2, W, H, g_main, NULL, g_me, NULL); if (!g_win) return;
    combo(C_PLAYER, 12, 32, 110, who[g_pl]); add(L"STATIC", TR(L"Played by", L"Gra nim"), 0, 140, 12, 110, 18, 0); combo(C_TYPE, 140, 32, 120, type[g_pl]); add(L"STATIC", TR(L"Nation", L"Nacja"), 0, 278, 12, 110, 18, 0); combo(C_TRIBE, 278, 32, 130, tribe[g_pl]);
    add(L"STATIC", TR(L"Team", L"Dru\u017cyna"), 0, 426, 12, 80, 18, 0); combo(C_TEAM, 426, 32, 70, team); add(L"STATIC", TR(L"Computer level", L"Poziom komputera"), 0, 514, 12, 130, 18, 0); combo(C_LEVEL, 514, 32, 120, level[g_pl]); add(L"STATIC", TR(L"Settings of", L"Ustawiasz"), 0, 12, 12, 110, 18, 0);
    for (int g = 0, k = 0; g < 4; g++) {
        int cw = g == 0 ? 152 : g == 3 ? 155 : 153; add(L"BUTTON", G[g].t[g_pl], BS_GROUPBOX, G[g].x, G[g].y, cw * G[g].cols + (g == 0 ? 0 : 8), G[g].h, 0);
        for (int i = 0; k < GOODS && GOOD[k].group == g; k++, i++) {
            int x = G[g].x + 10 + i / G[g].rows * cw, y = G[g].y + 22 + i % G[g].rows * 26; add(L"STATIC", GOOD[k].name[g_pl], SS_ENDELLIPSIS, x, y + 3, cw - 60, 18, 0);
            SendMessageW(add(L"EDIT", L"", ES_NUMBER | ES_RIGHT | WS_TABSTOP, x + cw - 62, y, 46, 22, C_GOOD + k), EM_LIMITTEXT, 4, 0);
        }
    }
    add(L"BUTTON", TR(L"Usual start", L"Zwyk\u0142y start gry"), WS_TABSTOP, 12, 544, 130, 28, C_START); add(L"BUTTON", TR(L"All zero", L"Wyzeruj"), WS_TABSTOP, 150, 544, 90, 28, C_ZERO); add(L"BUTTON", TR(L"Copy amounts to all", L"Kopiuj ilo\u015bci do wszystkich"), WS_TABSTOP, 248, 544, 190, 28, C_COPY);
    add(L"BUTTON", L"OK", WS_TABSTOP | BS_DEFPUSHBUTTON, 604, 544, 94, 28, IDOK); add(L"BUTTON", TR(L"Cancel", L"Anuluj"), WS_TABSTOP, 706, 544, 94, 28, IDCANCEL);
    show(); EnableWindow(g_main, FALSE); ShowWindow(g_win, SW_SHOWNA);
}
static LRESULT CALLBACK mainProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (g_pick && g_win) {                                  // while a place is being chosen only "go to player" works
        if (msg == WM_CLOSE || (msg == WM_SYSCOMMAND && (wp & 0xFFF0) == SC_CLOSE)) { endPick(); return 0; }
        if (msg == WM_COMMAND && (LOWORD(wp) < 32802 || LOWORD(wp) > 32809)) return 0;
    }
    if (msg == WM_COMMAND && LOWORD(wp) == MENU_ID) { openWindow(); return 0; }
    if (msg == WM_COMMAND && LOWORD(wp) == UNDO_ID) { undo(); return 0; }
    if (msg == WM_COMMAND && LOWORD(wp) == GOALS_ID) { openGoals(); return 0; }
    LRESULT r = CallWindowProcW(g_old, w, msg, wp, lp);
    if (msg == WM_INITMENUPOPUP) EnableMenuItem((HMENU)wp, MENU_ID, MF_BYCOMMAND | MF_ENABLED), EnableMenuItem((HMENU)wp, GOALS_ID, MF_BYCOMMAND | MF_ENABLED), EnableMenuItem((HMENU)wp, UNDO_ID, MF_BYCOMMAND | (g_steps || drawing() ? MF_ENABLED : MF_GRAYED));
    return r;
}
// The title of tool window `id` as the editor's language file (Editor_*.dll) has it, since the windows have no other name.
static const WCHAR* title(int id) {
    static WCHAR t[2][40]; static int tried; static const int ID[2] = { 202, 144 };
    if (!tried) {
        tried = 1; MODULEENTRY32W e; e.dwSize = sizeof(e); HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, 0);
        if (s != INVALID_HANDLE_VALUE) { for (BOOL more = Module32FirstW(s, &e); more; more = Module32NextW(s, &e)) for (int i = 0; i < 2; i++) {
            HRSRC r = t[i][0] ? NULL : FindResourceW(e.hModule, MAKEINTRESOURCEW(ID[i]), (LPCWSTR)RT_DIALOG); if (!r || CompareStringW(LOCALE_INVARIANT, NORM_IGNORECASE, e.szModule, 7, L"editor_", 7) != CSTR_EQUAL) continue;
            const WORD* d = (const WORD*)LockResource(LoadResource(e.hModule, r)); if (!d) continue; d += d[1] == 0xFFFF ? 13 : 9;      // after the sizes: menu, class, title
            for (int k = 0; k < 2; k++) { if (*d == 0xFFFF) d += 2; else { while (*d) d++; d++; } } lstrcpynW(t[i], (const WCHAR*)d, 40);
        } CloseHandle(s); }
    }
    return t[id == ID[1]];
}
static BOOL CALLBACK roadHint(HWND w, LPARAM x) {            // the small empty window of the road tool tells how the tool works
    WCHAR t[40]; RECT r, c; (void)x; if (!IsWindowVisible(w) || GetWindow(w, GW_CHILD) || !GetWindowTextW(w, t, 40) || lstrcmpW(t, title(202))) return TRUE;
    GetWindowRect(w, &r); GetClientRect(w, &c); font(); int W = 318 + (r.right - r.left - c.right), H = 104 + (r.bottom - r.top - c.bottom), X = r.right - W, Y = r.bottom - H; SetWindowPos(w, NULL, X < 0 ? 0 : X, Y < 0 ? 0 : Y, W, H, SWP_NOZORDER | SWP_NOACTIVATE);
    HWND s = CreateWindowExW(0, L"STATIC", TR(L"Left button: start a road at a flag, lead it and end it at another flag.\nRight button on a road: delete it.\nRight button while building: stop.\nCtrl+Z: undo the last step.", L"Lewy przycisk: zacznij drog\u0119 przy fladze, prowad\u017a i zako\u0144cz przy innej fladze.\nPrawy przycisk na drodze: usu\u0144 j\u0105.\nPrawy w trakcie budowy: przerwij.\nCtrl+Z: cofnij ostatni krok."), WS_CHILD | WS_VISIBLE, 8, 8, 304, 92, w, NULL, g_me, NULL);
    SendMessageW(s, WM_SETFONT, (WPARAM)g_font, 1); return TRUE;
}
static BOOL CALLBACK startHint(HWND w, LPARAM x) {           // the same for the start points
    WCHAR t[40]; RECT r, c; (void)x; HWND s = NULL; if (!IsWindowVisible(w) || !GetWindowTextW(w, t, 40) || lstrcmpW(t, title(144)) || !(s = FindWindowExW(w, NULL, L"Static", L"<no properties>"))) return TRUE;
    GetWindowRect(w, &r); GetClientRect(w, &c); font(); int W = 318 + (r.right - r.left - c.right), H = 122 + (r.bottom - r.top - c.bottom), X = r.right - W, Y = r.bottom - H; SetWindowPos(w, NULL, X < 0 ? 0 : X, Y < 0 ? 0 : Y, W, H, SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowLongPtrW(s, GWL_STYLE, (GetWindowLongPtrW(s, GWL_STYLE) & ~(LONG_PTR)(SS_TYPEMASK | SS_CENTERIMAGE)) | SS_LEFT); SendMessageW(s, WM_SETFONT, (WPARAM)g_font, 1); SetWindowPos(s, NULL, 8, 8, 304, 110, SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowTextW(s, TR(L"Left button on a field with a red castle: start point and headquarters of the next player.\nRight button on a point: delete both.\nShift + left: only the point, no headquarters.\nCtrl+Z: undo the last step.", L"Lewy przycisk na polu z czerwonym zamkiem: punkt startowy i ratusz kolejnego gracza.\nPrawy na punkcie: usu\u0144 ratusz i punkt.\nShift + lewy: sam punkt, bez ratusza.\nCtrl+Z: cofnij ostatni krok.")); return TRUE;
}
static void CALLBACK hints(HWND w, UINT msg, UINT_PTR id, DWORD t) { (void)w; (void)msg; (void)id; (void)t; EnumThreadWindows(GetCurrentThreadId(), roadHint, 0); EnumThreadWindows(GetCurrentThreadId(), startHint, 0); }
static BOOL CALLBACK look(HWND w, LPARAM x) { (void)x; HMENU m = GetMenu(w); if (m && IsWindowVisible(w) && GetMenuItemCount(m) > 4) { g_main = w; return FALSE; } return TRUE; }
static void CALLBACK wait(HWND w, UINT msg, UINT_PTR id, DWORD t) {     // adds my line to the menu once the main window exists
    (void)w; (void)msg; (void)t; EnumThreadWindows(GetCurrentThreadId(), look, 0); if (!g_main) return; KillTimer(NULL, id);
    HMENU m = GetMenu(g_main), tools = NULL; for (int i = 0; i < GetMenuItemCount(m); i++) { HMENU s = GetSubMenu(m, i); if (s && GetMenuState(s, 32816, MF_BYCOMMAND) != (UINT)-1) tools = s; }
    if (tools) { InsertMenuW(tools, 0, MF_BYPOSITION | MF_STRING, MENU_ID, TR(L"Players, soldiers and goods...", L"Gracze, wojsko i surowce...")); InsertMenuW(tools, 1, MF_BYPOSITION | MF_STRING, GOALS_ID, TR(L"Goals and victory...", L"Cele i zwyci\u0119stwo...")); InsertMenuW(tools, 2, MF_BYPOSITION | MF_STRING, UNDO_ID, TR(L"Undo road or building\tCtrl+Z", L"Cofnij drog\u0119 lub budynek\tCtrl+Z")); InsertMenuW(tools, 3, MF_BYPOSITION | MF_SEPARATOR, 0, NULL); }
    SetTimer(NULL, 0, 400, hints);
    g_keys = SetWindowsHookExW(WH_GETMESSAGE, keys, NULL, GetCurrentThreadId());
    g_old = (WNDPROC)SetWindowLongPtrW(g_main, GWLP_WNDPROC, (LONG_PTR)mainProc); DrawMenuBar(g_main);
}
