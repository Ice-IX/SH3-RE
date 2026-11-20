// MPMaster.h -- the multiplayer session object WinMain shuts down at exit (sh3.exe view).
// "Multiplayer.Master" is a runtime class (registered by a .act plugin); its instance
// answers sVirtual::Message(0xab0220ba) with a pointer to the session.  Slot names are
// guesses from the callers (the net pages; Pages/NetSettings.h has the INetGame and
// INetState interfaces of slots 12 and 15).
#pragma once

#include "../Kernel/Kernel.h"

struct INetGame;
struct INetState;
struct IMultiplayerSession {
    virtual void _v00();
    virtual void _v01();
    virtual void _v02();
    virtual void _v03();
    virtual void _v04();
    virtual void _v05();
    virtual void _v06();
    virtual void _v07();
    virtual void _v08();
    virtual sRuntimeInstance* GetLocal();   // slot 9 (+0x24)  the master's local object
    virtual short Connect(void* params);    // slot 10 (+0x28)  >= 0: ok
    virtual void Shutdown();        // slot 11 (+0x2c)
    virtual INetGame* GetGame();    // slot 12 (+0x30)  the Ubi.com game object
    virtual void _v13(); virtual void _v14();
    virtual INetState* GetState();  // slot 15 (+0x3c)  the game-state object
    virtual void _v16(); virtual void _v17(); virtual void _v18(); virtual void _v19();
    virtual void _v20(); virtual void _v21(); virtual void _v22(); virtual void _v23();
    virtual void _v24(); virtual void _v25(); virtual void _v26(); virtual void _v27();
    virtual void _v28(); virtual void _v29(); virtual void _v30();
    virtual int GetMode();          // slot 31 (+0x7c)  1 while a multiplayer game runs (time is shared)
    virtual void SetHost(int host); // slot 32 (+0x80)
};

// The session of the "Multiplayer.Master" runtime class (NULL in single player).
__forceinline IMultiplayerSession* GetMultiplayerMaster()
{
    sRuntimeClass* cls = sRuntimeClass::GetRuntimeClass("Multiplayer.Master");
    sRuntimeInstance* inst = cls ? cls->CreateInstance(NULL, 0, 0) : NULL;
    if (!inst) return NULL;
    return (IMultiplayerSession*)inst->Message(0xab0220ba, 0, 0);
}
