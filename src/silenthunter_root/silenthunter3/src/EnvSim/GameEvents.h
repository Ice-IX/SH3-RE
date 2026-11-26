// GameEvents.h - the game's hit-event interface as EnvSim.act sees it (name not attested; the
// interface is sh3.exe's CGameEventListener, game/gameinfo.h).
#ifndef ENVSIM_GAMEEVENTS_H
#define ENVSIM_GAMEEVENTS_H
#include "EnvSim.h"

// The game's event listener interface (sh3.exe game/gameinfo.h; vftable 0x100199c4).
class CGameEventListener
{
public:
    virtual ~CGameEventListener() {}
    virtual bool OnEvent(void *) { return false; }
    virtual bool OnEvent2(void *) { return false; } virtual bool OnEvent3(void *) { return false; }   // 4 slots, as the original's vftable (0x100199f8: dtor, OnEvent, OnEvent2, OnEvent3); without OnEvent3 a slot-3 dispatch ran the next vftable's deleting destructor (in-game crash 2026-11-26)
};
// What the controller of class 0x36261551 answers to message 0x95BC8D4.
struct IGameEventSource
{
    virtual void vf0();
    virtual void AddListener(CGameEventListener *l);
    virtual void RemoveListener(CGameEventListener *l);
};
// The emitter found above the hit object (class 0x368B14FE).
struct SEffectEmitter { char _pad[0x2c]; float m_fLevel; };
// A hit event (fields read by VisualDamage/VisualDamageManager).
struct SHitEvent
{
    char     _pad00[0x24];
    float    m_vDir[3];             // +0x24
    char     _pad30[0x3c - 0x30];
    sObject *m_pTarget;             // +0x3C  the object hit
    char     _pad40[0x44 - 0x40];
    sObject *m_pSource;             // +0x44  the projectile
};

#endif
