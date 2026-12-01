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

**********************************************************************************************/

#pragma once

#include <proj_x.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <numbers>
#include <string>
#include <vector>
#ifdef __MINGW32__
#undef LP
#endif

class IGarminStrTbl;

#define GARMIN_DEG(x) \
  ((x) < 0x800000 ? (double)(x) * 360.0 / 16777216.0 : (double)((x) - 0x1000000) * 360.0 / 16777216.0)
#define GARMIN_RAD(x)                                                 \
  ((x) < 0x800000 ? (double)(x) * (2 * std::numbers::pi) / 16777216.0 \
                  : (double)((x) - 0x1000000) * (2 * std::numbers::pi) / 16777216.0)
typedef uint8_t quint24[3];

#pragma pack(push, 1)
struct gmapsupp_imghdr_t {
  uint8_t xorByte = 0;  ///< 0x00000000
  uint8_t byte0x00000001_0x00000007[7] = {0};
  uint16_t version = 0;  ///< 0x00000008
  uint8_t upMonth = 0;   ///< 0x0000000A
  uint8_t upYear = 0;    ///< 0x0000000B
  uint8_t byte0x0000000C_0x0000000D[2] = {0};
  uint8_t supp = 0;         ///< 0x0000000E
  uint8_t checksum = 0;     ///< 0x0000000F
  char signature[7] = {0};  ///< 0x00000010 .. 0x00000016
  uint8_t byte0x00000017 = 0x2;
  uint16_t sectors1 = 0;   ///< 0x00000018 .. 0x00000019
  uint16_t heads1 = 0;     ///< 0x0000001A .. 0x0000001B
  uint16_t cylinders = 0;  ///< 0x0000001C .. 0x0000001D
  uint8_t byte0x0000001E_0x000000038[27] = {0};
  int16_t year = 0;      ///< 0x00000039 .. 0x0000003A
  int8_t month = 0;      ///< 0x0000003B
  int8_t day = 0;        ///< 0x0000003C
  int8_t hour = 0;       ///< 0x0000003D
  int8_t minute = 0;     ///< 0x0000003E
  int8_t second = 0;     ///< 0x0000003F
  int8_t offsetFAT = 0;  ///< 0x00000040
  char identifier[7];    ///< 0x00000041 .. 0x00000047
  uint8_t byte0x00000048;
  char desc1[20];         ///< 0x00000049 .. 0x0000005C
  uint16_t head2 = 0;     ///< 0x0000005D .. 0x0000005E
  uint16_t sectors2 = 0;  ///< 0x0000005F .. 0x00000060
  uint8_t e1 = 0;         ///< 0x00000061
  uint8_t e2 = 0;         ///< 0x00000062
  uint16_t nBlocks1;      ///< 0x00000063 .. 0x00000064
  char desc2[30];         ///< 0x00000065 .. 0x00000082
  uint8_t byte0x00000083_0x000001BE[0x13C] = {0};
  uint8_t startHead = 0;      ///< 0x000001BF
  uint8_t startSector = 1;    ///< 0x000001C0
  uint8_t startCylinder = 0;  ///< 0x000001C1
  uint8_t systemType = 0;     ///< 0x000001C2
  uint8_t endHead = 0;        ///< 0x000001C3
  uint8_t endSector = 0;      ///< 0x000001C4
  uint8_t endCylinder = 0;    ///< 0x000001C5
  uint32_t relSectors = 0;    ///< 0x000001C6..0x000001C9
  uint32_t nSectors = 0;      ///< 0x000001CA .. 0x000001CD
  uint8_t byte0x0000001CE_0x000001FD[0x30] = {0};
  uint16_t terminator = 0xAA55;  ///< 0x000001FE .. 0x000001FF

  uint32_t blocksize() { return 1 << (e1 + e2); }
  void print();
};

struct FATBlock_t {
  uint8_t flag;   ///< 0x00000000
  char name[8];   ///< 0x00000001 .. 0x00000008
  char type[3];   ///< 0x00000009 .. 0x0000000B
  uint32_t size;  ///< 0x0000000C .. 0x0000000F
  uint16_t part;  ///< 0x00000010 .. 0x00000011
  uint8_t byte0x00000012_0x0000001F[14];
  uint16_t blocks[240];  ///< 0x00000020 .. 0x000001FF
};

