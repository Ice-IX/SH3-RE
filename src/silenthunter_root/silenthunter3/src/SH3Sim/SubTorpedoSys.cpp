// SubTorpedoSys.cpp - wpn_SubTorpedoSys, the submarine's torpedo tubes (our file name; the
// runtime class name "wpn_SubTorpedoSys" and its description are attested).  TU 13 of the map in
// re/archive/docs/sh3sim.md: 0x10011450-0x10013b0f.  Member names are ours.
//
// Image: SH3Sim.act.  In game terms: the U-boat's torpedo room(s) and tubes, driven by the player's
// commands and the crew (sh3.exe calls the vf* slots).  It models:
// - the tubes ("Tubes": door and optional external door animations, the initial torpedo), each
//   holding a stopped torpedo object positioned inside the tube;
// - the fore and aft rooms ("Rooms": internal storage and the "load_time" per tube) and the
//   external deck reserves ("External": storage and the "xfer_time" to bring one inside);
//   times are given in minutes and multiplied by 6 when gameplay switch 11 is set (by its use, the
//   realistic reload time option); loading runs at the room's crew factor and stops while the
//   room's damage value is above 0.6 (above 0.5 for transfers), or while the tube is blocked;
// - opening/closing the doors (auto-opened before a launch with "auto_open"), loading, unloading,
//   automatic reload of empty tubes (SetAutoReload), an unlimited-torpedo mode (message 0x13403E63:
//   loading does not take the torpedo out of storage);
// - the torpedo data computer (SolveTDC, SimTdcSolve): from the target's bearing, range, course and
//   speed it computes per side the gyro angle and run time, iterating for the torpedo's 95 m turn
//   circle, and a fire with `aim` copies the solution, speed and depth into the torpedo;
// - the launch: the torpedo is pushed out over "eject_time" seconds (at least 0.5), with the
//   eject effect at the muzzle and at least 3 s between launches from one room, then released
//   into the world with the boat's velocity and started (amun_Torpedo takes over); the door then
//   closes (and, with auto reload, the tube reloads).
// Multiplayer: door, fire and end-of-fire messages (0x978, 0x979, 0x97A) mirror it on the clients.
#include "SimAttached.h"
#include "../property/property.h"
#include "Torpedo.h"
#include "SimSer.h"
#include <math.h>
#include "../CommunityPatches/CPInterface.h"
#include "CPSim.h"

// The net side (0x84 bytes, vftable 0x10035e78).
SIM_WEAPON_NET(CSimSubTorpedoNet, 0x2DD7CB07)

#include "../Sim/SubTorpedoSys.h"   // STorpTube, STorpBank, STorpPair, wpn_SubTorpedoSys (moved there, cleanup C5)
#include "../Kernel/ArgLog.h"
class wpn_SubTorpedoSysClass : public CRuntimeProps
{
public:
    wpn_SubTorpedoSysClass();     // 0x10011580
    virtual unsigned int GetClassID() { return SUBTORPEDOSYS_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, uintptr_t id0, uintptr_t)
    {
        return new wpn_SubTorpedoSys(list, (sObject *)id0);
    }
};

static wpn_SubTorpedoSysClass s_SubTorpedoSysClass;

// FUNCTION: SH3SIM 0x10011450 CSimSubTorpedoNet::GetClassID
// FUNCTION: SH3SIM 0x10011460 CSimSubTorpedoNet::IsKindOf
// FUNCTION: SH3SIM 0x10011490 wpn_SubTorpedoSys::TubeFlooded
// FUNCTION: SH3SIM 0x100114d0 wpn_SubTorpedoSys::IsKindOf
// FUNCTION: SH3SIM 0x10011510 wpn_SubTorpedoSys::Clone
// FUNCTION: SH3SIM 0x10011540 wpn_SubTorpedoSys::GetClassID
// FUNCTION: SH3SIM 0x10011550 wpn_SubTorpedoSysClass::CreateInstance
// FUNCTION: SH3SIM 0x10011c70 ??0wpn_SubTorpedoSys@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z
// FUNCTION: SH3SIM 0x10011d50 ??_Gwpn_SubTorpedoSys@@UAEPAXI@Z

// FUNCTION: SH3SIM 0x10011580
wpn_SubTorpedoSysClass::wpn_SubTorpedoSysClass()
{
    ExportClass("wpn_SubTorpedoSys", "wpn_SubTorpedoSys Render Controller.", (RuntimeCategory)1000,
        new CCopyProp("auto_open", "bool", "Automatically open the tube doors before torpedo launch.", (void *)offsetof(wpn_SubTorpedoSys, m_bAutoOpen), 1,
        new CCopyProp("eject_time", "float", "Torpedo evacuating time [s].", (void *)offsetof(wpn_SubTorpedoSys, m_fEjectTime), 4,
        new CInstanceProp("eject_effect", "object", "The torpedo's eject effect.", (void *)offsetof(wpn_SubTorpedoSys, m_pEjectEffect),
            (sRuntimeInstance **)sObject::globallist, 0, 0,
        new CListProp("Tubes", "The submarine's torpedo tubes.", (void *)offsetof(wpn_SubTorpedoSys, m_pTubes), (void *)offsetof(wpn_SubTorpedoSys, m_nTubes), sizeof(STorpTube),
            new CGroupProp("", "", 0,
                new CAllocStrProp("door", "The tube's door.", (char **)offsetof(STorpTube, m_pDoor),
                new CAllocStrProp("ext_door", "The tube's external door, if any.", (char **)offsetof(STorpTube, m_pExtDoor),
                new CCopyProp("torpedo", "enum{T_I, T_I_FAT_I, T_II, T_III, T_III_FAT_II, T_IV, T_V, T_I_LUT_I, T_III_LUT_II, T_XI, T_VII}", "The initial tube's torpedo type.", (void *)offsetof(STorpTube, m_pTorpedo), sizeof(int),0))),0),
        new CGroupProp("Rooms", "The torpedo rooms settings", 0,
            new CGroupProp("Fore", "The fore torpedo room settings", 0,
                new CListProp("Storage", "The fore torpedo storage.", (void *)offsetof(wpn_SubTorpedoSys, m_Banks[0].m_pStorage), (void *)offsetof(wpn_SubTorpedoSys, m_Banks[0].m_nSlots), sizeof(amun_Torpedo *),
                    new CCopyProp("torpedo", "enum{T_I, T_I_FAT_I, T_II, T_III, T_III_FAT_II, T_IV, T_V, T_I_LUT_I, T_III_LUT_II, T_XI, T_VII}", "The torpedo type.", 0, sizeof(int),0),
                new CCopyProp("load_time", "float", "Tube load time [min].", (void *)offsetof(wpn_SubTorpedoSys, m_Banks[0].m_fLoadTime), 4,0)),
            new CGroupProp("Aft", "The aft torpedo room settings", 0,
                new CListProp("Storage", "The aft torpedo storage.", (void *)offsetof(wpn_SubTorpedoSys, m_Banks[1].m_pStorage), (void *)offsetof(wpn_SubTorpedoSys, m_Banks[1].m_nSlots), sizeof(amun_Torpedo *),
                    new CCopyProp("torpedo", "enum{T_I, T_I_FAT_I, T_II, T_III, T_III_FAT_II, T_IV, T_V, T_I_LUT_I, T_III_LUT_II, T_XI, T_VII}", "The torpedo type.", 0, sizeof(int),0),
                new CCopyProp("load_time", "float", "Tube load time [min].", (void *)offsetof(wpn_SubTorpedoSys, m_Banks[1].m_fLoadTime), 4,0)),0)),
        new CGroupProp("External", "The external torpedo storage settings", 0,
            new CGroupProp("Fore", "The fore external torpedo storage settings", 0,
                new CListProp("Storage", "The fore external torpedo storage.", (void *)offsetof(wpn_SubTorpedoSys, m_Pairs[0].m_pStorage), (void *)offsetof(wpn_SubTorpedoSys, m_Pairs[0].m_nPlaces), sizeof(amun_Torpedo *),
                    new CCopyProp("torpedo", "enum{T_I, T_I_FAT_I, T_II, T_III, T_III_FAT_II, T_IV, T_V, T_I_LUT_I, T_III_LUT_II, T_XI, T_VII}", "The torpedo type.", 0, sizeof(int),0),
                new CCopyProp("xfer_time", "float", "Internal transfer time [min].", (void *)offsetof(wpn_SubTorpedoSys, m_Banks[0].m_fTransferTime), 4,0)),
            new CGroupProp("Aft", "The aft external torpedo storage settings", 0,
                new CListProp("Storage", "The aft external torpedo storage.", (void *)offsetof(wpn_SubTorpedoSys, m_Pairs[1].m_pStorage), (void *)offsetof(wpn_SubTorpedoSys, m_Pairs[1].m_nPlaces), sizeof(amun_Torpedo *),
                    new CCopyProp("torpedo", "enum{T_I, T_I_FAT_I, T_II, T_III, T_III_FAT_II, T_IV, T_V, T_I_LUT_I, T_III_LUT_II, T_XI, T_VII}", "The torpedo type.", 0, sizeof(int),0),
                new CCopyProp("xfer_time", "float", "Internal transfer time [min].", (void *)offsetof(wpn_SubTorpedoSys, m_Banks[1].m_fTransferTime), 4,0)),0)),0)))))));
}
ENG_ASSERT_OFFSET(wpn_SubTorpedoSys, m_bAutoOpen, 0x140);
ENG_ASSERT_OFFSET(wpn_SubTorpedoSys, m_fEjectTime, 0x144);
ENG_ASSERT_OFFSET(wpn_SubTorpedoSys, m_pEjectEffect, 0x13c);
ENG_ASSERT_OFFSET(wpn_SubTorpedoSys, m_pTubes, 0xac);
ENG_ASSERT_OFFSET(wpn_SubTorpedoSys, m_nTubes, 0xb0);
#include "../Stability/Stability.h"   // (after the class ctor: an include before it changes that ctor's stack slots)
#include "SimInline.h"   // SimFindNamed, SimFindCtlHere, SubFind, SimDupBlock, SimSerFloats, SimAngDist, SimSub3, SimMad3, SimFastSqrt, SimRandExp
#include "../Sim/Submarine.h"   // unit_Submarine::m_pWeapons (ours)

