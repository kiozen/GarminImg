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

   This source is based on John Mechalas documentation "Garmin IMG File Format" found
   at sourceforge. The missing bits and error were rectified by the source code of
   Konstantin Galichsky (kg@geopainting.com), http://www.geopainting.com

**********************************************************************************************/
#pragma once

#include <proj_x.h>
#ifdef __MINGW32__
#undef LP
#endif
#include <point.h>

#include <cstdint>
#include <string>
#include <vector>

struct subdiv_desc_t;
struct sign_info_t;

class CGarminPolygon {
 public:
  CGarminPolygon();
  virtual ~CGarminPolygon();

  uint32_t decode(int32_t iCenterLon, int32_t iCenterLat, uint32_t shift, bool line, const uint8_t* pData,
                  const uint8_t* pEnd);
  uint32_t decode2(int32_t iCenterLon, int32_t iCenterLat, uint32_t shift, bool line, const uint8_t* pData,
                   const uint8_t* pEnd);

  uint32_t type;
  /// direction of line (polyline, only)
  bool direction;
  /// the label offset
  uint32_t lbl_info;
  /// true if label offset has to be used in NET section
  bool lbl_in_NET;
  ///
  bool hasV2Label;
  /// delta longitude from subdivision center
  int16_t dLng;
  /// delta latitude from subdivision center
  int16_t dLat;
  /// the actual polyline points as longitude / latitude [rad]
  std::vector<double> u;
  std::vector<double> v;

  std::vector<CPointF> points;

  uint32_t id;

  std::vector<std::string> labels;

  static uint32_t cnt;
  static int32_t maxVecSize;

 private:
  void bits_per_coord(uint8_t base, uint8_t bfirst, uint32_t& bx, uint32_t& by, sign_info_t& signinfo, bool isVer2);
  int bits_per_coord(uint8_t base, bool is_signed);
};

class CShiftReg {
 public:
  CShiftReg(const uint8_t* pData, uint32_t n, uint32_t bx, uint32_t by, bool extra_bit, sign_info_t& si);

  bool get(int32_t& x, int32_t& y);

 private:
  void fill(uint32_t bits);
  /// the register to work on
  uint64_t reg;
  /// the data stream to get data from
  const uint8_t* pData;
  /// bytes left in stream
  uint32_t bytes;
  /// bitmask x coord.
  uint32_t xmask;
  /// bitmask y coord.
  uint32_t ymask;
  /// sign bit for x value
  int32_t xsign;
  /// sign bit for y value
  int32_t ysign;
  /// sign bit * 2 for x value
  int32_t xsign2;
  /// sign bit * 2 for y value
  int32_t ysign2;
  /// total bits in register
  uint8_t bits;
  /// used bits of first byte;
  uint8_t bits_of_byte;
  /// bits per x coord.
  uint8_t bits_per_x;
  /// bits per y   coord.
  uint8_t bits_per_y;
  /// bits per coord.
  uint8_t bits_per_coord;

  sign_info_t& sinfo;

  bool extraBit;
};