struct subfile_hdr_t {
  uint16_t size;
  char type[10];  ///< 0x00000002 .. 0x0000000B
  uint8_t byte0x0000000C;
  uint8_t flag;  ///< 0x0000000D
  int16_t year;
  int8_t month;
  int8_t day;
  int8_t hour;
  int8_t minute;
  int8_t second;

  void print();
};

struct gmp_hdr_t : public subfile_hdr_t {
  uint8_t byte0x00000015_0x00000018[4];
  uint32_t offsetTRE;
  uint32_t offsetRGN;
  uint32_t offsetLBL;
  uint32_t offsetNET;
  uint32_t offsetNOD;
  uint32_t offsetDEM;
  uint8_t byte0x00000031_0x00000034[4];

  void print();
};

struct hdr_tre_t : public subfile_hdr_t {
  quint24 northbound = {0};    ///< 0x00000015 .. 0x00000017
  quint24 eastbound = {0};     ///< 0x00000018 .. 0x0000001A
  quint24 southbound = {0};    ///< 0x0000001B .. 0x0000001D
  quint24 westbound = {0};     ///< 0x0000001E .. 0x00000020
                               ///< minLong cant be +180
  uint32_t tre1_offset = 0;    ///< 0x00000021 .. 0x00000024
  uint32_t tre1_size = 0;      ///< 0x00000025 .. 0x00000028
  uint32_t tre2_offset = 0;    ///< 0x00000029 .. 0x0000002C
  uint32_t tre2_size = 0;      ///< 0x0000002D .. 0x00000030
  uint32_t tre3_offset = 0;    ///< 0x00000031 .. 0x00000034
  uint32_t tre3_size = 0;      ///< 0x00000035 .. 0x00000038
  uint16_t tre3_rec_size = 0;  ///< 0x00000039 .. 0x0000003A
  uint8_t byte0x0000003B_0x0000003E[4] = {0};
  uint8_t POI_flags = 0;               ///< 0x0000003F
  quint24 render_prio = {0x14, 0, 0};  ///< 0x00000040 .. 0x00000042  // 0x0014
  uint8_t byte0x00000043_0x00000049[7] = {0x01, 0x03, 0x11, 0x00,
                                          0x01, 0x00, 0x00};  // 00 01 08 24 00 01 00 00 to be investigated
  uint32_t tre4_offset = 0;                                   ///< 0x0000004A .. 0x0000004D
  uint32_t tre4_size = 0;                                     ///< 0x0000004E .. 0x00000051
  uint16_t tre4_rec_size = 0;                                 ///< 0x00000052 .. 0x00000053
  uint8_t byte0x00000054_0x00000057[4] = {0};
  uint32_t tre5_offset = 0;    ///< 0x00000058 .. 0x0000005B
  uint32_t tre5_size = 0;      ///< 0x0000005C .. 0x0000005F
  uint16_t tre5_rec_size = 0;  ///< 0x00000060 .. 0x00000061
  uint8_t byte0x00000062_0x00000065[4] = {0};
  uint32_t tre6_offset = 0;    ///< 0x00000066 .. 0x00000069
  uint32_t tre6_size = 0;      ///< 0x0000006A .. 0x0000006D
  uint16_t tre6_rec_size = 0;  ///< 0x0000006E .. 0x0000006F
  uint8_t byte0x00000070_0x00000073[4] = {0};
  /*-----------------------------------------------------*/
  uint32_t map_id = 0;  ///< 0x00000074 .. 0x00000077
  uint8_t byte0x00000078_0x0000007B[4] = {0};
  // Object groups V2 (CTreGroup2).
  uint32_t tre7_offset = 0;                    ///< 0x0000007C .. 0x0000007F  //Groups2Offset
  uint32_t tre7_size = 0;                      ///< 0x00000080 .. 0x00000083  //dwGroups2Length
  uint16_t tre7_rec_size = 0;                  ///< 0x00000084 .. 0x00000085  //wGroup2RecSize
  uint8_t byte0x00000086_0x00000089[4] = {0};  // 01 00 00 00
  // Order: polyline, polygon, POI; each sorted by type (1 type 1 levels 1
  // subtype)
  uint32_t tre8_offset = 0;       ///< 0x0000008A .. 0x0000008D
  uint32_t tre8_size = 0;         ///< 0x0000008E .. 0x00000091
  uint16_t tre8_rec_size = 0;     ///< 0x00000092 .. 0x00000093
  uint16_t polyl2_types_num = 0;  ///< 0x00000094 .. 0x00000095
  uint16_t polyg2_types_num = 0;  ///< 0x00000096 .. 0x00000097
  uint16_t poi2_types_num = 0;    ///< 0x00000098 .. 0x00000099

