// AIHumanSub.cpp - cmdr_AIHumanSub, the AI commander of the player's submarine (our file name;
// the runtime class name "cmdr_AIHumanSub" and its description are attested).  TU 18 of the map
// in re/archive/docs/sh3sim.md: 0x10018d40-.  Member names are ours (Sim/AICmdr.h).
//
// Image: SH3Sim.act.  In game terms: the commander attached to the player's own U-boat.  It does
// not steer or fight (its Update is only cmdr_AIUnit's: hostility timer, terrain height); it
// exists so the boat is a unit of the AI world, and its m_Point is the "warning" contact that the
// enemy commanders' Detect fills with the strongest detection of the player (which enemy unit
// detects the boat, and how strongly).  Init binds crew-efficiency values of sh3.exe's game info
// (CGameSim + 0x83C) into the submarine and into the torpedo rooms' crew factors (the torpedo
// system's +0xC4/+0xE4 are its two rooms' crew factor pointers), and sets two submarine values
// from the hydrophone sensitivity of Sim.cfg (+0x33C, +0x4B8; their use is in Submarine.cpp).
#include "AICmdr.h"
#include "../Stability/Stability.h"
#include "../Sim/Submarine.h"       // unit_Submarine::m_pWeapons (ours)
#include "../Sim/SubTorpedoSys.h"   // its torpedo rooms
#include "../Sim/SimScene.h"        // CGameSim::m_gameInfo
#include "../game/gameinfo.h"       // CGameInfo::m_compState
#define SUBMARINE_CLASSID       0x2E7A6593

#include "../Sim/AIHumanSub.h"   // cmdr_AIHumanSub (its own header, cleanup C5)

class cmdr_AIHumanSubClass : public cmdr_AIShipClass
{
public:
    cmdr_AIHumanSubClass()
    {
        ExportClass("cmdr_AIHumanSub", "Human submarine unit AI commander.", (RuntimeCategory)1001, 0);
    }
    virtual unsigned int GetClassID() { return AIHUMANSUB_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new cmdr_AIHumanSub(list, (sObject *)id0);
    }
};

static cmdr_AIHumanSubClass s_AIHumanSubClass;

// FUNCTION: SH3SIM 0x10018d40 cmdr_AIHumanSub::IsKindOf
// FUNCTION: SH3SIM 0x10018d90 cmdr_AIHumanSub::Clone
// FUNCTION: SH3SIM 0x10018de0 cmdr_AIHumanSub::GetClassID
// FUNCTION: SH3SIM 0x10018df0 cmdr_AIHumanSubClass::CreateInstance
// FUNCTION: SH3SIM 0x10018e40 ??_Gcmdr_AIHumanSub@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x10018f50 cmdr_AIHumanSub::Update

// FUNCTION: SH3SIM 0x10018e90
sRuntimeClass *cmdr_AIHumanSub::GetRuntimeClass()
{
    return &s_AIHumanSubClass;
}

// FUNCTION: SH3SIM 0x10018ea0
int cmdr_AIHumanSub::Init()
{
    int r = cmdr_AIShip::Init();
    if (r)
        return r;
    if (!((sRefTarget *)m_nShip)->IsKindOf(SUBMARINE_CLASSID))
        { STAB_DO(extern float g_fSim108; for (SSimAutoList *w = m_pArmament->m_pWeapons; w; w = (SSimAutoList *)w->next) if (((CSimAttached *)w->m_nMember)->m_pCrewFactor == &m_fSkill) ((CSimAttached *)w->m_nMember)->m_pCrewFactor = &g_fSim108) return 1; }   // SIM-116: the commander is deleted
    CGameInfo *x = m_pGame->m_gameInfo;
    unit_Submarine *sub = (unit_Submarine *)m_nShip;
    if (x) {     // the compartments' efficiencies: [4] the motors, [3] the diesels, [5] / [8] the torpedo rooms
        sub->m_Motors.m_pOn = &x->m_compState[4];
        sub->m_Engine.m_pOn = &x->m_compState[3];
        if (sub->m_pWeapons) {
            sub->m_pWeapons->m_Banks[0].m_pCrew = &x->m_compState[5];
            sub->m_pWeapons->m_Banks[1].m_pCrew = &x->m_compState[8];
        }
    }
    m_Point.Reset();
    sub->m_fRefPower = sub->m_Motors.m_fEngPower / g_SimDetection[2].fSensitivity * 0.074087992f;
    sub->m_fExtraNoise = g_SimDetection[2].fSensitivity * 1.3f;
    return 0;
}
