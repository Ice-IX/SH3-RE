// Cannon.cpp - wpn_Cannon, the deck and AA guns (our file name; the runtime class name
// "wpn_Cannon" and the property names are attested).  TU 8 of the map in re/docs/sh3sim.md:
// 0x1000c0b0-0x1000e95f.  It opens with the turret's and the cannon's net classes and
// obj_Turret's IsKindOf (Turret.h), the first object that uses them.  Member names are ours.
//
// Image: SH3Sim.act.  In game terms: every gun (the U-boat's deck gun and flak, the ships' guns,
// coastal batteries' guns).  The gun is a turret (obj_Turret) plus:
// - ballistics: from "shell_speed" and the "Range" group (range reached at an elevation angle) Init
//   solves for the shell's linear air-drag coefficient (bisection), which every shell fired gets;
//   without a "Range" the shell flies in vacuum and the maximum range is v^2/g.  vf33 gives the
//   elevation for a target at a distance and height, vf34 the range at an elevation;
// - aiming: in the automatic mode (m_n130 == 1) Update aims at the target point with lead (the
//   target's velocity times the shell's flight time, minus the own unit's velocity);
// - firing: salvos ordered by the AI (vf37: ammo type, rounds, first delay, interval), fired only
//   when the gun bears inside its fire sectors and within "trav_tolerance"/"elev_tolerance" of
//   the ordered angles; clips of "clip_size" rounds with "reload_time" between clips (the reload
//   runs slower with *m_pA8 < 1, by its use the crew efficiency); four ammunition kinds AP, HE, AA,
//   star shells, each a shell prototype and a count;
// - effects: muzzle flash, barrel recoil, tracer at most every 0.5 s, the reload animation;
// - network: the master reports each shot (message 0x973) and the clients fire the same rounds.
// The gun refuses orders while it is under water, damaged (*m_pA4 >= 0.6) or without crew
// efficiency; the vf* return codes say why (1 inactive, 2 manual mode, 4 no crew, 5 bad ammo
// type, 6 no rounds, 7 damaged).
#include "Turret.h"
#include "SimSer.h"
#include "Amun.h"
#include <math.h>

#define CANNON_CLASSID          0x3657B05F

// Whether the controller is the master of a networked object (c in eax in the original; called by
// DCRack and Hedgehog).   // our name
// FUNCTION: SH3SIM 0x1000c0b0
bool SimNetMaster(CSimController *c)
{
    return c->m_bMaster && c->m_pNet;
}
#define SIMCANNONNET_CLASSID    0x2DD7CB02

// The net side of a cannon (0x174 bytes, vftable 0x100352a0): adds the fire message.  Ctor
// 0x1000c1f0 (this ebx).
class CSimCannonNet : public CSimTurretNet
{
public:
    sCannonFireMsg m_Fire;                  // +0xCC

    CSimCannonNet(CSimController *ctl) : CSimTurretNet(ctl), m_Fire(false) { SimNetSetup(&m_Fire, 0, 0, this); }
    virtual unsigned int GetClassID() { return SIMCANNONNET_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SIMCANNONNET_CLASSID || CSimTurretNet::IsKindOf(id); }
    virtual int OnNetMessage(CSimMsg *msg);                                 // 0x10029f00
    virtual int SendNetMessage(int msg, unsigned int p1, unsigned int p2);  // 0x10029e40
    virtual void Refresh();                                                 // 0x10029e00
    virtual void SerializeState(CMsgStream *s);                             // 0x10029fe0
};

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
    virtual void SetTarget(int t) { m_n1C4 = t; }                         // 36 0x1000c370
    virtual int vf37(int type, int n, int p3, int p4);                     // 37 0x1000dca0
};

