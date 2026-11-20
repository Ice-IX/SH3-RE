// PageNetLobby.h -- "Page NetLobby" (id 0x51000000): the list of LAN sessions.
// Part of sh3.exe.  The LAN counterpart of Page ComLobby: create a session (Page net session
// settings) or join the selected one (password sessions through Page net login).
#pragma once
#include "menucontrols.h"

#include "NetSettings.h"         // INetEventSink (vtable 0x51f630, OnNetEvent pure)

class CNetLobbyModel;
class CPageNetLobby : public MenuPage, public INetEventSink {
public:
    CPageNetLobby(MenuItem* parent, const char* name);
    virtual ~CPageNetLobby();
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void Action(float dt);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    virtual void RemapText(char** from);
    virtual void OnNetEvent(int a, int b, int c);

    MenuItem* m_create;         // +0x10c  0x51000001 "create session" button
    MenuItem* m_join;           // +0x110  0x51000002 "join" button
    CNetLobbyModel* m_model;    // +0x114  the session list (list box 0x51000040)
    char m_header[0x80];        // +0x118  list header text (0x51000003)
    int m_status;               // +0x198  last session state
    bool m_leave;               // +0x19c  leave the session on Refresh
};
