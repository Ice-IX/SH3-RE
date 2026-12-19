// Cannon.h - SH3Sim's gun (wpn_Cannon: the deck and AA guns, the ships' and coastal guns), moved out of
// SH3Sim/Cannon.cpp (cleanup C5) for sh3.exe's gun orders.  The file name is ours.
#ifndef SIM_CANNON_H
#define SIM_CANNON_H
#include <string.h>
#include "Turret.h"
class CSimAmmo;   // Amun.h
struct SSimArmament;   // AICmdr.h

#define CANNON_CLASSID          0x3657B05F

// A muzzle of the "Muzzles" list (12 bytes): "position" (m; scene units after Init).
struct SCannonAmmo
{
    float m_vPos[3];
};

// An "ammo_storage" group (AP, HE, AA, SS; 8 bytes on x86): the shell prototype and the rounds left.
struct SCannonAmmoStore
{
    sObject *m_pShell;                      // +0x00  "shell" (an amun_Shell object)
    int      m_nRounds;                     // +0x04  "amount"
};

// vftable 0x100350a0 (38 slots), 0x1f0 bytes.
class wpn_Cannon : public obj_Turret
{
public:
    SSimAutoList m_List;                    // +0x11C  (+0x128: the owner) in the owner's weapons list
    SSimArmament *m_pArmament;              // +0x12C  the owning unit's armament interface found by Init (the gun registers in its m_pWeapons); its m_nLight is set to 1.0 on each shot with a muzzle flash
    int      m_nMode;                       // +0x130  mode flags (SetMode): bit 0 active/automatic, bit 1 manual (fire on the ordered angles)
    int      m_nGunType;                    // +0x134  "type": 0 Cannon, 1 AAGun
    SCannonAmmoStore m_AmmoStore[4];        // +0x138  "ammo_storage" for AP, HE, AA, SS (x64: the int[8] view sh3.exe
                                            //         used, rounds at [2k + 1], is gone: there [2k + 1] is the
                                            //         high half of m_pShell; every user reads m_nRounds)
    char    *m_pGunBarrel;                  // +0x158  owned; the "barrel" object (name, then the sObject)
    float    m_vBarrelRest[3];              // +0x15C  the barrel's rest position
    float    m_fRecoilTime;                 // +0x168  0.5: "recoil_time" (s)
    union { int m_nRecoilBits; float m_fRecoil; }; // +0x16C  (float) the recoil countdown
    float    m_fRecoilDist;                 // +0x170  0.3: "recoil_dist" (m; scene units after Init)
    int      m_nRecoilOfs;                  // +0x174  (float) the current recoil offset
    int      m_nClipSize;                   // +0x178  1: "clip_size"
    int      m_nClipLeft;                   // +0x17C  rounds left in the clip
    float    m_fReloadTime;                 // +0x180  1: "reload_time" (s per clip)
    float    m_fReloadLeft;                 // +0x184  the reload countdown
    char    *m_pReloadAnim;                 // +0x188  owned; "anm_reload" name, then its animation controller
    int      m_nAmmo;                       // +0x18C  "Muzzles" count
    SCannonAmmo *m_pAmmo;                   // +0x190  owned; the muzzle positions (m; scene units after Init)
    intptr_t m_nMuzzleFlash;                // +0x194  "Fire/effect": the muzzle flash prototype
    bool     m_unused_198, m_bDropOutOfSector;    // +0x198  m_unused_198: set false by both ctors and copied, nothing reads it (all modules checked); m_bDropOutOfSector: drop the salvo order when the target leaves the fire sectors
    int      m_nRoundsOrdered, m_nAmmoType, m_nNextMuzzle, m_nShotInterval, m_nShotWait; // +0x19C  rounds still ordered, ammo type, next muzzle, (float) shot interval, (float) interval countdown
    float    m_fTravTol, m_fElevTol;        // +0x1B0  1, 1: "trav_tolerance", "elev_tolerance" (deg; rad after Init)
    int      m_nTracerWait;                 // +0x1B8  (float) the tracer throttle: +0.5 s per traced shot
    float    m_fShellSpeed, m_fDrag;        // +0x1BC  700, 45: "shell_speed" (m/s), "Range/angle" (deg); after Init the speed in units/s and the shells' drag coefficient (Init solves it from the angle and max range; Shoot gives it to the shell)
    union { int m_nFuzeBits; float m_fFuze; };   // +0x1C4  the fuse distance given to the shells (SetFuze; 0 = none)
    float    m_fMaxRange;                   // +0x1C8  "Range/range" (m)
    float    m_vTarget[3], m_vTargetVel[3], m_vAimOffset[3]; // +0x1CC  the target point (m, world), its velocity, an aim offset

