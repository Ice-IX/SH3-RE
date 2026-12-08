// SubTorpedoSys.cpp - wpn_SubTorpedoSys, the submarine's torpedo tubes (our file name; the
// runtime class name "wpn_SubTorpedoSys" and its description are attested).  TU 13 of the map in
// re/docs/sh3sim.md: 0x10011450-0x10013b0f.  Member names are ours.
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
//   automatic reload of empty tubes (vf29), an unlimited-torpedo mode (message 0x13403E63:
//   loading does not take the torpedo out of storage);
// - the torpedo data computer (vf33, SimTdcSolve): from the target's bearing, range, course and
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

#define SUBTORPEDOSYS_CLASSID   0x372026E5

// The net side (0x84 bytes, vftable 0x10035e78).
SIM_WEAPON_NET(CSimSubTorpedoNet, 0x2DD7CB07)

// A tube (0x38 bytes).   // FITTED
// Field meanings: see the TUBE_F views below Init's helpers (door state, blocked flag, position,
// compartment, next torpedo type, load/unload and launch progress, gyro offset).
struct STorpTube
{
    CSimController *m_pTorpedo;             // +0x00
    int    m_n04[5];
    char  *m_p18, *m_p1C;                   // +0x18  owned by the original instance
    int    m_n20[6];
};

// A tube bank (bow, stern; 0x20 bytes).   // FITTED
// A torpedo room: m_n0/m_p4 the storage places (torpedo prototypes, 0 = empty), then the load and
// transfer times, crew factor, damage value, the tube being loaded and the launch interval.
struct STorpBank
{
    int    m_n0;
    char  *m_p4;                            // owned
    int    m_n8, m_nC;
    float *m_p10;                           // g_fSim108
    float *m_p14;                           // g_fSimNullRef
    int    m_n18, m_n1C;
};

// 12 bytes.   // FITTED
// An external reserve: m_n0 places, m_p4 the stored types, m_p8 each place's transfer progress
// (1 = just started, counts down to 0 when the torpedo is inside).
struct STorpPair
{
    int    m_n0;
    char  *m_p4, *m_p8;                     // owned
};

// vftable 0x10035ec0 (35 slots), 0x14c bytes.
class wpn_SubTorpedoSys : public CSimAttached
{
public:
    STorpTube *m_pTubes;                    // +0xAC  "Tubes"
    int        m_nTubes;                    // +0xB0
    STorpBank  m_Banks[2];                  // +0xB4  the fore [0] and aft [1] torpedo rooms
    STorpPair  m_Pairs[2];                  // +0xF4  the fore and aft external reserves (types, transfer progress)
    int        m_n10C[4];                   // +0x10C  (floats) TDC input: target bearing, range, course, speed
    float      m_f11C, m_f120;              // +0x11C  15.45, 4: TDC torpedo speed (m/s; 15.45 = 30 kt) and depth setting
    int        m_n124[6];                   // +0x124  (floats) TDC output per side: gyro angles, run times; then the fore/aft launch points
    int        m_n13C;                      // +0x13C  "eject_effect" prototype
    bool       m_b140, m_b141, m_b142;      // +0x140  "auto_open"; automatic reload; unlimited torpedoes
    float      m_f144;                      // +0x144  1.2: "eject_time" (s)
    int        m_n148;                      // +0x148  pending work: bit 0 reload/transfer, bit 1 launch

