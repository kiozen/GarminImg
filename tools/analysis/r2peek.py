import sys, os
here = os.path.dirname(os.path.abspath(sys.argv[0]))
ns = {'__file__': os.path.join(here, 'gmpdump.py')}
exec(compile(open(os.path.join(here, 'gmpdump.py')).read().replace('\nmain()\n', '\n'), 'g', 'exec'), ns)
d = ns['load'](sys.argv[1]); u32 = ns['u32']
rgn = u32(d, 0x1D); r2o, r2s = u32(d, rgn + 0x1D), u32(d, rgn + 0x21)
lbl = u32(d, 0x21)
print('LBL28 recsize', d[lbl+0x18C] | d[lbl+0x18D] << 8, 'n', u32(d, lbl+0x188))
# show the e0 xx byte pairs histogram and a few records at the end (finest level)
import collections
c = collections.Counter()
i = r2o
while True:
    i = d.find(b'\xe0', i, r2o + r2s)
    if i < 0: break
    c[d[i+1]] += 1; i += 1
print('e0 followers', c.most_common(5))
for off in (0, r2s - 200):
    b = d[r2o + off: r2o + off + 96]
    for k in range(0, len(b), 32): print(f'{off+k:08x}', b[k:k+32].hex(' '))
