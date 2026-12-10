// SimDataIni.h -- Ini: the loaders' cast of their file handle to CIniFile (Equipment, Mission, MissionObjects,
// OrdnanceUnit, Platforms, RandomUnits, Sides, Units, UnitsRoster). Each file includes it where its own copy stood (every caller follows).
// Needs CIniFile declared first.
#ifndef SIMDATA_SIMDATAINI_H
#define SIMDATA_SIMDATAINI_H

static inline CIniFile *Ini(void *f) { return (CIniFile *)f; }

#endif
