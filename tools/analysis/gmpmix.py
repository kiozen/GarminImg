#!/usr/bin/env python3
"""Mix subfiles of two GMPs.

usage: gmpmix.py <base.gmp|img> <donor.gmp|img> <out.gmp> SUB=donor|none ...
SUB is TRE, RGN, LBL or NET. 'donor' appends the whole donor GMP to the base and points
the base's GMP header at the donor's subfile header, whose section offsets are relocated.
'none' clears the pointer.
"""
import struct, sys, os

here = os.path.dirname(os.path.abspath(sys.argv[0]))
ns = {'__file__': os.path.join(here, 'gmpdump.py')}
exec(compile(open(os.path.join(here, 'gmpdump.py')).read().replace('\nmain()\n', '\n'), 'g', 'exec'), ns)
u16, u32 = ns['u16'], ns['u32']
PTR = {'TRE': 0x19, 'RGN': 0x1D, 'LBL': 0x21, 'NET': 0x25}


KNOWN = {
    'TRE': ([0x21, 0x29, 0x31, 0x4A, 0x58, 0x66, 0x7C, 0x8A, 0xAE, 0xBC], 0xD3),
    'RGN': ([0x15, 0x1D, 0x39, 0x55, 0x71], 0x7D),
    'LBL': ([0x15, 0x1F, 0x2D, 0x3B, 0x49, 0x57, 0x64, 0x72, 0x80, 0x8E, 0x9C, 0xB0, 0xB8, 0xC4, 0xD0, 0xDE, 0xEC,
             0xFA, 0x108, 0x116, 0x124, 0x132, 0x140, 0x14E, 0x15A, 0x168, 0x176, 0x184, 0x192, 0x19A, 0x1A6,
             0x1B2, 0x1BE, 0x1CA, 0x1D8, 0x1E6, 0x1F2], 0x200),
    'NET': ([0x15, 0x1E, 0x27, 0x43, 0x4C, 0x56], 0x64),
}


def offset_fields(d, hdr, sub):
    """(position, value, size) of section offsets in the subfile header at hdr: the known table, then a scan
    for (offset, size) pairs inside d's data region beyond it."""
    hl = u16(d, hdr)
    ptrs = [u32(d, p) for p in PTR.values() if u32(d, p)]
    data_start = max(p + u16(d, p) for p in ptrs)
    known, scan_from = KNOWN[sub]
    found = [(i, u32(d, hdr + i), u32(d, hdr + i + 4)) for i in known if i + 8 <= hl]
    i = scan_from
    while i + 8 <= hl:
        v, s = u32(d, hdr + i), u32(d, hdr + i + 4)
        if data_start <= v <= len(d) and v + s <= len(d):
            found.append((i, v, s))
            i += 8
        else:
            i += 1
    return found


def main():
    base = bytearray(ns['load'](sys.argv[1]))
    donor = ns['load'](sys.argv[2])
    out = sys.argv[3]
    ops = dict(a.split('=') for a in sys.argv[4:])
    pos = None
    for sub, what in ops.items():
        if what == 'none':
            struct.pack_into('<I', base, PTR[sub], 0)
            print(f'{sub}: removed')
            continue
        if pos is None:
            base += b'\0' * (-len(base) % 16)
            pos = len(base)
            base += donor
        hdr = u32(donor, PTR[sub])
        newhdr = pos + hdr
        struct.pack_into('<I', base, PTR[sub], newhdr)
        for i, v, s in offset_fields(donor, hdr, sub):
            struct.pack_into('<I', base, newhdr + i, v + pos)
            print(f'{sub}: +{i:#05x} offset {v:#x} size {s:#x} -> {v + pos:#x}')
    open(out, 'wb').write(base)
    print(f'wrote {out}, {len(base)} bytes')


main()
