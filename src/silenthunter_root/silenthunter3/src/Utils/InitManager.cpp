// InitManager.cpp - IInit / IManagerInit: deferred initialisation of objects grouped by an
// id (Utils.dll 0x10001a50-0x10002799).  The manager is a std::multimap; the STL code
// (0x10001a80-0x10002310) is its template instantiation.
// Compiled with the precompiled header (/YuStdAfx.h, layouts/utils.py): logic_error::what then
// calls the imported basic_string::c_str (0x10001ac0), as in the original.
#include "StdAfx.h"
#include "../Kernel/Kernel.h"
#include <map>
#include "UtilsInterfaces.h"
#include "../Kernel/EngOperators.h"     // StdAfx.h defines KERNEL_DEFER_OPERATORS
#ifndef SH3_STL_PAD    // VC7.1: empty (VS2022: vs/shared/toolchain_check.h)
#define SH3_STL_PAD
#endif

// FUNCTION: UTILS 0x10001a50
IInit::~IInit()
{
}

// FUNCTION: UTILS 0x10001a70
IManagerInit::~IManagerInit()
{
}

// One registered object.
struct SInitInfo
{
    IInit *pObj;        // +0x10 in the tree node
    bool   bInitialized;   // +0x14  Init() has succeeded (cleared again by vf02)
    int    nTries;      // +0x18  failed Init() calls still allowed

    // The user-defined copy constructor gives the memberwise copy of _Node's constructor
    // (0x10001c90, 0x3d bytes) and defers it behind _Rrotate; Register builds the pair in place.
    SInitInfo(IInit *obj, int tries) : pObj(obj), bInitialized(false), nTries(tries) {}
    SInitInfo(const SInitInfo &o) : pObj(o.pObj), bInitialized(o.bInitialized), nTries(o.nTries) {}
};

typedef std::multimap<unsigned int, SInitInfo> InitMap;

class CManagerInit : public IManagerInit
{
public:
    InitMap m_map; SH3_STL_PAD      // +0x04

    ~CManagerInit() { vf03(true); }
    virtual bool Register(IInit *obj, unsigned int id, int tries);
    virtual bool vf01(unsigned int id);
    virtual bool vf02(unsigned int id);
    virtual void vf03(bool release);
};

// Initialises the group `id` in rounds: every object not yet initialised gets Init(); a
// failure costs one try, and the round repeats while a failed object has tries left.  This
// lets objects that depend on others of the group succeed in a later round (presumably the
// purpose).  Objects that run out of tries stay uninitialised; the result is always true.
// FUNCTION: UTILS 0x100023c0
bool CManagerInit::vf01(unsigned int id)
{
    bool done;
    InitMap::iterator it;
    do
    {
        done = true;
        for (it = m_map.find(id); it != m_map.end() && it->first == id; ++it)
        {
            if (!it->second.bInitialized)
            {
                if (it->second.pObj->Init())
                    it->second.bInitialized = true;
                else if (--it->second.nTries > 0)
                    done = false;
            }
        }
    } while (!done);
    return true;
}

// FUNCTION: UTILS 0x10002490
bool CManagerInit::vf02(unsigned int id)
{
    // `break` on a different key (not `&&` in the condition): the original keeps a separate
    // return tail for the empty range, and the iterator is assigned from find() (copied from [eax]).
    InitMap::iterator it;
    for (it = m_map.find(id); it != m_map.end(); ++it)
    {
        if (it->first != id)
            break;
        if (it->second.bInitialized)
        {
            it->second.pObj->vf01();
            it->second.bInitialized = false;
        }
    }
    return true;
}

// FUNCTION: UTILS 0x10002500
void CManagerInit::vf03(bool release)
{
    if (release)
        for (InitMap::iterator it = m_map.begin(); it != m_map.end(); ++it)
            it->second.pObj->vf02();
    m_map.clear();
}

// Adds an object to group `id` (groups keep registration order; one object may be in
// several groups).
// FUNCTION: UTILS 0x10002690
bool CManagerInit::Register(IInit *obj, unsigned int id, int tries)
{
    m_map.insert(InitMap::value_type(id, SInitInfo(obj, tries)));
    return true;
}

// Owner of the manager: deletes it at exit.
struct CManagerInitPtr
{
    CManagerInit *p;
    ~CManagerInitPtr() { delete p; }
};
static CManagerInitPtr s_pManager;

// FUNCTION: UTILS 0x10002770
IManagerInit *IManagerInit::GetInitManager()
{
    if (!s_pManager.p)
        s_pManager.p = new CManagerInit;
    return s_pManager.p;
}

// Compiler-generated / template members (std::multimap<unsigned, SInitInfo>, std exceptions):
// FUNCTION: UTILS 0x10001a60
// ?vf01@IInit@@UAE_NXZ
// FUNCTION: UTILS 0x10001a80
// ?_Min@?$_Tree@...
// FUNCTION: UTILS 0x10001aa0
// ?_Max@?$_Tree@...
// FUNCTION: UTILS 0x10001ac0
// ?what@logic_error@std@@UBEPBDXZ
// FUNCTION: UTILS 0x10001ad0
// ??_Glogic_error@std@@UAEPAXI@Z
// FUNCTION: UTILS 0x10001b10
// ??_Glength_error@std@@UAEPAXI@Z
// FUNCTION: UTILS 0x10001b40
// ??_Gout_of_range@std@@UAEPAXI@Z
// FUNCTION: UTILS 0x10001b70
// ?_Inc@iterator
// FUNCTION: UTILS 0x10001bd0
// ?_Lrotate
// FUNCTION: UTILS 0x10001c30
// ?_Rrotate
// FUNCTION: UTILS 0x10001c90
// ??0_Node
// FUNCTION: UTILS 0x10001cd0
// ?_Erase
// FUNCTION: UTILS 0x10001d20
// ?_Buynode (value)
// FUNCTION: UTILS 0x10001dc0
// ?find (vf01/vf02 call find, not lower_bound)
// FUNCTION: UTILS 0x10001e30
// ?_Insert
// FUNCTION: UTILS 0x10001fc0
// ??0logic_error@std@@QAE@ABV01@@Z
// FUNCTION: UTILS 0x10001ff0
// ??1logic_error@std@@UAE@XZ
// FUNCTION: UTILS 0x10002010
// ??0length_error@std@@QAE@ABV01@@Z
// FUNCTION: UTILS 0x10002040
// ?erase (iterator)
// FUNCTION: UTILS 0x10002310
// ?_Buynode (head)
// FUNCTION: UTILS 0x10002560
// ?insert
// FUNCTION: UTILS 0x100025d0
// ?erase (range)
// FUNCTION: UTILS 0x100026d0
// ??0CManagerInit@@QAE@XZ
// FUNCTION: UTILS 0x10002710
// ??1CManagerInitPtr@@QAE@XZ
