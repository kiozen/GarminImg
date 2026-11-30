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

#include "proj_x.h"

#include <iostream>

static void removeAll(std::string& str, const std::string& what) {
  for (size_t pos = str.find(what); pos != std::string::npos; pos = str.find(what, pos)) {
    str.erase(pos, what.size());
  }
}

static bool contains(const std::string& str, const char* what) { return str.find(what) != std::string::npos; }

CProj::CProj(const std::string& crsSrc, const std::string& crsTar) { init(crsSrc.c_str(), crsTar.c_str()); }

CProj::~CProj() {
  if (nullptr != _pj) {
    proj_destroy(_pj);
  }

  if (nullptr != _ctx) {
    proj_context_destroy(_ctx);
  }
}

void CProj::init(const char* crsSrc, const char* crsTar) {
  _strProjSrc = crsSrc;
  _strProjTar = crsTar;

  removeAll(_strProjSrc, "+towgs84=0,0,0,0,0,0,0,0");
  removeAll(_strProjTar, "+towgs84=0,0,0,0,0,0,0,0");

  if (!contains(_strProjSrc, "EPSG") && !contains(_strProjSrc, "+type=crs")) {
    _strProjSrc += " +type=crs";
  }
  if (!contains(_strProjTar, "EPSG") && !contains(_strProjTar, "+type=crs")) {
    _strProjTar += " +type=crs";
  }

  if (nullptr != _pj) {
    proj_destroy(_pj);
    _pj = nullptr;
  }

  if (nullptr != _ctx) {
    proj_context_destroy(_ctx);
    _ctx = nullptr;
  }

  _ctx = proj_context_create();
  if (nullptr == _ctx) {
    std::cerr << "Failed to create projection context\n";
    return;
  }
  _pj = proj_create_crs_to_crs(_ctx, _strProjSrc.c_str(), _strProjTar.c_str(), NULL);
  if (nullptr != _pj) {
    PJ* P_for_GIS = proj_normalize_for_visualization(_ctx, _pj);
    proj_destroy(_pj);
    _pj = P_for_GIS;
  }

  _isSrcLatLong = _isLatLong(_strProjSrc);
  _isTarLatLong = _isLatLong(_strProjTar);

  if (nullptr == _pj) {
    std::cerr << "Failed to create projection: " << _strProjSrc << " -> " << _strProjTar << "\n";
    return;
  }
}

bool CProj::_isLatLong(const std::string& crs) const {
  PJ* p = proj_create(_ctx, crs.c_str());
  PJ_TYPE type = proj_get_type(p);
  proj_destroy(p);

  return PJ_TYPE_GEOGRAPHIC_2D_CRS == type;
}

void CProj::transform(CPointF& pt, PJ_DIRECTION dir) const { transform(pt.x, pt.y, dir); }

void CProj::transform(double& lon, double& lat, PJ_DIRECTION dir) const {
  if (!isValid()) {
    return;
  }

  if (proj_degree_input(_pj, dir)) {
    lon *= RAD_TO_DEG;
    lat *= RAD_TO_DEG;
  }

  _transform(lon, lat, dir);

  if (proj_degree_output(_pj, dir)) {
    lon *= DEG_TO_RAD;
    lat *= DEG_TO_RAD;
  }
}

void CProj::_transform(double& lon, double& lat, PJ_DIRECTION dir) const {
  PJ_COORD c = proj_coord(lon, lat, 0, 0);
  c = proj_trans(_pj, dir, c);
  lon = c.uv.u;
  lat = c.uv.v;
}
