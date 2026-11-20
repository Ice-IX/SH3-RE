// ListBinder.h -- a horizontal list box bound to a byte setting (fills it with string ids,
// selects *value, writes the selection back).  0x48 bytes; ctor 0x482460 and the vtable
// (0x5252c8) are in PageNetSession.cpp; PageNetSessionSettings also creates one.  sh3.exe.
// It is a controller attached to the list box: each Action syncs the selection to *m_value.
#pragma once
#include "menucontrols.h"

class CListBinder : public sController {
public:
    CListBinder(MenuHorizListBox* list, const int* strIDs, int count, char* value);
    virtual unsigned int GetClassID() { return 0x60c4bf53; }
    virtual bool IsKindOf(unsigned int id) { return id == 0x60c4bf53 || sController::IsKindOf(id); }
    virtual sRuntimeInstance* Clone() { return 0; }
    virtual sRuntimeClass* GetRuntimeClass() { return 0; }
    virtual void Action(float dt);

    int m_sel;                  // +0x40
    char* m_value;              // +0x44
};
