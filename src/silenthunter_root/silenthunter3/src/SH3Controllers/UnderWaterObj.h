// UnderWaterObj.h - the "UnderWaterFloatingObject" controller: keeps its object at a constant depth
// below the sea surface (__FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\
// sh3controllers\UnderWaterObj.h"; EngAlloc lines 28 (Clone) and 37 (CreateInstance) must stay).
// Names not attested except the class name.
#ifndef SH3CONTROLLERS_UNDERWATEROBJ_H
#define SH3CONTROLLERS_UNDERWATEROBJ_H
#include "SH3CtlCommon.h"
#include "CtlScene.h"     // the game root's sea (CGameSim::m_water)
#define UNDERWATERFLOATINGOBJECT_CLASSID 0x875E1634

class UnderWaterFloatingObject : public sController
{
public:
    CWaterObject *m_pWaves;         // +0x40
    float      m_fDepth;            // +0x44  the object's initial height
    bool       m_bInit;             // +0x48

    UnderWaterFloatingObject(sRuntimeInstance **list, unsigned int id);
    UnderWaterFloatingObject(UnderWaterFloatingObject &other) : sController(other) { m_pWaves = other.m_pWaves; m_bInit = false; }
    virtual ~UnderWaterFloatingObject() {}
    virtual unsigned int GetClassID() { return UNDERWATERFLOATINGOBJECT_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == UNDERWATERFLOATINGOBJECT_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
//
//
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) UnderWaterFloatingObject(*this); }
};

class UnderWaterFloatingObjectClass : public CRuntimeProps
{
public:
    UnderWaterFloatingObjectClass() { ExportClass("UnderWaterFloatingObject", "UnderWaterFloatingObject Action Controller.", (RuntimeCategory)1000, 0); }
    virtual unsigned int GetClassID() { return UNDERWATERFLOATINGOBJECT_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id, unsigned int)
    { return new(__FILE__, __LINE__) UnderWaterFloatingObject(list, id); }
};

#endif // SH3CONTROLLERS_UNDERWATEROBJ_H
