// PageSetPlayerName.h -- "Page SetPlayerName" (id 0x65000000): pick or type the career name.
// Image: sh3.exe.  m_names holds the career folder names shown in m_list.
#pragma once
#include "PagesC_ext.h"

class CPageSetPlayerName : public MenuPage {
public:
    CPageSetPlayerName(MenuItem* parent, const char* name);
    virtual ~CPageSetPlayerName() {}
    virtual int Message(int msg, unsigned int id, unsigned int p);   // 0x452a20
    virtual void ResetAlpha();                                       // 0x453150
    virtual void Refresh();     // == CPageSettingsMenu::Refresh (ICF, 0x451f30)
    virtual void SaveScrollOrigin();
    int ListCareers();

    MenuEditBox* m_name;        // +0x108   0x65000002
    MenuButton* m_10c;          // +0x10c   0x65000003
    MenuButton* m_110;          // +0x110   0x65000001
    bool m_nameEdited;          // +0x114  the name edit box was opened (0xaaaa0008)
    char _pad_115[3];
    MenuButton* m_118[2];       // +0x118   0x65000004, 0x65000005
    MenuListBox* m_list;        // +0x120   0x6500000a
    MenuButton* m_124;          // +0x124   0x6500000c
    char m_names[100][0x32];    // +0x128
    char m_oldName[0x34];       // +0x14b0
    MenuItem* m_back;           // +0x14e4  0x6500001c
    MenuItem* m_highlight;      // +0x14e8  0x6500001d
    MenuItem* m_14ec;           // +0x14ec  0x65000006
    char m_title[0x100];        // +0x14f0  "<rank>: <name>" (m_14ec's text)
};