    // Fire one round of `type` from `barrel` (0x1000dd10; 6 callers).   // our name
    CSimAmmo *Shoot(int barrel, int type, float *dir, float speed, bool first);

    wpn_Cannon(sRuntimeInstance **list, sObject *owner) : obj_Turret(list, owner)
    {
        m_pArmament = 0;
        m_List.m_nMember = (intptr_t)this;
        m_fElevMin = -4.0f;
        m_fElevMax = 45.0f;
        m_nGunType = 0;
        memset(m_AmmoStore, 0, sizeof(m_AmmoStore));
        m_pGunBarrel = 0;
        m_fRecoilTime = 0.5f;
        m_nRecoilBits = 0;
        m_fRecoilDist = 0.3f;
        m_nRecoilOfs = 0;
        m_nClipLeft = 0;
        m_nClipSize = 1;
        m_fReloadTime = 1.0f;
        m_fReloadLeft = 0;
        m_pReloadAnim = 0;
        m_nAmmo = 1;
        m_pAmmo = (SCannonAmmo *)EngAlloc(12, 0, 0);
        memset(m_pAmmo, 0, 12);
        m_nMuzzleFlash = 0;
        m_nNextMuzzle = 0;
        m_nRoundsOrdered = 0;
        m_nAmmoType = 0;
        m_nShotWait = 0;
        m_nShotInterval = 0;
        m_fTravTol = m_fElevTol = 1.0f;
        m_nFuzeBits = 0;
        m_fMaxRange = 0;
        m_unused_198 = false;
        m_nTracerWait = 0;
        m_fShellSpeed = 700.0f;
        m_fDrag = 45.0f;
        m_bDropOutOfSector = true;
        m_vTarget[0] = m_vTarget[1] = m_vTarget[2] = 0;
        m_vTargetVel[0] = m_vTargetVel[1] = m_vTargetVel[2] = 0;
        m_vAimOffset[0] = m_vAimOffset[1] = m_vAimOffset[2] = 0;
        m_nMode = 1;
    }
    wpn_Cannon(wpn_Cannon &other);                                         // 0x1000ce40
    virtual ~wpn_Cannon();                                                 // 0x1000d060, ??_G 0x1000ce20
    virtual unsigned int GetClassID() { return CANNON_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == CANNON_CLASSID || obj_Turret::IsKindOf(id); }
    virtual intptr_t Message(int msg, uintptr_t p1, uintptr_t p2);       // 0x1000e750
    virtual sRuntimeInstance *Clone() { return new wpn_Cannon(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x1000d0c0
    virtual int Init();                                                    // 0x1000d100
    virtual void Update(float dt);                                         // 0x1000df30
    virtual void CreateNet();                                              // 0x1000d0d0
    virtual int SetMode(int flags);                                           // 28 0x1000db40
    virtual int SetTargetPoint(float *a, float *b);                              // 0x1000d4f0
    virtual void SetAimOffset(float *v);                                   // 0x1000d5c0
    virtual int OrderYaw(float d);                                        // 0x1000d600
    virtual int OrderPitch(float d);                                     // 0x1000d660
    virtual float ElevationFor(float dist, float height);                          // 0x1000d6c0 (elevation for a target)
    virtual float RangeAt(float elev);                                        // 0x1000d9b0 (range at an elevation)
    virtual int SelectAmmo(int type);                                     // 0x1000dc10
    virtual void SetFuze(float t) { *(float *)&m_nFuzeBits = t; }              // 36 0x1000c370 (the AA rounds' fuse distance)
    virtual int Fire(int type, int n, float delay, float interval);        // 37 0x1000dca0
};

#endif
