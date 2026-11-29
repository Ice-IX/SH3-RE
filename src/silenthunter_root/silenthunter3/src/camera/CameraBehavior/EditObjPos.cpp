// EditObjPos.cpp - "EditObjPos" and its configurator "EditObjPosCfg" (CameraBehavior.act,
// __FILE__ .\EditObjPos.cpp; EngAlloc lines 24, 25 and 204 must stay).
#include <stdio.h>
#include "EditObjPos.h"

// EditObjPos (a render controller used while placing objects in the editor/camera setups):
// on its first Action it saves its object's local transform and either moves the object to
// "InitialLocalPos" (when "UseInitialLocalPos" is set) or records the current local
// position into InitialLocalPos, so that saving the properties stores where the object is.
// EditObjPosCfg is the matching configurator controller (TRuntime.h's TConfiguratorCtl).
//
// Line numbers: the "//" lines in this block pad the EngAlloc calls to their original lines
// 24-25, and the #line directive below gives the configurator's call its original 204.
//
//
//
//
//
//
// FUNCTION: CAMERABEHAVIOR 0x100041d0
template <> EditObjPosBase::RuntimeClass::RuntimeClass()
{
    ExportClass("EditObjPos", "EditObjPos Render Controller.", (RuntimeCategory)1001,
        new(__FILE__, __LINE__) CCopyProp("UseInitialLocalPos", "bool", "Set initial local position with coordinates below", (void *)0x48, 1,
        new(__FILE__, __LINE__) CCopyProp("InitialLocalPos", "struct {float X; float Y; float Z;}", "", (void *)0x80, 0xC, 0)));
}
template <> EditObjPosBase::RuntimeClass EditObjPosBase::rtClass;
#if _MSC_VER >= 1900    // C++: an explicit specialization of a static data member without an initializer only declares it
                        // (VC7.1 took the line(s) above as the definition): define it here, in the same place
template <> EditObjPosBase::RuntimeClass EditObjPosBase::rtClass{};
#endif
bool EditObjPos::s_bEditing;

// FUNCTION: CAMERABEHAVIOR 0x10004280
EditObjPos::~EditObjPos() { s_bEditing = false; }

// FUNCTION: CAMERABEHAVIOR 0x100042b0
template <>
EditObjPosCfg::Base::RuntimeClass::RuntimeClass()
{
    static char szInfo[128]; static char szName[64]; sprintf(szName, "%sCfg", name); sprintf(szInfo, "Parameters configurator for %s", name);
#line 204   // layout: the original's configurator runtime class sits at line 204
    ExportClass(szName, szInfo, (RuntimeCategory)1000, new(__FILE__, __LINE__) CCopyProp("InstaceOccurence", "int", "The instance occurrence to be configured; 0 = all ocurrences", (void *)0xDC, 4, 0));
    m_pProps->m_pChild->m_pOffset = (void *)0x50;
}
template <> EditObjPosCfg::Base::RuntimeClass EditObjPosCfg::Base::rtClass;
#if _MSC_VER >= 1900    // C++: an explicit specialization of a static data member without an initializer only declares it
                        // (VC7.1 took the line(s) above as the definition): define it here, in the same place
template <> EditObjPosCfg::Base::RuntimeClass EditObjPosCfg::Base::rtClass{};
#endif

// FUNCTION: CAMERABEHAVIOR 0x100043b0
EditObjPos::EditObjPos(sRuntimeInstance **list, sObject *owner) : EditObjPosBase(list, owner)
{
    m_bFlag = false;
    m_bUseInitial = false;
    m_Tr.Init(true, true);
    m_vInitial[2] = 0;
    m_vInitial[1] = 0;
    m_vInitial[0] = 0;
}

// FUNCTION: CAMERABEHAVIOR 0x10004440
EditObjPos::EditObjPos(EditObjPos &other) : EditObjPosBase(other)
{
    m_bFlag = false;
    m_bUseInitial = other.m_bUseInitial;
    m_Tr.Init(true, true);
    m_vInitial[0] = other.m_vInitial[0];
    m_vInitial[1] = other.m_vInitial[1];
    m_vInitial[2] = other.m_vInitial[2];
}

inline void CopyVec(float *d, float *s) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; }
// FUNCTION: CAMERABEHAVIOR 0x100044c0
void EditObjPos::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (!obj || m_bFlag)
        return;
    m_Tr = obj->local;
    if (m_bUseInitial) {
        CopyVec(obj->local.t, m_vInitial);
        obj->local.flag = true;
    } else {
        CopyVec(m_vInitial, obj->local.t);
    }
    m_bFlag = true;
}

// Header (EditObjPos.h, TRuntime.h) and compiler-generated functions:
// FUNCTION: CAMERABEHAVIOR 0x100042a0
// EditObjPos::Render (the exported CFollowPath::Render folds with it)
// FUNCTION: CAMERABEHAVIOR 0x10004360
// TRuntime<EditObjPos,...>::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x10004390
// TRuntime<EditObjPos,...>::GetRuntimeClass
// FUNCTION: CAMERABEHAVIOR 0x100043a0
// TRuntime<EditObjPos,...>::GetClassID (folded with RuntimeClass::GetClassID)
// FUNCTION: CAMERABEHAVIOR 0x10004410
// EditObjPos::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x10004540
// TRuntime<EditObjPos,...>::Clone
// FUNCTION: CAMERABEHAVIOR 0x10004570
// TRuntime<EditObjPos,...>::RuntimeClass::CreateInstance
// FUNCTION: CAMERABEHAVIOR 0x100045b0
// TRuntime<EditObjPos,...>::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x100045d0
// TRuntime<EditObjPosCfg,...>::RuntimeClass::CreateInstance
// FUNCTION: CAMERABEHAVIOR 0x10004610
// TConfiguratorCtl<EditObjPos,...>::TConfiguratorCtl(sRuntimeInstance **, sObject *)
// FUNCTION: CAMERABEHAVIOR 0x10004670
// TConfiguratorCtl::Action
// FUNCTION: CAMERABEHAVIOR 0x100046d0
// TConfiguratorCtl::Accept
// FUNCTION: CAMERABEHAVIOR 0x100046f0
// TConfiguratorCtl::GetSource
// FUNCTION: CAMERABEHAVIOR 0x10004700
// TRuntime<EditObjPosCfg,...>::GetClassID
// FUNCTION: CAMERABEHAVIOR 0x10004710
// TRuntime<EditObjPosCfg,...>::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x10004740
// TRuntime<EditObjPosCfg,...>::GetRuntimeClass
// FUNCTION: CAMERABEHAVIOR 0x10004750
// TConfiguratorCtl::`vector deleting destructor' adjustor thunk (IConfigurator)
// FUNCTION: CAMERABEHAVIOR 0x10004760
// TConfiguratorCtl::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x100047a0
// TRuntime<EditObjPosCfg,...>::Clone
// FUNCTION: CAMERABEHAVIOR 0x100047d0
// TConfiguratorCtl::TConfiguratorCtl(TConfiguratorCtl &)
// defined last: the scalar deleting destructors wait for it (end phase, as in the original)
inline void __cdecl operator delete(void *p) { EngFree(p); }