// The copy owns copies of the tube table and of the storage lists; a reserve's transfer timers
// start at 0 (and keep the original's pointer when the reserve is empty).
// FUNCTION: SH3SIM 0x10011d70
wpn_SubTorpedoSys::wpn_SubTorpedoSys(wpn_SubTorpedoSys &other) : CSimAttached(other)
{
    m_nTubes = other.m_nTubes;
    m_pTubes = (STorpTube *)SimDupBlock(other.m_pTubes, m_nTubes * sizeof(STorpTube));
    int j;
    for (j = 0; j < 2; j++) {
        m_Banks[j] = other.m_Banks[j];
        m_Banks[j].m_pStorage = (char *)SimDupBlock(m_Banks[j].m_pStorage, m_Banks[j].m_nSlots * sizeof(amun_Torpedo *));
    }
    for (j = 0; j < 2; j++) {
        m_Pairs[j] = other.m_Pairs[j];
        m_Pairs[j].m_pStorage = (char *)SimDupBlock(m_Pairs[j].m_pStorage, m_Pairs[j].m_nPlaces * sizeof(amun_Torpedo *));
        if (m_Pairs[j].m_nPlaces) {
            m_Pairs[j].m_pProgressBlock = (char *)EngAlloc(m_Pairs[j].m_nPlaces * 4, 0, 0);
            memset(m_Pairs[j].m_pProgressBlock, 0, m_Pairs[j].m_nPlaces * 4);
        }
    }
    memcpy(m_anTdcInBits, other.m_anTdcInBits, 0x30);
    m_pEjectEffect = other.m_pEjectEffect;
    m_bAutoOpen = other.m_bAutoOpen;
    m_bAutoReload = other.m_bAutoReload;
    m_bUnlimited = other.m_bUnlimited;
    m_fEjectTime = other.m_fEjectTime;
    m_nPending = other.m_nPending;
}
// FUNCTION: SH3SIM 0x10011f60
wpn_SubTorpedoSys::~wpn_SubTorpedoSys()
{
    int i;
    if (m_pRoot == this) {
        for (i = 0; i < m_nTubes; i++) {
            if (m_pTubes[i].m_pDoor)
                EngFree(m_pTubes[i].m_pDoor);
            if (m_pTubes[i].m_pExtDoor)
                EngFree(m_pTubes[i].m_pExtDoor);
        }
    } else {
        for (i = 0; i < m_nTubes; i++)
            if (m_pTubes[i].m_pTorpedo)
                ((sRefTarget *)m_pTubes[i].m_pTorpedo->target)->DeleteMe();
    }
    if (m_pTubes)
        EngFree(m_pTubes);
    for (int j = 0; j < 2; j++) {
        if (m_Banks[j].m_pStorage)
            EngFree(m_Banks[j].m_pStorage);
        if (m_Pairs[j].m_pStorage)
            EngFree(m_Pairs[j].m_pStorage);
        if (m_Pairs[j].m_pProgressBlock)
            EngFree(m_Pairs[j].m_pProgressBlock);
    }
}

// FUNCTION: SH3SIM 0x10012090
sRuntimeClass *wpn_SubTorpedoSys::GetRuntimeClass()
{
    return &s_SubTorpedoSysClass;
}

// FUNCTION: SH3SIM 0x100120a0
void wpn_SubTorpedoSys::CreateNet()
{
    new CSimSubTorpedoNet(this);
}

// A stern tube (its position behind the centre).
#define TUBE_STERN(t)   ((t)->m_vPos[2] < 0 ? 1 : 0)

// A vector set from three values (arguments evaluated right to left).
inline void SimSet3(float *v, float x, float y, float z)
{
    v[0] = x;
    v[1] = y;
    v[2] = z;
}

// A point into a frame, in place (v may be read after its stores).
inline void SimXform(float *v, Transform3D &f)
{
    float x = f.m[0][1] * v[1] + f.m[0][2] * v[2] + v[0] * f.m[0][0] + f.t[0];
    float y = (f.m[1][0] * v[0] + f.m[1][1] * v[1]) + f.m[1][2] * v[2] + f.t[1];
    v[2] = (f.m[2][0] * v[0] + f.m[2][1] * v[1]) + f.m[2][2] * v[2] + f.t[2];
    v[0] = x;
    v[1] = y;
}


// A door's animation controller (class 0x12) among the object's controllers.
inline sController *SimDoorCtl(sObject *o)
{
    sRuntimeInstance *c;
    for (c = (sRuntimeInstance *)o->renderControllers; c; c = (sRuntimeInstance *)c->next)
        if (c->IsKindOf(0x12))
            return (sController *)c;
    for (c = o->controllers; c; c = (sRuntimeInstance *)c->next)
        if (c->IsKindOf(0x12))
            return (sController *)c;
    return 0;
}

