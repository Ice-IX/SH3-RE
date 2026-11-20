// PageGuiReplay.h -- "Page Gui Replay" (id 0x5f000000), sh3.exe: the in-game page shown while
// a replay plays (multiplayer master mode 2): it holds the "Replay" command context.
#pragma once
#include "PagesG_ext.h"

class CPageGuiReplay : public MenuPage {
public:
    CPageGuiReplay(MenuItem* parent, const char* name);
    virtual ~CPageGuiReplay() {}
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void Action(float dt);   // == CPageFore::Action (ICF, 0x476980)
    virtual void Draw(void* cam);    // == CPageTDC::Draw (ICF, 0x47fab0)
};
