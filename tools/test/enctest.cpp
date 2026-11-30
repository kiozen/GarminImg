// Tests for the GarminImg encoder fixes. Links against the encoder's object files.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "CException.h"
#include "CFileGmp.h"
#include "CFileImg.h"
#include "helpers/bytes.h"
#include "helpers/strings.h"
#include "items/CTile.h"
#include "sections/CLbl1.h"
#include "types/CMapLevel.h"
#include "types/CSubdiv.h"

static int failures = 0;
static void check(bool ok, const std::string& what) {
  std::cout << (ok ? "PASS " : "FAIL ") << what << std::endl;
  if (!ok) {
    failures++;
  }
}

static std::string hex(const bytes_t& b, const char* sep = "") {
  std::string s;
  char buf[4];
  for (size_t i = 0; i < b.size(); i++) {
    snprintf(buf, sizeof(buf), "%02x", b[i]);
    s += (i ? sep : "") + std::string(buf);
  }
  return s;
}

static bytes_t sectionBytes(ISection& s) {
  std::stringstream f(std::ios::in | std::ios::out | std::ios::binary);
  s.write(f);
  const std::string& str = f.str();
  return bytes_t(str.begin(), str.end());
}

static bool contains(const std::string& str, const char* what) { return str.find(what) != std::string::npos; }

int main(int argc, char** argv) {
  if (argc < 3) {
    std::cerr << "usage: enctest <out dir> <small.jpg>\n";
    return 2;
  }
  const std::filesystem::path out = argv[1];  // folder for files handed to the Python checks
  const std::string jpeg = argv[2];           // any small JPEG

  // #10: label flag only with a label
  {
    CMapLevel level(0, 24);
    CSubdiv subdiv(level, 1, 50.83, 15.56, 50.78, 15.49);
    CTile noLabel(0, 1000, 0);
    noLabel.setBoundaries(50.83, 15.50, 50.82, 15.49);
    noLabel.setIndexBytes(1);
    CTile withLabel(0, 1000, 12);
    withLabel.setBoundaries(50.83, 15.50, 50.82, 15.49);
    withLabel.setIndexBytes(1);
    const bytes_t a = noLabel.encode(subdiv);
    const bytes_t b = withLabel.encode(subdiv);
    check(a[1] == 0x93, "#10 no label: subtype byte " + hex({a[1]}) + " == 0x93");
    check(b[1] == 0xb3, "#10 with label: subtype byte " + hex({b[1]}) + " == 0xb3");
    check(b.size() - a.size() == 3,
          "#10 label adds 3 bytes: " + std::to_string(b.size()) + " vs " + std::to_string(a.size()));
  }

  // #11: outlines written for the Python decoder
  {
    std::ofstream ts(out / "outlines.txt");
    const std::vector<std::pair<std::string, std::vector<CPointF>>> cases = {
        {"rectangle", {{15.49, 50.82}, {15.50, 50.82}, {15.50, 50.83}, {15.49, 50.83}}},
        {"stair up-right", {{15.49, 50.79}, {15.495, 50.795}, {15.50, 50.80}, {15.51, 50.81}}},
        {"zigzag", {{15.49, 50.79}, {15.52, 50.81}, {15.50, 50.78}, {15.55, 50.82}, {15.51, 50.80}}},
        {"one segment", {{15.49, 50.79}, {15.53, 50.81}}},
    };
    for (int zoom : {0, 1, 2}) {
      CMapLevel level(zoom, 24 - zoom);
      CSubdiv subdiv(level, 1, 50.84, 15.56, 50.77, 15.48);
      for (const auto& [name, poly] : cases) {
        CTile tile(0, 1000, 0);
        tile.points() = poly;
        tile.setIndexBytes(1);
        const bytes_t rec = tile.encode(subdiv);
        ts << name << "|" << zoom << "|" << subdiv.center().getLongitude() << "|" << subdiv.center().getLatitude()
           << "|" << hex(rec) << "|";
        for (const CPointF& p : poly) {
          const mapunit_t lon = degToMapUnit(p.x);
          const mapunit_t lat = degToMapUnit(p.y);
          ts << (subdiv.center().getLongitude() + (subdiv.roundLonToLocalShifted(lon) << zoom)) << ","
             << (subdiv.center().getLatitude() + (subdiv.roundLatToLocalShifted(lat) << zoom)) << ";";
        }
        ts << "\n";
      }
    }
  }

  // #14: codepage 1252
  {
    CLbl1 lbl1;
    lbl1.add("Gröden – € ñ");
    const bytes_t b = sectionBytes(lbl1);
    const std::string exp(
        "Gr\xf6"
        "den \x96 \x80 \xf1",
        12);
    bytes_t expected(exp.begin(), exp.end());
    expected.push_back(0);
    check(b == expected, "#14 cp1252 bytes " + hex(b, " ") + " == " + hex(expected, " "));
  }

  // index width at the 256/257 boundary, read back by Python from the written GMPs
  for (int count : {256, 257}) {
    const std::string name = "0155" + zeroPadded(count, 4);
    CFileGmp gmp(name);
    const CSubdiv::number_t n = gmp.addSubdiv(0, 50.84, 15.56, 50.77, 15.48).number();
    for (int i = 0; i < count; i++) {
      gmp.addTile(jpeg, 50.83, 15.50, 50.82, 15.49, {n});
    }
    gmp.write(out);
    std::cout << "wrote " << name << ".gmp with " << count << " tiles" << std::endl;
  }

  // more than 65536 tiles in one subfile
  {
    CFileGmp gmp("01559999");
    for (int i = 0; i < 0x10001; i++) {
      gmp.addTile(jpeg, 50.83, 15.50, 50.82, 15.49, {});
    }
    std::string msg;
    try {
      gmp.write(out);
    } catch (const CException& e) {
      msg = e.what();
    }
    check(contains(msg, "at most 65536"), "65537 tiles rejected: " + msg);
  }

  // a file over 4 GB cannot be an IMG entry
  {
    std::string msg;
    try {
      CFileImg img;
      img << out / "sparse.bin";
    } catch (const CException& e) {
      msg = e.what();
    }
    check(contains(msg, "larger than the 4 GB"), "file over 4 GB rejected: " + msg);
  }

  // more than 0xFFFE blocks in the IMG: two files of 2.2 GB
  {
    std::string msg;
    try {
      CFileImg img;
      img << out / "sparse1.bin" << out / "sparse2.bin";
      img.finalize();
    } catch (const CException& e) {
      msg = e.what();
    }
    check(contains(msg, "more than 65534 blocks"), "IMG over 0xFFFE blocks rejected: " + msg);
  }

  // a second IMG numbers its blocks from 0 again
  {
    CFileImg img;
    img << std::filesystem::path(jpeg);
    img.finalize();
    check(CFatBlock::blockcount() == 2,
          "second IMG starts at block 0: " + std::to_string(CFatBlock::blockcount()) + " blocks");
  }

  // what() stays valid after the temporary is gone
  {
    CException e(std::string("Täst message"));
    const char* p = e.what();
    std::string noise(4096, 'x');
    check(std::string(p) == "Täst message", std::string("CException::what(): '") + p + "'");
  }

  std::cout << (failures ? "FAILED: " : "all passed, failures: ") << failures << std::endl;
  return failures ? 1 : 0;
}
