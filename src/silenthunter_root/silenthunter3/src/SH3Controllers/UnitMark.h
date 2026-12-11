// UnitMark.h - the "UnitMark" render controller CUnitMark: draws a mark (tga) over its unit when
// the unit is below a depth (header name not attested; the Clone/CreateInstance allocations are
// TRuntime.h's).  Member names follow the property names.
#ifndef SH3CONTROLLERS_UNITMARK_H
#define SH3CONTROLLERS_UNITMARK_H
#include "SH3CtlCommon.h"
#include "../Utils/TRuntime.h"

class CUnitMark;
typedef TRuntime<CUnitMark, (int)0x11409947, sRenderController, CRuntimeProps> UnitMarkBase;

class CUnitMark : public UnitMarkBase
{
public:
    char  m_TgaFile[0x104];         // +0x048  "Tga_file"
    float m_fXDim;                  // +0x14C  "XDim"
    float m_fYDim;                  // +0x150  "YDim"
    float m_fDepth;                 // +0x154  "Depth"
    float m_fWaterY;                // +0x158  highest sea height seen under the unit
    sMaterial *m_pMaterial;         // +0x15C
    bool  m_b160;                   // +0x160
    // COL-88: the converted Depth / XDim / YDim (x 0.1, x 0.05, x 0.05) with the fixes on; the original converts
    // the properties in place, so a clone of a running mark (the copy clears m_bFlag) shrank them again
    float m_fDepthW, m_fXDimW, m_fYDimW;

    CUnitMark(sRuntimeInstance **list, sObject *owner);
    CUnitMark(CUnitMark &other);
    __forceinline virtual ~CUnitMark() { if (m_pMaterial) delete m_pMaterial; }   // FITTED __forceinline
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool b);
};

#include "CtlScene.h"   // CtlScene (ours, after the __LINE__ users)

#endif // SH3CONTROLLERS_UNITMARK_H
