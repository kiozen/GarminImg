"""Decoder for the outline bitstream of an RGN2 raster record (RASTER_IMG.md, RGN2 raster record)."""


def _width(base, same_sign):
    """Field width for a 4-bit base; one more bit when the sign varies."""
    w = base + 2 if base < 10 else 2 * base - 7
    return w if same_sign else w + 1


class _Bits:
    """LSB-first bit reader; bits past the end read as 0."""

    def __init__(self, data):
        self.data = data
        self.pos = 0

    def remaining(self):
        return len(self.data) * 8 - self.pos

    def read(self, n):
        v = 0
        for i in range(n):
            p = self.pos + i
            if p < len(self.data) * 8 and self.data[p >> 3] >> (p & 7) & 1:
                v |= 1 << i
        self.pos += n
        return v


def _value(reader, n, same_sign, negative):
    if same_sign:
        v = reader.read(n)
        return -v if negative else v
    top = 1 << (n - 1)
    m = top - 1
    total = 0
    r = reader.read(n)
    while r == top:
        total += m
        r = reader.read(n)
    if r & top:
        return -((top - (r & m)) + total)
    return r + total


def decode_outline(base, bits, shift, lon0, lat0):
    """Corners (lon, lat) in absolute map units of an extended-type outline."""
    reader = _Bits(bytes(bits))
    x_same = reader.read(1)
    x_neg = reader.read(1) if x_same else 0
    y_same = reader.read(1)
    y_neg = reader.read(1) if y_same else 0
    reader.read(1)  # no extra bits
    wx = _width(base & 0x0F, x_same)
    wy = _width(base >> 4, y_same)

    corners = [(lon0, lat0)]
    lon, lat = lon0, lat0
    while reader.remaining() >= wx + wy:
        dx = _value(reader, wx, x_same, x_neg)
        dy = _value(reader, wy, y_same, y_neg)
        lon += dx << shift
        lat += dy << shift
        corners.append((lon, lat))
    return corners
