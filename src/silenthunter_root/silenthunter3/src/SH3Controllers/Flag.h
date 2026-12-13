// Flag.h - the "Flag" controller (cloth animation of a flag geometry, driven by the wind of the
// sea object it is created for) and the "SynchroMesh" controller (all clones share one draw list
// and one animation: SynchroData) (__FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\
// sh3controllers\Flag.h"; EngAlloc lines 30, 39, 71 and 80 must stay).  Names not attested except
// "Flag" and "SynchroMesh".
#ifndef SH3CONTROLLERS_FLAG_H
#define SH3CONTROLLERS_FLAG_H
#include "SH3CtlCommon.h"

#define FLAG_CLASSID        0x411854ED
#define SYNCHROMESH_CLASSID 0xABA5B3C1
#define SYNCHRODATA_CLASSID 0x54A5BCF4
// GAMEROOT_CLASSID (the object Flag is created for): SH3CtlCommon.h

class Flag : public sController
{
public:
    sRuntimeInstance *m_pSea;       // +0x40
    float m_f44, m_f48, m_f4C, m_f50, m_f54, m_f58;   // +0x44 (1e8), +0x48..+0x58 (0)

    Flag(sRuntimeInstance **list, unsigned int id);
    __forceinline Flag(Flag &other) : sController(other)   // FITTED __forceinline
    { m_pSea = other.m_pSea; m_f48 = 0; m_f4C = 0; m_f44 = 1.0e8f; float *v = &m_f50; v[2] = 0; v[1] = 0; v[0] = 0; }
    virtual ~Flag() {}
    virtual unsigned int GetClassID() { return FLAG_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == FLAG_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) Flag(*this); }
};

class FlagClass : public CRuntimeProps
{
public:
    FlagClass() { ExportClass("Flag", "Flag Action Controller.", (RuntimeCategory)1000, 0); }
    virtual unsigned int GetClassID() { return FLAG_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id, unsigned int)
    { return new(__FILE__, __LINE__) Flag(list, id); }
};

// the animation shared by the clones of a SynchroMesh (found by its class id)
class SynchroData : public sRefTarget
{
public:
    unsigned int m_nFrame;          // +0x28  sObject::sFrame of the last update
    sGeometry   *m_pObj;            // +0x2C  the root geometry (its animation)

    SynchroData(sRuntimeInstance **list, sGeometry *obj) : sRefTarget(list) { m_nFrame = 0xFFFFFFFF; m_pObj = obj; }
    virtual unsigned int GetClassID() { return SYNCHRODATA_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SYNCHRODATA_CLASSID || sRefTarget::IsKindOf(id); }
};

class SynchroMesh : public sController
{
public:
    SynchroData *m_pData;           // +0x40

    SynchroMesh(sRuntimeInstance **list) : sController(list) { m_pData = 0; }
    SynchroMesh(SynchroMesh &other) : sController(other) { m_pData = 0; }
    virtual ~SynchroMesh() {}
    virtual unsigned int GetClassID() { return SYNCHROMESH_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SYNCHROMESH_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
//
//
//
//
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) SynchroMesh(*this); }
};

class SynchroMeshClass : public CRuntimeProps
{
public:
    SynchroMeshClass() { ExportClass("SynchroMesh", "SynchroMesh Controller. All clones uses the same drawlist and the same animation", (RuntimeCategory)1000, 0); }
    virtual unsigned int GetClassID() { return SYNCHROMESH_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    { return new(__FILE__, __LINE__) SynchroMesh(list); }
};

#include "CtlScene.h"   // CtlScene (ours, after the __LINE__ users)

#endif // SH3CONTROLLERS_FLAG_H