  /*-----------------------------------------------------*/
  uint8_t key[16] = {0};  ///< 0x0000009A .. 0x000000A5
  // mv.calculate();

  uint8_t byte0x000000AA_0x000000AD[4] = {0};
  uint32_t tre9_offset;    ///< 0x000000AE .. 0x000000B1
  uint32_t tre9_size;      ///< 0x000000B2 .. 0x000000B5
  uint16_t tre9_rec_size;  ///< 0x000000B6 .. 0x000000B7
  uint8_t byte0x000000B8_0x000000BB[4] = {0};
  uint32_t tre10_offset;    ///< 0x000000BC .. 0x000000BF
  uint32_t tre10_size;      ///< 0x000000C0 .. 0x000000C3
  uint16_t tre10_rec_size;  ///< 0x000000C4 .. 0x000000C5
  uint8_t byte0x000000C6_0x000000CE[9] = {0};
  uint32_t map_number;  ///< 0x00000CF .. 0x000000D2  // map number as hex

  void print(uint32_t offset);
};

struct hdr_rgn_t : public subfile_hdr_t {
  uint32_t offset1 = 0;        ///< 0x00000015 .. 0x00000018
  uint32_t length1 = 0;        ///< 0x00000019 .. 0x0000001C
  uint32_t offset_polyg2 = 0;  ///< 0x0000001D .. 0x00000020
  uint32_t length_polyg2 = 0;  ///< 0x00000021 .. 0x00000024
  uint8_t byte0x00000025_0x00000038[20] = {0};
  uint32_t offset_polyl2 = 0;  ///< 0x00000039 .. 0x0000003C
  uint32_t length_polyl2 = 0;  ///< 0x0000003D .. 0x00000040
  uint8_t byte0x00000041_0x00000054[20] = {0};
  uint32_t offset_point2 = 0;  ///< 0x00000055 .. 0x00000058
  uint32_t length_point2 = 0;  ///< 0x00000059 .. 0x0000005C
  uint8_t byte0x0000005D_0x00000070[20] = {0};
  uint32_t offset2 = 0;  ///< 0x00000071 .. 0x00000074
  uint32_t length2 = 0;  ///< 0x00000075 .. 0x00000078
  uint32_t unknown = 0;  ///< 0x00000079 .. 0x0000007C
  void print(uint32_t offset);
};

