// SdSim.h - SH3Sim's units for the sound controllers that read them (ours, cleanup C5): the propulsion
// object (id 0x2DD99997) of ships, submarines and airplanes is a unit_Ship (Sim/Hydro.h), and the
// hydrophone targets are SonarTargets (SonarCtl.h).
#ifndef SH3SOUND_SDSIM_H
#define SH3SOUND_SDSIM_H
#include "../Sim/Hydro.h"
#include "SonarCtl.h"

inline unit_Ship *SdShip(sRuntimeInstance *p) { return (unit_Ship *)p; }
inline SonarTarget *SdSonar(sController *c) { return (SonarTarget *)c; }

#endif
