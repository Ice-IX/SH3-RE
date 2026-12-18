// MisCmd.h -- mission command handler: contact reports, radio reports and
// the automatic weather / speed announcements.
#ifndef SH3COMMANDS_MISCMD_H
#define SH3COMMANDS_MISCMD_H

#include "../SH3Commands.h"
#include "MisCmd_decls.h"

class MisCmd : public InOutCmd
{
public:
    enum { CLASS_ID = 0x9fda3927 };

    MisCmd(sRuntimeInstance **list);   // defined in MisCmd.cpp

    INOUTCMD_ISKINDOF(MisCmd)
    virtual void Reset();
    virtual void Update();
    virtual void Execute(int cmd, intptr_t p1, intptr_t p2, intptr_t p3) { if (!(cmd & CMDF_CREW)) ExecuteCmd(cmd, p1, p2, p3); }

    int ExecuteCmd(int cmd, intptr_t p1, intptr_t p2, intptr_t p3);
    void CheckClosestContacts();
    void ReportContact(sUnitContact *contact, int category, int msg, int msgNone, bool shortForm, bool inKm);
    sUnitContact *FindNearestContact(unsigned int classMask, bool (*filter)(int unitType));
    void AnnounceWeather(int index, float value, int msgDown, int msgUp, int msgRise, int msgRiseHigh);
    void CheckWeather();
    void CheckSpeed();
    void SendContactReport();
    void SendPatrolReport();

    float m_weather[4];     // +0x44 last announced fog / rain / visibility / wind
    float m_lastSpeed;      // +0x54
    float m_refSpeed;       // +0x58
    bool  m_unused_5c;      // +0x5C  set to false by Reset, never read (all modules; the class functions)
    int   m_quietFrames;    // +0x60 no announcements while > 0 (set by Reset)
};
DECLARE_INOUTCMD_CLASS(MisCmd)

#endif
