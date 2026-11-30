import sys, os, struct
here = os.path.dirname(os.path.abspath(sys.argv[0]))
ns = {'__file__': os.path.join(here, 'gmpdump.py')}
exec(compile(open(os.path.join(here, 'gmpdump.py')).read().replace('\nmain()\n', '\n'), 'g', 'exec'), ns)
u16, u32 = ns['u16'], ns['u32']
# rewrite E0 records "e0 2d idx16" -> "e0 2b idx8", rebuild RGN2 (appended) and TRE7 (in place)
d = bytearray(ns['load'](sys.argv[1]))
tre, rgn = u32(d, 0x19), u32(d, 0x1D)
t7o, t7s, t7r = u32(d, tre+0x7C), u32(d, tre+0x80), u16(d, tre+0x84)
r2o, r2s = u32(d, rgn+0x1D), u32(d, rgn+0x21)
offs = [u32(d, t7o + i*t7r) for i in range(t7s // t7r)]
new = bytearray(); newoffs = []
for i in range(len(offs) - 1):
    newoffs.append(len(new))
    q, end = r2o + offs[i], r2o + offs[i+1]
    while q < end:
        st = d[q+1]; s = q; q += 6
        bl = d[q]; blen = bl >> 1 if bl & 1 else u16(d, q) >> 2; q += (1 if bl & 1 else 2) + blen
        if st & 0x20: q += 3
        assert d[q] == 0xE0 and d[q+1] == 0x2D, d[q:q+2].hex()
        idx = u16(d, q+2); assert idx < 256
        new += d[s:q] + bytes([0xE0, 0x2B, idx]) + d[q+4:q+24]
        q += 24
newoffs.append(len(new))
for i, o in enumerate(newoffs):
    struct.pack_into('<I', d, t7o + i*t7r, o)
d += b'\0' * (-len(d) % 16); no = len(d); d += new
struct.pack_into('<II', d, rgn + 0x1D, no, len(new))
open(sys.argv[2], 'wb').write(d)
print('RGN2', r2s, '->', len(new), 'TRE7', offs, '->', newoffs)
