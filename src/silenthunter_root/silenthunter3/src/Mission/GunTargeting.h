// GunTargeting.h -- the deck / AA gun targeting of the player's boat (CGunTargeting, 0x30 bytes, created by
// CSubTargeting; MisUnits.cpp) and the boat's weapon stations controller it aims through.  Part of sh3.exe (Mission).
#ifndef MISSION_GUNTARGETING_H
#define MISSION_GUNTARGETING_H

#include "../Kernel/Kernel.h"   // sAutoPointer, sRuntimeInstance

class SonarCtl;                 // SH3Sound: the boat's hydrophone controller (0x387fddf8)
struct CWeaponCtl;              // MisFight.h: a gun's controller
struct sUnitContact;            // MisContacts.h
class CUnit;

// The boat's weapon stations controller (0x3b180ecd; CrewAI.cpp's SWeaponSystem).
struct SWeaponStations {        // the boat's weapon stations controller
    char _w00[0x40];
    sAutoPointer m_guns[10];    // +40
    bool m_bManned[10];         // +1f8
    char _w202[0x22c - 0x202];
    float m_fReload[10];        // +22c
};

class CGunTargeting {
public:
    SonarCtl* m_pSonar;         // +00
    SWeaponStations* m_pStations;   // +04
    int m_nGun;                 // +08 deck gun index or -1
    int m_nAAGun;               // +0c AA gun index or -1
    bool m_bActive;             // +10
    CUnit* m_pTarget;           // +14
    sUnitContact* m_pContact;   // +18 the target's contact
    sUnitContact* m_pReportContact; // +1c the contact RadioReports' FormatContactReport reports (the sonar /
                                //     hydrophone target reports 0x1337 / 0x1338): the sonar man's target, set by
                                //     CrewAI's CSpeedTask::Execute (sh3.exe 0x4c3ceb), cleared when it is lost
    int m_nClass;               // +20 0 unknown, 1 submarine, 2 surface ship
    float m_fElevate;           // +24
    float m_fRate;              // +28
    float m_fHydrophoneVolume;  // +2c 1.0, 0.9 after the first target (SoundCmd keeps it in 0.8..1.0 and sends it as
                                //     SNDMSG_HYDROPHONE_VOLUME; Dials shows it)

    CGunTargeting(sRuntimeInstance* boat);
    CWeaponCtl* GetGun(int i)
    {
        if (i == -1)
            return 0;
        return (CWeaponCtl*)m_pStations->m_guns[i].Get();
    }
    bool IsActive();
    void SetActive(bool active);
    float GetElevation(bool* busy);
    void Order(float cmd);
    void SetElevate(float e);
    void Aim(float arg);
    void NextClass();
    void ReportTarget();
    int IsReloaded();
    bool IsAAGunManned();
    bool IsGunManned();
    void SelectGuns();
    void UpdateTarget();
    void Update(float arg);
};

#endif // MISSION_GUNTARGETING_H
