/*
 * PROJECTION.CPP                          Copyright (c) 2010, Ilmatieteen
 * laitos
 */
#include "Projection.h"
#include <exception>

#ifdef USE_NEWBASE
#include "SQD_Projection.h"
#endif

#include "LogTools.h"
#include "MatrixPos.h"

using namespace std;

const Projection Projection::NONE;

/*---=== Helpers ===---*/

/*---=== Projection ===---*/

/*
 */
Projection::Projection(const char *proj_)
    : proj(), creation_str(proj_ ? proj_ : "") {
  string reason;

  // Empty projection? (needed by 'TestRaw')
  //
  if (!proj_ || (!*proj_)) {
    *this = Projection::NONE;
    goto CHECK_INVARIANT;
  }

#ifdef USE_NEWBASE
  try {
    proj = new SQD_Projection(
        proj_); // throws 'runtime_error' if string not recognized
    goto CHECK_INVARIANT;
  } catch (const exception &e) {
    reason = e.what();
  }
#endif

  // A bare PROJ string such as "EPSG:3067" has no grid area, so it cannot be
  // used: it used to give garbage coordinates.

  throw E_LOG_USAGE("Bad projection: %s (%s)", proj_, reason.c_str());

CHECK_INVARIANT:
  INVARIANT();
}

/*
 */
Projection::Projection(const Projection &o)
    : proj(o.proj ? o.proj->clone_() : nullptr), creation_str(o.creation_str) {

  INVARIANT();
}

/*
 */
Projection::~Projection() { delete proj; }

/*
 */
Projection &Projection::operator=(const Projection &o) {
  if (this == &o)
    return *this;

  auto *tmp = o.proj ? o.proj->clone_() : nullptr;
  delete proj;
  proj = tmp;
  creation_str = o.creation_str;

  INVARIANT();

  return *this;
}

/*
 * Return LatLon of a certain point within the grid.
 *
 * 'pos' is the point, within (0,0)..(gs.X()-1,gs.Y()-1)
 * 'gs' is the grid size
 */
LatLon Projection::latlon(const MatrixPos &pos, const MatrixPos &gs) const {

  double x_top = gs.getX() - 1;
  double y_top = gs.getY() - 1;

  return latlon(pos.getX() / x_top, pos.getY() / y_top);
}
