// NamesMap.h - TNamesMap, SimData's names index (Mission.cpp, UnitNames.cpp).  Ours (cleanup C5).  <map> is
// included here, outside the precompiled header, where each includer had it.
#ifndef SIMDATA_NAMESMAP_H
#define SIMDATA_NAMESMAP_H

#include <map>
#ifndef SH3_STL_PAD    // VC7.1: empty (VS2022: vs/shared/toolchain_check.h)
#define SH3_STL_PAD
#endif
class TNamesMap : public std::multimap<long, sNameInfo *> { SH3_STL_PAD };

#endif
