// Fog.h - the "Fog" render controller and the "FogParameters" user data (original name and
// directory: __FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\sh3controllers\Fog.h";
// EngAlloc lines 24, 34, 58 and 66 must stay).  Member names not attested.
#ifndef SH3CONTROLLERS_FOG_H
#define SH3CONTROLLERS_FOG_H
#include "SH3CtlCommon.h"

#define FOG_CLASSID           0x2DD80C97
#define FOGPARAMETERS_CLASSID 0x3B50E390

// Restores the fog the camera had before the interior was rendered
class Fog : public sRenderController
{
public:
    Fog(sRuntimeInstance **list) : sRenderController(list) {}
    Fog(Fog &other) : sRenderController(other) {}
    virtual ~Fog() {}
    virtual unsigned int GetClassID() { return FOG_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == FOG_CLASSID || sRenderController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool b);
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool b);
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) Fog(*this); }
};

class FogClass : public CRuntimeProps
{
public:
    FogClass() { ExportClass("Fog", "Fog Render Controller.", (RuntimeCategory)1001, 0); }
    virtual unsigned int GetClassID() { return FOG_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    // (comment line kept for the original line of the EngAlloc below)
    { return new(__FILE__, __LINE__) Fog(list); }
};

struct FogParams
{
    float nearDist;                 // "NearDistance"
    float farDist;                  // "FarDistance" (4)
    unsigned int color;             // "Color"
};

// User data of the submarine interior sectors: their fog parameters
class FogParameters : public sRuntimeInstance
{
public:
    FogParams m_Params;             // +0x18

    FogParameters(sRuntimeInstance **list) : sRuntimeInstance(list)
    { m_Params.color = 0; m_Params.farDist = 4.0f; m_Params.nearDist = 0; }
    FogParameters(FogParameters &other) : sRuntimeInstance(other) { m_Params = other.m_Params; }
    virtual ~FogParameters() {}
    virtual unsigned int GetClassID() { return FOGPARAMETERS_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == FOGPARAMETERS_CLASSID || sRuntimeInstance::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) FogParameters(*this); }
};

class FogParametersClass : public CRuntimeProps
{
public:
    FogParametersClass();
    virtual unsigned int GetClassID() { return FOGPARAMETERS_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int) { return new(__FILE__, __LINE__) FogParameters(list); }
};

#endif // SH3CONTROLLERS_FOG_H
