/**********************************************************************************************
    Copyright (C) 2021 Oliver Eichler <oliver.eichler@gmx.de>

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

#ifndef PROJ_X_H
#define PROJ_X_H

#include <proj.h>

#include <string>

#include "point.h"

#define RAD_TO_DEG 57.295779513082321
#define DEG_TO_RAD .017453292519943296

class CProj {
 public:
  CProj() = delete;
  CProj(const std::string& crsSrc, const std::string& crsTar);
  virtual ~CProj();

  void init(const char* crsSrc, const char* crsTar);

  void transform(double& lon, double& lat, PJ_DIRECTION dir) const;
  void transform(CPointF& pt, PJ_DIRECTION dir) const;
  bool isValid() const { return nullptr != _pj; }
  bool isSrcLatLong() const { return _isSrcLatLong; }
  bool isTarLatLong() const { return _isTarLatLong; }

  std::string getProjTar() const { return isValid() ? _strProjTar : ""; }
  std::string getProjSrc() const { return isValid() ? _strProjSrc : ""; }

 private:
  void _transform(double& lon, double& lat, PJ_DIRECTION dir) const;
  bool _isLatLong(const std::string& crs) const;

  PJ_CONTEXT* _ctx = nullptr;
  PJ* _pj = nullptr;
  bool _isSrcLatLong = false;
  bool _isTarLatLong = false;

  std::string _strProjSrc;
  std::string _strProjTar;
};

#endif  // PROJ_X_H
