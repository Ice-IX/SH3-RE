// Lod.cpp - "Lod" (SH3Controllers.act, __FILE__ .\Lod.cpp; EngAlloc line 51 must stay).
#include <stdlib.h>
#include <math.h>
#include "Lod.h"

// the impostor camera: only gives sCamera its local vtable copy (FITTED, as LabelIniFile)
class LodCamera : public sCamera
{
public:
    LodCamera(sObject *parent, sGeometry *geom, float a, float b, float c, float d, float e, float f, float g, float h)
        : sCamera(parent, geom, a, b, c, d, e, f, g, h) {}
};

// "TexLod" + the controller's address in hex (only the hex part is used as the name)
// FUNCTION: SH3CONTROLLERS 0x1000a8f0
sTexture *CreateLodTexture(Lod *lod)
{
    char name[] = "TexLodaaaaaaaa";
    return Tex.AddTexture(itoa((int)lod, name + 6, 16), 0, (MatFlag)0x20, (TexFormat)5, 0x80, 0x40, (DataFormat)6,
                          (TexType)0, 1, true);
}

LodClass g_LodClass;

// FUNCTION: SH3CONTROLLERS 0x1000a9a0
sRuntimeClass *Lod::GetRuntimeClass() { return &g_LodClass; }

// FUNCTION: SH3CONTROLLERS 0x1000a9f0
Lod::Lod(sRuntimeInstance **list, unsigned int) : sRenderController(list),
    m_Mat(0xFFFFFFFF, 0, 0.0f, 0.0f, 0.0f, 0x40, 0, 0)
{
    m_bInit = false;
    if (!g_LodClass.m_pCamera)
    {
        // "Lod" (no properties): an impostor.  Instead of drawing the object's geometry every
        // frame, BeforeRender renders the object once into a private 128 x 64 texture
        // ("TexLod<address>") with a shared off-screen camera, and draws that image as a
        // screen-aligned quad over the object's projected bounding box.  The image is redone
        // only when the direction from which the camera sees the object has changed by more
        // than about one degree (0.01745 in unit-vector distance), so distant static objects
        // cost one quad per frame.  The impostor camera is created by the first instance
        // (it belongs to the class object and is deleted with it) and copies the scene
        // camera's projection for each re-render.
        //
        // (These comment lines are padding: the EngAlloc call below stays on line 51.)
        //
//
//
//
//
        g_LodClass.m_pCamera = new(__FILE__, __LINE__) LodCamera(0, 0, 0.0f, 0.0f, 1.0f, 1.0f, 10.0f, 0.1f, 1.0f, 1.0f);
        g_LodClass.m_pCamera->Remove();
    }
    m_LastDir[0] = 100.0f; m_LastDir[1] = 100.0f; m_LastDir[2] = 100.0f;
}

// FUNCTION: SH3CONTROLLERS 0x1000ab20
Lod::Lod(Lod &other) : sRenderController(other), m_Mat(0xFFFFFFFF, 0, 0.0f, 0.0f, 0.0f, 0x40, 0, 0)
{
    m_bInit = false;
    for (int i = 0; i < 3; i++) m_LastDir[i] = 100.0f;
}

// FUNCTION: SH3CONTROLLERS 0x1000ab80
inline void LodSetVec /* FITTED (sw2 pass): the corners are set through an inline (x, y, z) helper; the original loads z and y on the x87 stack, x through ecx */(float *v, float x, float y, float z) { v[0] = x; v[1] = y; v[2] = z; } void Lod::Action(float dt)
{
    if (m_bInit)
        return;
    float *bb = (float *)((char *)FLD(void *, target, 0x28) + 0x70);   // min[3], max[3]
    LodSetVec(m_Corners[0], bb[0], bb[1], bb[2]);
    LodSetVec(m_Corners[1], bb[3], bb[1], bb[2]);
    LodSetVec(m_Corners[2], bb[0], bb[4], bb[2]);
    LodSetVec(m_Corners[3], bb[3], bb[4], bb[2]);
    LodSetVec(m_Corners[4], bb[0], bb[1], bb[5]);
    LodSetVec(m_Corners[5], bb[3], bb[1], bb[5]);
    LodSetVec(m_Corners[6], bb[0], bb[4], bb[5]);
    LodSetVec(m_Corners[7], bb[3], bb[4], bb[5]);
    m_Mat.textures[0] = CreateLodTexture(this);
    m_Mat.textures[0]->refcount++;
    m_bInit = true;
}

