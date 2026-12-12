// Float.h - the floating action controller (EnvSim.act; __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\envsim\Float.h").
// EngAlloc lines 26 (Clone) and 40 (CreateInstance) are attested: keep them in place.
#ifndef ENVSIM_FLOAT_H
#define ENVSIM_FLOAT_H
#include "EnvSim.h"
#include <math.h>
#define FLOAT_CLASSID 0x12F999F3
// The game root's water surface: CGameSim::m_water (root + 0x2A8); its geometry is the waves' 65x65
// height grid, tiled every 3 cells (FloatGetHeight below).
#include "../Sim/SimScene.h"   // CGameSim, CWaterObject
#line 20

// Keeps its object's Y axis up and its origin FloatingHeight above the water surface.
class Float : public sController
{
public:
    __forceinline Float(Float &other) : sController(other) { m_pWater = other.m_pWater; m_fFloatingHeight = other.m_fFloatingHeight; m_fShipFrontAngle = other.m_fShipFrontAngle; m_bInit = false; }   // FITTED: __forceinline (the original inlines it into Clone)
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) Float(*this); }
    CWaterObject *m_pWater;         // +0x40  the game root's water, if the owner is the game root
    float       m_fFloatingHeight;  // +0x44  "FloatingHeight" (0)
    float       m_fShipFrontAngle;  // +0x48  "ShipFrontAngle" (90)
    bool        m_bInit;            // +0x4C
    Float(sRuntimeInstance **list, sObject *owner); virtual ~Float() {}
    virtual unsigned int GetClassID(); virtual bool IsKindOf(unsigned int classID); virtual sRuntimeClass *GetRuntimeClass(); virtual void Action(float dt);
};
class FloatClass : public CRuntimeProps
{
public:    FloatClass();
    virtual unsigned int GetClassID() { return FLOAT_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new(__FILE__, __LINE__) Float(list, (sObject *)id0);
    }
};

// The water height at (x, z) (CWaterObject::GetHeight's computation).
__forceinline float FloatGetHeight(CWaterObject *w, float x, float z)   // FITTED: __forceinline
{
    float sx = 1.0f / (w->m_sea.m_heightScale * 3.0f);
    float sz = 1.0f / (w->m_sea.m_18 * 3.0f);
    float u = x * sx + 0.5f;
    u = (*(volatile float *)&u - floor(*(volatile float *)&u)) * 64.0f;   // P4b fix: floor of the STORED u, as the original (53-bit)
    float v = z * sz + 0.5f;
    v = (v - floor(v)) * 64.0f;
    int ix = (int)u;
    float fx = u - ix;
    int iz = (int)v;
    float fz = v - iz;
    float (*p)[3] = &w->geometry->vertices[iz * 65 + ix];
    float (*q)[3] = &w->geometry->vertices[iz * 65 + ix + 65];
    return (((1.0f - fx) * p[0][1] + fx * p[1][1]) * (1.0f - fz) + ((1.0f - fx) * q[0][1] + fx * q[1][1]) * fz) * w->m_sea.m_14;
}

#endif
