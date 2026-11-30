"""Independent reader for raster IMG files as described in RASTER_IMG.md. Standard library only."""
import struct


def u8(b, o):
    return b[o]


def u16(b, o):
    return struct.unpack_from('<H', b, o)[0]


def u24(b, o):
    return b[o] | b[o + 1] << 8 | b[o + 2] << 16


def s24(b, o):
    v = u24(b, o)
    return v - (1 << 24) if v & 0x800000 else v


def u32(b, o):
    return struct.unpack_from('<I', b, o)[0]


def s32(b, o):
    return struct.unpack_from('<i', b, o)[0]


def deg_to_map_unit(deg):
    """Map units, 360/2^24 per unit."""
    delta = 360.0 / (1 << 24) / 2 + 360.0
    return int((deg + delta) * ((1 << 24) / 360.0)) - (1 << 24)


def trunc_div2(v):
    """Integer division by 2 rounding toward zero."""
    return -((-v) // 2) if v < 0 else v // 2


# ---------------------------------------------------------------- container

class FatEntry:
    def __init__(self, raw):
        self.raw = raw
        self.used = raw[0]
        self.name = raw[1:9].decode('latin1')
        self.ext = raw[9:12].decode('latin1')
        self.size = u32(raw, 0x0C)
        self.special = raw[0x10]
        self.part = u16(raw, 0x11)
        self.zero = raw[0x13:0x20]
        self.blocks = [u16(raw, 0x20 + 2 * i) for i in range(240)]

    @property
    def used_blocks(self):
        return [b for b in self.blocks if b != 0xFFFF]


class Img:
    def __init__(self, path):
        with open(path, 'rb') as f:
            self.data = f.read()
        d = self.data
        self.xor = d[0]
        if self.xor:
            d = bytes(x ^ self.xor for x in d)
            self.data = d
        self.e1, self.e2 = d[0x61], d[0x62]
        self.blocksize = 1 << (self.e1 + self.e2)
        self.fat_start = d[0x40] * 512
        self.description = (d[0x49:0x5D] + d[0x65:0x83]).rstrip(b'\0 ')
        self.entries = []
        o = self.fat_start
        while o + 512 <= len(d) and d[o] == 0x01:
            self.entries.append(FatEntry(d[o:o + 512]))
            o += 512
        self.fat_end = o
        # files: list of (name.ext, [entries])
        self.files = []
        for e in self.entries[1:]:
            key = e.name + '.' + e.ext
            if self.files and self.files[-1][0] == key and e.part != 0:
                self.files[-1][1].append(e)
            else:
                self.files.append((key, [e]))

    def file_blocks(self, parts):
        return [b for p in parts for b in p.used_blocks]

    def file_data(self, key):
        parts = dict(self.files)[key]
        size = parts[0].size
        out = b''.join(self.data[b * self.blocksize:(b + 1) * self.blocksize] for b in self.file_blocks(parts))
        return out[:size]

    def names(self, ext):
        return [k for k, _ in self.files if k.endswith('.' + ext)]


def parse_mps(m):
    blocks = []
    o = 0
    while o < len(m):
        t, n = m[o], u16(m, o + 1)
        blocks.append((t, m[o + 3:o + 3 + n]))
        o += 3 + n
    return blocks, o


def parse_map_block(body):
    product, family, number = struct.unpack_from('<HHI', body, 0)
    rest = body[8:]
    strings = []
    for _ in range(3):
        i = rest.index(b'\0')
        strings.append(rest[:i])
        rest = rest[i + 1:]
    hexnum, zero = struct.unpack_from('<II', rest, 0)
    return dict(product=product, family=family, number=number, series=strings[0], description=strings[1],
                area=strings[2], hex=hexnum, zero=zero, trailing=len(rest) - 8)


# ---------------------------------------------------------------- GMP

def common_header(d, o):
    return dict(length=u16(d, o), signature=d[o + 2:o + 12], one=d[o + 12], lock=d[o + 13],
                year=u16(d, o + 14), month=d[o + 16], day=d[o + 17], hour=d[o + 18], minute=d[o + 19],
                second=d[o + 20])


class Record:
    pass


class Gmp:
    def __init__(self, d):
        self.d = d
        self.hdr = common_header(d, 0)
        self.tre, self.rgn, self.lbl = u32(d, 0x19), u32(d, 0x1D), u32(d, 0x21)
        self.net, self.nod, self.dem, self.mar = u32(d, 0x25), u32(d, 0x29), u32(d, 0x2D), u32(d, 0x31)
        self._tre()
        self._rgn()
        self._lbl()

    def section(self, hdr, off):
        return u32(self.d, hdr + off), u32(self.d, hdr + off + 4)

    # TRE
    def _tre(self):
        d, t = self.d, self.tre
        self.tre_hdr = common_header(d, t)
        self.tre_len = self.tre_hdr['length']
        self.bounds = dict(north=s24(d, t + 0x15), east=s24(d, t + 0x18), south=s24(d, t + 0x1B), west=s24(d, t + 0x1E))
        self.tre1 = self.section(t, 0x21)
        self.tre2 = self.section(t, 0x29)
        self.tre3 = self.section(t, 0x31) + (u16(d, t + 0x39),)
        self.tre7 = self.section(t, 0x7C) + (u16(d, t + 0x84),)
        self.tre7_magic = u32(d, t + 0x86)
        self.tre8 = self.section(t, 0x8A) + (u16(d, t + 0x92),)
        self.ext_type_counts = (u16(d, t + 0x94), u16(d, t + 0x96), u16(d, t + 0x98))
        self.key = d[t + 0x9A:t + 0xAA]
        self.map_id = u32(d, t + 0x74)
        self.draw_priority = d[t + 0x40]
        self.map_id2 = u32(d, t + 0xCF) if self.tre_len > 0xD2 else None

        o, n = self.tre1
        self.levels = [dict(zoom=d[o + 4 * i] & 0x7F, inherited=bool(d[o + 4 * i] & 0x80), bits=d[o + 4 * i + 1],
                            count=u16(d, o + 4 * i + 2)) for i in range(n // 4)]
        o, n = self.tre2
        self.subdivs = []
        p = o
        for li, lv in enumerate(self.levels):
            last_level = li == len(self.levels) - 1
            for _ in range(lv['count']):
                w = u16(d, p + 10)
                sd = dict(level=li, zoom=lv['zoom'], bits=lv['bits'], shift=24 - lv['bits'], rgn=u24(d, p),
                          flags=d[p + 3], lon=s24(d, p + 4), lat=s24(d, p + 7), width=w & 0x7FFF, last=bool(w & 0x8000),
                          height=u16(d, p + 12), next=None if last_level else u16(d, p + 14))
                self.subdivs.append(sd)
                p += 14 if last_level else 16
        self.tre2_end = p
        self.tre2_final = u32(d, p) if p + 4 <= o + n else None

        o, n, r = self.tre3
        self.copyright_labels = [u24(d, o + 3 * i) for i in range(n // 3)] if r == 3 else []

        o, n, r = self.tre7
        self.tre7_records = []
        if r:
            for i in range(n // r):
                rec = d[o + i * r:o + (i + 1) * r]
                self.tre7_records.append(dict(offset=u32(rec, 0), kinds=rec[4] if r == 5 else None))
        o, n, r = self.tre8
        self.tre8_records = [d[o + i * r:o + (i + 1) * r] for i in range(n // r)] if r else []

    # RGN
    def _rgn(self):
        d, g = self.d, self.rgn
        self.rgn_hdr = common_header(d, g)
        self.rgn1 = self.section(g, 0x15)
        self.rgn2 = self.section(g, 0x1D)
        self.rgn3 = self.section(g, 0x39)
        self.rgn4 = self.section(g, 0x55)
        self.rgn_unused = self.section(g, 0x71)
        self.rgn_0x79 = u32(d, g + 0x79)
        o, n = self.rgn2
        self.records = []  # per subdivision
        offs = [r['offset'] for r in self.tre7_records]
        for i in range(len(self.subdivs)):
            if i + 1 >= len(offs):
                self.records.append(None)
                continue
            self.records.append(parse_records(d, o + offs[i], o + offs[i + 1]))

    # LBL
    def _lbl(self):
        d, l = self.d, self.lbl
        self.lbl_hdr = common_header(d, l)
        self.lbl1 = self.section(l, 0x15)
        self.lbl_mult = d[l + 0x1D]
        self.lbl_coding = d[l + 0x1E]
        self.codepage = u16(d, l + 0xAA)
        self.sort_id = d[l + 0xAC:l + 0xB0]
        self.lbl12 = self.section(l, 0xB0)
        self.lbl28 = self.section(l, 0x184) + (u16(d, l + 0x18C),)
        self.lbl29 = self.section(l, 0x192)
        o, n = self.lbl1
        self.labels = {}
        p = o
        while p < o + n:
            e = d.index(b'\0', p)
            self.labels[p - o] = d[p:e]
            p = e + 1
        o, n, r = self.lbl28
        self.jpeg_offsets = [u32(d, o + 4 * i) for i in range(n // 4)] if r == 4 else []

    def jpeg(self, index, size):
        o = self.lbl29[0] + self.jpeg_offsets[index]
        return self.d[o:o + size]


def parse_records(d, start, end):
    recs = []
    q = start
    while q < end:
        r = Record()
        r.start = q
        r.type, r.subtype = d[q], d[q + 1]
        r.dlon, r.dlat = struct.unpack_from('<hh', d, q + 2)
        q += 6
        b = d[q]
        if b & 1:
            r.blen, r.blen_bytes = b >> 1, 1
            q += 1
        else:
            r.blen, r.blen_bytes = u16(d, q) >> 2, 2
            q += 2
        r.base = d[q]
        r.bits = d[q + 1:q + r.blen]
        q += r.blen
        r.label = None
        if r.subtype & 0x20:
            r.label = u24(d, q)
            q += 3
        r.extra = None
        if r.subtype & 0x80:
            r.extra = d[q]
            r.code = d[q + 1]
            if r.code == 0x2B:
                r.index, r.index_bytes = d[q + 2], 1
            elif r.code == 0x2D:
                r.index, r.index_bytes = u16(d, q + 2), 2
            else:
                raise ValueError('unknown tile index code %#x at %#x' % (r.code, q))
            q += 2 + r.index_bytes
            r.north, r.east, r.south, r.west = struct.unpack_from('<iiii', d, q)
            q += 16
            r.size = u32(d, q)
            q += 4
        r.end = q
        recs.append(r)
    if q != end:
        raise ValueError('records overrun their section: %#x != %#x' % (q, end))
    return recs


# ---------------------------------------------------------------- bitstream (extended polygon)

from outline import decode_outline  # noqa: E402,F401


# ---------------------------------------------------------------- JPEG

def jpeg_size(j):
    """(width, height) from the SOF marker."""
    i = 2
    while i < len(j) - 9:
        if j[i] != 0xFF:
            return None
        m = j[i + 1]
        if m in (0xC0, 0xC1, 0xC2):
            h, w = struct.unpack_from('>HH', j, i + 5)
            return w, h
        i += 2 + struct.unpack_from('>H', j, i + 2)[0]
    return None


# ---------------------------------------------------------------- TRE key

from trekey import tre_key  # noqa: E402,F401
