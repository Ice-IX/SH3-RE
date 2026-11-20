// PageNetFinal.h -- "Page net final" (id 0x54000000).  Part of sh3.exe: the box shown in a
// multiplayer game when the mission has ended for the local player, with "continue" and "quit".
#pragma once
#include "menucontrols.h"

class CPageNetFinal : public MenuPage {
public:
    CPageNetFinal(MenuItem* parent, const char* name);
    virtual ~CPageNetFinal() {} virtual void Action(float dt);   // ICF-folded into 0x486a30 (CPageNetLogin::Action): vftable slot 9
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();

    MenuItem* m_continue;   // +0x108  0x54000001
    MenuItem* m_quit;       // +0x10c  0x54000002
};
