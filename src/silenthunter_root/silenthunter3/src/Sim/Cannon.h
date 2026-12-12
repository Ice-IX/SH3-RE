// Cannon.h - SH3Sim's gun (wpn_Cannon: the deck and AA guns, the ships' and coastal guns), moved out of
// SH3Sim/Cannon.cpp (cleanup C5) for sh3.exe's gun orders.  The file name is ours.
#ifndef SIM_CANNON_H
#define SIM_CANNON_H
#include <string.h>
#include "Turret.h"
class CSimAmmo;   // Amun.h

#define CANNON_CLASSID          0x3657B05F

// A shell record of the ammunition list (12 bytes).   // FITTED
struct SCannonAmmo
{
    int m_n0, m_n4, m_n8;
};

// vftable 0x100350a0 (38 slots), 0x1f0 bytes.
class wpn_Cannon : public obj_Turret
{
public:
    SSimAutoList m_List;                    // +0x11C  (+0x128: the owner) in the owner's weapons list
    int      m_n12C;                        // +0x12C  the owner's controller found by Init; its first float is set to 1 on each shot (meaning not identified)
    int      m_n130;                        // +0x130  mode flags (vf28): bit 0 active/automatic, bit 1 manual (fire on the ordered angles)
    int      m_n134;                        // +0x134  "type": 0 Cannon, 1 AAGun
    int      m_n138[8];                     // +0x138  ammo_storage: (shell prototype, rounds left) for AP, HE, AA, SS
    char    *m_p158;                        // +0x158  owned; the "barrel" object (name, then the sObject)
    float    m_v15C[3];                     // +0x15C  the barrel's rest position
    float    m_f168;                        // +0x168  0.5: "recoil_time" (s)
    int      m_n16C;                        // +0x16C  (float) the recoil countdown
    float    m_f170;                        // +0x170  0.3: "recoil_dist" (m; scene units after Init)
    int      m_n174;                        // +0x174  (float) the current recoil offset
    int      m_n178;                        // +0x178  1: "clip_size"
    int      m_n17C;                        // +0x17C  rounds left in the clip
    float    m_f180;                        // +0x180  1: "reload_time" (s per clip)
    float    m_f184;                        // +0x184  the reload countdown
    char    *m_p188;                        // +0x188  owned; "anm_reload" name, then its animation controller
    int      m_nAmmo;                       // +0x18C  "Muzzles" count
    SCannonAmmo *m_pAmmo;                   // +0x190  owned; the muzzle positions (m; scene units after Init)
    int      m_n194;                        // +0x194  "Fire/effect": the muzzle flash prototype
    bool     m_b198, m_b199;                // +0x198  m_b199: drop the salvo order when the target leaves the fire sectors
    int      m_n19C, m_n1A0, m_n1A4, m_n1A8, m_n1AC;    // +0x19C  rounds still ordered, ammo type, next muzzle, (float) shot interval, (float) interval countdown
    float    m_f1B0, m_f1B4;                // +0x1B0  1, 1: "trav_tolerance", "elev_tolerance" (deg; rad after Init)
    int      m_n1B8;                        // +0x1B8  (float) the tracer throttle: +0.5 s per traced shot
    float    m_f1BC, m_f1C0;                // +0x1BC  700, 45: "shell_speed" (m/s), "Range/angle" (deg); after Init the speed in units/s and the drag coefficient
    int      m_n1C4;                        // +0x1C4  (float) the fuse distance given to the shells (SetTarget; 0 = none)
    float    m_f1C8;                        // +0x1C8  "Range/range" (m)
    float    m_v1CC[3], m_v1D8[3], m_v1E4[3];   // +0x1CC  the target point (m, world), its velocity, an aim offset

    // Fire one round of `type` from `barrel` (0x1000dd10: barrel eax, this edi; 6 callers).   // our name
    CSimAmmo *Shoot(int barrel, int type, float *dir, float speed, bool first);

    __declspec(noinline) wpn_Cannon(sRuntimeInstance **list, sObject *owner) : obj_Turret(list, owner)   // FITTED noinline (out of line in the original: this in esi)
    {
        m_n12C = 0;
        m_List.m_nC = (int)this;
        m_fC4 = -4.0f;
        m_fC8 = 45.0f;
        m_n134 = 0;
        memset(m_n138, 0, sizeof(m_n138));
        m_p158 = 0;
        m_f168 = 0.5f;
        m_n16C = 0;
        m_f170 = 0.3f;
        m_n174 = 0;
        m_n17C = 0;
        m_n178 = 1;
        m_f180 = 1.0f;
        m_f184 = 0;
        m_p188 = 0;
        m_nAmmo = 1;
        m_pAmmo = (SCannonAmmo *)EngAlloc(12, 0, 0);
        memset(m_pAmmo, 0, 12);
        m_n194 = 0;
        m_n1A4 = 0;
        m_n19C = 0;
        m_n1A0 = 0;
        m_n1AC = 0;
        m_n1A8 = 0;
        m_f1B0 = m_f1B4 = 1.0f;
        m_n1C4 = 0;
        m_f1C8 = 0;
        m_b198 = false;
        m_n1B8 = 0;
        m_f1BC = 700.0f;
        m_f1C0 = 45.0f;
        m_b199 = true;
        m_v1CC[0] = m_v1CC[1] = m_v1CC[2] = 0;
        m_v1D8[0] = m_v1D8[1] = m_v1D8[2] = 0;
        m_v1E4[0] = m_v1E4[1] = m_v1E4[2] = 0;
        m_n130 = 1;
    }
    wpn_Cannon(wpn_Cannon &other);                                         // 0x1000ce40
    virtual ~wpn_Cannon();                                                 // 0x1000d060, ??_G 0x1000ce20
    virtual unsigned int GetClassID() { return CANNON_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == CANNON_CLASSID || obj_Turret::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);       // 0x1000e750
    virtual sRuntimeInstance *Clone() { return new wpn_Cannon(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x1000d0c0
    virtual int Init();                                                    // 0x1000d100
    virtual void Update(float dt);                                         // 0x1000df30
    virtual void CreateNet();                                              // 0x1000d0d0
    virtual int vf28(int flags);                                           // 28 0x1000db40
    virtual int vf29(float *a, float *b);                                  // 0x1000d4f0
    virtual void vf30(float *v);                                           // 0x1000d5c0
    virtual int vf31(float d);                                             // 0x1000d600
    virtual int vf32(float d);                                             // 0x1000d660
    virtual float vf33(float dist, float height);                          // 0x1000d6c0 (elevation for a target)
    virtual float vf34(float elev);                                        // 0x1000d9b0 (range at an elevation)
    virtual int vf35(int type);                                            // 0x1000dc10
    virtual void SetTarget(float t) { *(float *)&m_n1C4 = t; }            // 36 0x1000c370 (the AA rounds' fuse distance)
    virtual int vf37(int type, int n, float delay, float interval);        // 37 0x1000dca0
};

#endif
