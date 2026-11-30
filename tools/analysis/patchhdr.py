import sys, os, struct
here = os.path.dirname(os.path.abspath(sys.argv[0]))
ns = {'__file__': os.path.join(here, 'gmpdump.py')}
exec(compile(open(os.path.join(here, 'gmpdump.py')).read().replace('\nmain()\n', '\n'), 'g', 'exec'), ns)
u32 = ns['u32']
# usage: patchhdr.py <base> <donor> <out> SUB:start:end ...   copy header bytes [start,end) of SUB from donor
b = bytearray(ns['load'](sys.argv[1])); dn = ns['load'](sys.argv[2])
P = {'TRE': 0x19, 'RGN': 0x1D, 'LBL': 0x21}
for a in sys.argv[4:]:
    sub, s, e = a.split(':'); s, e = int(s, 0), int(e, 0)
    hb, hd = u32(b, P[sub]), u32(dn, P[sub])
    print(sub, hex(s), hex(e), b[hb+s:hb+e].hex(' '), '->', dn[hd+s:hd+e].hex(' '))
    b[hb+s:hb+e] = dn[hd+s:hd+e]
open(sys.argv[3], 'wb').write(b)
