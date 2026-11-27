// Sky.h - the sky render controller (EnvSim.act; __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\envsim\Sky.h").
// EngAlloc lines 24 (Clone) and 56 (CreateInstance) are attested: keep them in place.
#ifndef ENVSIM_SKY_H
#define ENVSIM_SKY_H
#include "EnvSim.h"

#define SKY_CLASSID 0x341631D6
#define SKY_TILES   13

// SEnvMgr's sky tile table entry (12 bytes; only the tile index is used here).
struct SkyTileDesc { int _unk0, _unk4, tile; };

// The sky dome: its material blends two tiles of a sky texture atlas (texture stages 0 and 1)
// chosen by SEnvMgr (SetTiles, SetBlend); while the owner is the main camera's reflection pass
// (Message 10) it is not drawn.
class Sky : public sRenderController
{
public:
    Sky(sRuntimeInstance **list, sRuntimeInstance *owner);
    //
    // GC-12: the copy constructor is out of line (Sky.cpp): with the fixes on it copies the properties and
    // resets the runtime members; the original copies nothing (every member of a Clone was heap garbage)
    Sky(Sky &other);
    virtual __forceinline ~Sky() { if (m_pTexture) m_pTexture->DeleteMe(); if (m_pReflTexture) m_pReflTexture->DeleteMe(); }   // FITTED: __forceinline
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) Sky(*this); }
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool render);
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool render);

    void SetTiles(SkyTileDesc *tiles);
    void SetBlend(int tile0, int tile1, float blend);
    void SetSunDirection(float *dir);

    float             m_fAlpha;             // +0x40  1.0
    sRuntimeInstance *m_pOwner;             // +0x44
    bool              m_bInit;              // +0x48
    float             m_fBlend;             // +0x4C
    int               m_nTile0;             // +0x50
    int               m_nTile1;             // +0x54
    int               m_aTiles[SKY_TILES];  // +0x58
    sTexture         *m_pTexture;           // +0x8C  the material's texture 0 (main camera)
    sTexture         *m_pReflTexture;       // +0x90  the material's texture 1 (other cameras)
};

class SkyClass : public CRuntimeProps
{
public:
    SkyClass() { ExportClass("Sky", "Sky Render Controller.", (RuntimeCategory)1001, 0); }
    virtual unsigned int GetClassID() { return SKY_CLASSID; }
    //
    //
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new(__FILE__, __LINE__) Sky(list, (sRuntimeInstance *)id0);
    }
};

#endif
