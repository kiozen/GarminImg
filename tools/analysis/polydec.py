#!/usr/bin/env python3
"""Decode the outline polygon of the first raster records per subdivision."""
import sys, os, struct
here = os.path.dirname(os.path.abspath(sys.argv[0]))
ns = {'__file__': os.path.join(here, 'gmpdump.py')}
exec(compile(open(os.path.join(here, 'gmpdump.py')).read().replace('\nmain()\n', '\n'), 'g', 'exec'), ns)
u16, u32 = ns['u16'], ns['u32']

def u24(b, o): return b[o] | b[o+1] << 8 | b[o+2] << 16
def s24(b, o):
    v = u24(b, o); return v - (1 << 24) if v & 0x800000 else v

sys.path.insert(0, os.path.join(here, '..', '..', 'tests', 'conformance'))
from outline import decode_outline  # noqa: E402

def main():
    d = ns['load'](sys.argv[1])
    tre, rgn = u32(d, 0x19), u32(d, 0x1D)
    t1o, t1s = u32(d, tre + 0x21), u32(d, tre + 0x25)
    t2o = u32(d, tre + 0x29)
    t7o, t7s, t7r = u32(d, tre + 0x7C), u32(d, tre + 0x80), u16(d, tre + 0x84)
    r2o = u32(d, rgn + 0x1D)
    levels = [(d[t1o+4*i] & 0x7f, d[t1o+4*i+1], u16(d, t1o+4*i+2)) for i in range(t1s // 4)]
    subs = []; p = t2o
    for li, (z, bits, cnt) in enumerate(levels):
        for k in range(cnt):
            last = li == len(levels) - 1
            subs.append((bits, s24(d, p+4), s24(d, p+7)))
            p += 14 if last else 16
    offs = [u32(d, t7o + i * t7r) for i in range(t7s // t7r)]
    for i, (bits, clon, clat) in enumerate(subs):
        if i + 1 >= len(offs) or offs[i] == offs[i+1]: continue
        shift = 24 - bits
        q = r2o + offs[i]
        for n in range(2):
            st = d[q+1]
            dlon, dlat = struct.unpack_from('<hh', d, q + 2); q += 6
            bl = d[q]
            if bl & 1: blen = bl >> 1; q += 1
            else: blen = u16(d, q) >> 2; q += 2
            base = d[q]; bs = d[q+1:q+blen]; q += blen
            if st & 0x20: q += 3
            if st & 0x80:
                code = d[q+1]; q += 2 + (2 if code == 0x2d else 1)
                N, E, S, W = struct.unpack_from('<iiii', d, q); q += 20
            pts = decode_outline(base, bs, shift, clon + (dlon << shift), clat + (dlat << shift))
            deg = [(round(x*360/2**24, 5), round(y*360/2**24, 5)) for x, y in pts]
            print(f'subdiv {i+1} bits {bits} rec {n+1}: base {base:#04x} bitstream {bs.hex(" ")}')
            print(f'   outline (lon,lat): {deg}')
            print(f'   E0 box W {W*360/2**32:.5f} E {E*360/2**32:.5f} S {S*360/2**32:.5f} N {N*360/2**32:.5f}')

main()
