// SubTorpedoSys.h - SH3Sim's torpedo system of the submarine (wpn_SubTorpedoSys) and its tubes, moved out of
// SH3Sim/SubTorpedoSys.cpp (cleanup C5) for sh3.exe's torpedo orders.  The file name is ours.
#ifndef SIM_SUBTORPEDOSYS_H
#define SIM_SUBTORPEDOSYS_H
#include <stddef.h>   // intptr_t
#include <string.h>
#include "SimAttached.h"
class amun_Torpedo;   // Torpedo.h

#define SUBTORPEDOSYS_CLASSID   0x372026E5


// A torpedo type (0..10; -1 or 0 in an empty place) where a pointer will be: the .sim's "torpedo" properties
// (CCopyProp, 4 bytes at the start of the field) and the port page (CPageTorpedo::InitRoom) write the type into a
// tube's m_pTorpedo and into the storage places; Init turns it into the loaded torpedo / the type's prototype
// (g_apSimTorpedoes[type]).  The type is the low 32 bits of the field (all of it on x86; on x64 the property
// writes only those).   // our names (were (int) casts of the pointer fields, an x64 blocker: CLEANUP_WORKPLAN 6.13)
inline int TorpTypeOf(const void *field) { return (int)(intptr_t)field; }
inline amun_Torpedo *TorpTypeSlot(int type) { return (amun_Torpedo *)(intptr_t)type; }

// A tube (0x38 bytes on x86).
// The int views (m_nOpenWord, m_anPosBits, m_anLoadBits) are of the non-pointer fields the code zeroes, saves and compares as dwords.
struct STorpTube
{
    CSimController *m_pTorpedo;             // +0x00  the torpedo in the tube (an amun_Torpedo); before Init the initial type (TorpTypeOf)
    union {
        int    m_nOpenWord;
        struct {
            bool   m_bOpen;                 // +0x04  the door is open
            char   _05[3];
        };
    };
    bool  *m_pBlocked;                      // +0x08  -> a "blocked" flag (the door's controller running; s_bSimTubeFree without one)
    union {
        int    m_anPosBits[3];
        float  m_vPos[3];                   // +0x0C  the tube's position (m_vPos[2] < 0: a stern tube)
    };
    char  *m_pDoor, *m_pExtDoor;            // +0x18  "door", "ext_door" (props): the object names, after Init their door controllers (sController); owned by the original instance
    CSimAttached *m_pRoom;                  // +0x20  its compartment
    amun_Torpedo *m_pNext;                  // +0x24  the torpedo type it holds or loads
    union {
        int    m_anLoadBits[4];
        struct {
            float  m_fLoad;                 // +0x28  the load / unload progress (0 = done)
            bool   m_bLoading;              // +0x2C  loading (else unloading)
            char   _2d[3];
            float  m_fLaunch;               // +0x30  the launch progress (1 at the start, 0 = none)
            float  m_fGyro;                 // +0x34  the gyro offset added at the launch (the spread)
        };
    };
};

// A tube bank (bow, stern; 0x20 bytes).
// A torpedo room: m_nSlots/m_pStorage the storage places (torpedo prototypes, 0 = empty; torpedo types before Init,
// TorpTypeOf), then the load and transfer times, crew factor, damage value, the tube being loaded and the launch
// interval.
struct STorpBank
{
    int    m_nSlots;
    union { char *m_pStorage; amun_Torpedo **m_ppSlots; };   // +0x04  owned; "Storage" (the CListProp's block)
    union { int m_nLoadTimeBits; float m_fLoadTime; };            // +0x08
    union { int m_nTransferTimeBits; float m_fTransferTime; };        // +0x0C
    float *m_pCrew;                         // g_fSim108 (the crew factor)
    float *m_pDamage;                       // g_fSimNullRef (the room's damage)
    STorpTube *m_pLoadingTube;              // +0x18  the tube being loaded (0: none)
    union { int m_nLaunchWaitBits; float m_fLaunchWait; };         // +0x1C  the launch interval left
};

// 12 bytes.
// An external reserve: m_nPlaces places, m_pStorage the stored types (prototypes; types before Init, TorpTypeOf), m_pProgressBlock
// each place's transfer progress
// (1 = just started, counts down to 0 when the torpedo is inside).
struct STorpPair
{
    int    m_nPlaces;
    union { char *m_pStorage; amun_Torpedo **m_ppTypes; };   // +0x04  owned: the stored types; "Storage" (the CListProp's block)
    union { char *m_pProgressBlock; float *m_pfProgress; };  // +0x08  owned: each place's transfer progress (the block as allocated)
};

