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
#include "CGarminStrTblUtf8.h"

#include <cstring>

CGarminStrTblUtf8::CGarminStrTblUtf8(const uint16_t codepage, const uint8_t mask) : IGarminStrTbl(codepage, mask) {}

CGarminStrTblUtf8::~CGarminStrTblUtf8() {}

void CGarminStrTblUtf8::get(std::ifstream& file, uint32_t offset, type_e t, std::vector<std::string>& labels) {
  labels.clear();
  offset = calcOffset(file, offset, t);

  if (offset == 0xFFFFFFFF) {
    return;
  }

  if (offset > (uint32_t)sizeLBL1) {
    // qWarning() << "Index into string table to large" << Qt::hex << offset << dataLBL.size() << hdrLbl->addr_shift <<
    // hdrNet->net1_addr_shift;
    return;
  }

  bytes_t data;
  uint32_t size = (sizeLBL1 - offset) < 200 ? (sizeLBL1 - offset) : 200;
  readFile(file, offsetLBL1 + offset, size, data);
  char* lbl = reinterpret_cast<char*>(data.data());

  char* pBuffer = buffer;
  *pBuffer = 0;

  unsigned lastSeperator = 0;
  while (*lbl != 0) {
    if ((unsigned)*lbl >= 0x1B && (unsigned)*lbl <= 0x1F) {
      lastSeperator = *lbl;
      *pBuffer = 0;
      if (strlen(buffer)) {
        labels.push_back(processLabel(buffer, lastSeperator));
        pBuffer = buffer;
        *pBuffer = 0;
      }
      ++lbl;
      continue;
    } else if ((unsigned)*lbl < 0x07) {
      ++lbl;
      continue;
    } else {
      *pBuffer++ = *lbl++;
    }
  }

  *pBuffer = 0;
  if (strlen(buffer)) {
    labels.push_back(processLabel(buffer, lastSeperator));
  }
}
