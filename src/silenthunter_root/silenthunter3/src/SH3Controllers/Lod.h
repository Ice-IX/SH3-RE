// Lod.h - "Lod" render controller: the object is drawn as a billboard of its image rendered into a
// texture (re-rendered when the view direction changes by more than a degree).  EngAlloc lines 30 and 42 must stay.  Names not attested.
#ifndef SH3CONTROLLERS_LOD_H
#define SH3CONTROLLERS_LOD_H
#include "SH3CtlCommon.h"

#define LOD_CLASSID 0x3237CC6F

class Lod : public sRenderController
{
public:
    sMaterial m_Mat;                // +0x40   textures[0] = the impostor texture (+0x90)
    float     m_Corners[8][3];      // +0xE8   the geometry's bounding box corners
    bool      m_bInit;              // +0x148
    float     m_LastDir[3];         // +0x14C  view direction of the last render (100 = none)

    Lod(sRuntimeInstance **list, unsigned int id);
    Lod(Lod &other);
    __forceinline virtual ~Lod()   // FITTED __forceinline (the original ??_G inlines it)
    { if (m_Mat.textures[0]) m_Mat.textures[0]->DeleteMe(); m_Mat.textures[0] = 0; }
    virtual unsigned int GetClassID() { return LOD_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == LOD_CLASSID || sRenderController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool b);
//
//
//
//
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) Lod(*this); }
};

class LodClass : public CRuntimeProps
{
public:
    sCamera *m_pCamera;             // +0x1C  renders the impostors (shared by all instances)
    LodClass() { ExportClass("Lod", "Lod Render Controller.", (RuntimeCategory)1001, 0); m_pCamera = 0; }
    virtual ~LodClass() { delete m_pCamera; }
    virtual unsigned int GetClassID() { return LOD_CLASSID; }
//
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    { return new(__FILE__, __LINE__) Lod(list, id0); }
};

#endif // SH3CONTROLLERS_LOD_H
