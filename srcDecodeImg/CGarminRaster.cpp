
#include "CGarminRaster.h"

#include "CException.h"
#include "Garmin.h"

CGarminRaster::CGarminRaster() {}

CGarminRaster::~CGarminRaster() {}

uint32_t CGarminRaster::decode(const uint8_t* pData, const uint8_t* pEnd) {
  uint8_t type = *pData++;

  if (type != 0xE0) {
    throw CException("Not a CGarminRaster type.");
  }

  uint8_t byte = *pData++;
  uint32_t len = getBlockLength(byte);
  int32_t tmp32;

  index = *pData++;
  if (len == 22) {
    index |= (*pData++) << 8;
  }

  tmp32 = *(uint32_t*)pData;
  lat1 = GARMIN_DEG(tmp32 >> 8);
  pData += sizeof(tmp32);

  tmp32 = *(uint32_t*)pData;
  lon2 = GARMIN_DEG(tmp32 >> 8);
  pData += sizeof(tmp32);

  tmp32 = *(uint32_t*)pData;
  lat2 = GARMIN_DEG(tmp32 >> 8);
  pData += sizeof(tmp32);

  tmp32 = *(uint32_t*)pData;
  lon1 = GARMIN_DEG(tmp32 >> 8);
  pData += sizeof(tmp32);

  size = *(uint32_t*)pData;
  pData += sizeof(uint32_t);

  //    printf("n %f e %f s %f w %f index: %i size: %i\n", lat1, lon2, lat2, lon1, index, size);

  return len + 2;
}

static const uint32_t var_fld_extract_mask[8] = {0x1FFFFFFF, 0x7F, 0x3FFF, 0x7F, 0x1FFFFF, 0x7F, 0x3FFF, 0x7F};
static const uint8_t var_fld_extract_bytes[8] = {4, 1, 2, 1, 3, 1, 2, 1};
static const uint8_t var_fld_extract_rshft[8] = {3, 1, 2, 1, 3, 1, 2, 1};

uint32_t CGarminRaster::getBlockLength(uint8_t val) {
  uint32_t CurValue = val;
  uint8_t Lower3Bits = CurValue & 7;

  uint32_t BlockLength = CurValue >> var_fld_extract_rshft[Lower3Bits];
  BlockLength &= var_fld_extract_mask[Lower3Bits];

  return BlockLength;
}
