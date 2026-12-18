// Spherical.h - CSphericalMove, a free move kept between two spheres around the target's geometry
// (name attested by __FILE__).
#ifndef CAMERABEHAVIOR_SPHERICAL_H
#define CAMERABEHAVIOR_SPHERICAL_H
#include "FreeMove.h"
#define SPHERICALMOVE_CLASSID 0x5C3BA42E
class CSphericalMove : public CFreeMove
{
public:
    float m_fMinRadius;             // +0xBC  the bounding sphere's radius (1)
    float m_fMaxRadius;             // +0xC0  twice that (2)
    float m_vCenter[3];             // +0xC4  the bounding sphere's centre
    CSphericalMove(sRuntimeInstance **list, sObject *owner);
    CSphericalMove(CSphericalMove &other);
    virtual ~CSphericalMove() {}
    virtual unsigned int GetClassID() { return SPHERICALMOVE_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SPHERICALMOVE_CLASSID || CFreeMove::IsKindOf(id); }
    virtual intptr_t Message(int msg, uintptr_t p1, uintptr_t p2);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt); void Init();
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) CSphericalMove(*this); }
};

// No properties of its own: the initializer (0x1000bad0) inlines the constructor.
class CRuntimeSphericalMove : public CRuntimeFreeMove
{
public:
    CRuntimeSphericalMove()
    { ExportClass("SphericalMove", "Free move inside two spheres", (RuntimeCategory)1000, 0); }
    virtual unsigned int GetClassID() { return SPHERICALMOVE_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SPHERICALMOVE_CLASSID || CRuntimeFreeMove::IsKindOf(id); }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, uintptr_t id0, uintptr_t)
    { return new(__FILE__, __LINE__) CSphericalMove(list, (sObject *)id0); }
};

#endif // CAMERABEHAVIOR_SPHERICAL_H
