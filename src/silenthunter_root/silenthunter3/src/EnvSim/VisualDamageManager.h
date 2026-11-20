// VisualDamageManager.h - forwards the game's hit events to the VisualDamage controllers
// (EnvSim.act; __FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\envsim\VisualDamageManager.h").
// EngAlloc lines 24 (Clone) and 39 (CreateInstance) are attested: keep them in place.
#ifndef ENVSIM_VISUALDAMAGEMANAGER_H
#define ENVSIM_VISUALDAMAGEMANAGER_H
#include "EnvSim.h"
#include "VisualDamage.h"

#define VISUALDAMAGEMANAGER_CLASSID 0x3F16A70A
#define GAMEEVENTSOURCE_CLASSID     0x36261551   // the controller answering message 0x95BC8D4
#define MSG_GETEVENTSOURCE          0x95BC8D4
#define EFFECTEMITTER_CLASSID       0x368B14FE

class VisualDamageManager : public sController, public CGameEventListener
{
public:
    VisualDamageManager(sRuntimeInstance **list, sRefTarget *owner);
    VisualDamageManager(VisualDamageManager &other) : sController(other) {}
    virtual ~VisualDamageManager();
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual bool OnEvent(void *ev);
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) VisualDamageManager(*this); }
    virtual void Action(float dt) {}

    sRefTarget *m_pOwner;           // +0x44  the game simulation (its sub-objects hold the event source)
};

class VisualDamageManagerClass : public sRuntimeClass
{
public:
    VisualDamageManagerClass() : sRuntimeClass("VisualDamageManager", 0, (RuntimeCategory)1000) {}
    virtual unsigned int GetClassID() { return VISUALDAMAGEMANAGER_CLASSID; }
    //
    //
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int owner, unsigned int)
    {
        return new(__FILE__, __LINE__) VisualDamageManager(list, (sRefTarget *)owner);
    }
};

#endif
