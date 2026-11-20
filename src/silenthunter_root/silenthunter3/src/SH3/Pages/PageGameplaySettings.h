// PageGameplaySettings.h -- "Page gameplay settings" (id 0x6e000000): the realism switches.
// sh3.exe.  One check box per realism switch of Utils.dll's GameplaySettings (0x6e020001 +
// index, 17 switches, order as in Utils/GameplaySettings.h), the realism percentage, four
// preset buttons (0x6e010001..4: LoadDefaultSettings) and a tooltip text per switch (strings
// 0x924 + index).  Locked switches (m_locked) are not focusable.  Back discards the edits
// (LoadCurrentSettings), accept (0x6e000020, with confirmation) saves them.
#pragma once
#include "PagesC_ext.h"

class CPageGameplaySettings : public MenuPage {
public:
    CPageGameplaySettings(MenuItem* parent, const char* name);
    virtual ~CPageGameplaySettings() {}
    virtual int Message(int msg, unsigned int id, unsigned int p);
    virtual void Action(float dt);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    void UpdateChecks();

    char m_realism[0x20];       // +0x108  "%d %%"
    MenuItem* m_highlight;      // +0x128  0x6e00001d
    MenuItem* m_back;           // +0x12c  0x6e00001c
};
