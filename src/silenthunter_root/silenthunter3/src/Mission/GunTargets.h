// GunTargets.h -- the contacts selected for the deck gun and the AA guns (defined in MisSelection.cpp,
// read by MisFight.cpp's gun crew tasks and PageBinocular's target marks).  One declaration for every user,
// so the decorated names agree (?g_pDeckTarget@@3PAUsUnitContact@@A).
#ifndef GUNTARGETS_H
#define GUNTARGETS_H
struct sUnitContact;
extern sUnitContact* g_pDeckTarget;     // 0x5547f4
extern sUnitContact* g_pAAGunTarget;    // 0x5547f8
#endif
