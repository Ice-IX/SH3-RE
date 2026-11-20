// PageNetMain.h -- "Page NetMain" (id 0x50000000): the multiplayer main menu.  Part of sh3.exe.
// Choices: LAN (a small group asks for the LAN name, then the LAN lobby) or Ubi.com (connects
// to the game service, then Page com main); back to the main menu.
#pragma once
#include "menucontrols.h"

class CPageNetMain : public MenuPage {
public:
    CPageNetMain(MenuItem* parent, const char* name);
    virtual ~CPageNetMain();
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void Action(float dt);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();

    MenuItem* m_buttons[3];     // +0x108  0x50000001 LAN, 0x50000003 Ubi.com, 0x5000001c back
    int m_connect;              // +0x114  Ubi.com connection: 0 idle, 1 start (status text shown
                                //         for one frame), 2 connect now (blocking call)
    bool m_shutdown;            // +0x118  shut the multiplayer session down when the page closes
    MenuItem* m_lanGroup;       // +0x11c  0x50010000 the LAN name group (edit box 0x50010004)
};
