import sys, os, hashlib
here = os.path.dirname(os.path.abspath(sys.argv[0]))
ns = {'__file__': os.path.join(here, 'gmpdump.py')}
exec(compile(open(os.path.join(here, 'gmpdump.py')).read().replace('\nmain()\n', '\n'), 'g', 'exec'), ns)
u32 = ns['u32']
for p in sys.argv[1:]:
    d = ns['load'](p); lbl = u32(d, 0x21)
    l28o, l28s, l29o, l29s = u32(d, lbl+0x184), u32(d, lbl+0x188), u32(d, lbl+0x192), u32(d, lbl+0x196)
    print(p, 'LBL28', hashlib.sha256(d[l28o:l28o+l28s]).hexdigest()[:16], 'LBL29', l29s, hashlib.sha256(d[l29o:l29o+l29s]).hexdigest()[:16])
ds = []
for p in sys.argv[1:]:
    d = ns['load'](p); lbl = u32(d, 0x21)
    ds.append(d[u32(d, lbl+0x192):u32(d, lbl+0x192)+u32(d, lbl+0x196)])
diff = [i for i in range(len(ds[0])) if ds[0][i] != ds[1][i]]
print('differing bytes', len(diff), 'first', diff[:8])
for i in diff[:2]:
    print(ds[0][i-8:i+8].hex(' ')); print(ds[1][i-8:i+8].hex(' '))
