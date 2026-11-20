// PageEffects.h -- the "Page Effects" menu page (id 0x02000000): screen fades and the
// reaction to game events (explosions near the camera).  Names reconstructed.  sh3.exe.
#pragma once
#include "menucontrols.h"         // ../Menubase/ via /I

#ifndef SH3_CGAMEEVENTLISTENER_DEFINED
#define SH3_CGAMEEVENTLISTENER_DEFINED
// Game event listener (vtable 0x523490; also the second base of game/gameinfo.h's CGameInfo,
// where the same class is declared).
class CGameEventListener
{
public:
    virtual ~CGameEventListener() {}
    virtual bool OnEvent(void *) { return false; }      // 0x4e1a10 (ICF)
    virtual bool OnEvent2(void *) { return false; }
    virtual bool OnEvent3(void *) { return false; }
};
#endif

class CPageEffects : public MenuPage, public CGameEventListener {
public:
    CPageEffects(MenuItem* parent, const char* name);
    virtual ~CPageEffects() {} virtual void Draw(void* cam);   // == the shared `ret 4` (0x516bd0) (ICF)
    virtual void Action(float dt);
    virtual void Refresh();   // PageEffects.cpp (out of line: emission order, fableL12)
    //
    //
    //
    //
    //
    //
    virtual void OnOpen();
    virtual void OnClose();
    virtual bool OnEvent(void* ev);
    void StartFade(int from, int to, float time)
    {
        if (!(m_timer > 0.0f)) {
            m_timer = time;
            m_duration = time;
            m_from = from;
            m_to = to;
        }
    }

    float m_10c;                    // +0x10c  0.2
    float m_110;                    // +0x110  1.0  duration of the mode 1 -> 2 fade (s)
    float m_114;                    // +0x114  2.0  duration of the mode 2 -> 3 fade (s)
    float m_118;                    // +0x118  2.0  duration of the mode 4 decay (s)
    int m_mode;                     // +0x11c  effect sequence step (0: idle .. 4)
    int m_from;                     // +0x120  fade start colour (0xRRGGBBAA, -1: keep)
    int m_to;                       // +0x124  fade end colour
    float m_timer;                  // +0x128  seconds left of the current fade
    float m_duration;               // +0x12c  length of the current fade
    float m_130;                    // +0x130  seconds left of the mode 4 decay
    sController* m_ctl;             // +0x134  class 0x3420f55b of the player unit
    sController* m_138;             // +0x138  class 0x2fa942f6 of the simulation
    sController* m_camMgr;          // +0x13c  camera manager (0x2e3ddbb1)
    int m_target;                   // +0x140
};
