%define DIRNAME q3
%define SPECNAME smartmet-plugin-%{DIRNAME}
Summary: SmartMet q3 plugin
Name: %{SPECNAME}
Version: 26.12.11
Release: 1%{?dist}.fmi
License: MIT
Group: SmartMet/Plugins
URL: https://github.com/fmidev/smartmet-plugin-q3
Vendor: Finnish Meteorological Institute
Source0: %{name}.tar.gz
BuildRoot: %{_tmppath}/%{name}-%{version}-%{release}-root-%(%{__id_u} -n)

# https://fedoraproject.org/wiki/Changes/Broken_RPATH_will_fail_rpmbuild
%global __brp_check_rpaths %{nil}

%if 0%{?rhel} && 0%{rhel} < 9
%define smartmet_boost boost169
%else
%define smartmet_boost boost
%endif

BuildRequires: rpm-build
BuildRequires: gcc-c++
BuildRequires: make
BuildRequires: proj97-devel >= 9.7.0
BuildRequires: luajit-devel >= 2.1.0
BuildRequires: %{smartmet_boost}-devel
BuildRequires: bzip2-devel >= 1.0.6
BuildRequires: libpng-devel >= 1.5.13
BuildRequires: libjpeg-turbo-devel >= 1.2.90
BuildRequires: cairo-devel
BuildRequires: smartmet-library-macgyver-devel >= 26.12.3
BuildRequires: smartmet-library-trax-devel >= 26.12.3
BuildRequires: smartmet-library-spine-devel >= 26.12.3
Requires: proj97 >= 9.5.1
Requires: luajit >= 2.1.0
Requires: bzip2-libs >= 1.0.6
Requires: libpng >= 1.5.13
Requires: libjpeg-turbo >= 1.2.90
Requires: cairo
Requires: smartmet-library-newbase >= 26.12.3
Requires: smartmet-library-trax >= 26.12.3
Requires: smartmet-library-spine >= 26.12.3
Requires: smartmet-server >= 26.12.3
Obsoletes: fmi-q3-lib
Obsoletes: fmi-q3-config
Obsoletes: fmi-q3-brainstorm

#TestRequires: smartmet-server >= 26.12.3
#TestRequires: smartmet-library-spine >= 26.12.3
#TestRequires: smartmet-library-spine-plugin-test >= 26.11.26
#TestRequires: smartmet-library-trax >= 26.12.3
#TestRequires: smartmet-library-macgyver >= 26.12.3
#TestRequires: smartmet-library-newbase >= 26.12.3
#TestRequires: smartmet-test-data
#TestRequires: cairo
#TestRequires: libjpeg-turbo >= 1.2.90
#TestRequires: libpng >= 1.5.13
#TestRequires: bzip2-libs >= 1.0.6
#TestRequires: luajit >= 2.1.0
#TestRequires: proj97 >= 9.7.0
#TestRequires: smartmet-utils-devel
#TestRequires: smartmet-library-regression

%description
SmartMet q3 plugin

%prep
%setup -q -n %{SPECNAME}

%build
echo "#define RPM_VERSION \"%{version}-%{release}\"" >> q3/Versions.h
make %{_smp_mflags}

