#!/usr/bin/env python3
"""List raster records per subdivision: TRE1 levels, TRE2 subdivs, TRE7 offsets, RGN2 E0 records, LBL28/29 JPEGs."""
import struct, sys, os, io

here = os.path.dirname(__file__)
ns = {'__file__': os.path.join(here, 'gmpdump.py')}
exec(compile(open(os.path.join(here, 'gmpdump.py')).read().replace('\nmain()\n', '\n'), 'gmpdump', 'exec'), ns)
u16, u32 = ns['u16'], ns['u32']

def u24(b, o): return b[o] | b[o+1] << 8 | b[o+2] << 16
def s24(b, o):
    v = u24(b, o); return v - (1 << 24) if v & 0x800000 else v
def s16(b, o): return struct.unpack_from('<h', b, o)[0]

def jpeg_dims(j):
    i = 2
    while i < len(j) - 9:
        if j[i] != 0xFF: return None
        m = j[i+1]
        if m in (0xC0, 0xC1, 0xC2):
            return struct.unpack_from('>HH', j, i + 5)[::-1]
        i += 2 + struct.unpack_from('>H', j, i + 2)[0]
    return None

def main():
    d = ns['load'](sys.argv[1])
    dumpjpg = sys.argv[2] if len(sys.argv) > 2 else None
    tre, rgn, lbl = u32(d, 0x19), u32(d, 0x1D), u32(d, 0x21)
    t1o, t1s = u32(d, tre + 0x21), u32(d, tre + 0x25)
    t2o, t2s = u32(d, tre + 0x29), u32(d, tre + 0x2D)
    t7o, t7s, t7r = u32(d, tre + 0x7C), u32(d, tre + 0x80), u16(d, tre + 0x84)
    t7m = u32(d, tre + 0x86)
    r2o, r2s = u32(d, rgn + 0x1D), u32(d, rgn + 0x21)
    r1o, r1s = u32(d, rgn + 0x15), u32(d, rgn + 0x19)
    l28o, l28s, l28r = u32(d, lbl + 0x184), u32(d, lbl + 0x188), u16(d, lbl + 0x18C)
    l29o, l29s = u32(d, lbl + 0x192), u32(d, lbl + 0x196)
    print(f'TRE7 rec={t7r} magic={t7m:#x} n={t7s//max(t7r,1)}  RGN1 size={r1s}  RGN2 size={r2s}  LBL28 rec={l28r} n={l28s//max(l28r,1)}  LBL29 size={l29s}')
    levels = []
    nsub = 0
    for i in range(t1s // 4):
        z, bits, cnt = d[t1o + 4*i], d[t1o + 4*i + 1], u16(d, t1o + 4*i + 2)
        levels.append((z & 0x7f, bits, cnt, z & 0x80)); nsub += cnt
    print('levels (zoom, bits, nsubdivs, inherited):', levels)
    subs = []
    p = t2o
    for li, (z, bits, cnt, _) in enumerate(levels):
        for k in range(cnt):
            rgnoff = u24(d, p); flags = d[p+3]; lon = s24(d, p+4); lat = s24(d, p+7)
            w = u16(d, p+10); h = u16(d, p+12)
            last = li == len(levels) - 1
            nxt = None if last else u16(d, p+14)
            subs.append(dict(z=z, bits=bits, rgnoff=rgnoff, flags=flags, lon=lon, lat=lat, w=w & 0x7fff, term=w >> 15, h=h, next=nxt))
            p += 14 if last else 16
    offs = [u32(d, t7o + i * t7r) for i in range(t7s // t7r)] if t7r else []
    kinds = [d[t7o + i * t7r + 4] for i in range(t7s // t7r)] if t7r == 5 else []
    jp = [u32(d, l28o + i * l28r) if l28r == 4 else u24(d, l28o + i * l28r) for i in range(l28s // max(l28r, 1))]
    for i, s in enumerate(subs):
        a = offs[i] if i < len(offs) else None
        b = offs[i + 1] if i + 1 < len(offs) else None
        print(f'\nsubdiv {i+1}: zoom {s["z"]} bits {s["bits"]} rgnoff {s["rgnoff"]:#x} flags {s["flags"]:#x} centre ({s["lon"]},{s["lat"]}) '
              f'w {s["w"]} h {s["h"]} term {s["term"]} next {s["next"]}  RGN2 [{a}, {b}) kinds {kinds[i] if kinds else "-"}')
        if a is None or b is None: continue
        q = r2o + a; end = r2o + b
        n = 0
        while q < end:
            t, st = d[q], d[q+1]
            dlon, dlat = s16(d, q+2), s16(d, q+4)
            q += 6
            bl = d[q]
            if bl & 1: blen = bl >> 1; q += 1
            else: blen = u16(d, q) >> 2; q += 2
            q += blen
            lab = None
            if st & 0x20: lab = u24(d, q); q += 3
            extra = None
            if st & 0x80:
                e0 = d[q]
                # E0 raster: e0, code, index, 4 coords, size
                code = d[q+1]
                ib = {0x2b: 1, 0x2d: 2, 0x25: 2}.get(code, None)
                q += 2
                idx = int.from_bytes(d[q:q+ib], 'little') if ib else None
                q += ib or 0
                N, E, S, W = struct.unpack_from('<iiii', d, q); q += 16
                sz = u32(d, q); q += 4
                extra = (e0, code, idx, N, E, S, W, sz)
            n += 1
            if n <= 4 or q >= end:
                info = ''
                if extra:
                    e0, code, idx, N, E, S, W, sz = extra
                    dims = None
                    if idx is not None and idx < len(jp):
                        j = d[l29o + jp[idx]: l29o + jp[idx] + sz]
                        dims = jpeg_dims(j)
                        if dumpjpg and n == 1:
                            open(f'{dumpjpg}_sd{i+1}_t{idx}.jpg', 'wb').write(j)
                    sc = 1 << 32
                    info = (f' E0 code {code:#x} idx {idx} N {N*360/sc:.5f} E {E*360/sc:.5f} S {S*360/sc:.5f} W {W*360/sc:.5f} '
                            f'size {sz} jpeg {dims}')
                print(f'   rec {n}: {t:#04x}/{st:#04x} d=({dlon},{dlat}) blen {blen} label {lab}{info}')
        print(f'   records: {n}')

main()
