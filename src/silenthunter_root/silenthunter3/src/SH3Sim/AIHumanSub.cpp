// AIHumanSub.cpp - cmdr_AIHumanSub, the AI commander of the player's submarine (our file name;
// the runtime class name "cmdr_AIHumanSub" and its description are attested).  TU 18 of the map
// in re/docs/sh3sim.md: 0x10018d40-.  Member names are ours (Sim/AICmdr.h).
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
#define AIHUMANSUB_CLASSID      0x3924FC6B
#define SUBMARINE_CLASSID       0x2E7A6593

// vftable 0x10036a48 (40 slots), 0x240 bytes.
class cmdr_AIHumanSub : public cmdr_AIShip
{
public:
    CAIPoint m_Point;                       // +0x198

    cmdr_AIHumanSub(sRuntimeInstance **list, sObject *owner) : cmdr_AIShip(list, owner), m_Point(0) {}
    cmdr_AIHumanSub(cmdr_AIHumanSub &other) : cmdr_AIShip(other), m_Point(0) {}
    virtual ~cmdr_AIHumanSub() {}
    virtual unsigned int GetClassID() { return AIHUMANSUB_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == AIHUMANSUB_CLASSID || cmdr_AIShip::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new cmdr_AIHumanSub(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x10018e90
    virtual int Init();                                                    // 0x10018ea0
    virtual void Update(float dt) { cmdr_AIUnit::Update(dt); }
    // P10: slot 32 is cmdr_AIFight's `return true` (0x10001020) in the original's table, not cmdr_AIShip's
    // submarine-contact orders (vf32 0x1001aae0).
    virtual bool vf32(int) { return true; }                                // 32 (0x10001020)
};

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
    if (!((sRefTarget *)m_nF8)->IsKindOf(SUBMARINE_CLASSID))
        { STAB_DO(extern float g_fSim108; for (SSimAutoList *w = m_pD8->m_pWeapons; w; w = (SSimAutoList *)w->next) if (*(float **)((char *)w->m_nC + 0xA8) == &m_fSkill) *(float **)((char *)w->m_nC + 0xA8) = &g_fSim108) return 1; }   // SIM-116: the commander is deleted
    char *x = (char *)m_pGame->m_gameInfo;
    char *sub = (char *)m_nF8;
    if (x) {
        *(float **)(sub + 0x370) = (float *)(x + 0x40);
        ((unit_Submarine *)sub)->m_300.m_pOn = (float *)(x + 0x3c);
        if (((unit_Submarine *)sub)->m_pWeapons) {
            ((unit_Submarine *)sub)->m_pWeapons->m_Banks[0].m_p10 = (float *)(x + 0x44);
            ((unit_Submarine *)sub)->m_pWeapons->m_Banks[1].m_p10 = (float *)(x + 0x50);
        }
    }
    m_Point.Reset();
    *(float *)(sub + 0x33c) = *(float *)(sub + 0x380) / g_SimDetection[2].fSensitivity * 0.074087992f;
    *(float *)(sub + 0x4b8) = g_SimDetection[2].fSensitivity * 1.3f;
    return 0;
}
