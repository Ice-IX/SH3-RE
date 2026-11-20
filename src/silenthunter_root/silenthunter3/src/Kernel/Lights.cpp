// Lights.cpp - Kernel.dll's lights object (real file name unknown; chosen name).
//
// LTCG object 0x10005e40-0x1000705f, between the first object (Kernel.cpp) and Load.cpp.  It
// opens with the header inlines of sLight and the four light classes (their vftables and ??_E
// are emitted only here: this object defines sLight's constructors), then sLight's members,
// the Affect tests and the device light-state code.  Its dynamic initializer (0x10047930, the
// first one) constructs the light-state table at 0x100776a0 (0x100069c0).
//
// The device code (0x100069c0-0x1000705f) uses the Direct3D 9 headers (KernelImpl_D3D.h): the
// light-state table LightTable and its ctor, UpdateLightColor/TouchLight/ActivateLight (LTCG
// register conventions) and SetLightingParameters.  0x10006a50 is the compiler's `vector
// constructor iterator' (also called by d3dx9).  ActivateLight and its helpers only appear in a
// scratch link once OTLENG_dx.CPP's sCamera::LowRender calls them (still a STUB there).
// Verify with: python re/tools/ltcgmatch.py Kernel.cpp Lights.cpp Load.cpp Runtime.cpp Object.cpp
//   Math.cpp --report-only Lights.cpp
#define KERNEL_NO_INPUT
#define KERNEL_NO_ANSWER
#include <math.h>
#include "KernelImpl_D3D.h"      // VectorCopy (header inline), Direct3D 9

// ---------------------------------------------------------------------------
// Header inlines (Kernel.h, KERNEL_EXPORTS view), at the class definitions.
// FUNCTION: KERNEL 0x10005e40 sLight::GetClassID
// FUNCTION: KERNEL 0x10005e50 sLight::IsKindOf
// FUNCTION: KERNEL 0x10005e80 sLight::operator=
// FUNCTION: KERNEL 0x10005f30 sAmbientLight::sAmbientLight(sObject *, ...)
// FUNCTION: KERNEL 0x10005f60 sAmbientLight::sAmbientLight(sAmbientLight &)
// FUNCTION: KERNEL 0x10005f80 sAmbientLight::GetClassID
// FUNCTION: KERNEL 0x10005f90 sAmbientLight::IsKindOf
// FUNCTION: KERNEL 0x10005fd0 sAmbientLight::Clone
// FUNCTION: KERNEL 0x10006020 sLight::~sLight (= the four lights by ICF)
// FUNCTION: KERNEL 0x10006030 sAmbientLight::operator= (= sParallelLight by ICF)
// FUNCTION: KERNEL 0x10006050 sSphericalLight::sSphericalLight(sObject *, ...)
// FUNCTION: KERNEL 0x10006090 sSphericalLight::sSphericalLight(sSphericalLight &)
// FUNCTION: KERNEL 0x100060c0 sSphericalLight::GetClassID
// FUNCTION: KERNEL 0x100060d0 sSphericalLight::IsKindOf
// FUNCTION: KERNEL 0x10006110 sSphericalLight::Clone
// FUNCTION: KERNEL 0x10006170 sSphericalLight::operator=
// FUNCTION: KERNEL 0x100061a0 sSphericalLight::`vector deleting destructor'
// FUNCTION: KERNEL 0x10006220 sParallelLight::sParallelLight(sObject *, ...)
// FUNCTION: KERNEL 0x10006250 sParallelLight::sParallelLight(sParallelLight &)
// FUNCTION: KERNEL 0x10006270 sParallelLight::GetClassID
// FUNCTION: KERNEL 0x10006280 sParallelLight::IsKindOf
// FUNCTION: KERNEL 0x100062c0 sParallelLight::Clone
// FUNCTION: KERNEL 0x10006310 sParallelLight::`vector deleting destructor' (= sLight, sAmbientLight)
// FUNCTION: KERNEL 0x10006390 sConicLight::sConicLight(sObject *, ...)
// FUNCTION: KERNEL 0x100063e0 sConicLight::sConicLight(sConicLight &)
// FUNCTION: KERNEL 0x10006420 sConicLight::GetClassID
// FUNCTION: KERNEL 0x10006430 sConicLight::IsKindOf
// FUNCTION: KERNEL 0x10006470 sConicLight::Clone
// FUNCTION: KERNEL 0x100064e0 sConicLight::operator=
// FUNCTION: KERNEL 0x10006510 sConicLight::`vector deleting destructor'

LightParam sLight::lParam[4] = { (LightParam)0 };   // 0x1006ba48

