// ListModelCtl.h -- CListModelCtl (ListModelCtl.cpp, sh3.exe 0x4af200..): binds a menu list box
// to a list model.  Used by SH3/Pages/ListModel.h for the pages that create it.  Needs
// menucontrols.h first.
#pragma once

#include "IListModel.h"     // the list model it shows (SH3/Pages/ListModel.h TListModel<T>, slots 0-6)

#define LISTMODELCTL_CLASSID 0x6da2b783

// Binds a list box to a model (vtable 0x5299a8).
class CListModelCtl : public sController {
public:
    CListModelCtl(MenuListBox* list, IListModel* model);                // 0x4af200
    virtual ~CListModelCtl() {}
    virtual unsigned int GetClassID() { return LISTMODELCTL_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == LISTMODELCTL_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeInstance* Clone() { return 0; }
    virtual sRuntimeClass* GetRuntimeClass() { return 0; }
    virtual void Action(float dt);

    IListModel* m_model;        // +0x40
    int m_version;              // +0x44
};
