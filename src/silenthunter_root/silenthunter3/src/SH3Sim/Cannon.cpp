// Cannon.cpp - wpn_Cannon, the deck and AA guns (our file name; the runtime class name
// "wpn_Cannon" and the property names are attested).  TU 8 of the map in re/archive/docs/sh3sim.md:
// 0x1000c0b0-0x1000e95f.  It opens with the turret's and the cannon's net classes and
// obj_Turret's IsKindOf (Turret.h), the first object that uses them.  Member names are ours.
//
// Image: SH3Sim.act.  In game terms: every gun (the U-boat's deck gun and flak, the ships' guns,
// coastal batteries' guns).  The gun is a turret (obj_Turret) plus:
// - ballistics: from "shell_speed" and the "Range" group (range reached at an elevation angle) Init
//   solves for the shell's linear air-drag coefficient (bisection), which every shell fired gets;
//   without a "Range" the shell flies in vacuum and the maximum range is v^2/g.  ElevationFor gives the
//   elevation for a target at a distance and height, RangeAt the range at an elevation;
// - aiming: in the automatic mode (m_nMode == 1) Update aims at the target point with lead (the
//   target's velocity times the shell's flight time, minus the own unit's velocity);
// - firing: salvos ordered by the AI (Fire: ammo type, rounds, first delay, interval), fired only
//   when the gun bears inside its fire sectors and within "trav_tolerance"/"elev_tolerance" of
//   the ordered angles; clips of "clip_size" rounds with "reload_time" between clips (the reload
//   runs slower with *m_pCrewFactor < 1, by its use the crew efficiency); four ammunition kinds AP, HE, AA,
//   star shells, each a shell prototype and a count;
// - effects: muzzle flash, barrel recoil, tracer at most every 0.5 s, the reload animation;
// - network: the master reports each shot (message 0x973) and the clients fire the same rounds.
// The gun refuses orders while it is under water, damaged (*m_pBoundDamage >= 0.6) or without crew
// efficiency; the vf* return codes say why (1 inactive, 2 manual mode, 4 no crew, 5 bad ammo
// type, 6 no rounds, 7 damaged).
#include "Turret.h"
#include "SimSer.h"
#include "Amun.h"
#if defined(SH3MOD_DLL)
#include "SimModHooks.h"   // SIMMOD_RELOAD (the mod API, 5D D2; the VC7.1 build keeps its one include below)
#else
#define SIMMOD_RELOAD(dst, stage, weapon, owner, index, crew)
#endif
#include <math.h>

// Whether the controller is the master of a networked object (called by
// DCRack and Hedgehog).   // our name
// FUNCTION: SH3SIM 0x1000c0b0
bool SimNetMaster(CSimController *c)
{
    return c->m_bMaster && c->m_pNet;
}
#define SIMCANNONNET_CLASSID    0x2DD7CB02

// The net side of a cannon (0x174 bytes, vftable 0x100352a0): adds the fire message.  Ctor
// 0x1000c1f0.
class CSimCannonNet : public CSimTurretNet
{
public:
    sCannonFireMsg m_Fire;                  // +0xCC

    CSimCannonNet(CSimController *ctl) : CSimTurretNet(ctl), m_Fire(false) { SimNetSetup(&m_Fire, 0, 0, this); }
    virtual unsigned int GetClassID() { return SIMCANNONNET_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SIMCANNONNET_CLASSID || CSimTurretNet::IsKindOf(id); }
    virtual int OnNetMessage(CSimMsg *msg);                                 // 0x10029f00
    virtual int SendNetMessage(int msg, uintptr_t p1, uintptr_t p2);  // 0x10029e40
    virtual void Refresh();                                                 // 0x10029e00
    virtual void SerializeState(CMsgStream *s);                             // 0x10029fe0
};

#include "../Sim/Cannon.h"   // SCannonAmmo, wpn_Cannon (moved there, cleanup C5)

class wpn_CannonClass : public obj_TurretClass
{
public:
    wpn_CannonClass();    // 0x1000c440
    virtual unsigned int GetClassID() { return CANNON_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, uintptr_t id0, uintptr_t)
    {
        return new wpn_Cannon(list, (sObject *)id0);
    }
};

static wpn_CannonClass s_CannonClass;

// FUNCTION: SH3SIM 0x1000c0d0 ??0CSimTurretNet@@QAE@PAVCSimController@@@Z
// FUNCTION: SH3SIM 0x1000c150 CSimTurretNet::GetClassID
// FUNCTION: SH3SIM 0x1000c160 CSimTurretNet::IsKindOf
// FUNCTION: SH3SIM 0x1000c190 ??_GCSimTurretNet@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x1000c1f0 ??0CSimCannonNet@@QAE@PAVCSimController@@@Z
// FUNCTION: SH3SIM 0x1000c270 CSimCannonNet::GetClassID
// FUNCTION: SH3SIM 0x1000c280 CSimCannonNet::IsKindOf
// FUNCTION: SH3SIM 0x1000c2c0 ??_GCSimCannonNet@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x1000c330 obj_Turret::IsKindOf
// FUNCTION: SH3SIM 0x1000c370 wpn_Cannon::SetFuze
// FUNCTION: SH3SIM 0x1000c380 wpn_Cannon::IsKindOf
// FUNCTION: SH3SIM 0x1000c3d0 wpn_Cannon::Clone
// FUNCTION: SH3SIM 0x1000c400 wpn_Cannon::GetClassID
// FUNCTION: SH3SIM 0x1000c410 wpn_CannonClass::CreateInstance
// FUNCTION: SH3SIM 0x1000cc90 ??0wpn_Cannon@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z
// FUNCTION: SH3SIM 0x1000ce20 ??_Gwpn_Cannon@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x1000e840 ??_ECSimCannonNet@@WEA@AEPAXI@Z
// FUNCTION: SH3SIM 0x1000e850 ??_ECSimCannonNet@@WEE@AEPAXI@Z
// FUNCTION: SH3SIM 0x1000e860 ??_ECSimCannonNet@@WHM@AEPAXI@Z
// FUNCTION: SH3SIM 0x1000e870 ??_ECSimTurretNet@@WEA@AEPAXI@Z
// FUNCTION: SH3SIM 0x1000e880 ??_ECSimTurretNet@@WEE@AEPAXI@Z
// FUNCTION: SH3SIM 0x1000e890 ??_ECSimTurretNet@@WHM@AEPAXI@Z

