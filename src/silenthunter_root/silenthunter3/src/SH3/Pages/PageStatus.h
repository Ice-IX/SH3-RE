// PageStatus.h -- "Page status" (id 0x2a000000): a one-line status text group (sh3.exe).
// CGame caches it (m_page2a); setting a text shows the group, Close hides it again.
// Note (as in sh3.exe): SetStatusText points the item at the buffer before copying into it.
#pragma once
#include "PagesG_ext.h"

class CPageStatus : public MenuGroup {
public:
    CPageStatus(MenuItem* parent, const char* name);
    virtual void Action(float dt);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    virtual void SetStatusText(const char* text);   // [31]
    virtual void SetStatusTextID(int id);           // [32]
    virtual void Close();                           // [33]

    char m_text[0x400];     // +0xec
    MenuItem* m_textItem;   // +0x4ec  child 0x2a000003
};