#include "../SH3Collisions/SH3ZonesCtrl.h"   // CZonesCtrl, CZoneState, CZone (were the CSimValueSrc / CSimValueObj views)

static bool s_bSimTubeFree;                 // 0x10045da0: a tube without a door is never blocked   // our name

// The tubes: the doors (by name) and their controllers stopped, the external door's compartment,
// the tube's position (the door's box centre, its near face, in the boat's frame), the initial
// torpedo; the times (minutes into seconds; x6 with the realistic reload setting) and the storage
// types; the fore and aft tube limits; the bindings of the rooms' damage values; the submarine.
// FUNCTION: SH3SIM 0x100120e0
int wpn_SubTorpedoSys::Init()
{
    sObject *obj = (sObject *)target;
    if (CSimController::Init())
        return 1;
    for (int i = 0; i < m_nTubes; i++) {
        STorpTube *t = &m_pTubes[i];
        t->m_pBlocked = &s_bSimTubeFree;
        t->m_pRoom = 0;
        t->m_anPosBits[2] = 0;
        t->m_anPosBits[1] = 0;
        t->m_anPosBits[0] = 0;
        for (int k = 0; k < 2; k++) {
            sObject *o = SimFindNamed((sObject *)target, (&t->m_pDoor)[k]);
            (&t->m_pDoor)[k] = 0;
            (&t->m_pDoor)[k] = (char *)(o ? SimDoorCtl(o) : 0);
            if ((&t->m_pDoor)[k]) {
                ((sController *)(&t->m_pDoor)[k])->Reset();
                ((sController *)(&t->m_pDoor)[k])->self = 0;
                ((sController *)(&t->m_pDoor)[k])->running = false;
            }
            if (k) {
                new CSimAttached((sObject *)this, &t->m_pRoom, o, 1);
                t->m_pRoom->running = false;
            } else {
                if (o) {
                    // the centre of the geometry's bounding box (x, y) at its minimum z
                    SimSet3(&t->m_vPos[0], (o->geometry->bboxMax[0] + o->geometry->bboxMin[0]) * 0.5f,
                        (o->geometry->bboxMax[1] + o->geometry->bboxMin[1]) * 0.5f, o->geometry->bboxMin[2]);
                    SimXform(&t->m_vPos[0], o->local);
                }
                if (t->m_pDoor)
                    t->m_pBlocked = &((sController *)t->m_pDoor)->running;
            }
        }
        int type = TorpTypeOf(t->m_pTorpedo);       // (the "torpedo" property's type)
        if (type >= 0 && type < 11)
            LoadTube(t, g_apSimTorpedoes[type]);
        else {
            t->m_pNext = 0;
            t->m_pTorpedo = 0;
        }
        t->m_anLoadBits[0] = 0;
        t->m_anLoadBits[2] = 0;
        t->m_anLoadBits[3] = 0;
    }
    int n[4] = { m_Banks[0].m_nSlots, m_Banks[1].m_nSlots, m_Pairs[0].m_nPlaces, m_Pairs[1].m_nPlaces };
    amun_Torpedo **a[4] = { m_Banks[0].m_ppSlots, m_Banks[1].m_ppSlots, m_Pairs[0].m_ppTypes, m_Pairs[1].m_ppTypes };
    float *tm[4] = { &(&m_Banks[0])->m_fLoadTime, &(&m_Banks[1])->m_fLoadTime, &(&m_Banks[0])->m_fTransferTime,
                     &(&m_Banks[1])->m_fTransferTime };
    for (unsigned int k = 0; k < 4; k++) {
        *tm[k] *= 60.0f;
        if (m_pSettings && m_pSettings->m_bSwitch[11])
            *tm[k] *= 6.0f;
        for (int j = 0; j < n[k]; j++) {
            int ty = TorpTypeOf(a[k][j]);       // the type the property / the port page wrote, into its prototype
            a[k][j] = ty >= 0 && ty < 11 ? g_apSimTorpedoes[ty] : 0;
        }
    }
    float &fore = m_fLimit[0], &aft = m_fLimit[1];   // the tube limits
    aft = 0;
    fore = 0;
    for (int j = 0; j < m_nTubes; j++) {
        STorpTube *u = &m_pTubes[j];
        if (u->m_vPos[2] > fore)
            fore = u->m_vPos[2] * 10.0f;
        else if (u->m_vPos[2] < aft)
            aft = u->m_vPos[2] * 10.0f;
    }
    fore += 3.5f;
    aft -= 3.5f;
    m_fEjectTime = m_fEjectTime > 0.5f ? m_fEjectTime : 0.5f;
    sRuntimeInstance *gauges = SubFind((sObject *)m_pGame, 0x346F3CD1);
    CZonesCtrl *src = (CZonesCtrl *)SubFind(obj, ZONES_CLASSID);
    if (gauges && src) {
        for (int k = 0; k < src->GetZoneCount(); k++) {
            CZoneState *q = &src->m_pStates[k];
            int kind = q->m_pZone->m_nType;
            if (kind >= 0x24 && kind <= 0x25)
                m_Banks[q->m_pZone->GetCenter()[2] < 0 ? 1 : 0].m_pDamage = &q->m_fLevel;
        }
    }
    m_nPending = 0;
    if (!FindController(0, 0x2E7A6593, 0))
        return 1;
    m_ppSelf = (CSimAttached **)&((unit_Submarine *)m_Link.m_pTarget)->m_pWeapons;
    if (m_ppSelf)
        *m_ppSelf = this;
    return 0;
}

// Errors returned by the slots: 1 no such tube, 2 loaded, 3 empty, 4 loading, 5 firing, 6 door
// open, 7 door shut, 8 no torpedo stored, 9 flooded, 11 bad index, 12 no room, 13 being loaded.

// FUNCTION: SH3SIM 0x10012660
int wpn_SubTorpedoSys::StartTransfer(int side, int k)
{
    if (side >= 0 && side < 2 && k >= 0) {
        STorpPair *p = &m_Pairs[side];
        if (k < p->m_nPlaces) {
            float *f = &((float *)p->m_pProgressBlock)[k];
            if (*f == 0) {
                int room = 0;
                for (int j = 0; j < m_Banks[side].m_nSlots; j++)
                    if (!m_Banks[side].m_ppSlots[j])
                        room++;
                for (int i = 0; i < m_nTubes; i++) {
                    STorpTube *t = &m_pTubes[i];
                    if (TUBE_STERN(t) == side && t->m_fLoad != 0 && !t->m_bLoading)
                        room--;
                }
                if (room < 1)
                    return 12;
                *f = 1.0f;
                m_nPending |= 1;
            }
            return 0;
        }
    }
    return 11;
}

// FUNCTION: SH3SIM 0x10012770
int wpn_SubTorpedoSys::StopTransfer(int side, int k)
{
    if (side < 0) {
        for (int i = 0; i < 2; i++)
            StopTransfer(i, k);
    } else {
        if (side > 2)
            return 11;
        int n = m_Pairs[side].m_nPlaces;
        float *f = (float *)m_Pairs[side].m_pProgressBlock;
        if (k < 0) {
            for (int j = 0; j < n; j++)
                if (f[j] != 0)
                    StopTransfer(side, j);
        } else if (k <= n) {
            if (f[k] != 0) {
                f[k] = 0;
                m_nPending |= 1;
            }
        } else
            return 11;
    }
    return 0;
}

