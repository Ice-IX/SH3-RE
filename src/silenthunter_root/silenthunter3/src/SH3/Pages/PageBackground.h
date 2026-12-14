// PageBackground.h -- "Page background" (id 0xf0000000, the menu background movie and its
// mask) and "Page foreground" (id 0x60000000).  sh3.exe.
// The background page sits under every menu page: the animated background movie
// (DATA/MOVIES/BACKGRND/back1.bik) and a full-screen mask bitmap over it.  Without a menu
// ini (g_bMenusFromIni false) the page creates both controls itself and deletes the movie when hidden.
#pragma once
#include "PagesC_ext.h"   // g_bMenusFromIni (MenuMovie.h no longer brings it)
#include "MenuMovie.h"

class CPageBackground : public MenuPage {
public:
    CPageBackground(MenuItem* parent, const char* name);
    virtual ~CPageBackground() {}
    virtual void Action(float dt);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    virtual void Back();

    CMenuMovie* m_movie;        // +0x108  0xf0000002
    MenuStaticBmp* m_mask;      // +0x10c  0xf0000001
};

class CPageForeground : public MenuPage {
public:
    CPageForeground(MenuItem* parent, const char* name);
    virtual ~CPageForeground() {}
    virtual void ResetAlpha();
    // In-class (vftable-only inline): emitted after the ctor and before ??_GCPageForeground, as in
    // the original (0x44af80, 0x44afc0, 0x44afe0).
    virtual void Refresh() { Show(false, 0.1f, true); MenuPage::Refresh(); }
    virtual void SaveScrollOrigin() {}
};
