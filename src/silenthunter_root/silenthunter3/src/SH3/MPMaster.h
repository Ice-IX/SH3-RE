// MPMaster.h -- the multiplayer session object WinMain shuts down at exit.  "Multiplayer.Master" is a
// runtime class (registered by Multiplayer.act); its instance answers sVirtual::Message(0xab0220ba) with a
// pointer to the master, Multiplayer's IMaster (Multiplayer/Master.h): the client (slot 9), the ubi.com lobby
// (slots 10-12, IRemoteLobby.h), the current page (slot 15, IPage.h) and the mode (slots 31-32).
#pragma once

#include "../Kernel/Kernel.h"
#include "../Multiplayer/Master.h"   // IMaster

// The session of the "Multiplayer.Master" runtime class (NULL in single player).
inline IMaster* GetMultiplayerMaster()
{
    sRuntimeClass* cls = sRuntimeClass::GetRuntimeClass("Multiplayer.Master");
    sRuntimeInstance* inst = cls ? cls->CreateInstance(NULL, 0, 0) : NULL;
    if (!inst) return NULL;
    return (IMaster*)inst->Message(0xab0220ba, 0, 0);
}