// FUNCTION: SH3SIM 0x1000c440
wpn_CannonClass::wpn_CannonClass()
{
    ExportClass("wpn_Cannon", "wpn_Cannon Render Controller.", (RuntimeCategory)1001,
        new CCopyProp("type", "enum{Cannon, AAGun}", "Cannon's type.", (void *)offsetof(wpn_Cannon, m_nGunType), 4,
        new CCopyProp("shell_speed", "float", "Shell's speed [m/s].", (void *)offsetof(wpn_Cannon, m_fShellSpeed), 4,
        new CCopyProp("recoil_time", "float", "Recoil time [s].", (void *)offsetof(wpn_Cannon, m_fRecoilTime), 4,
        new CCopyProp("recoil_dist", "float", "Recoil distance [m].", (void *)offsetof(wpn_Cannon, m_fRecoilDist), 4,
        new CCopyProp("clip_size", "int", "The clip size.", (void *)offsetof(wpn_Cannon, m_nClipSize), 4,
        new CCopyProp("reload_time", "float", "Time to reload a clip [s].", (void *)offsetof(wpn_Cannon, m_fReloadTime), 4,
        new CAllocStrProp("anm_reload", "Reload animation", (char **)offsetof(wpn_Cannon, m_pReloadAnim),
        new CGroupProp("Range", "Cannon's range at an elevation angle", 0,
            new CCopyProp("range", "float", "[m].", (void *)offsetof(wpn_Cannon, m_fMaxRange), 4,
            new CCopyProp("angle", "float", "[deg].", (void *)offsetof(wpn_Cannon, m_fDrag), 4,0)),
        new CGroupProp("ammo_storage", "The cannon's ammo storage.", 0,
            new CGroupProp("AP", "Armor penetration shells", (void *)offsetof(wpn_Cannon, m_AmmoStore[0]),
                new CInstanceProp("shell", "object->amun_Shell", "The shell's type.", (void *)offsetof(SCannonAmmoStore, m_pShell),
                    (sRuntimeInstance **)sObject::globallist, 0, 0,
                new CCopyProp("amount", "int", "The shells amount of this type", (void *)offsetof(SCannonAmmoStore, m_nRounds), 4,0)),
            new CGroupProp("HE", "High explosive shells", (void *)offsetof(wpn_Cannon, m_AmmoStore[1]),
                new CInstanceProp("shell", "object->amun_Shell", "The shell's type.", (void *)offsetof(SCannonAmmoStore, m_pShell),
                    (sRuntimeInstance **)sObject::globallist, 0, 0,
                new CCopyProp("amount", "int", "The shells amount of this type", (void *)offsetof(SCannonAmmoStore, m_nRounds), 4,0)),
            new CGroupProp("AA", "AA shells", (void *)offsetof(wpn_Cannon, m_AmmoStore[2]),
                new CInstanceProp("shell", "object->amun_Shell", "The shell's type.", (void *)offsetof(SCannonAmmoStore, m_pShell),
                    (sRuntimeInstance **)sObject::globallist, 0, 0,
                new CCopyProp("amount", "int", "The shells amount of this type", (void *)offsetof(SCannonAmmoStore, m_nRounds), 4,0)),
            new CGroupProp("SS", "Star shells", (void *)offsetof(wpn_Cannon, m_AmmoStore[3]),
                new CInstanceProp("shell", "object->amun_Shell", "The shell's type.", (void *)offsetof(SCannonAmmoStore, m_pShell),
                    (sRuntimeInstance **)sObject::globallist, 0, 0,
                new CCopyProp("amount", "int", "The shells amount of this type", (void *)offsetof(SCannonAmmoStore, m_nRounds), 4,0)),0)))),
        new CGroupProp("Fire", "Fire settings.", 0,
            new CInstanceProp("effect", "object", "The cannon's fire effect.", (void *)offsetof(wpn_Cannon, m_nMuzzleFlash),
                (sRuntimeInstance **)sObject::globallist, 0, 0,
            new CCopyProp("trav_tolerance", "float", "Traverse angle tolerance on fire [deg].", (void *)offsetof(wpn_Cannon, m_fTravTol), 4,
            new CCopyProp("elev_tolerance", "float", "Elevation angle tolerance on fire [deg].", (void *)offsetof(wpn_Cannon, m_fElevTol), 4,
            new CAllocStrProp("barrel", "Visual barrel object.", (char **)offsetof(wpn_Cannon, m_pGunBarrel),
            new CListProp("Muzzles", "The cannon's muzzles.", (void *)offsetof(wpn_Cannon, m_pAmmo), (void *)offsetof(wpn_Cannon, m_nAmmo), sizeof(SCannonAmmo),
                new CGroupProp("", "", 0,
                    new CCopyProp("position", "struct {float x; float y; float z;}", "The muzzle's position", (void *)offsetof(SCannonAmmo, m_vPos), 12,0),0),0))))),0)))))))))));
}
ENG_ASSERT_OFFSET(wpn_Cannon, m_fMaxRange, 0x1c8);
ENG_ASSERT_OFFSET(wpn_Cannon, m_fDrag, 0x1c0);
ENG_ASSERT_OFFSET(wpn_Cannon, m_AmmoStore, 0x138);
ENG_ASSERT_SIZE(SCannonAmmoStore, 0x8);
ENG_ASSERT_OFFSET(SCannonAmmoStore, m_pShell, 0x0);
ENG_ASSERT_OFFSET(SCannonAmmoStore, m_nRounds, 0x4);
ENG_ASSERT_SIZE(SCannonAmmo, 0xc);
ENG_ASSERT_OFFSET(SCannonAmmo, m_vPos, 0x0);
ENG_ASSERT_OFFSET(wpn_Cannon, m_nMuzzleFlash, 0x194);
ENG_ASSERT_OFFSET(wpn_Cannon, m_fTravTol, 0x1b0);
ENG_ASSERT_OFFSET(wpn_Cannon, m_fElevTol, 0x1b4);
ENG_ASSERT_OFFSET(wpn_Cannon, m_pGunBarrel, 0x158);
ENG_ASSERT_OFFSET(wpn_Cannon, m_pAmmo, 0x190);
ENG_ASSERT_OFFSET(wpn_Cannon, m_nAmmo, 0x18c);
ENG_ASSERT_OFFSET(wpn_Cannon, m_nGunType, 0x134);
ENG_ASSERT_OFFSET(wpn_Cannon, m_fShellSpeed, 0x1bc);
ENG_ASSERT_OFFSET(wpn_Cannon, m_fRecoilTime, 0x168);
ENG_ASSERT_OFFSET(wpn_Cannon, m_fRecoilDist, 0x170);
ENG_ASSERT_OFFSET(wpn_Cannon, m_nClipSize, 0x178);
ENG_ASSERT_OFFSET(wpn_Cannon, m_fReloadTime, 0x180);
ENG_ASSERT_OFFSET(wpn_Cannon, m_pReloadAnim, 0x188);
#include "../Stability/Stability.h"   // (after the class ctor: an include before it changes that ctor's stack slots)
STAB_SWITCH(FixNetMultiBarrelShots, 1)
// FUNCTION: SH3SIM 0x1000ce40
wpn_Cannon::wpn_Cannon(wpn_Cannon &other) : obj_Turret(other)
{
    m_pArmament = 0;
    m_List.m_nMember = (intptr_t)this;
    m_nGunType = other.m_nGunType;
    memcpy(m_AmmoStore, other.m_AmmoStore, sizeof(m_AmmoStore));
    m_pGunBarrel = other.m_pGunBarrel;
    m_fRecoilTime = other.m_fRecoilTime;
    m_nRecoilBits = 0;
    m_fRecoilDist = other.m_fRecoilDist;
    m_nRecoilOfs = 0;
    m_nClipLeft = 0;
    m_nClipSize = other.m_nClipSize;
    m_fReloadTime = other.m_fReloadTime;
    m_fReloadLeft = 0;
    m_pReloadAnim = other.m_pReloadAnim;
    m_nAmmo = other.m_nAmmo;
    unsigned int size = m_nAmmo * 12;
    if (other.m_pAmmo && size) {
        m_pAmmo = (SCannonAmmo *)EngAlloc(size, 0, 0);
        memcpy(m_pAmmo, other.m_pAmmo, size);
    } else
        m_pAmmo = 0;
    m_nMuzzleFlash = other.m_nMuzzleFlash;
    m_unused_198 = other.m_unused_198;
    m_nNextMuzzle = 0;
    m_nRoundsOrdered = 0;
    m_nAmmoType = 0;
    m_nShotWait = 0;
    m_nShotInterval = 0;
    m_bDropOutOfSector = other.m_bDropOutOfSector;
    m_fTravTol = other.m_fTravTol;
    m_fElevTol = other.m_fElevTol;
    m_fShellSpeed = other.m_fShellSpeed;
    m_nFuzeBits = 0;
    m_fDrag = other.m_fDrag;
    m_nTracerWait = 0;
    m_fMaxRange = other.m_fMaxRange;
    m_vTarget[0] = other.m_vTarget[0];
    m_vTarget[1] = other.m_vTarget[1];
    m_vTarget[2] = other.m_vTarget[2];
    m_vTargetVel[0] = other.m_vTargetVel[0];
    m_vTargetVel[1] = other.m_vTargetVel[1];
    m_vTargetVel[2] = other.m_vTargetVel[2];
    m_vAimOffset[0] = other.m_vAimOffset[0];
    m_vAimOffset[1] = other.m_vAimOffset[1];
    m_vAimOffset[2] = other.m_vAimOffset[2];
    m_nMode = other.m_nMode;
}

