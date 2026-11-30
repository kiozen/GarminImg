/**********************************************************************************************
    Copyright (C) 2020 Oliver Eichler <oliver.eichler@gmx.de>

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.

**********************************************************************************************/

#include "CGarminDecoder.h"

#include <gdal_priv.h>
#include <ogr_spatialref.h>
#include <stdarg.h>
#include <stdio.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <functional>
#include <iostream>
#include <set>
#include <thread>

#include "CException.h"
#include "CGarminPolygon.h"
#include "CGarminRaster.h"
#include "CGarminStrTbl6.h"
#include "CGarminStrTbl8.h"
#include "CGarminStrTblUtf8.h"

static void seek(std::ifstream& file, uint64_t offset) {
  file.clear();
  file.seekg(offset);
}

template <typename T>
static void readRaw(std::ifstream& file, T& value) {
  file.read(reinterpret_cast<char*>(&value), sizeof(value));
}

/// up to size bytes from the current position
static bytes_t readBytes(std::ifstream& file, uint32_t size) {
  bytes_t data(size);
  file.read(reinterpret_cast<char*>(data.data()), size);
  data.resize(file.gcount());
  return data;
}

static std::ifstream openFile(const std::string& filename) {
  std::ifstream file(filename, std::ios::binary);
  if (!file) {
    throw CException("failed to open file: " + filename);
  }
  return file;
}

[[noreturn]] static void fatal(const char* msg) {
  std::cerr << msg << std::endl;
  std::abort();
}

/// @brief Decode a JPEG to rgb interleaved pixels; a gray JPEG gives three equal channels.
static bool decodeJpeg(const bytes_t& jpeg, uint32_t& w, uint32_t& h, std::vector<uint8_t>& rgb) {
  static std::atomic<int> counter{0};
  const std::string name = "/vsimem/decodeimg_tile_" + std::to_string(counter++) + ".jpg";
  VSILFILE* fp = VSIFileFromMemBuffer(name.c_str(), const_cast<GByte*>(jpeg.data()), jpeg.size(), FALSE);
  if (fp == nullptr) {
    return false;
  }
  VSIFCloseL(fp);

  const char* drivers[] = {"JPEG", nullptr};
  GDALDataset* ds =
      GDALDataset::FromHandle(GDALOpenEx(name.c_str(), GDAL_OF_RASTER | GDAL_OF_READONLY, drivers, nullptr, nullptr));
  bool ok = false;
  if (ds != nullptr) {
    w = ds->GetRasterXSize();
    h = ds->GetRasterYSize();
    int bands[3] = {1, 2, 3};
    if (ds->GetRasterCount() < 3) {
      bands[1] = bands[2] = 1;
    }
    rgb.resize(size_t(w) * h * 3);
    ok = ds->RasterIO(GF_Read, 0, 0, w, h, rgb.data(), w, h, GDT_Byte, 3, bands, 3, 3 * w, 1) == CE_None;
    GDALClose(ds);
  }
  VSIUnlink(name.c_str());
  return ok;
}

/// @brief Resample rgb interleaved pixels from w x h to tw x th, bilinear.
static std::vector<uint8_t> scaleRgb(const std::vector<uint8_t>& rgb, uint32_t w, uint32_t h, int tw, int th) {
  GDALDriver* driverMem = GetGDALDriverManager()->GetDriverByName("MEM");
  GDALDataset* mem = driverMem->Create("", w, h, 3, GDT_Byte, nullptr);
  if (mem == nullptr) {
    fatal("unable to create scaling buffer");
  }
  std::vector<uint8_t> out(size_t(tw) * th * 3);
  GDALRasterIOExtraArg arg;
  INIT_RASTERIO_EXTRA_ARG(arg);
  arg.eResampleAlg = GRIORA_Bilinear;
  if (mem->RasterIO(GF_Write, 0, 0, w, h, const_cast<uint8_t*>(rgb.data()), w, h, GDT_Byte, 3, nullptr, 3, 3 * w, 1,
                    nullptr) != CE_None ||
      mem->RasterIO(GF_Read, 0, 0, w, h, out.data(), tw, th, GDT_Byte, 3, nullptr, 3, 3 * tw, 1, &arg) != CE_None) {
    fatal("unable to scale tile");
  }
  GDALClose(mem);
  return out;
}

static const char* gtiffArgs[] = {"COMPRESS=JPEG", "TILED=YES", "BLOCKXSIZE=1024", "BLOCKYSIZE=1024", NULL};