// A torpedo of the type into the tube: the type's object cloned, turned with the tube, at the
// tube's position less half its length; the torpedo controller stopped.   // our name
// FUNCTION: SH3SIM 0x10012830
void wpn_SubTorpedoSys::LoadTube(STorpTube *t, amun_Torpedo *type)
{
    sObject *proto;
    if (type && (proto = (sObject *)type->target) != 0) {
        sObject *o = SimSpawn(proto, 0, 0);
        o->local.Init(true, false);
        float s = t->m_vPos[2] >= 0 ? 1.0f : -1.0f;
        o->local.m[2][2] = s;
        o->local.m[0][0] = s;
        SimSet3(o->local.t, t->m_vPos[0], t->m_vPos[1],
            t->m_vPos[2] - (STAB_SEL(o->geometry ? o->geometry->bboxMax[2] : (o->child && o->child->geometry ? o->child->geometry->bboxMax[2] : 0.0f), o->geometry->bboxMax[2]) + 0.1f) * s);   // SIM-115: root without geometry
        o->local.flag = true;
        t->m_pNext = type;
        t->m_pTorpedo = (CSimController *)SimFindCtl(o, 0x2F39AE75, 0);
        STAB_DO(if (t->m_pTorpedo) t->m_pTorpedo->Stop()) STAB_ORIG(t->m_pTorpedo->Stop())   // SIM-115: no torpedo controller (empty tube)
    }
}

// FUNCTION: SH3SIM 0x10012900
void wpn_SubTorpedoSys::SetTubeTorpedo(STorpTube *t, int type)
{
    if (type >= 11)
        return;
    t->m_fLoad = 0;
    if (t->m_pTorpedo) {
        if (((amun_Torpedo *)t->m_pTorpedo)->m_nType == type)
            return;
        ((sRefTarget *)t->m_pTorpedo->target)->DeleteMe();
        t->m_pTorpedo = 0;
    }
    if (type >= 0)
        LoadTube(t, g_apSimTorpedoes[type]);
}

// FUNCTION: SH3SIM 0x10012950
int wpn_SubTorpedoSys::SetTubeDoor(int i, bool open)
{
    if (i >= 0 && i < m_nTubes) {
        STorpTube *t = &m_pTubes[i];
        if (open != t->m_bOpen) {
            int side = TUBE_STERN(t);
            if (!(m_bMaster && *(float *)m_Banks[side].m_pDamage > 0.6f) && !TubeFlooded(i)) {
                if (open) {
                    if (t->m_fLoad != 0)
                        return 4;
                } else if (t->m_fLaunch != 0)
                    return 5;
                t->m_bOpen = open;
                for (int k = 0; k < 2; k++)
                    if ((&t->m_pDoor)[k]) {
                        ((sController *)(&t->m_pDoor)[k])->speed = open ? 1.0f : -1.0f;
                        ((sController *)(&t->m_pDoor)[k])->running = true;
                    }
                if (m_bMaster && m_pNet)
                    m_pNet->Message(0x978, i, open);
                sVirtual *snd = (sVirtual *)((unit_Ship *)m_Link.m_pTarget)->m_nSoundCtl;
                if (snd)
                    snd->Message(open ? 1 : 2, 0, 0);
                if (!open && m_bAutoReload)
                    return ReloadTube(i, -1);
                return 0;
            }
            return 9;
        }
        return 0;
    }
    return 1;
}

// FUNCTION: SH3SIM 0x10012af0
void wpn_SubTorpedoSys::SetAutoReload(bool on)
{
    if (m_bAutoReload != on) {
        m_bAutoReload = on;
        if (on)
            m_nPending |= 1;
    }
}

// FUNCTION: SH3SIM 0x10012b10
int wpn_SubTorpedoSys::ReloadTube(int i, int k)
{
    if (i < 0 || i >= m_nTubes)
        return 1;
    STorpTube *t = &m_pTubes[i];
    if (t->m_bOpen)
        return 6;
    if (t->m_pTorpedo) {
        if (t->m_fLoad == 0)
            return 2;
        if (t->m_bLoading)
            return 4;
    } else {
        int side = TUBE_STERN(t);
        int n = m_Banks[side].m_nSlots;
        if (k >= n)
            return 11;
        amun_Torpedo **a = (amun_Torpedo **)m_Banks[side].m_pStorage;
        if (k < 0)
            for (k = n - 1; k >= 0 && !a[k]; k--)
                ;
        if (k < 0 || !a[k])
            return 8;
        LoadTube(t, a[k]);
        if (!m_bUnlimited)
            a[k] = 0;
    }
    t->m_fLoad = 1.0f - t->m_fLoad;
    t->m_bLoading = true;
    m_nPending |= 1;
    return 0;
}

// The tube's torpedo back into the first free storage place of the bank.
inline void SimTubeStore(STorpTube *t, int n, amun_Torpedo **a)
{
    for (int j = 0; j < n && t->m_pTorpedo; j++)
        if (!a[j]) {
            a[j] = t->m_pNext;
            ((sRefTarget *)t->m_pTorpedo->target)->DeleteMe();
            t->m_pNext = 0;
            t->m_pTorpedo = 0;
        }
}

// FUNCTION: SH3SIM 0x10012c40
int wpn_SubTorpedoSys::UnloadTube(int i)
{
    if (i < 0 || i >= m_nTubes)
        return 1;
    STorpTube *t = &m_pTubes[i];
    if (t->m_bOpen)
        return 6;
    if (!t->m_pTorpedo)
        return 3;
    if (t->m_fLoad != 0 && !t->m_bLoading)
        return 13;
    int side = TUBE_STERN(t);
    int n = m_Banks[side].m_nSlots;
    amun_Torpedo **a = m_Banks[side].m_ppSlots;
    int room = 0;
    for (int j = 0; j < n; j++)
        if (!a[j])
            room++;
    for (int u = 0; u < m_nTubes; u++) {
        if (u != i) {
            STorpTube *o = &m_pTubes[u];
            if (TUBE_STERN(o) == side && o->m_fLoad != 0 && !o->m_bLoading)
                room--;
        }
    }
    if (room < 1)
        return 12;
    if ((t->m_fLoad = 1.0f - t->m_fLoad) != 0) {
        t->m_bLoading = false;
        m_nPending |= 1;
    } else
        SimTubeStore(t, n, a);
    return 0;
}