// FUNCTION: SH3SIM 0x1000d060
wpn_Cannon::~wpn_Cannon()
{
    DeleteBindings();
    if (m_pRoot == this) {
        if (m_pGunBarrel)
            EngFree(m_pGunBarrel);
        if (m_pReloadAnim)
            EngFree(m_pReloadAnim);
    }
    if (m_pAmmo)
        EngFree(m_pAmmo);
}

// FUNCTION: SH3SIM 0x1000d0c0
sRuntimeClass *wpn_Cannon::GetRuntimeClass()
{
    return &s_CannonClass;
}

// FUNCTION: SH3SIM 0x1000d0d0
void wpn_Cannon::CreateNet()
{
    new CSimCannonNet(this);
}

#include "AICmdr.h"      // SSimArmament (m_pArmament)
#include "SimInline.h"   // SimFindNamed, SimFindCtlHere, SubFind, SimDupBlock, SimSerFloats, SimAngDist, SimSub3, SimMad3, SimFastSqrt, SimRandExp

// Binds the gun to its owner, the reload animation and the barrel; converts the settings; solves
// the drag coefficient k from the "Range" group: the bisection finds the k for which the drag
// trajectory with launch speed shell_speed at elevation "angle" comes down at "range" (within half
// a unit); with no range given, the vacuum range v^2/g is stored instead.  AA guns start with AA
// rounds if they have any; the first clip is loaded.
// FUNCTION: SH3SIM 0x1000d100
int wpn_Cannon::Init()
{
    m_pArmament = (SSimArmament *)FindController(0, 0x2DD74AF8, SIMMSG_IID_178);
    if (!m_pArmament)
        return 1;
    // the reload animation: its controller on the named object
    sRuntimeInstance *anm = (sRuntimeInstance *)SimFindNamed((sObject *)target, m_pReloadAnim);
    if (anm) {
        sObject *o = (sObject *)anm;
        anm = SimFindCtl(o, 0xA42D1514, false);
        if (!anm)
            anm = SimFindCtl(o, 0xEF37EFE4, false);
        if (anm) {
            anm = (sRuntimeInstance *)anm->Message(0x8EDF18B4, 0, 0);
            if (!anm)
                return 2;
        }
    }
    m_pReloadAnim = (char *)anm;
    if (obj_Turret::Init())
        return 1;
    m_pGunBarrel = (char *)SimFindNamed((sObject *)m_pTrain, m_pGunBarrel);
    if (!m_pGunBarrel) {
        m_pGunBarrel = m_pBarrel;
        if (!m_pGunBarrel)
            return 1;
    }
    m_vBarrelRest[0] = ((sObject *)m_pGunBarrel)->local.t[0];
    m_vBarrelRest[1] = ((sObject *)m_pGunBarrel)->local.t[1];
    m_vBarrelRest[2] = ((sObject *)m_pGunBarrel)->local.t[2];
    if (!m_nAmmo)
        return 1;
    sGeometry *geom = ((sObject *)m_pGunBarrel)->geometry;
    float y0 = geom ? geom->bboxMax[2] : 0;     // (the barrel's front end)
    for (int i = 0; i < m_nAmmo; i++) {
        float *m = m_pAmmo[i].m_vPos;
        m[0] *= 0.1f;
        m[1] *= 0.1f;
        m[2] = m[2] * 0.1f + y0;
    }
    if (!m_AmmoStore[0].m_pShell)
        m_AmmoStore[0].m_nRounds = 0;
    if (!m_AmmoStore[1].m_pShell)
        m_AmmoStore[1].m_nRounds = 0;
    if (!m_AmmoStore[2].m_pShell)
        m_AmmoStore[2].m_nRounds = 0;
    if (!m_AmmoStore[3].m_pShell)
        m_AmmoStore[3].m_nRounds = 0;
    m_List.Link((sAutoList **)&m_pArmament->m_pWeapons);
    m_fRecoilDist *= 0.1f;
    m_fTravTol *= 0.017453292f;
    m_fElevTol *= 0.017453292f;
    float range = m_fMaxRange * 0.1f;
    m_fMaxRange = range;
    float v = m_fShellSpeed * 0.1f;
    m_fShellSpeed = v;
    float a = m_fDrag * 0.017453292f;
    a = a < 0 ? 0 : (a > 85.0f ? 85.0f : a);
    STAB_DO(if (a >= 1.5707963f) a = 1.4835299f)    // SIM-114: a radian clamp; only >= 90 deg (unusable) changes
    m_fDrag = a;
    if (range == 0) {
        m_fDrag = 0;
        m_fMaxRange = v * v * 1.0193679f;
    } else {
        float u = (float)(range / ((x87float)(float)cos(a) * v));
        float lo = 0;
        float vs = (float)sin(a) * v;
        float hi, h = 1.0f / u;
        if (h < 1.0f) hi = h; else hi = 1.0f;
        while (hi - lo > 0.0001f) {
            float k = (hi + lo) * 0.5f;
            m_fDrag = k;
            float f = (float)log(1.0f - k * u) / (k * k) * 0.98100007f + (0.98100007f / k + vs) * u;
            if (fabs(f) < 0.5f)
                break;
            if (f > 0)
                lo = k;
            else
                hi = k;
        }
    }
    m_nAmmoType = m_nGunType == 1 && m_AmmoStore[2].m_nRounds ? 2 : 0;
    int amount = m_AmmoStore[m_nAmmoType].m_nRounds;
    m_nClipLeft = amount < m_nClipSize ? amount : m_nClipSize;
    return 0;
}

