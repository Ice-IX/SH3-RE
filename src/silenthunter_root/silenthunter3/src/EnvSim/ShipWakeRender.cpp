// ShipWakeRender.cpp - EnvSim.act, 0x10011020-0x1001198c (no __FILE__ of its own; the header is
// attested).  Statics: the vertex program text (.data 0x1002005c), two colours (0x10020060/64), the
// program object (0x100202f8, dynamic initializer 0x10014690, atexit 0x10014940; its errorText is
// tested at 0x1002032c) and the runtime class (0x10020334, initializer 0x100146d0, atexit 0x10014950;
// its ??_G is folded with GlobalWind's).
#include "ShipWakeRender.h"
#include "../Stability/Stability.h"
#include <string.h>
#include <math.h>

char *g_szShipWakeProgram =
    "vs.1.1\n"
    "dcl_position\tv0\n"
    "dcl_color0\t\tv1\n"
    "dcl_texcoord0\tv2\n"
    "dp4\t\tr0.x,\tc0,\tv0\n"
    "dp4\t\tr0.y,\tc1,\tv0\n"
    "dp4\t\tr0.z,\tc2,\tv0\n"
    "dp4\t\tr0.w,\tc3,\tv0\n"
    "mov\t\toPos,\tr0\n"
    "mad\t\toFog, -r0.w, c8.x, c8.y\n"
    "dp4\t\toT0.x, v0.xwww, c4.xzzy\n"
    "dp4\t\toT0.y, v0.zwww, c5.xzzy\n"
    "dp4\t\toT1.x, v0.xwww, c6.xzzy\n"
    "dp4\t\toT1.y, v0.zwww, c7.xzzy\n"
    "mov\t\toT2.xy, v2.xy\n"
    "mul\t\toD0, c9, v1\n";
unsigned int g_dwShipWakeColor = 0xFFFFFFFF;        // 0x10020060
unsigned int g_dwShipWakeColor2 = 0xFFFFFFFF;       // 0x10020064
sVertexProgram g_ShipWakeProgram("ShipWakeProgram", (unsigned char *)g_szShipWakeProgram, strlen(g_szShipWakeProgram), false);
ShipWakeRenderClass g_ShipWakeRenderClass;

// FUNCTION: ENVSIM 0x10011020
ShipWakeRender::ShipWakeRender(sRuntimeInstance **list, sRuntimeInstance *root) : sRenderController(list)
{
    m_pRoot = 0;
    if (root && root->GetClassID() == GAMEROOT_CLASSID)
        m_pRoot = root;
    for (int i = 0; i < 4; i++) {
        m_fScale[i] = 10.0f;
        m_vSpeed[i][0] = m_vSpeed[i][1] = 0;
        m_vOffset[i][0] = m_vOffset[i][1] = 0;
        m_pTexture[i] = 0;
    }
    m_bSkip = false;
}

// GC-12: a copy of the layers (scale, speed, offset) sharing the original's current layer textures (one more
// reference each: ShipWake replaces them with DeleteMe, the destructor DeleteMes them).
ShipWakeRender::ShipWakeRender(ShipWakeRender &o) : sRenderController(o)
{
    if (!StabOn())
        return;     // the original: nothing copied
    for (int i = 0; i < 4; i++) {
        m_fScale[i] = o.m_fScale[i];
        m_vSpeed[i][0] = o.m_vSpeed[i][0]; m_vSpeed[i][1] = o.m_vSpeed[i][1];
        m_vOffset[i][0] = o.m_vOffset[i][0]; m_vOffset[i][1] = o.m_vOffset[i][1];
        m_pTexture[i] = o.m_pTexture[i];
        if (m_pTexture[i])
            m_pTexture[i]->refcount++;
    }
    m_pRoot = o.m_pRoot;
    m_bSkip = false;
}

// FUNCTION: ENVSIM 0x100110d0
unsigned int ShipWakeRender::GetClassID() { return SHIPWAKERENDER_CLASSID; }

// FUNCTION: ENVSIM 0x100110e0
bool ShipWakeRender::IsKindOf(unsigned int classID) { return classID == SHIPWAKERENDER_CLASSID || sRenderController::IsKindOf(classID); }

// FUNCTION: ENVSIM 0x10011110
ShipWakeRender::~ShipWakeRender()
{
    sObject *obj = (sObject *)target;
    if (obj->geometry->materials[0]->textures[0])
        obj->geometry->materials[0]->textures[0] = 0;
    if (obj->geometry->materials[0]->textures[1])
        obj->geometry->materials[0]->textures[1] = 0;
    for (int i = 0; i < 4; i++)
        if (m_pTexture[i])
            m_pTexture[i]->DeleteMe();
}

// FUNCTION: ENVSIM 0x10011180
sRuntimeClass *ShipWakeRender::GetRuntimeClass() { return &g_ShipWakeRenderClass; }

