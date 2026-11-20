// GunTargets.h -- the contacts selected for the deck gun and the AA guns (defined in MisSelection.cpp,
// read by MisFight.cpp's gun crew tasks and PageBinocular's target marks).  One declaration for every user,
// so the decorated names agree (?g_pDeckTarget@@3PAUSGunContact@@A); each TU keeps its own view of SGunContact.
// Names: cl lays out .bss in name-hash order, so the deck-gun name must rank after g_pAimedContact and before
// g_pAAGunTarget (sh3_bssorder.py): `g_pDeckGunTarget` ranks first and moved MisSelection's .bss by 4 bytes.
#ifndef GUNTARGETS_H
#define GUNTARGETS_H
struct SGunContact;
extern SGunContact* g_pDeckTarget;      // 0x5547f4
extern SGunContact* g_pAAGunTarget;     // 0x5547f8
#endif