class wpn_CannonClass : public obj_TurretClass
{
public:
    __declspec(noinline) wpn_CannonClass();    // 0x1000c440 (FITTED noinline: out of line in the original)
    virtual unsigned int GetClassID() { return CANNON_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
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
// FUNCTION: SH3SIM 0x1000c370 wpn_Cannon::SetTarget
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
        new CCopyProp("type", "enum{Cannon, AAGun}", "Cannon's type.", (void *)offsetof(wpn_Cannon, m_n134), 4,
        new CCopyProp("shell_speed", "float", "Shell's speed [m/s].", (void *)offsetof(wpn_Cannon, m_f1BC), 4,
        new CCopyProp("recoil_time", "float", "Recoil time [s].", (void *)offsetof(wpn_Cannon, m_f168), 4,
        new CCopyProp("recoil_dist", "float", "Recoil distance [m].", (void *)offsetof(wpn_Cannon, m_f170), 4,
        new CCopyProp("clip_size", "int", "The clip size.", (void *)offsetof(wpn_Cannon, m_n178), 4,
        new CCopyProp("reload_time", "float", "Time to reload a clip [s].", (void *)offsetof(wpn_Cannon, m_f180), 4,
        new CAllocStrProp("anm_reload", "Reload animation", (char **)offsetof(wpn_Cannon, m_p188),
        new CGroupProp("Range", "Cannon's range at an elevation angle", 0,
            new CCopyProp("range", "float", "[m].", (void *)0x1C8, 4,
            new CCopyProp("angle", "float", "[deg].", (void *)0x1C0, 4,0)),
        new CGroupProp("ammo_storage", "The cannon's ammo storage.", 0,
            new CGroupProp("AP", "Armor penetration shells", (void *)0x138,
                new CInstanceProp("shell", "object->amun_Shell", "The shell's type.", 0,
                    (sRuntimeInstance **)sObject::globallist, 0, 0,
                new CCopyProp("amount", "int", "The shells amount of this type", (void *)0x4, 4,0)),
            new CGroupProp("HE", "High explosive shells", (void *)0x140,
                new CInstanceProp("shell", "object->amun_Shell", "The shell's type.", 0,
                    (sRuntimeInstance **)sObject::globallist, 0, 0,
                new CCopyProp("amount", "int", "The shells amount of this type", (void *)0x4, 4,0)),
            new CGroupProp("AA", "AA shells", (void *)0x148,
                new CInstanceProp("shell", "object->amun_Shell", "The shell's type.", 0,
                    (sRuntimeInstance **)sObject::globallist, 0, 0,
                new CCopyProp("amount", "int", "The shells amount of this type", (void *)0x4, 4,0)),
            new CGroupProp("SS", "Star shells", (void *)0x150,
                new CInstanceProp("shell", "object->amun_Shell", "The shell's type.", 0,
                    (sRuntimeInstance **)sObject::globallist, 0, 0,
                new CCopyProp("amount", "int", "The shells amount of this type", (void *)0x4, 4,0)),0)))),
        new CGroupProp("Fire", "Fire settings.", 0,
            new CInstanceProp("effect", "object", "The cannon's fire effect.", (void *)0x194,
                (sRuntimeInstance **)sObject::globallist, 0, 0,
            new CCopyProp("trav_tolerance", "float", "Traverse angle tolerance on fire [deg].", (void *)0x1B0, 4,
            new CCopyProp("elev_tolerance", "float", "Elevation angle tolerance on fire [deg].", (void *)0x1B4, 4,
            new CAllocStrProp("barrel", "Visual barrel object.", (char **)0x158,
            new CListProp("Muzzles", "The cannon's muzzles.", (void *)0x190, (void *)0x18C, 12,
                new CGroupProp("", "", 0,
                    new CCopyProp("position", "struct {float x; float y; float z;}", "The muzzle's position", 0, 12,0),0),0))))),0)))))))))));
}
ENG_ASSERT_OFFSET(wpn_Cannon, m_n134, 0x134);
ENG_ASSERT_OFFSET(wpn_Cannon, m_f1BC, 0x1bc);
ENG_ASSERT_OFFSET(wpn_Cannon, m_f168, 0x168);
ENG_ASSERT_OFFSET(wpn_Cannon, m_f170, 0x170);
ENG_ASSERT_OFFSET(wpn_Cannon, m_n178, 0x178);
ENG_ASSERT_OFFSET(wpn_Cannon, m_f180, 0x180);
ENG_ASSERT_OFFSET(wpn_Cannon, m_p188, 0x188);
#include "../Stability/Stability.h"   // (after the class ctor: an include before it changes that ctor's stack slots)
STAB_SWITCH(FixNetMultiBarrelShots, 1)
// FUNCTION: SH3SIM 0x1000ce40
wpn_Cannon::wpn_Cannon(wpn_Cannon &other) : obj_Turret(other)
{
    m_n12C = 0;
    m_List.m_nC = (int)this;
    m_n134 = other.m_n134;
    memcpy(m_n138, other.m_n138, sizeof(m_n138));
    m_p158 = other.m_p158;
    m_f168 = other.m_f168;
    m_n16C = 0;
    m_f170 = other.m_f170;
    m_n174 = 0;
    m_n17C = 0;
    m_n178 = other.m_n178;
    m_f180 = other.m_f180;
    m_f184 = 0;
    m_p188 = other.m_p188;
    m_nAmmo = other.m_nAmmo;
    unsigned int size = m_nAmmo * 12;
    if (other.m_pAmmo && size) {
        m_pAmmo = (SCannonAmmo *)EngAlloc(size, 0, 0);
        memcpy(m_pAmmo, other.m_pAmmo, size);
    } else
        m_pAmmo = 0;
    m_n194 = other.m_n194;
    m_b198 = other.m_b198;
    m_n1A4 = 0;
    m_n19C = 0;
    m_n1A0 = 0;
    m_n1AC = 0;
    m_n1A8 = 0;
    m_b199 = other.m_b199;
    m_f1B0 = other.m_f1B0;
    m_f1B4 = other.m_f1B4;
    m_f1BC = other.m_f1BC;
    m_n1C4 = 0;
    m_f1C0 = other.m_f1C0;
    m_n1B8 = 0;
    m_f1C8 = other.m_f1C8;
    m_v1CC[0] = other.m_v1CC[0];
    m_v1CC[1] = other.m_v1CC[1];
    m_v1CC[2] = other.m_v1CC[2];
    m_v1D8[0] = other.m_v1D8[0];
    m_v1D8[1] = other.m_v1D8[1];
    m_v1D8[2] = other.m_v1D8[2];
    m_v1E4[0] = other.m_v1E4[0];
    m_v1E4[1] = other.m_v1E4[1];
    m_v1E4[2] = other.m_v1E4[2];
    m_n130 = other.m_n130;
}

