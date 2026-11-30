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

#include "IGarminStrTbl.h"

#include <cstdio>
#include <cstring>
#include <iostream>

IGarminStrTbl::IGarminStrTbl(const uint16_t codepage, const uint8_t mask) : codepage(codepage), mask(mask) {
  if (codepage != 0) {
    char strcp[64];
    if (1250 <= codepage && codepage <= 1258) {
      snprintf(strcp, sizeof(strcp), "WINDOWS-%i", codepage);
    } else if (codepage == 950) {
      snprintf(strcp, sizeof(strcp), "BIG5");
    } else if (codepage == 850) {
      snprintf(strcp, sizeof(strcp), "CP850");
    } else if (codepage == 65001) {
      snprintf(strcp, sizeof(strcp), "UTF-8");
    } else {
      std::cerr << "unknown codepage: " << codepage << " 0x" << std::hex << codepage << std::dec << std::endl;
      snprintf(strcp, sizeof(strcp), "LATIN1");
    }
    codec = iconv_open("UTF-8", strcp);
  }

  mask32 = mask;
  mask32 <<= 8;
  mask32 |= mask;
  mask32 <<= 8;
  mask32 |= mask;
  mask32 <<= 8;
  mask32 |= mask;

  mask64 = mask32;
  mask64 <<= 32;
  mask64 |= mask32;
}

IGarminStrTbl::~IGarminStrTbl() {
  if (codec != (iconv_t)-1) {
    iconv_close(codec);
  }
}

void IGarminStrTbl::readFile(std::ifstream& file, uint32_t offset, uint32_t size, bytes_t& data) {
  data.clear();
  file.clear();
  file.seekg(0, std::ios::end);
  const uint64_t fileSize = uint64_t(file.tellg());
  if (uint64_t(offset) + size > fileSize) {
    data.push_back(0);
    return;
  }

  data.resize(size);
  file.seekg(offset);
  file.read(reinterpret_cast<char*>(data.data()), size);
  data.resize(file.gcount());

  // no xor needed for mask 0
  if (mask != 0) {
    for (uint8_t& byte : data) {
      byte ^= mask;
    }
  }
  data.push_back(0);
}

uint32_t IGarminStrTbl::calcOffset(std::ifstream& file, const uint32_t offset, type_e t) {
  uint32_t newOffset = offset;

  if (t == poi) {
    file.clear();
    file.seekg(offsetLBL6 + offset);
    file.read(reinterpret_cast<char*>(&newOffset), sizeof(newOffset));
    newOffset = (newOffset & 0x003FFFFF);
  } else if (t == net) {
    if (offsetNET1 == 0) {
      return 0xFFFFFFFF;
    }

    file.clear();
    file.seekg(offsetNET1 + (offset << addrshift2));
    file.read(reinterpret_cast<char*>(&newOffset), sizeof(newOffset));
    if (newOffset & 0x00400000) {
      return 0xFFFFFFFF;
    }
    newOffset = (newOffset & 0x003FFFFF);
  }

  newOffset <<= addrshift1;
  return newOffset;
}

std::string IGarminStrTbl::processLabel(const char* buffer, unsigned lastSeperator) {
  if (codepage == 0 || codec == (iconv_t)-1) {
    return buffer;
  }

  size_t inLeft = strlen(buffer);
  std::string out(4 * inLeft + 4, '\0');
  char* in = const_cast<char*>(buffer);
  char* pOut = out.data();
  size_t outLeft = out.size();
  iconv(codec, nullptr, nullptr, nullptr, nullptr);
  while (inLeft > 0) {
    if (iconv(codec, &in, &inLeft, &pOut, &outLeft) == (size_t)-1) {
      if (outLeft < 4) {
        break;
      }
      // a byte the codepage lacks becomes U+FFFD
      memcpy(pOut, "\xEF\xBF\xBD", 3);
      pOut += 3;
      outLeft -= 3;
      ++in;
      --inLeft;
    }
  }
  out.resize(out.size() - outLeft);
  return out;
}
