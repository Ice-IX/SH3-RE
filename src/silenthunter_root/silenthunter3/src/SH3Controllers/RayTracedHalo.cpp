// RayTracedHalo.cpp - "RayTracedHalo" (SH3Controllers.act, __FILE__ .\RayTracedHalo.cpp; EngAlloc line 23 must stay).
#include "../Stability/Stability.h"
#include "RayTracedHalo.h"

float g_HaloDir[3];         // 0x1001f600
sObject *g_pHaloTarget;     // 0x1001f60c

// FUNCTION: SH3CONTROLLERS 0x1000d2a0
RayTracedHaloClass::RayTracedHaloClass()
{
    ExportClass("RayTracedHalo", "RayTracedHalo Action Controller.", (RuntimeCategory)1001,
// "RayTracedHalo": occlusion test for light halos (glow sprites of lamps, searchlights).
// Property "Halo": true on a halo object, false on an obstacle (a hull, a superstructure).
// On a halo, each draw turns the object to face the camera and casts a ray (up to 1000 units)
// from the camera towards it through the scene, where only RayTracedHalo objects count
// (obstacles, and the halo itself; IsHaloObstacle).  If the ray hits the halo first, the
// halo's light controller (class 0x2D4176A5 in its render controllers) is enabled and
// reset, otherwise it is stopped, so a halo behind an obstacle disappears.  The object's
// local and world rotations are restored after the test.
// The constructor keeps the sea object it is created for (m_pSea), unused by this code.
//
// (These comment lines pad the EngAlloc call to its original line, 23.)
        new(__FILE__, __LINE__) CCopyProp("Halo", "bool", "Is Halo(true) or Obstacle(false)", (void *)offsetof(RayTracedHalo, m_bHalo), 1, 0));
}
ENG_ASSERT_OFFSET(RayTracedHalo, m_bHalo, 0x44);
RayTracedHaloClass g_RayTracedHaloClass;

// FUNCTION: SH3CONTROLLERS 0x1000d310
RayTracedHalo::RayTracedHalo(sRuntimeInstance **list, unsigned int id) : sRenderController(list)
{
    sRuntimeInstance *sea = (sRuntimeInstance *)id;
    m_pSea = sea && sea->GetClassID() == SEA_CLASSID ? sea : 0;
    m_bInit = false;
    m_bHalo = false;
    m_n48 = 0;
    m_b4C = false; STAB_DO(m_pLight = 0; m_n50 = 0)   // GC-03: BeforeRender tests m_pLight before the first Action
}

// FUNCTION: SH3CONTROLLERS 0x1000d3a0
sRuntimeClass *RayTracedHalo::GetRuntimeClass() { return &g_RayTracedHaloClass; }

// FUNCTION: SH3CONTROLLERS 0x1000d3b0
void RayTracedHalo::Action(float dt)
{
    if (!m_bInit) {
        if (m_bHalo) {
            sRuntimeInstance *c = FLD(sRuntimeInstance *, target, 0xA0);
            while (c && !c->IsKindOf(HALOLIGHT_CLASSID))
                c = (sRuntimeInstance *)c->next;
            m_pLight = c;
        }
        m_bInit = true;
    }
}

// is obj an obstacle for the halos of g_pHaloTarget (cdecl; name not attested)
// FUNCTION: SH3CONTROLLERS 0x1000d400
bool IsHaloObstacle(sObject *obj)
{
    if (obj && FLD(sRuntimeInstance *, obj, 0xA0)) {
        RayTracedHalo *h = (RayTracedHalo *)FLD(sRuntimeInstance *, obj, 0xA0)->FindByID(0, RAYTRACEDHALO_CLASSID, 0);
        if (h && (!h->m_bHalo || h->target == g_pHaloTarget))
            return true;
    }
    return false;
}

// sObject::rtp (Kernel's ray; the type is not exported; as in SH3Collisions' SH3ColManager.cpp).
struct KERNEL_API sRayTracingParams
{
    bool (__cdecl *filter)(sObject *);     // +0x00
    float   org[3];                        // +0x04
    float   dir[3];                        // +0x10
    float   tmin;                          // +0x1C
    float   tmax;                          // +0x20
    sObject *hit;                          // +0x24
};
inline void VecCopy(float *d, const float *s) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; }   // FITTED

