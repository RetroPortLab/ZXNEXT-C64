#!/usr/bin/env python3
# A .tap (version 1) of one BASIC program as the C64's own SAVE writes it,
# with shorter leaders so that the bench doesn't take all day:
#   mktap.py out.tap NAME file.prg
import sys, struct
S, M, L = 0x30, 0x42, 0x56
def byte(b):
    o = [L, M]; p = 1
    for i in range(8):
        v = b >> i & 1; p ^= v; o += [M, S] if v else [S, M]
    return o + ([M, S] if p else [S, M])
def block(data, lead):
    x = 0
    for b in data: x ^= b
    o = []
    for rep, n in ((0x80, lead), (0, 79)):
        o += [S] * n
        for c in range(9, 0, -1): o += byte(rep | c)
        for b in data: o += byte(b)
        o += byte(x) + [L, S]
    return o + [S] * 78
prg = open(sys.argv[3], 'rb').read(); start = prg[0] | prg[1] << 8; body = prg[2:]
hdr = bytes([1]) + struct.pack('<HH', start, start + len(body)) + sys.argv[2].upper().encode().ljust(16, b' ') + b' ' * 171
p = block(hdr, 0x0800) + block(body, 0x0400)
open(sys.argv[1], 'wb').write(b'C64-TAPE-RAW' + bytes([1, 0, 0, 0]) + struct.pack('<I', len(p)) + bytes(p))
print(len(p), 'pulses,', sum(p) * 8 / 985248, 's')
