// SubTargeting.h -- the player's weapon / targeting object (MisContacts.cpp, MisTargeting.cpp; sh3.exe's
// g_pSubWeapon, 0x5546c4).  One declaration for every module of sh3.exe (cleanup C5; there were 14 partial copies).
#ifndef MISSION_SUBTARGETING_H
#define MISSION_SUBTARGETING_H

#include "TDC.h"

class CMisSelection;
class CZonesProps;
class CSonarStation;
class CRadarStation;
class CUnit;
class CTerrain;
struct sCamera;
struct sUnitContact;
class CMisUnitsConfig;

struct CSubTargeting {
    CTDC* m_pTDC;                   // +00 the torpedo data computer
    CMisSelection* m_pSelection;    // +04
    CMisUnitsConfig* m_pMission;    // +08 the mission logic (CGameSim::m_units)
    CTerrain* m_pScene;             // +0c the terrain (CGameSim::m_terrain)
    float m_fNoiseTimer;            // +10
    float m_fTDCTimer;              // +14
    int m_nDestroyed;               // +18 the mission's destroyed-unit count (m_destroyed.m_nCount; Update)
    float m_fSounding;              // +1c depth under the keel reported by SubCmd's ReportDepthUnderKeel (SetDepthOffset;
                                    //     negative until the depth dial (Dials.cpp, value 45) has counted up to it)
    CSonarStation* m_pSonarStation;         // +20 also the hydrophone's targets (SoundCmd)
    CRadarStation* m_pRadarStation;   // +24

    CSubTargeting(sRefTarget* player, sObject* scene, CMisUnitsConfig* mission, CTerrain* terrain);  // 0x4b4bd0: the game sim, its +0x7f8 (the player's boat)
    ~CSubTargeting();                                           // 0x4b4c20
    void Init(sRefTarget* player, sObject* scene);
    bool LockTDC();                                             // 0x4b4750
    void UpdateTDC(bool fire);                                  // 0x4b4c70
    CUnit* PickContact(sCamera* cam, bool track, bool normalize);
    sUnitContact* FindContactInView(sCamera* cam, bool normalize);  // 0x4b4530
    bool IsAreaVisible(sUnitContact* c, float range);
    void Update(float dt);
    CZonesProps* GetSelectionA();                               // 0x4b4100 the player boat's zones
    void* GetSelectionB();                                      // 0x4b4110
    sUnitContact* GetContact(int which, sUnitContact* from);    // 0x4b4130 (0 own, 1 last, 2 next, 3 previous)
    void* CycleTarget(void* current, bool backwards);           // 0x4b4430 (CameraCmd)
    int GetTubeCount() { return m_pTDC ? m_pTDC->GetTubeCount() : 0; }   // the pages' (inline)
    void SetDepthOffset(float d);                               // 0x4b49d0: m_fSounding = d
    void SetObservedBearing(float v);                           // 0x4b4510: m_pTDC->SetObservedBearing
    bool SetObsBearing(float v);                                // 0x4b4520: m_pTDC->SetObsBearing
};

extern CSubTargeting* g_pSubWeapon;     // 0x5546c4 (MisTargeting.cpp)

#endif
