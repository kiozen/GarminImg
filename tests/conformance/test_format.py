"""Conformance tests: encode synthetic rasters with encodeimg and check the IMG against RASTER_IMG.md.

usage: python3 -I test_format.py [unittest options]
The encoder is taken from $ENCODEIMG, else ../../build/bin/encodeimg relative to this file.
"""
import math
import os
import subprocess
import sys
import tempfile
import unittest

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.dont_write_bytecode = True  # no __pycache__ in the source tree

import imglib  # noqa: E402
import rasters  # noqa: E402

ENCODER = os.environ.get('ENCODEIMG', os.path.join(HERE, '..', '..', 'build', 'bin', 'encodeimg'))
SUPER = 5120  # subfile size in px
TILE = 256

# name: (width, height, lon, lat, pixel, kind, epsg, blank_tiles)
SCENARIOS = {
    'palette_64': (2048, 2048, 15.49, 50.83, 3.15e-5, 'palette', 4326, ()),
    'gray_partial_edges': (1002, 770, 7.3, 46.1, 4.0e-5, 'gray', 4326, ()),
    'rgb_mercator_west_south': (900, 600, -3.71, -12.55, 3.5, 'rgb', 3857, ()),
    'tiles_255': (4096, 4096, 11.0, 47.0, 2.0e-5, 'palette', 4326, ((0, 15),)),
    'tiles_256': (4096, 4096, 11.0, 47.0, 2.0e-5, 'palette', 4326, ()),
    'tiles_257': (4352, 4096, 11.0, 47.0, 2.0e-5, 'palette', 4326, tuple((c, 15) for c in range(15))),
    'two_subfiles_one_empty': (5632, 256, 9.5, 48.2, 3.0e-5, 'palette', 4326, ((20, 0), (21, 0))),
    'three_subfiles': (10752, 300, 9.5, 48.2, 3.0e-5, 'palette', 4326, ()),
    'noise_multipart_fat': (5120, 5120, 13.2, 52.4, 1.0e-5, 'noise', 4326, ()),
}

_WORK = None
_RESULTS = {}


def setUpModule():
    global _WORK
    if not os.access(ENCODER, os.X_OK):
        raise unittest.SkipTest('encoder not found: ' + ENCODER)
    _WORK = tempfile.TemporaryDirectory(prefix='gimg-conformance-')


def tearDownModule():
    if _WORK:
        _WORK.cleanup()


def encode(name):
    """Encode scenario name once; returns dict with paths, the parsed IMG and the expected layout."""
    if name in _RESULTS:
        return _RESULTS[name]
    width, height, lon, lat, pixel, kind, epsg, blank = SCENARIOS[name]
    d = os.path.join(_WORK.name, name)
    os.makedirs(os.path.join(d, 'tmp'))
    tif = os.path.join(d, name + '.tif')
    rasters.make(tif, width, height, lon, lat, pixel, kind, epsg, blank)
    run = subprocess.run([ENCODER, '--tmpdir', os.path.join(d, 'tmp'), '-o', os.path.join(d, 'test.img'), tif], cwd=d,
                         capture_output=True, text=True)
    if run.returncode != 0:
        raise AssertionError('encoder failed on %s: %s' % (name, run.stderr))
    res = dict(tif=tif, img=imglib.Img(os.path.join(d, 'test.img')), layout=layout(tif, width, height, set(blank)))
    _RESULTS[name] = res
    return res


