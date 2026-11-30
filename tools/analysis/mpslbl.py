import struct, sys
import os
S = os.path.dirname(os.path.abspath(__file__))
g={'__file__': S+'/gmpdump.py'}; exec(compile(open(S+'/gmpdump.py').read().replace('\nmain()\n','\n'),'g','exec'), g)
ns = g['ns']
f, xor, bs, files, order = ns['read_img'](sys.argv[1])
mps = [n for n in order if n.endswith('MPS')][0]
m = ns['subfile'](f, xor, bs, *files[mps]); i = 0
while i < len(m):
    t, l = m[i], int.from_bytes(m[i+1:i+3], 'little'); print('MPS', hex(t), l, m[i+3:i+3+l]); i += 3 + l
for n in [n for n in order if n.endswith('GMP')][:2]:
    d = ns['subfile'](f, xor, bs, *files[n]); tre, lbl = struct.unpack_from('<II', d, 0x19)[0], struct.unpack_from('<I', d, 0x21)[0]
    print(n, 'TRE map id', struct.unpack_from('<I', d, tre+0x74)[0], 'LBL sort id', d[lbl+0xAA:lbl+0xB0].hex(' '))
