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

#include <point.h>

#include <cmath>
#include <map>
#include <vector>

extern double MIN_DELTA;

struct CPointFLess {
  bool operator()(const CPointF& p1, const CPointF& p2) const { return p1.x < p2.x || (p1.x == p2.x && p1.y < p2.y); }
};

/** Map keyed by points; a point within MIN_DELTA (Manhattan distance) of a key addresses that key. */
template <typename T>
class CFuzzyMap {
 public:
  CFuzzyMap() {}
  virtual ~CFuzzyMap() = default;

  bool contains(const CPointF& p) const {
    for (const auto& [key, value] : map) {
      if (near(key, p)) {
        return true;
      }
    }
    return false;
  }

  T& operator[](const CPointF& p) {
    for (auto& [key, value] : map) {
      if (near(key, p)) {
        return value;
      }
    }
    return map[p];
  }

  std::vector<CPointF> keys() const {
    std::vector<CPointF> result;
    for (const auto& [key, value] : map) {
      result.push_back(key);
    }
    return result;
  }
  int size() const { return map.size(); }

 private:
  static bool near(const CPointF& a, const CPointF& b) {
    return std::fabs(a.x - b.x) + std::fabs(a.y - b.y) < MIN_DELTA;
  }

  std::map<CPointF, T, CPointFLess> map;
};
