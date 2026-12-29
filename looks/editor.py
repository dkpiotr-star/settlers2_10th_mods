"""Makes bin\\edytor_plus.exe: a copy of the player's own map editor whose start first loads edytor_plus.dll. The original is only read."""
import struct
def build(d):
    d = bytearray(d); u = struct.unpack_from
    pe = u('<I', d, 0x3c)[0]; count = u('<H', d, pe + 6)[0]; table = pe + 24 + u('<H', d, pe + 20)[0]
    S = [u('<8sIIIII', d, table + 40 * i) for i in range(count)]                       # name, size in memory, address, size in file, place in file
    off = lambda v: next(v - x + rp for _, _, x, rs, rp, _ in S if x <= v < x + rs)
    text = lambda p: bytes(d[p:d.index(0, p)])
    imp = off(u('<I', d, pe + 24 + 104)[0]); load = None                               # where the editor keeps the address of LoadLibraryA
    while u('<5I', d, imp)[3]:
        names, _, _, _, slots = u('<5I', d, imp); imp += 20; i = 0
        while t := u('<I', d, off(names or slots) + 4 * i)[0]:
            if not t >> 31 and text(off(t) + 2) == b'LoadLibraryA': load = 0x400000 + slots + 4 * i
            i += 1
    _, vs, x, rs, rp, _ = S[0]; c = rp + vs + -vs % 16; need = 48
    if not load or c + need > rp + rs or any(d[c:c + need]): raise ValueError('this editor is not the known one (11758)')
    va = 0x400000 + x + c - rp; start = 0x400000 + u('<I', d, pe + 40)[0]
    code = b'\x68' + struct.pack('<I', va + 20) + b'\xff\x15' + struct.pack('<I', load) + b'\xe9' + struct.pack('<i', start - (va + 16))
    d[c:c + need] = (code + b'\0' * 4 + b'edytor_plus.dll\0').ljust(need, b'\0')
    struct.pack_into('<I', d, pe + 40, va - 0x400000); struct.pack_into('<I', d, table + 8, c - rp + need)
    return bytes(d)
