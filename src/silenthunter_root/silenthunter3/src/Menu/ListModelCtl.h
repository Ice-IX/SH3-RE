// ListModelCtl.h -- CListModelCtl (ListModelCtl.cpp, sh3.exe 0x4af200..): binds a menu list box
// to a list model.  Used by SH3/Pages/ListModel.h for the pages that create it.  Needs
// menucontrols.h first.
#pragma once

// The list model a CListModelCtl shows (SH3/Pages/ListModel.h TListModel<T>, slots 0-6).
struct IListModel {
    virtual int GetRowCount();                                  // [0]
    virtual const char* GetRowText(int i);                      // [1]
    virtual int GetKey(int index);                              // [2]
    virtual void Rebuild();                                     // [3]
    virtual int GetSelection();                                 // [4]
    virtual void SetSelection(int i);                           // [5]
    virtual int GetVersion();                                   // [6]
};

#define LISTMODELCTL_CLASSID 0x6da2b783

// Binds a list box to a model (vtable 0x5299a8).
class CListModelCtl : public sController {
public:
    CListModelCtl(MenuListBox* list, void* model);                      // 0x4af200
    virtual ~CListModelCtl() {}
    virtual unsigned int GetClassID() { return LISTMODELCTL_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == LISTMODELCTL_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeInstance* Clone() { return 0; }
    virtual sRuntimeClass* GetRuntimeClass() { return 0; }
    virtual void Action(float dt);

    IListModel* m_model;        // +0x40
    int m_version;              // +0x44
};
