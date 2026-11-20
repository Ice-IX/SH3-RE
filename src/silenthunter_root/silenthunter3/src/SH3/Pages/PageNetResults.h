// PageNetResults.h -- "Page net results" (id 0x2d000000): the units sunk by the players of a
// multiplayer mission.  Part of sh3.exe.  One row per sunk-unit record; the classament page
// (0x2e000000) shows the per-player totals of the same data.
#pragma once
#include "menucontrols.h"

class CNetResultsModel;
class CPageNetResults : public MenuPage {
public:
    CPageNetResults(MenuItem* parent, const char* name);
    virtual ~CPageNetResults();
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    virtual void Action(float dt);   // ICF-folded into 0x486a30 (CPageNetLogin::Action): vftable slot 9

    CNetResultsModel* m_model;  // +0x108  the sunk units (list box 0x2d000040)
};
