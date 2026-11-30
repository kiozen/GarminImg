/**********************************************************************************************
    Copyright (C) 2008 Oliver Eichler <oliver.eichler@gmx.de>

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
#ifndef CGARMINSTRTBL6_H
#define CGARMINSTRTBL6_H

#include "IGarminStrTbl.h"

class CGarminStrTbl6 : public IGarminStrTbl {
 public:
  CGarminStrTbl6(const uint16_t codepage, const uint8_t mask);
  virtual ~CGarminStrTbl6();

  void get(std::ifstream& file, uint32_t offset, type_e t, std::vector<std::string>& info) override;

 private:
  static const char str6tbl1[];
  static const char str6tbl2[];
  static const char str6tbl3[];

  void fill();
  /// temp shift reg buffer
  uint32_t reg = 0;
  /// bits in buffer
  uint32_t bits = 0;
  /// pointer to current data;
  const uint8_t* p = nullptr;
};
#endif  // CGARMINSTRTBL6_H
