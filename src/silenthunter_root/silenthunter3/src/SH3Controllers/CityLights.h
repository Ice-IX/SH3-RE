// CityLights.h - the "CityLights" controller (the material's alpha follows the intensity of a
// light found in the owner's hierarchy) and the "MinRenderDim" controller (original name and
// directory: __FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\sh3controllers\CityLights.h";
// EngAlloc lines 30, 39 and 67 must stay).  Member names not attested.
#ifndef SH3CONTROLLERS_CITYLIGHTS_H
#define SH3CONTROLLERS_CITYLIGHTS_H
#include "SH3CtlCommon.h"

#define CITYLIGHTS_CLASSID   0x406A1FC7
#define MINRENDERDIM_CLASSID 0x6A52ACC4

class CityLights : public sController
{
public:
    sObject     *m_pOwner;          // +0x40  the object CreateInstance was given
    sAutoPointer m_Light;           // +0x44  the light whose intensity drives the alpha
    float        m_fNight;          // +0x70  "NightIntensity"
    float        m_fDay;            // +0x74  "DayIntensity"
    float        m_fScale;          // +0x78  255 / (night - day)

    CityLights(sRuntimeInstance **list, sObject *owner) : sController(list)
    { m_pOwner = owner; m_fNight = 0.2f; m_fDay = 0.5f; }
    __forceinline CityLights(CityLights &other) : sController(other)   // FITTED __forceinline
    { m_pOwner = other.m_pOwner; m_fNight = other.m_fNight; m_fDay = other.m_fDay; }
    virtual ~CityLights() {}
    virtual unsigned int GetClassID() { return CITYLIGHTS_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == CITYLIGHTS_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) CityLights(*this); }
};

class CityLightsClass : public CRuntimeProps
{
public:
    CityLightsClass();
    virtual unsigned int GetClassID() { return CITYLIGHTS_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    { return new(__FILE__, __LINE__) CityLights(list, (sObject *)id0); }
};

// Sets the minimum render dimension of the target's object when loaded
class MinRenderDim : public sController
{
public:
    float m_fMinDim;                // +0x40  "MinRenderDim"

    MinRenderDim(sRuntimeInstance **list) : sController(list) { m_fMinDim = 40.0f; }
    virtual unsigned int GetClassID() { return MINRENDERDIM_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == MINRENDERDIM_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual int Load(char *data, int size);
};

class MinRenderDimClass : public CRuntimeProps
{
public:
    MinRenderDimClass();
    virtual unsigned int GetClassID() { return MINRENDERDIM_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
// Property "MinRenderDim": minimum render dimension (bounding-sphere diameter) in pixels,
// default 40; written into the target's geometry when the properties are loaded.
// CityLights' properties: NightIntensity (default 0.2) and DayIntensity (default 0.5), light
// intensities 0..1 for full and for no city lights.
// (These comment lines keep CreateInstance's EngAlloc on its original line, 67.)
//
    { return new(__FILE__, __LINE__) MinRenderDim(list); }
};

#endif // SH3CONTROLLERS_CITYLIGHTS_H
