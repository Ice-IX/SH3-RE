// PageComMain.h -- "Page com main" (id 0x29000000): the Ubi.com login / account page.
// Part of sh3.exe.  Two forms on one page: the login form (name, password, "remember password")
// and the account form (name, password twice, e-mail) used both to create an account and to
// edit an existing one.  A successful login goes on to Page ComLobby.
#pragma once
#include "menucontrols.h"

// An Ubi.com account as the login/account forms edit it (0xa2 bytes).
struct CUbiAccount {
    CUbiAccount()
    {
        m_name[0] = 0;
        m_password[0] = 0;
        m_email[0] = 0;
    }
    char m_name[0x10];          // +0x00  account name, up to 15 characters
    char m_password[0x11];      // +0x10  up to 16 characters
    char m_email[0x81];         // +0x21  (account form only)
};

class CPageComMain : public MenuPage {
public:
    CPageComMain(MenuItem* parent, const char* name);
    virtual ~CPageComMain() {}
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void Action(float dt);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();

    void LoadSave(bool save);   // the remembered login in <data path>/user.dat
    bool Validate();            // checks the account form (name, password, e-mail rules)

    CUbiAccount m_acc;          // +0x108  login form (0x29020000)
    CUbiAccount m_newAcc;       // +0x1aa  create/edit account form (0x29010000)
    char m_confirm[0x11];       // +0x24c  password confirmation
    bool m_remember;            // +0x25d  [Ubi.Com] RememberPassword
    MenuItem* m_loginGroup;     // +0x260  0x29020000
    MenuItem* m_accountGroup;   // +0x264  0x29010000
    int m_state;                // +0x268  1 login form, 2 logging in, 3 create form, 4 creating,
                                //         6 logging in to edit, 7 edit form, 8 updating (5 is
                                //         accepted like 1 but never set in this TU)
    bool m_disconnect;          // +0x26c  log out / shut the session down when leaving
};