%install
rm -rf %{buildroot}
install -d %{buildroot}%{_datadir}/smartmet/plugins
install -m 775 q3.so %{buildroot}%{_datadir}/smartmet/plugins/
install -d %{buildroot}%{_sysconfdir}/smartmet/plugins
install -m 664 cnf/q3plugin.conf %{buildroot}%{_sysconfdir}/smartmet/plugins/
install -d %{buildroot}%{_datadir}/q3plugin/fonts
install -m 664 fonts/*.ttf %{buildroot}%{_datadir}/q3plugin/fonts/

%clean
rm -rf %{buildroot}

%files
%defattr(-,root,root)
%{_datadir}/q3plugin/fonts/*.ttf
%{_datadir}/smartmet/plugins/*.so
%{_sysconfdir}/smartmet/plugins/*.conf
%config(noreplace) %{_sysconfdir}/smartmet/plugins/q3plugin.conf

%changelog
* Fri Dec 11 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.11-1.fmi
- Memory map destructor no longer throws
- Removed redundant destructor declarations
- Default copy and move operations for LuaNew_base

* Tue Dec  8 2026 Andris Pavēnis <andris.pavenis@fmi.fi> 26.12.8-1.fmi
- Repackage

* Fri Dec 04 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.4-1.fmi
- Log messages and the log setting are handled as std::string instead of with strcpy, strcat and sscanf

* Thu Dec 3 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.3-2.fmi
- Script safety fixes: killtime with pcall, read-only proto table, limits on contour levels and point windows, safe shutdown of polling threads
- Fixed double URL decoding, Raw grid lifetime, time string validation, projection edges, PROJ strings and Labelizer angles

* Thu Dec 3 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.3-1.fmi
- Repackaged due to the ABI change of the date library in macgyver

* Wed Dec 2 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.2-1.fmi
- Fixed several crashes: a Lua error without a message, an image surface smaller than one
  pixel, a stack buffer overflow in JDay::toString before the year 0, areamask with an
  empty projection, drawcontours with a table key below 1, automatic limits or a context
  of another kind, and rot, lap and GSIZE of a matrix without a projection
- Error texts are no longer used as Lua format strings
- Fixed JSONP output, areamask(matrix, ...), cr.set_tolerance, get_font_matrix and
  set_font_matrix, the argument type names of five cairo context methods, three-digit hex
  colours and latlon == latlon
- Fixed calculations: vector subtraction is registered, jday - hours no longer truncates
  the hours, abs(matrix) for very large and small values, missing values of
  gauss(...).prob(), rot() at the last column and row, distance_km of identical points and
  the angle of a polar vector
- A route cross section with unequal numbers of times and locations and a matrix without a
  memory block as the 6th argument of contour() are refused; cross sections which newbase
  leaves empty return missing values
- Keep-alive references and the contourcollector values lo, hi and ct are no longer
  written into the globals table
- Removed the ATZ() utility which never worked

* Fri Nov 27 2026 Andris Pavēnis <andris.pavenis@fmi.fi> 26.11.27-1.fmi
- Add cancelation check in possibly long operations

* Wed Nov 18 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.18-1.fmi
- Fixed all requests failing with "out of memory" on RHEL8: its LuaJIT does not support custom allocators, memory_limit_mb is then enforced from the instruction count hook
- Tests accept rendered images which differ only in PNG encoding
- Scripts with a time or memory limit are run in the LuaJIT interpreter so that the limits are checked in loops too
- Functions called with arguments of a wrong type report an error; scripts see only the type name of the metatable of a data object
- Fixed a crash when a cairo matrix was released, the class had the same name as the data matrix class. The cairo matrix methods scale, rotate, invert, multiply, transform_distance and transform_point now work
- Fixed a crash after a failed construction of a data object, for example with an unknown projection

* Fri Nov 13 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.13-1.fmi
- Include cleanup: files include what they use, unnecessary includes removed. No functional changes

* Sat Nov 7 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.7-2.fmi
- Fixed parsing of killtime, which was always disabled
- New settings memory_limit_mb, max_image_pixels and max_grid_cells

* Sat Nov 7 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.7-1.fmi
- Initialize member variables that some constructors left uninitialized
- Close the configuration file after reading it

* Fri Nov 6 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.6-1.fmi
- Accept times with leading or trailing whitespace again (e.g. time="20261106090000 "), broken in 26.10.11

* Thu Nov 5 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.5-1.fmi
- Build the baked-in newcairo module with -DSANDBOX again (dropped in 9d412c3), restricting its filesystem access

* Mon Oct 26 2026 Andris Pavēnis <andris.pavenis@fmi.fi> 26.10.26-1.fmi
- Repackage

* Mon Oct 19 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.17-2.fmi
- Repackaged: simultaneous CI runs corrupted the 26.10.17-1 RPMs
* Sat Oct 17 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.17-1.fmi
- Filling an empty contour table no longer dereferences a null contour
- SSE.h: move the SSE_OP_* macro loops into inline function templates
- Split functions with a cognitive complexity above 25 into smaller helpers, no functional changes

* Fri Oct 16 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.16-1.fmi
- The per-track tmp_pattern and tmp_threshold settings are no longer parsed, the code using them
  is disabled
- Fixed compiler warnings and clang-tidy findings (unused code, unreachable code, empty statements, member initialization, parameter passing, noexcept), no functional changes

* Thu Oct 15 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.15-1.fmi
- Declare member functions and parameters const where nothing is modified (const correctness), no functional changes
- Requires 26.10.15 versions of newbase, spine due to their ABI changes
- Unknown level types are printed as 'unknown' instead of dereferencing a null string, round with std::lround and initialize the label rotation
- Do not dereference missing wind direction or speed data when checking wind vector values
- Fixed mechanical clang-tidy findings (internal linkage, unused parameters, initialization, redundant code), no functional changes
- Fixed clang-tidy style findings (loops, nested conditionals, dead code)
- Fixed clang-tidy correctness findings (member initialization, rule of five, printf formats, dead stores)

* Sun Oct 11 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.11-1.fmi
- Invalid numbers are now detected instead of silently becoming 0 or a numeric prefix
- Failed file writes, closes and seeks are now reported instead of being ignored
- Floating point loops use integer counters, so rounding no longer drops or adds iterations
- Use the portable SSE intrinsics instead of GCC-only builtins so the plugin also compiles with clang
- Fixed operator precedence in the SSE min/max self-test assertions, which made them always pass
- Pass syslog messages as an argument instead of as the format string, so '%' characters are logged as is
- Declared the Lua error functions noreturn to silence false null pointer reports
- Fixed a crash on a 'log' setting without a value
- Skip a track that has disappeared instead of dereferencing it
- Use auto and return {} where clang-tidy suggests it, no functional changes
- Mark overriding methods override and use nullptr, no functional changes
- Use = default and using declarations where clang-tidy suggests it, no functional changes
- Use emplace and C++ standard library headers where clang-tidy suggests it, no functional changes
- Use range-based for loops where clang-tidy suggests it, no functional changes
- Parenthesize macro arguments where clang-tidy suggests it

* Sun Oct  4 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.4-1.fmi
- gauss().limit() accepted probabilities up to 100 although the valid range is 0..1

* Sat Oct 03 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.3-1.fmi
- Remove unnecessary copies found by clang-tidy performance checks
- Fix index in parameter orientation detection
- Fix use after free on Projection self-assignment

* Mon Sep 28 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.9.28-1.fmi
- Fixed require of server-installed addons (e.g. repo/aviationweather/...), broken by the
  26.8.30 require allowlist; standard library names (io, os, debug, ffi, jit, ...) stay blocked

* Sat Sep 26 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.9.26-1.fmi
- Use Trax instead of Tron for contouring

* Thu Sep 24 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.9.24-2.fmi
- Security: request code is loaded as text only (lua_loadx mode "t"); precompiled LuaJIT bytecode in code= bypassed the sandbox
- Security: JSONP callback must be a JavaScript identifier path, otherwise JSONP wrapping is not applied

* Thu Sep 24 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.9.24-1.fmi
- Security: closed the Lua sandbox escape that allowed unauthenticated RCE.
  The os/debug libraries are no longer registered in full (so require("os").execute
  and require("debug").getregistry are gone); package.loaded is scrubbed, require is
  restricted to an allowlist, and loadstring refuses precompiled bytecode.

* Wed Sep 23 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.7.23-1.fmi
- Repackaged due to base library ABI changes

* Mon Jul 27 2026 Andris Pavēnis <andris.pavenis@fmi.fi> 26.7.27-1.fmi
- Fix server crash on data-retrieval errors: drop noexcept from push_NativeMatrix[_e]

* Mon Jul 13 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.7.13-2.fmi
- Register the newcairo module opener in package.preload so that require
  resolves it in-process instead of via the dlsym-based C loader. This avoids
  taking glibc's dynamic-loader lock (_dl_load_lock) on every request; a Lua
  error unwinding out of that dlsym could abandon the recursive loader lock and
  deadlock the whole server

* Fri Jun 26 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.6.26-1.fmi
- Thread naming: Named the health-check and tracker polling threads

* Wed Jun 24 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.6.24-1.fmi
- Mass rebuild
- Use PROJ 9.7
* Wed Apr  2 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.9.30-1.fmi
- Refactored build to use Makefile instead of scons
- Merged all source into single q3/ directory
- Switched from lua to luajit for 2x performance
- No longer builds separate libfmi-q3.so library
* Tue Sep 30 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.9.30-1.fmi
- Repackaged due to ABI changes
* Tue Sep  2 2025 Andris Pavēnis <andris.pavenis@fmi.fi> - 25.9.2-2
- Repackage due to smartmet-library-spine ABI changes
* Tue Apr 29 2025 Pertti Kinnia <pertti.kinnia@fmi.fi> - 25.4.29-1.el8.fmi
- Added tron library runtime dependency and fixed build dependency to devel package
* Mon Mar  3 2025 Pertti Kinnia <pertti.kinnia@fmi.fi> - 25.3.3-1.el8.fmi
- Repackaged due to geos/proj/gdal update
* Thu Jan  9 2025 Pertti Kinnia <pertti.kinnia@fmi.fi> - 25.1.9-1.el8.fmi
- Fixed cross() to call error() on nil result since instead of calling luaL_error() fetching data for missing parameter now returns nil matrix (BRAINSTORM-3104)
* Wed Jan  8 2025 Pertti Kinnia <pertti.kinnia@fmi.fi> - 25.1.8-1.el8.fmi
- Do not call luaL_error() on missing parameter since for some reason (some stack issue ?) it crashes with luajit/rhel8 (BRAINSTORM-3099)
- Added open/init for luajit library (and for the rest of the libs from luajit's lib_init.c)
* Tue Dec  3 2024 Pertti Kinnia <pertti.kinnia@fmi.fi> - 24.12.3-1.el8.fmi
- Using luajit. Changes made to master (rhel7) source and pushed to branch master-PAK-4164-luajit
* Wed Jan 31 2024 Pertti Kinnia <pertti.kinnia@fmi.fi> - 24.1.31-1.el7.fmi
- Allow missing point data coordinates (PAK-3114). Updated geos and gdal include paths
* Thu Jan 19 2023 Pertti Kinnia <pertti.kinnia@fmi.fi> - 23.1.19-1.el7.fmi
- areamask queries were slow in production. Removed lua gc settings (more aggressive, now back to using defaults) should they affect througput (BRAINSTORM-2522)
* Mon Jan 16 2023 Pertti Kinnia <pertti.kinnia@fmi.fi> - 23.1.16-1.el7.fmi
- MAXZ speedup by fetching Z outside grids_by_level loop (BRAINSTORM-2515). Some aviation lua files (listed in issue) were also updated; gridsize was not set, default 50x50 was used
* Fri Nov 25 2022 Pertti Kinnia <pertti.kinnia@fmi.fi> - 22.11.25-1.el7.fmi
- Use r,err (nil,err) return when searching for matching data and no data is found. Call to luaL_error results to longjmp() to be called (at least when lua is build with c -compiler) and destructors are not called
* Thu Nov 10 2022 Pertti Kinnia <pertti.kinnia@fmi.fi> - 22.11.10-1.el7.fmi
- Set lua gc pause and step multiplier, still constant growth in memory usage
* Tue Nov  8 2022 Pertti Kinnia <pertti.kinnia@fmi.fi> - 22.11.8-1.el7.fmi
- Fixed memory leak (BRAINSTORM-1460) and added number_to_keep config setting (BRAINSTORM-2426)
* Wed Oct 19 2022 Pertti Kinnia <pertti.kinnia@fmi.fi> - 22.10.19-1.el7.fmi
- Do not log use of track aliases, too much output. Logging must be controlled by a config setting or by a query which sets logging on (or off) if alias usage needs to be logged
* Fri Oct  7 2022 Pertti Kinnia <pertti.kinnia@fmi.fi> - 22.10.7-1.el7.fmi
- Support for multiple track aliases; BRAINSTORM-2257
- Logging track alias when track is used, not when initializing the query
* Wed Aug 24 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.8.24-1.el7.fmi
- Fixed resolution calculation in SQD_Data
* Thu May  5 2022 Pertti Kinnia <pertti.kinnia@fmi.fi> - 22.5.5-1.el7.fmi
- Added track alias handling to forward queries to another track (e.g. HIR to MEPS); BRAINSTORM-2257
- Added geos/geom/Coordinate.inl include for contouring (otherwise undefined symbols). Updated geos and gdal include paths
* Fri Oct 15 2021 Pertti Kinnia <pertti.kinnia@fmi.fi> - 21.10.15-1.el7.fmi
- Added more exception handling for exceptions thrown by newbase (BRAINSTORM-2180)
* Tue Aug 31 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.8.31-1.el7.fmi
- Repackaged due to Spine ABI changes
* Tue Aug 17 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.8.17-1.el7.fmi
- Use the new shutdown API
* Mon Jun 21 2021 Pertti Kinnia <pertti.kinnia@fmi.fi> - 21.6.21-1.el7.fmi
- Catch std::exception thrown by newbase and coordinate transformation (BS-2092)
- nuke LatLon object if it's constructor throws due to invalid coordinates (BS-2100); otherwise crashes in lua gc
* Wed May 12 2021 Pertti Kinnia <pertti.kinnia@fmi.fi> - 21.5.12-1.el7.fmi
- Upgrade to proj72 and geos39. Newbase and tron api changes.
* Wed Nov 11 2020 Pertti Kinnia <pertti.kinnia@fmi.fi> - 20.11.11-1.el7.fmi
- Take leveltype into account when using relative origintime; BS-1973
* Fri Aug 21 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.8.21-1.el7.fmi
- Upgrade to fmt 6.2
* Fri Aug 14 2020 Pertti Kinnia <pertti.kinnia@fmi.fi> - 20.8.14-1.el7.fmi
- dataquery(): use 'SoundingLevel' leveltype if leveltype is not provided (defaulting to 'Ground') and track has sounding data; BS-1892
* Mon May 18 2020 Pertti Kinnia <pertti.kinnia@fmi.fi> - 20.5.18-1.el7.fmi
- Use default precision (query parameter 'decimals') 0 instead of -1; exponential presentation causes data loss e.g. for WeatherNumber
* Fri May  8 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.5.8-1.el7.fmi
- Disabled LOG_OK, LOG_DEBUG, LOG_STAT and LOG_TIMING output
* Sat Apr 18 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.4.18-1.el7.fmi
- Upgraded to Boost 1.69
* Thu Apr  2 2020 Pertti Kinnia <pertti.kinnia@fmi.fi> - 20.4.2-1.el7.fmi
- Skip duplicate metadata for sounding data (both hpa=850 and sounding=true matches); BS-1812
* Tue Feb  4 2020 Pertti Kinnia <pertti.kinnia@fmi.fi> - 20.2.4-1.el7.fmi
- Added underscore to character set used to match/split track names for combined tracks (BRAINSTORM-1749)
* Mon Feb  3 2020 Pertti Kinnia <pertti.kinnia@fmi.fi> - 20.2.3-1.el7.fmi
- Fix to ground data query, level data could be returned instead when it was never than ground data (BRAINSTORM-1741)
* Wed Nov 20 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.11.20-1.el7.fmi
- Repackaged due to newbase ABI changes
* Thu Oct 31 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.10.31-1.el7.fmi
- Rebuilt due to newbase API/ABI changes
* Thu Sep 26 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.9.26-1.el7.fmi
- Repackaged due to ABI changes
* Fri Jun  1 2018 Pertti Kinnia <pertti.kinnia@fmi.fi> - 18.6.1-1.fmi
- Added raw index '.mt_relative_uv' and metadata query field 'relativeuvs' for obtaining wind U/V component reference
