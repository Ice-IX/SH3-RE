// PageCareerMenu.h -- "Page career menu" (id 0x04000000): the career hub with the date.
// Image: sh3.exe.  m_day / m_month / m_year are the date shown by the calendar animation.
#pragma once
#include "PagesC_ext.h"

void SaveCareer();                      // 0x4416c0 (career utilities TU)
void LoadPlayerSubmarine(bool);         // 0x444e80 (career utilities TU)

class CPageCareerMenu : public MenuPage {
public:
    CPageCareerMenu(MenuItem* parent, const char* name);
    virtual ~CPageCareerMenu() {}
    virtual int Message(int msg, unsigned int id, unsigned int p);
    virtual void Action(float dt);
    virtual void ResetAlpha();          // 0x4516c0, pending
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    void SyncDate();

    MenuStatBmpArray* m_items[6];   // +0x108  0x4000001..0x4000006
    MenuItem* m_dayItem;            // +0x120  0x400000d
    MenuItem* m_yearItem;           // +0x124  0x400000e
    MenuItem* m_monthItem;          // +0x128  0x400000f
    MenuItem* m_weekdayItem;        // +0x12c  0x4000010
    char m_text[0x200];             // +0x130  0x400000a
    char m_dayText[100];            // +0x330
    char m_yearText[100];           // +0x394
    char m_monthText[100];          // +0x3f8
    char m_weekdayText[100];        // +0x45c
    MenuItem* m_pageName;           // +0x4c0  0x4000008  "CAREER MENU"; looked up only
    MenuItem* m_descItem;           // +0x4c4  0x400000a  Name=Desc, shows m_text
    MenuItem* m_back;               // +0x4c8  0x400000b
    MenuItem* m_highlight;          // +0x4cc  0x400000c
    int m_day;                      // +0x4d0
    int m_month;                    // +0x4d4
    int m_year;                     // +0x4d8
    float m_timer;                  // +0x4dc
};
