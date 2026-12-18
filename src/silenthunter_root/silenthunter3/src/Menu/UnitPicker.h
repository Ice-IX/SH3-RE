// UnitPicker.h -- the unit picker of the 3D views (code in UnitPicker.cpp, sh3.exe 0x4a29c0-0x4a3200): the crew
// units with orders (CUnitList) and the crew-order controller under the mouse (CUnitPicker).
#ifndef MENU_UNITPICKER_H
#define MENU_UNITPICKER_H
#include "../Kernel/Kernel.h"

struct sController;

class CUnitList {
public:
    intptr_t m_units[6];            // +0x00 crew units (sRuntimeInstance*) with orders
    int m_sel;                      // +0x18
    CUnitList();
    ~CUnitList();
};
extern CUnitList* g_pUnitList;          // 0x5543e0

// The crew-order controller of a unit (FindOrderCtl(obj, CREW_ORDER_CTL)) is SH3Controllers' Focusable3DObj.
#include "../SH3Controllers/Focusable3DObj.h"

class CUnitPicker {
public:
    Focusable3DObj* m_selected;          // +0x00 object under the cursor this frame
    Focusable3DObj* m_hovered;                 // +0x04 hovered unit
    float m_timer;                  // +0x08 tooltip countdown [s], counts down from 3
    CUnitPicker();
    ~CUnitPicker();
    sController* PickAt(sCamera* cam, int x, int y);
    static void SetTarget(intptr_t unit);
    void Reset();
    void Update(float dt);
    bool IsSelectable(Focusable3DObj* u);
    bool IsDragging();
    void DrawName(void* cam, float x, float y, float w, float h);
    Focusable3DObj* Pick(sCamera* cam, int x, int y, bool flag);
    void DragTo(void* cam, Focusable3DObj* unit, int x, int y, bool button);
    void Draw(void* cam);
};
extern CUnitPicker* g_pUnitPicker;      // 0x5543e4

#endif
