// GroupComStatus.h -- "Group com status" (id 0x3c000000): the Ubi.com session status line.
// Part of sh3.exe.  While the Ubi.com game service is busy it spins an animated icon and offers a
// cancel button (which, after a confirmation, cancels the pending request and logs out).
#pragma once
#include "menucontrols.h"

class CGroupComStatus : public MenuGroup {
public:
    CGroupComStatus(MenuItem* parent, const char* name);
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void Action(float dt);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();

    MenuItem* m_spinner;    // +0xec  0x3c000001 busy icon (a "Stat bmp array", class 0x407: its m_angle turns 5.5 rad per second)
    MenuItem* m_cancel;     // +0xf0  0x3c000002 cancel button
};
