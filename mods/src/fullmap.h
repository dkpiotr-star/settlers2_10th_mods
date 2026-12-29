// ---- does a map file hold ready countries? -------------------------------------------------------------------------
static u32 g_rng; static u32 rnd(void) { return g_rng = (u32)((unsigned long long)g_rng * 16807 % 0x7FFFFFFF); }
static u32 crc(const u8* b, int n) { u32 c = ~0u; while (n--) { c ^= *b++; for (int k = 0; k < 8; k++) c = c >> 1 ^ (c & 1 ? 0xEDB88320 : 0); } return ~c; }
static void seed(u32 v) {
    static const u8 fix[8] = { 12, 23, 10, 25, 8, 27, 6, 29 }; int n = 0; v &= 0x7FFFFFFF; for (int i = 0; i < 31; i++) n += v >> i & 1;
    if (n < 8) for (int i = 0; i < 8 - n; i++) v |= 1u << fix[i]; else if (n > 24) for (int i = 0; i < 8 && i < 32 - n; i++) v &= ~(1u << fix[i]);
    g_rng = v ? v : 1;
}
static int full(const char* path) {
    static const u8 key[16] = { 0xC9, 0x59, 0x46, 0xCA, 0xD9, 0xF0, 0x4F, 0x0A, 0xA1, 0x00, 0xAA, 0xB8, 0xCB, 0xE8, 0xDB, 0x6B }, mark[8] = { 0xCF, 0x14, 0x7B, 0xEC, 0x0A, 0, 0, 0 };
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) return 0;
    u32 n = GetFileSize(h, NULL), got = 0, size, i, m, at, step, out = 0; int yes = 0; u8 pad[256], *f = NULL, *o = NULL, *b;
    if (n > 20 && n < 64u << 20 && (f = HeapAlloc(GetProcessHeap(), 0, n))) ReadFile(h, f, n, (DWORD*)&got, NULL);
    CloseHandle(h); if (!f || got != n || memcmp(f + 4, "rc00", 4)) goto end;
    size = *(u32*)(f + 16); if (size > 256u << 20 || !(o = HeapAlloc(GetProcessHeap(), 0, size + 1024 + 32))) goto end;
    b = f + 20; n -= 20; seed(crc(key, 16)); m = (rnd() & 0x7F) + 0x80; for (i = 0; i < m; i++) pad[i] = (u8)rnd();
    for (i = 0; i < n; i++) b[i] ^= pad[i % m];
    m = (rnd() & 0x0F) + 0x11; for (i = 0; i < m; i++) pad[i] = (u8)rnd();
    at = rnd() % n; step = (rnd() & 0x1FFF) + 0x2000; for (; at < n; at += step) b[at] ^= pad[(key[at & 15] ^ at) % m];
    memset(o, ' ', 1024); o += 1024;                         // the window before the first byte is filled with spaces
    for (i = 0; i < n && out < size;) {
        int fl = b[i++];
        for (int k = 0; k < 8 && i < n && out < size; k++) {
            if (fl >> k & 1) { o[out++] = b[i++]; continue; }
            if (i + 1 >= n) break;
            u32 p = b[i] + (b[i + 1] & 0xF0) * 16, l = (b[i + 1] & 15) + 3, back = (0x3F0 + out - p) & 1023; i += 2; if (!back) back = 1024;
            while (l-- && out < size) { o[out] = o[(int)out - (int)back]; out++; }
        }
    }
    for (i = 0; i + 8 <= out && !yes; i++) yes = o[i] == 0xCF && !memcmp(o + i, mark, 8);
    o -= 1024;
end:
    if (f) HeapFree(GetProcessHeap(), 0, f);
    if (o) HeapFree(GetProcessHeap(), 0, o);
    return yes;
}
