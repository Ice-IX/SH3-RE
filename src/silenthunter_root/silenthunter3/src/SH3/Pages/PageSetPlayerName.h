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
    MenuButton* m_acceptButton; // +0x10c   0x65000003
    MenuButton* m_newProfileButton; // +0x110   0x65000001  "Enter new profile"
    bool m_nameEdited;          // +0x114  the name edit box was opened (0xaaaa0008)
    MenuButton* m_profileButtons[2]; // +0x118   0x65000004, 0x65000005  [1] "Delete profile" ([0]: string 155, empty)
    MenuListBox* m_list;        // +0x120   0x6500000a
    MenuButton* m_profilesListButton; // +0x124   0x6500000c  "Profiles list" (Name=Select profiles)
    char m_names[100][0x32];    // +0x128
    char m_oldName[0x34];       // +0x14b0
    MenuItem* m_back;           // +0x14e4  0x6500001c
    MenuItem* m_highlight;      // +0x14e8  0x6500001d
    MenuItem* m_titleText;      // +0x14ec  0x65000006
    char m_title[0x100];        // +0x14f0  "<rank>: <name>" (m_titleText's text)
};
