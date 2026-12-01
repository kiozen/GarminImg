/**********************************************************************************************
    Copyright (C) 2020 Oliver Eichler oliver.eichler@gmx.de

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA

   Garmin is a registered trademark or trademark of Garmin Ltd.
   or one of its subsidiaries.

   This source is based on John Mechalas documentation "Garmin IMG File Format"
found at sourceforge. The missing bits and error were rectified by the source
code of Konstantin Galichsky (kg@geopainting.com), http://www.geopainting.com

**********************************************************************************************/
#include "CGarminPolygon.h"

#include <assert.h>

#include <iostream>
#include <numbers>

#include "Garmin.h"
#include "Platform.h"

#undef DEBUG_SHOW_POLY_DATA
#undef DEBUG_SHOW_POLY2_DATA
#undef DEBUG_SHOW_POLY_PTS

struct sign_info_t {
  sign_info_t();

  uint32_t sign_info_bits;
  bool x_has_sign;
  bool nx;
  bool y_has_sign;
  bool ny;
};
sign_info_t::sign_info_t() : sign_info_bits(2), x_has_sign(true), nx(false), y_has_sign(true), ny(false) {}

uint32_t CGarminPolygon::cnt = 0;
int32_t CGarminPolygon::maxVecSize = 0;

CGarminPolygon::CGarminPolygon()
    : type(0),
      direction(false),
      lbl_info(0),
      lbl_in_NET(false),
      hasV2Label(false),
      dLng(0),
      dLat(0),
      id(0)

{}

CGarminPolygon::~CGarminPolygon() {}