// d = k * s
static inline void VectorScale(float (&d)[3], float (&s)[3], float k)
{
    d[0] = k * s[0];
    d[1] = k * s[1];
    d[2] = k * s[2];
}

// FUNCTION: KERNEL 0x10006590
sLight::sLight(sObject *parent, sGeometry *geom, unsigned int c, float i, sRuntimeInstance **list)
    : sObject(parent, geom, list)
{
    intensity = i;
    ColorToVector(c, color, sCamera::MaxColor == 1.0f);
    VectorScale(lit, color, intensity);
    float *c3 = color;
    diffuse[0] = c3[0];
    diffuse[1] = c3[1];
    diffuse[2] = c3[2];
    dirty = true;
    slot = -1;
}

// FUNCTION: KERNEL 0x10006640
sLight::sLight(sLight &other) : sObject(other)
{
    intensity = other.intensity;
    lit[0] = other.lit[0];
    lit[1] = other.lit[1];
    lit[2] = other.lit[2];
    color[0] = other.color[0];
    color[1] = other.color[1];
    color[2] = other.color[2];
    diffuse[0] = other.diffuse[0];
    diffuse[1] = other.diffuse[1];
    diffuse[2] = other.diffuse[2];
    dirty = false;
    slot = -1;
}

// FUNCTION: KERNEL 0x100066f0
void sLight::UpdateColor()
{
    if (dirty) {
        dirty = false;
        VectorScale(lit, color, intensity);
    }
}

// The Affect tests decide which lights are switched on for an object: a point (spherical) light
// reaches the object when its bounding sphere comes within the light's range; a cone light
// (spot, axis = the light's local y) when the bounding sphere is inside the cone of half-angle
// `angle` (degrees) and within range.  Ambient and parallel lights affect everything.
// FUNCTION: KERNEL 0x10006730
bool sSphericalLight::Affect(sObject *obj)
{
    float *c = obj->geometry->center;
    Transform3D &w = obj->world;
    float v[3];
    v[2] = (w.m[2][1] * c[1] + w.m[2][2] * c[2]) + w.m[2][0] * c[0] + w.t[2];
    v[0] = (w.m[0][1] * c[1] + w.m[0][2] * c[2]) + w.m[0][0] * c[0] + w.t[0];
    v[1] = (w.m[1][1] * c[1] + w.m[1][2] * c[2]) + w.m[1][0] * c[0] + w.t[1];
    v[0] -= world.t[0];
    v[1] -= world.t[1];
    v[2] -= world.t[2];
    float r = obj->geometry->radius + range;
    return (v[1] * v[1] + v[2] * v[2]) + v[0] * v[0] <= r * r;
}

// FUNCTION: KERNEL 0x10006820
bool sConicLight::Affect(sObject *obj)
{
    float *c = obj->geometry->center;
    Transform3D &w = obj->world;
    float v[3];
    v[2] = w.m[2][0] * c[0] + w.m[2][1] * c[1] + w.m[2][2] * c[2] + w.t[2];
    v[0] = w.m[0][1] * c[1] + w.m[0][2] * c[2] + w.m[0][0] * c[0] + w.t[0];
    v[1] = w.m[1][0] * c[0] + w.m[1][1] * c[1] + w.m[1][2] * c[2] + w.t[1];
    // into the light's frame (the cone axis is local y): VectorInverseTransform's body (Math
    // 0x1000ab90), written out; our LTCG does not inline it cross-module
    float p[3];
    float x = v[0] - world.t[0];
    float y = v[1] - world.t[1];
    float z = v[2] - world.t[2];
    p[0] = z * world.m[2][0] + y * world.m[1][0] + x * world.m[0][0];
    p[1] = z * world.m[2][1] + y * world.m[1][1] + x * world.m[0][1];
    p[2] = z * world.m[2][2] + y * world.m[1][2] + x * world.m[0][2];
    // FITTED: the radius read as c[3] (sGeometry::radius follows center[3]); the original
    // addresses it off the centre pointer ([edx+0xc] after `add edx,0x88`)
    if (p[1] >= c[3] || p[1] + range + c[3] < 0)
        return false;
    float s = (float)sin(angle * 0.017453292f);
    int inv = 0x7ef0d000 - *(int *)&s;              // ~1 / sin(angle)
    p[1] = *(float *)&inv * c[3] - p[1];
    float k = (float)cos(angle * 0.017453292f);
    return (float)fabs(p[1]) * p[1] >= ((p[2] * p[2] + p[0] * p[0]) + p[1] * p[1]) * ((float)fabs(k) * k);
}