#include "SimModHooks.h"   // the mod API's weapon events (WP4; nothing without the API)
// FUNCTION: SH3SIM 0x10012e10
int wpn_SubTorpedoSys::FireTube(int i, bool aim)
{
    if (i >= 0 && i < m_nTubes) {
        STorpTube *t = &m_pTubes[i];
        int side = TUBE_STERN(t);
        if (!(m_bMaster && *(float *)m_Banks[side].m_pDamage > 0.6f) && !TubeFlooded(i)) {
            if (t->m_pTorpedo && t->m_fLoad == 0) {
                if (t->m_fLaunch != 0)
                    return 5;
                if (!t->m_bOpen) {
                    if (!m_bAutoOpen)
                        return 7;
                    int r = SetTubeDoor(i, true);
                    if (r)
                        return r;
                }
                if (aim) {
                    SolveTDC();
                    ((amun_Torpedo *)t->m_pTorpedo)->m_vRun[0] = m_fTorpSpeed;
                    ((amun_Torpedo *)t->m_pTorpedo)->m_fDepth = m_fDepth;
                    ((amun_Torpedo *)t->m_pTorpedo)->m_fGyroAngle = m_fGyro[TUBE_STERN(t)];
                    ((amun_Torpedo *)t->m_pTorpedo)->m_fRunTimeLeft = m_fRunTime[TUBE_STERN(t)];
                }
                ((amun_Torpedo *)t->m_pTorpedo)->m_fGyroAngle += t->m_fGyro;
                ((amun_Torpedo *)t->m_pTorpedo)->m_Link.Set(m_Link.m_pTarget);
                sVirtual *snd = (sVirtual *)((unit_Ship *)m_Link.m_pTarget)->m_nEventCamera;
                char *at;
                if (snd && STAB_SEL(t->m_pExtDoor && (at = (char *)((sController *)t->m_pExtDoor)->target) != 0, (at = (char *)((sController *)t->m_pExtDoor)->target) != 0))   // SIM-102: no external door
                    snd->Message(1, (uintptr_t)(at - 0x38), (uintptr_t)(at - 0x38));
                t->m_fLaunch = 1.0f;
                m_nPending |= 2;
                if (SH3MOD_DLL_LISTENING(SH3EV_WEAPON_FIRED))
                    SimModWeaponFired(SH3WK_TORPEDO, (CSimUnitBase *)m_Link.m_pTarget, 1, -1, (CSimController *)t->m_pTorpedo);
                if (SH3MOD_DLL_LISTENING(SH3EV_ROUND_LAUNCHED))
                    SimModRoundLaunched(SH3WK_TORPEDO, (CSimController *)t->m_pTorpedo, (CSimController *)m_Link.m_pTarget);
                return 0;
            }
            return 3;
        }
        return 9;
    }
    return 1;
}

// The torpedo data computer.  m_fBearing .. m_fSpeed: the target's bearing, range, course and speed;
// m_fTorpSpeed the torpedo's speed; per side the gyro angle m_fGyro, the run time m_fRunTime and the
// fore/aft tube position used as the launch point m_fLimit (set in Init).   // our names

// The time *t at which a torpedo from the origin at speed s meets a target at (x, y) moving with
// (vx, vy) (the smaller non-negative root), and the bearing to that point; 0 without a solution.
// FUNCTION: SH3SIM 0x10013050
float SimTdcIntercept(float *t, float x, float y, float vx, float vy, float s)   // our name
{ SH3_ARGLOG(SH3ArgRec("SH3Sim!SimTdcIntercept").F(1, x).F(2, y).F(3, vx).F(4, vy).F(5, s));
    float a = vx * vx + vy * vy - s * s;
    float b = x * vx + y * vy;
    float c = x * x + y * y;
    if ((float)fabs(a) < 1.17549435e-38f) {
        if ((float)fabs(b) < 1.17549435e-38f)
            return 0;
        *t = c / b * -0.5f;
    } else {
        a = 1.0f / a;
        b *= a;
        float d = b * b - c * a;
        if (d < 0)
            return 0;
        d = (float)sqrt(d);
        float t1 = d - b;
        *t = t1;
        if (t1 <= 0)
            *t = -b - d;
        else {
            float t2 = -b - d;
            if (t2 < t1 && t2 >= 0)
                *t = t2;
        }
    }
    if (*t >= 0)
        return -(float)atan2(vx * *t + x, vy * *t + y);
    return 0;
}

// One side's solution (p: the tube's offset, p[2] its fore/aft position): the target's motion
// relative to the boat, the run time and the gyro angle, refined twice for the torpedo's turn
// circle (95 m).   // our name
// FUNCTION: SH3SIM 0x10013180
void SimTdcSolve(float *p, wpn_SubTorpedoSys *w, float *t, float *ang)
{
    float *f = &w->m_fBearing;
    float s = p[2] < 0 ? -1.0f : 1.0f;
    float T = 10.0f / w->m_fTorpSpeed;
    *t = T;
    T += w->m_fEjectTime;
    float c = f[0] - f[2] - 3.1415925f;
    float vx = (float)sin(c) * s;          // 1.4b's order: (sin * s) * f[3]
    vx *= f[3];
    float vy = (float)cos(c) * s;
    vy *= f[3];
    float *u = ((obj_Hydro *)w->m_Link.m_pTarget)->m_vBodyVel.v;
    float X = ((float)sin(f[0]) * f[1] - p[0]) * s + vx * T - u[0] * w->m_fEjectTime * s;
    float Y = ((float)cos(f[0]) * f[1] - p[2]) * s + vy * T - u[2] * w->m_fEjectTime * s - 10.0f;
    float k = 95.0f / w->m_fTorpSpeed;
    float r = SimTdcIntercept(&T, X, Y, vx, vy, w->m_fTorpSpeed);
    *ang = r;
    for (int n = 2; n; n--) {
        float g = *ang < 0 ? -1.0f : 1.0f;
        float a = g * *ang;
        *ang = a;
        T = k * a;
        float X4 = vx * T + (1.0f - (float)cos(a)) * g * 95.0f + X;
        float Y4 = (float)((vy * T + Y) - (x87float)(float)sin(a) * 95.0f);
        r = SimTdcIntercept(&T, X4, Y4, vx, vy, w->m_fTorpSpeed);
        *ang = r;
    }
    *t = r * k + *t + T;
}

