// Optical.h - COptical, the exported zoom controller of the active camera (original name and
// directory: __FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\camera\camerabehavior\
// Optical.h"; EngAlloc lines 27 and 50 must stay).  GetClassID, IsKindOf and the implicit
// operator= are emitted with the class definition, at the start of Optical.obj (0x10007cc0).
#ifndef CAMERABEHAVIOR_OPTICAL_H
#define CAMERABEHAVIOR_OPTICAL_H
#include "CBCommon.h"
#define OPTICAL_CLASSID 0xCAFEA0EA
class CAMERABEHAVIOR_API COptical : public sController
{
public:
    bool   m_bInit, m_bActive;      // +0x40, +0x41  (active: the camera parameters are replaced)
    float  m_fMinZoom, m_fMaxZoom;  // +0x44 "MinZoom" 1, +0x48 "MaxZoom" 10
    float  m_fZoom;                 // +0x4C
    float  m_fFov, m_fNear, m_fFar; // +0x50, +0x54, +0x58  the camera's parameters (+0xE4, +0xE0, +0xD4)
    int    m_nLevels;               // +0x5C "ZoomLevels" count
    float *m_pLevels;               // +0x60 "ZoomLevels"
    COptical(sRuntimeInstance **list, sObject *owner); COptical(COptical &other); virtual ~COptical();
    virtual unsigned int GetClassID() { return OPTICAL_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == OPTICAL_CLASSID || sController::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2); virtual sRuntimeInstance *Clone();
    virtual sRuntimeClass *GetRuntimeClass(); virtual void Action(float dt);
    void Initialize(); void SetZoom(float zoom); void ApplyParams(bool restore);
};
//
//
inline sRuntimeInstance *COptical::Clone() { return new(__FILE__, __LINE__) COptical(*this); }

class CRuntimeOptical : public CRuntimeProps
{
public:
    CRuntimeOptical();
    virtual unsigned int GetClassID() { return OPTICAL_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == OPTICAL_CLASSID || sRuntimeClass::IsKindOf(id); }
    // The runtime class "Optical" (category 1000): MinZoom (default 1), MaxZoom (the property
    // default says 20, the constructor sets 10) and the ZoomLevels list (floats).  The zoom
    // model and the messages are described in Optical.cpp.
    // (The comment lines here keep CreateInstance's EngAlloc on its original line, 50.)
    //
    //
    //
    //
    //
    //
    //
    //
    //
    //
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    { return new(__FILE__, __LINE__) COptical(list, 0); }
};

#endif // CAMERABEHAVIOR_OPTICAL_H
