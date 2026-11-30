import sys, os
here = os.path.dirname(os.path.abspath(sys.argv[0]))
ns = {'__file__': os.path.join(here, 'gmpdump.py')}
exec(compile(open(os.path.join(here, 'gmpdump.py')).read().replace('\nmain()\n', '\n'), 'g', 'exec'), ns)
d = ns['load'](sys.argv[1]); u32 = ns['u32']; u16 = ns['u16']
lbl = u32(d, 0x21)
l1o, l1s = u32(d, lbl+0x15), u32(d, lbl+0x19)
print('LBL1', hex(l1o), l1s, 'mult', d[lbl+0x1d], 'coding', d[lbl+0x1e], 'codepage', u16(d, lbl+0xaa))
print('  labels:', [ (i, s.decode('latin1')) for i, s in zip([0]+[0]*0, [])])
off = 0
for s in d[l1o:l1o+l1s].split(b'\0')[:8]:
    print(f'  @{off}: {s!r}'); off += len(s) + 1
l28o, l28s = u32(d, lbl+0x184), u32(d, lbl+0x188)
l29o = u32(d, lbl+0x192)
print('LBL28 first', [hex(u32(d, l28o+4*i)) for i in range(4)], 'last', hex(u32(d, l28o+l28s-4)))
print('LBL29 head', d[l29o:l29o+8].hex(' '), ' at LBL28[1]:', d[l29o+u32(d,l28o+4):l29o+u32(d,l28o+4)+4].hex(' '))
