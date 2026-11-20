// Timers.cpp - the constructor and destructor of CTimers (EffectManagers.act, fourth object,
// 0x10004920-0x10004b5f; name not attested).  Evidence for a separate object: CTimers's own vtable
// (0x10006cc4, stored by these two functions; InteriorEffectsManager's member is a CInteriorTimers,
// vtable 0x10006648) and the second std::map<std::string, float> _Buynode/_Erase/erase(first, last)
// instances, placed between LightEffect and TextureChanger.  The virtual functions are in
// InteriorEffectsManager.cpp.
#include "StdAfx.h"
#include "EffectManagers.h"
#include "../Kernel/EngOperators.h"

// FUNCTION: EFFECTMANAGERS 0x10004b20
CTimers::CTimers()
{
}

// FUNCTION: EFFECTMANAGERS 0x10004ae0
CTimers::~CTimers()
{
}

// STL members of this object (bound by sh3match):
// FUNCTION: EFFECTMANAGERS 0x10004920
// _Tree<map<string, float>>::_Buynode()
// FUNCTION: EFFECTMANAGERS 0x100049d0
// _Tree<map<string, float>>::_Erase
// FUNCTION: EFFECTMANAGERS 0x10004a20
// _Tree<map<string, float>>::erase(first, last)
