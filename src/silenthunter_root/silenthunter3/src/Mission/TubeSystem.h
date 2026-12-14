// TubeSystem.h -- the player's torpedo tube system (CPlayerBoatCtl::m_pTubes, CTDC::m_pTubes) is SH3Sim's
// wpn_SubTorpedoSys (Sim/SubTorpedoSys.h), its torpedoes amun_Torpedo / amun_LuTorpedo (Sim/Torpedo.h);
// Mission's views of them (CTubeSystem, STube, STorpedoStorage, CTorpedo, STorpWire) went in cleanup C5.
#ifndef MISSION_TUBESYSTEM_H
#define MISSION_TUBESYSTEM_H

#include "../Sim/SubTorpedoSys.h"
#include "../Sim/Torpedo.h"

// Fills the system's TDC fields and solves (SolveTDC): the gyro angles of the bow / stern solutions.
int ComputeFiringSolution(wpn_SubTorpedoSys* tubes, float bearing, float range, float aob, float speed,
                          float torpSpeed, float depth, float* gyro, float* gyro2);  // 0x4b82c0

#endif
