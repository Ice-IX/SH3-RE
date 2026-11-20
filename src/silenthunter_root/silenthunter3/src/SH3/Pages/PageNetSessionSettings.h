// PageNetSessionSettings.h -- "Page net session settings" (id 0x57000000).  Part of sh3.exe.
// The host's first setup page (from either lobby's "create"): session name and second text,
// maximum players, session type and the five session options (CNetSettings, NetSettings.h).
// Its OK button continues to the mission choice: Page net game settings (a mission from the
// list) or Page net mission settings (a generated mission).
#pragma once
#include "menucontrols.h"

class CPageNetSessionSettings : public MenuPage {
public:
    CPageNetSessionSettings(MenuItem* parent, const char* name);
    virtual ~CPageNetSessionSettings() {}
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void Action(float dt);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
};
