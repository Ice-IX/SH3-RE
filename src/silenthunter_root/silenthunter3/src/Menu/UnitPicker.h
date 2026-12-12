// UnitPicker.h -- the unit picker of the 3D views (code in UnitPicker.cpp, sh3.exe 0x4a29c0-0x4a3200): the crew
// units with orders (CUnitList) and the crew-order controller under the mouse (CUnitPicker).
#ifndef MENU_UNITPICKER_H
#define MENU_UNITPICKER_H
#include "../Kernel/Kernel.h"

struct sController;

class CUnitList {
public:
    int m_units[6];                 // +0x00 crew units (sRuntimeInstance*) with orders
    int m_sel;                      // +0x18
    CUnitList();
    ~CUnitList();
};
extern CUnitList* g_pUnitList;          // 0x5543e0

// The crew-order controller of a unit (FindOrderCtl(obj, CREW_ORDER_CTL)).
struct CViewUnit {
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07();
    virtual void _v08(); virtual void _v09(); virtual void _v10(); virtual void _v11();
    virtual void _v12(); virtual void _v13(); virtual void _v14(); virtual void _v15();
    virtual float Project(void* cam, float* pt, int flags);     // slot 16 (+0x40)
    char _pad_04[0x2c - 0x04];
    int m_2c;                       // +0x2c
    char _pad_30[0x40 - 0x30];
    int m_nameID;                   // +0x40 string id
    char m_cmd[0x20];               // +0x44 command name
    int m_64;                       // +0x64
    bool m_68;                      // +0x68
    sObject* m_6c;                  // +0x6c
    int m_count;                    // +0x70
    int* m_list;                    // +0x74
};

class CUnitPicker {
public:
    CViewUnit* m_selected;          // +0x00 object under the cursor this frame
    CViewUnit* m_4;                 // +0x04 hovered unit
    float m_timer;                  // +0x08 tooltip countdown [s], counts down from 3
    CUnitPicker();
    ~CUnitPicker();
    sController* PickAt(sCamera* cam, int x, int y);
    static void SetTarget(int unit);
    void Reset();
    void Update(float dt);
    bool IsSelectable(CViewUnit* u);
    bool IsDragging();
    void DrawName(void* cam, float x, float y, float w, float h);
    CViewUnit* Pick(sCamera* cam, int x, int y, bool flag);
    void DragTo(void* cam, CViewUnit* unit, int x, int y, bool button);
    void Draw(void* cam);
};
extern CUnitPicker* g_pUnitPicker;      // 0x5543e4

#endif
