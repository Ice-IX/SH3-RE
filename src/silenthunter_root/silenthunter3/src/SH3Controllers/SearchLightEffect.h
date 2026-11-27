// SearchLightEffect.h - the "SearchLightEffect" render controller: a search light's spot and halo
// on the water surface (__FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\
// sh3controllers\SearchLightEffect.h"; EngAlloc lines 37 (Clone) and 49 (CreateInstance) must
// stay).  Names not attested except the class and property names.
#ifndef SH3CONTROLLERS_SEARCHLIGHTEFFECT_H
#define SH3CONTROLLERS_SEARCHLIGHTEFFECT_H
#include "SH3CtlCommon.h"

#define SEARCHLIGHTEFFECT_CLASSID 0x3A9D116C

class SearchLightEffect : public sRenderController
{
public:
    float m_fAngle;                 // +0x040  "Angle"
    float m_Corner[4][3];           // +0x044  the light cone edges (object space)
    sPoint m_Spot[4];               // +0x074  the light spot quad on the water
    unsigned int m_Color;           // +0x164  "Color"
    sRuntimeInstance *m_pSea;       // +0x168
    sVirtual *m_p16C;               // +0x16C
    float m_fRange;                 // +0x170  "Range"
    float m_fA, m_fB; float m_fHaloSize;    // +0x174  "Atenuation", +0x17C "HaloSize"
    sObject *m_pLight;              // +0x180
    bool  m_bInit;                  // +0x184
    bool  m_bSpot;                  // +0x185  the spot quad is valid
    sRefTarget *m_pSpotMat;         // COL-95 (FixSearchlightFalloff; stage 2): the spot material of this light's
                                    //   own falloff (shared by the lights with the same B x Range / A), or 0

    SearchLightEffect(sRuntimeInstance **list, unsigned int id);
    SearchLightEffect(SearchLightEffect &other);
    virtual ~SearchLightEffect();
    virtual unsigned int GetClassID() { return SEARCHLIGHTEFFECT_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SEARCHLIGHTEFFECT_CLASSID || sRenderController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual void Assign(void *target, bool *p34, bool *p38);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool b);
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool b);
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) SearchLightEffect(*this); }
};

class SearchLightEffectClass : public CRuntimeProps
{
public:
    SearchLightEffectClass();
    virtual unsigned int GetClassID() { return SEARCHLIGHTEFFECT_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id, unsigned int)
// id: the sea object (the light works only on the water surface); behaviour and properties
// are described in SearchLightEffect.cpp.
// (These comment lines keep CreateInstance's EngAlloc on its original line, 49.)
    { return new(__FILE__, __LINE__) SearchLightEffect(list, id); }
};

// renders the halo of a SearchLightEffect through its owner's render functions (no class id of
// its own: GetClassID/IsKindOf are sRenderController's)
class SearchLightHalo : public sRenderController
{
public:
    SearchLightEffect *m_pOwner;    // +0x40

    SearchLightHalo(sRuntimeInstance **list, SearchLightEffect *owner) : sRenderController(list) { m_pOwner = owner; running = true; }
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool b) { return m_pOwner->BeforeRender(cam, tr, b); }
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool b) { m_pOwner->AfterRender(cam, tr, b); }
};

#endif // SH3CONTROLLERS_SEARCHLIGHTEFFECT_H
