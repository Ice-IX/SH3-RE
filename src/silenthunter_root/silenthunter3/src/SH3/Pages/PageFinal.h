// PageFinal.h -- the "Page final" menu page (mission results, 0x454e20-0x4565f0).
// Image: sh3.exe.  End of mission / patrol: results, docking and the career bookkeeping of the
// patrol end (see PageFinal.cpp).
#pragma once
#include "menucontrols.h"         // ../Menubase/ via /I
class CGameSim;

class CPageFinal : public MenuPage {
public:
    CPageFinal(MenuItem* parent, const char* name);
    virtual ~CPageFinal() {}
    virtual int Message(int msg, unsigned int id, unsigned int p);
    virtual void Action(float dt);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    void FormatStats(char* buf, CGameSim* sim, bool sunk, char* out);
    void FillResults();

    MenuItem* m_lines[2];           // +0x108  0x20000001..
    MenuItem* m_title;              // +0x110  0x20000005
    MenuItem* m_subtitle;           // +0x114  0x20000008
    MenuItem* m_buttons[2];         // +0x118  0x20000003..
    char m_text[2][0x2000];         // +0x120
    MenuItem* m_crewItem;           // +0x4120 0x20000020
    char m_crewText[0x200];         // +0x4124 crew text (0x20000020)
    MenuItem* m_resultText[2];      // +0x4324 0x27d50001..
    MenuItem* m_objectiveHeadings[2]; // +0x432c 0x20000006..  "Primary Objectives" / "Secondary Objectives"
    MenuItem* m_heading;            // +0x4334 0x20000010
    char m_results[2][0xc8];        // +0x4338
    int m_timeStopFrames;           // +0x44c8
    char m_button1Text[0x34];       // +0x44cc
};
