// FloatingObject.h - the "FloatingObject" controller: keeps its object on the sea surface (the
// height comes from the wave field of the sea object it is created for) (__FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\sh3controllers\FloatingObject.h"; EngAlloc
// lines 26 (Clone) and 35 (CreateInstance) must stay).  Names not attested except the class name.
#ifndef SH3CONTROLLERS_FLOATINGOBJECT_H
#define SH3CONTROLLERS_FLOATINGOBJECT_H
#include "SH3CtlCommon.h"

#define FLOATINGOBJECT_CLASSID 0x398B8DFC
#include "CtlScene.h"   // m_pWaves: the sea object (CGameSim::m_water) of the game root given
// to CreateInstance
class FloatingObject : public sController
{
public:
    CWaterObject *m_pWaves;         // +0x40

    FloatingObject(sRuntimeInstance **list, unsigned int id) : sController(list)
    { sRuntimeInstance *sea = (sRuntimeInstance *)id; m_pWaves = sea && sea->GetClassID() == GAMEROOT_CLASSID ? &((CGameSim *)sea)->m_water : 0; }
    FloatingObject(FloatingObject &other) : sController(other) { m_pWaves = other.m_pWaves; }
    virtual ~FloatingObject() {}
    virtual unsigned int GetClassID() { return FLOATINGOBJECT_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == FLOATINGOBJECT_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) FloatingObject(*this); }
};

class FloatingObjectClass : public CRuntimeProps
{
public:
    FloatingObjectClass() { ExportClass("FloatingObject", "FloatingObject Action Controller.", (RuntimeCategory)1000, 0); }
    virtual unsigned int GetClassID() { return FLOATINGOBJECT_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id, unsigned int)
    { return new(__FILE__, __LINE__) FloatingObject(list, id); }
};

#endif // SH3CONTROLLERS_FLOATINGOBJECT_H