struct hdr_lbl_t : public subfile_hdr_t {
  uint32_t lbl1_offset = 0;    ///< 0x00000015 .. 0x00000018
  uint32_t lbl1_length = 0;    ///< 0x00000019 .. 0x0000001C
  uint8_t addr_shift = 0;      ///< 0x0000001D
  uint8_t coding = 0;          ///< 0x0000001E
  uint32_t lbl2_offset = 0;    ///< 0x0000001F .. 0x00000022   // not used
  uint32_t lbl2_length = 0;    ///< 0x00000023 .. 0x00000026
  uint16_t lbl2_rec_size = 0;  ///< 0x00000027 .. 0x00000028
  uint8_t byte0x00000029_0x0000002C[4] = {0};
  uint32_t lbl3_offset = 0;    ///< 0x0000002D .. 0x00000030   // not used
  uint32_t lbl3_length = 0;    ///< 0x00000031 .. 0x00000034
  uint16_t lbl3_rec_size = 0;  ///< 0x00000035 .. 0x00000036
  uint8_t byte0x00000037_0x0000003A[4] = {0};
  uint32_t lbl4_offset = 0;    ///< 0x0000003B .. 0x0000003E   // not used
  uint32_t lbl4_length = 0;    ///< 0x0000003F .. 0x00000042
  uint16_t lbl4_rec_size = 0;  ///< 0x00000043 .. 0x00000044
  uint8_t byte0x00000045_0x00000048[4] = {0};
  uint32_t lbl5_offset = 0;    ///< 0x00000049 .. 0x0000004C   // not used
  uint32_t lbl5_length = 0;    ///< 0x0000004D .. 0x00000050
  uint16_t lbl5_rec_size = 0;  ///< 0x00000051 .. 0x00000052
  uint8_t byte0x00000053_0x00000056[4] = {0};
  uint32_t lbl6_offset = 0;     ///< 0x00000057 .. 0x0000005A   // not used
  uint32_t lbl6_length = 0;     ///< 0x0000005B .. 0x0000005E
  uint8_t lbl6_addr_shift = 0;  ///< 0x0000005F
  uint8_t lbl6_glob_mask = 0;   ///< 0x00000060
  uint8_t byte0x00000061_0x00000063[3] = {0};
  uint32_t lbl7_offset = 0;    ///< 0x00000064 .. 0x00000067   // not used
  uint32_t lbl7_length = 0;    ///< 0x00000068 .. 0x0000006B
  uint16_t lbl7_rec_size = 0;  ///< 0x0000006C .. 0x0000006D
  uint8_t byte0x0000006E_0x00000071[4] = {0};
  uint32_t lbl8_offset = 0;    ///< 0x00000072 .. 0x00000075   // not used
  uint32_t lbl8_length = 0;    ///< 0x00000076 .. 0x00000079
  uint16_t lbl8_rec_size = 0;  ///< 0x0000007A .. 0x0000007B
  uint8_t byte0x0000007C_0x0000007F[4] = {0};
  uint32_t lbl9_offset = 0;    ///< 0x00000080 .. 0x00000083   // not used
  uint32_t lbl9_length = 0;    ///< 0x00000084 .. 0x00000087
  uint16_t lbl9_rec_size = 0;  ///< 0x00000088 .. 0x00000089
  uint8_t byte0x0000008A_0x0000008D[4] = {0};
  uint32_t lbl10_offset = 0;    ///< 0x0000008E .. 0x00000091   // not used
  uint32_t lbl10_length = 0;    ///< 0x00000092 .. 0x00000095
  uint16_t lbl10_rec_size = 0;  ///< 0x00000096 .. 0x00000097
  uint8_t byte0x00000098_0x0000009B[4] = {0};
  uint32_t lbl11_offset = 0;    ///< 0x0000009C .. 0x0000009F   // not used
  uint32_t lbl11_length = 0;    ///< 0x000000A0 .. 0x000000A3
  uint16_t lbl11_rec_size = 0;  ///< 0x000000A4 .. 0x000000A5
  uint8_t byte0x000000A6_0x000000A9[4] = {0};
  uint16_t codepage = 0;                       ///< 0x000000AA .. 0x000000AB  optional check length
  uint8_t byte0x000000AC_0x000000AF[4] = {0};  // 07 00 02 80 or 12 00 01 80
  uint32_t lbl12_offset = 0;                   ///< 0x000000B0 .. 0x000000B3
  uint32_t lbl12_length = 0;                   ///< 0x000000B4 .. 0x000000B7
  uint32_t lbl13_offset = 0;                   ///< 0x000000B8 .. 0x000000BB
  uint32_t lbl13_length = 0;                   ///< 0x000000BC .. 0x000000BF
  uint16_t lbl13_rec_size = 0;                 ///< 0x000000C0 .. 0x000000C1
  uint8_t byte0x000000C2_0x000000C3[2] = {0};
  uint32_t lbl14_offset = 0;    ///< 0x000000C4 .. 0x000000C7
  uint32_t lbl14_length = 0;    ///< 0x000000C8 .. 0x000000CB
  uint16_t lbl14_rec_size = 0;  ///< 0x000000CC .. 0x000000CD
  uint8_t byte0x000000CE_0x000000CF[2] = {0};
  uint32_t lbl15_offset = 0;    ///< 0x000000D0 .. 0x000000D3
  uint32_t lbl15_length = 0;    ///< 0x000000D4 .. 0x000000D7
  uint16_t lbl15_rec_size = 0;  ///< 0x000000D8 .. 0x000000D9
  uint8_t byte0x000000DA_0x000000DD[4] = {0};
  uint32_t lbl16_offset = 0;    ///< 0x000000DE .. 0x000000E1
  uint32_t lbl16_length = 0;    ///< 0x000000E2 .. 0x000000E5
  uint16_t lbl16_rec_size = 0;  ///< 0x000000E6 .. 0x000000E7
  uint8_t byte0x000000E8_0x000000EB[4] = {0};
  uint32_t lbl17_offset = 0;    ///< 0x000000EC .. 0x000000EF
  uint32_t lbl17_length = 0;    ///< 0x000000F0 .. 0x000000F3
  uint16_t lbl17_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
  uint8_t byte0x000000F6_0x000000F9[4] = {0};
  uint32_t lbl18_offset = 0;    ///< 0x000000EC .. 0x000000EF
  uint32_t lbl18_length = 0;    ///< 0x000000F0 .. 0x000000F3
  uint16_t lbl18_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
  uint8_t byte0x00000104_0x00000107[4] = {0};
  uint32_t lbl19_offset = 0;    ///< 0x000000EC .. 0x000000EF
  uint32_t lbl19_length = 0;    ///< 0x000000F0 .. 0x000000F3
  uint16_t lbl19_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
  uint8_t byte0x00000112_0x00000115[4] = {0};
  uint32_t lbl20_offset = 0;    ///< 0x000000EC .. 0x000000EF
  uint32_t lbl20_length = 0;    ///< 0x000000F0 .. 0x000000F3
  uint16_t lbl20_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
  uint8_t byte0x00000120_0x00000123[4] = {0};
  uint32_t lbl21_offset = 0;    ///< 0x000000EC .. 0x000000EF
  uint32_t lbl21_length = 0;    ///< 0x000000F0 .. 0x000000F3
  uint16_t lbl21_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
  uint8_t byte0x0000012E_0x00000131[4] = {0};
  uint32_t lbl22_offset = 0;    ///< 0x000000EC .. 0x000000EF
  uint32_t lbl22_length = 0;    ///< 0x000000F0 .. 0x000000F3
  uint16_t lbl22_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
  uint8_t byte0x0000013C_0x0000013F[4] = {0};
  uint32_t lbl23_offset = 0;    ///< 0x000000EC .. 0x000000EF
  uint32_t lbl23_length = 0;    ///< 0x000000F0 .. 0x000000F3
  uint16_t lbl23_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
  uint8_t byte0x0000014A_0x0000014D[4] = {0};
  uint32_t lbl24_offset = 0;    ///< 0x000000EC .. 0x000000EF
  uint32_t lbl24_length = 0;    ///< 0x000000F0 .. 0x000000F3
  uint16_t lbl24_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
  uint8_t byte0x0000015A_0x0000015B[2] = {0};
  uint32_t lbl25_offset;    ///< 0x000000EC .. 0x000000EF
  uint32_t lbl25_length;    ///< 0x000000F0 .. 0x000000F3
  uint16_t lbl25_rec_size;  ///< 0x000000F4 .. 0x000000F5
  uint8_t byte0x00000165_0x00000168[4] = {0};
  uint32_t lbl26_offset = 0;    ///< 0x000000EC .. 0x000000EF
  uint32_t lbl26_length = 0;    ///< 0x000000F0 .. 0x000000F3
  uint16_t lbl26_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
  uint8_t byte0x00000172_0x00000175[4] = {0};
  uint32_t lbl27_offset = 0;    ///< 0x000000EC .. 0x000000EF
  uint32_t lbl27_length = 0;    ///< 0x000000F0 .. 0x000000F3
  uint16_t lbl27_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
  uint8_t byte0x00000180_0x00000183[4] = {0};
  uint32_t lbl28_offset = 0;    ///< 0x000000EC .. 0x000000EF   // list of JPG offsets into LBL29
  uint32_t lbl28_length = 0;    ///< 0x000000F0 .. 0x000000F3
  uint16_t lbl28_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
  uint8_t byte0x0000018E_0x00000191[4] = {0};
  uint32_t lbl29_offset = 0;    ///< 0x000000EC .. 0x000000EF   // all JPGs
  uint32_t lbl29_length = 0;    ///< 0x000000F0 .. 0x000000F3
  uint32_t lbl30_offset = 0;    ///< 0x000000EC .. 0x000000EF
  uint32_t lbl30_length = 0;    ///< 0x000000F0 .. 0x000000F3
  uint16_t lbl30_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
  uint8_t byte0x000001A4_0x000001A5[2] = {0};
  uint32_t lbl31_offset = 0;    ///< 0x000000EC .. 0x000000EF
  uint32_t lbl31_length = 0;    ///< 0x000000F0 .. 0x000000F3
  uint16_t lbl31_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
  uint8_t byte0x000001B0_0x000001B1[2] = {0};
  uint32_t lbl32_offset = 0;    ///< 0x000000EC .. 0x000000EF
  uint32_t lbl32_length = 0;    ///< 0x000000F0 .. 0x000000F3
  uint16_t lbl32_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
  uint8_t byte0x000001BC_0x000001BD[2] = {0};
  uint32_t lbl33_offset = 0;    ///< 0x000000EC .. 0x000000EF
  uint32_t lbl33_length = 0;    ///< 0x000000F0 .. 0x000000F3
  uint16_t lbl33_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
  uint8_t byte0x000001C8_0x000001C9[2] = {0};
  uint32_t lbl34_offset = 0;    ///< 0x000000EC .. 0x000000EF
  uint32_t lbl34_length = 0;    ///< 0x000000F0 .. 0x000000F3
  uint16_t lbl34_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
  uint8_t byte0x000001D4_0x000001D7[4] = {0};
  uint32_t lbl35_offset = 0;    ///< 0x000000EC .. 0x000000EF
  uint32_t lbl35_length = 0;    ///< 0x000000F0 .. 0x000000F3
  uint16_t lbl35_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
  uint8_t byte0x000001E2_0x000001E5[4] = {0};
  uint32_t lbl36_offset = 0;    ///< 0x000000EC .. 0x000000EF
  uint32_t lbl36_length = 0;    ///< 0x000000F0 .. 0x000000F3
  uint16_t lbl36_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
  uint8_t byte0x000001F0_0x000001F1[2] = {0};
  uint32_t lbl37_offset = 0;    ///< 0x000000EC .. 0x000000EF
  uint32_t lbl37_length = 0;    ///< 0x000000F0 .. 0x000000F3
  uint16_t lbl37_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
  uint8_t byte0x000001FC_0x000001FF[4] = {0};

