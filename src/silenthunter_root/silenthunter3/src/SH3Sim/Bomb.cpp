// Bomb.cpp - amun_Bomb, an airplane's bomb: a depth charge carried in the airplane's bomb bay
// until it is released (our file name; the runtime class name "amun_Bomb" and its description
// are attested).  TU 22 of the map in re/archive/docs/sh3sim.md: 0x1001ee20-0x1001f2cf (its class
// definition block opens with CSimBombNet's and amun_DepthCharge's inline members).  Member
// names are ours.
//
// Image: SH3Sim.act.  In game terms: an aircraft bomb.  It sits idle (running == false) in the
// bomb bay of the first unit_Airplane above it in the scene hierarchy until the airplane's AI calls
// Release; after the release delay it is re-parented to the world with the airplane's velocity and
// from then on falls and explodes exactly like a depth charge (amun_DepthCharge::Update).
#include "Amun.h"
#include "SimUnit.h"
#include "Airplane.h"     // unit_Airplane: the bomb bay
#include "../Stability/Stability.h"
class amun_BombClass : public amun_DepthChargeClass
{
public:
    amun_BombClass() { ExportClass("amun_Bomb", "BombCtrl Controller.", (RuntimeCategory)1000, 0); }
    virtual unsigned int GetClassID() { return BOMB_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, uintptr_t id0, uintptr_t)
    {
        return new amun_Bomb(list, (sObject *)id0);
    }
};

static amun_BombClass s_BombClass;

// FUNCTION: SH3SIM 0x1001ee30 CSimBombNet::GetClassID
// FUNCTION: SH3SIM 0x1001ee40 CSimBombNet::IsKindOf
// FUNCTION: SH3SIM 0x1001eed0 amun_DepthCharge::IsKindOf
// FUNCTION: SH3SIM 0x1001ef10 amun_Bomb::GetClassID
// FUNCTION: SH3SIM 0x1001ef20 amun_Bomb::IsKindOf
// FUNCTION: SH3SIM 0x1001ef70 amun_Bomb::Clone
// FUNCTION: SH3SIM 0x1001efd0 amun_BombClass::CreateInstance
// FUNCTION: SH3SIM 0x1001f040 ??_Gamun_Bomb@@UAEPAXI@Z

// FUNCTION: SH3SIM 0x1001f060
amun_Bomb::~amun_Bomb()
{
}

// FUNCTION: SH3SIM 0x1001f0c0
sRuntimeClass *amun_Bomb::GetRuntimeClass()
{
    return &s_BombClass;
}

// FUNCTION: SH3SIM 0x1001f0d0
void amun_Bomb::CreateNet()
{
    new CSimBombNet(this);
}

// Registers the bomb in its carrier's bomb bay (count + list) and keeps it stopped; without an
// airplane above it the bomb fails to initialise.
// FUNCTION: SH3SIM 0x1001f110
int amun_Bomb::Init()
{
    if (amun_DepthCharge::Init())
        return 1;
    sRuntimeInstance *plane = 0;
    for (sObject *o = ((sObject *)target)->parent; o && !plane; o = o->parent)
        plane = SimFindCtl(o, AIRPLANE_CLASSID, false);
    if (!plane)
        return 1;
    m_List.m_nMember = (intptr_t)this;
    m_List.Link((sAutoList **)&((unit_Airplane *)plane)->m_pBombs);
    ((unit_Airplane *)plane)->m_nBombs++;
    m_Link.Set((sRefTarget *)plane);
    running = false;
    return 0;
}

// Called by the airplane's AI (bombing run): starts the bomb, which drops after `delay` seconds,
// and takes it out of the bomb bay.
// FUNCTION: SH3SIM 0x1001f1e0
void amun_Bomb::Release(float delay)
{
    running = true;
    m_fDelay = delay;
    m_List.Remove();
    STAB_DO(if (m_Link.m_pTarget) ((unit_Airplane *)m_Link.m_pTarget)->m_nBombs--) STAB_ORIG(((unit_Airplane *)m_Link.m_pTarget)->m_nBombs--)   // SIM-109
}

// Counts the release delay down; at 0 the bomb leaves the airplane (re-parented to the airplane's
// parent, keeping its world position) with the airplane's velocity converted to scene units
// (x 0.1), and the master copy tells its net side (SIMMSG_BOMBDROP) so clients drop it too.
#include "SimModHooks.h"   // the mod API's weapon events (WP4; nothing without the API)
// FUNCTION: SH3SIM 0x1001f210
void amun_Bomb::Update(float dt)
{
    if (m_fDelay >= 0) {
        m_fDelay -= dt;
        if (m_fDelay >= 0)
            return;
        CSimUnitBase *plane = (CSimUnitBase *)m_Link.m_pTarget; STAB_DO(if (!plane) { amun_DepthCharge::Update(dt); return; })   // SIM-109: the carrier is gone
        ((sObject *)target)->ChangeParent(((sObject *)plane->target)->parent, true);
        SimScale(m_vVel, plane->m_vV, 0.1f);
        if (m_bMaster && m_pNet)
            m_pNet->Message(SIMMSG_BOMBDROP, 0, 0);
        if (SH3MOD_DLL_LISTENING(SH3EV_WEAPON_FIRED))
            SimModWeaponFired(SH3WK_BOMB, plane, 1, -1, this);
        if (SH3MOD_DLL_LISTENING(SH3EV_ROUND_LAUNCHED))
            SimModRoundLaunched(SH3WK_BOMB, this, plane);
    }
    amun_DepthCharge::Update(dt);
}
// FUNCTION: SH3SIM 0x1001ee80 ??_ECSimBombNet@@UAEPAXI@Z
//   the ICF survivor of the net controllers' ??_G
