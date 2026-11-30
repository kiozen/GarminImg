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

#include <gdal_priv.h>

#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include "CException.h"
#include "CFuzzyMap.h"
#include "CGarminDecoder.h"
#include "version.h"

double MIN_DELTA = 0.00001;

static std::string helpText() {
  return "Usage: " _MKSTR(APPLICATION_NAME) " [options] <file.img>\n"
         "Export the raster tiles of a Garmin IMG file as GeoTIFF (" WHAT_STR ").\n"
         "\n"
         "Prints the IMG's headers, FAT, map levels and subdivisions, then writes one GeoTIFF per subfile and\n"
         "resolution into the current folder: <img name>_<n>/<subfile>.tif, n counting the resolutions found.\n"
         "Last, the raster records of the most detailed level are listed with their decoded outlines.\n"
         "\n"
         "Options:\n"
         "  -j <threads>         Subfiles exported in parallel; 1 runs single threaded.\n"
         "                       Default: one per CPU core\n"
         "  --d-scale <scale>    Tiles whose pixel sizes differ by less (degrees, |dx| + |dy|) share a\n"
         "                       resolution. Default: 0.00001\n"
         "  --dry-run            Read and print everything, write no GeoTIFF.\n"
         "  --allow-empty        Export tiles of a single colour too.\n"
         "  -h, --help           Show this help.\n"
         "  -v, --version        Show the version.\n";
}

int main(int argc, char** argv) {
  CDecoderOptions options;
  std::vector<std::string> files;

  auto fail = [&](const std::string& msg) {
    std::cerr << msg << "\n" << helpText();
    exit(1);
  };

  for (int i = 1; i < argc; i++) {
    const std::string arg = argv[i];
    // value of an option: "--d-scale 0.1", "--d-scale=0.1", "-j 4", "-j4"
    auto value = [&](const std::string& inline_) -> std::string {
      if (!inline_.empty()) {
        return inline_;
      }
      if (i + 1 >= argc) {
        fail("Missing value after '" + arg + "'.");
      }
      return argv[++i];
    };

    if (arg == "-h" || arg == "--help") {
      std::cout << helpText();
      exit(0);
    } else if (arg == "-v" || arg == "--version") {
      std::cout << WHAT_STR << "\n";
      exit(0);
    } else if (arg == "--dry-run") {
      options.dryRun = true;
    } else if (arg == "--allow-empty") {
      options.allowEmpty = true;
    } else if (arg == "--d-scale" || arg.rfind("--d-scale=", 0) == 0) {
      const std::string& str = value(arg.size() > 10 ? arg.substr(10) : "");
      try {
        MIN_DELTA = std::stod(str);
      } catch (const std::exception&) {
        fail("Invalid value for --d-scale: '" + str + "'.");
      }
    } else if (arg.rfind("-j", 0) == 0) {
      const std::string& str = value(arg.substr(2));
      try {
        options.numThreads = std::stoi(str);
      } catch (const std::exception&) {
        options.numThreads = 0;
      }
    } else if (arg.size() > 1 && arg[0] == '-') {
      fail("Unknown option '" + arg + "'.");
    } else {
      files.push_back(arg);
    }
  }

  if (files.size() != 1) {
    fail(files.empty() ? "No IMG file given." : "Only one IMG file can be given.");
  }

  int result = 0;
  GDALAllRegister();
  try {
    CGarminDecoder decoder(files[0], options);
    decoder.loadBasics();
    decoder.dumpSubfiles();
    decoder.analyse();
  } catch (const CException& e) {
    fflush(stdout);
    fflush(stderr);
    std::cerr << std::endl << "Kaboom!" << std::endl << e.what();
    result = -1;
  }

  printf("\n\n\n");
  GDALDestroyDriverManager();
  return result;
}
