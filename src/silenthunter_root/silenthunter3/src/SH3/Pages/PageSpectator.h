// PageSpectator.h -- "Page Spectator" (id 0x55000000).  Part of sh3.exe: the overlay page of a
// multiplayer spectator; while open, the "Spectator" command context is active, and input
// event 0 toggles the mouse cursor.
#pragma once
#include "menucontrols.h"

class CPageSpectator : public MenuPage {
public:
    CPageSpectator(MenuItem* parent, const char* name);
    virtual ~CPageSpectator() {}
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void ResetAlpha();
    virtual void Refresh();
};
