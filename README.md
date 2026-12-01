# GarminImg

Raster maps in Garmin IMG files:

- `encodeimg` turns a georeferenced raster into an IMG of JPEG tiles for Garmin devices.
- `decodeimg` prints the structure of an IMG and exports its raster tiles as GeoTIFF.

The file format is described in [RASTER_IMG.md](RASTER_IMG.md).

## Build

Needs CMake 3.20 or later, a C++20 compiler, GDAL (with the JPEG and MEM drivers) and PROJ.

```sh
cmake -S . -B build -G Ninja
ninja -C build
```

The tools are written to `build/bin/`.

## encodeimg

```sh
encodeimg [options] <raster>
```

The raster is any file GDAL reads, either

- one 8 bit band with a colour table or gray values, or
- red, green, blue and optionally alpha bands (other bands are ignored).

A raster in a projection other than EPSG:4326 or EPSG:3857 is reprojected to EPSG:3857 (cubic resampling, a
colour table expanded to RGBA first). The raster is cut into subfiles of 5120 × 5120 px, at most 1000, and those into
tiles of 256 × 256 px. Each tile is cut to the pixels with map; pixels without map (outside the raster, NoData,
alpha 0) are black. Tiles of a single colour are left out.

| Option | Meaning | Default |
|---|---|---|
| `-o`, `--output <file>` | IMG file to write; an existing one is replaced | required |
| `-j <threads>` | subfiles encoded in parallel; `1` runs single threaded | one per CPU core |
| `--tmpdir <dir>` | existing folder for the working folder `<raster name>_XXXXXX` | the system's temp folder |
| `--keep` | keep the working folder (subfiles and MPS file) | |
| `-h`, `--help` | show the help | |
| `-v`, `--version` | show the version | |

Map options take their value as `--option=value` or `--option value`; text is stored in codepage 1252.

| Option | Meaning | Default |
|---|---|---|
| `-n`, `--mapname <number>` | map ID of the first subfile, 8 digits; the next subfiles count up | longitude 3, latitude 2 and running number 3 digits |
| `--description <text>` | map name shown in the device's map list, at most 50 characters | the raster's file name, cut to 50 characters |
| `--family-id <number>` | family ID, 1 to 65535 | `2300` |
| `--product-id <number>` | product ID within the family, 1 to 65535 | `1` |
| `--family-name <text>` | family name | the description |
| `--series-name <text>` | series name | the description |
| `--area-name <text>` | area name | empty |
| `--copyright-message <text>` | copyright message | none |
| `--draw-priority <number>` | 0 to 255; maps with higher values are drawn on top | `20` |

Example:

```sh
build/bin/encodeimg --mapname=55500001 --description="Riesengebirge" --family-id=5550 -o riesengebirge.img riesengebirge.tif
```

To use the map on a device, copy the IMG into the device's `Garmin` folder.

## decodeimg

```sh
decodeimg [options] <file.img>
```

Prints the IMG's headers, FAT, map levels and subdivisions. Then it writes one GeoTIFF per subfile and
resolution into the current folder, `<img name>_<n>/<subfile>.tif`, where `n` counts the resolutions found. Last,
it lists the raster records of the most detailed level with their decoded outlines.

| Option | Meaning | Default |
|---|---|---|
| `-j <threads>` | subfiles exported in parallel; `1` runs single threaded | one per CPU core |
| `--d-scale <scale>` | tiles whose pixel sizes differ by less (degrees, \|dx\| + \|dy\|) share a resolution | `0.00001` |
| `--dry-run` | read and print everything, write no GeoTIFF | |
| `--allow-empty` | export tiles of a single colour too | |
| `-h`, `--help` | show the help | |
| `-v`, `--version` | show the version | |

## Tests

```sh
ctest --test-dir build
```

runs `tests/conformance/test_format.py`. It encodes synthetic rasters with `encodeimg`, reads each IMG with an
independent parser and checks it rule by rule against [RASTER_IMG.md](RASTER_IMG.md). It needs Python 3 with
the GDAL bindings and numpy.

`tools/test/build.sh` builds `enctest`, unit tests linked against the encoder's object files; the script's header
says how to run it.

## Tools

`tools/analysis/` holds Python scripts that dump IMG and GMP files: subfile headers, FAT, raster records and tiles,
decoded outlines.

## License

GPL v3 or later, see [LICENSE](LICENSE).
