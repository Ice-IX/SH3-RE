// GuiDials.h -- the gui dials manager (Gui/Dials.cpp, sh3.exe 0x4a1080-0x4a29bf, ctor 0x4a28b0):
// declaration shared with the users of g_pGuiDials (SH3 pages, PeriscopeView.cpp,
// sh3commands MisCmd).  Dials.h (which defines member functions) includes it.
#pragma once

struct sObject;
struct sRuntimeInstance;
class CDial;

struct CGuiDials {
    sObject* m_root;                // +0x00 the game sim
    sRuntimeInstance* m_sub;          // +0x04
    CDial* m_dials;                 // +0x08
    int m_count;                    // +0x0c
    float m_values[64];             // +0x10
    int m_extra[12];                // +0x110 the interior-light variables (SH3Controllers' SelfColor::SetVariables)
    float m_stopwatch;                    // +0x140
    bool m_stopwatchOn;                     // +0x144

    CGuiDials(sObject* root);
    ~CGuiDials();
    bool Toggle();
    void Reset(unsigned int pageID);
    void Action(float dt);
    void Load();
    void Update(float dt, unsigned int pageID, bool running);
};
extern CGuiDials* g_pGuiDials;                                  // 0x5543dc
