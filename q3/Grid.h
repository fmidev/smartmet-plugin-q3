/*
 * GRID.H                            Copyright (c) 2009-10, Ilmatieteen laitos
 *
 * Revised:  15-Oct-2010 AKa
 */
#ifndef GRID_H
#define GRID_H

#include <cassert>
#include <vector>
#include "LatLon.h"
#include "LuaNew.h"
#include "Matrix.h"
#include "NA_Data.h"
#include "Raw.h"
#include "ApiParam.h"
#include "JDay.h"
#include "MatrixPos.h"
#include "NA_Level.h"
#include "NA_Param.h"
#include "Projection.h"
#include "Tools.h"

/*
 */
class Grid;
class ApiMatrix;
class Matrix;
class Raw_interface;

struct GridBind {
public:
  static LuaNew_ID ID; // the unique key
  static void setup(lua_State *L);
  static const char *name() { return "Grid"; }
  // Instance environment table. It must be a regular (strong) table: it keeps the Raw alive.
  // The matrix cache is a weak-valued table within it (see Grid.cpp).
  static const char *env_mode() { return ""; }
  static const LuaNew_ID &id() { return ID; }
  using CAST_T = Grid;

private:
  static int __index(lua_State *L);
#ifdef METQU
  static int __newindex(lua_State *L);
#endif
};

/*
 * Holds certain time, level and projection/gridsize combination and allows
 * reading all parameters from that.
 */
class Grid : public LuaNew<GridBind> {
public:
#ifdef METQU
  Grid(Raw_interface &r_, const JDay &vt, const NA_Level &lev,
       const Projection &projection,
       const MatrixPos &gs = MatrixPos::ZERO
       //
       // 22-Sep-2011 PKi: For fetching cross using newbase
       //
       ,
       std::vector<JDay> const *vtVec = nullptr,
       std::vector<NA_Level> const *levelVec = nullptr,
       LatLonList const *locs = nullptr, bool flightRoute = false,
       const DataIdList *dataIds = nullptr);
#endif
  Grid(const Raw_interface &r_, JDay vt, const NA_Level &lev,
       const Projection &projection,
       MatrixPos gs = MatrixPos::ZERO
       //
       // 22-Sep-2011 PKi: For fetching cross using newbase
       //
       ,
       std::vector<JDay> const *vtVec = nullptr,
       std::vector<NA_Level> const *levelVec = nullptr,
       LatLonList const *locs = nullptr, bool flightRoute = false,
       const DataIdList *dataIds = nullptr);
  ~Grid() = default;

  void set_rkey(unsigned rk) {
    assert(rkey == 0);
    assert(rk != 0);
    rkey = rk;
  }
  unsigned get_rkey() const { return rkey; }

  CONST_IF_SERVER ApiMatrix *push_Matrix(lua_State *L,
                                         const ApiParam &p) CONST_IF_SERVER;

  float at(const LatLon &ll,
           const NA_Param &p) const; // single value at given location

  const MatrixPos &getGridSize() const {
    return gridsize;
  } // 'MatrixPos::ZERO' for native gridsize
  // NOLINTNEXTLINE(cppcoreguidelines-slicing): returns a copy of the info part
  NA_Info getInfo() const { return *data; } // does a copy

#ifdef METQU
  void setMatrix(const NA_Param &param,
                 const Matrix &m);
  void setMatrix(const NA_Param &param, float v);

  Matrix *new_ScalarMatrix(const NA_Param &p) { // caller must 'delete'
    return push_ScalarMatrix(0, p);
  }
#endif

  CONST_IF_SERVER Matrix *push_ScalarMatrix(lua_State *L,
                                            const NA_Param &p) CONST_IF_SERVER;

private:
  Grid(const Grid &o);            // copying not allowed
  Grid &operator=(const Grid &o); // assignment not allowed

#ifdef METQU
  ApiMatrix *push_NativeMatrix(lua_State *L, const ApiParam &p);
  Matrix *push_NativeScalarMatrix(lua_State *L, const ApiScalarParam &p);
#endif

  // data members:
  //
#ifdef METQU
  NA_Data *data;
#else
  const NA_Data *data;
#endif

  const JDay vt;
  const NA_Level level;

  const Projection proj;
  const MatrixPos gridsize; // 'MatrixPos::ZERO' for native grid size, otherwise
                            // non-native (do scaling)

  unsigned rkey = 0; // magic number used by 'push_alive()' to get a Lua instance of
                 // 'r' needed for connecting also '[SQD|MQD]_Matrix' objects to
                 // the same instance's lifecycle. (0 immediately after
                 // construction, but soon set thereafter)

  const std::vector<JDay>
      vtVec; // 22-Sep-2011 PKi: For fetching cross using newbase
  const std::vector<NA_Level> levelVec; //
  const LatLonList locs;                //
  bool flightRoute;   // 05-Mar-2015 PKi: Flag for flightroute query (one value
                      // per loc/level/time)
  DataIdList dataIds; // 07-Apr-2015 PKi: Data point (e.g. observation station)
                      // id's for point data query

  friend struct GridBind;

#ifndef NDEBUG
  void _INVARIANT(const char *file, unsigned line) const {
    assert_invariant(data);

    assert_invariant(vt);

    // 'gridsize' is allowed to be empty (marking "native grid size for each
    // param tile")
  }
#endif
};

#endif
// GRID_H
