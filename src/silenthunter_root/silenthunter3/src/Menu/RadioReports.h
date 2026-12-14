// RadioReports.h -- the weather / radio reports object (RadioReports.cpp; CGame::m_radioReports, g_pRadioReports 0x55408c).
// One declaration for every module of sh3.exe (cleanup C5; there were 12 partial copies).  No data members.
#ifndef MENU_RADIOREPORTS_H
#define MENU_RADIOREPORTS_H

struct sUnitContact;
class CGameSim;
class CMission;
class CLogbook;
struct CDestroyedUnit;

class CRadioReports {
public:
    CRadioReports();                                            // 0x490810
    void OnMissionStart(CGameSim* sim);                         // 0x490b90
    void OnPatrolEnd(CGameSim* sim);                            // 0x490db0
    void SendPatrolReport(CGameSim* sim);                       // 0x491020
    void OnUnitKilled(CGameSim* sim, CMission* mission, CDestroyedUnit* unit);   // 0x4915d0
    void ShowRadioMessage(CGameSim* sim, CLogbook* log, char* text, bool sound, char* from, char* title);   // 0x4917d0
    bool AreRadioReportsOn();                                   // 0x491980
    bool HasPendingReport();                                    // 0x491a00
    void Update(CGameSim* sim);                                 // 0x491a60
    void Report();                                              // 0x491be0 (weather report)
    char* FormatContactReport(char* fmt, char* out, int* type, int* aspect, int* bearing,
                              bool repeat, bool keepSpeed);     // 0x491d00
    void AddContact(sUnitContact* c);                           // 0x491f70
    void PlayCrewSound(int id);                                 // 0x492800
    void SendContactReport(CGameSim* sim);                      // 0x492a30
};

extern CRadioReports* g_pRadioReports;                          // 0x55408c

#endif
