// FogDistance.h - the fog distance render controller (EnvSim.act; __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\envsim\FogDistance.h").
// EngAlloc lines 24 (Clone) and 41 (CreateInstance) are attested: keep them in place.
#ifndef ENVSIM_FOGDISTANCE_H
#define ENVSIM_FOGDISTANCE_H
#include "EnvSim.h"

#define FOGDISTANCE_CLASSID 0x40D99653

// While its object is rendered, the fog runs from ZMin to ZMax (the camera's fog type, colour
// and density are kept); AfterRender restores the previous range.
class FogDistance : public sRenderController
{
public:
    float m_fZMin;                  // +0x40  "ZMin" (0)
    float m_fZMax;                  // +0x44  "ZMax" (1000)
    float m_fSavedZMin;             // +0x48  sCamera::fogZmin before BeforeRender
    float m_fSavedZMax;             // +0x4C  sCamera::fogZmax before BeforeRender

    FogDistance(sRuntimeInstance **list) : sRenderController(list) { m_fZMin = 0; m_fZMax = 1000.0f; }
    FogDistance(FogDistance &other) : sRenderController(other) { m_fZMin = other.m_fZMin; m_fZMax = other.m_fZMax; }  virtual ~FogDistance() {}
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) FogDistance(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool render);
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool render);
};

class FogDistanceClass : public CRuntimeProps
{
public:
    FogDistanceClass();
    virtual unsigned int GetClassID() { return FOGDISTANCE_CLASSID; }
    //
    //
    //
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    {
        return new(__FILE__, __LINE__) FogDistance(list);
    }
};

#endif
