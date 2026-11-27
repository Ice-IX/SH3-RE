// MessageNetImpl.h - globals shared by the DLL's objects (private to MessageNet.dll).
// Defined in MessageNet.cpp (.bss 0x1000a0cc-0x1000a0df).
#ifndef MESSAGENET_MESSAGENETIMPL_H
#define MESSAGENET_MESSAGENETIMPL_H

#include <map>

namespace MsgNet {

typedef std::map<unsigned short, IObjectCreator *> CCreatorMap;

// Owners of the two default objects: zero-initialised (no constructor), released by the
// CRT at exit (the atexit thunks 0x100062e0 / 0x100062c0).
struct CDefaultIDManager
{
    TIDManager<IBaseObject> *m_p;
    ~CDefaultIDManager() { IIDManager::I_ReleaseIDManager((IIDManager *)m_p); }
};

struct CDefaultMessenger
{
    IMessenger *m_p;
    ~CDefaultMessenger() { STAB_ORIG(delete m_p) }   // MP-21: with the fixes on the messenger is left to the process exit (its queued messages belong to modules already detached); every TU that includes this header includes Stability.h first
};

extern CCreatorMap       g_creators;          // IObjectCreator registry
extern CDefaultIDManager g_defIDManager;      // GetDefaultIDManager
extern CDefaultMessenger g_defMessenger;      // GetDefaultMessenger

} // namespace MsgNet

#endif // MESSAGENET_MESSAGENETIMPL_H