// Sets the target point a (world, metres) and its velocity b (0 = clear) for the automatic aim.
// FUNCTION: SH3SIM 0x1000d4f0
int wpn_Cannon::SetTargetPoint(float *a, float *b)
{
    if (m_nMode & 2)
        return 2;
    if (*m_pCrewFactor == 0)
        return 4;
    if (*m_pBoundDamage >= 0.6f)
        return 7;
    if (a) {
        m_vTarget[0] = a[0];
        m_vTarget[1] = a[1];
        m_vTarget[2] = a[2];
    } else
        m_vTarget[0] = m_vTarget[1] = m_vTarget[2] = 0;
    if (b) {
        m_vTargetVel[0] = b[0];
        m_vTargetVel[1] = b[1];
        m_vTargetVel[2] = b[2];
    } else
        m_vTargetVel[0] = m_vTargetVel[1] = m_vTargetVel[2] = 0;
    return 0;
}

// Sets an offset added to the target point (metres; its callers are not identified).
// FUNCTION: SH3SIM 0x1000d5c0
void wpn_Cannon::SetAimOffset(float *v)
{
    if (v) {
        m_vAimOffset[0] = v[0];
        m_vAimOffset[1] = v[1];
        m_vAimOffset[2] = v[2];
    } else
        m_vAimOffset[0] = m_vAimOffset[1] = m_vAimOffset[2] = 0;
}

// OrderYaw / OrderPitch: order a traverse / elevation angle directly (radians).
// FUNCTION: SH3SIM 0x1000d600
int wpn_Cannon::OrderYaw(float d)
{
    if (!(m_nMode & 1))
        return 1;
    if (*m_pCrewFactor == 0)
        return 4;
    if (*m_pBoundDamage >= 0.6f)
        return 7;
    TurnYaw(d);
    return 0;
}

// FUNCTION: SH3SIM 0x1000d660
int wpn_Cannon::OrderPitch(float d)
{
    if (!(m_nMode & 1))
        return 1;
    if (*m_pCrewFactor == 0)
        return 4;
    if (*m_pBoundDamage >= 0.6f)
        return 7;
    TurnPitch(d);
    return 0;
}

#include "SimClampXform.h"   // SimClamp1
#include "../Sim/Shell.h"   // amun_Shell (Fire's shell)

