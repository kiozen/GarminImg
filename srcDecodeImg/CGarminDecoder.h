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

#pragma once

#include <fstream>
#include <map>
#include <mutex>
#include <string>

#include "CFuzzyMap.h"
#include "Garmin.h"

class GDALDriverManager;
class GDALDriver;

struct CDecoderOptions {
  int numThreads = -1;      ///< 1 runs single threaded, more than 1 sets the thread count, else one per core
  bool dryRun = false;      ///< read everything, export nothing
  bool allowEmpty = false;  ///< export tiles of a single colour too
};

class CGarminDecoder {
 public:
  CGarminDecoder(const std::string& filename, const CDecoderOptions& options);
  virtual ~CGarminDecoder() = default;

  void loadBasics();
  void dumpSubfiles();
  void analyse();

 private:
  void print(const char* format, ...);
  void readFAT(std::ifstream& file);
  void readSubfiles(std::ifstream& file);
  void readGMP(std::ifstream& file, subfile_t& subfile);
  void readMapLevels(std::ifstream& file, subfile_t& subfile);
  void readSubdivInfo(std::ifstream& file, subfile_t& subfile);
  void readSubdivInfoExt(std::ifstream& file, subfile_t& subfile);
  void readStringTable(std::ifstream& file, subfile_t& subfile);
  void readTre8(std::ifstream& file, subfile_t& subfile);
  void readMPS(std::ifstream& file, subfile_t& subfile);
  void readProductInfo(std::ifstream& file);
  void readMapInfo(std::ifstream& file);
  std::string readRawString(std::ifstream& file);

  void readTRE(std::ifstream& file, subfile_t& subfile);
  void readRGN(std::ifstream& file, subfile_t& subfile);
  void readLBL(std::ifstream& file, subfile_t& subfile);

  void processSubfile(const subfile_t& subfile);

  CDecoderOptions options;
  std::string filename;
  std::string basename;
  std::map<std::string, subfile_t> subfiles;
  std::mutex mutex;
  CFuzzyMap<std::string> outputPaths;
  GDALDriverManager* drvman = nullptr;
  GDALDriver* driver = nullptr;
};