static void minno(hdr_tre_t* trehdr, bytes_t& data) {
  if (trehdr->flag & 0x80) {
    uint32_t nlevels = trehdr->tre1_size / sizeof(tre_1_t);

    uint8_t key[5];
    uint8_t* tbl = new uint8_t[trehdr->tre1_size];
    memcpy(tbl, data.data(), trehdr->tre1_size);

    key[0] = (((tbl[0] >> 4) + 8) & 0x0F);
    key[1] = (((tbl[3] >> 4) + 16) & 0x0F);
    key[2] = (((tbl[3] & 0x0F) + 16) & 0x0F);
    key[3] = ((tbl[4] >> 4) & 0x7);
    if (nlevels > 2) {
      key[3] ^= (((tbl[9] >> 4) + 16 - key[3]) & 0x08);
    }
    key[4] = (((tbl[2] >> 4) + 16 - 0) & 15);

    for (uint32_t i = 0; i < nlevels * 4; i++) {
      tbl[i] = (((((tbl[i] >> 4) + 16 - key[(i * 2) % 5]) & 15) << 4) +
                ((((tbl[i] & 15) + 16 - key[(i * 2 + 1) % 5]) & 15)));
    }

    tre_1_t* ml = (tre_1_t*)tbl;
    for (uint32_t i = 0; i < nlevels; i++) {
      ++ml;
    }

    memcpy(data.data(), tbl, trehdr->tre1_size);
    trehdr->flag &= ~0x80;

    delete[] tbl;
  }
}

CGarminDecoder::CGarminDecoder(const std::string& filename, const CDecoderOptions& options)
    : options(options),
      filename(filename),
      basename(std::filesystem::path(filename).filename().string().substr(
          0, std::filesystem::path(filename).filename().string().find('.'))) {
  drvman = GetGDALDriverManager();
  driver = drvman->GetDriverByName("GTiff");
}

void CGarminDecoder::print(const char* format, ...) {
  std::lock_guard<std::mutex> lock(mutex);
  va_list args;
  va_start(args, format);
  vfprintf(stdout, format, args);
  va_end(args);

  fflush(stdout);
}

void CGarminDecoder::loadBasics() {
  std::ifstream file = openFile(filename);

  readFAT(file);
  readSubfiles(file);
}

void CGarminDecoder::readFAT(std::ifstream& file) {
  subfiles.clear();
  file.seekg(0, std::ios::end);
  const uint64_t fileSize = uint64_t(file.tellg());
  seek(file, 0);

  gmapsupp_imghdr_t imghdr;
  readRaw(file, imghdr);
  seek(file, imghdr.offsetFAT * 0x200);

  print("---- Header --- size(%08X)\n", sizeof(gmapsupp_imghdr_t));
  imghdr.print();

  size_t blocksize = imghdr.blocksize();

  print("---- FAT --- \n");
  FATBlock_t FATBlock;
  readRaw(file, FATBlock);
  while (FATBlock.flag == 1) {
    if (!file || uint64_t(file.tellg()) >= fileSize) {
      throw CException("premature end of file.");
    }

    char tmpstr[64] = {0};
    memcpy(tmpstr, FATBlock.name, sizeof(FATBlock.name) + sizeof(FATBlock.type));
    tmpstr[sizeof(FATBlock.name) + sizeof(FATBlock.type)] = 0;

    if (FATBlock.size != 0 && !subfiles.count(tmpstr) /*&& tmpstr[0] != 0x20*/) {
      subfile_t& subfile = subfiles[tmpstr];
      subfile.name = tmpstr;

      memcpy(tmpstr, FATBlock.type, sizeof(FATBlock.type));
      tmpstr[sizeof(FATBlock.type)] = 0;

      subfile_part_t& part = subfile.parts[tmpstr];
      part.size = FATBlock.size;
      part.offset = FATBlock.blocks[0] * blocksize;

      print("%s %s %08X %08X %02X\n", subfile.name.c_str(), tmpstr, part.offset, part.size, FATBlock.part);
    }

    readRaw(file, FATBlock);
  }
}

void CGarminDecoder::readSubfiles(std::ifstream& file) {
  for (auto& [key, subfile] : subfiles) {
    const std::string& type = key.size() > 8 ? key.substr(8) : "";
    if (type == "GMP") {
      readGMP(file, subfile);
    } else if (type == "MPS") {
      readMPS(file, subfile);
    } else if (type == "TRE") {
      readTRE(file, subfile);
    } else if (type == "RGN") {
      readRGN(file, subfile);
    } else if (type == "LBL") {
      readLBL(file, subfile);
    }
  }

  fflush(stdout);
  fflush(stderr);
}

