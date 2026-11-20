// PageNetClassament.h -- "Page net classament" (id 0x2e000000): the players' totals of a
// multiplayer mission.  Part of sh3.exe.
#pragma once
#include "menucontrols.h"

class CNetClassModel;
class CPageNetClassament : public MenuPage {
public:
    CPageNetClassament(MenuItem* parent, const char* name);
    virtual ~CPageNetClassament();
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    virtual void Action(float dt);   // ICF-folded into 0x486a30 (CPageNetLogin::Action): vftable slot 9

    CNetClassModel* m_model;    // +0x108  the players' totals (list box 0x2e000040)
};