  void print(uint32_t offset);
};

struct hdr_net_t : public subfile_hdr_t {
  hdr_net_t() { memset(this, 0, sizeof(hdr_net_t)); }
};

struct hdr_nod_t : public subfile_hdr_t {
  hdr_nod_t() { memset(this, 0, sizeof(hdr_nod_t)); }
};

struct hdr_dem_t : public subfile_hdr_t {
  hdr_dem_t() { memset(this, 0, sizeof(hdr_dem_t)); }

  uint32_t flags;
  uint16_t zoomLevels;
  uint8_t byte0x0000001B_0x0000001D[4];
  uint16_t rec_size;
  uint32_t offset_block3;
  uint8_t byte0x00000025_0x00000029[4];

  void print(uint32_t offset);
};

struct tre_1_t {
  uint8_t zoom;
  uint8_t bits;
  uint16_t subdiv;

  void print() { printf("zoom: %02X bits: %i subdiv: %i\n", zoom, bits, subdiv); }
};

// map subdivision definition, without pointer to the lower level subparts
struct tre_2_t {
  quint24 rgn_offset;
  uint8_t elements;
  quint24 center_lng;
  quint24 center_lat;
  uint16_t width_trm;
#define TRE_SUBDIV_WIDTH(r) (r->width_trm & 0x7FFF)
#define TRE_SUBDIV_TERM(r) ((r->width_trm & 0x8000) != 0)
  uint16_t height;
};

