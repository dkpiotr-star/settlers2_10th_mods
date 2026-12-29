"""Wraps a file the way the game's own data files are wrapped ("rc00"), so that a changed copy can lie in bin\\s2mods\\data.
Format: https://github.com/S2-modders/S2-10th-Anniversary-decrypter (MIT, Copyright (c) 2024 Martin, see THIRD_PARTY.md). Usage: python rc00.py plain-file target-file"""
import os, struct, sys, zlib
BASE = bytes([0xC9, 0x59, 0x46, 0xCA, 0xD9, 0xF0, 0x4F, 0x0A, 0xA1, 0x00, 0xAA, 0xB8, 0xCB, 0xE8, 0xDB, 0x6B])
FIX = [12, 23, 10, 25, 8, 27, 6, 29]
class Rng:
    def __init__(s, seed):
        v = seed & 0x7FFFFFFF; n = bin(v).count('1')
        if n < 8:
            for i in range(8 - n): v |= 1 << FIX[i]
        elif n > 24:
            for i in range(min(8, 32 - n)): v &= ~(1 << FIX[i])
        s.x = v or 1
    def next(s): s.x = s.x * 16807 % 0x7FFFFFFF; return s.x
def lz(d):
    """LZSS, window 1024, matches of 3 to 18 bytes; finds the last places with the same 3 bytes."""
    out = bytearray(); last = {}; i = 0; n = len(d); items = []
    def put(k):
        if k + 2 < n: last.setdefault(d[k:k+3], []).append(k)
    while i < n:
        best = 0; at = 0
        for k in reversed(last.get(d[i:i+3], ())[-16:]):
            if i - k > 1000: break
            m = 3
            while m < 18 and i + m < n and d[k+m] == d[i+m]: m += 1
            if m > best: best, at = m, k
            if m == 18: break
        if best >= 3:
            p = (at + 0x3F0) & 1023; items.append(bytes([p & 255, (p >> 4) & 0xF0 | best - 3])); step = best
        else: items.append(d[i:i+1]); step = 1
        for k in range(i, i + step): put(k)
        i += step
    for g in range(0, len(items), 8):
        part = items[g:g+8]; out.append(sum(1 << k for k, x in enumerate(part) if len(x) == 1)); out += b''.join(part)
    return bytes(out)
def crypt(b, key):
    b = bytearray(b); n = len(b); r = Rng(zlib.crc32(key)); m = (r.next() & 0x7F) + 0x80; pad = bytes(r.next() & 255 for _ in range(m))
    for i in range(n): b[i] ^= pad[i % m]
    m = (r.next() & 0x0F) + 0x11; pad = bytes(r.next() & 255 for _ in range(m)); pos = r.next() % n; step = (r.next() & 0x1FFF) + 0x2000
    while pos < n: b[pos] ^= pad[(key[pos & 15] ^ pos) % m]; pos += step
    return bytes(b)
def key_of(name): r = Rng(zlib.crc32(name.lower().encode())); return bytes(x ^ (r.next() & 255) for x in BASE)
def pack(plain, name):
    key = key_of(name); return struct.pack('<IIIII', 0x06091812, 0x30306372, zlib.crc32(plain), zlib.crc32(key), len(plain)) + crypt(lz(plain), key)
def unpack(d, name):
    _, _, crc, kc, n = struct.unpack('<IIIII', d[:20]); key = key_of(name); assert zlib.crc32(key) == kc, 'wrong name'
    b = crypt(d[20:], key); ring = bytearray(b' ' * 1024); cur = 0x3F0; out = bytearray(); i = 0
    while i < len(b) and len(out) < n:
        f = b[i]; i += 1
        for k in range(8):
            if len(out) >= n or i >= len(b): break
            if f >> k & 1: c = b[i:i+1]; i += 1
            else:
                p = b[i] + (b[i+1] & 0xF0) * 16; l = (b[i+1] & 15) + 3; i += 2; c = None
                for q in range(l): v = ring[(p + q) & 1023]; out.append(v); ring[cur] = v; cur = (cur + 1) & 1023
            if c: out += c; ring[cur] = c[0]; cur = (cur + 1) & 1023
    assert zlib.crc32(bytes(out)) == crc; return bytes(out)
if __name__ == '__main__':
    name = os.path.basename(sys.argv[2]); p = open(sys.argv[1], 'rb').read(); w = pack(p, name); assert unpack(w, name) == p; open(sys.argv[2], 'wb').write(w)
