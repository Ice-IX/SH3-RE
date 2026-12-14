// SimRefs.cpp - a placeholder, not original source: an exported function that calls Sim.h's helpers
// whose callers live in TUs not reconstructed yet (Hydro, Ship, the weapons, SimLabel, ...), so that those
// helpers are kept.  It defines no annotated function; drop each call once its real caller exists.
#include "SimParts.h"
#include "SimUnit.h"
#include "Turret.h"
#include "AICmdr.h"

void SimMulM3(float *out, SSimMat3 &m, float *v);                          // Hydro.cpp 0x10006520
bool SimNetMaster(CSimController *c);                                       // Cannon.cpp 0x1000c0b0

// Kept: the weapons' helpers (SimFindController, the CSimLinked ctor), the position conversions, and
// unit_Ship's two rotating parts (SimParts.h; Ship's creating code is not written), which keep
// CSimAttached's attaching ctor and their Action members.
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