void CGarminDecoder::readTRE(std::ifstream& file, subfile_t& subfile) {
  printf("   --- TRE header ---\n");
  seek(file, subfile.parts["TRE"].offset);
  uint16_t size = 0;
  readRaw(file, size);

  seek(file, subfile.parts["TRE"].offset);
  file.read(reinterpret_cast<char*>(&subfile.hdrTRE), std::min<size_t>(size, sizeof(subfile.hdrTRE)));
  subfile.hdrTRE.print(subfile.parts["TRE"].offset);
}

void CGarminDecoder::readRGN(std::ifstream& file, subfile_t& subfile) {
  printf("   --- RGN header ---\n");
  seek(file, subfile.parts["RGN"].offset);
  uint16_t size = 0;
  readRaw(file, size);

  seek(file, subfile.parts["RGN"].offset);
  file.read(reinterpret_cast<char*>(&subfile.hdrRGN), std::min<size_t>(size, sizeof(subfile.hdrRGN)));
  subfile.hdrRGN.print(subfile.parts["RGN"].offset);
}

void CGarminDecoder::readLBL(std::ifstream& file, subfile_t& subfile) {
  printf("   --- LBL header ---\n");
  seek(file, subfile.parts["LBL"].offset);
  uint16_t size = 0;
  readRaw(file, size);

  seek(file, subfile.parts["LBL"].offset);
  file.read(reinterpret_cast<char*>(&subfile.hdrLBL), std::min<size_t>(size, sizeof(subfile.hdrLBL)));
  subfile.hdrLBL.print(subfile.parts["LBL"].offset);
}

void CGarminDecoder::readMPS(std::ifstream& file, subfile_t& subfile) {
  print("--- Map Info ---\n");
  seek(file, subfile.parts["MPS"].offset);

  // at the end of the file type stays 0
  uint8_t type = 0;
  uint16_t length = 0;

  readRaw(file, type);
  readRaw(file, length);
  while (type != 0) {
    switch (type) {
      case 0x46:
        readProductInfo(file);
        break;

      case 0x4c:
        readMapInfo(file);
        break;

      default:
        file.seekg(length, std::ios::cur);
    }

    type = 0;
    length = 0;
    readRaw(file, type);
    readRaw(file, length);
  }
}

std::string CGarminDecoder::readRawString(std::ifstream& file) {
  std::string label;
  uint8_t tmp = 0;
  readRaw(file, tmp);
  while (tmp != 0 && file) {
    label += char(tmp);
    tmp = 0;
    readRaw(file, tmp);
  }
  return label;
}

void CGarminDecoder::readProductInfo(std::ifstream& file) {
  uint16_t idProd = 0;
  uint16_t idFamily = 0;
  readRaw(file, idProd);
  readRaw(file, idFamily);
  print("Product Info: %i %i %s\n", idProd, idFamily, readRawString(file).c_str());
}

void CGarminDecoder::readMapInfo(std::ifstream& file) {
  uint16_t idProd = 0;
  uint16_t idFamily = 0;
  uint32_t mapNumber = 0;

  readRaw(file, idProd);
  readRaw(file, idFamily);
  readRaw(file, mapNumber);
  const std::string& seriesName = readRawString(file);
  const std::string& mapDesc = readRawString(file);
  const std::string& areaName = readRawString(file);
  uint32_t mapId = 0;
  uint32_t dummy = 0;

  readRaw(file, mapId);
  readRaw(file, dummy);

  print("Map Info: %i %i %i %s %s %s %08X %i \n", idProd, idFamily, mapNumber, seriesName.c_str(), mapDesc.c_str(),
        areaName.c_str(), mapId, mapId);
}

void CGarminDecoder::readGMP(std::ifstream& file, subfile_t& subfile) {
  seek(file, subfile.parts["GMP"].offset);

  print("--- GMP Header %s (%08X)---\n", subfile.name.c_str(), (uint32_t)file.tellg());

  gmp_hdr_t hdr;
  readRaw(file, hdr);
  hdr.print();

  if (hdr.offsetTRE) {
    printf("   --- TRE header ---\n");
    seek(file, subfile.parts["GMP"].offset + hdr.offsetTRE);
    readRaw(file, subfile.hdrTRE);
    subfile.hdrTRE.print(subfile.parts["GMP"].offset);
  }
  if (hdr.offsetRGN) {
    printf("   --- RGN header ---\n");
    seek(file, subfile.parts["GMP"].offset + hdr.offsetRGN);
    readRaw(file, subfile.hdrRGN);
    subfile.hdrRGN.print(subfile.parts["GMP"].offset);
  }
  if (hdr.offsetLBL) {
    printf("   --- LBL header ---\n");
    seek(file, subfile.parts["GMP"].offset + hdr.offsetLBL);
    readRaw(file, subfile.hdrLBL);
    subfile.hdrLBL.print(subfile.parts["GMP"].offset);
  }
  if (hdr.offsetNOD) {
    printf("   --- NOD header ---\n");
    seek(file, subfile.parts["GMP"].offset + hdr.offsetNOD);
    readRaw(file, subfile.hdrNOD);
    subfile.hdrNOD.print();
  }
  if (hdr.offsetNET) {
    printf("   --- NET header ---\n");
    seek(file, subfile.parts["GMP"].offset + hdr.offsetNET);
    readRaw(file, subfile.hdrNET);
    subfile.hdrNET.print();
  }
  if (hdr.offsetDEM) {
    printf("   --- DEM header ---\n");
    seek(file, subfile.parts["GMP"].offset + hdr.offsetDEM);
    readRaw(file, subfile.hdrDEM);
    subfile.hdrDEM.print(subfile.parts["GMP"].offset);
  }

  printf("   --- Analysis of map data ---\n");
  readMapLevels(file, subfile);
  readSubdivInfo(file, subfile);
  readSubdivInfoExt(file, subfile);
  readTre8(file, subfile);

  for (const subdiv_t& subdiv : subfile.subdivs) {
    subdiv.print();
  }

  readStringTable(file, subfile);
}

