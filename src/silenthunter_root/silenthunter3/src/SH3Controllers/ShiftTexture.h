// ShiftTexture.h - the "ShiftTexture" render controller: scrolls the texture coordinates of a
// texture unit (__FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\sh3controllers\
// ShiftTexture.h"; EngAlloc lines 29 (Clone) and 40 (CreateInstance) must stay).  Names not
// attested except the class and property names.
#ifndef SH3CONTROLLERS_SHIFTTEXTURE_H
#define SH3CONTROLLERS_SHIFTTEXTURE_H
#include "SH3CtlCommon.h"
#define SHIFTTEXTURE_CLASSID 0x2A055241

class ShiftTexture : public sRenderController
{
public:
    int   m_nTexUnit;               // +0x40  "TexUnit" (the copy constructor resets it)
    float m_fUSpeed, m_fVSpeed;     // +0x44  "USpeed", "VSpeed"
    float m_f4C;                    // +0x4C
    float m_fU, m_fV, m_fW;         // +0x50  texture translation
    float m_fTU, m_fTV;             // +0x5C  time

    __forceinline ShiftTexture(sRuntimeInstance **list) : sRenderController(list)   // FITTED __forceinline; FITTED pointer-local zeros (store order, rsw pass)
    { float *s = &m_fVSpeed; s[0] = 0; s[1] = 0; m_fUSpeed = 0.2f; float *v = &m_fU; v[2] = 0; v[1] = 0; v[0] = 0; m_fTV = 0; m_fTU = 0; m_nTexUnit = 0; }
    __forceinline ShiftTexture(ShiftTexture &other) : sRenderController(other)   // FITTED __forceinline; FITTED copy/zero loops (store order, rsw pass)
    { for (int i = 0; i < 3; i++) (&m_fUSpeed)[i] = (&other.m_fUSpeed)[i]; for (int j = 2; j >= 0; j--) (&m_fU)[j] = 0; m_fTV = 0; m_fTU = 0; m_nTexUnit = STAB_SEL(other.m_nTexUnit, 0); }   // GC-13 (STAB macros: ShiftTexture.cpp, the only includer, includes Stability.h first)
    virtual ~ShiftTexture() {}
    virtual unsigned int GetClassID() { return SHIFTTEXTURE_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SHIFTTEXTURE_CLASSID || sRenderController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) ShiftTexture(*this); }
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool b);
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool b);
};

class ShiftTextureClass : public CRuntimeProps
{
public:
    ShiftTextureClass();
    virtual unsigned int GetClassID() { return SHIFTTEXTURE_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    { return new(__FILE__, __LINE__) ShiftTexture(list); }
};

#endif // SH3CONTROLLERS_SHIFTTEXTURE_H
