// VarSet.cpp - variable sets: named floats (Utils.dll 0x10006c70-0x100079c4).  The STL code
// is the std::map<std::string, float> instantiation.
#include "../Kernel/Kernel.h"
#include <map>
#include <string>
#include "UtilsInterfaces.h"
#include "../Stability/Stability.h"
#ifndef SH3_STL_PAD    // VC7.1: empty (VS2022: vs/shared/toolchain_check.h)
#define SH3_STL_PAD
#endif

STAB_SWITCH(FixStateMachineVarBetween, 1)

class CVarSet : public IVariables
{
public:
    typedef std::map<std::string, float> Map;
    Map m_map; SH3_STL_PAD      // +0x04

    virtual void Release();
    virtual void SetFloat(char const *name, float value);
    virtual float GetFloat(char const *name);
    virtual bool IsEqual(char const *name, float value);
    virtual bool Test(char const *name, float lo, float hi);
    virtual bool Remove(char const *name);
};

// The global set (GetDefaultSet); per-object sets come from GetLocalVarsFrom (Language.cpp)
// or NewVarSet.  Names are case-sensitive; an unknown name reads as 0.
static CVarSet s_DefaultSet;
static IVariables *s_pDefaultSet = &s_DefaultSet;

// FUNCTION: UTILS 0x10006c70
IVariables *GetDefaultSet()
{
    return s_pDefaultSet;
}

// FUNCTION: UTILS 0x10007270
float CVarSet::GetFloat(char const *name)
{
    if (!name)
        return 0.0f;
    Map::iterator it = m_map.find(name);
    return it != m_map.end() ? it->second : 0.0f;
}

// FUNCTION: UTILS 0x100072e0
bool CVarSet::IsEqual(char const *name, float value)
{
    if (!name)
        return false;
    Map::iterator it = m_map.find(name);
    return it != m_map.end() && it->second == value;
}

// Range test as compiled in the original: `v >= hi` (not `v <= hi`), so it is true only
// for v >= max(lo, hi); presumably meant as lo <= v <= hi.
// FUNCTION: UTILS 0x10007350
bool CVarSet::Test(char const *name, float lo, float hi)
{
    if (!name)
        return false;
    Map::iterator it = m_map.find(name);
    // KRN-30 (B, FixStateMachineVarBetween): lo <= v <= hi, as the actions' name (IsGlobalVarBetween /
    // IsLocalVarBetween) says; the original tests v >= hi.
    if (STAB_FIX(FixStateMachineVarBetween))
        return it != m_map.end() && lo <= it->second && it->second <= hi;
    return it != m_map.end() && lo <= it->second && it->second >= hi;
}

// FUNCTION: UTILS 0x10007750
void CVarSet::SetFloat(char const *name, float value)
{
    if (!name)
        return;
    Map::iterator it = m_map.find(name);
    if (it != m_map.end())
        it->second = value;
    else
        m_map.insert(Map::value_type(name, value));
}

// FUNCTION: UTILS 0x10007800
bool CVarSet::Remove(char const *name)
{
    if (!name)
        return false;
    Map::iterator it = m_map.find(name);
    if (it != m_map.end())
    {
        m_map.erase(it);
        return true;
    }
    return false;
}

// FUNCTION: UTILS 0x10007930
IVariables *NewVarSet()
{
    return new CVarSet;
}

// FUNCTION: UTILS 0x10007980
void CVarSet::Release()
{
    delete this;
}

// Compiler-generated / template members:
// FUNCTION: UTILS 0x10006c80
// ?_Max@?$_Tree@...
// FUNCTION: UTILS 0x10006ca0
// ?_Min@?$_Tree@...
// FUNCTION: UTILS 0x10006cc0
// ?_Lrotate@?$_Tree@...
// FUNCTION: UTILS 0x10006d20
// ?_Dec@const_iterator@?$_Tree@...
// FUNCTION: UTILS 0x10006d80
// ?_Inc@const_iterator@?$_Tree@...
// FUNCTION: UTILS 0x10006de0
// ?_Rrotate@?$_Tree@...
// FUNCTION: UTILS 0x10006e40
// ?_Lbound@?$_Tree@...
// FUNCTION: UTILS 0x10006e90
// ??0_Node@?$_Tree_nod@...
// FUNCTION: UTILS 0x10006ee0
// ?_Buynode@?$_Tree@... (value)
// FUNCTION: UTILS 0x10006f80
// ?find@?$_Tree@...
// FUNCTION: UTILS 0x10006fe0
// ?_Insert@?$_Tree@...
// FUNCTION: UTILS 0x10007170
// ?_Buynode@?$_Tree@... (head)
// FUNCTION: UTILS 0x10007220
// ?_Erase@?$_Tree@...
// FUNCTION: UTILS 0x100073d0
// ?insert@?$_Tree@...
// FUNCTION: UTILS 0x100074b0
// ?erase@?$_Tree@... (iterator)
// FUNCTION: UTILS 0x10007870
// ?erase@?$_Tree@... (range)
