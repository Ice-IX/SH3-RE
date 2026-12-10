// GameEventListener.h -- the game's event listener interface (vtable 0x523490): the second base of CGameInfo
// (gameinfo.h) and the base of the effects page (SH3/Pages/PageEffects.h).  EnvSim has its own copy for its DLL
// (EnvSim/GameEvents.h).
#ifndef GAME_GAMEEVENTLISTENER_H
#define GAME_GAMEEVENTLISTENER_H

class CGameEventListener
{
public:
    virtual ~CGameEventListener() {}
    virtual bool OnEvent(void *) { return false; }      // 0x4e1a10 (ICF)
    virtual bool OnEvent2(void *) { return false; }
    virtual bool OnEvent3(void *) { return false; }
};

#endif