// Scrolls the four foam texture layers: each layer's (u, v) offset moves by its speed
// (texture widths per second) and wraps into 0..1.  The vertex program above maps the layers in
// world x/z (c4..c7: scale and offset per layer), so the foam stays fixed to the water while the
// wake mesh moves; the wake colour (c9) is EnvColors' ShipWake colour.
// FUNCTION: ENVSIM 0x10011190
void ShipWakeRender::Action(float dt)
{
    float o;
    o = m_vOffset[0][0] -= dt * m_vSpeed[0][0];
    if (o < 0)
        o += 1.0f;
    if (o > 1.0f)
        o -= 1.0f;
    m_vOffset[0][0] = o;
    o = m_vOffset[0][1] -= dt * m_vSpeed[0][1];
    if (o < 0)
        o += 1.0f;
    if (o > 1.0f)
        o -= 1.0f;
    m_vOffset[0][1] = o;
    o = m_vOffset[1][0] -= dt * m_vSpeed[1][0];
    if (o < 0)
        o += 1.0f;
    if (o > 1.0f)
        o -= 1.0f;
    m_vOffset[1][0] = o;
    o = m_vOffset[1][1] -= dt * m_vSpeed[1][1];
    if (o < 0)
        o += 1.0f;
    if (o > 1.0f)
        o -= 1.0f;
    m_vOffset[1][1] = o;
    o = m_vOffset[2][0] -= dt * m_vSpeed[2][0];
    if (o < 0)
        o += 1.0f;
    if (o > 1.0f)
        o -= 1.0f;
    m_vOffset[2][0] = o;
    o = m_vOffset[2][1] -= dt * m_vSpeed[2][1];
    if (o < 0)
        o += 1.0f;
    if (o > 1.0f)
        o -= 1.0f;
    m_vOffset[2][1] = o;
    o = m_vOffset[3][0] -= dt * m_vSpeed[3][0];
    if (o < 0)
        o += 1.0f;
    if (o > 1.0f)
        o -= 1.0f;
    m_vOffset[3][0] = o;
    o = m_vOffset[3][1] -= dt * m_vSpeed[3][1];
    if (o < 0)
        o += 1.0f;
    if (o > 1.0f)
        o -= 1.0f;
    m_vOffset[3][1] = o;
}

#define SWR_MAT_COLOR(m) (*(unsigned int *)((char *)(m) + 0x8c))    // sMaterial +0x8C (client view: padding)

