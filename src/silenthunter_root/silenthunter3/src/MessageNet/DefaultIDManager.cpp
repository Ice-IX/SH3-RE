// DefaultIDManager.cpp - the default ID manager (a TIDManager<IBaseObject>) and the
// exported SIDNet comparison/reset.  MessageNet.dll 0x10005940-0x10005aba: a separate object
// linked after Message.obj.  In Message.obj these functions would be compiled before the
// end-of-object phase; the original has them after GetDefaultMessenger (the last function
// of Message.obj's last end sweep), and its TIDManager vftable follows CMessenger's in
// .rdata.  This TU is one of the two "extra" C++ objects of the Rich header.
// The default ID manager is what the game uses unless it installs its own: 0x1000 initial
// slots, no current world (0xFF), one world (SimData.dll also creates and releases ID
// managers through IIDManager's protected statics, IMessageNet.h).
#include "StdAfx.h"
#include "../Stability/Stability.h"
#include "MessageNetImpl.h"
#include "IDManager.h"
namespace MsgNet {

// The default manager's constructor, specialised here (before its only user) so that
// GetDefaultIDManager is compiled in place, ahead of the class's template instances.
template <> inline TIDManager<IBaseObject>::TIDManager(unsigned int tableSize, unsigned char crtWorld,
                                                         unsigned int numWorlds)
    : CIDManager(tableSize, crtWorld, numWorlds)
{
}

// FUNCTION: MESSAGENET 0x10005940
TIDManager<IBaseObject> *GetDefaultIDManager()
{
    if (!g_defIDManager.m_p)
        g_defIDManager.m_p = new TIDManager<IBaseObject>(0x1000, 0xFF, 1);
    return g_defIDManager.m_p;
}

// FUNCTION: MESSAGENET 0x10005990
TIDManager<IBaseObject> *ChangeDefaultIDManager(TIDManager<IBaseObject> *m)
{
    TIDManager<IBaseObject> *old = g_defIDManager.m_p;
    g_defIDManager.m_p = m;
    return old;
}

// FUNCTION: MESSAGENET 0x100059a0
bool SIDNet::operator==(SIDNet const &other) const
{
    return id == other.id && machine == other.machine;
}

// FUNCTION: MESSAGENET 0x100059d0
void SIDNet::SetNil()
{
    id = 0xFFFF;
    machine = 0xFF;
}

} // namespace MsgNet
