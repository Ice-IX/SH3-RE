// TubeSystem.h -- the player's torpedo tube system (CPlayerBoatCtl::m_pTubes, CTDC::m_pTubes): its tubes, the
// torpedo storage and the firing-solution fields ComputeFiringSolution (0x4b82c0, UnitUtils.cpp) fills.
#ifndef MISSION_TUBESYSTEM_H
#define MISSION_TUBESYSTEM_H

#include "Torpedo.h"           // CTorpedo, STorpWire, STube

struct STorpedoStorage {
    int m_nSlots;
    CTorpedo** m_ppSlots;
    char _r[0x20 - 8];
};

class CTubeSystem {
public:
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40(); virtual void _v44(); virtual void _v48(); virtual void _v4c();
    virtual void _v50(); virtual void _v54(); virtual void _v58(); virtual void _v5c();
    virtual void _v60(); virtual void _v64(); virtual void _v68(); virtual void _v6c();
    virtual void SetTubeSpeed(int tube, bool v);    // +70
    virtual void _v74(); virtual void _v78(); virtual void _v7c();
    virtual void _v80();
    virtual void Solve();                           // +84
    char _u04[0xac - 4];
    STube* m_pTubes;            // +ac
    int m_nTubes;               // +b0
    STorpedoStorage m_storage[2];   // +b4
    char _uf4[0x10c - 0xf4];
    float m_fBearing;           // +10c
    float m_fRange;             // +110
    float m_fAoB;               // +114
    float m_fSpeed;             // +118
    float m_fTorpSpeed;         // +11c
    float m_fMinRange;          // +120
    float m_fGyro;              // +124
    float m_fGyro2;             // +128
    float m_fF12c;              // +12c
    float m_fF130;              // +130
};

int ComputeFiringSolution(CTubeSystem* tubes, float bearing, float range, float aob, float speed,
                          float torpSpeed, float f84, float* gyro, float* gyro2);  // 0x4b82c0

#endif