    __declspec(noinline) wpn_SubTorpedoSys(sRuntimeInstance **list, sObject *owner) : CSimAttached(list, owner)   // FITTED noinline (out of line in the original: this in esi)
    {
        m_pTubes = 0;
        m_nTubes = 0;
        memset(m_Banks, 0, sizeof(m_Banks));
        m_Banks[1].m_p10 = &g_fSim108;
        m_Banks[0].m_p10 = &g_fSim108;
        m_Banks[1].m_p14 = &g_fSimNullRef;
        m_Banks[0].m_p14 = &g_fSimNullRef;
        memset(m_Pairs, 0, sizeof(m_Pairs));
        memset(m_n10C, 0, 0x30);
        m_b140 = true;
        m_b141 = true;
        m_f11C = 15.4499807f;
        m_f120 = 4.0f;
        m_n13C = 0;
        m_b142 = false;
        m_f144 = 1.2f;
        m_n148 = 0;
    }
    wpn_SubTorpedoSys(wpn_SubTorpedoSys &other);                           // 0x10011d70
    virtual ~wpn_SubTorpedoSys();                                          // 0x10011f60, ??_G 0x10011d50
    // The tube's compartment is flooded (its damage value over 0.6; this ecx, i eax).   // our name
    __declspec(noinline) bool TubeFlooded(int i)                           // 0x10011490 (FITTED noinline: out of line in the original, 3 callers)
    {
        return m_bMaster && *((CSimAttached *)m_pTubes[i].m_n20[0])->m_pA4 > 0.6f;
    }
    virtual unsigned int GetClassID() { return SUBTORPEDOSYS_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SUBTORPEDOSYS_CLASSID || CSimAttached::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);       // 0x10013ab0
    virtual sRuntimeInstance *Clone() { return new wpn_SubTorpedoSys(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x10012090
    virtual int Init();                                                    // 0x100120e0
    virtual void Update(float dt);                                         // 0x10013a00
    virtual void CreateNet();                                              // 0x100120a0
    virtual int vf26(int side, int k);                                     // 26 0x10012660  start an external transfer
    virtual int vf27(int side, int k);                                     // 0x10012770  stop one (k < 0: all)
    virtual int vf28(int i, bool open);                                    // 0x10012950  the tube door
    virtual void vf29(bool on);                                            // 0x10012af0  automatic reload
    virtual int vf30(int i, int k);                                        // 0x10012b10  load a tube (k < 0: the last stored)
    virtual int vf31(int i);                                               // 0x10012c40  unload a tube
    virtual int vf32(int i, bool aim);                                     // 0x10012e10  fire a tube
    virtual void vf33();                                                   // 0x10013000
    virtual void vf34(STorpTube *t, int type);                             // 34 0x10012900

    void LoadTube(STorpTube *t, amun_Torpedo *type);                       // 0x10012830 (t edi, type on the stack)
    void Reload(float dt);                                                 // 0x10013360 (this and dt on the stack)
    void Launch(float dt);                                                 // 0x10013690 (this ebx)
};

class wpn_SubTorpedoSysClass : public CRuntimeProps
{
public:
    __declspec(noinline) wpn_SubTorpedoSysClass();     // 0x10011580 (FITTED noinline: out of line in the original)
    virtual unsigned int GetClassID() { return SUBTORPEDOSYS_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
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
        new CCopyProp("auto_open", "bool", "Automatically open the tube doors before torpedo launch.", (void *)offsetof(wpn_SubTorpedoSys, m_b140), 1,
        new CCopyProp("eject_time", "float", "Torpedo evacuating time [s].", (void *)offsetof(wpn_SubTorpedoSys, m_f144), 4,
        new CInstanceProp("eject_effect", "object", "The torpedo's eject effect.", (void *)offsetof(wpn_SubTorpedoSys, m_n13C),
            (sRuntimeInstance **)sObject::globallist, 0, 0,
        new CListProp("Tubes", "The submarine's torpedo tubes.", (void *)offsetof(wpn_SubTorpedoSys, m_pTubes), (void *)offsetof(wpn_SubTorpedoSys, m_nTubes), 56,
            new CGroupProp("", "", 0,
                new CAllocStrProp("door", "The tube's door.", (char **)0x18,
                new CAllocStrProp("ext_door", "The tube's external door, if any.", (char **)0x1C,
                new CCopyProp("torpedo", "enum{T_I, T_I_FAT_I, T_II, T_III, T_III_FAT_II, T_IV, T_V, T_I_LUT_I, T_III_LUT_II, T_XI, T_VII}", "The initial tube's torpedo type.", 0, 4,0))),0),
        new CGroupProp("Rooms", "The torpedo rooms settings", 0,
            new CGroupProp("Fore", "The fore torpedo room settings", 0,
                new CListProp("Storage", "The fore torpedo storage.", (void *)0xB8, (void *)0xB4, 4,
                    new CCopyProp("torpedo", "enum{T_I, T_I_FAT_I, T_II, T_III, T_III_FAT_II, T_IV, T_V, T_I_LUT_I, T_III_LUT_II, T_XI, T_VII}", "The torpedo type.", 0, 4,0),
                new CCopyProp("load_time", "float", "Tube load time [min].", (void *)0xBC, 4,0)),
            new CGroupProp("Aft", "The aft torpedo room settings", 0,
                new CListProp("Storage", "The aft torpedo storage.", (void *)0xD8, (void *)0xD4, 4,
                    new CCopyProp("torpedo", "enum{T_I, T_I_FAT_I, T_II, T_III, T_III_FAT_II, T_IV, T_V, T_I_LUT_I, T_III_LUT_II, T_XI, T_VII}", "The torpedo type.", 0, 4,0),
                new CCopyProp("load_time", "float", "Tube load time [min].", (void *)0xDC, 4,0)),0)),
        new CGroupProp("External", "The external torpedo storage settings", 0,
            new CGroupProp("Fore", "The fore external torpedo storage settings", 0,
                new CListProp("Storage", "The fore external torpedo storage.", (void *)0xF8, (void *)0xF4, 4,
                    new CCopyProp("torpedo", "enum{T_I, T_I_FAT_I, T_II, T_III, T_III_FAT_II, T_IV, T_V, T_I_LUT_I, T_III_LUT_II, T_XI, T_VII}", "The torpedo type.", 0, 4,0),
                new CCopyProp("xfer_time", "float", "Internal transfer time [min].", (void *)0xC0, 4,0)),
            new CGroupProp("Aft", "The aft external torpedo storage settings", 0,
                new CListProp("Storage", "The aft external torpedo storage.", (void *)0x104, (void *)0x100, 4,
                    new CCopyProp("torpedo", "enum{T_I, T_I_FAT_I, T_II, T_III, T_III_FAT_II, T_IV, T_V, T_I_LUT_I, T_III_LUT_II, T_XI, T_VII}", "The torpedo type.", 0, 4,0),
                new CCopyProp("xfer_time", "float", "Internal transfer time [min].", (void *)0xE0, 4,0)),0)),0)))))));
}
ENG_ASSERT_OFFSET(wpn_SubTorpedoSys, m_b140, 0x140);
ENG_ASSERT_OFFSET(wpn_SubTorpedoSys, m_f144, 0x144);
ENG_ASSERT_OFFSET(wpn_SubTorpedoSys, m_n13C, 0x13c);
ENG_ASSERT_OFFSET(wpn_SubTorpedoSys, m_pTubes, 0xac);
ENG_ASSERT_OFFSET(wpn_SubTorpedoSys, m_nTubes, 0xb0);
#include "../Stability/Stability.h"   // (after the class ctor: an include before it changes that ctor's stack slots)
// A copy of a block (0 for none or an empty one; as KGun.cpp's).   // FITTED
inline void *SimDupBlock(const void *src, unsigned int size)
{
    if (src && size) {
        void *p = EngAlloc(size, 0, 0);
        memcpy(p, src, size);
        return p;
    }
    return 0;
}

// The copy owns copies of the tube table and of the storage lists; a reserve's transfer timers
// start at 0 (and keep the original's pointer when the reserve is empty).
// FUNCTION: SH3SIM 0x10011d70
wpn_SubTorpedoSys::wpn_SubTorpedoSys(wpn_SubTorpedoSys &other) : CSimAttached(other)
{
    m_nTubes = other.m_nTubes;
    m_pTubes = (STorpTube *)SimDupBlock(other.m_pTubes, m_nTubes * 0x38);
    int j;
    for (j = 0; j < 2; j++) {
        m_Banks[j] = other.m_Banks[j];
        m_Banks[j].m_p4 = (char *)SimDupBlock(m_Banks[j].m_p4, m_Banks[j].m_n0 * 4);
    }
    for (j = 0; j < 2; j++) {
        m_Pairs[j] = other.m_Pairs[j];
        m_Pairs[j].m_p4 = (char *)SimDupBlock(m_Pairs[j].m_p4, m_Pairs[j].m_n0 * 4);
        if (m_Pairs[j].m_n0) {
            m_Pairs[j].m_p8 = (char *)EngAlloc(m_Pairs[j].m_n0 * 4, 0, 0);
            memset(m_Pairs[j].m_p8, 0, m_Pairs[j].m_n0 * 4);
        }
    }
    memcpy(m_n10C, other.m_n10C, 0x30);
    m_n13C = other.m_n13C;
    m_b140 = other.m_b140;
    m_b141 = other.m_b141;
    m_b142 = other.m_b142;
    m_f144 = other.m_f144;
    m_n148 = other.m_n148;
}
// FUNCTION: SH3SIM 0x10011f60
wpn_SubTorpedoSys::~wpn_SubTorpedoSys()
{
    int i;
    if (m_pRoot == this) {
        for (i = 0; i < m_nTubes; i++) {
            if (m_pTubes[i].m_p18)
                EngFree(m_pTubes[i].m_p18);
            if (m_pTubes[i].m_p1C)
                EngFree(m_pTubes[i].m_p1C);
        }
    } else {
        for (i = 0; i < m_nTubes; i++)
            if (m_pTubes[i].m_pTorpedo)
                ((sRefTarget *)m_pTubes[i].m_pTorpedo->target)->DeleteMe();
    }
    if (m_pTubes)
        EngFree(m_pTubes);
    for (int j = 0; j < 2; j++) {
        if (m_Banks[j].m_p4)
            EngFree(m_Banks[j].m_p4);
        if (m_Pairs[j].m_p4)
            EngFree(m_Pairs[j].m_p4);
        if (m_Pairs[j].m_p8)
            EngFree(m_Pairs[j].m_p8);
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

// The tube and bank fields the slots use (our views): a tube's +0x04 door open, +0x08 a pointer
// to a "blocked" flag, +0x0C..+0x14 its position (z < 0: stern), +0x20 its compartment
// (a CSimAttached), +0x24 the torpedo type it holds, +0x28 the load progress, +0x2C loading (else
// unloading), +0x30 the launch progress, +0x34 its gyro offset; a bank's +0x08 load time, +0x0C
// the transfer time, +0x10 the crew factor, +0x14 the room's damage, +0x18 the tube being loaded,
// +0x1C the launch interval left; a reserve's +0x08 the transfer timers.
#define TUBE_F(t, o)    (*(float *)((char *)(t) + (o)))
#define TUBE_B(t, o)    (*(bool *)((char *)(t) + (o)))
#define BANK_F(b, o)    (*(float *)((char *)(b) + (o)))
#define TUBE_STERN(t)   (TUBE_F(t, 0x14) < 0 ? 1 : 0)

// A vector set from three values (arguments evaluated right to left).   // FITTED
inline void SimSet3(float *v, float x, float y, float z)
{
    v[0] = x;
    v[1] = y;
    v[2] = z;
}

// A point into a frame, in place (v may be read after its stores).   // FITTED
inline void SimXform(float *v, Transform3D &f)
{
    float x = f.m[0][1] * v[1] + f.m[0][2] * v[2] + v[0] * f.m[0][0] + f.t[0];
    float y = (f.m[1][0] * v[0] + f.m[1][1] * v[1]) + f.m[1][2] * v[2] + f.t[1];
    v[2] = (f.m[2][0] * v[0] + f.m[2][1] * v[1]) + f.m[2][2] * v[2] + f.t[2];
    v[0] = x;
    v[1] = y;
}

// SimFindByName behind the original's inline null tests (our name, as Cannon.cpp).
__forceinline sObject *SimFindNamed(sObject *obj, char *name)
{
    if (obj && name && *name)
        return SimFindByName(obj, name);
    return 0;
}

// A door's animation controller (class 0x12) among the object's controllers.   // FITTED helper
__forceinline sController *SimDoorCtl(sObject *o)
{
    sRuntimeInstance *c;
    for (c = (sRuntimeInstance *)o->_unk_0xa0; c; c = (sRuntimeInstance *)c->next)
        if (c->IsKindOf(0x12))
            return (sController *)c;
    for (c = o->controllers; c; c = (sRuntimeInstance *)c->next)
        if (c->IsKindOf(0x12))
            return (sController *)c;
    return 0;
}

// The provider of the bound values (class id 0x1d477b17; as Submarine.cpp): slot 11 gives the
// number of its 0x68-byte records at +0x38.   // FITTED
class CSimValueSrc : public sRefTarget
{
public:
    int   m_n28, m_n2C, m_n30, m_n34;
    char *m_p38;
    virtual int IsValid();                                                 // 11
};

// A record's value object: its kind at +8, slot 7 its value (as Submarine.cpp).   // FITTED
class CSimValueObj
{
public:
    virtual void Slot0() = 0;
    virtual void Slot1() = 0;
    virtual void Slot2() = 0;
    virtual void Slot3() = 0;
    virtual void Slot4() = 0;
    virtual void Slot5() = 0;
    virtual void Slot6() = 0;
    virtual float *Value() = 0;             // 7
    int m_n04;                              // +0x04
    int m_nKind;                            // +0x08
};

// The first sub-object or controller of obj of a class (as Submarine.cpp).   // FITTED helper
__forceinline sRuntimeInstance *SubFind(sObject *obj, unsigned int id)
{
    if (obj) {
        sRuntimeInstance *c;
        for (c = obj->subObjects; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
        for (c = (sRuntimeInstance *)obj->_unk_0xa0; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
        for (c = obj->controllers; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
    }
    return 0;
}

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
        t->m_n04[1] = (int)&s_bSimTubeFree;
        t->m_n20[0] = 0;
        t->m_n04[4] = 0;
        t->m_n04[3] = 0;
        t->m_n04[2] = 0;
        for (int k = 0; k < 2; k++) {
            sObject *o = SimFindNamed((sObject *)target, (&t->m_p18)[k]);
            (&t->m_p18)[k] = 0;
            (&t->m_p18)[k] = (char *)(o ? SimDoorCtl(o) : 0);
            if ((&t->m_p18)[k]) {
                ((sController *)(&t->m_p18)[k])->Reset();
                ((sController *)(&t->m_p18)[k])->self = 0;
                ((sController *)(&t->m_p18)[k])->running = false;
            }
            if (k) {
                new CSimAttached((sObject *)this, (CSimAttached **)&t->m_n20[0], o, 1);
                ((CSimAttached *)t->m_n20[0])->running = false;
            } else {
                if (o) {
#define GEO_F(o, k)    (*(float *)((char *)(o)->geometry + (k)))      // our view: the geometry's box
                    SimSet3(&TUBE_F(t, 0x0C), (GEO_F(o, 0x7C) + GEO_F(o, 0x70)) * 0.5f,
                        (GEO_F(o, 0x80) + GEO_F(o, 0x74)) * 0.5f, GEO_F(o, 0x78));
                    SimXform(&TUBE_F(t, 0x0C), o->local);
                }
                if (t->m_p18)
                    t->m_n04[1] = (int)&((sController *)t->m_p18)->running;
            }
        }
        int type = (int)t->m_pTorpedo;
        if (type >= 0 && type < 11)
            LoadTube(t, g_apSimTorpedoes[type]);
        else {
            t->m_n20[1] = 0;
            t->m_pTorpedo = 0;
        }
        t->m_n20[2] = 0;
        t->m_n20[4] = 0;
        t->m_n20[5] = 0;
    }
    int n[4] = { m_Banks[0].m_n0, m_Banks[1].m_n0, m_Pairs[0].m_n0, m_Pairs[1].m_n0 };
    int *a[4] = { (int *)m_Banks[0].m_p4, (int *)m_Banks[1].m_p4, (int *)m_Pairs[0].m_p4, (int *)m_Pairs[1].m_p4 };
    float *tm[4] = { &BANK_F(&m_Banks[0], 0x08), &BANK_F(&m_Banks[1], 0x08), &BANK_F(&m_Banks[0], 0x0C),
                     &BANK_F(&m_Banks[1], 0x0C) };
    for (unsigned int k = 0; k < 4; k++) {
        *tm[k] *= 60.0f;
        if (m_pSettings && m_pSettings->m_bSwitch[11])
            *tm[k] *= 6.0f;
        for (int j = 0; j < n[k]; j++) {
            int ty = a[k][j];
            a[k][j] = ty >= 0 && ty < 11 ? (int)g_apSimTorpedoes[ty] : 0;
        }
    }
    float &fore = *(float *)&m_n124[4], &aft = *(float *)&m_n124[5];   // our views: the tube limits
    aft = 0;
    fore = 0;
    for (int j = 0; j < m_nTubes; j++) {     // (P9c: m_pTubes read only when there are tubes, as the original)
        STorpTube *u = &m_pTubes[j];
        if (TUBE_F(u, 0x14) > fore)
            fore = TUBE_F(u, 0x14) * 10.0f;
        else if (TUBE_F(u, 0x14) < aft)
            aft = TUBE_F(u, 0x14) * 10.0f;
    }
    fore += 3.5f;
    aft -= 3.5f;
    m_f144 = m_f144 > 0.5f ? m_f144 : 0.5f;
    sRuntimeInstance *gauges = SubFind((sObject *)m_pGame, 0x346F3CD1);
    CSimValueSrc *src = (CSimValueSrc *)SubFind(obj, 0x1D477B17);
    if (gauges && src) {
        for (int k = 0; k < src->IsValid(); k++) {
            char *q = src->m_p38 + k * 0x68;
            int kind = (*(CSimValueObj **)(q + 0x10))->m_nKind;
            if (kind >= 0x24 && kind <= 0x25)
                m_Banks[(*(CSimValueObj **)(q + 0x10))->Value()[2] < 0 ? 1 : 0].m_p14 = (float *)(q + 0x14);
        }
    }
    m_n148 = 0;
    if (!FindController(0, 0x2E7A6593, 0))
        return 1;
    m_ppSelf = (CSimAttached **)((char *)m_Link.m_pTarget + 0x494);
    if (m_ppSelf)
        *m_ppSelf = this;
    return 0;
}

// Errors returned by the slots: 1 no such tube, 2 loaded, 3 empty, 4 loading, 5 firing, 6 door
// open, 7 door shut, 8 no torpedo stored, 9 flooded, 11 bad index, 12 no room, 13 being loaded.

// FUNCTION: SH3SIM 0x10012660
int wpn_SubTorpedoSys::vf26(int side, int k)
{
    if (side >= 0 && side < 2 && k >= 0) {
        STorpPair *p = &m_Pairs[side];
        if (k < p->m_n0) {
            float *f = &((float *)p->m_p8)[k];
            if (*f == 0) {
                int room = 0;
                for (int j = 0; j < m_Banks[side].m_n0; j++)
                    if (!((int *)m_Banks[side].m_p4)[j])
                        room++;
                for (int i = 0; i < m_nTubes; i++) {
                    STorpTube *t = &m_pTubes[i];
                    if (TUBE_STERN(t) == side && TUBE_F(t, 0x28) != 0 && !TUBE_B(t, 0x2C))
                        room--;
                }
                if (room < 1)
                    return 12;
                *f = 1.0f;
                m_n148 |= 1;
            }
            return 0;
        }
    }
    return 11;
}

// FUNCTION: SH3SIM 0x10012770
int wpn_SubTorpedoSys::vf27(int side, int k)
{
    if (side < 0) {
        for (int i = 0; i < 2; i++)
            vf27(i, k);
    } else {
        if (side > 2)
            return 11;
        int n = m_Pairs[side].m_n0;
        float *f = (float *)m_Pairs[side].m_p8;
        if (k < 0) {
            for (int j = 0; j < n; j++)
                if (f[j] != 0)
                    vf27(side, j);
        } else if (k <= n) {
            if (f[k] != 0) {
                f[k] = 0;
                m_n148 |= 1;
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
        float s = TUBE_F(t, 0x14) >= 0 ? 1.0f : -1.0f;
        o->local.m[2][2] = s;
        o->local.m[0][0] = s;
        SimSet3(o->local.t, TUBE_F(t, 0x0C), TUBE_F(t, 0x10),
            TUBE_F(t, 0x14) - (STAB_SEL(o->geometry ? *(float *)((char *)o->geometry + 0x84) : (o->child && o->child->geometry ? *(float *)((char *)o->child->geometry + 0x84) : 0.0f), *(float *)((char *)o->geometry + 0x84)) + 0.1f) * s);   // SIM-115: root without geometry
        o->local.flag = true;
        t->m_n20[1] = (int)type;
        t->m_pTorpedo = (CSimController *)SimFindCtl(o, 0x2F39AE75, 0);
        STAB_DO(if (t->m_pTorpedo) t->m_pTorpedo->Stop()) STAB_ORIG(t->m_pTorpedo->Stop())   // SIM-115: no torpedo controller (empty tube)
    }
}

// FUNCTION: SH3SIM 0x10012900
void wpn_SubTorpedoSys::vf34(STorpTube *t, int type)
{
    if (type >= 11)
        return;
    TUBE_F(t, 0x28) = 0;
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
int wpn_SubTorpedoSys::vf28(int i, bool open)
{
    if (i >= 0 && i < m_nTubes) {
        STorpTube *t = &m_pTubes[i];
        if (open != TUBE_B(t, 0x04)) {
            int side = TUBE_STERN(t);
            if (!(m_bMaster && *(float *)m_Banks[side].m_p14 > 0.6f) && !TubeFlooded(i)) {
                if (open) {
                    if (TUBE_F(t, 0x28) != 0)
                        return 4;
                } else if (TUBE_F(t, 0x30) != 0)
                    return 5;
                TUBE_B(t, 0x04) = open;
                for (int k = 0; k < 2; k++)
                    if ((&t->m_p18)[k]) {
                        ((sController *)(&t->m_p18)[k])->speed = open ? 1.0f : -1.0f;
                        ((sController *)(&t->m_p18)[k])->running = true;
                    }
                if (m_bMaster && m_pNet)
                    m_pNet->Message(0x978, i, open);
                sVirtual *snd = *(sVirtual **)((char *)m_Link.m_pTarget + 0x340);
                if (snd)
                    snd->Message(open ? 1 : 2, 0, 0);
                if (!open && m_b141)
                    return vf30(i, -1);
                return 0;
            }
            return 9;
        }
        return 0;
    }
    return 1;
}

// FUNCTION: SH3SIM 0x10012af0
void wpn_SubTorpedoSys::vf29(bool on)
{
    if (m_b141 != on) {
        m_b141 = on;
        if (on)
            m_n148 |= 1;
    }
}

// FUNCTION: SH3SIM 0x10012b10
int wpn_SubTorpedoSys::vf30(int i, int k)
{
    if (i < 0 || i >= m_nTubes)
        return 1;
    STorpTube *t = &m_pTubes[i];
    if (TUBE_B(t, 0x04))
        return 6;
    if (t->m_pTorpedo) {
        if (TUBE_F(t, 0x28) == 0)
            return 2;
        if (TUBE_B(t, 0x2C))
            return 4;
    } else {
        int side = TUBE_STERN(t);
        int n = m_Banks[side].m_n0;
        if (k >= n)
            return 11;
        amun_Torpedo **a = (amun_Torpedo **)m_Banks[side].m_p4;
        if (k < 0)
            for (k = n - 1; k >= 0 && !a[k]; k--)
                ;
        if (k < 0 || !a[k])
            return 8;
        LoadTube(t, a[k]);
        if (!m_b142)
            a[k] = 0;
    }
    TUBE_F(t, 0x28) = 1.0f - TUBE_F(t, 0x28);
    TUBE_B(t, 0x2C) = true;
    m_n148 |= 1;
    return 0;
}

// The tube's torpedo back into the first free storage place of the bank.   // FITTED
__forceinline void SimTubeStore(STorpTube *t, int n, int *a)
{
    for (int j = 0; j < n && t->m_pTorpedo; j++)
        if (!a[j]) {
            a[j] = t->m_n20[1];
            ((sRefTarget *)t->m_pTorpedo->target)->DeleteMe();
            t->m_n20[1] = 0;
            t->m_pTorpedo = 0;
        }
}

// FUNCTION: SH3SIM 0x10012c40
int wpn_SubTorpedoSys::vf31(int i)
{
    if (i < 0 || i >= m_nTubes)
        return 1;
    STorpTube *t = &m_pTubes[i];
    if (TUBE_B(t, 0x04))
        return 6;
    if (!t->m_pTorpedo)
        return 3;
    if (TUBE_F(t, 0x28) != 0 && !TUBE_B(t, 0x2C))
        return 13;
    int side = TUBE_STERN(t);
    int n = m_Banks[side].m_n0;
    int *a = (int *)m_Banks[side].m_p4;
    int room = 0;
    for (int j = 0; j < n; j++)
        if (!a[j])
            room++;
    for (int u = 0; u < m_nTubes; u++) {
        if (u != i) {
            STorpTube *o = &m_pTubes[u];
            if (TUBE_STERN(o) == side && TUBE_F(o, 0x28) != 0 && !TUBE_B(o, 0x2C))
                room--;
        }
    }
    if (room < 1)
        return 12;
    if ((TUBE_F(t, 0x28) = 1.0f - TUBE_F(t, 0x28)) != 0) {
        TUBE_B(t, 0x2C) = false;
        m_n148 |= 1;
    } else
        SimTubeStore(t, n, a);
    return 0;
}

// FUNCTION: SH3SIM 0x10012e10
int wpn_SubTorpedoSys::vf32(int i, bool aim)
{
    if (i >= 0 && i < m_nTubes) {
        STorpTube *t = &m_pTubes[i];
        int side = TUBE_STERN(t);
        if (!(m_bMaster && *(float *)m_Banks[side].m_p14 > 0.6f) && !TubeFlooded(i)) {
            if (t->m_pTorpedo && TUBE_F(t, 0x28) == 0) {
                if (TUBE_F(t, 0x30) != 0)
                    return 5;
                if (!TUBE_B(t, 0x04)) {
                    if (!m_b140)
                        return 7;
                    int r = vf28(i, true);
                    if (r)
                        return r;
                }
                if (aim) {
                    vf33();
                    ((amun_Torpedo *)t->m_pTorpedo)->m_vFC[0] = m_f11C;
                    ((amun_Torpedo *)t->m_pTorpedo)->m_fBC = m_f120;
                    ((amun_Torpedo *)t->m_pTorpedo)->m_fF4 = *(float *)&m_n124[TUBE_STERN(t)];
                    ((amun_Torpedo *)t->m_pTorpedo)->m_fF8 = *(float *)&m_n124[2 + TUBE_STERN(t)];
                }
                ((amun_Torpedo *)t->m_pTorpedo)->m_fF4 += TUBE_F(t, 0x34);
                ((amun_Torpedo *)t->m_pTorpedo)->m_Link.Set(m_Link.m_pTarget);
                sVirtual *snd = *(sVirtual **)((char *)m_Link.m_pTarget + 0x344);
                char *at;
                if (snd && STAB_SEL(t->m_p1C && (at = (char *)((sController *)t->m_p1C)->target) != 0, (at = (char *)((sController *)t->m_p1C)->target) != 0))   // SIM-102: no external door
                    snd->Message(1, (unsigned int)(at - 0x38), (unsigned int)(at - 0x38));
                TUBE_F(t, 0x30) = 1.0f;
                m_n148 |= 2;
                return 0;
            }
            return 3;
        }
        return 9;
    }
    return 1;
}

// The torpedo data computer.  m_n10C (floats): the target's bearing, range, course and speed; m_f11C
// the torpedo's speed; m_n124: per side the gyro angle [0..1], the run time [2..3] and the
// fore/aft tube position used as the launch point [4..5] (set in Init).   // our names and views

// The time *t at which a torpedo from the origin at speed s meets a target at (x, y) moving with
// (vx, vy) (the smaller non-negative root), and the bearing to that point; 0 without a solution.
// FUNCTION: SH3SIM 0x10013050
float SimTdcIntercept(float *t, float x, float y, float vx, float vy, float s)   // our name
{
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
__declspec(noinline) void SimTdcSolve(float *p, wpn_SubTorpedoSys *w, float *t, float *ang)   // FITTED noinline
{
    float *f = (float *)w->m_n10C;
    float s = p[2] < 0 ? -1.0f : 1.0f;
    float T = 10.0f / w->m_f11C;
    *t = T;
    T += w->m_f144;
    float c = f[0] - f[2] - 3.1415925f;
    float vx = (float)sin(c) * s;          // (the original's order (sin * s) * f[3]: at 24-bit precision
    vx *= f[3];                            //  fsin * s rounds, so the order matters)
    float vy = (float)cos(c) * s;
    vy *= f[3];
    float *u = (float *)((char *)w->m_Link.m_pTarget + 0x2A0);
    float X = ((float)sin(f[0]) * f[1] - p[0]) * s + vx * T - u[0] * w->m_f144 * s;
    float Y = ((float)cos(f[0]) * f[1] - p[2]) * s + vy * T - u[2] * w->m_f144 * s - 10.0f;
    float k = 95.0f / w->m_f11C;
    float r = SimTdcIntercept(&T, X, Y, vx, vy, w->m_f11C);
    *ang = r;
    for (int n = 2; n; n--) {
        float g = *ang < 0 ? -1.0f : 1.0f;
        float a = g * *ang;
        *ang = a;
        T = k * a;
        float X4 = vx * T + (1.0f - (float)cos(a)) * g * 95.0f + X;
        float Y4 = vy * T + Y - (float)sin(a) * 95.0f;
        r = SimTdcIntercept(&T, X4, Y4, vx, vy, w->m_f11C);
        *ang = r;
    }
    *t = r * k + *t + T;
}

// FUNCTION: SH3SIM 0x10013000
void wpn_SubTorpedoSys::vf33()
{
    float p[3];
    p[0] = 0;
    p[1] = 0;
    for (int k = 0; k < 2; k++) {
        p[2] = *(float *)&m_n124[4 + k];
        SimTdcSolve(p, this, (float *)&m_n124[2 + k], (float *)&m_n124[k]);
    }
}
// Per bank: a tube being loaded or unloaded runs on (auto reload starts the empty tubes first);
// otherwise the most advanced external transfer.   // our name
// FUNCTION: SH3SIM 0x10013360
void wpn_SubTorpedoSys::Reload(float dt)
{
    m_n148 ^= 1;
    for (int side = 0; side < 2; side++) {
        if (!m_Banks[side].m_n18) {
            if (m_b141)
                for (int i = 0; i < m_nTubes; i++) {
                    STorpTube *t = &m_pTubes[i];
                    if (!t->m_pTorpedo && TUBE_STERN(t) == side)
                        vf30(i, -1);
                }
            for (int i = 0; i < m_nTubes && !m_Banks[side].m_n18; i++) {
                STorpTube *t = &m_pTubes[i];
                if (TUBE_F(t, 0x28) != 0 && TUBE_STERN(t) == side)
                    m_Banks[side].m_n18 = (int)t;
            }
        }
        if (m_Banks[side].m_n18) {
            m_n148 |= 1;
            STorpTube *t = (STorpTube *)m_Banks[side].m_n18;
            if (*(bool *)t->m_n04[1])
                continue;
            if (m_bMaster && *m_Banks[side].m_p14 > 0.6f)
                continue;
            float k = m_bMaster ? *m_Banks[side].m_p10 : 1.0f;
            if (k == 0)
                continue;
            float lt = BANK_F(&m_Banks[side], 0x08);
#ifdef SH3SIM_CP     // hsie.internal_reload: a paused reload does not store the new value (CPSim.cpp).  The option is
                     // tested here and the arithmetic stays here (F-CORE-02): off, or no interface, the original
                     // statement runs; on, the step stays on the x87 stack as in GWX's cave 0x1004d102, whose
                     // `<= 0` test is of the new value (st0) also while paused.
            bool paused = g_cpSim && g_cpSim->options->internalTorpedoReload && CPSimIntReloadPaused(this);
            if (paused ? TUBE_F(t, 0x28) - k * (lt > 0.0001 ? dt / lt : TUBE_F(t, 0x28)) <= 0 :
                (TUBE_F(t, 0x28) -= k * (lt > 0.0001 ? dt / lt : TUBE_F(t, 0x28))) <= 0) {
#else
            TUBE_F(t, 0x28) -= k * (lt > 0.0001 ? dt / lt : TUBE_F(t, 0x28));
            if (TUBE_F(t, 0x28) <= 0) {
#endif
                TUBE_F(t, 0x28) = 0;
                if (!TUBE_B(t, 0x2C))
                    SimTubeStore(t, m_Banks[side].m_n0, (int *)m_Banks[side].m_p4);
                m_Banks[side].m_n18 = 0;
            }
        } else {
            int best = -1;
            for (int j = 0; j < m_Pairs[side].m_n0; j++) {
#ifdef SH3SIM_CP     // hsie.external_reload: the held marker, the transfer state (CPSim.cpp)
                if (g_cpSim)
                    CPSimExtReloadSlot(&((float *)m_Pairs[side].m_p8)[j]);
#endif
                if (((float *)m_Pairs[side].m_p8)[j] != 0 && (best < 0 || ((float *)m_Pairs[side].m_p8)[j] < ((float *)m_Pairs[side].m_p8)[best]))
                    best = j;
            }
            if (best < 0)
                continue;
            m_n148 |= 1;
            if (*m_Banks[side].m_p14 > 0.5f)
                continue;
            float k = m_bMaster ? *m_Banks[side].m_p10 : 1.0f;
            if (k == 0)
                continue;
            float *f = &((float *)m_Pairs[side].m_p8)[best];
            float lt = BANK_F(&m_Banks[side], 0x0C);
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
                int n = m_Banks[side].m_n0; int *a = (int *)m_Banks[side].m_p4;
                for (int j = 0; j < n; j++)
                    if (!a[j]) {
                        a[j] = ((int *)m_Pairs[side].m_p4)[best];
                        ((int *)m_Pairs[side].m_p4)[best] = 0;
                    }
            }
        }
    }
}

// out = T.m * v + T.t (v may be out; as Torpedo.cpp).   // FITTED
inline void SimXform(float *out, Transform3D &T, float *v)
{
    float a = T.m[0][0] * v[0] + T.m[0][1] * v[1] + T.m[0][2] * v[2] + T.t[0];
    float b = T.m[1][0] * v[0] + T.m[1][1] * v[1] + T.m[1][2] * v[2] + T.t[1];
    out[2] = T.m[2][0] * v[0] + T.m[2][1] * v[1] + T.m[2][2] * v[2] + T.t[2];
    out[0] = a;
    out[1] = b;
}

// The tubes being fired: the torpedo is pushed out of the tube (the eject effect at the muzzle,
// the bank's 3 s interval), then released into the world with the boat's velocity.   // our name
// FUNCTION: SH3SIM 0x10013690
void wpn_SubTorpedoSys::Launch(float dt)
{
    m_n148 ^= 2;
    for (int i = 0; i < m_nTubes; i++) {
        STorpTube *t = &m_pTubes[i];
        if (TUBE_F(t, 0x30) == 0)
            continue;
        m_n148 |= 2;
        if (m_bMaster && *(bool *)t->m_n04[1])
            continue;
        sObject *o = (sObject *)t->m_pTorpedo->target;
        if (t->m_n20[4] == 0x3F800000) {     // 1.0f: the launch starts
            float *wait = &BANK_F(&m_Banks[TUBE_STERN(t)], 0x1C);
            if (*wait != 0)
                continue;
            o->ChangeParent((sObject *)target, false);
            o->refcount++;
            float s = TUBE_F(t, 0x14) < 0 ? -1.0f : 1.0f;
            ((amun_Torpedo *)t->m_pTorpedo)->m_v114[2] =
                (float)fabs((o->local.t[2] - TUBE_F(t, 0x14)) * s + STAB_SEL(o->geometry ? *(float *)((char *)o->geometry + 0x78) : (o->child && o->child->geometry ? *(float *)((char *)o->child->geometry + 0x78) : 0.0f), *(float *)((char *)o->geometry + 0x78))) / m_f144 * 2;   // SIM-115
            sObject *fx = (sObject *)m_n13C;
            if (fx) {
                float p[3] = { TUBE_F(t, 0x0C), TUBE_F(t, 0x10), TUBE_F(t, 0x14) + 0.04f };
                sObject *e = SimSpawn(fx, (sObject *)target, p);
                e->local.Init(true, false);
                float r = TUBE_F(t, 0x14) >= 0 ? 1.0f : -1.0f;
                e->local.m[2][2] = r;
                e->local.m[0][0] = r;
            }
            *wait = 3.0f;
            if (m_bMaster && m_pNet)
                m_pNet->Message(0x979, i, 0);
        }
        float f = TUBE_F(t, 0x30) - dt / m_f144;
        TUBE_F(t, 0x30) = f > 0 ? f : 0;
        float v[3] = { 0, 0, (1 - TUBE_F(t, 0x30)) * ((amun_Torpedo *)t->m_pTorpedo)->m_v114[2] * dt };
        SimXform(o->local.t, o->local, v);
        o->local.flag = true;
        if (TUBE_F(t, 0x30) != 0)
            continue;
        o->ChangeParent(((sObject *)target)->parent, true);
        o->UpdateMatrix(1);
        o->refcount--;
        t->m_pTorpedo->Reset();
        amun_Torpedo *tp = (amun_Torpedo *)t->m_pTorpedo;
        float *u = (float *)((char *)m_Link.m_pTarget + 0x2A0);
        tp->m_v114[0] = tp->m_v114[0] * 10.0f + u[0];
        tp->m_v114[1] = tp->m_v114[1] * 10.0f + u[1];
        tp->m_v114[2] = tp->m_v114[2] * 10.0f + u[2];
        if (m_bMaster && m_pNet)
            m_pNet->Message(0x97A, i, 0);
        t->m_pTorpedo = 0;
        vf28(i, false);
    }
}

// The interval timers of both banks run down; then the reload and the launches when pending
// (m_n148 bit 0: reload, bit 1: launch; no reload while the boat is ...+0x4BC).
// FUNCTION: SH3SIM 0x10013a00
void wpn_SubTorpedoSys::Update(float dt)
{
    if (BANK_F(&m_Banks[0], 0x1C) != 0 && (BANK_F(&m_Banks[0], 0x1C) -= dt) < 0)
        BANK_F(&m_Banks[0], 0x1C) = 0;
    if (BANK_F(&m_Banks[1], 0x1C) != 0 && (BANK_F(&m_Banks[1], 0x1C) -= dt) < 0)
        BANK_F(&m_Banks[1], 0x1C) = 0;
    if ((m_n148 & 1) && !*((bool *)m_Link.m_pTarget + 0x4BC))
        Reload(dt);
    if (m_n148 & 2)
        Launch(dt);
}

// FUNCTION: SH3SIM 0x10013ab0
int wpn_SubTorpedoSys::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == 0x13403E63) {
        m_b142 = p1 != 0;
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
// is declared (FITTED placement).  The tube views below are ours: +0x04 the door state, +0x14
// the side (< 0: stern), +0x24 the torpedo loading next, +0x28..+0x34 the reload state.
bool SimWriteInt(CMsgStream *s, unsigned int x);                        // 0x100255b0 (SimNetEx.cpp)
inline void SimSerFloats(CMsgStream *s, float *v, unsigned int n)        // FITTED (as SimNetEx.cpp)
{
    if (s->writing)
        SimWriteFloats(s, v, n);
    else
        SimReadFloats(s, v, n);
}

// The messenger's clock (IMessenger slot 7 returns the network time as a float).   // our view (as SimNet.cpp)
struct CSimClock
{
    virtual void v0(); virtual void v1(); virtual void v2(); virtual void v3();
    virtual void v4(); virtual void v5(); virtual void v6();
    virtual float GetTime();                                               // 7
};

// A torpedo type as an index into g_apSimTorpedoes (-1: none).   // FITTED
inline amun_Torpedo *SimTorpedoOf(int type)
{
    return type < 0 || type > 10 ? 0 : g_apSimTorpedoes[type];
}

// A tube door (an obj_Extensible-like controller) driven open or shut.   // FITTED
inline void SimRunDoor(char *door, bool open)
{
    sController *d = (sController *)door;
    d->speed = open ? 1.0f : -1.0f;
    d->running = true;
}

// FUNCTION: SH3SIM 0x1002b770
int CSimSubTorpedoNet::SendNetMessage(int msg, unsigned int p1, unsigned int p2)
{
    CSimMsg *m;
    if (msg == 0x978) {
        sOpenTubeMsg *o = new sOpenTubeMsg(false);
        *(char *)&o->m_b38 = (char)p1;     // A3-SIM-01: the tube index as a raw byte, as the original (0x1002b8a4 mov al,[esp+0x10] / mov [esi+0x38],al); (bool) sent 1 for tubes 3..6
        o->m_b39 = p2 != 0;
        m = o;
    } else if (msg == 0x979) {
        sFireTubeMsg *f = new sFireTubeMsg(false);
        *(char *)&f->m_b38 = (char)p1;     // A3-SIM-01 (0x1002b7fd)
        amun_Torpedo *t = (amun_Torpedo *)((wpn_SubTorpedoSys *)m_pCtl)->m_pTubes[(char)p1].m_pTorpedo;
        *(char *)&f->m_b39 = (char)t->m_nType;
        f->m_n3C = *(int *)&t->m_vFC[0];
        f->m_n40 = *(int *)&t->m_fBC;
        f->m_n44 = *(int *)&t->m_fF4;
        f->m_n48 = *(int *)&t->m_fF8;
        SSimID id = m_ID;
        SIDNet &to = f->m_To;
        to.id = id.id;
        to.machine = id.machine;
        GetDefaultMessenger()->Post(f, 0, 0);
        Send((sRefTarget *)t, 1, 0);
        return 1;
    } else if (msg == 0x97A) {
        sEndFireTubeMsg *e = new sEndFireTubeMsg(false);
        *(char *)&e->m_b38 = (char)p1;     // A3-SIM-01 (0x1002b7c2)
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
        STAB_RETV((signed char)o->m_b38 < 0 || (signed char)o->m_b38 >= w->m_nTubes, 1) *(bool *)&w->m_pTubes[(signed char)o->m_b38].m_n04[0] = o->m_b39;   // SIM-106: tube index from the peer
        STorpTube *t = &w->m_pTubes[(signed char)o->m_b38];
        if (t->m_p18)
            SimRunDoor(t->m_p18, o->m_b39);
        if (t->m_p1C)
            SimRunDoor(t->m_p1C, o->m_b39);
        return 1;
    }
    if (type == 0x979) {
        sFireTubeMsg *f = (sFireTubeMsg *)msg;
        STAB_RETV((signed char)f->m_b38 < 0 || (signed char)f->m_b38 >= w->m_nTubes, 1) STorpTube *t = &w->m_pTubes[(signed char)f->m_b38];   // SIM-106
        w->vf34(t, *(signed char *)&f->m_b39);
        STAB_RETV(!t->m_pTorpedo, 1) Send((sRefTarget *)t->m_pTorpedo, 1, 0);   // SIM-106: no torpedo of that type
        amun_Torpedo *tp = (amun_Torpedo *)t->m_pTorpedo;
        *(int *)&tp->m_vFC[0] = f->m_n3C;
        *(int *)&((amun_Torpedo *)t->m_pTorpedo)->m_fBC = f->m_n40;
        *(int *)&((amun_Torpedo *)t->m_pTorpedo)->m_fF4 = f->m_n44;
        *(int *)&((amun_Torpedo *)t->m_pTorpedo)->m_fF8 = f->m_n48;
        ((amun_Torpedo *)t->m_pTorpedo)->m_Link.Set(w->m_Link.m_pTarget);
        *(float *)&t->m_n20[4] = 1.0f;
        w->m_n148 |= 2;
        w->m_Banks[*(float *)&t->m_n04[4] < 0].m_n1C = 0;
        float dt = ((CSimClock *)GetDefaultMessenger())->GetTime() - f->m_TimePosted;
        if (dt > 0.0005f)
            w->Update(dt);
    } else if (type == 0x97A) {
        STAB_RETV((signed char)((sEndFireTubeMsg *)msg)->m_b38 < 0 || (signed char)((sEndFireTubeMsg *)msg)->m_b38 >= w->m_nTubes, 1)   // A3-REV-05: the peer's tube index, bounded as the 0x978 / 0x979 arms (SIM-106)
        STorpTube *t = &w->m_pTubes[(signed char)((sEndFireTubeMsg *)msg)->m_b38];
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
// Reading a stream that runs out (an original bug, reproduced; P9c): a value whose read fails is
// not set, and the original then uses what its variable held.  FITTED device for that: the tubes'
// type / count / next type, the banks' and reserves' loop index and the banks' tube index are ONE
// dword `u` in the stream argument's own slot (the original's [esp+0x3c]: at first the stream
// pointer, then the last of them read); the banks' and reserves' types are read into the tube
// counter `i` (its [esp+0x14]: the tube count, then the last type read); the aim vector and the
// door state persist across the tubes (their first values are stack garbage in both builds).
// FUNCTION: SH3SIM 0x1002bae0
void CSimSubTorpedoNet::SerializeState(CMsgStream *s0)
{
    CMsgStream *s = s0;
    int &u = *(int *)&s0;                           // FITTED (above)
    float v[3];
    unsigned char open;
    wpn_SubTorpedoSys *w = (wpn_SubTorpedoSys *)m_pCtl;
    SimSerByte(s, (unsigned char *)&w->m_b140);
    SimSerByte(s, (unsigned char *)&w->m_b141);
    SimSerByte(s, (unsigned char *)&w->m_b142);
    SimSerInt(s, &w->m_f144);
    int i;
    for (i = 0; i < w->m_nTubes; i++) {
        STorpTube *t = &w->m_pTubes[i];
        if (!s->writing) {
            SimSerIntI(s, &u);                      // the type
            w->vf34(t, u);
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
                    tp->m_v114[0] = v[0];
                    tp->m_v114[1] = v[1];
                    tp->m_v114[2] = v[2];
                }
            }
            SimSerByteI(s, &open);
            w->vf28(i, *(bool *)&open);
            for (int k = 0; k < 2; k++) {
                sController *d = (sController *)(&t->m_p18)[k];
                if (d)
                    d->Action(5.0f);
            }
            SimSerIntI(s, &u);                      // the next type
            t->m_n20[1] = (int)SimTorpedoOf(u);
        } else {
            int type = t->m_pTorpedo ? ((amun_Torpedo *)t->m_pTorpedo)->m_nType : -1;
            SimSerIntI(s, &type);
            if (t->m_pTorpedo) {
                int n = ((sObject *)t->m_pTorpedo->target)->refcount;
                SimSerIntI(s, &n);
                SimWriteFloats(s, ((amun_Torpedo *)t->m_pTorpedo)->m_v114, 3);
            }
            SimSerByteI(s, &t->m_n04[0]);
            int next = t->m_n20[1] ? ((amun_Torpedo *)t->m_n20[1])->m_nType : -1;
            SimSerIntI(s, &next);
        }
        SimSerIntI(s, &t->m_n20[2]);
        SimSerByteI(s, &t->m_n20[3]);
        SimSerIntI(s, &t->m_n20[4]);
        SimSerIntI(s, &t->m_n20[5]);
    }
    for (int b = 0; b < 2; b++) {
        STorpBank *k = &w->m_Banks[b];
        STAB_DO(if (!s->writing) { int n = k->m_n0; SimSerIntI(s, &n); for (int x = 0; x < n && (x < k->m_n0 || !s->error); x++) { SimSerIntI(s, &i); if (x < k->m_n0) ((amun_Torpedo **)k->m_p4)[x] = SimTorpedoOf(i); } if (n < k->m_n0) k->m_n0 = n; } else SimSerIntI(s, &k->m_n0)) STAB_ORIG(SimSerIntI(s, &k->m_n0))   // SIM-106: no more places than allocated; A2-SIM-03: past the places the count loop ends when the stream is in error (inside them 1.4b's stale reads, 0x1002c120-0x1002c1f6)
        for (u = STAB_SEL(s->writing ? 0 : k->m_n0, 0); u < k->m_n0; u++) {   // SIM-106: the fixed reader above
            if (!s->writing) {
                SimSerIntI(s, &i);
                ((amun_Torpedo **)k->m_p4)[u] = SimTorpedoOf(i);
            } else {
                amun_Torpedo *t = ((amun_Torpedo **)k->m_p4)[u];
                int type = t ? t->m_nType : -1;
                SimSerIntI(s, &type);
            }
        }
        if (!s->writing) {
            SimSerIntI(s, &u);                      // the tube being loaded
            k->m_n18 = STAB_SEL(u < 0 || u >= w->m_nTubes ? 0 : (int)&w->m_pTubes[u], u < 0 ? 0 : (int)&w->m_pTubes[u]);   // SIM-106
        } else {
            int idx;
            for (idx = w->m_nTubes - 1; idx >= 0; idx--)
                if (k->m_n18 == (int)&w->m_pTubes[idx])
                    break;
            SimSerIntI(s, &idx);
        }
        SimSerIntI(s, &k->m_n1C);
    }
    for (int p = 0; p < 2; p++) {
        STorpPair *r = &w->m_Pairs[p];
        STAB_DO(if (!s->writing) { int n = r->m_n0; SimSerIntI(s, &n); for (int x = 0; x < n && (x < r->m_n0 || !s->error); x++) { int y = x < r->m_n0 ? ((int *)r->m_p8)[x] : 0; SimSerIntI(s, &i); SimSerIntI(s, &y); if (x < r->m_n0) { ((amun_Torpedo **)r->m_p4)[x] = SimTorpedoOf(i); ((int *)r->m_p8)[x] = y; } } if (n < r->m_n0) r->m_n0 = n; } else SimSerIntI(s, &r->m_n0)) STAB_ORIG(SimSerIntI(s, &r->m_n0))   // SIM-106, A2-SIM-03 (past the places the count loop ends on s->error; a failed read keeps the old value as 1.4b)
        for (u = STAB_SEL(s->writing ? 0 : r->m_n0, 0); u < r->m_n0; u++) {   // SIM-106: the fixed reader above
            if (!s->writing) {
                SimSerIntI(s, &i);
                ((amun_Torpedo **)r->m_p4)[u] = SimTorpedoOf(i);
            } else {
                amun_Torpedo *t = ((amun_Torpedo **)r->m_p4)[u];
                int type = t ? t->m_nType : -1;
                SimSerIntI(s, &type);
            }
            SimSerIntI(s, &((int *)r->m_p8)[u]);
        }
    }
    SimSerIntI(s, &w->m_n10C[0]);
    SimSerIntI(s, &w->m_n10C[1]);
    SimSerIntI(s, &w->m_n10C[2]);
    SimSerIntI(s, &w->m_n10C[3]);
    SimSerIntI(s, &w->m_f11C);
    SimSerIntI(s, &w->m_f120);
    for (int a = 0; a < 3; a++)     // (P9c: pairs of floats, as the original: written by value through
        SimSerFloats(s, (float *)&w->m_n124[a * 2], 2);     // the FPU, a stream error ending the pair;
                                    // SimWriteFloats / SimReadFloats, which the original inlines here)
    SimSerIntI(s, &w->m_n148);
}
