// PageFore.h -- the "Page fore" menu page (id 0x62000000, 0x4565f0-0x456910): the
// foreground title line of the menus, which types itself in from the right (sh3.exe).
#pragma once
#include "menucontrols.h"         // ../Menubase/ via /I

class CPageFore : public MenuPage {
public:
    CPageFore(MenuItem* parent, const char* name);
    virtual ~CPageFore() {}
    virtual int Message(int msg, unsigned int id, unsigned int p);
    virtual void Action(float dt);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    virtual void Back();

    MenuItem* m_title;              // +0x108  0x62000014
    int m_scroll;                   // +0x10c  characters scrolled in
};
