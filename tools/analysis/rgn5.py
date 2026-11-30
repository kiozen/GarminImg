#!/usr/bin/env python3
"""Dump RGN5 (and context) of every GMP subfile in a Garmin IMG."""
import struct, sys

def u16(b, o): return struct.unpack_from('<H', b, o)[0]
def u32(b, o): return struct.unpack_from('<I', b, o)[0]
def u24(b, o): return b[o] | b[o+1] << 8 | b[o+2] << 16
def s24(b, o):
    v = u24(b, o)
    return v - (1 << 24) if v & 0x800000 else v

def read_img(path):
    f = open(path, 'rb')
    hdr = f.read(0x600)
    xor = hdr[0]
    if xor:
        hdr = bytes(x ^ xor for x in hdr)
    blksize = 1 << (hdr[0x61] + hdr[0x62])
    # FAT entries start at 0x600 (or after header blocks)
    fatstart = 0x600 if hdr[0x40] == 0 else hdr[0x40] * 512
    f.seek(fatstart)
    files = {}
    order = []
    while True:
        e = f.read(512)
        if len(e) < 512:
            break
        if xor:
            e = bytes(x ^ xor for x in e)
        if e[0] != 1:
            break
        name = e[1:9].decode('latin1').strip() + '.' + e[9:12].decode('latin1').strip()
        size = u32(e, 12)
        part = u16(e, 0x10)
        blocks = [u16(e, 0x20 + 2*i) for i in range(240)]
        blocks = [b for b in blocks if b != 0xFFFF]
        if name.strip('. ') == '':
            continue
        if part == 0:
            files[name] = [size, blocks]
            order.append(name)
        else:
            files[name][1].extend(blocks)
    return f, xor, blksize, files, order

def subfile(f, xor, blksize, size, blocks):
    out = bytearray()
    for b in blocks:
        f.seek(b * blksize)
        out += f.read(blksize)
    out = bytes(out[:size])
    if xor:
        out = bytes(x ^ xor for x in out)
    return out

def main():
    path = sys.argv[1]
    limit = int(sys.argv[2]) if len(sys.argv) > 2 else 3
    f, xor, blksize, files, order = read_img(path)
    gmps = [n for n in order if n.endswith('.GMP')]
    print(f'{path}: blksize={blksize} xor={xor:#x} subfiles={len(order)} gmp={len(gmps)}')
    for n in gmps[:limit]:
        size, blocks = files[n]
        d = subfile(f, xor, blksize, size, blocks)
        tre, rgn, lbl = u32(d, 0x19), u32(d, 0x1D), u32(d, 0x21)
        rgnhl = u16(d, rgn)
        r5o, r5s, r5u = u32(d, rgn + 0x71), u32(d, rgn + 0x75), u32(d, rgn + 0x79)
        trehl = u16(d, tre)
        n_ = s24(d, tre+0x15); e_ = s24(d, tre+0x18); s_ = s24(d, tre+0x1B); w_ = s24(d, tre+0x1E)
        t1s = u32(d, tre + 0x25); t2s = u32(d, tre + 0x2D)
        t7o, t7s, t7r = u32(d, tre + 0x7C), u32(d, tre + 0x80), u16(d, tre + 0x84)
        t8o, t8s = u32(d, tre + 0x8A), u32(d, tre + 0x8E)
        r2o, r2s = u32(d, rgn + 0x1D), u32(d, rgn + 0x21)
        l28s = u32(d, lbl + 0x188) if u16(d, lbl) > 0x190 else -1
        l29s = u32(d, lbl + 0x196) if u16(d, lbl) > 0x19A else -1
        print(f'\n== {n} size={size} rgnhl={rgnhl:#x} trehl={trehl:#x}')
        print(f'   bounds N={n_} E={e_} S={s_} W={w_}  (w={e_-w_} h={n_-s_})')
        print(f'   TRE1 size={t1s} levels={t1s//4}  TRE2 size={t2s}  TRE7 size={t7s} rec={t7r}  TRE8 size={t8s}')
        print(f'   TRE8 = {d[tre+0+t8o-tre:][:0].hex()} {d[t8o:t8o+t8s].hex(" ")}')
        print(f'   TRE1 = {d[u32(d, tre+0x21):u32(d, tre+0x21)+t1s].hex(" ")}')
        print(f'   RGN2 size={r2s}  LBL28 size={l28s} (images={l28s//4 if l28s>0 else "?"})  LBL29 size={l29s}')
        print(f'   RGN5 off={r5o:#x} size={r5s} trailer={r5u:#010x}')
        r5 = d[r5o:r5o + r5s]
        for i in range(0, len(r5), 16):
            print('     ', r5[i:i+16].hex(' '))

main()