// The elevation (radians) to hit a point `dist` metres away horizontally and `height` metres up.
// Vacuum: the low solution of the parabola.  With drag: bisection on sin(elevation) over the drag
// trajectory height at that distance (y(x) with the logarithmic term of linear drag), to 0.01 deg.
// Out of range: the maximum elevation.
// FUNCTION: SH3SIM 0x1000d6c0
float wpn_Cannon::ElevationFor(float dist, float height)
{
    dist *= 0.1f;
    height *= 0.1f;
    if (m_fDrag == 0) {
        float inv = 1.0f / dist;
        float a = m_fShellSpeed * m_fShellSpeed * inv * 1.0193679f;
        float disc = a * a - a * inv * height * 2.0f - 1.0f;
        if (disc < 0)
            return m_fElevMax;
        return (float)atan(a - (float)sqrt(disc));
    }
    float r = dist / m_fShellSpeed;
    float rc = r * m_fDrag;
    if (rc >= 1.0f)
        return m_fElevMax;
    float ic = 1.0f / m_fDrag;
    float g = ic * 0.98100007f;
    float x = SimFastSqrt(1.0f - rc * rc);
    float hi = SimClamp1(x);
    float lo = SimClamp1(-x);
    float s = fastsin(m_Pitch.m_fOrdered);
    float t = s < lo ? lo : (s > hi ? hi : s);
    if (hi - lo > 0.00017453291f) {
        float tol = dist * 0.00017453291f;
        do {
            float w = 1.0f - t * t;
            float y;
            *(int *)&y = 0x5F3485BD - (*(int *)&w >> 1);
            float q = (1.5f - y * y * w * 0.5f) * y * r;
            float m = 1.0f - q * m_fDrag;
            if (!(m > 1.1754944e-38f))
                m = 1.1754944e-38f;
            float f = (float)((x87float)(float)log(m) * g * ic) + (t * m_fShellSpeed + g) * q - height;
            if (fabs(f) < tol)
                break;
            if (f < 0)
                lo = t;
            else
                hi = t;
            t = (lo + hi) * 0.5f;
        } while (hi - lo > 0.00017453291f);
    }
    return (float)asin(t);
}

// The range (metres) at which a shell fired at elevation `elev` comes back to its launch height
// (vacuum: v^2 sin 2a / g; with drag: bisection to 5 m).
// FUNCTION: SH3SIM 0x1000d9b0
float wpn_Cannon::RangeAt(float elev)
{
    float s = fastsin(elev);
    float c = fastcos(elev);
    if (m_fDrag == 0)
        return m_fShellSpeed * m_fShellSpeed * c * s * 20.38736f;
    if (c <= 1e-5f)
        return 0;
    float lo = 0;
    float k = 1.0f / m_fDrag;
    float g = k * 9.81f;
    float vy = s * m_fShellSpeed * 10.0f;
    float hi = k * c * m_fShellSpeed * 10.0f;
    float ih = 1.0f / hi;
    float t = hi * 0.5f;
    float f = ((float)log(1.0f - ih * t) * g + (vy + g) * t * ih) * k;
    int steps = 0;      // SIM-114: no endless bisection (at most 1000 steps; an int of its own, docs/stability/FLOAT_RESTORE.md)
    while (!(fabs(f) < 5.0f)) {
        STAB_DO(if (++steps > 1000) break)
        if (f > 0)
            lo = t;
        else
            hi = t;
        t = (hi + lo) * 0.5f;
        f = ((float)log(1.0f - ih * t) * g + (vy + g) * t * ih) * k;
    }
    return t;
}

// Changes the mode flags.  Entering the manual mode freezes the current angles as the order and
// cancels the salvo; leaving the active mode returns the gun to its rest angles and restarts a
// running reload.
// FUNCTION: SH3SIM 0x1000db40
int wpn_Cannon::SetMode(int flags)
{
    if (m_nMode == flags)
        return 0;
    m_nMode = flags;
    if (flags & 2) {
        TurnYaw(m_Yaw.m_fAngle);
        m_Yaw.m_fAngle = m_Yaw.m_fTarget;
        TurnPitch(m_Pitch.m_fAngle);
        m_Pitch.m_fAngle = m_Pitch.m_fTarget;
        m_nRoundsOrdered = 0;
        m_nFuzeBits = 0;
        m_nShotWait = 0;
    }
    if (!(m_nMode & 1)) {
        TurnYaw(m_Yaw.m_fStart);
        TurnPitch(m_Pitch.m_fStart);
        m_nNextMuzzle = 0;
        m_nRoundsOrdered = 0;
        m_nFuzeBits = 0;
        m_nShotWait = 0;
        if (m_fReloadLeft != 0) {
            m_fReloadLeft = m_fReloadTime;
            SIMMOD_RELOAD(m_fReloadLeft, SH3RS_GUN, SH3WK_GUN, (CSimController *)m_Link.m_pTarget, m_nAmmoType,
                          *m_pCrewFactor)   // (the mod API, 5D D2)
        }
    }
    return 0;
}

// Selects the ammunition type (0 AP, 1 HE, 2 AA, 3 star shell); a change empties the clip and
// starts a reload.
// FUNCTION: SH3SIM 0x1000dc10
int wpn_Cannon::SelectAmmo(int type)
{
    if (!(m_nMode & 1))
        return 1;
    if (*m_pCrewFactor == 0)
        return 4;
    if (*m_pBoundDamage >= 0.6f)
        return 7;
    if (type < 0 || type >= 4)
        return 5;
    if (m_nAmmoType != type) {
        m_nAmmoType = type;
        m_fReloadLeft = m_fReloadTime;
        SIMMOD_RELOAD(m_fReloadLeft, SH3RS_GUN, SH3WK_GUN, (CSimController *)m_Link.m_pTarget, type, *m_pCrewFactor)
        m_nClipLeft = 0;
        m_nNextMuzzle = 0;
    }
    return 0;
}

// Orders a salvo: ammo type (-1 = the current one), n rounds (at most those left), the delay
// before the first shot and the interval between shots.
#include "SimModHooks.h"   // the mod API's weapon events (WP4; nothing without the API)
// FUNCTION: SH3SIM 0x1000dca0
int wpn_Cannon::Fire(int type, int n, float delay, float interval)
{
    if (type == -1)
        type = m_nAmmoType;
    int r = SelectAmmo(type);
    if (r)
        return r;
    int amount = m_AmmoStore[m_nAmmoType].m_nRounds;
    m_nRoundsOrdered = n < 0 ? 0 : (n > amount ? amount : n);
    if (SH3MOD_DLL_LISTENING(SH3EV_WEAPON_FIRED))
        SimModWeaponFired(SH3WK_GUN, (CSimUnitBase *)m_Link.m_pTarget, m_nRoundsOrdered, amount);
    if (!m_nRoundsOrdered)
        return 6;
    *(float *)&m_nShotInterval = interval;
    *(float *)&m_nShotWait = delay;
    return 0;
}

