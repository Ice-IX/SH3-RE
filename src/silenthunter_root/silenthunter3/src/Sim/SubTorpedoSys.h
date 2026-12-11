// SubTorpedoSys.h - SH3Sim's torpedo system of the submarine (wpn_SubTorpedoSys) and its tubes, moved out of
// SH3Sim/SubTorpedoSys.cpp (cleanup C5) for sh3.exe's torpedo orders.  The file name is ours.
#ifndef SIM_SUBTORPEDOSYS_H
#define SIM_SUBTORPEDOSYS_H
#include <string.h>
#include "SimAttached.h"
class amun_Torpedo;   // Torpedo.h (not included: its Amun.h has a CUnit stand-in that sh3.exe's CUnit clashes with)

#define SUBTORPEDOSYS_CLASSID   0x372026E5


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

#endif // SIM_SUBTORPEDOSYS_H