// vftable 0x10035ec0 (35 slots), 0x14c bytes.
class wpn_SubTorpedoSys : public CSimAttached
{
public:
    STorpTube *m_pTubes;                    // +0xAC  "Tubes"
    int        m_nTubes;                    // +0xB0
    STorpBank  m_Banks[2];                  // +0xB4  the fore [0] and aft [1] torpedo rooms
    STorpPair  m_Pairs[2];                  // +0xF4  the fore and aft external reserves (types, transfer progress)
    union {
        int    m_anTdcInBits[4];
        struct { float m_fBearing, m_fRange, m_fCourse, m_fSpeed; };   // +0x10C  TDC input: the target's bearing, range, course, speed
    };
    float      m_fTorpSpeed, m_fDepth;      // +0x11C  15.45, 4: TDC torpedo speed (m/s; 15.45 = 30 kt) and depth setting (m)
    union {
        int    m_anTdcOutBits[6];
        struct { float m_fGyro[2], m_fRunTime[2], m_fLimit[2]; };     // +0x124  TDC output per side: gyro angle, run time; the fore/aft launch points
    };
    sObject   *m_pEjectEffect;              // +0x13C  "eject_effect" prototype
    bool       m_bAutoOpen, m_bAutoReload, m_bUnlimited; // +0x140  "auto_open"; automatic reload; unlimited torpedoes
    float      m_fEjectTime;                // +0x144  1.2: "eject_time" (s)
    int        m_nPending;                  // +0x148  pending work: bit 0 reload/transfer, bit 1 launch

    wpn_SubTorpedoSys(sRuntimeInstance **list, sObject *owner) : CSimAttached(list, owner)
    {
        m_pTubes = 0;
        m_nTubes = 0;
        memset(m_Banks, 0, sizeof(m_Banks));
        m_Banks[1].m_pCrew = &g_fSim108;
        m_Banks[0].m_pCrew = &g_fSim108;
        m_Banks[1].m_pDamage = &g_fSimNullRef;
        m_Banks[0].m_pDamage = &g_fSimNullRef;
        memset(m_Pairs, 0, sizeof(m_Pairs));
        memset(m_anTdcInBits, 0, 0x30);
        m_bAutoOpen = true;
        m_bAutoReload = true;
        m_fTorpSpeed = 15.4499807f;
        m_fDepth = 4.0f;
        m_pEjectEffect = 0;
        m_bUnlimited = false;
        m_fEjectTime = 1.2f;
        m_nPending = 0;
    }
    wpn_SubTorpedoSys(wpn_SubTorpedoSys &other);                           // 0x10011d70
    virtual ~wpn_SubTorpedoSys();                                          // 0x10011f60, ??_G 0x10011d50
    // The tube's compartment is flooded (its damage value over 0.6).   // our name
    bool TubeFlooded(int i)                           // 0x10011490 (3 callers)
    {
        return m_bMaster && *m_pTubes[i].m_pRoom->m_pBoundDamage > 0.6f;
    }
    virtual unsigned int GetClassID() { return SUBTORPEDOSYS_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SUBTORPEDOSYS_CLASSID || CSimAttached::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);       // 0x10013ab0
    virtual sRuntimeInstance *Clone() { return new wpn_SubTorpedoSys(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x10012090
    virtual int Init();                                                    // 0x100120e0
    virtual void Update(float dt);                                         // 0x10013a00
    virtual void CreateNet();                                              // 0x100120a0
    virtual int StartTransfer(int side, int k);                                     // 26 0x10012660  start an external transfer
    virtual int StopTransfer(int side, int k);                                     // 0x10012770  stop one (k < 0: all)
    virtual int SetTubeDoor(int i, bool open);                                    // 0x10012950  the tube door
    virtual void SetAutoReload(bool on);                                            // 0x10012af0  automatic reload
    virtual int ReloadTube(int i, int k);                                        // 0x10012b10  load a tube (k < 0: the last stored)
    virtual int UnloadTube(int i);                                               // 0x10012c40  unload a tube
    virtual int FireTube(int i, bool aim);                                     // 0x10012e10  fire a tube
    virtual void SolveTDC();                                                   // 0x10013000
    virtual void SetTubeTorpedo(STorpTube *t, int type);                             // 34 0x10012900

    void LoadTube(STorpTube *t, amun_Torpedo *type);                       // 0x10012830
    void Reload(float dt);                                                 // 0x10013360
    void Launch(float dt);                                                 // 0x10013690
};

#endif // SIM_SUBTORPEDOSYS_H
