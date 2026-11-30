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

#ifndef IGARMINSTRTBL_H
#define IGARMINSTRTBL_H

#include <iconv.h>

#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

using bytes_t = std::vector<uint8_t>;

class IGarminStrTbl {
 public:
  IGarminStrTbl(const uint16_t codepage, const uint8_t mask);
  virtual ~IGarminStrTbl();
  IGarminStrTbl(const IGarminStrTbl&) = delete;
  IGarminStrTbl& operator=(const IGarminStrTbl&) = delete;

  enum type_e { norm, poi, net };

  void registerLBL1(const uint32_t offset, const uint32_t size, const uint8_t shift) {
    offsetLBL1 = offset;
    sizeLBL1 = size;
    addrshift1 = shift;
  }
  void registerLBL6(const uint32_t offset, const uint32_t size) {
    offsetLBL6 = offset;
    sizeLBL6 = size;
  }
  void registerNET1(const uint32_t offset, const uint32_t size, const uint8_t shift) {
    offsetNET1 = offset;
    sizeNET1 = size;
    addrshift2 = shift;
  }

  /// labels as UTF-8
  virtual void get(std::ifstream& file, uint32_t offset, type_e t, std::vector<std::string>& info) = 0;

 protected:
  /// size bytes from offset, unmasked; a 0 byte follows them
  void readFile(std::ifstream& file, uint32_t offset, uint32_t size, bytes_t& data);
  uint32_t calcOffset(std::ifstream& file, const uint32_t offset, type_e t);
  std::string processLabel(const char* buffer, unsigned lastSeperator);

  uint32_t offsetLBL1 = 0;
  uint32_t sizeLBL1 = 0;
  uint32_t offsetLBL6 = 0;
  uint32_t sizeLBL6 = 0;
  uint32_t offsetNET1 = 0;
  uint32_t sizeNET1 = 0;

  uint8_t addrshift1 = 0;
  uint8_t addrshift2 = 0;
  // conversion of strings
  uint16_t codepage;
  iconv_t codec = (iconv_t)-1;
  const uint8_t mask;
  uint32_t mask32;
  uint64_t mask64;

  char buffer[1025];
};

#endif  // IGARMINSTRTBL_H
