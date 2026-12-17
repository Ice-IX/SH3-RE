// PageEffects.h -- the "Page Effects" menu page (id 0x02000000): screen fades and the
// reaction to game events (explosions near the camera).  Names reconstructed.  sh3.exe.
#pragma once
#include "menucontrols.h"         // ../Menubase/ via /I

#include "../../SH3Collisions/Explosive.h"   // IExplosive (vtable 0x523490)

class CPageEffects : public MenuPage, public IExplosive {
public:
    CPageEffects(MenuItem* parent, const char* name);
    virtual ~CPageEffects() {} virtual void Draw(void* cam);   // == the shared `ret 4` (0x516bd0) (ICF)
    virtual void Action(float dt);
    virtual void Refresh();   // PageEffects.cpp
    virtual void OnOpen();
    virtual void OnClose();
    virtual bool OnHit(SRayHit* hit);
    void StartFade(int from, int to, float time)
    {
        if (!(m_timer > 0.0f)) {
            m_timer = time;
            m_duration = time;
            m_from = from;
            m_to = to;
        }
    }

    float m_unused_10c;             // +0x10c  0.2  set to 0.2 by the ctor, never read (OnHit's 0.2 is a literal)
    float m_fadeTime12;             // +0x110  1.0  duration of the mode 1 -> 2 fade (s)
    float m_fadeTime23;             // +0x114  2.0  duration of the mode 2 -> 3 fade (s)
    float m_decayTime;              // +0x118  2.0  duration of the mode 4 decay (s)
    int m_mode;                     // +0x11c  effect sequence step (0: idle .. 4)
    int m_from;                     // +0x120  fade start colour (0xRRGGBBAA, -1: keep)
    int m_to;                       // +0x124  fade end colour
    float m_timer;                  // +0x128  seconds left of the current fade
    float m_duration;               // +0x12c  length of the current fade
    float m_decayLeft;              // +0x130  seconds left of the mode 4 decay
    sController* m_ctl;             // +0x134  class 0x3420f55b of the player unit
    sController* m_pLevelCtl;       // +0x138  class 0x2fa942f6 of the simulation  (OnHit sends it the hit's effect level as message 0x67)
    sController* m_camMgr;          // +0x13c  camera manager (0x2e3ddbb1)
    int m_target;                   // +0x140
};
