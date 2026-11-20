// PageComLobby.h -- "Page ComLobby" (id 0x2c000000): the Ubi.com session list.
// Part of sh3.exe.  Shown after the Ubi.com login (Page com main); lists the sessions the game
// service reports, sortable by ping, difficulty and game type, and lets the player create a
// session (on to Page net session settings) or join the selected one (on to Page NetSession).
#pragma once
#include "menucontrols.h"

#include "NetSettings.h"         // INetEventSink (vtable 0x51f630, OnNetEvent pure)

class CComLobbyModel;
class CPageComLobby : public MenuPage, public INetEventSink {
public:
    CPageComLobby(MenuItem* parent, const char* name);
    virtual ~CPageComLobby();
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void Action(float dt);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    virtual void RemapText(char** from);
    virtual void OnNetEvent(int a, int b, int c);

    MenuItem* m_create;         // +0x10c  0x2c000001 "create session" button
    MenuItem* m_join;           // +0x110  0x2c000002 "join" button
    MenuControl* m_refresh;     // +0x114  0x2c000009 "refresh list" button (disabled while refreshing)
    CComLobbyModel* m_model;    // +0x118  the session list (list box 0x2c000040)
    char m_header[0x80];        // +0x11c  list header text (0x2c000003)
    bool m_leave;               // +0x19c  leave the session on Refresh (cleared when going on to a
                                //         session page, so closing this page then keeps the login)
};