def layout(tif, width, height, blank):
    """Expected subfiles and tiles, as the encoder cuts the raster."""
    p2l = rasters.pixel_to_lonlat(tif)
    lon0, lat0 = p2l(0, 0)
    prefix = '%03d%02d' % (abs(math.floor(lon0)), abs(math.floor(lat0)))
    subfiles = []
    counter = 0
    for yoff in range(0, height, SUPER):
        for xoff in range(0, width, SUPER):
            xs, ys = min(SUPER, width - xoff), min(SUPER, height - yoff)
            nw, se = p2l(xoff, yoff), p2l(xoff + xs, yoff + ys)
            tiles = []
            for j in range(math.ceil(ys / TILE)):
                for i in range(math.ceil(xs / TILE)):
                    x, y = xoff + i * TILE, yoff + j * TILE
                    w, h = min(TILE, xs - i * TILE) & ~3, min(TILE, ys - j * TILE)
                    if (x // TILE, y // TILE) in blank:
                        continue
                    tnw, tse = p2l(x, y), p2l(x + w, y + h)
                    tiles.append(dict(w=w, h=h, north=tnw[1], west=tnw[0], south=tse[1], east=tse[0]))
            subfiles.append(dict(name='%s%03d' % (prefix, counter), north=nw[1], west=nw[0], south=se[1], east=se[0],
                                 tiles=tiles))
            counter += 1
    return [s for s in subfiles if s['tiles']]


def mu(deg):
    return imglib.deg_to_map_unit(deg)


class Base(unittest.TestCase):
    def each(self):
        """(scenario, result, expected subfile, Gmp) for every subfile of every scenario."""
        out = []
        for name in SCENARIOS:
            res = encode(name)
            img = res['img']
            for exp in res['layout']:
                key = exp['name'] + '.GMP'
                self.assertIn(key, dict(img.files), name)
                out.append((name, res, exp, imglib.Gmp(img.file_data(key))))
        return out


# ---------------------------------------------------------------- container

class Container(Base):
    def test_files(self):
        """One GMP per subfile with tiles, named lon(3) lat(2) number(3); empty subfiles dropped; one MPS."""
        for name in SCENARIOS:
            res = encode(name)
            with self.subTest(scenario=name):
                gmps = res['img'].names('GMP')
                self.assertEqual(gmps, [s['name'] + '.GMP' for s in res['layout']])
                self.assertEqual(len(res['img'].names('MPS')), 1)

    def test_fat(self):
        for name in SCENARIOS:
            img = encode(name)['img']
            with self.subTest(scenario=name):
                hdr = img.entries[0]
                self.assertEqual(hdr.special, 3)
                self.assertEqual(hdr.name, ' ' * 8)
                self.assertEqual(hdr.size, img.fat_start + len(img.entries) * 512)
                seen = []
                for key, parts in img.files:
                    blocks = img.file_blocks(parts)
                    self.assertRegex(parts[0].name, r'^[0-9A-F]{8}$')
                    self.assertEqual(len(parts), max(1, math.ceil(len(blocks) / 240)), key)
                    self.assertEqual(len(blocks), math.ceil(parts[0].size / img.blocksize), key)
                    for i, p in enumerate(parts):
                        self.assertEqual(p.part, i, key)
                        self.assertEqual(p.special, 0, key)
                        self.assertEqual(p.size, parts[0].size if i == 0 else 0, key)
                        self.assertEqual(p.zero, bytes(13), key)
                    seen += blocks
                if name == 'noise_multipart_fat':
                    self.assertGreater(max(len(parts) for _, parts in img.files), 1,
                                       'the noise GMP stays below 240 blocks, so no file needs several FAT entries: '
                                       'the scenario no longer tests multi-part entries and needs larger JPEGs')
                hdr_blocks = hdr.used_blocks
                self.assertEqual(sorted(hdr_blocks + seen), list(range(len(hdr_blocks) + len(seen))))
                self.assertEqual(len(img.data), (len(hdr_blocks) + len(seen)) * img.blocksize)
                self.assertLessEqual(len(hdr_blocks) + len(seen), 0xFFFE)

    def test_mps(self):
        for name in SCENARIOS:
            img = encode(name)['img']
            with self.subTest(scenario=name):
                blocks, end = imglib.parse_mps(img.file_data(img.names('MPS')[0]))
                self.assertEqual(end, len(img.file_data(img.names('MPS')[0])))
                gmps = img.names('GMP')
                types = [t for t, _ in blocks]
                self.assertEqual(types, [0x4C] * len(gmps) + [0x46, 0x56])
                for (t, body), key in zip(blocks, gmps):
                    m = imglib.parse_map_block(body)
                    self.assertEqual(m['number'], int(key[:8]))
                    self.assertEqual(m['hex'], int(key[:8]))
                    self.assertEqual(m['trailing'], 0)
                self.assertEqual(blocks[-1][1][-1:], b'\0')


# ---------------------------------------------------------------- GMP headers

class Headers(Base):
    def test_common_headers(self):
        for name, res, exp, g in self.each():
            with self.subTest(scenario=name, subfile=exp['name']):
                for off, sig, length in ((0, b'GARMIN GMP', 0x35), (g.tre, b'GARMIN TRE', 0xD3),
                                         (g.rgn, b'GARMIN RGN', 0x7D), (g.lbl, b'GARMIN LBL', 0x200)):
                    h = imglib.common_header(g.d, off)
                    self.assertEqual(h['signature'], sig)
                    self.assertEqual(h['length'], length, sig)
                    self.assertEqual((h['one'], h['lock']), (1, 0), sig)
                    self.assertTrue(1 <= h['month'] <= 12 and 1 <= h['day'] <= 31 and h['year'] >= 2020, sig)
                self.assertEqual(imglib.u32(g.d, 0x15), 0)
                self.assertEqual((g.net, g.nod, g.dem, g.mar), (0, 0, 0, 0))

    def test_sections_inside_gmp(self):
        for name, res, exp, g in self.each():
            with self.subTest(scenario=name, subfile=exp['name']):
                for sec in (g.tre1, g.tre2, g.tre3[:2], g.tre7[:2], g.tre8[:2], g.rgn1, g.rgn2, g.lbl1, g.lbl12,
                            g.lbl28[:2], g.lbl29):
                    self.assertLessEqual(sec[0] + sec[1], len(g.d))

    def test_map_id_and_key(self):
        for name, res, exp, g in self.each():
            with self.subTest(scenario=name, subfile=exp['name']):
                self.assertEqual(g.map_id, int(exp['name']))
                self.assertEqual(g.map_id2, int(exp['name']))
                self.assertEqual(g.key, imglib.tre_key(g.map_id, g.tre_len))


# ---------------------------------------------------------------- TRE

class Tre(Base):
    def test_bounds(self):
        for name, res, exp, g in self.each():
            with self.subTest(scenario=name, subfile=exp['name']):
                for side in ('north', 'east', 'south', 'west'):
                    self.assertAlmostEqual(g.bounds[side], mu(exp[side]), delta=1, msg=side)

    def test_levels(self):
        for name, res, exp, g in self.each():
            with self.subTest(scenario=name, subfile=exp['name']):
                self.assertEqual([(lv['zoom'], lv['bits'], lv['count'], lv['inherited']) for lv in g.levels],
                                 [(3, 21, 1, True), (2, 22, 1, False), (1, 23, 1, False), (0, 24, 1, False)])

    def test_subdivisions(self):
        for name, res, exp, g in self.each():
            with self.subTest(scenario=name, subfile=exp['name']):
                mn = dict(lon=g.bounds['west'], lat=g.bounds['south'])
                mx = dict(lon=g.bounds['east'], lat=g.bounds['north'])
                for i, sd in enumerate(g.subdivs):
                    mask = (1 << sd['shift']) - 1
                    for axis, size in (('lon', 'width'), ('lat', 'height')):
                        centre = (imglib.trunc_div2(mn[axis] + mx[axis]) + mask) & ~mask
                        self.assertEqual(sd[axis], centre, (i, axis))
                        self.assertEqual(sd[size], ((2 * (centre - mn[axis]) + 1) // 2 + mask) >> sd['shift'], (i, size))
                    self.assertTrue(sd['last'], i)
                    self.assertEqual(sd['rgn'], 0, i)
                    self.assertEqual(sd['flags'], 0, i)
                    self.assertEqual(sd['next'], i + 2 if i + 1 < len(g.subdivs) else None, i)

    def test_tre2_final_record(self):
        for name, res, exp, g in self.each():
            with self.subTest(scenario=name, subfile=exp['name']):
                self.assertEqual(g.tre2_end + 4, g.tre2[0] + g.tre2[1])
                self.assertEqual(g.tre2_final, g.rgn1[1])

    def test_tre7(self):
        for name, res, exp, g in self.each():
            with self.subTest(scenario=name, subfile=exp['name']):
                self.assertEqual(g.tre7[2], 5)
                self.assertEqual(g.tre7_magic, 0x481)
                recs = g.tre7_records
                self.assertEqual(len(recs), len(g.subdivs) + 1)
                self.assertEqual([r['kinds'] for r in recs], [1] * len(g.subdivs) + [0])
                offs = [r['offset'] for r in recs]
                self.assertEqual(offs, sorted(offs))
                self.assertEqual(offs[0], 0)
                self.assertEqual(offs[-1], g.rgn2[1])

    def test_tre8(self):
        for name, res, exp, g in self.each():
            with self.subTest(scenario=name, subfile=exp['name']):
                self.assertEqual(g.tre8[2], 3)
                self.assertEqual(g.tre8_records, [bytes([0x06, 0x02, 0x13])])
                self.assertEqual(g.ext_type_counts, (0, 1, 0))

    def test_copyrights(self):
        for name, res, exp, g in self.each():
            with self.subTest(scenario=name, subfile=exp['name']):
                self.assertEqual(g.tre3[2], 3)
                self.assertTrue(g.copyright_labels)
                for off in g.copyright_labels:
                    self.assertIn(off, g.labels)
                    self.assertTrue(g.labels[off])


# ---------------------------------------------------------------- RGN

class Rgn(Base):
    def test_rgn_header(self):
        for name, res, exp, g in self.each():
            with self.subTest(scenario=name, subfile=exp['name']):
                self.assertEqual(g.rgn1[1], 0)
                self.assertEqual(g.rgn3[1], 0)
                self.assertEqual(g.rgn4[1], 0)
                self.assertEqual(g.rgn_unused[1], 0)

    def test_tiles_per_level(self):
        """Top level empty; every tile exactly once in each of the levels 2, 1, 0, in LBL28 order."""
        for name, res, exp, g in self.each():
            with self.subTest(scenario=name, subfile=exp['name']):
                n = len(exp['tiles'])
                self.assertEqual(len(g.jpeg_offsets), n)
                self.assertEqual(g.records[0], [])
                for level in (1, 2, 3):
                    self.assertEqual([r.index for r in g.records[level]], list(range(n)), level)

    def test_record_fields(self):
        for name, res, exp, g in self.each():
            with self.subTest(scenario=name, subfile=exp['name']):
                n = len(exp['tiles'])
                for level in (1, 2, 3):
                    for r in g.records[level]:
                        self.assertEqual(r.type, 0x06)
                        self.assertEqual(r.subtype & 0x1F, 0x13)
                        self.assertTrue(r.subtype & 0x80)
                        self.assertEqual(r.extra, 0xE0)
                        self.assertEqual(bool(r.subtype & 0x20), r.label is not None)
                        if r.label is not None:
                            self.assertIn(r.label, g.labels)
                        self.assertEqual(r.blen_bytes, 1 if (r.blen << 1 | 1) < 0x100 else 2)

    def test_index_width(self):
        """1 byte (0x2B) for up to 256 tiles in the subfile, else 2 bytes (0x2D)."""
        for name, res, exp, g in self.each():
            with self.subTest(scenario=name, subfile=exp['name']):
                n = len(exp['tiles'])
                codes = {r.code for level in (1, 2, 3) for r in g.records[level]}
                self.assertEqual(codes, {0x2B} if n <= 256 else {0x2D}, n)

    def test_tile_corners(self):
        for name, res, exp, g in self.each():
            with self.subTest(scenario=name, subfile=exp['name']):
                for level in (1, 2, 3):
                    for r in g.records[level]:
                        t = exp['tiles'][r.index]
                        for side in ('north', 'east', 'south', 'west'):
                            got = getattr(r, side)
                            self.assertEqual(got & 0xFF, 0, side)
                            self.assertAlmostEqual(got >> 8, mu(t[side]), delta=1, msg=(r.index, side))

    def test_outline(self):
        """Outline: SW, SE, NE, NW, at the level's resolution, on the tile corners."""
        for name, res, exp, g in self.each():
            with self.subTest(scenario=name, subfile=exp['name']):
                for level in (1, 2, 3):
                    sd = g.subdivs[level]
                    shift = sd['shift']
                    for r in g.records[level]:
                        pts = imglib.decode_outline(r.base, r.bits, shift, sd['lon'] + (r.dlon << shift),
                                                    sd['lat'] + (r.dlat << shift))
                        w, e, s, n = r.west >> 8, r.east >> 8, r.south >> 8, r.north >> 8
                        expected = [(w, s), (e, s), (e, n), (w, n)]
                        self.assertEqual(len(pts), 4, r.index)
                        for (x, y), (ex, ey) in zip(pts, expected):
                            self.assertLessEqual(abs(x - ex), 1 << shift, (level, r.index))
                            self.assertLessEqual(abs(y - ey), 1 << shift, (level, r.index))


# ---------------------------------------------------------------- LBL

class Lbl(Base):
    def test_lbl_header(self):
        for name, res, exp, g in self.each():
            with self.subTest(scenario=name, subfile=exp['name']):
                self.assertEqual(g.lbl_mult, 0)
                self.assertEqual(g.lbl_coding, 9)
                self.assertEqual(g.codepage, 1252)
                self.assertEqual(g.sort_id, bytes([0x07, 0x00, 0x02, 0x80]))
                o, n = g.lbl12
                self.assertTrue(g.d[o:o + n].startswith(b'Western European'))
                self.assertEqual(g.lbl28[2], 4)

    def test_labels(self):
        for name, res, exp, g in self.each():
            with self.subTest(scenario=name, subfile=exp['name']):
                self.assertEqual(g.labels[0], b'')
                self.assertIn(b'Raster Map', g.labels.values())

    def test_jpegs(self):
        """LBL28 offsets point to the JPEGs in LBL29; sizes and pixel dimensions match the records."""
        for name, res, exp, g in self.each():
            with self.subTest(scenario=name, subfile=exp['name']):
                offs = g.jpeg_offsets
                ends = offs[1:] + [g.lbl29[1]]
                self.assertEqual(offs, sorted(offs))
                self.assertEqual(offs[0], 0)
                sizes = [e - o for o, e in zip(offs, ends)]
                for r in g.records[3]:
                    self.assertEqual(r.size, sizes[r.index], r.index)
                    j = g.jpeg(r.index, r.size)
                    self.assertEqual(j[:2], b'\xff\xd8', r.index)
                    t = exp['tiles'][r.index]
                    self.assertEqual(imglib.jpeg_size(j), (t['w'], t['h']), r.index)


# ---------------------------------------------------------------- limits

class Limits(unittest.TestCase):
    def test_too_many_subfiles(self):
        d = os.path.join(_WORK.name, 'too_many')
        os.makedirs(os.path.join(d, 'tmp'))
        tif = os.path.join(d, 'huge.tif')
        rasters.make(tif, 33 * SUPER, 32 * SUPER, 10.0, 50.0, 1e-5, 'palette', 4326, sparse=True)
        run = subprocess.run([ENCODER, '--tmpdir', os.path.join(d, 'tmp'), '-o', os.path.join(d, 'test.img'), tif],
                             cwd=d, capture_output=True, text=True, timeout=60)
        self.assertNotEqual(run.returncode, 0)
        self.assertIn('at most 1000', run.stderr + run.stdout)
        self.assertFalse(os.path.exists(os.path.join(d, 'test.img')))


# ---------------------------------------------------------------- map options

class MapOptions(unittest.TestCase):
    """Map ID, names, IDs, copyright and draw priority given on the command line."""
    OPTIONS = ['--mapname=12345678', '--description', 'Grüne Karte', '--family-id=4711', '--product-id', '7',
               '--family-name=Familie', '--series-name=Serie', '--area-name=Gebiet',
               '--copyright-message=© Ich', '--draw-priority=31']

    @classmethod
    def setUpClass(cls):
        cls.dir = os.path.join(_WORK.name, 'map_options')
        os.makedirs(os.path.join(cls.dir, 'tmp'))
        # three subfiles wide, the middle one blank: map IDs are counted per subfile, blank ones included
        cls.tif = os.path.join(cls.dir, 'map.tif')
        blank = tuple((c, 0) for c in range(20, 40))
        rasters.make(cls.tif, 3 * SUPER, 256, 9.5, 48.2, 3.0e-5, 'palette', 4326, blank)
        run = cls.run_encoder(cls.OPTIONS)
        if run.returncode != 0:
            raise AssertionError('encoder failed: ' + run.stderr)
        cls.img = imglib.Img(os.path.join(cls.dir, 'test.img'))

    @classmethod
    def run_encoder(cls, options):
        # a later -o in options wins
        return subprocess.run([ENCODER, '--tmpdir', os.path.join(cls.dir, 'tmp'), '-o', os.path.join(cls.dir, 'test.img')] +
                              options + [cls.tif], cwd=cls.dir, capture_output=True, text=True)

    def test_map_ids(self):
        self.assertEqual(self.img.names('GMP'), ['12345678.GMP', '12345680.GMP'])
        for key in self.img.names('GMP'):
            g = imglib.Gmp(self.img.file_data(key))
            self.assertEqual((g.map_id, g.map_id2), (int(key[:8]), int(key[:8])))
            self.assertEqual(g.key, imglib.tre_key(g.map_id, g.tre_len))

    def test_mps(self):
        blocks, _ = imglib.parse_mps(self.img.file_data(self.img.names('MPS')[0]))
        self.assertEqual([t for t, _ in blocks], [0x4C, 0x4C, 0x46, 0x56])
        for (_, body), number in zip(blocks, (12345678, 12345680)):
            m = imglib.parse_map_block(body)
            self.assertEqual((m['product'], m['family'], m['number'], m['hex']), (7, 4711, number, number))
            self.assertEqual((m['series'], m['description'], m['area']), (b'Serie', 'Grüne Karte'.encode('cp1252'),
                                                                            b'Gebiet'))
            self.assertEqual(m['trailing'], 0)
        self.assertEqual(blocks[2][1], bytes([7, 0, 0x67, 0x12]) + b'Familie\0')
        self.assertEqual(blocks[3][1], b'Familie\0\0')

    def test_gmp(self):
        for key in self.img.names('GMP'):
            g = imglib.Gmp(self.img.file_data(key))
            self.assertEqual(g.draw_priority, 31)
            self.assertIn('© Ich'.encode('cp1252'), [g.labels[o] for o in g.copyright_labels])

    def test_img_description(self):
        self.assertEqual(self.img.description, 'Grüne Karte'.encode('cp1252'))

    def test_defaults(self):
        """Without the options: the description is the raster's file name, the names follow it; family 2300,
        product 1, priority 20; no copyright but the encoder's own."""
        img = encode('two_subfiles_one_empty')['img']
        name = b'two_subfiles_one_empty'
        blocks, _ = imglib.parse_mps(img.file_data(img.names('MPS')[0]))
        m = imglib.parse_map_block(blocks[0][1])
        self.assertEqual((m['product'], m['family']), (1, 2300))
        self.assertEqual((m['series'], m['description'], m['area']), (name, name, b''))
        self.assertEqual(blocks[-2][1][4:], name + b'\0')
        self.assertEqual(blocks[-1][1], name + b'\0\0')
        self.assertEqual(img.description, name)
        g = imglib.Gmp(img.file_data(img.names('GMP')[0]))
        self.assertEqual(g.draw_priority, 20)
        labels = [g.labels[o] for o in g.copyright_labels]
        self.assertEqual(len(labels), 1, labels)
        self.assertTrue(labels[0].startswith(b'Created by '), labels)

    def test_long_file_name(self):
        """A file name over 50 characters is cut for the description."""
        d = os.path.join(self.dir, 'long')
        os.makedirs(os.path.join(d, 'tmp'), exist_ok=True)
        tif = os.path.join(d, 'x' * 60 + '.tif')
        rasters.make(tif, 256, 256, 9.5, 48.2, 3.0e-5, 'palette', 4326)
        out = os.path.join(d, 'long.img')
        run = subprocess.run([ENCODER, '--tmpdir', os.path.join(d, 'tmp'), '-o', out, tif], capture_output=True,
                             text=True)
        self.assertEqual(run.returncode, 0, run.stderr)
        self.assertEqual(imglib.Img(out).description, b'x' * 50)

    def test_output_required(self):
        run = subprocess.run([ENCODER, '--tmpdir', os.path.join(self.dir, 'tmp'), self.tif], cwd=self.dir,
                             capture_output=True, text=True)
        self.assertNotEqual(run.returncode, 0)
        self.assertIn('No IMG file given', run.stderr)

    def test_rejected(self):
        for options, message in ((['--mapname=1234567'], '8 digits'), (['-n', '1234567a'], '8 digits'),
                                 (['--mapname=99999999'], 'exceed 99999999'),
                                 (['--family-id=0'], '1 to 65535'), (['--product-id=65536'], '1 to 65535'),
                                 (['--draw-priority=256'], '0 to 255'), (['--description=' + 'x' * 51], '1 to 50'),
                                 (['--area-name=' + 'x' * 256], 'at most 255'), (['--name=x'], 'Unknown option')):
            with self.subTest(options=options):
                out = os.path.join(self.dir, 'rejected.img')
                run = self.run_encoder(options + ['-o', out])
                self.assertNotEqual(run.returncode, 0)
                self.assertIn(message, run.stderr + run.stdout)
                self.assertFalse(os.path.exists(out))


# ---------------------------------------------------------------- input projections and transparency

class Input(unittest.TestCase):
    """Rasters in other projections are reprojected; pixels without map are black; tiles are cut to the map.

    The rasters' colours encode the position (rasters.make_gradient), so every tile pixel is checked against the
    source pixel at the same longitude and latitude."""
    # name: (width, height, lon, lat, pixel, epsg, kind, transparent)
    CASES = {
        # transverse projections: the map's border runs diagonally through the tiles
        'utm_rgb': (900, 700, 17.8, 50.9, 12.0, 32633, 'rgb', None),
        'gk_palette_nodata': (800, 600, 11.4, 48.2, 15.0, 31468, 'palette',
                              lambda x, y: (x - 400) ** 2 + (y - 300) ** 2 < 60 ** 2),
        'utm_gray': (700, 500, 13.5, 47.4, 20.0, 32632, 'gray', None),
        'etrs89_longlat': (600, 400, 10.1, 52.3, 4.0e-5, 4258, 'rgb', None),
        # read as it is: a transparent triangle top left and one fully transparent tile (column 2, row 0)
        'wgs84_alpha': (1000, 700, 9.2, 49.1, 3.0e-5, 4326, 'rgb',
                        lambda x, y: (x + y < 300) | ((x >= 512) & (x < 768) & (y < 256))),
    }

    @classmethod
    def setUpClass(cls):
        cls.results = {}
        for name, (w, h, lon, lat, pixel, epsg, kind, transparent) in cls.CASES.items():
            d = os.path.join(_WORK.name, 'input_' + name)
            os.makedirs(os.path.join(d, 'tmp'))
            tif = os.path.join(d, name + '.tif')
            rasters.make_gradient(tif, w, h, lon, lat, pixel, epsg, kind, transparent)
            run = subprocess.run([ENCODER, '--tmpdir', os.path.join(d, 'tmp'), '-o', os.path.join(d, 'test.img'), tif],
                                 cwd=d, capture_output=True,
                                 text=True)
            cls.results[name] = (run, tif, os.path.join(d, 'test.img'))

    def tiles(self, name):
        """(record, RGB array) of every tile on the most detailed level."""
        from osgeo import gdal
        run, tif, path = self.results[name]
        self.assertEqual(run.returncode, 0, run.stderr)
        img = imglib.Img(path)
        out = []
        for key in img.names('GMP'):
            g = imglib.Gmp(img.file_data(key))
            for r in g.records[3]:
                mem = '/vsimem/%s_%d.jpg' % (name, r.index)
                gdal.FileFromMemBuffer(mem, bytes(g.jpeg(r.index, r.size)))
                ds = gdal.Open(mem)
                rgb = np.dstack([ds.GetRasterBand(b).ReadAsArray() for b in (1, 2, 3)]).astype(int)
                ds = None
                gdal.Unlink(mem)
                out.append((r, rgb))
        return out

    def test_reprojected(self):
        for name, case in self.CASES.items():
            with self.subTest(case=name):
                run = self.results[name][0]
                self.assertEqual(run.returncode, 0, run.stderr)
                self.assertEqual('Reprojecting' in run.stdout, case[5] not in (4326, 3857), run.stdout)

    def test_pixels(self):
        """Inside the map a tile pixel has the source's colour at its position; outside the map it is black."""
        deg = 360 / 2 ** 32
        for name, (w, h, lon, lat, pixel, epsg, kind, transparent) in self.CASES.items():
            with self.subTest(case=name):
                to_px = rasters.lonlat_to_pixel(self.results[name][1])
                inside = outside = 0
                for r, rgb in self.tiles(name):
                    th, tw = rgb.shape[:2]
                    for fy in (0.02, 0.1, 0.3, 0.5, 0.7, 0.9, 0.98):
                        for fx in (0.02, 0.1, 0.3, 0.5, 0.7, 0.9, 0.98):
                            px, py = int(fx * tw), int(fy * th)
                            plon = r.west * deg + (px + 0.5) / tw * (r.east - r.west) * deg
                            plat = r.north * deg - (py + 0.5) / th * (r.north - r.south) * deg
                            sx, sy = to_px(plon, plat)
                            got = rgb[py, px].tolist()
                            # 8 px (a JPEG block) away from edges: ringing next to black
                            map_px = 8 <= sx < w - 8 and 8 <= sy < h - 8
                            if map_px and transparent is not None:
                                tx, ty = int(sx), int(sy)
                                near = transparent(*np.mgrid[tx - 8:tx + 9, ty - 8:ty + 9])
                                if near.any():
                                    if near.all():
                                        map_px = False
                                    else:
                                        continue  # on the edge of a transparent area
                            elif not (map_px or sx < -8 or sx >= w + 8 or sy < -8 or sy >= h + 8):
                                continue  # on the map's edge
                            if map_px:
                                inside += 1
                                self.assertAlmostEqual(got[0], rasters.gradient_value(sx, w), delta=8,
                                                       msg=(r.index, px, py, got))
                                if kind == 'rgb':
                                    self.assertAlmostEqual(got[1], rasters.gradient_value(sy, h), delta=8,
                                                           msg=(r.index, px, py, got))
                            else:
                                outside += 1
                                self.assertLess(max(got), 16, (r.index, px, py, got))
                self.assertGreater(inside, 0)
                # transverse projections and transparent areas leave pixels without map inside the tiles
                if transparent is not None or epsg in (32632, 32633, 31468):
                    self.assertGreater(outside, 0)

    def test_cropped(self):
        """Tile widths are multiples of 4; a tile's first and last row and its first and last 4 columns hold map."""
        for name in self.CASES:
            with self.subTest(case=name):
                for r, rgb in self.tiles(name):
                    th, tw = rgb.shape[:2]
                    self.assertEqual(tw % 4, 0, r.index)
                    has_map = rgb.max(axis=2) >= 24
                    for part, label in ((has_map[0], 'top'), (has_map[-1], 'bottom'), (has_map[:, :4], 'left'),
                                        (has_map[:, -4:], 'right')):
                        self.assertTrue(part.any(), (r.index, label))

    def test_transparent_tile_left_out(self):
        """In wgs84_alpha the tile at column 2, row 0 is fully transparent: no record covers its centre."""
        run, tif, path = self.results['wgs84_alpha']
        p2l = rasters.pixel_to_lonlat(tif)
        clon, clat = p2l(640, 128)
        deg = 360 / 2 ** 32
        for r, rgb in self.tiles('wgs84_alpha'):
            covers = r.west * deg < clon < r.east * deg and r.south * deg < clat < r.north * deg
            self.assertFalse(covers, r.index)


if __name__ == '__main__':
    unittest.main()
