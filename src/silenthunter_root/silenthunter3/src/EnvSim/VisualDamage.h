// VisualDamage.h - damage decals (explosion traces) on a ship's surface (EnvSim.act; __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\envsim\VisualDamage.h").
// EngAlloc lines 25 (Clone) and 57 (CreateInstance) are attested: keep them in place.
#ifndef ENVSIM_VISUALDAMAGE_H
#define ENVSIM_VISUALDAMAGE_H
#include "EnvSim.h"
#include "../SH3Collisions/SH3ColManager.h"   // IExplosive, IHitListeners, SRayHit, COLMANAGER_CLASSID

#define VISUALDAMAGE_CLASSID 0x3E66FF3F

// The controller of a ship: OnHit (called by VisualDamageManager for every hit with the effect
// level of the projectile's emitter) adds a decal around the impact point to the decal mesh
// m_pDecal; AfterRender draws that mesh again over the ship with the dirt texture, through a
// texture-coordinate generator rotated by DirtRotationAngle and scaled by m_fTexScale.  Action
// loads the textures and builds the decal object on the first frame.

class VisualDamage : public sRenderController
{
public:
    VisualDamage(sRuntimeInstance **list, unsigned int);
    VisualDamage(VisualDamage &other);
    __forceinline virtual ~VisualDamage() { if (m_pDecal) m_pDecal->DeleteMe(); }    // FITTED: __forceinline
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) VisualDamage(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool render);
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool render);

    bool OnHit(SRayHit *ev, float level);

    float   m_fMaxDamage;           // +0x40  "MaxDamage"
    float   m_fMinDamage;           // +0x44  "MinDamage"
    float   m_fMinDamageAlpha;      // +0x48  "MinDamageAlpha"
    float   m_fMaxDamageRange;      // +0x4C  "MaxDamageRange"
    float   m_fMinDamageRange;      // +0x50  "MinDamageRange"
    float   m_fDirtRotationAngle;   // +0x54  "DirtRotationAngle"
    float   m_fDirtTileFactor;      // +0x58  "DirtTileFactor"
    char    m_szDirtTexture[0x20];  // +0x5C  "DirtTextureName"
    char    m_szMaskTexture[0x20];  // +0x7C  "MaskTextureName"
    bool    m_bLoaded;              // +0x9C
    sObject *m_pDecal;              // +0xA0  the decal mesh
    float   m_fTexScale;            // +0xA4
};

class VisualDamageClass : public CRuntimeProps
{
public:
    VisualDamageClass();
    virtual unsigned int GetClassID() { return VISUALDAMAGE_CLASSID; }
    //
    //
    //
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new(__FILE__, __LINE__) VisualDamage(list, id0);
    }
};

// VisualDamage::OnHit's helpers: a vertex of the hit mesh, its distance to the impact, whether a decal face uses it, its index
// in the new decal vertices (our names)
struct VDVertex
{
    float          dist;
    short          used;
    unsigned short index;
};

static inline float VDDist2(float *a, float *b)
{
    float x = a[0] - b[0];
    float y = a[1] - b[1];
    float z = a[2] - b[2];
    float s = x * x + z * z; s += y * y; return s;      // P4b: the original's (x^2 + z^2) + y^2
}

static inline float VDSqrt(float f) { float t = f, r; *(int *)&r = 0x5F3485BD - (*(int *)&t >> 1); return r * f; }   // P4b: r * the UNROUNDED f (only the bit view is stored), as the original
static inline float VDRSqrt(float f) { float r; *(int *)&r = 0x5F3485BD - (*(int *)&f >> 1); return r; }

#define VD_FACEPLANES(g)    ((float (*)[4])(g)->faces)
#define VD_FACEUV(g)        ((short (*)[3])(g)->tcIndex[0])
#define VD_FACETC(g)        ((short (*)[3])(g)->tcIndex[1])
#define VD_TEXCOORDS(g)     ((float (*)[2])(g)->texCoords)

bool StabAnyFaceInRange(sGeometry *src, float *p, float range);     // COL-25 (VisualDamage.cpp)

#endif
