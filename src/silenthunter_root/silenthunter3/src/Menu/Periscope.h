// Periscope.h -- the periscope / UZO page base (PeriscopePage.cpp, 0x4ae050-0x4aed3f) and the
// view/keys helpers it owns (PeriscopeView.cpp, 0x4b0050..).  Same class layout and member
// names as SH3/Pages/PeriscopePage.h (worker F's declaration for the derived pages), plus
// the members this library calls.  View/keys member names are reconstructed.
#pragma once

#include "menucontrols.h"           // ../Menubase/ via /I

class CPeriscopePage;

struct CPeriscopeView {             // 0x204 bytes
    char _pad_00[0x88];
    float m_88;                     // +0x88
    char _pad_8c[0x204 - 0x8c];

    CPeriscopeView(CPeriscopePage* page);                       // 0x4b0050
    void SaveScrollOrigin();                                    // 0x4b01a0
    void Refresh();                                             // 0x4b05f0
    void OnOpen();                                              // 0x4b0630
    void OnClose();                                             // 0x4b0790
    bool ZoomOut();                                             // 0x4b0940
    void SetRecognition(bool on);                               // 0x4b0a80
    MenuItem* GetRecognitionItem();                             // 0x4b0c90
    void ResetAlpha();                                          // 0x4b0eb0
    bool ZoomIn();                                              // 0x4b1690
    bool CanZoomIn();                                           // 0x4b16e0
    bool CanRaise();                                            // 0x4b1710
    bool CanLower();                                            // 0x4b1930
    bool CanZoomOut();                                          // 0x4b1970
    void Draw(void* cam, float zoom, bool active);              // 0x4b1ff0
    void Action(float dt, bool active);                         // 0x4b2430
    void DrawZoom(void* cam, float zoom);                       // 0x4b2630
};

struct CPeriscopeKeys {             // 0x34 bytes
    int m_0;
    int m_mode;                     // +0x04
    char _pad_08[0x20 - 0x08];
    int m_keys[3];                  // +0x20  string ids
    char _pad_2c[0x34 - 0x2c];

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
    virtual int Message(int msg, unsigned int a, unsigned int b);           // 0x4aea50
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
    char m_114[8];                  // +0x114  zoom text ("X%g")
};
