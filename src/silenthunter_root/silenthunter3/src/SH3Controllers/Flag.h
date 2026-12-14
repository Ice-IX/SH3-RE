// Flag.h - the "Flag" controller (cloth animation of a flag geometry, driven by the wind of the sea
// object it is created for) and the "SynchroMesh" controller (all clones share one draw list and
// one animation: SynchroData) (name attested by __FILE__).  Names not attested except "Flag" and
// "SynchroMesh".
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
    float m_fPrevX, m_fPrevY, m_fPrevZ;             // +0x44  the last position, relative to m_loader->World() (x = 1e8: none yet)
    float m_fMoveWindX, m_fMoveWindY, m_fMoveWindZ; // +0x50  the smoothed wind of the flag's own motion (0)

    Flag(sRuntimeInstance **list, unsigned int id);
    inline Flag(Flag &other) : sController(other)
    { m_pSea = other.m_pSea; m_fPrevY = 0; m_fPrevZ = 0; m_fPrevX = 1.0e8f; float *v = &m_fMoveWindX; v[2] = 0; v[1] = 0; v[0] = 0; }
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

#include "CtlScene.h"   // CtlScene (ours)

#endif // SH3CONTROLLERS_FLAG_H