#include "SimUnit.h"            // CSimUnitBase: the unit carrying the cannon (was the CSimCannonUnit view)
#include "../anim/ExtAnim.h"   // IExtAnim: the reload animation and the barrel parts (were the CSimAnimView /
                               // CSimTurretPart views)

float SimAngDist2(float a, float b);    // 0x1000e8f0 (our name)

// The float members kept in int fields (their types are unknown).
#define CAN_F(m) (*(float *)&(m))

// Per frame: the automatic aim with lead (see the file header), the turret motion, the barrel
// recoil animation, the clip reload, and the salvo: when the interval has run out and the gun
// bears, one round per muzzle (cannon with AP/HE: all muzzles together; AA guns and AA/star
// shells: one muzzle per shot, in turn) leaves along the barrel at shell_speed +-20 m/s plus the
// muzzle's own velocity.
// FUNCTION: SH3SIM 0x1000df30
void wpn_Cannon::Update(float dt)
{
    if (CAN_F(m_nTracerWait) != 0) {
        CAN_F(m_nTracerWait) -= dt;
        if (CAN_F(m_nTracerWait) < 0)
            CAN_F(m_nTracerWait) = 0;
    }
    if (((sObject *)m_pTrain)->world.t[1] < 0)
        return;
    if (!(m_nMode & 1) && CAN_F(m_nRecoilBits) == 0 && m_Yaw.m_fTarget == m_Yaw.m_fAngle && m_Pitch.m_fTarget == m_Pitch.m_fAngle)
        return;
    CSimUnitBase *u = (CSimUnitBase *)m_Link.m_pTarget;
    sObject *uo = (sObject *)u->target;
    if (m_nMode == 1 && *m_pCrewFactor != 0 && !(*m_pBoundDamage >= 0.6f) && (m_vTarget[0] != 0 || m_vTarget[1] != 0 || m_vTarget[2] != 0)) {
        float d[3];
        d[0] = m_vTarget[0] + m_vAimOffset[0];
        d[1] = m_vTarget[1] + m_vAimOffset[1];
        d[2] = m_vTarget[2] + m_vAimOffset[2];
        float *base = ((sObject *)m_pTrain)->world.t;
        d[0] -= base[0] * 10.0f;
        d[1] -= base[1] * 10.0f;
        d[2] -= base[2] * 10.0f;
        float t = SimFastSqrt(d[1] * d[1] + (d[0] * d[0] + d[2] * d[2])) / (m_fShellSpeed * 10.0f);
        d[0] += t * m_vTargetVel[0];
        d[1] += t * m_vTargetVel[1];
        d[2] += t * m_vTargetVel[2];
        t = -t;
        d[0] += t * u->m_vV[0];
        d[1] += t * u->m_vV[1];
        d[2] += t * u->m_vV[2];
        float h = d[1];
        d[1] = 0;
        float len = Normalize(d, d);
        if (len >= 1.0f) {
            float e = ElevationFor(len, h);
            d[1] = fastsin(e);
            float c = fastcos(e);
            d[0] *= c;
            d[2] *= c;
            VectorInverseRotate(d, *(float (*)[3][3])&uo->local, d);
            TurnYaw((float)atan2(d[0], d[2]));
            TurnPitch(SimAsin(d[1]));
        }
        m_vTarget[0] += dt * m_vTargetVel[0];
        m_vTarget[1] += dt * m_vTargetVel[1];
        m_vTarget[2] += dt * m_vTargetVel[2];
    }
    obj_Turret::Update(dt);
    if (CAN_F(m_nRecoilBits) != 0) {
        CAN_F(m_nRecoilBits) -= dt;
        if (CAN_F(m_nRecoilBits) <= 0) {
            CAN_F(m_nRecoilBits) = 0;
            CAN_F(m_nShotWait) -= m_fRecoilTime;
            if (CAN_F(m_nShotWait) <= 0)
                CAN_F(m_nShotWait) = 0;
        }
        float r = CAN_F(m_nRecoilBits) / m_fRecoilTime;
        CAN_F(m_nRecoilOfs) = -(r * m_fRecoilDist);
        sObject *b = (sObject *)m_pGunBarrel;
        b->local.t[0] = b->local.m[0][2] * CAN_F(m_nRecoilOfs) + m_vBarrelRest[0];
        b = (sObject *)m_pGunBarrel;
        b->local.t[1] = b->local.m[1][2] * CAN_F(m_nRecoilOfs) + m_vBarrelRest[1];
        b = (sObject *)m_pGunBarrel;
        b->local.t[2] = b->local.m[2][2] * CAN_F(m_nRecoilOfs) + m_vBarrelRest[2];
        ((sObject *)m_pGunBarrel)->local.flag = true;
        if (m_pObj10C[0])
            ((IExtAnim *)m_pObj10C[0])->SetValue(m_Pitch.m_fAngle * 57.295784f + r * 0.5f, -1);
        if (m_pObj10C[1])
            ((IExtAnim *)m_pObj10C[1])->SetValue(m_Pitch.m_fAngle * 57.295784f + r * 2.5f, -1);
        return;
    }
    if (m_fReloadLeft != 0) {
        if (m_nRoundsOrdered && (m_nMode & 2))
            m_nRoundsOrdered = 0;
        if (*m_pBoundDamage >= 0.6f)     // (NaN damage carries on, as in 1.4b)
            return;
        m_fReloadLeft -= dt * *m_pCrewFactor;
        if (!(m_fReloadLeft <= 0))
            return;
        m_fReloadLeft = 0;
        if (m_pReloadAnim)
            ((IExtAnim *)m_pReloadAnim)->Play(2, 1.0f);
        CAN_F(m_nShotWait) -= m_fReloadTime;
    } else {
        if (!m_nClipLeft) {
            int amount = m_AmmoStore[m_nAmmoType].m_nRounds;
            m_nClipLeft = amount < m_nClipSize ? amount : m_nClipSize;
            if (!m_nClipLeft)
                return;
        }
        if (CAN_F(m_nShotWait) == 0) {
            if (!m_nRoundsOrdered)
                return;
            bool ok = (m_nMode & 2) ? CanBear(m_Yaw.m_fTarget, m_Pitch.m_fTarget) : CanBear(m_Yaw.m_fOrdered, m_Pitch.m_fOrdered);
            if (!ok) {
                if (m_bDropOutOfSector)
                    m_nRoundsOrdered = 0;
                return;
            }
            if (!(m_nMode & 2)) {
                if (!(SimAngDist2(m_Yaw.m_fOrdered, m_Yaw.m_fAngle) < m_fTravTol))
                    return;
                if (!(fabs(m_Pitch.m_fOrdered - m_Pitch.m_fAngle) < m_fElevTol))
                    return;
            }
            float p[3];
            float *bp = ((sObject *)m_pGunBarrel)->world.t;
            p[0] = bp[0] * 10.0f;
            p[1] = bp[1] * 10.0f;
            p[2] = bp[2] * 10.0f;
            VectorInverseTransform(p, u->m_Frame.T(), p);
            u->GetPointVelocity(p, p);
            p[0] *= 0.1f;
            p[1] *= 0.1f;
            p[2] *= 0.1f;
            bool first = true;
            if (CAN_F(m_nTracerWait) != 0)
                first = false;
            int type = m_nAmmoType;
            int n = (m_nGunType == 1 || type == 2 || type == 3) ? m_nNextMuzzle + 1 : m_nAmmo;
            for (; m_nNextMuzzle < n; m_nNextMuzzle++) {
                if (!m_nClipLeft)
                    break;
                float *ax = ((sObject *)m_pGunBarrel)->world.m[0];   // (the rows; [2], [5], [8]: the z column)
                float v[3];
                v[0] = ax[2];
                v[1] = ax[5];
                v[2] = ax[8];
                float sp = SimRandom(-2.0f, 2.0f) + m_fShellSpeed;
                v[0] = v[0] * sp + p[0];
                v[1] = v[1] * sp + p[1];
                v[2] = v[2] * sp + p[2];
                Shoot(m_nNextMuzzle, m_nAmmoType, v, CAN_F(m_nFuzeBits), first);
                m_AmmoStore[type].m_nRounds--;
                if (!--m_nClipLeft) {
                    m_fReloadLeft = m_fReloadTime;
                    SIMMOD_RELOAD(m_fReloadLeft, SH3RS_GUN, SH3WK_GUN, (CSimController *)m_Link.m_pTarget, m_nAmmoType,
                                  *m_pCrewFactor)
                }
            }
            m_nNextMuzzle %= m_nAmmo;
            if (--m_nRoundsOrdered)
                CAN_F(m_nShotWait) = CAN_F(m_nShotInterval);
            return;
        }
        CAN_F(m_nShotWait) -= dt;
    }
    if (CAN_F(m_nShotWait) <= 0)
        CAN_F(m_nShotWait) = 0;
}

