// WaterReflection.h - the "WaterReflection" render controller: draws its object reflected above /
// refracted under the water (__FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\
// sh3controllers\WaterReflection.h"; EngAlloc lines 36 (Clone) and 48 (CreateInstance) must
// stay).  Member names follow the property names.
#ifndef SH3CONTROLLERS_WATERREFLECTION_H
#define SH3CONTROLLERS_WATERREFLECTION_H
#include "SH3CtlCommon.h"

#define WATERREFLECTION_CLASSID 0x2F4496D7

class WaterReflection : public sRenderController
{
public:
    float m_vNormal[3];             // +0x40  the clip plane normal (0, 1, 0)
    float m_fClip;                  // +0x4C  the clipping height in use
    float m_fClipHeight;            // +0x50  "ClipHeight"
    float m_fMinVisDim;             // +0x54  "MinVisDim"
    float m_fMaxVisDim;             // +0x58  "MaxVisDim"
    float m_fScale; sRuntimeInstance *m_pSea;   // +0x5C  1 / (MaxVisDim - MinVisDim); the sea (id of the creation)
    sRefTarget *m_pTexture;         // +0x64  the clip plane texture
    bool  m_b68;                    // +0x68
    bool  m_bReflection;            // +0x69  "Reflection"
    bool  m_bRefraction;            // +0x6A  "Refraction"
    bool  m_bFrustumTest;           // +0x6B  "FrustumTest"
    bool  m_bVisible;               // +0x6C  the unit under the frustum test is visible
    // COL-78 (FixReflectionClipRestore; stage-2 members): per material, the ClipPlane controller's stage-2
    // texture and flag found before BeforeRender put the water clip texture there (tex 0: none, AfterRender
    // writes 0 / false as the original), restored by AfterRender.  A3-SIDE-03: m_bStage2Ours = BeforeRender
    // wrote stage 2 and AfterRender has not undone it yet
    struct SavedStage { sTexture *tex; bool a7; };
    SavedStage *m_pSaved;
    int   m_nSaved;
    bool  m_bStage2Ours;

    WaterReflection(sRuntimeInstance **list, unsigned int id);
    WaterReflection(WaterReflection &other);
    __forceinline virtual ~WaterReflection() { if (m_pTexture) m_pTexture->DeleteMe(); if (m_pSaved) EngFree(m_pSaved); }   // FITTED __forceinline
    virtual unsigned int GetClassID() { return WATERREFLECTION_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == WATERREFLECTION_CLASSID || sRenderController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void Action(float dt);
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) WaterReflection(*this); }
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool b);
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool b);
};

// the class object
class WaterReflectionClass : public CRuntimeProps
{
public:
    WaterReflectionClass();
    virtual unsigned int GetClassID() { return WATERREFLECTION_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id, unsigned int)
    { return new(__FILE__, __LINE__) WaterReflection(list, id); }
};

#endif // SH3CONTROLLERS_WATERREFLECTION_H