void CGarminDecoder::readMapLevels(std::ifstream& file, subfile_t& subfile) {
  // read map levels from TRE1
  seek(file, subfile.parts["GMP"].offset + subfile.hdrTRE.tre1_offset);
  bytes_t bufMapLevels = readBytes(file, subfile.hdrTRE.tre1_size);

  if (subfile.hdrTRE.flag & 0x80) {
    minno(&subfile.hdrTRE, bufMapLevels);
  }

  uint32_t nLevels = subfile.hdrTRE.tre1_size / sizeof(tre_1_t);
  uint32_t nSubdivs = 0;
  uint32_t nSubdivsLast = 0;

  tre_1_t* pMapLevel = (tre_1_t*)bufMapLevels.data();
  for (uint32_t i = 0; i < nLevels; i++) {
    nSubdivs += pMapLevel->subdiv;
    nSubdivsLast = pMapLevel->subdiv;

    maplevel_t ml;
    ml.inherit = pMapLevel->zoom & 0x80;
    ml.zoom = pMapLevel->zoom & 0x7F;
    ml.bits = pMapLevel->bits;
    ml.subdiv = pMapLevel->subdiv;

    subfile.mapLevels.push_back(ml);
    pMapLevel->print();
    pMapLevel++;
  }

  subfile.nSubdivsNext = nSubdivs - nSubdivsLast;
  // resize number of sub-divisions
  subfile.subdivs.resize(nSubdivs);
}

