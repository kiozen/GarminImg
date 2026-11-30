"""TRE header key, the 16 bytes at TRE offset 0x9A."""

import struct

_P = (0x0, 0x1, 0xF, 0x5, 0xD, 0x4, 0x7, 0x6, 0xB, 0x9, 0xE, 0x8, 0x2, 0xA, 0xC, 0x3)
_Q = (0x6, 0x7, 0x5, 0xB, 0x3, 0xA, 0xD, 0xC, 0x1, 0xF, 0x4, 0xE, 0x8, 0x0, 0x2, 0x9)


def _word(values):
    """Packs eight 4-bit values, the first one into the top nibble."""
    w = 0
    for v in values:
        w = (w << 4) | (v & 0xF)
    return w


def tre_key(map_id, header_length) -> bytes:
    """Returns the 16 key bytes for a map ID and the TRE header length."""
    d = [(map_id >> (4 * (7 - i))) & 0xF for i in range(8)]
    h = header_length
    c = [0] * 8
    for i in range(8):
        c[i ^ 1] = _P[d[i]]
    k1 = [c[0], c[1] + (h >> 8), c[2] + (h >> 4), c[3] + h, c[4] + d[0], c[5] + d[1], c[6] + d[2], c[7] + d[3]]
    k0 = [c[0] + d[4], c[1] + d[5], c[2] + d[6], c[3] + d[7], c[4], c[5], c[6], c[7] + 1]
    q = _Q[(d[1] + d[3] + d[5] + d[7]) & 0xF]
    words = [_word(v + q for v in k) for k in (k0, k1, c, c)]
    return struct.pack("<4I", *words)
