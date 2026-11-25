// Float.h - the floating action controller (EnvSim.act; __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\envsim\Float.h").
// EngAlloc lines 26 (Clone) and 40 (CreateInstance) are attested: keep them in place.
#ifndef ENVSIM_FLOAT_H
#define ENVSIM_FLOAT_H
#include "EnvSim.h"
#include <math.h>
#define FLOAT_CLASSID 0x12F999F3
// The game root's water surface (root + 0x2A8): a 65x65 height grid tiled every 3 cells.
struct FloatWaterMesh { char _pad[0x38]; float (*verts)[3]; };
struct FloatWater
{
    char            _pad0[0x28];
    FloatWaterMesh *mesh;           // +0x28
    char            _pad2c[0xC4 - 0x2C];
    float           cellX;          // +0xC4
    float           heightScale;    // +0xC8
    float           cellZ;          // +0xCC
    float GetHeight(float x, float z);};

// Keeps its object's Y axis up and its origin FloatingHeight above the water surface.
class Float : public sController
{
public:
    __forceinline Float(Float &other) : sController(other) { m_pWater = other.m_pWater; m_fFloatingHeight = other.m_fFloatingHeight; m_fShipFrontAngle = other.m_fShipFrontAngle; m_bInit = false; }   // FITTED: __forceinline (the original inlines it into Clone)
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) Float(*this); }
    FloatWater *m_pWater;           // +0x40  the game root's water, if the owner is the game root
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

__forceinline float FloatWater::GetHeight(float x, float z)   // FITTED: __forceinline
{
    float sx = 1.0f / (cellX * 3.0f);
    float sz = 1.0f / (cellZ * 3.0f);
    float u = x * sx + 0.5f;
    u = (*(volatile float *)&u - floor(*(volatile float *)&u)) * 64.0f;   // P4b fix: floor of the STORED u, as the original (53-bit)
    float v = z * sz + 0.5f;
    v = (v - floor(v)) * 64.0f;
    int ix = (int)u;
    float fx = u - ix;
    int iz = (int)v;
    float fz = v - iz;
    float (*p)[3] = &mesh->verts[iz * 65 + ix];
    float (*q)[3] = &mesh->verts[iz * 65 + ix + 65];
    return (((1.0f - fx) * p[0][1] + fx * p[1][1]) * (1.0f - fz) + ((1.0f - fx) * q[0][1] + fx * q[1][1]) * fz) * heightScale;
}

#endif
