// Caustics.h - the "Caustics" render controller: an animated 8x4 frame caustics texture (from
// data/misc/caustics.tga) projected on the materials of the object (texture stage 2, texgen).
// EngAlloc lines 31 and 48 must stay.  Names not attested.
#ifndef SH3CONTROLLERS_CAUSTICS_H
#define SH3CONTROLLERS_CAUSTICS_H
#include "SH3CtlCommon.h"

#define CAUSTICS_CLASSID 0x2FE9712E

class Caustics : public sRenderController
{
public:
    sTexture    *m_pTex;            // +0x40
    Transform3D  m_Tr;              // +0x44  texgen ("ScaleX" +0x44, "ScaleZ" +0x4C, "ScaleY" +0x54, "OffsetY" +0x6C)
    float        m_fFPS;            // +0x78  "FPS"
    float        m_LastPos[3];      // +0x7C
    sVirtual    *m_pOwner;          // +0x88  CreateInstance's id0, asked Message(10)

    Caustics(sRuntimeInstance **list, unsigned int id);
    Caustics(Caustics &other);
    __forceinline virtual ~Caustics() { if (m_pTex) m_pTex->DeleteMe(); }   // FITTED __forceinline
    virtual unsigned int GetClassID() { return CAUSTICS_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == CAUSTICS_CLASSID || sRenderController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool b);
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool b);
// BeforeRender puts the caustics texture on stage 2 with a texgen from m_Tr; AfterRender removes
// it again.  Properties and behaviour: Caustics.cpp.
// (These comment lines keep Clone's EngAlloc on its original line, 31.)
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) Caustics(*this); }
};

class CausticsClass : public CRuntimeProps
{
public:
    char  *m_pData;                 // +0x1C  the 256x128 luminance frames (32 of 64x64)
    float  m_fTime;                 // +0x20  animation time in frames
    int    m_nFrame;                // +0x24  frame in the texture
    bool   m_bDirty;                // +0x28  a caustics object was rendered since the last update

    CausticsClass();
    virtual ~CausticsClass() { if (m_pData) delete[] m_pData; }
    virtual unsigned int GetClassID() { return CAUSTICS_CLASSID; }
//
//
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    { return new(__FILE__, __LINE__) Caustics(list, id0); }
};

#endif // SH3CONTROLLERS_CAUSTICS_H
