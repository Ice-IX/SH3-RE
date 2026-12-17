// ObjectRemains.h - the "ObjectRemains" controller (ObjectRemains.cpp): when its object is destroyed, a clone
// of the object named "Object" takes its place (CreateRemains, called by DamageEffects).  Our file name.
#ifndef SH3COL_OBJECTREMAINS_H
#define SH3COL_OBJECTREMAINS_H
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "../Utils/TRuntime.h"

#define OBJECTREMAINS_CLASSID 0x3205B553
#define MSG_PLACE_REMAINS     0x6B1F3B60

class CObjectRemains : public TRuntime<CObjectRemains, OBJECTREMAINS_CLASSID, sController, CRuntimeProps>
{
public:
    typedef TRuntime<CObjectRemains, OBJECTREMAINS_CLASSID, sController, CRuntimeProps> Base;

    char  m_szObject[0x40];         // +0x48  "Object": the remains object's name
    int   m_nTemplate;              // +0x88  the remains template object (CloneObject source)
    int   m_unused_8C;              // +0x8C  set 0 by the ctor, copied; nothing reads it (all modules checked)
    bool  m_bReady;                 // +0x90  the remains template was found

    CObjectRemains(sRuntimeInstance **list, sObject *owner) : Base(list, owner)
    {
        m_szObject[0] = 0; m_unused_8C = 0; m_nTemplate = 0; m_bReady = false;
    }
    CObjectRemains(CObjectRemains &other);
    virtual ~CObjectRemains() {}
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual void Action(float dt);

    sObject *CreateRemains();
};

#endif // SH3COL_OBJECTREMAINS_H
