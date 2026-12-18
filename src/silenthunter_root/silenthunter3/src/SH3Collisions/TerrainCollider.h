// TerrainCollider.h - the "TerrainCollider" controller (TerrainCollider.cpp): keeps its object above the terrain
// with a sphere model; EventCamera creates one for its camera (radius, the instance notified after a collision
// and its message).  Our file (cleanup C5: the class was declared in its TU).
#ifndef SH3COLLISIONS_TERRAINCOLLIDER_H
#define SH3COLLISIONS_TERRAINCOLLIDER_H
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "../Utils/TRuntime.h"

#define TERRAINCOLLIDER_CLASSID 0xCA406B0B
#define MSG_SET_MASK            0xFACB8AF1      // p2 ? mask |= p1 : mask &= ~p1
#define MSG_RM_RESET            0xCE48E005      // re-reads the object's position (as RestrictMovement)
#define MSG_GET_CONSTRAINT      0x1651784D      // returns the CMoveConstraint base
#define MSG_MOVE_OFFSET         0x4A342CBD      // offset -= *(float (*)[3])p2

#include "ColisionableObject.h"   // CMoveConstraint
#include "StaticObject.h"        // Vec3
class SH3ColManager;

class CTerrainCollider : public TRuntime<CTerrainCollider, TERRAINCOLLIDER_CLASSID, sController, CRuntimeProps>,
                         public CMoveConstraint
{
public:
    typedef TRuntime<CTerrainCollider, TERRAINCOLLIDER_CLASSID, sController, CRuntimeProps> Base;

    float    m_fRadius;             // +0x5C  "Radius" (0.2)
    intptr_t m_nNotify;             // +0x60  (x64: pointer-sized)  an instance notified after a collision (EventCamera: its CEventCamera)
    int      m_nNotifyMsg;          // +0x64  the message it is sent
    SH3ColManager *m_pColMgr;       // +0x68  found on the first tick
    sObject *m_pReference;          // +0x6C  the object the offset is relative to
    Vec3     m_vOffset;             // +0x70  last good position (relative to m_pReference while Action runs)
    unsigned int m_nMask;           // +0x7C  (-1) what to collide with: bit 0 terrain, bit 2 collisionable objects

    CTerrainCollider(sRuntimeInstance **list, sObject *owner);
    CTerrainCollider(CTerrainCollider &other);
    virtual intptr_t Message(int msg, uintptr_t p1, uintptr_t p2);
    virtual void Action(float dt);
    virtual void Reset();
    virtual ~CTerrainCollider() {}  // user-declared: ??_G 0x10014b60 resets both vptrs first
    bool Collide();
};

#endif