void CGarminDecoder::readSubdivInfo(std::ifstream& file, subfile_t& subfile) {
  seek(file, subfile.parts["GMP"].offset + subfile.hdrTRE.tre2_offset);
  bytes_t tre2 = readBytes(file, subfile.hdrTRE.tre2_size);

  tre_2_next_t* pTre2N = (tre_2_next_t*)tre2.data();

  std::vector<subdiv_t>::iterator subdiv = subfile.subdivs.begin();
  std::vector<subdiv_t>::iterator subdiv_prev = subfile.subdivs.end();

  int mapLevelIdx = 0;
  uint32_t nSubdiv = subfile.mapLevels[mapLevelIdx].subdiv;
  // parse all 16 byte subdivision entries
  uint32_t l;
  for (l = 0; l < subfile.nSubdivsNext; ++l, --nSubdiv) {
    int32_t cx, cy;
    int32_t width, height;

    subdiv->maplevel = &subfile.mapLevels[mapLevelIdx];
    subdiv->n = l + 1;
    subdiv->next = pTre2N->next;
    subdiv->terminate = TRE_SUBDIV_TERM(pTre2N);
    subdiv->rgn_start = pTre2N->rgn_offset[0] | pTre2N->rgn_offset[1] << 8 | pTre2N->rgn_offset[2] << 16;

    // skip if this is the first entry
    if (subdiv_prev != subfile.subdivs.end()) {
      subdiv_prev->rgn_end = subdiv->rgn_start;
    }

    subdiv->hasPoints = pTre2N->elements & 0x10;
    subdiv->hasIdxPoints = pTre2N->elements & 0x20;
    subdiv->hasPolylines = pTre2N->elements & 0x40;
    subdiv->hasPolygons = pTre2N->elements & 0x80;

    // if all subdivisions of this level have been parsed, switch to the next
    // one
    if (nSubdiv == 0) {
      mapLevelIdx++;
      subdiv->maplevel = &subfile.mapLevels[mapLevelIdx];
      nSubdiv = subdiv->maplevel->subdiv;
    }

    subdiv->level = subdiv->maplevel->zoom;
    subdiv->shift = 24 - subdiv->maplevel->bits;

    cx = pTre2N->center_lng[0] | pTre2N->center_lng[1] << 8 | pTre2N->center_lng[2] << 16;
    subdiv->iCenterLng = cx;
    cy = pTre2N->center_lat[0] | pTre2N->center_lat[1] << 8 | pTre2N->center_lat[2] << 16;
    subdiv->iCenterLat = cy;
    width = TRE_SUBDIV_WIDTH(pTre2N) << subdiv->shift;
    height = pTre2N->height << subdiv->shift;

    subdiv->north = GARMIN_RAD(cy + height + 1);
    subdiv->south = GARMIN_RAD(cy - height);
    subdiv->east = GARMIN_RAD(cx + width + 1);
    subdiv->west = GARMIN_RAD(cx - width);

    subdiv_prev = subdiv;
    ++pTre2N;
    ++subdiv;
  }

  // the subdivisions of the last zoom level do not have a `next` field.
  uint32_t nSubdivs = subfile.subdivs.size();
  mapLevelIdx++;
  tre_2_t* pTre2L = pTre2N;

  for (; l < nSubdivs; ++l) {
    int32_t cx, cy;
    int32_t width, height;
    subdiv->maplevel = &subfile.mapLevels[mapLevelIdx];
    subdiv->n = l + 1;
    subdiv->next = 0;
    subdiv->terminate = TRE_SUBDIV_TERM(pTre2L);
    subdiv->rgn_start = pTre2L->rgn_offset[0] | pTre2L->rgn_offset[1] << 8 | pTre2L->rgn_offset[2] << 16;

    subdiv_prev->rgn_end = subdiv->rgn_start;

    subdiv->hasPoints = pTre2L->elements & 0x10;
    subdiv->hasIdxPoints = pTre2L->elements & 0x20;
    subdiv->hasPolylines = pTre2L->elements & 0x40;
    subdiv->hasPolygons = pTre2L->elements & 0x80;

    subdiv->level = subdiv->maplevel->zoom;
    subdiv->shift = 24 - subdiv->maplevel->bits;

    cx = pTre2L->center_lng[0] | pTre2L->center_lng[1] << 8 | pTre2L->center_lng[2] << 16;
    subdiv->iCenterLng = cx;
    cy = pTre2L->center_lat[0] | pTre2L->center_lat[1] << 8 | pTre2L->center_lat[2] << 16;
    subdiv->iCenterLat = cy;
    width = TRE_SUBDIV_WIDTH(pTre2L) << subdiv->shift;
    height = pTre2L->height << subdiv->shift;

    subdiv->north = GARMIN_RAD(cy + height + 1);
    subdiv->south = GARMIN_RAD(cy - height);
    subdiv->east = GARMIN_RAD(cx + width + 1);
    subdiv->west = GARMIN_RAD(cx - width);

    subdiv_prev = subdiv;
    ++pTre2L;
    ++subdiv;
  }
}

void CGarminDecoder::readSubdivInfoExt(std::ifstream& file, subfile_t& subfile) {
  // one record per subdivision: offsets of polygons, polylines, points as far as the record size holds them;
  // bytes beyond (e.g. the kinds byte of a 5 byte record) are skipped
  const uint16_t recSize = subfile.hdrTRE.tre7_rec_size;
  seek(file, subfile.parts["GMP"].offset + subfile.hdrTRE.tre7_offset);

  auto readRecord = [&](subdiv_t& subdiv) {
    bytes_t rec = readBytes(file, recSize);
    rec.resize(std::max<size_t>(rec.size(), 12), 0);
    if (recSize >= 4) {
      memcpy(&subdiv.offsetPolygons2, rec.data(), 4);
    }
    if (recSize >= 8) {
      memcpy(&subdiv.offsetPolylines2, rec.data() + 4, 4);
    }
    if (recSize >= 12) {
      memcpy(&subdiv.offsetPoints2, rec.data() + 8, 4);
    }
  };

  readRecord(subfile.subdivs[0]);

  const uint32_t nSubdivs = subfile.subdivs.size();
  for (uint32_t i = 1; i < nSubdivs; i++) {
    subdiv_t& subdiv = subfile.subdivs[i];
    subdiv_t& last = subfile.subdivs[i - 1];

    // read offset of all other subdivs and calculate size of previous ones
    readRecord(subdiv);
    if (recSize >= 4) {
      last.lengthPolygons2 = subdiv.offsetPolygons2 - last.offsetPolygons2;
    }
    if (recSize >= 8) {
      last.lengthPolylines2 = subdiv.offsetPolylines2 - last.offsetPolylines2;
    }
    if (recSize >= 12) {
      last.lengthPoints2 = subdiv.offsetPoints2 - last.offsetPoints2;
    }
  }

  // calculate size of previous ones
  subfile.subdivs.back().lengthPolygons2 = subfile.hdrRGN.length_polyg2 - subfile.subdivs.back().offsetPolygons2;
  subfile.subdivs.back().lengthPolylines2 = subfile.hdrRGN.length_polyl2 - subfile.subdivs.back().offsetPolylines2;
  subfile.subdivs.back().lengthPoints2 = subfile.hdrRGN.length_point2 - subfile.subdivs.back().offsetPoints2;
}

