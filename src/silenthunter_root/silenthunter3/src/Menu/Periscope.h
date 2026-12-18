// Periscope.h -- the periscope / UZO page base (PeriscopePage.cpp, 0x4ae050-0x4aed3f) and the
// view/keys helpers it owns (PeriscopeView.cpp, 0x4b0050..).  The one declaration of the
// class (SH3/Pages/PeriscopePage.h includes this file for the derived pages).
//  View/keys member names are reconstructed.
#pragma once

#include "menucontrols.h"           // ../Menubase/ via /I

class CPeriscopePage;
struct Quat;

// The periscope / UZO view helper owned by CPeriscopePage (0x204 bytes; code PeriscopeView.cpp).  The class itself,
// not a view of another class (the cleanup inventory's ...View row excludes its name).
struct CPeriscopeView {
    MenuItem* m_page;                   // +0x00  the CPeriscopePage
    float m_cx, m_hw, m_cy, m_hh;       // +0x04  viewport centre / half size
    int* m_lockState;                   // +0x14  &MenuStatBmpArray::m_current of button 0x80006 (its press posts command
                                        //        0x71 / 0x72 by it; Action sets it to g_pAimedContact != 0)
    int* m_tubeState[6];                // +0x18
    MenuItem* m_lampA[6];               // +0x30
    MenuItem* m_lampB[6];               // +0x48
    bool m_zoomDrag;                    // +0x60  dragging the zoom handle
    bool m_raiseDrag;                   // +0x61  dragging the raise/lower handle
    MenuItem* m_zoomHandle;             // +0x64
    MenuItem* m_raiseHandle;            // +0x68
    MenuItem* m_stadiButton;            // +0x6c  lit while the stadimeter drag runs (MenuStatBmpArray)
    MenuItem* m_watchButton;            // +0x70  lit while the stopwatch runs
    float m_dragY;                      // +0x74  mouse y at the previous drag step
    float m_dragStart;                  // +0x78  stadimeter line offset from the centre [px]
    float m_stadiAngle;                 // +0x7c  stadimeter angle [deg] (-1e10: none)
    float m_watchTime;                  // +0x80  speed measurement: stopwatch time [s] (-1e10: none)
    float m_watchBearing;               // +0x84  speed measurement: bearing at its start [deg]
    float m_tickScale;                  // +0x88  scale factor of the tick table
    int m_ticks[20];                    // +0x8c  pixel offsets of 1..20 degrees from the centre (m_ticks[4] = 5 deg, start of the stadimeter drag)
    char m_texts[7][0x20];              // +0xdc  the data texts: 0 target name, 1 range, 2 AoB, 3 speed, 4 mast height, 5 stadimeter angle, 6 stopwatch
    char m_digits[3][2];                // +0x1bc the three bearing digits
    int m_editing;                      // +0x1c4 value being edited: 0 none, 1 range, 2 AoB, 3 speed
    MenuItem* m_tubes[6];               // +0x1c8
    MenuItem* m_compass;                // +0x1e0
    bool m_bDayColor;                       // +0x1e4 the compass has its day colour (IsSunUp)
    MenuItem* m_nightOverlayA;          // +0x1e8 item id + 0x120000: Draw shows it at night (blended)
    MenuItem* m_nightOverlayB;          // +0x1ec item id + 0x130000: Draw shows it at night
    bool m_recogShown;                  // +0x1f0
    MenuItem* m_recogOff;               // +0x1f4 item id + 7: Action enables it while the recognition manual is not shown
    MenuItem* m_recog;                  // +0x1f8
    bool m_dialsLocked;                 // +0x1fc
    MenuItem* m_recogModeText;          // +0x200 item id + 0x400ff: text 0x7fc / 0x7fd by g_bRealismRecognition (ResetAlpha)

