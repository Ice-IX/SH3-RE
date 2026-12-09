// PageEventCamera.h -- "Page event camera" (id 0x23000000): the picture-in-picture view of
// the "EventCamera" runtime object (sh3.exe).  The view rectangle m_view is in fractions of the
// screen (x0, y0, x1, y1), taken from the layout item 0x23010001 (default 0.021, 0.059 ..
// 0.248, 0.28); Draw renders the scene a second time into it with the main camera's
// parameters temporarily changed.
#pragma once
#include "PagesC_ext.h"
#ifndef PAGEEVENTCAMERA_OPDEL
#define PAGEEVENTCAMERA_OPDEL      // PageEventCamera.cpp: a class operator delete (FITTED, emission order)
#endif

// The "EventCamera" runtime object (another library), seen through the slots used here.
struct IEventCamera {
    virtual void _v00(); virtual void _v01(); virtual void _v02();
    virtual int Message(int msg, int a, int b);     // [3]
    virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07();
    virtual void _v08();
    virtual void Action(float dt);                  // [9]
};

class CPageEventCamera : public MenuPage {
public:
    CPageEventCamera(MenuItem* parent, const char* name);
    virtual ~CPageEventCamera() {} virtual void Refresh();   // == CPageGuiEventCamera::Refresh (0x47ae50) (ICF)
    virtual int Message(int msg, unsigned int id, unsigned int p);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void ResetAlpha();
    virtual void SaveScrollOrigin();  PAGEEVENTCAMERA_OPDEL

    MenuItem* m_108;            // +0x108  0x23010000
    IEventCamera* m_camera;     // +0x10c
    int m_110;                  // +0x110
    float m_view[4];            // +0x114  viewport (fractions of the screen)
    bool m_debug;               // +0x124
    bool m_bMainView;           // +0x125  the event is shown in the main view (MenuCmd's "activate event cam"): the camera's post effect, no inset
    bool m_active;              // +0x126
    bool m_127;                 // +0x127
    bool m_128;                 // +0x128
};
