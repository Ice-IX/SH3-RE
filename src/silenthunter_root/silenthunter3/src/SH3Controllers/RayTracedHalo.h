// RayTracedHalo.h - the "RayTracedHalo" render controller: a halo (or an obstacle for halos) whose
// visibility is ray traced (__FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\
// sh3controllers\RayTracedHalo.h"; EngAlloc lines 34 (Clone) and 44 (CreateInstance) must stay).
// Names not attested except the class and property names.  IsKindOf asks sController (sic).
#ifndef SH3CONTROLLERS_RAYTRACEDHALO_H
#define SH3CONTROLLERS_RAYTRACEDHALO_H
#include "SH3CtlCommon.h"

#define RAYTRACEDHALO_CLASSID 0x22EFED94
#define HALOLIGHT_CLASSID     0x2D4176A5   // the light controller a halo belongs to

class RayTracedHalo : public sRenderController
{
public:
    sRuntimeInstance *m_pLight;     // +0x40
    bool  m_bHalo;                  // +0x44  "Halo"
    bool  m_bInit;                  // +0x45
    int   m_n48;                    // +0x48
    bool  m_b4C;                    // +0x4C
    int   m_n50;                    // +0x50
    sRuntimeInstance *m_pSea;       // +0x54

    RayTracedHalo(sRuntimeInstance **list, unsigned int id);
    RayTracedHalo(RayTracedHalo &other) : sRenderController(other) { m_bHalo = other.m_bHalo; m_bInit = false; STAB_DO(m_pLight = 0; m_n48 = 0; m_b4C = false; m_n50 = 0; m_pSea = other.m_pSea) }   // GC-03 (STAB macros: RayTracedHalo.cpp, the only includer, includes Stability.h first)
    virtual ~RayTracedHalo() {}
    virtual unsigned int GetClassID() { return RAYTRACEDHALO_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == RAYTRACEDHALO_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool b);
//
//
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) RayTracedHalo(*this); }
};

class RayTracedHaloClass : public CRuntimeProps
{
public:
    RayTracedHaloClass();
    virtual unsigned int GetClassID() { return RAYTRACEDHALO_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id, unsigned int)
//
    { return new(__FILE__, __LINE__) RayTracedHalo(list, id); }
};

#endif // SH3CONTROLLERS_RAYTRACEDHALO_H