    CPeriscopeView(CPeriscopePage* page);                       // 0x4b0050
    void SaveScrollOrigin();                                    // 0x4b01a0
    void Refresh();                                             // 0x4b05f0
    void OnOpen();                                              // 0x4b0630
    void OnClose();                                             // 0x4b0790
    void UpdateTorpedoStates(float dt);
    void UpdateTubeLamps(float dt);
    void SelectTube(int tube);
    bool ZoomOut();                                             // 0x4b0940
    void UpdateTubeFocus();
    void SetRecognition(bool on);                               // 0x4b0a80
    void UpdateViewport(void* cam);
    void DrawCompass(void* cam, float angle, Quat* color);
    void SetColor(Quat* color);
    MenuItem* GetRecognitionItem();                             // 0x4b0c90
    void ResetAlpha();                                          // 0x4b0eb0
    void DrawTargetMarker(void* cam);
    void UpdateDisplay(float dt, bool active);
    bool ZoomIn();                                              // 0x4b1690
    bool CanZoomIn();                                           // 0x4b16e0
    bool CanRaise();                                            // 0x4b1710
    bool CanLower();                                            // 0x4b1930
    bool CanZoomOut();                                          // 0x4b1970
    void UpdateTicks(void* cam, float scale);
    void DrawScale(void* cam, Quat* color);
    void Draw(void* cam, float zoom, bool active);              // 0x4b1ff0
    void Action(float dt, bool active);                         // 0x4b2430
    void Update(void* cam);
    void DrawZoom(void* cam, float zoom);                       // 0x4b2630
};

// The torpedo tube keys / tube readiness bar (0x34 bytes).  As the code uses it: a gauge whose scale is
// the quadratic m_quadA x^2 + m_quadB x + m_quadC (fitted in SaveScrollOrigin from three points written in the
// gauge item's name), with two marks (m_bottomMark: bottom depth under the object, m_heightMark: the object's height)
// and a bar driven by the selected object's +0xb8 value; that fits a periscope mast's height gauge
// better than the tube names given here (inferred).
struct CPeriscopeKeys {
    MenuItem* m_page;                   // +0x00
    int m_mode;                         // +0x04  tube index
    intptr_t m_scale, m_bottomMark, m_heightMark; // +0x08  the gauge's scale item, its two marks (MenuItem*)
    int m_quadA, m_quadB, m_quadC;      // +0x14  the fitted quadratic (floats)
    int m_keys[3];                      // +0x20  string ids
    float m_barY;                       // +0x2c
    MenuItem* m_bar;                    // +0x30

    CPeriscopeKeys(CPeriscopePage* page);                       // 0x4b20e0
    void SaveScrollOrigin();                                    // 0x4b0ca0
    void Action(float dt);                                      // 0x4b2120
    void Draw(void* cam);                                       // 0x4b2340
    bool IsActive();                                            // 0x4b23e0
};

class CPeriscopePage : public MenuPage {
public:
    CPeriscopePage(MenuItem* parent, const char* name, unsigned int id);   // 0x4ae880
    virtual ~CPeriscopePage();                                              // 0x4ae920
    virtual intptr_t Message(int msg, uintptr_t a, uintptr_t b);           // 0x4aea50
    virtual void Action(float dt);                                          // 0x4ae9a0
    virtual void Draw(void* cam);                                           // 0x4ae140
    virtual void ResetAlpha();                                              // 0x4ae0c0
    virtual void Refresh();                                                 // 0x4ae960
    virtual void SaveScrollOrigin();                                        // 0x4ae050
    virtual void OnOpen();                                                  // 0x4ae100
    virtual void OnClose();                                                 // 0x4ae120
    virtual void DrawBack(void* cam);                                       // 0x4aec40 (slot 32)
    virtual void DrawView(void* cam, bool active);                          // 0x4ae730 (slot 33)

    void OnButton(unsigned int id);                                         // 0x4ae1b0
    void OnCommand(unsigned int id);                                        // 0x4ae600
    void UpdateActiveCursor();                                              // 0x4ae780
    void UpdateCursor();                                                    // 0x4ae800

    unsigned int m_id;              // +0x108
    CPeriscopeView* m_view;         // +0x10c
    CPeriscopeKeys* m_keys;         // +0x110
    char m_zoomText[8];             // +0x114  ("X%g")
};
