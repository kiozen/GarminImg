"""Synthetic GeoTIFFs for the conformance tests. No map data: a deterministic pattern, no tile single coloured unless
painted so on purpose."""
import numpy as np
from osgeo import gdal, osr

gdal.UseExceptions()
osr.UseExceptions()


def pattern(width, height, phase=0):
    y, x = np.mgrid[0:height, 0:width]
    return ((x * 7 + y * 13 + phase) % 251).astype(np.uint8)


def make(path, width, height, lon, lat, pixel, kind='palette', epsg=4326, blank_tiles=(), sparse=False):
    """GeoTIFF with its top left corner at lon/lat (degrees).

    kind: 'palette', 'gray', 'rgb', or 'noise' (RGB, each sample 0 or 255 at random: the largest JPEGs).
    pixel: pixel size in degrees (EPSG:4326) or metres (EPSG:3857).
    blank_tiles: (column, row) of 256 px tiles painted in one colour. sparse: write no pixels at all.
    """
    bands = 3 if kind in ('rgb', 'noise') else 1
    opts = ['SPARSE_OK=TRUE', 'TILED=YES'] if sparse else []
    ds = gdal.GetDriverByName('GTiff').Create(path, width, height, bands, gdal.GDT_Byte, opts)
    srs = osr.SpatialReference()
    srs.ImportFromEPSG(epsg)
    if epsg == 4326:
        x0, y0 = lon, lat
    else:
        tr = osr.CoordinateTransformation(_wgs84(), srs)
        x0, y0, _ = tr.TransformPoint(lon, lat)
    ds.SetGeoTransform((x0, pixel, 0, y0, 0, -pixel))
    ds.SetProjection(srs.ExportToWkt())
    if kind == 'palette':
        ct = gdal.ColorTable()
        for i in range(256):
            ct.SetColorEntry(i, (i, 255 - i, (i * 3) % 256, 255))
        ds.GetRasterBand(1).SetRasterColorTable(ct)
        ds.GetRasterBand(1).SetRasterColorInterpretation(gdal.GCI_PaletteIndex)
    elif kind == 'gray':
        ds.GetRasterBand(1).SetRasterColorInterpretation(gdal.GCI_GrayIndex)
    else:
        for b, ci in zip((1, 2, 3), (gdal.GCI_RedBand, gdal.GCI_GreenBand, gdal.GCI_BlueBand)):
            ds.GetRasterBand(b).SetRasterColorInterpretation(ci)
    if not sparse:
        rng = np.random.default_rng(1)
        for b in range(1, bands + 1):
            if kind == 'noise':
                data = rng.integers(0, 2, (height, width), dtype=np.uint8) * 255
            else:
                data = pattern(width, height, 40 * b)
            for c, r in blank_tiles:
                data[r * 256:(r + 1) * 256, c * 256:(c + 1) * 256] = 0
            ds.GetRasterBand(b).WriteArray(data)
    ds.FlushCache()
    ds = None


def _wgs84():
    s = osr.SpatialReference()
    s.ImportFromEPSG(4326)
    s.SetAxisMappingStrategy(osr.OAMS_TRADITIONAL_GIS_ORDER)
    return s


def pixel_to_lonlat(path):
    """Function (px, py) -> (lon, lat) in degrees for the raster at path."""
    ds = gdal.Open(path)
    gt = ds.GetGeoTransform()
    src = osr.SpatialReference()
    src.ImportFromWkt(ds.GetProjection())
    src.SetAxisMappingStrategy(osr.OAMS_TRADITIONAL_GIS_ORDER)
    tr = osr.CoordinateTransformation(src, _wgs84())

    def f(px, py):
        x = gt[0] + px * gt[1] + py * gt[2]
        y = gt[3] + px * gt[4] + py * gt[5]
        lon, lat, _ = tr.TransformPoint(x, y)
        return lon, lat

    return f


def gradient_value(x, width):
    """Value of the gradient at column x: 40 at the left edge to 255 at the right, never black."""
    return 40 + x * 215 / (width - 1)


def make_gradient(path, width, height, lon, lat, pixel, epsg, kind='rgb', transparent=None):
    """GeoTIFF whose colours encode the position: red (palette and gray: all channels) = gradient_value(x),
    for 'rgb' green = gradient_value(y), blue 255. transparent(x, y) -> bool array: those pixels get alpha 0 ('rgb')
    or the NoData index 0 ('palette')."""
    y, x = np.mgrid[0:height, 0:width]
    red = np.round(gradient_value(x, width)).astype(np.uint8)
    hole = transparent(x, y) if transparent else np.zeros((height, width), bool)
    if kind == 'rgb':
        bands = [red, np.round(gradient_value(y, height)).astype(np.uint8), np.full((height, width), 255, np.uint8),
                 np.where(hole, 0, 255).astype(np.uint8)]
    else:
        bands = [np.where(hole, 0, red).astype(np.uint8)]
    ds = gdal.GetDriverByName('GTiff').Create(path, width, height, len(bands), gdal.GDT_Byte)
    srs = osr.SpatialReference()
    srs.ImportFromEPSG(epsg)
    srs.SetAxisMappingStrategy(osr.OAMS_TRADITIONAL_GIS_ORDER)
    if epsg == 4326:
        x0, y0 = lon, lat
    else:
        x0, y0, _ = osr.CoordinateTransformation(_wgs84(), srs).TransformPoint(lon, lat)
    ds.SetGeoTransform((x0, pixel, 0, y0, 0, -pixel))
    ds.SetProjection(srs.ExportToWkt())
    if kind == 'rgb':
        for b, ci in enumerate((gdal.GCI_RedBand, gdal.GCI_GreenBand, gdal.GCI_BlueBand, gdal.GCI_AlphaBand)):
            ds.GetRasterBand(b + 1).SetRasterColorInterpretation(ci)
    elif kind == 'palette':
        ct = gdal.ColorTable()
        for i in range(256):
            ct.SetColorEntry(i, (i, i, i, 255))
        ds.GetRasterBand(1).SetRasterColorTable(ct)
        ds.GetRasterBand(1).SetRasterColorInterpretation(gdal.GCI_PaletteIndex)
        ds.GetRasterBand(1).SetNoDataValue(0)
    else:
        ds.GetRasterBand(1).SetRasterColorInterpretation(gdal.GCI_GrayIndex)
    for b, data in enumerate(bands):
        ds.GetRasterBand(b + 1).WriteArray(data)
    ds.FlushCache()
    ds = None


def lonlat_to_pixel(path):
    """Function (lon, lat) -> (px, py) in the raster at path."""
    ds = gdal.Open(path)
    gt = ds.GetGeoTransform()
    dst = osr.SpatialReference()
    dst.ImportFromWkt(ds.GetProjection())
    dst.SetAxisMappingStrategy(osr.OAMS_TRADITIONAL_GIS_ORDER)
    tr = osr.CoordinateTransformation(_wgs84(), dst)

    def f(lon, lat):
        x, y, _ = tr.TransformPoint(lon, lat)
        return (x - gt[0]) / gt[1], (y - gt[3]) / gt[5]

    return f