// pointer to the lower level subparts
struct tre_2_next_t : public tre_2_t {
  uint16_t next;
};

struct tre_7_t {
  uint32_t offsetPolygons;
  uint32_t offsetPolyline;
  uint32_t offsetPoints;
  uint8_t btObjects;
};

struct maplevel_t {
  maplevel_t() { memset(this, 0, sizeof(maplevel_t)); }

  bool inherit;
  uint8_t zoom;
  uint8_t bits;
  uint16_t subdiv;
};

struct subdiv_t {
  subdiv_t() { memset(this, 0, sizeof(subdiv_t)); }

  uint32_t n;
  /// section of next level
  uint16_t next;
  /// end of section group
  bool terminate;
  /// offset into the subfile's RGN part
  uint32_t rgn_start;
  /// end of section in RGN part (last offset = rgn_end - 1)
  uint32_t rgn_end;

  /// there are points stored in the RGN subsection
  bool hasPoints;
  /// there are indexed points stored in the RGN subsection
  bool hasIdxPoints;
  /// there are polylines stored in the RGN subsection
  bool hasPolylines;
  /// there are polygons stored in the RGN subsection
  bool hasPolygons;

  /// the center longitude of the area covered by this subdivision
  int32_t iCenterLng;
  /// the center latitude of the area covered by this subdivision
  int32_t iCenterLat;

