// Moon.h - the moon render controller (EnvSim.act; __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\envsim\Moon.h").
// EngAlloc lines 24 (Clone) and 41 (CreateInstance) are attested: keep them in place.
#ifndef ENVSIM_MOON_H
#define ENVSIM_MOON_H
#include "EnvSim.h"

#define MOON_CLASSID 0x359DEB35

// The moon fades in while the sun is below 10 degrees: its alpha goes into the colour of the
// moon mesh's first material.
class Moon : public sRenderController
{
public:
    bool         m_bInit;           // +0x40  the material was set up (first Action)
    unsigned int m_dwColor;         // +0x44  0xFFFFFFaa (SetSunAltitude)

    Moon(sRuntimeInstance **list) : sRenderController(list) { m_bInit = false; m_dwColor = 0xFFFFFFFF; }
    // GC-12: the copy constructor is out of line (Moon.cpp): with the fixes on it copies the properties and
    // resets the runtime members; the original copies nothing (every member of a Clone was heap garbage)
    Moon(Moon &other);
    virtual ~Moon() {}
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) Moon(*this); }
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool render);
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool render);

    void SetSunAltitude(float altitude);
};

class MoonClass : public sRuntimeClass
{
public:
    MoonClass() : sRuntimeClass("Moon", 0, (RuntimeCategory)1001) {}
    virtual unsigned int GetClassID() { return MOON_CLASSID; }
    //
    //
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    {
        return new(__FILE__, __LINE__) Moon(list);
    }
};

#endif