// FUNCTION: SH3CONTROLLERS 0x1000ac90
bool Lod::BeforeRender(sCamera *cam, Transform3D *tr, bool b)
{
    sObject *obj = (sObject *)target;
    float *g = (float *)FLD(void *, obj, 0x28);
    if (!b)
        return false;
    float *m = (float *)tr;
    if (m[6] * g[0x88 / 4] + m[7] * g[0x8C / 4] + m[8] * g[0x90 / 4] + m[11] > 2 * g[0x94 / 4])
    {
        float p[8][3];
        float mn[2], mx[2];
        for (int i = 0; i < 8; i++)
        {
            float *c = m_Corners[i];
            float z = m[7] * c[1] + m[6] * c[0]; p[i][2] = z + m[8] * c[2] + m[11];
            float x = m[0] * c[0] + m[2] * c[2]; p[i][0] = x + m[1] * c[1] + m[9];
            float y = m[4] * c[1] + m[5] * c[2]; p[i][1] = y + m[3] * c[0] + m[10];
            float *v = p[i]; cam->ProjectToViewport(v, p[i]);
            if (i == 0)
            {
                mn[0] = mx[0] = p[0][0];
                mn[1] = mx[1] = p[0][1];
            }
            else
            {   // (sic) the y extent is tested against the x coordinate; the extent is not used
                if (mn[0] > *v) mn[0] = p[i][0];
                if (mx[0] < *v) mx[0] = p[i][0];
                if (mn[1] > *v) mn[1] = p[i][1];
                if (mx[1] < *v) mx[1] = p[i][1];
            }
        }
        float dir[3];
        VectorInverseTransform(dir, *(Transform3D *)((char *)obj + 0x6C), *(float (*)[3])((char *)cam + 0x90));
        Normalize(dir, dir);
        float dx = dir[0] - m_LastDir[0], dy = dir[1] - m_LastDir[1], dz = dir[2] - m_LastDir[2];
        if (sqrt(dx * dx + dy * dy + dz * dz) > 0.017453292f)
        {
            m_LastDir[0] = dir[0]; m_LastDir[1] = dir[1]; m_LastDir[2] = dir[2];
            // the impostor camera is re-read from the class object for every call (as the original)
            *(Transform3D *)((char *)g_LodClass.m_pCamera + 0x6C) = *(Transform3D *)((char *)cam + 0x6C);
            g_LodClass.m_pCamera->SetWorld(FLD(sObject *, cam, 0x108));
            g_LodClass.m_pCamera->SetParameters(0, 0, 1.0f, 1.0f, FLD(float, cam, 0xD4), FLD(float, cam, 0xE0),
                                                FLD(float, cam, 0xE4), FLD(float, cam, 0xEC), 0, 0);
            g_LodClass.m_pCamera->SetRenderTarget(m_Mat.textures[0], 0, 0, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
            g_LodClass.m_pCamera->ClearViewport(1, 0, 0);
            Stop();
            g_LodClass.m_pCamera->LowRender(obj, 1);
            Reset();
            g_LodClass.m_pCamera->ReleaseRenderTarget();
            m_Mat.Update();
        }
        cam->BeginDrawPrimitive(&m_Mat, 4, false);
        cam->DrawBitmap(0.0f, 200.0f, -1.0f, -1.0f, -1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f);
        cam->EndDrawPrimitive();
    }
    return true;
}

// Header (Lod.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x1000a960
// Lod::GetClassID (folded with LodClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x1000a970
// Lod::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x1000a9b0
// LodClass::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x1000aab0
// LodCamera::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x1000aad0
// Lod::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x1000b000
// Lod::Clone
// FUNCTION: SH3CONTROLLERS 0x1000b030
// LodClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x10014380
//   dynamic initializer ($E1)
// FUNCTION: SH3CONTROLLERS 0x10014970
//   dynamic initializer ($E2)