  /// north boundary of area covered by this subsection []
  double north;
  /// east boundary of area covered by this subsection []
  double east;
  /// south boundary of area covered by this subsection []
  double south;
  /// west boundary of area covered by this subsection []
  double west;

  /// number of left shifts for RGN data
  uint32_t shift;
  /// map level this subdivision is shown
  uint32_t level;

  uint32_t offsetPolygons2;
  uint32_t lengthPolygons2;
  uint32_t offsetPoints2;
  uint32_t lengthPoints2;
  uint32_t offsetPolylines2;
  uint32_t lengthPolylines2;

  maplevel_t* maplevel;

  uint32_t nTiles;

  void print() const;
};

#pragma pack(pop)

struct tile_t {
  void print() const;

  uint32_t offset = 0;
  double lon1 = 0;
  double lat1 = 0;
  double lon2 = 0;
  double lat2 = 0;

  uint32_t w = 0;
  uint32_t h = 0;

  double scaleX = 0.0;
  double scaleY = 0.0;

  /// decoded JPEG, rgb interleaved, w x h pixels
  std::vector<uint8_t> rgb;

  bool isSingleColor() const {
    for (size_t i = 3; i < rgb.size(); i++) {
      if (rgb[i] != rgb[i % 3]) {
        return false;
      }
    }
    return true;
  }
};

struct subfile_part_t {
  subfile_part_t() : offset(0), size(0) {}
  uint32_t offset;
  uint32_t size;
};

struct subfile_t {
  std::string name;
  std::map<std::string, subfile_part_t> parts;
  /// the part of the given type, offset and size 0 if the subfile has none
  subfile_part_t part(const std::string& type) const {
    auto it = parts.find(type);
    return it == parts.end() ? subfile_part_t() : it->second;
  }

  hdr_tre_t hdrTRE;
  hdr_rgn_t hdrRGN;
  hdr_lbl_t hdrLBL;
  hdr_nod_t hdrNOD;
  hdr_net_t hdrNET;
  hdr_dem_t hdrDEM;
  std::vector<maplevel_t> mapLevels;
  std::vector<subdiv_t> subdivs;
  uint32_t nSubdivsNext = 0;

  std::shared_ptr<IGarminStrTbl> strtbl;
};

#define TRE_MAP_LEVEL(r) ((r)->zoom & 0x0f)
#define TRE_MAP_INHER(r) (((r)->zoom & 0x80) != 0)