uint32_t CGarminPolygon::decode(int32_t iCenterLon, int32_t iCenterLat, uint32_t shift, bool line, const uint8_t* pData,
                                const uint8_t* pEnd) {
  uint32_t bytes_total = 10;
  // bitstream has a two byte length
  bool two_byte_len;
  // coordinates use extra bit - ??? have never seen it
  bool extra_bit;
  // bitstream length
  uint16_t bs_len = 0;
  // base bit size info for coordinates
  uint8_t bs_info;
  // bits per x coord.
  uint32_t bx;
  // bits per y coord.
  uint32_t by;

  const uint8_t* const pStart = pData;

  labels.clear();
  u.resize(0);
  v.resize(0);
  u.reserve(maxVecSize);
  v.reserve(maxVecSize);

  /* poly_type

      for polylines:
      bit 0..5    type
      bit 6       direction
      for polygons:
      bit 0..6    type

      bit 7       bitstream_len is two bytes (true)
   */
  type = *pData++;

  two_byte_len = type & 0x80;
  if (line) {
    direction = (type & 0x40);
    type &= 0x3F;
  } else {
    type &= 0x7F;
  }

  /* label info
      bit 0..21   off set into LBL section
      bit 22      use extra bit for coordinates
      bit 23      use label data of NET section
   */
  lbl_info = gar_ptr_load(uint24_t, pData);
  lbl_in_NET = lbl_info & 0x800000;
  extra_bit = lbl_info & 0x400000;
  lbl_info = lbl_info & 0x3FFFFF;

  pData += 3;

  //     qDebug() << Qt::hex << lbl_in_NET << extra_bit << lbl_info;

  // delta longitude and latitude
  dLng = gar_ptr_load(uint16_t, pData);
  pData += 2;
  dLat = gar_ptr_load(uint16_t, pData);
  pData += 2;

  // bitstream length
  if (two_byte_len) {
    bs_len = gar_ptr_load(uint16_t, pData);
    pData += 2;
    bytes_total += bs_len + 1;
  } else {
#if (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)
    (uint8_t&)bs_len = *pData++;
#else
    bs_len = *pData++;
#endif
    bytes_total += bs_len;
  }

  if (pEnd && ((pStart + bytes_total) > pEnd)) {
    return bytes_total;
  }

  /* bitstream info
      bit 0..3    base bits longitude
      bit 4..7    base bits latitude
   */
  bs_info = *pData++;

  // if(extra_bit) qWarning("extrabit");

#ifdef DEBUG_SHOW_POLY_DATA
  std::cerr << "type:      " << type << std::hex << tmpType << std::dec << std::endl;
  std::cerr << "two byte:  " << two_byte_len << std::dec << std::endl;
  std::cerr << "extra bit: " << extra_bit << std::dec << std::endl;
  std::cerr << "dLng:      " << dLng << std::dec << std::endl;
  std::cerr << "dLat:      " << dLat << std::dec << std::endl;
  std::cerr << "len:       " << bs_len << std::dec << std::endl;
  std::cerr << "info:      " << std::hex << bs_info << std::dec << std::endl;
  std::cerr << "1st byte:  " << std::hex << *pData << std::dec << std::endl;
  std::cerr << "bytes total" << bytes_total << std::dec << std::endl;
#endif  // DEBUG_SHOW_POLY_DATA

  sign_info_t signinfo;
  bits_per_coord(bs_info, *pData, bx, by, signinfo, false);

  CShiftReg sr(pData, bs_len, bx, by, extra_bit, signinfo);
  int32_t x1, y1, x = 0, y = 0;
  PJ_UV xy;

  bool isNegative = (iCenterLon >= 0x800000);
  // first point
  x1 = ((int32_t)dLng << shift) + iCenterLon;
  y1 = ((int32_t)dLat << shift) + iCenterLat;

  if (x1 >= 0x800000 && !isNegative) {
    x1 = 0x7fffff;
  }

  xy.u = GARMIN_RAD(x1);
  xy.v = GARMIN_RAD(y1);
#ifdef DEBUG_SHOW_POLY_PTS
  std::cerr << xy.u << xy.v << std::hex << x1 << y1 << GARMIN_DEG(x1) << GARMIN_DEG(y1) << std::dec << std::endl;
#endif
  u.push_back(xy.u);
  v.push_back(xy.v);

  // next points
  while (sr.get(x, y)) {
    x1 += (x << shift);
    y1 += (y << shift);

    if (x1 >= 0x800000 && !isNegative) {
      x1 = 0x7fffff;
    }

    xy.u = GARMIN_RAD(x1);
    xy.v = GARMIN_RAD(y1);

    //         assert(abs(xy.u) < PI);
    //         assert(abs(xy.v) < PI/2);
    //         if(fabs(xy.v) > 2*PI || fabs(xy.u) > 2*PI)
    //         {
    //             qDebug() << "bam";
    //             qDebug() << xy.u << xy.v << pStart << pEnd << (pEnd - pStart)
    //             << (cnt + 1) << line; assert(0);
    //         }
#ifdef DEBUG_SHOW_POLY_PTS
    std::cerr << xy.u << xy.v << std::hex << x1 << y1 << GARMIN_DEG(x1) << GARMIN_DEG(y1) << std::dec << std::endl;
#endif
    u.push_back(xy.u);
    v.push_back(xy.v);
  }

  id = cnt++;
  //     qDebug() << "<<<" << id;

  if (maxVecSize < int32_t(u.size())) {
    maxVecSize = u.size();
  }
  if (u.size() * 1.2 < maxVecSize) {
    u.shrink_to_fit();
    v.shrink_to_fit();
  }
  return bytes_total;
}

