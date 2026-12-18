#include "StdAfx.h"  // PageNavalAcademy.cpp -- the "Page Naval_Academy" menu page (0x466b70-0x467000).
// TU and class names reconstructed.  Image: sh3.exe.
// The naval academy menu (id 0x0b000000, from the main menu): five course buttons with the grade
// reached in each (menu string 0x582 + grade; 0 when the exam was never taken, i.e. its score
// g_AcademyResults[i] is -1.0).  A course button opens "Page Academy" (0x19000000) for it.
// Grades 1..4 come from the score against three limits per course (GetExamGrade); at career
// start ApplyAcademyBonus adds AcademyBonus renown once if any course has a score and its
// g_examPassed flag set (game/gameinfo.cpp).
#include "PagesE_ext.h"
#include "../../Stability/Stability.h"
#include "PageAcademy.h"   // CPageAcademy (0x19000000): m_pageName, the course title
class CPageNavalAcademy : public MenuPage {
public:
    CPageNavalAcademy(MenuItem* parent, const char* name);
    virtual ~CPageNavalAcademy() {} virtual void Refresh();   // == CPageSettingsMenu::Refresh (0x451f30) (ICF)
    virtual intptr_t Message(int msg, uintptr_t id, uintptr_t p);
    virtual void ResetAlpha();
    virtual void SaveScrollOrigin();
    void FillCourseNames();

    MenuItem* m_backButton;         // +0x108  0xb00001c
    MenuItem* m_backHighlight;      // +0x10c  0xb00001d
    MenuItem* m_pageName;           // +0x110  0xb000008  "NAVAL ACADEMY"; looked up only
    MenuButton* m_courses[5];       // +0x114  0xb000001..
    MenuItem* m_courseLabels[5];    // +0x128  0xb000016..
    MenuItem* m_title;              // +0x13c  0xb00000c
    char m_titleText[100];          // +0x140
    char m_courseNames[5][50];      // +0x1a4
};

// FUNCTION: SH3 0x00466b70
CPageNavalAcademy::CPageNavalAcademy(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x0b000000)
{
    m_escPage = 0x63000000;
    m_closeOnFadeOut = true;
}

// FUNCTION: SH3 0x00466bc0
void CPageNavalAcademy::SaveScrollOrigin()
{
    m_backButton = FindByID(0xb00001c, NULL, false);
    m_backHighlight = FindByID(0xb00001d, NULL, false);
    m_backHighlight->m_state = 0;
    m_pageName = FindByID(0xb000008, NULL, false);
    m_title = FindByID(0xb00000c, NULL, false);
    m_titleText[0] = 0;
    m_title->m_text = m_titleText;
    for (int i = 0; i < 5; i++) {
        m_courses[i] = (MenuButton*)FindByID(0xb000001 + i, NULL, false);
        m_courseLabels[i] = FindByID(0xb000016 + i, NULL, false);
        m_courseNames[i][0] = 0;
        m_courseLabels[i]->m_text = m_courseNames[i];
        m_courses[i]->m_hotKey = 13;
    }
    LinkMenuItemsV(6, true, m_courses[0], m_courses[1], m_courses[2], m_courses[3], m_courses[4], m_backButton);
    MenuGroup::SaveScrollOrigin();
}

// Scalar deleting destructor (the destructor is an empty inline one):
// FUNCTION: SH3 0x00466ce0 CPageNavalAcademy::`scalar deleting destructor'

// FUNCTION: SH3 0x00466d20
intptr_t CPageNavalAcademy::Message(int msg, uintptr_t id, uintptr_t p)
{
    TraceMenuMessage("NavalAcademy", msg, id, p);
    switch (msg) {
    case 0xaaaa0004:                    // BUTTON_RELEASED
        if (id - 0xb00001c == 0)        // back
            Open(0x63000000, 0);
        else {
            int course = id - 0xb000001;
            if (course >= 0 && course < 5) {
                MenuItem* it = ((CPageAcademy*)GetGameObject(0x19000000))->m_pageName;
                it->SetText(MenuStr(course + 0x546));
                Career()->m_examIdx = course;
                Open(0x19000000, 0);
            }
        }
        break;
    case 0xaaaa0002:                    // FOCUS_RECEIVED
        if (id - 0xb00001c == 0) {
            m_backHighlight->m_state = 1;
            float x, y;
            m_backButton->GetAbsPos(&x, &y);
            m_backHighlight->MoveTo(x - 2.0f, y + 2.0f, m_backButton->m_w + 4.0f, m_backButton->m_h + 4.0f, 0);
        } else if (id - 0xb000020 == 0)
            m_backHighlight->m_state = 0;
        else if (id - 0xb000021 == 0)
            m_backHighlight->m_state = 0;
        break;
    }
    return MenuGroup::Message(msg, id, p);
}

// FUNCTION: SH3 0x00466f00
void CPageNavalAcademy::FillCourseNames()
{
    for (int i = 0; i < 5; i++) {
        int score = *(int*)&g_AcademyResults[i] == 0xbf800000 ? 0 : Career()->GetExamGrade(i);
        STAB_DO(StabCopy(m_courseNames[i], MenuStr(score + 0x582) ? MenuStr(score + 0x582) : "", sizeof(m_courseNames[i]))) STAB_ORIG(strcpy(m_courseNames[i], MenuStr(score + 0x582)))   // SH3B-52: a grade string past the table (NULL); bounded to the 50-byte row
    }
}

// FUNCTION: SH3 0x00466f70
void CPageNavalAcademy::ResetAlpha()
{
    ((CPageFore*)FindGameObject(0x62000000))->m_title->m_state = 0;
    m_backHighlight->m_state = 0;
    int rank = g_PlayerRank + 0xa0;
    sprintf(m_titleText, "%s %s", g_MenuStrings.GetString(rank), g_PlayerName);
    FillCourseNames();
    MenuPage::ResetAlpha();
    Show(true, 0, true);
}

// Folded (ICF) with CPageSettingsMenu::Refresh (0x451f30): the vftable slot points there.
void CPageNavalAcademy::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.1f, true);
}
ENG_X64(MenuItem* CPageNavalAcademy_New(MenuItem* parent, const char* name) { return new(__FILE__, __LINE__) CPageNavalAcademy(parent, name); })   // D11: the x64 factory (MenuPages.h)
