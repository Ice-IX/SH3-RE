// RadarStation.h -- the player's radar station (CRadarStation, 0x34 bytes, created by CSubTargeting; CrewAI.cpp):
// works the boat's radar sensor (CSensorData, type mask 2) and its radar screen (CRadarView).  Was CWeaponStations.
// Part of sh3.exe (Mission).
#ifndef MISSION_RADARSTATION_H
#define MISSION_RADARSTATION_H

#include "../Kernel/Kernel.h"           // sObject, sController

struct CSensorsCtl;             // Sensors/SensorsCtl.h: the boat's sensors controller (0x3b180ecd)
class CRadarView;               // SH3Controllers/RadarView.h: the radar screen (0xb16688c7)
class CSensorData;              // SH3Controllers/SensorData.h: a sensor
struct IRadarFont;              // SH3Controllers/RadarView.h: the screen's font
struct sUnitContact;            // MisContacts.h
class CUnit;

class CRadarStation {
public:
    bool m_bStarted;                           // +00 the screen looked up (the first Update)
    sObject* m_pUnit;                          // +04
    CSensorsCtl* m_pSensors;                   // +08
    sController* m_pCtl;                       // +0c
    CUnit* m_pOwnUnit;                         // +10 the unit's CUnit (its ship controller's SSimFound::m_p)
    float m_fUnitHeading;                      // +14 its CUnit::m_fHeading (Update)
    float m_fObjHeading;                       // +18 the ship controller's heading (Update)
    float m_fNearest;                          // +1c the nearest contact's range (ScanContacts)
    CRadarView* m_pScreen;                     // +20 the radar screen
    IRadarFont* m_pFont;                       // +24 the screen's font (Update: SetFont); 0 from the ctor, SH3 Game.cpp
                                               //     stores menu font 15 here after creating the object
    float m_fDirection;                        // +28
    bool m_unused_2c;                          // +2c only set false (the constructor, Operate with the radar off); never read
    bool m_bAutoSweep;                         // +2d sweep on its own (else turned by SetDirection)
    int m_nRadar;                              // +30 the radar's index in m_pSensors (FindRadar)

    CRadarStation(sObject* unit);
    int FindRadar();
    bool IsRadarOn();
    bool IsAutoSweep();
    void ToggleRadar();
    void ToggleAutoSweep();
    void NextRadarRange();
    int GetRadarRange();
    float GetRadarBearing();
    float GetNearestContactRange();
    void SetDirection(float d);
    void SetRadarActive(bool single);
    bool IsRadarUsable();
    void Update(float dt);
    void Operate(float dt);
    void ScanContacts(float dt, CSensorData* radar);
    bool DetectContact(CSensorData* radar, sController* ctl, struct sUnitContact* c, CUnit* unit, float* bearing,
                        float* range);
};

#endif // MISSION_RADARSTATION_H