void CGarminDecoder::readTre8(std::ifstream& file, subfile_t& subfile) {
  print("--- overview ---\n");
  // read extended elements' offsets and sizes
  seek(file, subfile.parts["GMP"].offset + subfile.hdrTRE.tre8_offset);

  const int N = subfile.hdrTRE.tre8_rec_size ? subfile.hdrTRE.tre8_size / subfile.hdrTRE.tre8_rec_size : 0;
  for (int n = 0; n < N; n++) {
    uint8_t type = 0, maxlevel = 0, subtype = 0;
    readRaw(file, type);
    readRaw(file, maxlevel);
    readRaw(file, subtype);
    print("type: %02X subtype: %02X maxlevel: %i %i\n", type, subtype, maxlevel,
          (0x10000 | (uint32_t(type) << 8) | (uint32_t(subtype))));
  }
}

void CGarminDecoder::readStringTable(std::ifstream& file, subfile_t& subfile) {
  uint32_t offsetLbl1 = subfile.parts["GMP"].offset + subfile.hdrLBL.lbl1_offset;
  uint32_t offsetLbl6 = subfile.parts["GMP"].offset + subfile.hdrLBL.lbl6_offset;

  uint16_t codepage = 0;
  if (subfile.hdrLBL.size > 0xAA) {
    codepage = subfile.hdrLBL.codepage;
  }

  //         qDebug() << file.fileName() << Qt::hex << offsetLbl1 << offsetLbl6
  //         << offsetNet1;

  switch (subfile.hdrLBL.coding) {
    case 0x06:
      subfile.strtbl = std::make_shared<CGarminStrTbl6>(codepage, 0);
      break;

    case 0x09:
      subfile.strtbl = std::make_shared<CGarminStrTbl8>(codepage, 0);
      break;

    case 0x0A:
      subfile.strtbl = std::make_shared<CGarminStrTblUtf8>(codepage, 0);
      break;

    case 0x0B:
      subfile.strtbl = std::make_shared<CGarminStrTblUtf8>(codepage, 0);
      break;

    default:
      std::cerr << "Unknown label coding " << std::hex << int(subfile.hdrLBL.coding) << std::dec << std::endl;
  }

  if (nullptr != subfile.strtbl) {
    subfile.strtbl->registerLBL1(offsetLbl1, subfile.hdrLBL.lbl1_length, subfile.hdrLBL.addr_shift);
    subfile.strtbl->registerLBL6(offsetLbl6, subfile.hdrLBL.lbl6_length);
  }
}

void CGarminDecoder::analyse() {
  std::ifstream file = openFile(filename);

  for (const auto& [key, subfile] : subfiles) {
    if (subfile.subdivs.empty()) {
      continue;
    }

    if (!subfile.hdrLBL.lbl29_length || !subfile.hdrLBL.lbl28_length) {
      continue;
    }

    for (const subdiv_t& subdiv : subfile.subdivs) {
      if (subdiv.maplevel->bits != 24) {
        continue;
      }

      print("--- subdiv start---\n");
      subdiv.print();
      fflush(stdout);
      fflush(stderr);

      seek(file, subfile.part("GMP").offset + subfile.hdrRGN.offset_polyg2);
      bytes_t dataRgnPolyg2 = readBytes(file, subfile.hdrRGN.length_polyg2);

      uint8_t* pData = dataRgnPolyg2.data() + subdiv.offsetPolygons2;
      uint8_t* pEnd = pData + subdiv.lengthPolygons2;

      while (pData < pEnd) {
        if (*pData == 0xE0) {
          CGarminRaster tileEntry;
          pData += tileEntry.decode(pData, pEnd);

          std::cerr << "--------   tile  --------\n"
                    << tileEntry.index << " " << tileEntry.lon1 << " " << tileEntry.lat1 << " " << tileEntry.lon2 << " "
                    << tileEntry.lat2 << " " << tileEntry.size << std::endl;
        } else {
          CGarminPolygon polygonEntry;
          int bytes = polygonEntry.decode2(subdiv.iCenterLng, subdiv.iCenterLat, subdiv.shift, false, pData, pEnd);

          if (subfile.strtbl) {
            subfile.strtbl->get(file, polygonEntry.lbl_info, IGarminStrTbl::norm, polygonEntry.labels);
          }

          std::cerr << "\n-------- polygon --------\n"
                    << "lbl_in_NET " << polygonEntry.lbl_in_NET << " hasV2Label " << polygonEntry.hasV2Label
                    << " lbl_info " << polygonEntry.lbl_info << " (";
          for (const std::string& label : polygonEntry.labels) {
            std::cerr << " \"" << label << "\"";
          }
          std::cerr << " )\n" << polygonEntry.type << " (";
          for (const CPointF& pt : polygonEntry.points) {
            std::cerr << " (" << pt.x << "," << pt.y << ")";
          }
          std::cerr << " )" << std::endl;

          for (int i = 0; i < bytes; i++) {
            print("%02X ", pData[i]);
          }
          print("\n");
          pData += bytes;
        }
      }
      fflush(stdout);
      fflush(stderr);
      print("--- subdiv done---\n\n");
      fflush(stdout);
      fflush(stderr);
    }
  }
}

