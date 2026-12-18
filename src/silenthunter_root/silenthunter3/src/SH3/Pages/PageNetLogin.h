// PageNetLogin.h -- "Page net login" (id 0x56000000).  Part of sh3.exe: the password box shown
// when the player joins a password-protected session, from the LAN lobby (SetLogin, session
// Command 2) or from the Ubi.com lobby (SetJoin, Command 3).
#pragma once
#include "menucontrols.h"

struct CNetRequest;
class CPageNetLogin : public MenuPage {
public:
    CPageNetLogin(MenuItem* parent, const char* name);
    virtual ~CPageNetLogin();
    virtual intptr_t Message(int msg, uintptr_t a, uintptr_t b);
    virtual void Action(float dt);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();

    void SetLogin(char* session);
    void SetJoin(intptr_t id);

    MenuEditBox* m_password;    // +0x108  0x56000004 (masked)
    CNetRequest* m_login;      // +0x10c  pending LAN join request, or NULL
    CNetRequest* m_join;       // +0x110  pending Ubi.com join request, or NULL
};
