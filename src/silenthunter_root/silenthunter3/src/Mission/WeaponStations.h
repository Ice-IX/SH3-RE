// WeaponStations.h -- the player-side helper driving the boat's weapon stations (CWeaponStations, 0x34 bytes,
// created by CSubTargeting; MisFight.cpp).  Part of sh3.exe (Mission).
#ifndef MISSION_WEAPONSTATIONS_H
#define MISSION_WEAPONSTATIONS_H

#include "../Kernel/Kernel.h"           // sObject, sController

struct CSensorsCtl;             // Sensors/SensorsCtl.h: the boat's sensors controller (0x3b180ecd)
class CRadarView;               // SH3Controllers/RadarView.h: the radar screen (0xb16688c7)
class CSensorData;              // SH3Controllers/SensorData.h: a sensor
struct sUnitContact;            // MisContacts.h
class CUnit;

class CWeaponStations {
public:
    bool m_bBusy;                              // +00
    sObject* m_pUnit;                          // +04
    CSensorsCtl* m_pWeapons;                   // +08
    sController* m_pCtl;                       // +0c
    CUnit* m_pOwnUnit;                         // +10 the unit's CUnit (its ship controller's SSimFound::m_p)
    float m_fUnitHeading;                      // +14 its CUnit::m_fHeading (Update)
    float m_fObjHeading;                       // +18 the ship controller's heading (Update)
    float m_fBearing;                          // +1c
    CRadarView* m_pTurret;                     // +20 the radar screen
    int m_n24;                                 // +24 the turret's mode (Update: SetMode); 0 from the ctor, but SH3 Game.cpp
                                               //     stores menu font 15 here after creating the object
    float m_fDirection;                        // +28
    bool m_b2c;                                // +2c
    bool m_bAuto;                              // +2d
    int m_nSelected;                           // +30

    CWeaponStations(sObject* unit);
    int FindSelectedWeapon();
    bool IsSelectedWeaponManned();
    bool IsAuto();
    void ToggleSelectedWeaponManned();
    void ToggleAuto();
    void FireTurret();
    int GetTurretAmmo();
    float GetSelectedWeaponElevation();
    float GetTurretBearing();
    void SetDirection(float d);
    void SetSelectedWeaponFireMode(bool single);
    bool IsSelectedWeaponEnabled();
    void Update(float dt);
    void Aim(float dt);
    void TrackTargets(float dt, CSensorData* w);
    bool EvaluateTarget(CSensorData* w, sController* ctl, struct sUnitContact* c, CUnit* unit, float* bearing,
                        float* range);
};

#endif // MISSION_WEAPONSTATIONS_H
