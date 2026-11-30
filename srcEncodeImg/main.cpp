/**********************************************************************************************
    Copyright (C) 2020 Oliver Eichler <oliver.eichler@gmx.de>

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

#include <cpl_conv.h>
#include <gdal_priv.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "CException.h"
#include "CGarminEncoder.h"
#include "helpers/cp1252.h"
#include "version.h"

static std::string helpText(const std::string& tmpPath) {
  return "Usage: " _MKSTR(APPLICATION_NAME) " [options] <raster>\n"
         "Encode a raster map into a Garmin IMG file (" WHAT_STR ").\n"
         "\n"
         "The raster is any file GDAL reads, either one 8 bit band with a colour table or gray values, or\n"
         "red, green, blue and optionally alpha bands (other bands are ignored). Its projection must keep\n"
         "longitude and latitude lines straight: +proj=merc or +proj=longlat. It is cut into subfiles of\n"
         "5120 x 5120 px, at most 1000; tiles of one colour are left out.\n"
         "\n"
         "Options:\n"
         "  -o, --output <file>  IMG file to write, replaced if it exists. Default: test.img\n"
         "  -n, --name <name>    Map name, shown in the device's map list; at most 50 characters,\n"
         "                       stored in codepage 1252. Default: \"Taufers test map\"\n"
         "  -j <threads>         Subfiles encoded in parallel; 1 runs single threaded.\n"
         "                       Default: one per CPU core\n"
         "  --tmpdir <dir>       Existing folder for the working folder <raster name>_XXXXXX, which is\n"
         "                       removed at the end. Default: " +
         tmpPath +
         "\n"
         "  --keep               Keep the working folder (subfiles and MPS file).\n"
         "  -h, --help           Show this help.\n"
         "  -v, --version        Show the version.\n";
}

int main(int argc, char** argv) {
  std::string tmpPath = std::filesystem::temp_directory_path().string();
  while (tmpPath.size() > 1 && tmpPath.back() == '/') {
    tmpPath.pop_back();
  }

  CEncoderOptions options;
  options.tmpdir = tmpPath;
  std::string output = "test.img";
  std::string name = "Taufers test map";
  std::vector<std::string> sourcefiles;

  auto fail = [&](const std::string& msg) {
    std::cerr << msg << "\n" << helpText(tmpPath);
    exit(-1);
  };

  for (int i = 1; i < argc; i++) {
    const std::string arg = argv[i];
    // value of an option: "--tmpdir dir", "--tmpdir=dir", "-j 4", "-j4"
    auto value = [&](const std::string& name, const std::string& inline_) -> std::string {
      if (!inline_.empty()) {
        return inline_;
      }
      if (i + 1 >= argc) {
        fail("Missing value after '" + name + "'.");
      }
      return argv[++i];
    };

    // true for "-x", "-xvalue", "--long" and "--long=value"
    auto is = [&](const char* shortName, const char* longName) {
      const std::string s = shortName ? shortName : "";
      const std::string l = longName ? longName : "";
      return (!s.empty() && arg.rfind(s, 0) == 0) || (!l.empty() && (arg == l || arg.rfind(l + "=", 0) == 0));
    };
    // inline value of the option matched by is()
    auto inlineValue = [&](const char* shortName, const char* longName) -> std::string {
      if (longName && arg.rfind(std::string(longName), 0) == 0) {
        return arg.size() > strlen(longName) ? arg.substr(strlen(longName) + 1) : "";
      }
      return arg.substr(strlen(shortName));
    };

    if (arg == "-h" || arg == "--help") {
      std::cout << helpText(tmpPath);
      exit(0);
    } else if (arg == "-v" || arg == "--version") {
      std::cout << WHAT_STR << "\n";
      exit(0);
    } else if (is("-o", "--output")) {
      output = value(arg, inlineValue("-o", "--output"));
    } else if (is("-n", "--name")) {
      name = value(arg, inlineValue("-n", "--name"));
    } else if (arg == "--keep") {
      options.keep = true;
    } else if (arg == "--tmpdir" || arg.rfind("--tmpdir=", 0) == 0) {
      options.tmpdir = value(arg, arg.size() > 9 ? arg.substr(9) : "");
    } else if (arg.rfind("-j", 0) == 0) {
      const std::string& str = value(arg, arg.substr(2));
      try {
        options.numThreads = std::stoi(str);
      } catch (const std::exception&) {
        options.numThreads = 0;
      }
    } else if (arg.size() > 1 && arg[0] == '-') {
      fail("Unknown option '" + arg + "'.");
    } else {
      sourcefiles.push_back(arg);
    }
  }

  if (sourcefiles.size() != 1) {
    fail(sourcefiles.empty() ? "No raster given." : "Only one raster can be given.");
  }

  // checked before the tiles are encoded: the IMG header holds 50 characters
  const std::string name1252 = utf8ToCp1252(name);
  if (name1252.empty() || name1252.size() > 50) {
    fail("The map name must have 1 to 50 characters: '" + name + "'.");
  }

  int result = 0;
  GDALAllRegister();
  // no .aux.xml next to the tiles: every file in the working folder goes into the IMG
  CPLSetConfigOption("GDAL_PAM_ENABLED", "NO");
  try {
    CGarminEncoder encoder(sourcefiles[0], options);
    encoder.splitIntoTiles();
    encoder.createImage(output, name1252);
  } catch (const CException& e) {
    std::cerr << e.what();
    result = -1;
  }

  printf("\n\n\n");
  GDALDestroyDriverManager();
  return result;
}
