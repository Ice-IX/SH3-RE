// PageNetMissionSettings.h -- "Page net mission settings" (id 0x59000000): the settings of
// a randomly generated multiplayer mission (Mission's CMissionGenerator, embedded).  Part of
// sh3.exe.  Reached from Page net session settings when the session type is "generated".
#pragma once
#include "menucontrols.h"

#include "../../Mission/MissionGenerator.h"   // CMissionGenerator (embedded)

class CPageNetMissionSettings : public MenuPage {
public:
    CPageNetMissionSettings(MenuItem* parent, const char* name);
    virtual ~CPageNetMissionSettings() {}
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void Action(float dt);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    void FormatBriefing(CMissionGenerator* gen, char* out);

    CMissionGenerator m_gen;    // +0x108
    int m_generate;             // +0x1c4  0 idle; 1 requested (status text shown this frame);
                                //         2 generate now (blocking)
};