// FUNCTION: SH3SIM 0x1000d060
wpn_Cannon::~wpn_Cannon()
{
    DeleteBindings();
    if (m_pRoot == this) {
        if (m_p158)
            EngFree(m_p158);
        if (m_p188)
            EngFree(m_p188);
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

// SimFindByName behind the original's inline null tests (our name).
__forceinline sObject *SimFindNamed(sObject *obj, char *name)
{
    if (obj && name && *name)
        return SimFindByName(obj, name);
    return 0;
}

// Binds the gun to its owner, the reload animation and the barrel; converts the settings; solves
// the drag coefficient k from the "Range" group: the bisection finds the k for which the drag
// trajectory with launch speed shell_speed at elevation "angle" comes down at "range" (within half
// a unit); with no range given, the vacuum range v^2/g is stored instead.  AA guns start with AA
// rounds if they have any; the first clip is loaded.
// FUNCTION: SH3SIM 0x1000d100
int wpn_Cannon::Init()
{
    m_n12C = (int)FindController(0, 0x2DD74AF8, 0xBEFC9973);
    if (!m_n12C)
        return 1;
    // the reload animation: its controller on the named object
    sRuntimeInstance *anm = (sRuntimeInstance *)SimFindNamed((sObject *)target, m_p188);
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
    m_p188 = (char *)anm;
    if (obj_Turret::Init())
        return 1;
    m_p158 = (char *)SimFindNamed((sObject *)m_pB4, m_p158);
    if (!m_p158) {
        m_p158 = m_pB8;
        if (!m_p158)
            return 1;
    }
    m_v15C[0] = ((float *)(m_p158 + 0x5C))[0];
    m_v15C[1] = ((float *)(m_p158 + 0x5C))[1];
    m_v15C[2] = ((float *)(m_p158 + 0x5C))[2];
    if (!m_nAmmo)
        return 1;
    char *geom = *(char **)(m_p158 + 0x28);
    float y0 = geom ? *(float *)(geom + 0x84) : 0;
    for (int i = 0; i < m_nAmmo; i++) {
        float *m = (float *)&m_pAmmo[i];
        m[0] *= 0.1f;
        m[1] *= 0.1f;
        m[2] = m[2] * 0.1f + y0;
    }
    if (!m_n138[0])
        m_n138[1] = 0;
    if (!m_n138[2])
        m_n138[3] = 0;
    if (!m_n138[4])
        m_n138[5] = 0;
    if (!m_n138[6])
        m_n138[7] = 0;
    m_List.Link((sAutoList **)(m_n12C + 4));
    m_f170 *= 0.1f;
    m_f1B0 *= 0.017453292f;
    m_f1B4 *= 0.017453292f;
    float range = m_f1C8 * 0.1f;
    m_f1C8 = range;
    float v = m_f1BC * 0.1f;
    m_f1BC = v;
    float a = m_f1C0 * 0.017453292f;
    a = a < 0 ? 0 : (a > 85.0f ? 85.0f : a);
    STAB_DO(if (a >= 1.5707963f) a = 1.4835299f)    // SIM-114: a radian clamp; only >= 90 deg (unusable) changes
    m_f1C0 = a;
    if (range == 0) {
        m_f1C0 = 0;
        m_f1C8 = v * v * 1.0193679f;
    } else {
        float u = range / ((float)cos(a) * v);
        float lo = 0;
        float vs = (float)sin(a) * v;
        float hi, h = 1.0f / u;     // (P9c: stored only when below 1, as the original)
        if (h < 1.0f) hi = h; else hi = 1.0f;
        while (hi - lo > 0.0001f) {
            float k = (hi + lo) * 0.5f;
            m_f1C0 = k;
            float f = (float)log(1.0f - k * u) / (k * k) * 0.98100007f + (0.98100007f / k + vs) * u;
            if (fabs(f) < 0.5f)
                break;
            if (f > 0)
                lo = k;
            else
                hi = k;
        }
    }
    m_n1A0 = m_n134 == 1 && m_n138[5] ? 2 : 0;
    int amount = m_n138[m_n1A0 * 2 + 1];
    m_n17C = amount < m_n178 ? amount : m_n178;
    return 0;
}

// Sets the target point a (world, metres) and its velocity b (0 = clear) for the automatic aim.
// FUNCTION: SH3SIM 0x1000d4f0
int wpn_Cannon::vf29(float *a, float *b)
{
    if (m_n130 & 2)
        return 2;
    if (*m_pA8 == 0)
        return 4;
    if (*m_pA4 >= 0.6f)
        return 7;
    if (a) {
        m_v1CC[0] = a[0];
        m_v1CC[1] = a[1];
        m_v1CC[2] = a[2];
    } else
        m_v1CC[0] = m_v1CC[1] = m_v1CC[2] = 0;
    if (b) {
        m_v1D8[0] = b[0];
        m_v1D8[1] = b[1];
        m_v1D8[2] = b[2];
    } else
        m_v1D8[0] = m_v1D8[1] = m_v1D8[2] = 0;
    return 0;
}

// Sets an offset added to the target point (metres; its callers are not identified).
// FUNCTION: SH3SIM 0x1000d5c0
void wpn_Cannon::vf30(float *v)
{
    if (v) {
        m_v1E4[0] = v[0];
        m_v1E4[1] = v[1];
        m_v1E4[2] = v[2];
    } else
        m_v1E4[0] = m_v1E4[1] = m_v1E4[2] = 0;
}

// vf31 / vf32: order a traverse / elevation angle directly (radians).
// FUNCTION: SH3SIM 0x1000d600
int wpn_Cannon::vf31(float d)
{
    if (!(m_n130 & 1))
        return 1;
    if (*m_pA8 == 0)
        return 4;
    if (*m_pA4 >= 0.6f)
        return 7;
    TurnYaw(d);
    return 0;
}

// FUNCTION: SH3SIM 0x1000d660
int wpn_Cannon::vf32(float d)
{
    if (!(m_n130 & 1))
        return 1;
    if (*m_pA8 == 0)
        return 4;
    if (*m_pA4 >= 0.6f)
        return 7;
    TurnPitch(d);
    return 0;
}

// The local copies of AIFight's helpers (our names).
__forceinline float SimFastSqrt(float x) { *(unsigned int *)&x = (*(unsigned int *)&x >> 1) + 0x1FBC4B00; return x; }
__forceinline float SimClamp1(float x) { return x < -1.0f ? -1.0f : (x > 1.0f ? 1.0f : x); }

// The elevation (radians) to hit a point `dist` metres away horizontally and `height` metres up.
// Vacuum: the low solution of the parabola.  With drag: bisection on sin(elevation) over the drag
// trajectory height at that distance (y(x) with the logarithmic term of linear drag), to 0.01 deg.
// Out of range: the maximum elevation.
// FUNCTION: SH3SIM 0x1000d6c0
float wpn_Cannon::vf33(float dist, float height)
{
    dist *= 0.1f;
    height *= 0.1f;
    if (m_f1C0 == 0) {
        float inv = 1.0f / dist;
        float a = m_f1BC * m_f1BC * inv * 1.0193679f;
        float disc = a * a - a * inv * height * 2.0f - 1.0f;
        if (disc < 0)
            return m_fC8;
        return (float)atan(a - (float)sqrt(disc));
    }
    float r = dist / m_f1BC;
    float rc = r * m_f1C0;
    if (rc >= 1.0f)
        return m_fC8;
    float ic = 1.0f / m_f1C0;
    float g = ic * 0.98100007f;
    float x = SimFastSqrt(1.0f - rc * rc);
    float hi = SimClamp1(x);
    float lo = SimClamp1(-x);
    float s = fastsin(m_Pitch.m_fC);
    float t = s < lo ? lo : (s > hi ? hi : s);
    if (hi - lo > 0.00017453291f) {
        float tol = dist * 0.00017453291f;
        do {
            float w = 1.0f - t * t;
            float y;
            *(int *)&y = 0x5F3485BD - (*(int *)&w >> 1);
            float q = (1.5f - y * y * w * 0.5f) * y * r;
            float m = 1.0f - q * m_f1C0;
            if (!(m > 1.1754944e-38f))
                m = 1.1754944e-38f;
            float f = (float)log(m) * g * ic + (t * m_f1BC + g) * q - height;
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
float wpn_Cannon::vf34(float elev)
{
    float s = fastsin(elev);
    float c = fastcos(elev);
    if (m_f1C0 == 0)
        return m_f1BC * m_f1BC * c * s * 20.38736f;
    if (c <= 1e-5f)
        return 0;
    float lo = 0;
    float k = 1.0f / m_f1C0;
    float g = k * 9.81f;
    float vy = s * m_f1BC * 10.0f;
    float hi = k * c * m_f1BC * 10.0f;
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
int wpn_Cannon::vf28(int flags)
{
    if (m_n130 == flags)
        return 0;
    m_n130 = flags;
    if (flags & 2) {
        TurnYaw(m_Yaw.m_f14);
        m_Yaw.m_f14 = m_Yaw.m_f10;
        TurnPitch(m_Pitch.m_f14);
        m_Pitch.m_f14 = m_Pitch.m_f10;
        m_n19C = 0;
        m_n1C4 = 0;
        m_n1AC = 0;
    }
    if (!(m_n130 & 1)) {
        TurnYaw(m_Yaw.m_f0);
        TurnPitch(m_Pitch.m_f0);
        m_n1A4 = 0;
        m_n19C = 0;
        m_n1C4 = 0;
        m_n1AC = 0;
        if (m_f184 != 0)
            m_f184 = m_f180;
    }
    return 0;
}

// Selects the ammunition type (0 AP, 1 HE, 2 AA, 3 star shell); a change empties the clip and
// starts a reload.
// FUNCTION: SH3SIM 0x1000dc10
int wpn_Cannon::vf35(int type)
{
    if (!(m_n130 & 1))
        return 1;
    if (*m_pA8 == 0)
        return 4;
    if (*m_pA4 >= 0.6f)
        return 7;
    if (type < 0 || type >= 4)
        return 5;
    if (m_n1A0 != type) {
        m_n1A0 = type;
        m_f184 = m_f180;
        m_n17C = 0;
        m_n1A4 = 0;
    }
    return 0;
}

// Orders a salvo: ammo type (-1 = the current one), n rounds (at most those left), p3 the delay
// before the first shot and p4 the interval between shots (both floats passed as int bits).
// FUNCTION: SH3SIM 0x1000dca0
int wpn_Cannon::vf37(int type, int n, int p3, int p4)
{
    if (type == -1)
        type = m_n1A0;
    int r = vf35(type);
    if (r)
        return r;
    int amount = m_n138[m_n1A0 * 2 + 1];
    m_n19C = n < 0 ? 0 : (n > amount ? amount : n);
    if (!m_n19C)
        return 6;
    m_n1A8 = p4;
    m_n1AC = p3;
    return 0;
}

// The unit carrying the cannon (CSimUnitBase, SimUnit.h) as Update sees it.   // our view
class CSimCannonUnit : public CSimController
{
public:
    char  m_c58[0x8C - 0x58];
    char  m_Frame[0x34];                    // +0x8C  Transform3D
    float m_vC0[13];                        // +0xC0
    float m_vV[3];                          // +0xF4  velocity
    virtual float GetEnergy();                                             // 25
    virtual void GetPointVelocity(float *out, float *r);                   // 26
};

// The reload animation's controller (anm_reload): slot 7 plays it.   // our view
class CSimAnimView
{
public:
    virtual void v0();
    virtual void v1();
    virtual void v2();
    virtual void v3();
    virtual void v4();
    virtual void v5();
    virtual void v6();
    virtual void Play(int mode, float speed);
};

__declspec(noinline) float SimAngDist2(float a, float b);    // 0x1000e8f0 (FITTED noinline and name)

// The float members kept in int fields (the original's types are unknown).   // FITTED
#define CAN_F(m) (*(float *)&(m))

// The rotating barrel parts of obj_Turret (+0x10C, +0x110): slot 0 sets the angle.   // our view
class CSimTurretPart
{
public:
    virtual void SetAngle(float a, int axis);
};

// Per frame: the automatic aim with lead (see the file header), the turret motion, the barrel
// recoil animation, the clip reload, and the salvo: when the interval has run out and the gun
// bears, one round per muzzle (cannon with AP/HE: all muzzles together; AA guns and AA/star
// shells: one muzzle per shot, in turn) leaves along the barrel at shell_speed +-20 m/s plus the
// muzzle's own velocity.
// FUNCTION: SH3SIM 0x1000df30
void wpn_Cannon::Update(float dt)
{
    if (CAN_F(m_n1B8) != 0) {
        CAN_F(m_n1B8) -= dt;
        if (CAN_F(m_n1B8) < 0)
            CAN_F(m_n1B8) = 0;
    }
    if (((float *)(m_pB4 + 0x90))[1] < 0)
        return;
    if (!(m_n130 & 1) && CAN_F(m_n16C) == 0 && m_Yaw.m_f10 == m_Yaw.m_f14 && m_Pitch.m_f10 == m_Pitch.m_f14)
        return;
    CSimCannonUnit *u = (CSimCannonUnit *)m_Link.m_pTarget;
    sObject *uo = (sObject *)u->target;
    if (m_n130 == 1 && *m_pA8 != 0 && !(*m_pA4 >= 0.6f) && (m_v1CC[0] != 0 || m_v1CC[1] != 0 || m_v1CC[2] != 0)) {
        float d[3];
        d[0] = m_v1CC[0] + m_v1E4[0];
        d[1] = m_v1CC[1] + m_v1E4[1];
        d[2] = m_v1CC[2] + m_v1E4[2];
        float *base = (float *)(m_pB4 + 0x90);
        d[0] -= base[0] * 10.0f;
        d[1] -= base[1] * 10.0f;
        d[2] -= base[2] * 10.0f;
        // (the original sums (x^2 + z^2) + y^2; written as below, ours does too: the commutative last
        // addition keeps cl from evaluating y^2 + z^2 first)
        float t = SimFastSqrt(d[1] * d[1] + (d[0] * d[0] + d[2] * d[2])) / (m_f1BC * 10.0f);
        d[0] += t * m_v1D8[0];
        d[1] += t * m_v1D8[1];
        d[2] += t * m_v1D8[2];
        t = -t;
        d[0] += t * u->m_vV[0];
        d[1] += t * u->m_vV[1];
        d[2] += t * u->m_vV[2];
        float h = d[1];
        d[1] = 0;
        float len = Normalize(d, d);
        if (len >= 1.0f) {
            float e = vf33(len, h);
            d[1] = fastsin(e);
            float c = fastcos(e);
            d[0] *= c;
            d[2] *= c;
            VectorInverseRotate(d, *(float (*)[3][3])&uo->local, d);
            TurnYaw((float)atan2(d[0], d[2]));
            TurnPitch(SimAsin(d[1]));
        }
        m_v1CC[0] += dt * m_v1D8[0];
        m_v1CC[1] += dt * m_v1D8[1];
        m_v1CC[2] += dt * m_v1D8[2];
    }
    obj_Turret::Update(dt);
    if (CAN_F(m_n16C) != 0) {
        CAN_F(m_n16C) -= dt;
        if (CAN_F(m_n16C) <= 0) {
            CAN_F(m_n16C) = 0;
            CAN_F(m_n1AC) -= m_f168;
            if (CAN_F(m_n1AC) <= 0)
                CAN_F(m_n1AC) = 0;
        }
        float r = CAN_F(m_n16C) / m_f168;
        CAN_F(m_n174) = -(r * m_f170);
        sObject *b = (sObject *)m_p158;
        ((float *)((char *)b + 0x5C))[0] = ((float *)((char *)b + 0x40))[0] * CAN_F(m_n174) + m_v15C[0];
        b = (sObject *)m_p158;
        ((float *)((char *)b + 0x5C))[1] = ((float *)((char *)b + 0x4C))[0] * CAN_F(m_n174) + m_v15C[1];
        b = (sObject *)m_p158;
        ((float *)((char *)b + 0x5C))[2] = ((float *)((char *)b + 0x58))[0] * CAN_F(m_n174) + m_v15C[2];
        *((char *)m_p158 + 0x68) = 1;
        if (m_pObj10C[0])
            ((CSimTurretPart *)m_pObj10C[0])->SetAngle(m_Pitch.m_f14 * 57.295784f + r * 0.5f, -1);
        if (m_pObj10C[1])
            ((CSimTurretPart *)m_pObj10C[1])->SetAngle(m_Pitch.m_f14 * 57.295784f + r * 2.5f, -1);
        return;
    }
    if (m_f184 != 0) {
        if (m_n19C && (m_n130 & 2))
            m_n19C = 0;
        if (*m_pA4 >= 0.6f)     // (NaN damage carries on, as the original's `test ah, 1`)
            return;
        m_f184 -= dt * *m_pA8;
        if (!(m_f184 <= 0))
            return;
        m_f184 = 0;
        if (m_p188)
            ((CSimAnimView *)m_p188)->Play(2, 1.0f);
        CAN_F(m_n1AC) -= m_f180;
    } else {
        if (!m_n17C) {
            int amount = m_n138[m_n1A0 * 2 + 1];
            m_n17C = amount < m_n178 ? amount : m_n178;
            if (!m_n17C)
                return;
        }
        if (CAN_F(m_n1AC) == 0) {
            if (!m_n19C)
                return;
            bool ok = (m_n130 & 2) ? vf26(m_Yaw.m_f10, m_Pitch.m_f10) : vf26(m_Yaw.m_fC, m_Pitch.m_fC);
            if (!ok) {
                if (m_b199)
                    m_n19C = 0;
                return;
            }
            if (!(m_n130 & 2)) {
                if (!(SimAngDist2(m_Yaw.m_fC, m_Yaw.m_f14) < m_f1B0))
                    return;
                if (!(fabs(m_Pitch.m_fC - m_Pitch.m_f14) < m_f1B4))
                    return;
            }
            float p[3];
            float *bp = (float *)(m_p158 + 0x90);
            p[0] = bp[0] * 10.0f;
            p[1] = bp[1] * 10.0f;
            p[2] = bp[2] * 10.0f;
            VectorInverseTransform(p, *(Transform3D *)&u->m_Frame, p);
            u->GetPointVelocity(p, p);
            p[0] *= 0.1f;
            p[1] *= 0.1f;
            p[2] *= 0.1f;
            bool first = true;
            if (CAN_F(m_n1B8) != 0)
                first = false;
            int type = m_n1A0;
            int n = (m_n134 == 1 || type == 2 || type == 3) ? m_n1A4 + 1 : m_nAmmo;
            for (; m_n1A4 < n; m_n1A4++) {
                if (!m_n17C)
                    break;
                float *ax = (float *)(m_p158 + 0x6C);
                float v[3];
                v[0] = ax[2];
                v[1] = ax[5];
                v[2] = ax[8];
                float sp = SimRandom(-2.0f, 2.0f) + m_f1BC;
                v[0] = v[0] * sp + p[0];
                v[1] = v[1] * sp + p[1];
                v[2] = v[2] * sp + p[2];
                Shoot(m_n1A4, m_n1A0, v, CAN_F(m_n1C4), first);
                m_n138[type * 2 + 1]--;
                if (!--m_n17C)
                    m_f184 = m_f180;
            }
            m_n1A4 %= m_nAmmo;
            if (--m_n19C)
                CAN_F(m_n1AC) = CAN_F(m_n1A8);
            return;
        }
        CAN_F(m_n1AC) -= dt;
    }
    if (CAN_F(m_n1AC) <= 0)
        CAN_F(m_n1AC) = 0;
}

// SIMMSG_MOVEBY: positions are shifted back by p2 (scene units; see SimUnit.h); the stored target
// point moves with them.
// FUNCTION: SH3SIM 0x1000e750
int wpn_Cannon::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == 0x4A342CBD && !(m_n130 & 2)) {     // SIMMSG_MOVEBY
        if (m_v1CC[0] != 0 || m_v1CC[1] != 0 || m_v1CC[2] != 0) {
            float *d = (float *)p2;
            m_v1CC[0] -= d[0] * 10.0f;
            m_v1CC[1] -= d[1] * 10.0f;
            m_v1CC[2] -= d[2] * 10.0f;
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
    return (float)((Random32() * (1.0 / 4294967296.0)) * (hi - lo)) + lo;     // FITTED: no double local, the sum in float
}

// The shell (its prototype for `type`) at the barrel's muzzle (m_pAmmo, a position per barrel),
// moved into the world; the muzzle flash; the shell's direction, range and speed; the master
// reports the shot to its net side.  The shell's fields are raw offsets of amun_Shell (Shell.cpp):
// +0xA8 the trace, +0xB8 the range, +0xBC the speed, +0xC0 the direction.   // our view
// FUNCTION: SH3SIM 0x1000dd10
CSimAmmo *wpn_Cannon::Shoot(int barrel, int type, float *dir, float speed, bool first)
{
    STAB_RETV(barrel < 0 || barrel >= m_nAmmo || (unsigned)type > 3, 0) float *muzzle = (float *)&m_pAmmo[barrel];   // SIM-107: barrel / type from the peer
    sObject *proto = (sObject *)m_n138[type * 2];
    if (!proto)
        return 0;
    sObject *o = SimSpawn(proto, (sObject *)m_p158, muzzle);
    o->ChangeParent(((sObject *)((CSimController *)m_Link.m_pTarget)->target)->parent, true);
    sObject *flash = (sObject *)m_n194;
    if (flash) {
        SimSpawn(flash, (sObject *)m_p158, muzzle);
        *(float *)m_n12C = 1.0f;
    }
    CSimAmmo *sh = (CSimAmmo *)SimFindCtl(o, 0x2F9CF7DC, 0); STAB_RETV(!sh, 0)   // SIM-115: a shell object without its controller
    char *f = (char *)sh;
    ((float *)(f + 0xc0))[0] = dir[0];
    ((float *)(f + 0xc0))[1] = dir[1];
    ((float *)(f + 0xc0))[2] = dir[2];
    *(float *)(f + 0xbc) = m_f1C0;
    if (speed != 0)
        *(float *)(f + 0xb8) = speed;
    if (first)
        *(float *)&m_n1B8 += 0.5f;
    else
        *(int *)(f + 0xa8) = 0;
    sh->m_Link.Set(m_Link.m_pTarget);
    sh->m_bMaster = m_bMaster;
    if (m_bMaster && m_pNet)
        m_pNet->Message(0x973, type, (unsigned int)sh);
    o->Action(0);
    m_n16C = *(int *)&m_f168;
    return sh;
}

// The net side's members are TU 30's (SimNet.cpp range 0x10029e00-0x1002a8af); written here, where
// the class is declared (FITTED placement).  OnNetMessage (0x10029f00, calls the shot helper
// 0x1000dd10) and SerializeState (0x10029fe0) are written below.
// FUNCTION: SH3SIM 0x10029e00
void CSimCannonNet::Refresh()
{
    SimNetSetup(&m_Fire, 0, 0, this);
}

// FUNCTION: SH3SIM 0x10029e40
int CSimCannonNet::SendNetMessage(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == 0x973) {
        *(char *)&m_Fire.m_b40 = (char)p1;
        float *shell = (float *)p2;
        m_Fire.m_f44 = shell[0xb8 / 4];
        wpn_Cannon *c = (wpn_Cannon *)m_pCtl;
        STAB_RETV(c->m_n1A4 < 0 || c->m_n1A4 >= 8, 1) *(char *)&m_Fire.m_b41 |= 1 << c->m_n1A4;   // SIM-107: the message holds 8 barrels
        float *d = (float *)(m_Fire.m_Data + c->m_n1A4 * 12);
        d[0] = shell[0xc0 / 4];
        d[1] = shell[0xc4 / 4];
        d[2] = shell[0xc8 / 4];
        CSimTargetMsg *m = &m_Fire;
        SSimID id = m_ID;
        m->m_To.id = id.id;
        m->m_To.machine = id.machine;
        GetDefaultMessenger()->Post(m, 0, 0);
        return 1;
    }
    return CSimNetCtl::SendNetMessage(msg, p1, p2);
}

// The messenger's clock (IMessenger slot 7 returns the network time as a float).   // our view (as SimNet.cpp)
struct CSimClock
{
    virtual void v0(); virtual void v1(); virtual void v2(); virtual void v3();
    virtual void v4(); virtual void v5(); virtual void v6();
    virtual float GetTime();                                               // 7
};

// The slave fires the rounds of the barrels in the message's mask (eight at most), each with its
// direction, and runs each shell for the message's age.
// FUNCTION: SH3SIM 0x10029f00
int CSimCannonNet::OnNetMessage(CSimMsg *msg)
{
    if (msg->GetObjectType() == 0x973) {
        wpn_Cannon *c = (wpn_Cannon *)m_pCtl;
        float age = ((CSimClock *)GetDefaultMessenger())->GetTime() - m_Fire.m_TimePosted;
        bool first = true;
        if (*(float *)&c->m_n1B8 != 0)
            first = false;
        float *d = (float *)m_Fire.m_Data;
        for (int i = 0; i < 8 && m_Fire.m_b41; i++) {
            if (*(char *)&m_Fire.m_b41 & 1) {
                // SIM-101 (B, FixNetMultiBarrelShots): the sender and sCannonFireMsg::Serialize keep barrel i's
                // direction at m_Data + i * 12 (sparse); the original walks d densely (+3 per set bit, 0x10029f8c), so the k-th set bit reads slot k: wrong only for
                // a barrel whose lower-numbered barrels are not in the same message.  The fix reads barrel i's own slot.  The wire format
                // is unchanged (a fixed receiver reads an unfixed sender and the other way round).
                if (STAB_FIX(FixNetMultiBarrelShots))
                    d = (float *)m_Fire.m_Data + i * 3;
                CSimAmmo *s = c->Shoot(i, *(signed char *)&m_Fire.m_b40, d, m_Fire.m_f44, first);
                d += 3;
                if (s && age > 0.0005f)
                    ((sObject *)s->target)->Action(age);
            }
            *(signed char *)&m_Fire.m_b41 >>= 1;
        }
        return 1;
    }
    return CSimTurretNet::OnNetMessage(msg);
}

bool SimWriteInt(CMsgStream *s, unsigned int x);                        // 0x100255b0 (SimNetEx.cpp)
void SimSerPos(CMsgStream *s, CSimNetCtl *net, float *v, bool scaled);  // 0x1002ce60 (SimNet.cpp)
inline void SimSerFloats(CMsgStream *s, float *v, unsigned int n)        // FITTED (as SimNetEx.cpp)
{
    if (s->writing)
        SimWriteFloats(s, v, n);
    else
        SimReadFloats(s, v, n);
}

// The turret's angles, then the cannon's state: the mode, the four loaded rounds (the second dword
// of each m_n138 pair), the timers and counters, the aim point (a geodetic position when it is set,
// else three zero floats) and the two aim vectors.
// FUNCTION: SH3SIM 0x10029fe0
void CSimCannonNet::SerializeState(CMsgStream *s)
{
    CSimTurretNet::SerializeState(s);
    wpn_Cannon *c = (wpn_Cannon *)m_pCtl;
    if (s->writing)
        SimWriteInt(s, c->m_n130);
    else
        SimReadInt(s, &c->m_n130);
    for (int i = 0; i < 4; i++)
        SimSerIntI(s, &c->m_n138[i * 2 + 1]);
    SimSerIntI(s, &c->m_n16C);
    SimSerIntI(s, &c->m_n174);
    SimSerIntI(s, &c->m_n17C);
    SimSerIntI(s, (int *)&c->m_f184);
    SimSerIntI(s, &c->m_n19C);
    SimSerIntI(s, &c->m_n1A0);
    SimSerIntI(s, &c->m_n1A4); STAB_DO(if (!s->writing) { if ((unsigned)c->m_n1A0 > 3) c->m_n1A0 = 0; if (c->m_n1A4 < 0) c->m_n1A4 = 0; })   // SIM-107: >= m_nAmmo is 1.4b's (all barrels: the loop is skipped and %= m_nAmmo, 0x1000e616/0x1000e701; one barrel: Shoot's bound)
    SimSerIntI(s, &c->m_n1AC);
    SimSerIntI(s, &c->m_n1C4);
    float *v = c->m_v1CC;
    bool set = v[0] != 0 || c->m_v1CC[1] != 0 || c->m_v1CC[2] != 0;
    SimSerByteI(s, &set);
    if (set)
        SimSerPos(s, this, v, false);
    else
        SimSerFloats(s, v, 3);
    SimSerFloats(s, c->m_v1D8, 3);
    SimSerFloats(s, c->m_v1E4, 3);
}
