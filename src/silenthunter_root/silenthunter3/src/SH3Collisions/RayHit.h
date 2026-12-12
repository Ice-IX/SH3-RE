// RayHit.h -- SRayHit, the result of a ray or sphere query of SH3Collisions' manager (SH3ColManager's
// static record, .bss 0x100205d0).  SH3Sim's ammunition reads it too: the hit manager's Trace returns it
// and the ammo's slot 26 (ColisionableObject's OnHitTarget, SH3Sim's Hit) gets it.  Our member names.
#ifndef SH3COL_RAYHIT_H
#define SH3COL_RAYHIT_H
#include "../Kernel/Kernel.h"

struct CZoneState;
class CZoneType;                    // SH3ZonesProps.h
struct CRigidBody;                  // ColisionableObject.h: SH3Collisions' view of the unit (SH3Sim's CSimUnit)
class ColisionableObject;

struct SRayHit
{
    float       m_vPoint[3];        // +0x00
    float       m_vLocal[3];        // +0x0C
    float       m_vNormal[3];       // +0x18
    float       m_vDir[3];          // +0x24
    float       m_vFrom[3];         // +0x30
    sObject    *m_pObject;          // +0x3C
    sObject    *m_pHit;             // +0x40
    void       *m_pSource;          // +0x44
    union { int m_n48; void *m_pAmmo; };        // +0x48  the ammunition
    union { int m_n4C; float m_fDamage; };      // +0x4C  the damage of the hit
    CZoneState *m_pZone;            // +0x50
    CZoneType  *m_pZoneType;        // +0x54
    CRigidBody *m_pBody;            // +0x58
    ColisionableObject *m_pColObj;  // +0x5C
};

#endif // SH3COL_RAYHIT_H