// FUNCTION: SH3SIM 0x10013000
void wpn_SubTorpedoSys::SolveTDC()
{
    float p[3];
    p[0] = 0;
    p[1] = 0;
    for (int k = 0; k < 2; k++) {
        p[2] = m_fLimit[k];
        SimTdcSolve(p, this, &m_fRunTime[k], &m_fGyro[k]);
    }
}
// Per bank: a tube being loaded or unloaded runs on (auto reload starts the empty tubes first);
// otherwise the most advanced external transfer.   // our name
// FUNCTION: SH3SIM 0x10013360
void wpn_SubTorpedoSys::Reload(float dt)
{
    m_nPending ^= 1;
    for (int side = 0; side < 2; side++) {
        if (!m_Banks[side].m_pLoadingTube) {
            if (m_bAutoReload)
                for (int i = 0; i < m_nTubes; i++) {
                    STorpTube *t = &m_pTubes[i];
                    if (!t->m_pTorpedo && TUBE_STERN(t) == side)
                        ReloadTube(i, -1);
                }
            for (int i = 0; i < m_nTubes && !m_Banks[side].m_pLoadingTube; i++) {
                STorpTube *t = &m_pTubes[i];
                if (t->m_fLoad != 0 && TUBE_STERN(t) == side)
                    m_Banks[side].m_pLoadingTube = t;
            }
        }
        if (m_Banks[side].m_pLoadingTube) {
            m_nPending |= 1;
            STorpTube *t = m_Banks[side].m_pLoadingTube;
            if (*t->m_pBlocked)
                continue;
            if (m_bMaster && *m_Banks[side].m_pDamage > 0.6f)
                continue;
            float k = m_bMaster ? *m_Banks[side].m_pCrew : 1.0f;
            if (k == 0)
                continue;
            float lt = (&m_Banks[side])->m_fLoadTime;
            SIMMOD_RELOAD(lt, SH3RS_TUBE, SH3WK_TORPEDO, (CSimController *)m_Link.m_pTarget, side, k)   // (5D D2)
#ifdef SH3SIM_CP     // hsie.internal_reload: a paused reload does not store the new value (CPSim.cpp).  The option is
                     // tested here and the arithmetic stays here (F-CORE-02): off, or no interface, the original
                     // statement runs; on, the step stays on the x87 stack as in GWX's cave 0x1004d102, whose
                     // `<= 0` test is of the new value (st0) also while paused.
            bool paused = g_cpSim && g_cpSim->options->internalTorpedoReload && CPSimIntReloadPaused(this);
            if (paused ? t->m_fLoad - k * (lt > 0.0001 ? dt / lt : t->m_fLoad) <= 0 :
                (t->m_fLoad -= k * (lt > 0.0001 ? dt / lt : t->m_fLoad)) <= 0) {
#else
            t->m_fLoad -= k * (lt > 0.0001 ? dt / lt : t->m_fLoad);
            if (t->m_fLoad <= 0) {
#endif
                t->m_fLoad = 0;
                if (!t->m_bLoading)
                    SimTubeStore(t, m_Banks[side].m_nSlots, m_Banks[side].m_ppSlots);
                m_Banks[side].m_pLoadingTube = 0;
            }
        } else {
            int best = -1;
            for (int j = 0; j < m_Pairs[side].m_nPlaces; j++) {
#ifdef SH3SIM_CP     // hsie.external_reload: the held marker, the transfer state (CPSim.cpp)
                if (g_cpSim)
                    CPSimExtReloadSlot(&((float *)m_Pairs[side].m_pProgressBlock)[j]);
#endif
                if (((float *)m_Pairs[side].m_pProgressBlock)[j] != 0 && (best < 0 || ((float *)m_Pairs[side].m_pProgressBlock)[j] < ((float *)m_Pairs[side].m_pProgressBlock)[best]))
                    best = j;
            }
            if (best < 0)
                continue;
            m_nPending |= 1;
            if (*m_Banks[side].m_pDamage > 0.5f)
                continue;
            float k = m_bMaster ? *m_Banks[side].m_pCrew : 1.0f;
            if (k == 0)
                continue;
            float *f = &((float *)m_Pairs[side].m_pProgressBlock)[best];
            float lt = (&m_Banks[side])->m_fTransferTime;
            SIMMOD_RELOAD(lt, SH3RS_TRANSFER, SH3WK_TORPEDO, (CSimController *)m_Link.m_pTarget, side, k)
#ifdef SH3SIM_CP     // hsie.external_reload: the exe's abort, the weather hold (CPSim.cpp).  As above (F-CORE-02):
                     // the option is tested here; GWX's cave 0x1004d096 drops the step for an abort or a hold
                     // (mode 1: no completion, 2: completes) and otherwise runs the original's step on st0.
            int xm = g_cpSim && g_cpSim->options->externalTorpedoReload ? CPSimExtReloadMode(f) : 0;
            if (xm ? xm == 2 : (*f -= k * (lt > 0.0001 ? dt / lt : *f)) <= 0) {
#else
            *f -= k * (lt > 0.0001 ? dt / lt : *f);
            if (*f <= 0) {
#endif
                *f = 0;
                int n = m_Banks[side].m_nSlots; amun_Torpedo **a = m_Banks[side].m_ppSlots;
                for (int j = 0; j < n; j++)
                    if (!a[j]) {
                        a[j] = m_Pairs[side].m_ppTypes[best];
                        m_Pairs[side].m_ppTypes[best] = 0;
                    }
            }
        }
    }
}

#include "SimClampXform.h"   // SimXform

// The tubes being fired: the torpedo is pushed out of the tube (the eject effect at the muzzle,
// the bank's 3 s interval), then released into the world with the boat's velocity.   // our name
// FUNCTION: SH3SIM 0x10013690
void wpn_SubTorpedoSys::Launch(float dt)
{
    m_nPending ^= 2;
    for (int i = 0; i < m_nTubes; i++) {
        STorpTube *t = &m_pTubes[i];
        if (t->m_fLaunch == 0)
            continue;
        m_nPending |= 2;
        if (m_bMaster && *t->m_pBlocked)
            continue;
        sObject *o = (sObject *)t->m_pTorpedo->target;
        if (t->m_anLoadBits[2] == 0x3F800000) {     // m_fLaunch 1.0f: the launch starts
            float *wait = &(&m_Banks[TUBE_STERN(t)])->m_fLaunchWait;
            if (*wait != 0)
                continue;
            o->ChangeParent((sObject *)target, false);
            o->refcount++;
            float s = t->m_vPos[2] < 0 ? -1.0f : 1.0f;
            ((amun_Torpedo *)t->m_pTorpedo)->m_vLocalVel[2] =
                (float)fabs((o->local.t[2] - t->m_vPos[2]) * s + STAB_SEL(o->geometry ? o->geometry->bboxMin[2] : (o->child && o->child->geometry ? o->child->geometry->bboxMin[2] : 0.0f), o->geometry->bboxMin[2])) / m_fEjectTime * 2;   // SIM-115
            sObject *fx = m_pEjectEffect;
            if (fx) {
                float p[3] = { t->m_vPos[0], t->m_vPos[1], t->m_vPos[2] + 0.04f };
                sObject *e = SimSpawn(fx, (sObject *)target, p);
                e->local.Init(true, false);
                float r = t->m_vPos[2] >= 0 ? 1.0f : -1.0f;
                e->local.m[2][2] = r;
                e->local.m[0][0] = r;
            }
            *wait = 3.0f;
            if (m_bMaster && m_pNet)
                m_pNet->Message(0x979, i, 0);
        }
        float f = t->m_fLaunch - dt / m_fEjectTime;
        t->m_fLaunch = f > 0 ? f : 0;
        float v[3] = { 0, 0, (1 - t->m_fLaunch) * ((amun_Torpedo *)t->m_pTorpedo)->m_vLocalVel[2] * dt };
        SimXform(o->local.t, o->local, v);
        o->local.flag = true;
        if (t->m_fLaunch != 0)
            continue;
        o->ChangeParent(((sObject *)target)->parent, true);
        o->UpdateMatrix(1);
        o->refcount--;
        t->m_pTorpedo->Reset();
        amun_Torpedo *tp = (amun_Torpedo *)t->m_pTorpedo;
        float *u = ((obj_Hydro *)m_Link.m_pTarget)->m_vBodyVel.v;
        tp->m_vLocalVel[0] = tp->m_vLocalVel[0] * 10.0f + u[0];
        tp->m_vLocalVel[1] = tp->m_vLocalVel[1] * 10.0f + u[1];
        tp->m_vLocalVel[2] = tp->m_vLocalVel[2] * 10.0f + u[2];
        if (m_bMaster && m_pNet)
            m_pNet->Message(0x97A, i, 0);
        t->m_pTorpedo = 0;
        SetTubeDoor(i, false);
    }
}

// The interval timers of both banks run down; then the reload and the launches when pending
// (m_nPending bit 0: reload, bit 1: launch; no reload while the boat is ...+0x4BC).
// FUNCTION: SH3SIM 0x10013a00
void wpn_SubTorpedoSys::Update(float dt)
{
    if ((&m_Banks[0])->m_fLaunchWait != 0 && ((&m_Banks[0])->m_fLaunchWait -= dt) < 0)
        (&m_Banks[0])->m_fLaunchWait = 0;
    if ((&m_Banks[1])->m_fLaunchWait != 0 && ((&m_Banks[1])->m_fLaunchWait -= dt) < 0)
        (&m_Banks[1])->m_fLaunchWait = 0;
    if ((m_nPending & 1) && !((unit_Submarine *)m_Link.m_pTarget)->m_bNoExtraNoise)
        Reload(dt);
    if (m_nPending & 2)
        Launch(dt);
}

// FUNCTION: SH3SIM 0x10013ab0
intptr_t wpn_SubTorpedoSys::Message(int msg, uintptr_t p1, uintptr_t p2)
{
    if (msg == 0x13403E63) {
        m_bUnlimited = p1 != 0;
        return 0;
    }
    if (msg == SIMMSG_LINKDELETED) {
        if (OnLinkDeleted()) {
            Remove();
            DeleteMe();
        }
        return 0;
    }
    return CSimController::Message(msg, p1, p2);
}

// ---------------------------------------------------------------- CSimSubTorpedoNet
// Its members are TU 30's (SimNet.cpp range 0x1002b770-0x1002cc2f); written here, where the class
// is declared.  The tube views below are ours: +0x04 the door state, +0x14
// the side (< 0: stern), +0x24 the torpedo loading next, +0x28..+0x34 the reload state.
bool SimWriteInt(CMsgStream *s, unsigned int x);                        // 0x100255b0 (SimNetEx.cpp)

// A torpedo type as an index into g_apSimTorpedoes (-1: none).
inline amun_Torpedo *SimTorpedoOf(int type)
{
    return type < 0 || type > 10 ? 0 : g_apSimTorpedoes[type];
}

// A tube door (an obj_Extensible-like controller) driven open or shut.
inline void SimRunDoor(char *door, bool open)
{
    sController *d = (sController *)door;
    d->speed = open ? 1.0f : -1.0f;
    d->running = true;
}

// FUNCTION: SH3SIM 0x1002b770
int CSimSubTorpedoNet::SendNetMessage(int msg, uintptr_t p1, uintptr_t p2)
{
    CSimMsg *m;
    if (msg == 0x978) {
        sOpenTubeMsg *o = new sOpenTubeMsg(false);
        *(char *)&o->m_nTube = (char)p1;     // A3-SIM-01: the tube index as a raw byte, as the original (0x1002b8a4 mov al,[esp+0x10] / mov [esi+0x38],al); (bool) sent 1 for tubes 3..6
        o->m_bOpen = p2 != 0;
        m = o;
    } else if (msg == 0x979) {
        sFireTubeMsg *f = new sFireTubeMsg(false);
        *(char *)&f->m_nTube = (char)p1;     // A3-SIM-01 (0x1002b7fd)
        amun_Torpedo *t = (amun_Torpedo *)((wpn_SubTorpedoSys *)m_pCtl)->m_pTubes[(char)p1].m_pTorpedo;
        *(char *)&f->m_nTorpType = (char)t->m_nType;
        f->m_nSpeedBits = *(int *)&t->m_vRun[0];
        f->m_nDepthBits = *(int *)&t->m_fDepth;
        f->m_nGyroBits = *(int *)&t->m_fGyroAngle;
        f->m_nRunTimeBits = *(int *)&t->m_fRunTimeLeft;
        SSimID id = m_ID;
        SIDNet &to = f->m_To;
        to.id = id.id;
        to.machine = id.machine;
        GetDefaultMessenger()->Post(f, 0, 0);
        Send((sRefTarget *)t, 1, 0);
        return 1;
    } else if (msg == 0x97A) {
        sEndFireTubeMsg *e = new sEndFireTubeMsg(false);
        *(char *)&e->m_nTube = (char)p1;     // A3-SIM-01 (0x1002b7c2)
        m = e;
    } else
        return CSimNetCtl::SendNetMessage(msg, p1, p2);
    SSimID id = m_ID;
    m->m_To.id = id.id;
    m->m_To.machine = id.machine;
    GetDefaultMessenger()->Post(m, 0, 0);
    return 1;
}

// The slave mirrors the tube doors, the launch (the torpedo with the master's settings, run for
// the message's age) and the end of the launch (the torpedo leaves the boat).
// FUNCTION: SH3SIM 0x1002b8f0
int CSimSubTorpedoNet::OnNetMessage(CSimMsg *msg)
{
    wpn_SubTorpedoSys *w = (wpn_SubTorpedoSys *)m_pCtl;
    unsigned short type = msg->GetObjectType();
    if (type == 0x978) {
        sOpenTubeMsg *o = (sOpenTubeMsg *)msg;
        STAB_RETV((signed char)o->m_nTube < 0 || (signed char)o->m_nTube >= w->m_nTubes, 1) w->m_pTubes[(signed char)o->m_nTube].m_bOpen = o->m_bOpen;   // SIM-106: tube index from the peer
        STorpTube *t = &w->m_pTubes[(signed char)o->m_nTube];
        if (t->m_pDoor)
            SimRunDoor(t->m_pDoor, o->m_bOpen);
        if (t->m_pExtDoor)
            SimRunDoor(t->m_pExtDoor, o->m_bOpen);
        return 1;
    }
    if (type == 0x979) {
        sFireTubeMsg *f = (sFireTubeMsg *)msg;
        STAB_RETV((signed char)f->m_nTube < 0 || (signed char)f->m_nTube >= w->m_nTubes, 1) STorpTube *t = &w->m_pTubes[(signed char)f->m_nTube];   // SIM-106
        w->SetTubeTorpedo(t, *(signed char *)&f->m_nTorpType);
        STAB_RETV(!t->m_pTorpedo, 1) Send((sRefTarget *)t->m_pTorpedo, 1, 0);   // SIM-106: no torpedo of that type
        amun_Torpedo *tp = (amun_Torpedo *)t->m_pTorpedo;
        *(int *)&tp->m_vRun[0] = f->m_nSpeedBits;
        *(int *)&((amun_Torpedo *)t->m_pTorpedo)->m_fDepth = f->m_nDepthBits;
        *(int *)&((amun_Torpedo *)t->m_pTorpedo)->m_fGyroAngle = f->m_nGyroBits;
        *(int *)&((amun_Torpedo *)t->m_pTorpedo)->m_fRunTimeLeft = f->m_nRunTimeBits;
        ((amun_Torpedo *)t->m_pTorpedo)->m_Link.Set(w->m_Link.m_pTarget);
        t->m_fLaunch = 1.0f;
        w->m_nPending |= 2;
        w->m_Banks[t->m_vPos[2] < 0].m_nLaunchWaitBits = 0;
        float dt = GetDefaultMessenger()->GetTime() - f->m_TimePosted;
        if (dt > 0.0005f)
            w->Update(dt);
    } else if (type == 0x97A) {
        STAB_RETV((signed char)((sEndFireTubeMsg *)msg)->m_nTube < 0 || (signed char)((sEndFireTubeMsg *)msg)->m_nTube >= w->m_nTubes, 1)   // A3-REV-05: the peer's tube index, bounded as the 0x978 / 0x979 arms (SIM-106)
        STorpTube *t = &w->m_pTubes[(signed char)((sEndFireTubeMsg *)msg)->m_nTube];
        sObject *o;
        if (t->m_pTorpedo && (o = (sObject *)t->m_pTorpedo->target) != 0) {
            o->ChangeParent(((sObject *)target)->parent, true);
            t->m_pTorpedo->Reset();
            t->m_pTorpedo = 0;
        }
    } else
        return CSimNetCtl::OnNetMessage(msg);
    return 1;
}

// The torpedo room: the flags, then per tube the torpedo (type, its object's count, its aim), the
// door, the torpedo loading next and the reload state; the two banks (stored torpedoes, the tube
// being loaded) and the two reserves; the timers and the selection.
// Reading a stream that runs out (a 1.4b bug, reproduced): a value whose read fails is
// not set, and 1.4b then uses what its variable held.  So the tubes'
// type / count / next type, the banks' and reserves' loop index and the banks' tube index are ONE
// dword `u` in the stream argument's own slot (at first the stream
// pointer, then the last of them read); the banks' and reserves' types are read into the tube
// counter `i` (the tube count, then the last type read); the aim vector and the
// door state persist across the tubes (their first values are stack garbage in both builds).
// FUNCTION: SH3SIM 0x1002bae0
void CSimSubTorpedoNet::SerializeState(CMsgStream *s0)
{
    CMsgStream *s = s0;
    int &u = *(int *)&s0;                           // see above
    float v[3];
    unsigned char open;
    wpn_SubTorpedoSys *w = (wpn_SubTorpedoSys *)m_pCtl;
    SimSerByte(s, (unsigned char *)&w->m_bAutoOpen);
    SimSerByte(s, (unsigned char *)&w->m_bAutoReload);
    SimSerByte(s, (unsigned char *)&w->m_bUnlimited);
    SimSerInt(s, &w->m_fEjectTime);
    int i;
    for (i = 0; i < w->m_nTubes; i++) {
        STorpTube *t = &w->m_pTubes[i];
        if (!s->writing) {
            SimSerIntI(s, &u);                      // the type
            w->SetTubeTorpedo(t, u);
            if (u >= 0) {
                SimSerIntI(s, &u);                  // the object's count (signed, as the original)
                if (t->m_pTorpedo && u > 1) {
                    sObject *o = (sObject *)t->m_pTorpedo->target;
                    o->ChangeParent((sObject *)w->target, false);
                    o->refcount = u;
                }
                SimReadFloats(s, v, 3);
                if (t->m_pTorpedo) {
                    amun_Torpedo *tp = (amun_Torpedo *)t->m_pTorpedo;
                    tp->m_vLocalVel[0] = v[0];
                    tp->m_vLocalVel[1] = v[1];
                    tp->m_vLocalVel[2] = v[2];
                }
            }
            SimSerByteI(s, &open);
            w->SetTubeDoor(i, *(bool *)&open);
            for (int k = 0; k < 2; k++) {
                sController *d = (sController *)(&t->m_pDoor)[k];
                if (d)
                    d->Action(5.0f);
            }
            SimSerIntI(s, &u);                      // the next type
            t->m_pNext = SimTorpedoOf(u);
        } else {
            int type = t->m_pTorpedo ? ((amun_Torpedo *)t->m_pTorpedo)->m_nType : -1;
            SimSerIntI(s, &type);
            if (t->m_pTorpedo) {
                int n = ((sObject *)t->m_pTorpedo->target)->refcount;
                SimSerIntI(s, &n);
                SimWriteFloats(s, ((amun_Torpedo *)t->m_pTorpedo)->m_vLocalVel, 3);
            }
            SimSerByteI(s, &t->m_bOpen);
            int next = t->m_pNext ? t->m_pNext->m_nType : -1;
            SimSerIntI(s, &next);
        }
        SimSerIntI(s, &t->m_fLoad);
        SimSerByteI(s, &t->m_bLoading);
        SimSerIntI(s, &t->m_fLaunch);
        SimSerIntI(s, &t->m_fGyro);
    }
    for (int b = 0; b < 2; b++) {
        STorpBank *k = &w->m_Banks[b];
        STAB_DO(if (!s->writing) { int n = k->m_nSlots; SimSerIntI(s, &n); for (int x = 0; x < n && (x < k->m_nSlots || !s->error); x++) { SimSerIntI(s, &i); if (x < k->m_nSlots) ((amun_Torpedo **)k->m_pStorage)[x] = SimTorpedoOf(i); } if (n < k->m_nSlots) k->m_nSlots = n; } else SimSerIntI(s, &k->m_nSlots)) STAB_ORIG(SimSerIntI(s, &k->m_nSlots))   // SIM-106: no more places than allocated; A2-SIM-03: past the places the count loop ends when the stream is in error (inside them 1.4b's stale reads, 0x1002c120-0x1002c1f6)
        for (u = STAB_SEL(s->writing ? 0 : k->m_nSlots, 0); u < k->m_nSlots; u++) {   // SIM-106: the fixed reader above
            if (!s->writing) {
                SimSerIntI(s, &i);
                ((amun_Torpedo **)k->m_pStorage)[u] = SimTorpedoOf(i);
            } else {
                amun_Torpedo *t = ((amun_Torpedo **)k->m_pStorage)[u];
                int type = t ? t->m_nType : -1;
                SimSerIntI(s, &type);
            }
        }
        if (!s->writing) {
            SimSerIntI(s, &u);                      // the tube being loaded
            k->m_pLoadingTube = STAB_SEL(u < 0 || u >= w->m_nTubes ? 0 : &w->m_pTubes[u], u < 0 ? 0 : &w->m_pTubes[u]);   // SIM-106
        } else {
            int idx;
            for (idx = w->m_nTubes - 1; idx >= 0; idx--)
                if (k->m_pLoadingTube == &w->m_pTubes[idx])
                    break;
            SimSerIntI(s, &idx);
        }
        SimSerIntI(s, &k->m_nLaunchWaitBits);
    }
    for (int p = 0; p < 2; p++) {
        STorpPair *r = &w->m_Pairs[p];
        STAB_DO(if (!s->writing) { int n = r->m_nPlaces; SimSerIntI(s, &n); for (int x = 0; x < n && (x < r->m_nPlaces || !s->error); x++) { int y = x < r->m_nPlaces ? ((int *)r->m_pProgressBlock)[x] : 0; SimSerIntI(s, &i); SimSerIntI(s, &y); if (x < r->m_nPlaces) { ((amun_Torpedo **)r->m_pStorage)[x] = SimTorpedoOf(i); ((int *)r->m_pProgressBlock)[x] = y; } } if (n < r->m_nPlaces) r->m_nPlaces = n; } else SimSerIntI(s, &r->m_nPlaces)) STAB_ORIG(SimSerIntI(s, &r->m_nPlaces))   // SIM-106, A2-SIM-03 (past the places the count loop ends on s->error; a failed read keeps the old value as 1.4b)
        for (u = STAB_SEL(s->writing ? 0 : r->m_nPlaces, 0); u < r->m_nPlaces; u++) {   // SIM-106: the fixed reader above
            if (!s->writing) {
                SimSerIntI(s, &i);
                ((amun_Torpedo **)r->m_pStorage)[u] = SimTorpedoOf(i);
            } else {
                amun_Torpedo *t = ((amun_Torpedo **)r->m_pStorage)[u];
                int type = t ? t->m_nType : -1;
                SimSerIntI(s, &type);
            }
            SimSerIntI(s, &((int *)r->m_pProgressBlock)[u]);
        }
    }
    SimSerIntI(s, &w->m_anTdcInBits[0]);
    SimSerIntI(s, &w->m_anTdcInBits[1]);
    SimSerIntI(s, &w->m_anTdcInBits[2]);
    SimSerIntI(s, &w->m_anTdcInBits[3]);
    SimSerIntI(s, &w->m_fTorpSpeed);
    SimSerIntI(s, &w->m_fDepth);
    for (int a = 0; a < 3; a++)     // pairs of floats, as 1.4b: a stream error
        SimSerFloats(s, (float *)&w->m_anTdcOutBits[a * 2], 2);     // ends the pair
    SimSerIntI(s, &w->m_nPending);
}
