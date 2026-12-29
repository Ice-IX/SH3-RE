// IListModel.h -- the list model a CListModelCtl shows (Menu/ListModelCtl.h): the first seven
// slots of SH3/Pages/ListModel.h's TListModel<T>, which derives from it.  No code of its own.
#pragma once

struct IListModel {
    virtual int GetRowCount() = 0;                              // [0]
    virtual const char* GetRowText(int i) = 0;                  // [1]
    virtual int GetKey(int index) = 0;                          // [2]
    virtual void Rebuild() = 0;                                 // [3]
    virtual int GetSelection() = 0;                             // [4]
    virtual void SetSelection(int i) = 0;                       // [5]
    virtual int GetVersion() = 0;                               // [6]
};
