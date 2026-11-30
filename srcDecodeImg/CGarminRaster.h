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

#include <cstdint>

class CGarminRaster {
 public:
  CGarminRaster();
  virtual ~CGarminRaster();

  uint32_t decode(const uint8_t* pData, const uint8_t* pEnd);

  double lon1;
  double lat1;
  double lon2;
  double lat2;

  uint32_t index;
  uint32_t size;

 private:
  uint32_t getBlockLength(uint8_t val);
};