// FUNCTION: SH3CONTROLLERS 0x1000d4e0
bool RayTracedHalo::BeforeRender(sCamera *cam, Transform3D *tr, bool b)
{
    if (m_bHalo) {
        sObject *obj = (sObject *)target;
        float saveL[3][3], saveW[3][3];
        int i;
        for (i = 0; i < 3; i++)
            for (int j = 0; j < 3; j++) {
                saveL[i][j] = obj->local.m[i][j];
                saveW[i][j] = obj->world.m[i][j];
            }
        float (&pos)[3] = obj->world.t;
        float o[3], c[3], d[3];
        o[0] = obj->world.t[0]; o[1] = obj->world.t[1]; o[2] = obj->world.t[2];
        c[0] = cam->world.t[0]; c[1] = cam->world.t[1]; c[2] = cam->world.t[2];
        d[0] = o[0] - c[0];
        d[1] = o[1] - c[1];
        d[2] = o[2] - c[2];
        float up[3] = { 0.0f, 1.0f, 0.0f };
        Normalize(d, d);
        float x[3], y[3];
        VectorialProduct(x, d, up);
        Normalize(x, x);
        VectorialProduct(y, x, d);
        obj->world.m[0][0] = x[0]; obj->local.m[0][0] = x[0];
        obj->world.m[0][1] = y[0]; obj->local.m[0][1] = y[0];
        obj->world.m[0][2] = d[0]; obj->local.m[0][2] = d[0];
        obj->world.m[1][0] = x[1]; obj->local.m[1][0] = x[1];
        obj->world.m[1][1] = y[1]; obj->local.m[1][1] = y[1];
        obj->world.m[1][2] = d[1]; obj->local.m[1][2] = d[1];
        obj->world.m[2][0] = x[2]; obj->local.m[2][0] = x[2];
        obj->world.m[2][1] = y[2]; obj->local.m[2][1] = y[2];
        obj->world.m[2][2] = d[2]; obj->local.m[2][2] = d[2];
        cam->BeginLines(true);
        float p[3], screen[2];
        VectorInverseTransform(p, cam->world, pos);
        if (cam->ProjectToViewport(screen, p)) {
            g_HaloDir[0] = pos[0] - cam->world.t[0];
            g_HaloDir[1] = pos[1] - cam->world.t[1];
            g_HaloDir[2] = pos[2] - cam->world.t[2];
            Normalize(g_HaloDir, g_HaloDir);
            VecCopy(sObject::rtp.org, cam->world.t);
            VecCopy(sObject::rtp.dir, g_HaloDir);
            sObject::rtp.tmin = 0;
            sObject::rtp.tmax = 1000.0f;
            sObject::rtp.filter = IsHaloObstacle;
            sObject::rtp.hit = 0;
            g_pHaloTarget = obj;
            ((sObject *)cam->_unk_0xa4)->RayIntersect(1);
            if (sObject::rtp.hit == obj) {
                if (m_pLight) {
                    ((sController *)m_pLight)->running = true;
                    ((sController *)m_pLight)->Reset();
                }
            } else if (m_pLight) {
                ((sController *)m_pLight)->running = false;
                ((sController *)m_pLight)->Stop();
            }
        }
        cam->EndLines();
        for (i = 0; i < 3; i++)
            for (int j = 0; j < 3; j++) {
                obj->local.m[i][j] = saveL[i][j];
                obj->world.m[i][j] = saveW[i][j];
            }
    }
    return true;
}

// Header (RayTracedHalo.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x1000d360
// RayTracedHalo::GetClassID (folded with RayTracedHaloClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x1000d370
// RayTracedHalo::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x1000d440
// RayTracedHalo::Clone
// FUNCTION: SH3CONTROLLERS 0x1000d480
// RayTracedHaloClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x1000d4b0
// RayTracedHalo::`scalar deleting destructor'
