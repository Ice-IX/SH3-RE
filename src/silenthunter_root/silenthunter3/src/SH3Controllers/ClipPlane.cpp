// ClipPlane.cpp - "ClipPlane" (SH3Controllers.act; no __FILE__ of its own: the TU is placed by
// the alphabetical link order between CityLights and ConfigureBumpMap, 0x10004eb0-0x10005190;
// file name not attested).
#include "ClipPlane.h"
#include "../Stability/Stability.h"
// the 1x2 texels of the clip texture (.data 0x1001f118; FITTED: name and element type)
unsigned int g_ClipPlaneTexels[2] = { 0, 0xFFFFFFFF };

ClipPlaneClass g_ClipPlaneClass;

// FUNCTION: SH3CONTROLLERS 0x10004ef0
sRuntimeClass *ClipPlane::GetRuntimeClass() { return &g_ClipPlaneClass; }

// FUNCTION: SH3CONTROLLERS 0x10004f00
void ClipPlane::AfterRender(sCamera *cam, Transform3D *tr, bool b)
{
    sCamera::EnableTexGen(2, 0, 2, (TexGenMode)(m_bFlag ? 4 : 3), 0, 0, 0);
}

// FUNCTION: SH3CONTROLLERS 0x10004f30
void ClipPlane::Action(float dt)
{
    STAB_RET(!target || !((sObject *)target)->geometry) if (m_bInit)   // COL-79: an object without geometry
        return;
    sObject *obj = (sObject *)target;
    sTexture *tex = Tex.AddTexture("ClipPlane", (char *)g_ClipPlaneTexels, (MatFlag)0x20, (TexFormat)9, 1, 2,
        (DataFormat)0, (TexType)0, 1, true);
    for (int i = 0; i < obj->geometry->numMaterials; i++)
    {
        if (obj->geometry->materials[i]->textures[2])
            continue;
        obj->geometry->materials[i]->textures[2] = tex;
        tex->refcount++;
        obj->geometry->materials[i]->_unk_0xa7 = true;
        obj->geometry->materials[i]->SetTexEnvFunction(2, (RGBAFunc)5, (RGBASource)0, (RGBASource)3, (RGBASource)1,
            (RGBAOp)2, (RGBAOp)2, (RGBAOp)0, (RGBAScale)0, (RGBAFunc)5, (RGBASource)0, (RGBASource)3, (RGBASource)1,
            (RGBAOp)0, (RGBAOp)0, (RGBAScale)0);
    }
    m_bInit = true;
}

// How the clipping works: a 1x2 texture (transparent, opaque) is put on texture stage 2 of the
// materials (Action, once); BeforeRender sets up a texture coordinate generation whose second
// coordinate is the signed distance to the plane (normal m_Plane.xyz in the target's space,
// offset m_Plane.w, + 0.5 so the texel boundary lies on the plane).  The part of the object on
// the negative side samples the transparent texel and disappears (e.g. to hide what is below
// a water line).  The class has no properties (plain sRuntimeClass): default plane y = 0.1.
// FUNCTION: SH3CONTROLLERS 0x10005090
bool ClipPlane::BeforeRender(sCamera *cam, Transform3D *tr, bool b)
{
    sObject *obj = (sObject *)target;
    Quat planes[2];
    planes[0].x = planes[0].y = planes[0].z = 0;
    planes[0].w = 0;
    float (&n)[3] = *(float (*)[3])&m_Plane.x;
    VectorInverseRotate(*(float (*)[3])&planes[1].x, obj->world.m, n);
    planes[1].w = n[0] * obj->world.t[0] + n[1] * obj->world.t[1] + n[2] * obj->world.t[2] + m_Plane.w + 0.5f;
    sCamera::EnableTexGen(2, 2, 0, (TexGenMode)(m_bFlag ? 4 : 3), planes, 0, 0);
    return true;
}

// Header (ClipPlane.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x10004eb0
// ClipPlane::GetClassID (folded with ClipPlaneClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10004ec0
// ClipPlane::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10005000
// ClipPlane::Clone
// FUNCTION: SH3CONTROLLERS 0x10005060
// ClipPlane::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x10005130
// ClipPlaneClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x10013fe0
//   dynamic initializer ($E1)
