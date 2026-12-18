// BumpMap.h - the "BumpMap" render controller (SH3Controllers.act; name attested by __FILE__).
// Field names follow the property names (BumpMap.cpp, BumpParamsProps); other names not attested.
#ifndef SH3CONTROLLERS_BUMPMAP_H
#define SH3CONTROLLERS_BUMPMAP_H
#include "SH3CtlCommon.h"

#define BUMPMAP_CLASSID 0x180FF4A7

// one set of bump map parameters (0x30 bytes; defaults from the BumpMap constructor 0x10003810)
struct BumpParams
{
    float        m_fHrzAngle, m_fVerAngle;          // +0x00  "LightDirection": 0, 90
    float        m_fLightDirZ;      // +0x08  10: LightDirection not converted yet; then its z (Action)
    unsigned int m_AmbientColor;    // +0x0C  0x20202080
    unsigned int m_ParallelColor;   // +0x10  0xFFFFFFFF
    float        m_fAmbientScale, m_fParallelScale; // +0x14  1, 1
    float        m_fSpecularExp;    // +0x1C  8
    float        m_fSpecularColor;  // +0x20  0
    float        m_fBackLight;      // +0x24  0
    intptr_t     m_nSavedColors;    // +0x28  saved geometry+0x64 (BeforeRender), restored by AfterRender (X3: a pointer, pointer-sized)
    bool         m_bInverse, m_bUTangent;           // +0x2C  false, true
    bool         m_bShader;         // +0x2E  true: the shader path (BeforeRender / AfterRender)
};

class BumpMap : public sRenderController
{
public:
    BumpParams m_Params;            // +0x40
    bool       m_bTangentsBuilt;    // +0x70  Action stored the tangent frames in the vertex colours
    BumpMap(sRuntimeInstance **list, uintptr_t id);   // 0x10003810
    BumpMap(BumpMap &other);                             // 0x100038c0
    virtual unsigned int GetClassID() { return BUMPMAP_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == BUMPMAP_CLASSID || sRenderController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) BumpMap(*this); }
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool b);
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool b);
};

CProperty *BumpParamsProps(int ofs);   // the property list of a BumpParams at offset ofs (0x10003400)
class BumpMapClass : public CRuntimeProps
{
public:
    BumpMapClass() { ExportClass("BumpMap", "BumpMap Action Controller. Texture0 must be a RGB Normal_map. Texture1 is the regular texture. Disables vertex color and dynamic lighting", (RuntimeCategory)1001, BumpParamsProps((int)offsetof(BumpMap, m_Params))); }
    virtual unsigned int GetClassID() { return BUMPMAP_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, uintptr_t id, uintptr_t)
    { return new(__FILE__, __LINE__) BumpMap(list, id); }
};

#endif // SH3CONTROLLERS_BUMPMAP_H