// SIMMSG_MOVEBY: positions are shifted back by p2 (scene units; see SimUnit.h); the stored target
// point moves with them.
// FUNCTION: SH3SIM 0x1000e750
intptr_t wpn_Cannon::Message(int msg, uintptr_t p1, uintptr_t p2)
{
    if (msg == 0x4A342CBD && !(m_nMode & 2)) {     // SIMMSG_MOVEBY
        if (m_vTarget[0] != 0 || m_vTarget[1] != 0 || m_vTarget[2] != 0) {
            float *d = (float *)p2;
            m_vTarget[0] -= d[0] * 10.0f;
            m_vTarget[1] -= d[1] * 10.0f;
            m_vTarget[2] -= d[2] * 10.0f;
        }
        return 0;
    }
    return CSimLinked::Message(msg, p1, p2);
}

// The angle between two headings, in [0, pi] (our name).
// FUNCTION: SH3SIM 0x1000e8f0
float SimAngDist2(float a, float b)
{
    float d = b - a;
    if (d < 0)
        d = -d;
    if (!(d <= 3.1415925f))
        d = 6.283185f - d;
    return d;
}

// The arc sine clamped to [-1, 1] (0x1000e920; Extensible.cpp's snorkel).   // our name
// FUNCTION: SH3SIM 0x1000e920
float SimAsin(float x)
{
    if (x >= 1.0f)
        return 1.5707963f;
    if (x <= -1.0f)
        return -1.5707963f;
    return (float)asin(x);
}

// FUNCTION: SH3SIM 0x1000e8a0
float SimRandom(float lo, float hi)
{
    if (lo >= hi)
        return hi;
    return (float)((Random32() * (1.0 / 4294967296.0)) * (hi - lo)) + lo;
}

// The shell (its prototype for `type`) at the barrel's muzzle (m_pAmmo, a position per barrel),
// moved into the world; the muzzle flash; the shell's direction, range and speed; the master
// reports the shot to its net side.
// FUNCTION: SH3SIM 0x1000dd10
CSimAmmo *wpn_Cannon::Shoot(int barrel, int type, float *dir, float speed, bool first)
{
    STAB_RETV(barrel < 0 || barrel >= m_nAmmo || (unsigned)type > 3, 0) float *muzzle = m_pAmmo[barrel].m_vPos;   // SIM-107: barrel / type from the peer
    sObject *proto = m_AmmoStore[type].m_pShell;
    if (!proto)
        return 0;
    sObject *o = SimSpawn(proto, (sObject *)m_pGunBarrel, muzzle);
    o->ChangeParent(((sObject *)((CSimController *)m_Link.m_pTarget)->target)->parent, true);
    sObject *flash = (sObject *)m_nMuzzleFlash;
    if (flash) {
        SimSpawn(flash, (sObject *)m_pGunBarrel, muzzle);
        *(float *)&m_pArmament->m_nLight = 1.0f;
    }
    amun_Shell *sh = (amun_Shell *)SimFindCtl(o, SHELL_CLASSID, 0); STAB_RETV(!sh, 0)   // SIM-115: a shell object without its controller
    sh->m_vVel[0] = dir[0];
    sh->m_vVel[1] = dir[1];
    sh->m_vVel[2] = dir[2];
    sh->m_fDrag = m_fDrag;
    if (speed != 0)
        sh->m_fRange = speed;     // (the fuse distance)
    if (first)
        *(float *)&m_nTracerWait += 0.5f;
    else
        sh->m_pTrace = 0;
    sh->m_Link.Set(m_Link.m_pTarget);
    sh->m_bMaster = m_bMaster;
    if (m_bMaster && m_pNet)
        m_pNet->Message(0x973, type, (uintptr_t)sh);
    o->Action(0);
    m_nRecoilBits = *(int *)&m_fRecoilTime;
    return sh;
}

