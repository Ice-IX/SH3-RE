// SonarStation.h -- the player's hydrophone / sonar station (CSonarStation, 0x30 bytes, created by CSubTargeting;
// MisUnits.cpp): the boat's hydrophone (CSensorData, type mask 8) and sonar (mask 4) sensors and the hydrophone's
// sound controller (SonarCtl).  Was CGunTargeting.  Part of sh3.exe (Mission).
#ifndef MISSION_SONARSTATION_H
#define MISSION_SONARSTATION_H

#include "../Kernel/Kernel.h"   // sAutoPointer, sRuntimeInstance

class SonarCtl;                 // SH3Sound: the boat's hydrophone controller (0x387fddf8)
class CSensorData;             // SH3Controllers/SensorData.h: a sensor
struct sUnitContact;            // MisContacts.h
class CUnit;

#include "../Sensors/SensorsCtl.h"   // CSensorsCtl: the boat's sensors controller (0x3b180ecd; was SWeaponStations)

class CSonarStation {
public:
    SonarCtl* m_pSonar;         // +00
    CSensorsCtl* m_pSensors;   // +04
    int m_nHydrophone;          // +08 the hydrophone's index in m_pSensors or -1
    int m_nSonar;               // +0c the sonar's index or -1
    bool m_bActive;             // +10
    CUnit* m_pTarget;           // +14
    sUnitContact* m_pContact;   // +18 the target's contact
    sUnitContact* m_pReportContact; // +1c the contact RadioReports' FormatContactReport reports (the sonar /
                                //     hydrophone target reports 0x1337 / 0x1338): the sonar man's target, set by
                                //     CrewAI's CSpeedTask::Execute (sh3.exe 0x4c3ceb), cleared when it is lost
    int m_nClass;               // +20 0 unknown, 1 submarine, 2 surface ship
    float m_fTurn;              // +24 the turn ordered (SetHydrophoneTurn; the sign is the direction)
    float m_fSweepPeriod;       // +28 the hydrophone's own SweepPeriod (a third of it while active)
    float m_fHydrophoneVolume;  // +2c 1.0, 0.9 after the first target (SoundCmd keeps it in 0.8..1.0 and sends it as
                                //     SNDMSG_HYDROPHONE_VOLUME; Dials shows it)

    CSonarStation(sRuntimeInstance* boat);
    CSensorData* GetSensor(int i)
    {
        if (i == -1)
            return 0;
        return (CSensorData*)m_pSensors->m_sensors[i].Get();
    }
    bool IsActive();
    void SetActive(bool active);
    float GetHydrophoneBearing(bool* busy);
    void SetHydrophoneTarget(float cmd);
    void SetHydrophoneTurn(float e);
    void TurnHydrophone(float arg);
    void NextClass();
    void ReportTarget();
    int IsHydrophoneDamaged();
    bool IsSonarOn();
    bool IsHydrophoneOn();
    void FindSensors();
    void UpdateTarget();
    void Update(float arg);
};

#endif // MISSION_SONARSTATION_H