void CGarminDecoder::dumpSubfiles() {
  const int numThreads = options.numThreads;
  std::vector<std::function<void()>> tasks;

  for (const auto& [key, subfile] : subfiles) {
    if (subfile.subdivs.empty()) {
      continue;
    }

    if (!subfile.hdrLBL.lbl29_length || !subfile.hdrLBL.lbl28_length) {
      continue;
    }

    if (numThreads == 1) {
      processSubfile(subfile);
    } else {
      const subfile_t* pSubfile = &subfile;
      tasks.push_back([this, pSubfile]() { processSubfile(*pSubfile); });
    }
  }

  if (!tasks.empty()) {
    const unsigned cores = std::max(1u, std::thread::hardware_concurrency());
    const size_t workers = std::min(tasks.size(), size_t(numThreads > 1 ? numThreads : cores));
    std::atomic<size_t> next{0};
    std::vector<std::thread> pool;
    for (size_t i = 0; i < workers; i++) {
      pool.emplace_back([&tasks, &next]() {
        for (size_t t = next++; t < tasks.size(); t = next++) {
          try {
            tasks[t]();
          } catch (const CException& e) {
            std::cerr << e.what() << std::endl;
            exit(-1);
          }
        }
      });
    }
    for (std::thread& thread : pool) {
      thread.join();
    }
  }

  for (const CPointF& scale : outputPaths.keys()) {
    std::cerr << "(" << scale.x << "," << scale.y << ")" << std::endl;
  }
}

