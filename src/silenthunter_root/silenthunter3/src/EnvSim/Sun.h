// Sun.h - the sun render controller (EnvSim.act; __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\envsim\Sun.h").
// EngAlloc lines 24 (Clone) and 46 (CreateInstance) are attested: keep them in place.
#ifndef ENVSIM_SUN_H
#define ENVSIM_SUN_H
#include "EnvSim.h"

#define SUN_CLASSID 0x359E0FCE

// The sun disc (first material of its mesh) and its halo (the first child object).
class Sun : public sRenderController
{
public:
    unsigned int m_dwColor;         // +0x40  disc colour (EnvColors "SunColor")
    unsigned int m_dwHaloColor;     // +0x44  (EnvColors "SunHaloColor")
    float        m_f48;             // +0x48  1.0
    bool         m_bInit;           // +0x4C  the materials were set up (first Action)
    sObject     *m_pHalo;           // +0x50  the first child object
    float        m_fReflection;     // +0x54  0..1 (SEnvMgr: the halo reflection fade)

    __forceinline Sun(sRuntimeInstance **list) : sRenderController(list) { m_dwColor = 0xFFFFFFFF; m_dwHaloColor = 0xFFFFFFFF; m_bInit = false; m_f48 = 1.0f; m_pHalo = 0; m_fReflection = 0; }   // FITTED: __forceinline
    // GC-12: the copy constructor is out of line (Sun.cpp): with the fixes on it copies the properties and
    // resets the runtime members; the original copies nothing (every member of a Clone was heap garbage)
    Sun(Sun &other);
    //
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) Sun(*this); }
    virtual ~Sun() {}
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool render);
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool render); void SetParams(float *dir, unsigned int color, unsigned int haloColor, float reflection, float scale);
};

class SunClass : public sRuntimeClass
{
public:
    SunClass() : sRuntimeClass("Sun", 0, (RuntimeCategory)1001) {}
    virtual unsigned int GetClassID() { return SUN_CLASSID; }
    //
    //
    //
    //
    //
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    {
        return new(__FILE__, __LINE__) Sun(list);
    }
};

#endif
