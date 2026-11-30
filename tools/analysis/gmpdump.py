#!/usr/bin/env python3
"""Print GMP sub-headers (TRE/RGN/LBL) of a raw .GMP or of the first GMP in an IMG, plus raster sections."""
import struct, sys, importlib.util, os

spec = importlib.util.spec_from_file_location('rgn5', os.path.join(os.path.dirname(__file__), 'rgn5.py'))
src = open(spec.origin).read().replace('\nmain()\n', '\n')
ns = {}
exec(compile(src, spec.origin, 'exec'), ns)

u16, u32 = ns['u16'], ns['u32']

def load(path):
    head = open(path, 'rb').read(16)
    if head[2:12] == b'GARMIN GMP':
        return open(path, 'rb').read()
    f, xor, blksize, files, order = ns['read_img'](path)
    n = [x for x in order if x.upper().endswith('.GMP')][0]
    size, blocks = files[n]
    print(f'# {path}: {n}, blksize {blksize}, files {order}')
    return ns['subfile'](f, xor, blksize, size, blocks)

def hexrows(b, base=0):
    for i in range(0, len(b), 16):
        print(f'  {base+i:04X}: ' + b[i:i+16].hex(' '))

def main():
    d = load(sys.argv[1])
    what = sys.argv[2:] or ['GMP', 'TRE', 'RGN', 'LBL']
    gl = u16(d, 0)
    offs = {'GMP': 0, 'TRE': u32(d, 0x19), 'RGN': u32(d, 0x1D), 'LBL': u32(d, 0x21)}
    print(f'GMP size {len(d)}  hdrlen {gl:#x}  TRE {offs["TRE"]:#x} RGN {offs["RGN"]:#x} LBL {offs["LBL"]:#x}')
    for k in what:
        if k in offs:
            o = offs[k]
            hl = u16(d, o) if k != 'GMP' else 0x35
            print(f'\n[{k} header @ {o:#x}, len {hl:#x}]')
            hexrows(d[o:o + hl])
        elif k.startswith('raw:'):
            _, a, n = k.split(':')
            a, n = int(a, 0), int(n, 0)
            print(f'\n[raw {a:#x}+{n:#x}]')
            hexrows(d[a:a + n], a)

main()
