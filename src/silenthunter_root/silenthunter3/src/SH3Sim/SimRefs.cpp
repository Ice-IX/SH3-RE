// SimRefs.cpp - FITTED placeholder, not original source.  It stands in for the callers of Sim.h's
// helpers that live in TUs not reconstructed yet (Hydro, Ship, the weapons, SimLabel, ...), so
// that the scratch /LTCG link keeps those helpers out of line with their LTCG conventions, as
// the original does.  It defines no annotated function; drop each caller once its real TU
// exists.  Listed after the real TUs in the ltcgmatch runs and in layouts/sh3sim.py LTCG_TUS.
#include "SimParts.h"
#include "SimUnit.h"
#include "Turret.h"
#include "AICmdr.h"

void SimMulM3(float *out, SSimMat3 &m, float *v);                          // Hydro.cpp 0x10006520
bool SimNetMaster(CSimController *c);                                       // Cannon.cpp 0x1000c0b0

// inline_depth(0): LTCG must not inline the helpers into this stand-in (ltcg.md "Open items").
// (#pragma inline_depth: a VC7.1 LTCG inlining device, removed in cleanup C7)
// FITTED: the weapon TUs (SimFindController, 15 callers; the CSimLinked ctor, 12 callers), the
// position conversions (0x1001abb6, 0x1001e649, 0x10024191, 0x10023dd4, ...).  Dropped since
// their real callers exist: SimUpdateMatrices (SimUnit.cpp's SimRefresh), SimMessageAll
// (SimNet.cpp's CSimNetCtl::Send), _SimMan::WaveHeight's placeholder (Sim.cpp has the real one,
// called by obj_Hydro::vf35), the CSimLinked ctor (the weapon ctors, through
// CSimAttached's inline ctor), SetLink and SimFindCtl (SimLabel.cpp's attaching ctor and Bind).
// Added: unit_Ship's two rotating parts (SimParts.h; Ship's creating code is not written), which
// keep CSimAttached's attaching ctor and their Action members.
__declspec(dllexport) void SimRefs_Keep(CSimController *ctl, CSimLinked *lnk, sObject *obj, CEarthCoords *pos, float *v,
                                        unsigned int id, unsigned int p, sRuntimeInstance **list)
{
    ctl->ToScene(v, pos);
    ctl->FromScene(pos, v + 3);
    ctl->ToSceneScaled(v + 6, pos + 1);
    ctl->FromSceneScaled(pos + 2, v + 9);
    lnk->FindController(obj, id, p);
    v[12] = SimClamp(v[0], v[1], v[2]);
    v[13] = SimMax(v[0], v[1]);
    SimForAllCtls(obj, SimStopCtls, list[0], id, p != 0);
    SimForAllCtls(obj, SimResetCtls, list[1], id, p != 0);
    SimForAllCtls(obj, SimRunCtls, list[2], id, p != 0);
    SimSetVisibleIf(obj, (int)p, true);
    SimFindByName(obj, (char *)v);
    new CSimRotLink(obj, (CSimAttached **)list, obj, 0, 1, v, v + 1);     // unit_Ship 0x10006f40
    new CSimRotAngle(obj, (CSimAttached **)list, obj, 0, 1, v);           // unit_Ship 0x100075a0
    SimMulM3(v, *(SSimMat3 *)(v + 3), v + 12);                             // DCRack, KGun
    v[15] = SimApproach(v, v[1], v[2], v[3]) ? v[4] : v[5];               // Ship, Submarine, Searchlight
    SimRotate(((sObject *)obj)->local.m, (int)id, (int)p, v[6], v[7]);    // Turret
    v[16] = (float)SimNetMaster(ctl);                                      // DCRack, Hedgehog
    ((obj_Turret *)lnk)->TurnYaw(v[8]);                                    // Cannon
    ((obj_Turret *)lnk)->TurnPitch(v[9]);                                  // Cannon, SubTorpedoSys
    v[17] = SimRandom(v[10], v[11]);                                       // Cannon, KGun, AIShip (0x1000e8a0)
    v[18] = ((cmdr_AIFight *)lnk)->Engage(v, v[1], v[2]) ? v[3] : v[4];   // AIShip (0x10018af0)
}
// (#pragma inline_depth: a VC7.1 LTCG inlining device, removed in cleanup C7)
