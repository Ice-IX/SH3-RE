// PageCampaign.h -- the "Page Campaign" menu page (id 0x18000000): the patrol briefing of
// the career (description, date, realism) with start / edit buttons.  Names reconstructed.
// Image: sh3.exe.
#pragma once
#include "menucontrols.h"         // ../Menubase/ via /I

class CPageCampaign : public MenuPage {
public:
    CPageCampaign(MenuItem* parent, const char* name);
    virtual ~CPageCampaign() {}
    virtual int Message(int msg, unsigned int id, unsigned int p);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    void UpdateDescription();
    void NewPatrol();

    MenuItem* m_backButton;         // +0x108  0x1800001c
    MenuItem* m_backHighlight;      // +0x10c  0x1800001d
    MenuItem* m_pageName;           // +0x110  0x18000008  "CAMPAIGN"; looked up only
    char m_descText[0x2710];        // +0x114
    MenuItem* m_start;              // +0x2824  0x18000002
    MenuItem* m_edit;               // +0x2828  0x18000007
    MenuItem* m_desc;               // +0x282c  0x18000003
    char _pad_2830[0x2c30 - 0x2830];
    MenuItem* m_realism;            // +0x2c30  0x18000001
    char m_realismText[0x34];       // +0x2c34
    MenuItem* m_realismButton;      // +0x2c68  0x18000004
    MenuItem* m_date;               // +0x2c6c  0x18000006
    char m_dateText[0x34];          // +0x2c70
};