uint32_t CGarminPolygon::decode2(int32_t iCenterLon, int32_t iCenterLat, uint32_t shift, bool line,
                                 const uint8_t* pData, const uint8_t* pEnd) {
  uint32_t bytes_total = 6;
  // bitstream length
  uint16_t bs_len = 0;
  // type and subtype
  uint32_t subtype;
  // base bit size info for coordinates
  uint8_t bs_info;
  // bits per x coord.
  uint32_t bx;
  // bits per y coord.
  uint32_t by;

  const uint8_t* const pStart = pData;

  labels.clear();
  u.resize(0);
  v.resize(0);
  u.reserve(maxVecSize);
  v.reserve(maxVecSize);

  type = *pData++;
  subtype = *pData++;

  type = 0x10000 + (uint16_t(type) << 8) + (subtype & 0x1f);

  //    qDebug() << Qt::hex << type;

  hasV2Label = subtype & 0x20;
  // delta longitude and latitude
  dLng = gar_ptr_load(uint16_t, pData);
  pData += 2;
  dLat = gar_ptr_load(uint16_t, pData);
  pData += 2;

  if ((*pData & 0x1) == 0) {
    bs_len = gar_ptr_load(uint16_t, pData);
    bs_len = (bs_len >> 2) - 1;
    pData += 2;
    bytes_total += 2;
  } else {
    bs_len = ((*pData) >> 1) - 1;
    pData += 1;
    bytes_total += 1;
  }

  bs_info = *pData++;
  bytes_total += bs_len + 1;

#ifdef DEBUG_SHOW_POLY2_DATA
  std::cerr << "type:      " << type << std::hex << type << std::dec << std::endl;
  std::cerr << "dLng:      " << dLng << std::dec << std::endl;
  std::cerr << "dLat:      " << dLat << std::dec << std::endl;
  std::cerr << "len:       " << bs_len << std::dec << std::endl;
  std::cerr << "info:      " << std::hex << bs_info << std::dec << std::endl;
  std::cerr << "1st byte:  " << std::hex << *pData << std::dec << std::endl;
  std::cerr << "bytes total" << bytes_total << std::dec << std::endl;
#endif  // DEBUG_SHOW_POLY_DATA

  sign_info_t signinfo;
  bits_per_coord(bs_info, *pData, bx, by, signinfo, true);

  //     qDebug() << ">>" << bs_len << bytes_total << (pEnd - pStart);

  //     assert((pEnd - pStart) >= bytes_total);
  if (((uint32_t)(pEnd - pStart)) < bytes_total) {
    return pEnd - pStart;
  }

  CShiftReg sr(pData, bs_len, bx, by, false, signinfo);
  int32_t x1, y1, x = 0, y = 0;
  PJ_UV xy;

  bool isNegative = (iCenterLon >= 0x800000);
  // first point
  x1 = ((int32_t)dLng << shift) + iCenterLon;
  y1 = ((int32_t)dLat << shift) + iCenterLat;

  if (x1 >= 0x800000 && !isNegative) {
    x1 = 0x7fffff;
  }

  xy.u = GARMIN_RAD(x1);
  xy.v = GARMIN_RAD(y1);
#ifdef DEBUG_SHOW_POLY_PTS
  std::cerr << xy.u << xy.v << std::hex << x1 << y1 << GARMIN_DEG(x1) << GARMIN_DEG(y1) << std::dec << std::endl;
#endif
  u.push_back(xy.u);
  v.push_back(xy.v);
  points.push_back({xy.u * RAD_TO_DEG, xy.v * RAD_TO_DEG});

  // next points
  while (sr.get(x, y)) {
    x1 += (x << shift);
    y1 += (y << shift);

    if (x1 >= 0x800000 && !isNegative) {
      x1 = 0x7fffff;
    }

    xy.u = GARMIN_RAD(x1);
    xy.v = GARMIN_RAD(y1);

    if (fabs(xy.v) > 2 * std::numbers::pi || fabs(xy.u) > 2 * std::numbers::pi) {
      //            qDebug() << "bam";
      //            qDebug() << xy.u << xy.v << pStart << pEnd << (pEnd -
      //            pStart) << (cnt + 1) << line;
      // assert(0);
    }
#ifdef DEBUG_SHOW_POLY_PTS
    std::cerr << xy.u << xy.v << (RAD_TO_DEG * xy.u) << (RAD_TO_DEG * xy.v) << std::dec << std::endl;
#endif
    u.push_back(xy.u);
    v.push_back(xy.v);
    points.push_back({xy.u * RAD_TO_DEG, xy.v * RAD_TO_DEG});
  }

  if (hasV2Label) {
    uint32_t offset = gar_ptr_load(uint24_t, pData + bs_len);
    bytes_total += 3;
    /// @todo read label information
    lbl_info = offset & 0x3FFFFF;
  } else {
    lbl_info = 0;
  }

  id = cnt++;
  //     qDebug() << "<<<" << id;

  if (maxVecSize < int32_t(u.size())) {
    maxVecSize = u.size();
  }
  if (u.size() * 1.2 < maxVecSize) {
    u.shrink_to_fit();
    v.shrink_to_fit();
  }

  return bytes_total;
}