void CGarminDecoder::processSubfile(const subfile_t& subfile) {
  std::ifstream file = openFile(filename);
  const uint32_t offsetGmp = subfile.part("GMP").offset;

  int nTiles = subfile.hdrLBL.lbl28_length / subfile.hdrLBL.lbl28_rec_size;

  printf("Process %s: number of tiles %i in LBL29\n", subfile.name.c_str(), nTiles);

  std::vector<tile_t> tiles(nTiles);
  seek(file, offsetGmp + subfile.hdrRGN.offset_polyg2);
  bytes_t dataRgnPolyg2 = readBytes(file, subfile.hdrRGN.length_polyg2);
  seek(file, offsetGmp + subfile.hdrLBL.lbl28_offset);
  bytes_t dataLbl28 = readBytes(file, subfile.hdrLBL.lbl28_length);
  const uint32_t* jpgOffsets = reinterpret_cast<const uint32_t*>(dataLbl28.data());

  print(">>> %08X %08X %08X\n", offsetGmp, subfile.hdrLBL.lbl28_offset, offsetGmp + subfile.hdrLBL.lbl28_offset);

  uint8_t* pData = dataRgnPolyg2.data();
  uint8_t* pEnd = pData + dataRgnPolyg2.size();

  CFuzzyMap<std::vector<uint32_t>> tilesPerLevel;

  std::set<uint32_t> tilesSeen;

  const bool allowEmpty = options.allowEmpty;

  while (pData < pEnd) {
    if (*pData == 0xE0) {
      CGarminRaster tileEntry;
      pData += tileEntry.decode(pData, pEnd);

      if (tilesSeen.count(tileEntry.index)) {
        continue;
      }
      tilesSeen.insert(tileEntry.index);

      // Load the tile and all it's information
      tile_t& tile = tiles[tileEntry.index];
      uint32_t jpgOffset = jpgOffsets[tileEntry.index];
      tile.offset = offsetGmp + subfile.hdrLBL.lbl29_offset + jpgOffset;
      tile.lat1 = tileEntry.lat1;
      tile.lon1 = tileEntry.lon1;
      tile.lat2 = tileEntry.lat2;
      tile.lon2 = tileEntry.lon2;

      //            print("%08X %08X %08X ", offsetGmp,
      //            subfile.hdrLBL.lbl29_offset, jpgOffset); print("Tile#: %i
      //            Offset: %08X %i\n", tileEntry.index, tile.offset,
      //            tile.offset);

      seek(file, tile.offset);
      if (!decodeJpeg(readBytes(file, tileEntry.size), tile.w, tile.h, tile.rgb)) {
        throw CException("failed to load tile");
      }

      if (!allowEmpty && tile.isSingleColor()) {
        continue;
      }

      tile.scaleX = (tile.lon2 - tile.lon1) / tile.w;
      tile.scaleY = (tile.lat2 - tile.lat1) / tile.h;

      const CPointF scales{tile.scaleX, tile.scaleY};
      {
        std::lock_guard<std::mutex> lock(mutex);
        std::string& outputPath = outputPaths[scales];
        if (outputPath.empty()) {
          outputPath = basename + "_" + std::to_string(outputPaths.size());
          std::filesystem::create_directories(outputPath);
        }
      }

      tilesPerLevel[scales].push_back(tileEntry.index);
    } else {
      CGarminPolygon polygonEntry;
      pData += polygonEntry.decode2(0, 0, 0, false, pData, pEnd);
    }
  }

  if (options.dryRun) {
    return;
  }

  OGRSpatialReference oSRS;
  oSRS.importFromProj4("+proj=longlat");

  for (const CPointF& scales : tilesPerLevel.keys()) {
    double lon1 = 180.0;
    double lat1 = -90.0;
    double lon2 = -180.0;
    double lat2 = 90.0;

    const std::vector<uint32_t>& idxTiles = tilesPerLevel[scales];
    for (uint32_t idxTile : idxTiles) {
      const tile_t& tile = tiles[idxTile];
      lon1 = std::min(tile.lon1, lon1);
      lat1 = std::max(tile.lat1, lat1);
      lon2 = std::max(tile.lon2, lon2);
      lat2 = std::min(tile.lat2, lat2);
    }

    int width = std::lround((lon2 - lon1) / scales.x);
    int height = std::lround((lat2 - lat1) / scales.y);

    GDALDataset* dataset = nullptr;
    {
      std::lock_guard<std::mutex> lock(mutex);

      const std::string outfile = (std::filesystem::path(outputPaths[scales]) / (subfile.name + ".tif")).string();
      dataset = driver->Create(outfile.c_str(), width, height, 4, GDT_Byte, (char**)gtiffArgs);
    }

    dataset->GetRasterBand(4)->Fill(0);
    dataset->SetSpatialRef(&oSRS);

    double adfGeoTransform[6] = {0};
    adfGeoTransform[0] = lon1;
    adfGeoTransform[1] = scales.x;
    adfGeoTransform[2] = 0;
    adfGeoTransform[3] = lat1;
    adfGeoTransform[4] = 0;
    adfGeoTransform[5] = scales.y;
    dataset->SetGeoTransform(adfGeoTransform);

    for (uint32_t idxTile : idxTiles) {
      tile_t& tile = tiles[idxTile];

      int w = std::ceil((tile.lon2 - tile.lon1) / scales.x);
      int h = std::ceil((tile.lat2 - tile.lat1) / scales.y);

      int offX = std::max(0, int(std::floor((tile.lon1 - lon1) / scales.x)));
      int offY = std::max(0, int(std::floor((tile.lat1 - lat1) / scales.y)));

      if ((offX + w) > width) {
        w = width - offX;
      }
      if ((offY + h) > height) {
        h = height - offY;
      }

      const std::vector<uint8_t> img =
          (uint32_t(w) == tile.w && uint32_t(h) == tile.h) ? tile.rgb : scaleRgb(tile.rgb, tile.w, tile.h, w, h);

      GDALRasterBand* band;
      std::vector<uint8_t> alpha(size_t(w) * h, 255);
      band = dataset->GetRasterBand(4);
      if (band->RasterIO(GF_Write, offX, offY, w, h, alpha.data(), w, h, GDT_Byte, 1, 0) != CE_None) {
        fatal("unable to write data");
      }
      for (int b = 0; b < 3; b++) {
        band = dataset->GetRasterBand(b + 1);
        if (band->RasterIO(GF_Write, offX, offY, w, h, const_cast<uint8_t*>(img.data()) + b, w, h, GDT_Byte, 3, 0) !=
            CE_None) {
          fatal("unable to write data");
        }
      }
    }

    dataset->FlushCache();
    GDALClose(dataset);
  }
}