// ---------------------------------------------------------------------------
// Device light state
// ---------------------------------------------------------------------------
// Direct3D 9 has 8 hardware light slots; LightTable maps engine lights to them (slot 8 is the
// ambient light, sent as D3DRS_AMBIENT).  When a new light is needed the least recently used slot
// is reused (TouchLight keeps the order), and a slot's D3DLIGHT9 is re-sent only when dirty.
// D3DRS_xxxMATERIALSOURCE per sLight::lParam entry, and the D3DMCS_ value of each LightParam
static D3DRENDERSTATETYPE MaterialSourceState[4] = {   // 0x100680b0
    D3DRS_DIFFUSEMATERIALSOURCE, D3DRS_SPECULARMATERIALSOURCE,
    D3DRS_AMBIENTMATERIALSOURCE, D3DRS_EMISSIVEMATERIALSOURCE };
static DWORD MaterialSource[4] = { D3DMCS_MATERIAL, D3DMCS_COLOR1, D3DMCS_COLOR2 };   // 0x100680c0 (4th entry 0: the pad at 0x100680cc)
static DWORD MaterialSourceCache[4] = { 0 };   // 0x1006ba58  the values last set on the device
static bool LightDirty[8] = { 0 };         // 0x1006ba68  Lights[i] changed since SetLight
static D3DLIGHT9 Lights[8] = { (D3DLIGHTTYPE)0 };   // 0x1006ba70

// FUNCTION: KERNEL 0x100069c0 sLightTable::sLightTable
sLightTable LightTable;                    // 0x100776a0

// 0x10006a50: `vector constructor iterator' (compiler-generated for slot[9]; LTCG unrolled it
// into the table ctor, the out-of-line copy stays because d3dx9 calls it).  Not annotated.

// Sends a light's colour to the device (LTCG: s in esi).
// FUNCTION: KERNEL 0x10006a80
// FITTED: noinline keeps the original's out-of-line calls
__declspec(noinline) void UpdateLightColor(sLightSlot *s)
{
    if (!s->light)
        return;
    D3DCOLORVALUE c;
    c.r = s->light->lit[0];
    c.g = s->light->lit[1];
    c.b = s->light->lit[2];
    c.a = 1.0f;
    if (s->index == 8) {
        unsigned int col = QuatToColor(*(Quat *)&c);
        pD3DDevice->SetRenderState(D3DRS_AMBIENT, col << 24 | col >> 8);
        s->enabled = true;
        return;
    }
    Lights[s->index].Diffuse = c;
    float *d = s->light->diffuse;
    c.r = d[0];
    c.g = d[1];
    c.b = d[2];
    Lights[s->index].Specular = c;
    LightDirty[s->index] = true;
}

// Switches a slot's light off on the device
static inline void DisableSlot(sLightSlot &s)
{
    if (s.index < 8)
        pD3DDevice->LightEnable(s.index, FALSE);
    else
        pD3DDevice->SetRenderState(D3DRS_AMBIENT, 0);
    s.enabled = false;
}

// FUNCTION: KERNEL 0x10006b60
void __stdcall ResetLightSlots(sLightTable *t)
{
    for (int i = 0; i <= 8; i++) {
        sLightSlot &s = t->slot[i];
        s.index = i;
        if (s.enabled)
            DisableSlot(s);
        s.frame = 0;
        s.light = 0;
        if (i != 8) {
            Lights[i].Type = D3DLIGHT_DIRECTIONAL;
            t->order[i] = (signed char)i;
            LightDirty[i] = true;
        }
    }
    MaterialSourceCache[0] = D3DMCS_COLOR1;
    MaterialSourceCache[1] = D3DMCS_COLOR2;
    MaterialSourceCache[2] = D3DMCS_MATERIAL;
    MaterialSourceCache[3] = D3DMCS_MATERIAL;
    sLight::SetLightingParameters(sLight::lParam[0], sLight::lParam[1], sLight::lParam[2], sLight::lParam[3]);
}

// Moves device light i to the end of the reuse order (LTCG: i in ebx).
// FUNCTION: KERNEL 0x10006c30
// FITTED: noinline keeps the original's out-of-line calls
__declspec(noinline) void __stdcall TouchLight(sLightTable *t, int i)
{
    if (i < 8) {
        int k;
        for (k = 7; k >= 0; k--)
            if (t->order[k] == i)
                break;
        for (; k < 7; k++)
            t->order[k] = t->order[k + 1];
        t->order[k] = (signed char)i;
    }
}

