// ObjectRemains.cpp - the "ObjectRemains" controller (SH3Collisions.act, 0x10008720-0x10008a17;
// the image has no __FILE__ strings, so the file name is a reconstruction).  When its object is
// destroyed, a clone of the object named "Object" takes its place (CreateRemains), and the
// message 0x6B1F3B60 moves an existing remains object to it.  The class name is attested by the
// export ?rtClass@?$TRuntime@VCObjectRemains@@$0DCAFLFFD@UsController@@VCRuntimeProps@@@@2V...
#include <string.h>
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "../Utils/TRuntime.h"
#include "../Utils/Utils.h"
#include "ColisionableObject.h"
#include "../Sim/SimScene.h"   // CGameSim, the game's scene root (sh3.exe)

#define OBJECTREMAINS_CLASSID 0x3205B553
#define MSG_PLACE_REMAINS     0x6B1F3B60
#define GAMEROOT_CLASSID      0x775ABC28     // the game's scene root (game/scene.h)

class CObjectRemains : public TRuntime<CObjectRemains, OBJECTREMAINS_CLASSID, sController, CRuntimeProps>
{
public:
    typedef TRuntime<CObjectRemains, OBJECTREMAINS_CLASSID, sController, CRuntimeProps> Base;

    char  m_szObject[0x40];         // +0x48  "Object": the remains object's name
    int   m_n88;                    // +0x88  the remains template object (CloneObject source)
    int   m_n8C;                    // +0x8C
    bool  m_bReady;                 // +0x90  the remains template was found

    CObjectRemains(sRuntimeInstance **list, sObject *owner) : Base(list, owner)
    {
        m_szObject[0] = 0; m_n8C = 0; m_n88 = 0; m_bReady = false;
    }
    CObjectRemains(CObjectRemains &other);
    virtual ~CObjectRemains() {}
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual void Action(float dt);

    sObject *CreateRemains();
};

// One-time setup on the first tick (m_bFlag then stays set).  The controller dies with its owner
// unless that owner is the game's scene root.  If no ancestor of the object already carries an
// ObjectRemains, the remains template named "Object" is looked up in the scene root's object
// library (+0xB4).  Finally the controller moves itself to the end of the object's controller
// list, so that it runs after the other damage controllers.
// FUNCTION: SH3COLLISIONS 0x10008600
void CObjectRemains::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (!obj || m_bFlag)
        return;
    if (m_pOwner && !m_pOwner->IsKindOf(GAMEROOT_CLASSID))
        m_pOwner = 0;
    if (!m_pOwner) {
        Remove();
        DeleteMe();
        return;
    }
    sObject *search = ((CGameSim *)m_pOwner)->m_b4;
    for (sObject *p = obj->parent; p; p = p->parent) {
        for (sRuntimeInstance *sub = p->subObjects; sub; sub = (sRuntimeInstance *)sub->next) {
            if (sub->GetClassID() == OBJECTREMAINS_CLASSID) {
                m_bReady = true;
                search = 0;
                goto found;
            }
        }
    }
found:
    if (!m_bReady && strlen(m_szObject)) {
        m_n88 = (int)utl::FindSubObjectByName(search, m_szObject);
        if (!m_n88)
            Trace("No object %s found for damaged object %s\n", m_szObject, obj->name);
    }
    Remove();
    sAutoList **last = (sAutoList **)&obj->subObjects;
    while (*last)
        last = &(*last)->next;
    Link(last);
    m_bFlag = true;
}

// FUNCTION: SH3COLLISIONS 0x10008770
template <>
CObjectRemains::Base::RuntimeClass::RuntimeClass()
{
    ExportClass("ObjectRemains", "The visual effects when distroying the object", (RuntimeCategory)1000,
        new CStrProp("Object", "The name of the object to remain instead", (void *)offsetof(CObjectRemains, m_szObject), 0x40, 0));
}
ENG_ASSERT_OFFSET(CObjectRemains, m_szObject, 0x48);
template <> CObjectRemains::Base::RuntimeClass CObjectRemains::Base::rtClass;
#if _MSC_VER >= 1900    // C++: without an initializer the line above only declares it (VC7.1 defined it)
template <> CObjectRemains::Base::RuntimeClass CObjectRemains::Base::rtClass{};
#endif

// FUNCTION: SH3COLLISIONS 0x10008820
CObjectRemains::CObjectRemains(CObjectRemains &other) : Base(other)
{
    strcpy(m_szObject, other.m_szObject);
    m_n8C = other.m_n8C;
    m_n88 = 0;
    m_bReady = false;
}

// MSG_PLACE_REMAINS (p1 = the new remains object, sent by CreateRemains through the object
// tree): the sub-object of the remains with our "Object" name takes over our object's local
// transform, so nested parts end up where the destroyed parts were.
// FUNCTION: SH3COLLISIONS 0x10008880
int CObjectRemains::Message(int msg, unsigned int p1, unsigned int p2)
{
    sObject *obj = (sObject *)target;
    if (msg == MSG_PLACE_REMAINS) {
        if (p1 && m_bReady) {
            sObject *remains = utl::FindSubObjectByName((sObject *)p1, m_szObject);
            if (remains) {
                memcpy(remains->local.m, obj->local.m, sizeof(obj->local.m));
                remains->local.flag = true;
                return 0;
            }
            Trace("No object %s found for damaged object %s\n", m_szObject, obj->name);
        }
    }
    return 0;
}

// Called when the object is destroyed: clones the remains template next to it (same parent,
// same position and orientation) and tells the whole object tree where it went.
// FUNCTION: SH3COLLISIONS 0x100088f0
sObject *CObjectRemains::CreateRemains()
{
    sObject *obj = (sObject *)target;
    if (!obj || !obj->parent)
        return 0;
    sObject *remains = utl::CloneObject((sObject *)m_n88, obj->parent, (float (*)[3])obj->local.t);
    if (remains) {
        CMsgSender sender(MSG_PLACE_REMAINS, (unsigned int)remains, 0, true);
        utl::FullHSweep::Sweep(obj, &sender, 0, 5);
        memcpy(remains->local.m, obj->local.m, sizeof(obj->local.m));
        remains->local.flag = true;
    }
    return remains;
}

// In-class members emitted with the vftables (bound by sh3match):
// FUNCTION: SH3COLLISIONS 0x10008720
// GetClassID
// FUNCTION: SH3COLLISIONS 0x10008730
// IsKindOf
// FUNCTION: SH3COLLISIONS 0x10008760
// GetRuntimeClass
// FUNCTION: SH3COLLISIONS 0x100087e0
// ??_GCStrProp
// FUNCTION: SH3COLLISIONS 0x10008800
// ??_GCObjectRemains
// FUNCTION: SH3COLLISIONS 0x10008990
// Clone
// FUNCTION: SH3COLLISIONS 0x100089c0
// CreateInstance
