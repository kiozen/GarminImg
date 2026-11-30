import sys, os, struct
here = os.path.dirname(os.path.abspath(sys.argv[0]))
ns = {'__file__': os.path.join(here, 'gmpdump.py')}
exec(compile(open(os.path.join(here, 'gmpdump.py')).read().replace('\nmain()\n', '\n'), 'g', 'exec'), ns)
u32 = ns['u32']
# usage: mixsec.py <base> <donor> <out> SEC...  SEC: TRE2 TRE7 RGN2 (header field offset of (offset,size))
F = {'TRE1': ('TRE', 0x21), 'TRE2': ('TRE', 0x29), 'TRE7': ('TRE', 0x7C), 'TRE8': ('TRE', 0x8A), 'RGN2': ('RGN', 0x1D)}
P = {'TRE': 0x19, 'RGN': 0x1D, 'LBL': 0x21}
b = bytearray(ns['load'](sys.argv[1])); dn = ns['load'](sys.argv[2])
for sec in sys.argv[4:]:
    sub, f = F[sec]
    hb, hd = u32(b, P[sub]) + f, u32(dn, P[sub]) + f
    bo, bs, do, ds = u32(b, hb), u32(b, hb + 4), u32(dn, hd), u32(dn, hd + 4)
    data = dn[do:do + ds]
    if ds == bs:
        b[bo:bo + bs] = data; where = 'in place'
    else:
        b += b'\0' * (-len(b) % 16); bo = len(b); b += data
        struct.pack_into('<II', b, hb, bo, ds); where = 'appended'
    print(f'{sec}: {ds} bytes {where} at {bo:#x}')
open(sys.argv[3], 'wb').write(b)
