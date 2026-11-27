// Sun.cpp - EnvSim.act, 0x10011f50-0x100123ea (no __FILE__ of its own; the header is attested).
// The runtime class is a plain sRuntimeClass (dynamic initializer 0x10014740, atexit
// 0x10014970); its GetClassID and ??_G are folded (ICF) with Sun::GetClassID and GlobalWind's.
// AfterRender's static flare material (0x10020368, guard 0x10020410, atexit 0x10014980) makes
// cl emit the render functions after the in-class members.
#include "Sun.h"
#include "../Stability/Stability.h"

SunClass g_SunClass;

// GC-12: a copy of the colours and the reflection fade; the first Action sets up the (shared) materials again
// and finds the copy's own halo child, as for a new instance.
Sun::Sun(Sun &o) : sRenderController(o)
{
    if (!StabOn())
        return;     // the original: nothing copied
    m_dwColor = o.m_dwColor;
    m_dwHaloColor = o.m_dwHaloColor;
    m_f48 = o.m_f48;
    m_bInit = false;
    m_pHalo = 0;
    m_fReflection = o.m_fReflection;
}

// FUNCTION: ENVSIM 0x10011f50
unsigned int Sun::GetClassID() { return SUN_CLASSID; }

// FUNCTION: ENVSIM 0x10011f60
bool Sun::IsKindOf(unsigned int classID) { return classID == SUN_CLASSID || sRenderController::IsKindOf(classID); }

// FUNCTION: ENVSIM 0x10011f90
sRuntimeClass *Sun::GetRuntimeClass() { return &g_SunClass; }

// FUNCTION: ENVSIM 0x10011fa0
void Sun::Action(float dt)
{
    sObject *obj = (sObject *)target;
    sGeometry *geom = obj->geometry;
    sMaterial *mat = geom->materials[0];
    if (!m_bInit) {
        geom->_unk_0xa5 |= 4;
        mat->_unk_0xa4 = false;
        mat->SetTexEnvFunction(0, (RGBAFunc)5, (RGBASource)0, (RGBASource)1, (RGBASource)1, (RGBAOp)2,
                               (RGBAOp)2, (RGBAOp)0, (RGBAScale)0, (RGBAFunc)5, (RGBASource)0,
                               (RGBASource)1, (RGBASource)1, (RGBAOp)0, (RGBAOp)0, (RGBAScale)0);
        *(unsigned int *)((char *)mat + 0x80) = m_dwColor | 0xFF;
        m_pHalo = obj->child;
        if (m_pHalo) {
            m_pHalo->geometry->materials[0]->_unk_0xa4 = false;
            m_pHalo->visible = false;
            m_pHalo->geometry->materials[0]->SetTexEnvFunction(0, (RGBAFunc)5, (RGBASource)0, (RGBASource)1,
                (RGBASource)1, (RGBAOp)2, (RGBAOp)2, (RGBAOp)0, (RGBAScale)0, (RGBAFunc)5, (RGBASource)0,
                (RGBASource)1, (RGBASource)1, (RGBAOp)0, (RGBAOp)0, (RGBAScale)0);
            *(unsigned int *)((char *)m_pHalo->geometry->materials[0] + 0x80) = m_dwColor;
        }
        m_bInit = true;
    }
    ColorToQuat(m_dwHaloColor, *(Quat *)mat->colorVec, true);
}

// FUNCTION: ENVSIM 0x10012160
bool Sun::BeforeRender(sCamera *cam, Transform3D *tr, bool render)
{
    sCamera::SetBlendFunction((BlendFunc)7, (BlendFunc)8);
    sCamera::SetAlphaFunc((Func)6, 0.0f);
    for (int i = 0; i < 3; i++) {
        float s = m_f48;
        tr->m[i][0] *= s;
        tr->m[i][1] *= s;
        tr->m[i][2] *= s;
    }
    *(unsigned int *)((char *)((sObject *)target)->geometry->materials[0] + 0x80) = m_dwColor | 0xFF;
    if (sCamera::camlist == cam)
        return true;
    return false;
}

// FUNCTION: ENVSIM 0x10012200
// After the disc: a 40x40 pixel quad at the sun's screen position when it is in view, drawn with
// colour mask 1 and depth writes off (its purpose is not visible in this code).
void Sun::AfterRender(sCamera *cam, Transform3D *tr, bool render)
{
    sCamera::SetBlendFunction((BlendFunc)0, (BlendFunc)0);
    sCamera::SetAlphaFunc((Func)0, 0.0f);
    float p[3];
    VectorInverseTransform(p, cam->world, ((sObject *)target)->world.t);
    if (cam->ProjectToViewport(p, p)) {
        sCamera::SetColorMask(1);
        sCamera::EnableDepthWrite(false);
        static sMaterial s_flare(0xFFFFFFFF, 0, 0, 0, 0, 0, 0, 0);
        cam->BeginDrawPrimitive(&s_flare, 4, false);
        cam->DrawBitmap(cam->viewportLeft + (p[0] - 20.0f), cam->viewportTop + p[1] + 20.0f, 40.0f, 40.0f, -1.0f,
                        1.0f, 1.0f, 1.0f, 0, 0, 0, 1.0f, 1.0f);
        cam->EndDrawPrimitive();
        sCamera::EnableDepthWrite(true);
        sCamera::SetColorMask(0xF);
    }
}

// FUNCTION: ENVSIM 0x10012340
// Called by SEnvMgr::UpdateSun: places the sun disc at `dir` (the sun position on the sky sphere,
// relative to the camera), facing the camera, with its colour, halo colour (alpha = halo
// strength), reflection strength and size factor (larger near the horizon, "SunRelativeSize").
void Sun::SetParams(float *dir, unsigned int color, unsigned int haloColor, float reflection, float scale)
{
    m_f48 = scale;
    m_dwColor = color;
    m_dwHaloColor = haloColor;
    m_fReflection = reflection;
    sObject *obj = (sObject *)target;
    float *t = obj->local.t;
    t[0] = dir[0];
    t[1] = dir[1];
    t[2] = dir[2];
    float x[3] = { 1.0f, 0, 0 };
    float n[3];
    FastNormalize(n, obj->local.t);
    n[0] = -n[0];
    n[1] = -n[1];
    n[2] = -n[2];
    GetMatrix(obj->local.m, n, x, (GetMatrixMode)5);
    obj->local.flag = true;
    obj->UpdateMatrix(1);
}

// In-class members emitted with the vftables (bound by sh3match):
// FUNCTION: ENVSIM 0x10012090
// Sun::Clone
// FUNCTION: ENVSIM 0x100120d0
// SunClass::CreateInstance
// FUNCTION: ENVSIM 0x10012130
// ??_GSun