// The net side's members are TU 30's (SimNet.cpp range 0x10029e00-0x1002a8af); written here, where
// the class is declared.  OnNetMessage (0x10029f00, calls the shot helper
// 0x1000dd10) and SerializeState (0x10029fe0) are written below.
// FUNCTION: SH3SIM 0x10029e00
void CSimCannonNet::Refresh()
{
    SimNetSetup(&m_Fire, 0, 0, this);
}

// FUNCTION: SH3SIM 0x10029e40
int CSimCannonNet::SendNetMessage(int msg, uintptr_t p1, uintptr_t p2)
{
    if (msg == 0x973) {
        *(char *)&m_Fire.m_nAmmoType = (char)p1;
        amun_Shell *shell = (amun_Shell *)p2;
        m_Fire.m_fSpeed = shell->m_fRange;
        wpn_Cannon *c = (wpn_Cannon *)m_pCtl;
        STAB_RETV(c->m_nNextMuzzle < 0 || c->m_nNextMuzzle >= 8, 1) *(char *)&m_Fire.m_nBarrelMask |= 1 << c->m_nNextMuzzle;   // SIM-107: the message holds 8 barrels
        float *d = (float *)(m_Fire.m_Data + c->m_nNextMuzzle * 12);
        d[0] = shell->m_vVel[0];
        d[1] = shell->m_vVel[1];
        d[2] = shell->m_vVel[2];
        CSimTargetMsg *m = &m_Fire;
        SSimID id = m_ID;
        m->m_To.id = id.id;
        m->m_To.machine = id.machine;
        GetDefaultMessenger()->Post(m, 0, 0);
        return 1;
    }
    return CSimNetCtl::SendNetMessage(msg, p1, p2);
}

// The slave fires the rounds of the barrels in the message's mask (eight at most), each with its
// direction, and runs each shell for the message's age.
// FUNCTION: SH3SIM 0x10029f00
int CSimCannonNet::OnNetMessage(CSimMsg *msg)
{
    if (msg->GetObjectType() == 0x973) {
        wpn_Cannon *c = (wpn_Cannon *)m_pCtl;
        float age = GetDefaultMessenger()->GetTime() - m_Fire.m_TimePosted;
        bool first = true;
        if (*(float *)&c->m_nTracerWait != 0)
            first = false;
        float *d = (float *)m_Fire.m_Data;
        for (int i = 0; i < 8 && m_Fire.m_nBarrelMask; i++) {
            if (*(char *)&m_Fire.m_nBarrelMask & 1) {
                // SIM-101 (B, FixNetMultiBarrelShots): the sender and sCannonFireMsg::Serialize keep barrel i's
                // direction at m_Data + i * 12 (sparse); the original walks d densely (+3 per set bit, 0x10029f8c), so the k-th set bit reads slot k: wrong only for
                // a barrel whose lower-numbered barrels are not in the same message.  The fix reads barrel i's own slot.  The wire format
                // is unchanged (a fixed receiver reads an unfixed sender and the other way round).
                if (STAB_FIX(FixNetMultiBarrelShots))
                    d = (float *)m_Fire.m_Data + i * 3;
                CSimAmmo *s = c->Shoot(i, *(signed char *)&m_Fire.m_nAmmoType, d, m_Fire.m_fSpeed, first);
                d += 3;
                if (s && age > 0.0005f)
                    ((sObject *)s->target)->Action(age);
            }
            *(signed char *)&m_Fire.m_nBarrelMask >>= 1;
        }
        return 1;
    }
    return CSimTurretNet::OnNetMessage(msg);
}

bool SimWriteInt(CMsgStream *s, unsigned int x);                        // 0x100255b0 (SimNetEx.cpp)
void SimSerPos(CMsgStream *s, CSimNetCtl *net, float *v, bool scaled);  // 0x1002ce60 (SimNet.cpp)

// The turret's angles, then the cannon's state: the mode, the four loaded rounds (the second dword
// of each m_AmmoStore pair), the timers and counters, the aim point (a geodetic position when it is set,
// else three zero floats) and the two aim vectors.
// FUNCTION: SH3SIM 0x10029fe0
void CSimCannonNet::SerializeState(CMsgStream *s)
{
    CSimTurretNet::SerializeState(s);
    wpn_Cannon *c = (wpn_Cannon *)m_pCtl;
    if (s->writing)
        SimWriteInt(s, c->m_nMode);
    else
        SimReadInt(s, &c->m_nMode);
    for (int i = 0; i < 4; i++)
        SimSerIntI(s, &c->m_AmmoStore[i].m_nRounds);
    SimSerIntI(s, &c->m_nRecoilBits);
    SimSerIntI(s, &c->m_nRecoilOfs);
    SimSerIntI(s, &c->m_nClipLeft);
    SimSerIntI(s, (int *)&c->m_fReloadLeft);
    SimSerIntI(s, &c->m_nRoundsOrdered);
    SimSerIntI(s, &c->m_nAmmoType);
    SimSerIntI(s, &c->m_nNextMuzzle); STAB_DO(if (!s->writing) { if ((unsigned)c->m_nAmmoType > 3) c->m_nAmmoType = 0; if (c->m_nNextMuzzle < 0) c->m_nNextMuzzle = 0; })   // SIM-107: >= m_nAmmo is 1.4b's (all barrels: the loop is skipped and %= m_nAmmo, 0x1000e616/0x1000e701; one barrel: Shoot's bound)
    SimSerIntI(s, &c->m_nShotWait);
    SimSerIntI(s, &c->m_nFuzeBits);
    float *v = c->m_vTarget;
    bool set = v[0] != 0 || c->m_vTarget[1] != 0 || c->m_vTarget[2] != 0;
    SimSerByteI(s, &set);
    if (set)
        SimSerPos(s, this, v, false);
    else
        SimSerFloats(s, v, 3);
    SimSerFloats(s, c->m_vTargetVel, 3);
    SimSerFloats(s, c->m_vAimOffset, 3);
}
