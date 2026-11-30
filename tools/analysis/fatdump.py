import sys
f = open(sys.argv[1], 'rb'); h = f.read(0x200)
bs = 1 << (h[0x61] + h[0x62]); print('blocksize', bs, 'offsetFAT', h[0x40])
f.seek(h[0x40] * 512 if h[0x40] else 0x600)
while True:
    e = f.read(512)
    if len(e) < 512 or e[0] != 1: break
    used = [int.from_bytes(e[0x20+2*k:0x22+2*k], 'little') for k in range(240)]
    used = [b for b in used if b != 0xffff]
    print(e[1:9], e[9:12], 'size', int.from_bytes(e[12:16], 'little'), 'special', e[0x10], 'part', int.from_bytes(e[0x11:0x13], 'little'), 'blocks', len(used), used[:1], used[-1:])