void CGarminPolygon::bits_per_coord(uint8_t base, uint8_t bfirst, uint32_t& bx, uint32_t& by, sign_info_t& signinfo,
                                    bool isVer2) {
  bool x_sign_same, y_sign_same;

  uint8_t mask = 0x1;

  //     x_sign_same = bfirst & 0x1;
  x_sign_same = bfirst & mask;
  mask <<= 1;

  if (x_sign_same) {
    signinfo.x_has_sign = false;
    //         signinfo.nx         = bfirst & 0x2;
    signinfo.nx = bfirst & mask;
    mask <<= 1;
    ++signinfo.sign_info_bits;
  } else {
    signinfo.x_has_sign = true;
  }
  bx = bits_per_coord(base & 0x0F, signinfo.x_has_sign);

  //     y_sign_same = x_sign_same ? (bfirst & 0x04) : (bfirst & 0x02);
  y_sign_same = bfirst & mask;
  mask <<= 1;

  if (y_sign_same) {
    signinfo.y_has_sign = false;
    //         signinfo.ny         = x_sign_same ? bfirst & 0x08 : bfirst &
    //         0x04;
    signinfo.ny = bfirst & mask;
    mask <<= 1;
    ++signinfo.sign_info_bits;
  } else {
    signinfo.y_has_sign = true;
  }

  by = bits_per_coord((base >> 4) & 0x0F, signinfo.y_has_sign);

  // Determine extra bits.
  if (isVer2) {
    ++signinfo.sign_info_bits;
    if (bfirst & mask) {
      //             qDebug() << "V2";
      ++bx;
      ++by;
    }
  }
}

// extract bits per coordinate
int CGarminPolygon::bits_per_coord(uint8_t base, bool is_signed) {
  int n = 2;

  if (base <= 9) {
    n += base;
  } else {
    n += (2 * base - 9);
  }

  if (is_signed) {
    ++n;
  }
  return n;
}

CShiftReg::CShiftReg(const uint8_t* pData, uint32_t n, uint32_t bx, uint32_t by, bool extra_bit, sign_info_t& si)
    : reg(0),
      pData(pData),
      bytes(n),
      xmask(0xFFFFFFFF),
      ymask(0xFFFFFFFF),
      xsign(1),
      ysign(1),
      xsign2(2),
      ysign2(2),
      bits(0),
      bits_per_x(bx),
      bits_per_y(by),
      bits_per_coord(bx + by + (extra_bit ? 1 : 0)),
      sinfo(si),
      extraBit(extra_bit) {
  // create bit masks
  xmask = (xmask << (32 - bx)) >> (32 - bx);
  ymask = (ymask << (32 - by)) >> (32 - by);

  xsign <<= (bits_per_x - 1);
  ysign <<= (bits_per_y - 1);
  xsign2 = xsign << 1;
  ysign2 = ysign << 1;

  // add sufficient bytes for the first coord. pair
  fill(bits_per_coord + si.sign_info_bits);

  // get rid of sign setup bytes
  reg >>= si.sign_info_bits;
  bits -= si.sign_info_bits;
}

bool CShiftReg::get(int32_t& x, int32_t& y) {
  x = y = 0;
  if (bits < (bits_per_coord)) {
    return false;
  }

  // don't know what to do with it -> skip extra bit
  if (extraBit) {
    reg >>= 1;
    bits -= 1;
  }

  if (sinfo.x_has_sign) {
    int32_t tmp = 0;
    while (1) {
      tmp = reg & xmask;
      if (tmp != xsign) {
        break;
      }
      x += tmp - 1;
      reg >>= bits_per_x;
      bits -= bits_per_x;
      fill(bits_per_y + bits_per_x);
    }
    if (tmp < xsign) {
      x += tmp;
    } else {
      x = tmp - (xsign2)-x;
    }
  } else {
    x = reg & xmask;
    if (sinfo.nx) {
      x = -x;
    }
  }
  reg >>= bits_per_x;
  bits -= bits_per_x;

  // take y coord., add sign if necessary, shift register by bits per y coord.
  if (sinfo.y_has_sign) {
    int32_t tmp = 0;
    while (1) {
      tmp = reg & ymask;
      if (tmp != ysign) {
        break;
      }
      y += tmp - 1;
      reg >>= bits_per_y;
      bits -= bits_per_y;
      fill(bits_per_y);
    }
    if (tmp < ysign) {
      y += tmp;
    } else {
      y = tmp - (ysign2)-y;
    }
  } else {
    y = reg & ymask;
    if (sinfo.ny) {
      y = -y;
    }
  }
  reg >>= bits_per_y;
  bits -= bits_per_y;

  // fill register until it has enough bits for one coord. pair again
  fill(bits_per_coord);
  return true;
}

void CShiftReg::fill(uint32_t b) {
  uint64_t tmp = 0;
  while ((bits < b) && bytes) {
#if (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)
    (uint8_t&)tmp = *pData++;
#else
    tmp = *pData++;
#endif
    --bytes;

    reg |= tmp << bits;
    bits += 8;
  }
}