// FUNCTION: ENVSIM 0x10011370
bool ShipWakeRender::BeforeRender(sCamera *cam, Transform3D *tr, bool render)
{
    sObject *obj = (sObject *)target;
    if (m_bSkip) {
        obj->geometry->materials[0]->_unk_0xa4 = true;
        return true;
    }
    m_bSkip = true;
    if (!m_pRoot || !m_pRoot->Message(10, 0, 0)) {
        obj->geometry->_unk_0xa5 &= ~8;
        SWR_MAT_COLOR(obj->geometry->materials[0]) = g_dwShipWakeColor;
    } else {
        obj->geometry->_unk_0xa5 |= 8;
        SWR_MAT_COLOR(obj->geometry->materials[0]) = g_dwShipWakeColor2;
    }
    // fade the wake out with the distance and at grazing view angles
    sGeometry *g = obj->geometry;
    float v[3];
    v[0] = cam->world.t[0] - obj->world.t[0]; v[1] = cam->world.t[1] - obj->world.t[1]; v[2] = cam->world.t[2] - obj->world.t[2];
    v[0] -= g->center[0]; v[1] -= g->center[1]; v[2] -= g->center[2];
    float d = (float)sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    float k = (d - 100.0f) * 0.02f;
#define SWR_CLAMP01(x) (1.0f < (x) ? 1.0f : (0.0f > (x) ? 0.0f : (x)))     // FITTED name: a clamp macro
    float fade = 1.0f - SWR_CLAMP01(k);




    if (g->radius < d) {
        float h = ((float)fabs(cam->world.t[1] / (d - g->radius)) - 0.03f) * 14.285714f;
        fade = SWR_CLAMP01(h) * fade;




    }
    if (fade == 0)
        return false;
    sCamera::SetBlendFunction((BlendFunc)7, (BlendFunc)8);
    sCamera::SetAlphaFunc((Func)6, 0);
    sCamera::EnableDepthTest(false);
    g_ShipWakeProgram.Enable();
    if (g_ShipWakeProgram.errorText) {
        cam->WriteText(10, 300, -1, g_ShipWakeProgram.errorText, (unsigned int)-1, -1);
        return false;
    }
    float c[10][4];
    float sx = *(float *)((char *)cam + 0xf0);
    c[0][0] = sx * tr->m[0][0];
    c[0][1] = sx * tr->m[0][1];
    c[0][2] = sx * tr->m[0][2];
    c[0][3] = tr->t[0] * *(float *)((char *)cam + 0xf0);
    float sy = *(float *)((char *)cam + 0xf4);
    c[1][0] = sy * tr->m[1][0];
    c[1][1] = sy * tr->m[1][1];
    c[1][2] = sy * tr->m[1][2];
    c[1][3] = tr->t[1] * *(float *)((char *)cam + 0xf4);
    float sz = *(float *)((char *)cam + 0xf8);
    c[2][0] = sz * tr->m[2][0];
    c[2][1] = sz * tr->m[2][1];
    c[2][2] = sz * tr->m[2][2];
    c[2][3] = *(float *)((char *)cam + 0xf8) * tr->t[2] + *(float *)((char *)cam + 0xfc);
    c[3][0] = tr->m[2][0];
    c[3][1] = tr->m[2][1];
    c[3][2] = tr->m[2][2];
    c[3][3] = tr->t[2];
    // layers 1 and 2
    c[4][0] = 1.0f / m_fScale[0];
    c[4][1] = m_vOffset[0][0];
    c[4][2] = 0;
    c[4][3] = 0;
    c[5][0] = c[4][0];
    c[5][1] = m_vOffset[0][1];
    c[5][2] = 0;
    c[5][3] = 0;
    c[6][0] = 1.0f / m_fScale[1];
    c[6][1] = m_vOffset[1][0];
    c[6][2] = 0;
    c[6][3] = 0;
    c[7][0] = c[6][0];
    c[7][1] = m_vOffset[1][1];
    c[7][2] = 0;
    c[7][3] = 0;
    c[8][0] = 1.0f / (sCamera::fogZmax - sCamera::fogZmin);
    c[8][1] = c[8][0] * sCamera::fogZmax;
    c[9][0] = 1.0f;
    c[9][1] = 1.0f;
    c[9][2] = 1.0f;
    c[9][3] = fade;
    sVertexProgram::LoadVParameters((VParamClass)0, (VParamType)0, 0, 10, c);
    if (((sObject *)target)->geometry->materials[0]->textures[0] != (sTexture *)m_pTexture[0])
        ((sObject *)target)->geometry->materials[0]->textures[0] = (sTexture *)m_pTexture[0];
    if (((sObject *)target)->geometry->materials[0]->textures[1] != (sTexture *)m_pTexture[1])
        ((sObject *)target)->geometry->materials[0]->textures[1] = (sTexture *)m_pTexture[1];
    cam->LowRender(obj, 0);
    // layers 3 and 4 (drawn by the normal render)
    c[4][0] = 1.0f / m_fScale[2];
    c[4][1] = m_vOffset[2][0];
    c[4][2] = 0;
    c[4][3] = 0;
    c[5][0] = c[4][0];
    c[5][1] = m_vOffset[2][1];
    c[5][2] = 0;
    c[5][3] = 0;
    c[6][0] = 1.0f / m_fScale[3];
    c[6][1] = m_vOffset[3][0];
    c[6][2] = 0;
    c[6][3] = 0;
    c[7][0] = c[6][0];
    c[7][1] = m_vOffset[3][1];
    c[7][2] = 0;
    c[7][3] = 0;
    sVertexProgram::LoadVParameters((VParamClass)0, (VParamType)0, 0, 10, c);
    if (((sObject *)target)->geometry->materials[0]->textures[0] != (sTexture *)m_pTexture[2])
        ((sObject *)target)->geometry->materials[0]->textures[0] = (sTexture *)m_pTexture[2];
    if (((sObject *)target)->geometry->materials[0]->textures[1] != (sTexture *)m_pTexture[3])
        ((sObject *)target)->geometry->materials[0]->textures[1] = (sTexture *)m_pTexture[3];
    obj->geometry->materials[0]->_unk_0xa4 = true;
    return true;
}

// FUNCTION: ENVSIM 0x10011890
void ShipWakeRender::AfterRender(sCamera *cam, Transform3D *tr, bool render)
{
    if (m_bSkip) {
        m_bSkip = false;
        return;
    }
    if (!g_ShipWakeProgram.errorText)
        sVertexProgram::Disable();
    ((sObject *)target)->geometry->materials[0]->_unk_0xa4 = false;
    sCamera::SetBlendFunction((BlendFunc)0, (BlendFunc)0);
    sCamera::SetAlphaFunc((Func)0, 0);
    sCamera::EnableDepthTest(true);
}

// In-class members emitted with the vftables (bound by sh3match):
// FUNCTION: ENVSIM 0x100118f0
// ShipWakeRender::Clone
// FUNCTION: ENVSIM 0x10011930
// ShipWakeRenderClass::CreateInstance
// FUNCTION: ENVSIM 0x10011970
// ??_GShipWakeRender
// FUNCTION: ENVSIM 0x10014690
// dynamic initializer