// Switches a light on (in a device slot, set up in the frame of tr) or off.
// FUNCTION: KERNEL 0x10006c80
void __stdcall ActivateLight(sLight *l, bool on, sLightTable *t, Transform3D *tr, int frame)
{
    if (!l)
        return;
    if (!on) {
        int i = l->slot;
        if (i != -1 && t->slot[i].light == l && t->slot[i].enabled) {
            if (t->slot[i].index < 8)
                pD3DDevice->LightEnable(t->slot[i].index, FALSE);
            else
                pD3DDevice->SetRenderState(D3DRS_AMBIENT, 0);
            t->slot[i].enabled = false;
        }
        return;
    }
    int i = l->slot;
    if (i != -1 && t->slot[i].light == l) {
        TouchLight(t, i);
        if (l->dirty) {
            l->UpdateColor();
            UpdateLightColor(&t->slot[i]);
        }
    } else {
        if (l->GetClassID() != 0xd) {
            i = t->order[0];
            TouchLight(t, i);
            Lights[i].Range = 1e8f;
            switch (l->GetClassID()) {
            case 0x10: {
                Lights[i].Type = D3DLIGHT_SPOT;
                Lights[i].Phi = 2 * (((sConicLight *)l)->angle * 0.017453292f);
                Lights[i].Theta = Lights[i].Phi * 0.6f;
                float r = ((sConicLight *)l)->range;
                Lights[i].Attenuation2 = 9.0f / (r * r);
                Lights[i].Range = ((sConicLight *)l)->range;
                break;
            }
            case 0xf: {
                Lights[i].Type = D3DLIGHT_POINT;
                Lights[i].Phi = Lights[i].Theta = 6.283185f;
                float r = ((sSphericalLight *)l)->range;
                Lights[i].Attenuation2 = 9.0f / (r * r);
                Lights[i].Range = ((sSphericalLight *)l)->range;
                break;
            }
            case 0xe:
                Lights[i].Type = D3DLIGHT_DIRECTIONAL;
                Lights[i].Phi = Lights[i].Theta = 6.283185f;
                Lights[i].Attenuation2 = 0;
                break;
            }
            Lights[i].Falloff = 1.0f;
            Lights[i].Attenuation0 = 1.0f;
            Lights[i].Attenuation1 = 0;
            LightDirty[i] = true;
        } else
            i = 8;
        l->slot = i;
        sLightSlot *s = &t->slot[i];
        s->light = l;
        l->UpdateColor();
        UpdateLightColor(s);
        s->frame = frame - 1;
    }
    sLightSlot *s = &t->slot[i];
    if (s->enabled != true) {
        if (s->index < 8)
            pD3DDevice->LightEnable(s->index, TRUE);
        else
            UpdateLightColor(s);
        s->enabled = true;
    }
    if (s->frame != frame) {
        switch (l->GetClassID()) {
        case 0x10: {
            l->world.GetColumn(*(float (*)[3])&Lights[i].Direction, 1);
            float (&dir)[3] = *(float (*)[3])&Lights[i].Direction;
            dir[0] = -dir[0];
            dir[1] = -dir[1];
            dir[2] = -dir[2];
            VectorInverseRotate(dir, tr->m, dir);
            // fall through: a spot light has a position too
        }
        case 0xf:
            VectorInverseTransform(*(float (*)[3])&Lights[i].Position, *tr, l->world.t);
            LightDirty[i] = true;
            break;
        case 0xe: {
            l->world.GetColumn(*(float (*)[3])&Lights[i].Direction, 1);
            float (&dir)[3] = *(float (*)[3])&Lights[i].Direction;
            dir[0] = -dir[0];
            dir[1] = -dir[1];
            dir[2] = -dir[2];
            VectorInverseRotate(dir, tr->m, dir);
            LightDirty[i] = true;
            break;
        }
        }
        s->frame = frame;
    }
    if (i < 8 && LightDirty[i]) {
        pD3DDevice->SetLight(i, &Lights[i]);
        LightDirty[i] = false;
    }
}

// FUNCTION: KERNEL 0x10006fe0
void sLight::SetLightingParameters(LightParam a, LightParam b, LightParam c, LightParam d)
{
    LightParam p[4];
    p[0] = a;
    p[1] = b;
    p[2] = c;
    p[3] = d;
    for (int i = 0; i < 4; i++) {
        lParam[i] = p[i];
        DWORD v = MaterialSource[p[i]];
        if (MaterialSourceCache[i] != v) {
            MaterialSourceCache[i] = v;
            pD3DDevice->SetRenderState(MaterialSourceState[i], v);
        }
    }
}

// FUNCTION: KERNEL 0x10007090 sAmbientLight::Affect (= sParallelLight::Affect, cAnswer::CheckVersion by ICF)
bool sAmbientLight::Affect(sObject *obj)
{
    return true;
}

bool sParallelLight::Affect(sObject *obj)
{
    return true;
}
