// SH3ZonesCtrl.cpp - the "SH3ZonesCtrl" user data (SH3Collisions.act, 0x1000e0d0-0x1001072f; the
// image has no __FILE__ strings, so the file name is a reconstruction; the class name is attested
// by its runtime class).  The damage zones of an object: spheres and boxes (property lists
// "Spheres"/"Boxes"), kept in a CZonesMesh, and the per-zone damage states (0x68 bytes each,
// DamageEffects' zone, see ColisionableObject.cpp).  Its runtime class can be switched off.
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "../Utils/Utils.h"
#include <math.h>
#include <float.h>
#include <stdio.h>
#include <string.h>
#include "SH3ZonesCtrl.h"
#include "../Stability/Stability.h"
x87float SphereOverlap(float *c1, float *r1, float *c2, float *r2, float *point, float *normal);  // SH3ColManager.cpp
void VectorLerp(float (&out)[3], float (&a)[3], float (&b)[3], float t);   // ScalableParticleEffect.cpp


class CZonesCtrlClass : public CRuntimeProps, public IRuntimeSwitch
{
public:
    CZonesCtrlClass();
    virtual unsigned int GetClassID() { return ZONES_CLASSID; }
    virtual intptr_t Message(int msg, uintptr_t p1, uintptr_t p2);
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, uintptr_t id0, uintptr_t id1)
    {
        return new CZonesCtrl(list, id0, id1 != 0);
    }
    virtual void Enable(bool enable);

    static bool s_bEnabled;
};

bool CZonesCtrl::s_bEnabled = true;
bool CZonesCtrlClass::s_bEnabled;
CZonesCtrlClass g_ZonesCtrlClass;
static sObject *s_pSweepRoot;               // 0x10020668
static sObject *s_pUpdateRoot;              // 0x1002067c (our name)
#include "ColisionableObject.h"   // IObjList, CMsgFinder
static IObjList *s_pObjList;                // 0x10020678 (our name)
#include "SH3ZonesProps.h"   // g_pZonesProps (CZonesProps)

// FUNCTION: SH3COLLISIONS 0x1000e100
// Halves a sphere and adds the other half (the shift uses the sphere index, as in the binary).
CSphereZone *CZonesMesh::SplitSphere(int i, int axis)
{
    if (i < m_nSpheres && axis <= 2) {
        float s[4];
        *(SSphereShape *)s = *(SSphereShape *)m_pSpheres[i].m_vCenter;     // center and radius as a whole


        s[3] = s[3] * 0.5f;
        m_pSpheres[i].m_vCenter[axis] -= s[3] * 0.5f;
        m_pSpheres[i].m_fRadius = s[3];
        s[i] = s[3] * 0.5f + s[i];
        CSphereZone *z = AddSphere(s);
        if (z) {
            z->m_nType = m_pSpheres[i].m_nType;
            z->m_pLinkTo = m_pSpheres[i].m_pLinkTo;
        }
        return z;
    }
    return 0;
}

// FUNCTION: SH3COLLISIONS 0x1000e1d0
// Resets the first coordinate out of +-1e6 to def.
bool InRange(float *v, float def)
{
    if (v[0] < -1000000.0 || v[0] > 1000000.0) {
        v[0] = def;
        return false;
    }
    if (v[1] < -1000000.0 || v[1] > 1000000.0) {
        v[1] = def;
        return false;
    }
    if (v[2] < -1000000.0 || v[2] > 1000000.0) {
        v[2] = def;
        return false;
    }
    return true;
}

// FUNCTION: SH3COLLISIONS 0x1000e260
// Checks the zones (no type, coordinates out of range), reports the bad ones and removes them.
bool CZonesMesh::Validate(IZoneReport *report, bool remove)
{
    bool ok = true;
    int i;
    for (i = 0; i < m_nSpheres; i++) {
        CSphereZone *s = &m_pSpheres[i];
        if (s->m_nType == -1) {
            ok = s->m_bCollision;
            if (!ok && report)
                report->Report(s);
            if (remove) {
                RemoveSphere(i);
                i--;
                continue;
            }
        }
        if (InRange(m_pSpheres[i].m_vCenter, 0.0f)) {
            float *r = &m_pSpheres[i].m_fRadius;
            if (!(*r < -1000000.0 || *r > 1000000.0))
                continue;
            *r = 10.0f;
        }
        ok = false;
        if (report)
            report->Report(&m_pSpheres[i]);
        if (remove) {
            RemoveSphere(i);
            i--;
        }
    }
    for (i = 0; i < m_nBoxes; i++) {
        CBoxZone *b = &m_pBoxes[i];
        if (b->m_nType == -1) {
            ok = b->m_bCollision;
            if (!ok && report)
                report->Report(b);
            if (remove) {
                RemoveBox(i);
                i--;
                continue;
            }
        }
        if (InRange(m_pBoxes[i].m_vMin, -10.0f) && InRange(m_pBoxes[i].m_vMax, 10.0f))
            continue;
        ok = false;
        if (report)
            { STAB_DO(report->Report(&m_pBoxes[i])) STAB_ORIG(report->Report(&m_pSpheres[i])) }   // COL-10: the bad box, not sphere i
        if (remove) {
            RemoveBox(i);
            i--;
        }
    }
    return ok;
}

// FUNCTION: SH3COLLISIONS 0x1000e400
intptr_t CZonesCtrlClass::Message(int msg, uintptr_t p1, uintptr_t p2)
{
    if (msg == MSG_ZONES_GETSWITCH && this)
        return (intptr_t)(IRuntimeSwitch *)this;
    return 0;
}

// FUNCTION: SH3COLLISIONS 0x1000e420
void CZonesCtrlClass::Enable(bool enable) { s_bEnabled = enable; }

typedef intptr_t (*ZoneFn)(sObject *obj, CZoneState *zone, void *ctx);   // X3: pointer-sized (sh3.exe's callbacks return the zone state)

// Calls fn(object, zone state, ctx) for every zone of obj and of its whole subtree (children,
// and the siblings of everything below the start object); stops at the first zone for which fn
// returns 0 and returns the object that zone belongs to.
// FUNCTION: SH3COLLISIONS 0x1000e430
sObject *SweepZones(sObject *obj, ZoneFn fn, void *ctx)
{
    if (!fn || !obj)
        return 0;
    sObject *res = 0;
    if (!s_pSweepRoot)
        s_pSweepRoot = obj;
    CZonesCtrl *zones = (CZonesCtrl *)obj->subObjects->FindByID(0, ZONES_CLASSID, 0);
    if (zones) {
        for (int i = 0; i < zones->GetZoneCount(); i++)
            if (!fn(obj, &zones->m_pStates[i], ctx))
                return obj;
    }
    if (s_pSweepRoot != obj && obj->sibling)
        res = SweepZones(obj->sibling, fn, ctx);
    if (!res && obj->child)
        res = SweepZones(obj->child, fn, ctx);
    if (s_pSweepRoot == obj)
        s_pSweepRoot = 0;
    return res;
}

// Queries of the damage code and the zones editor: the zone mesh, this instance, the zone count,
// validate (p1: also remove bad zones; 1 when all zones are good), a pointer to m_nCargo.
// FUNCTION: SH3COLLISIONS 0x1000e520
intptr_t CZonesCtrl::Message(int msg, uintptr_t p1, uintptr_t p2)
{
    switch (msg) {
    case MSG_ZONES_GETMESH:
        return (intptr_t)m_pMesh;
    case MSG_ZONES_GETSELF:
        if (this)
            return (intptr_t)(IRuntimeSwitch *)this;
        break;
    case MSG_ZONES_COUNT:
        if (m_pMesh)
            return m_pMesh->GetCount();
        break;
    case MSG_ZONES_SETMODE:
        if (m_pMesh && m_pMesh->Validate(0, p1 != 0))
            return 1;
        break;
    case MSG_ZONES_GETDATA:
        return (intptr_t)&m_nCargo;
    }
    return 0;
}

// FUNCTION: SH3COLLISIONS 0x1000e5a0
void CZonesCtrl::Enable(bool enable) { s_bEnabled = enable; }

// FUNCTION: SH3COLLISIONS 0x1000e5b0
sRuntimeClass *CZonesCtrl::GetRuntimeClass()
{
    return s_bEnabled ? &g_ZonesCtrlClass : 0;
}

// FUNCTION: SH3COLLISIONS 0x1000e5c0
char *CZonesCtrl::GetData(int a, int *size)
{
    if (m_pDamage)
        return m_pDamage->GetData(a, size);
    return sRuntimeInstance::GetData(a, size);
}

// FUNCTION: SH3COLLISIONS 0x1000e650
void CBoxZone::Translate(float *v)
{
    m_vMin[0] = m_vMin[0] + v[0]; m_vMin[1] = m_vMin[1] + v[1]; m_vMin[2] = m_vMin[2] + v[2];
    m_vMax[0] = m_vMax[0] + v[0]; m_vMax[1] = m_vMax[1] + v[1]; m_vMax[2] = m_vMax[2] + v[2];
}

// FUNCTION: SH3COLLISIONS 0x1000e690
void CBoxZone::SetCenter(float *c)
{
    float h[3];
    h[0] = m_vMax[0] - m_vMin[0];
    h[1] = m_vMax[1] - m_vMin[1];
    h[2] = m_vMax[2] - m_vMin[2];
    h[0] *= 0.5f; h[1] *= 0.5f; h[2] *= 0.5f;
    m_vMin[0] = c[0] - h[0]; m_vMin[1] = c[1] - h[1]; m_vMin[2] = c[2] - h[2];
    m_vMax[0] = h[0] + c[0]; m_vMax[1] = h[1] + c[1]; m_vMax[2] = h[2] + c[2];
}

// FUNCTION: SH3COLLISIONS 0x1000e700
void CBoxZone::Grow(float *v)
{
    float s[3];
    s[0] = m_vMax[0] - m_vMin[0];
    s[1] = m_vMax[1] - m_vMin[1];
    s[2] = m_vMax[2] - m_vMin[2];
    float hx = (!(s[0] < v[0]) ? v[0] : s[0]) * 0.5f;
    float hy = (s[1] < v[1] ? s[1] : v[1]) * 0.5f;
    float hz = (s[2] < v[2] ? s[2] : v[2]) * 0.5f;
    m_vMax[0] += hx; m_vMax[1] += hy; m_vMax[2] += hz;
    m_vMin[0] -= hx; m_vMin[1] -= hy; m_vMin[2] -= hz;
}

// FUNCTION: SH3COLLISIONS 0x1000e7b0
void CBoxZone::SetExtents(float *v)
{
    float c[3]; float (&mx)[3] = m_vMax, (&mn)[3] = m_vMin;
    VectorLerp(c, mn, mx, 0.5f);
    mx[0] = c[0] + v[0]; mx[1] = c[1] + v[1]; mx[2] = c[2] + v[2];
    mn[0] = c[0] - v[0]; mn[1] = c[1] - v[1]; mn[2] = c[2] - v[2];
}

// FUNCTION: SH3COLLISIONS 0x1000e820
void CBoxZone::SetHalfSize(float s, int axis)
{
    float lo = m_vMin[axis]; float c = lo + (m_vMax[axis] - lo) * 0.5f;
    m_vMax[axis] = s + c;
    m_vMin[axis] = c - s;
}

// FUNCTION: SH3COLLISIONS 0x1000e850
float *CBoxZone::GetCenter()
{
    static float c[3];
    c[0] = m_vMax[0] + m_vMin[0];
    c[1] = m_vMax[1] + m_vMin[1];
    c[2] = m_vMax[2] + m_vMin[2];
    c[0] *= 0.5f; c[1] *= 0.5f; c[2] *= 0.5f;
    return c;
}

// FUNCTION: SH3COLLISIONS 0x1000e8b0
x87float CBoxZone::GetHalfSize(int axis)
{
    if (axis < 3)
        return ((x87float)m_vMax[axis] - m_vMin[axis]) * 0.5f;   // unrounded on x86 (x87float)
    return 0.0f;
}

// FUNCTION: SH3COLLISIONS 0x1000e8e0
void CBoxZone::GetSize(float *out)
{
    out[0] = m_vMax[0] - m_vMin[0];
    out[1] = m_vMax[1] - m_vMin[1];
    out[2] = m_vMax[2] - m_vMin[2];
}

// FUNCTION: SH3COLLISIONS 0x1000e910
x87float CBoxZone::Distance2(float *p, float *closest)
{
    float tmp[3];
    if (!closest)
        closest = tmp;
    closest[0] = p[0] <= m_vMin[0] ? m_vMin[0] : (p[0] >= m_vMax[0] ? m_vMax[0] : p[0]);
    closest[1] = p[1] <= m_vMin[1] ? m_vMin[1] : (p[1] >= m_vMax[1] ? m_vMax[1] : p[1]);
    closest[2] = p[2] <= m_vMin[2] ? m_vMin[2] : (p[2] >= m_vMax[2] ? m_vMax[2] : p[2]);
    float d[3];
    d[0] = closest[0] - p[0];
    d[1] = closest[1] - p[1];
    d[2] = closest[2] - p[2];
    return (d[2] * d[2] + d[0] * d[0]) + d[1] * d[1];        // (the original's grouping)
}

// FUNCTION: SH3COLLISIONS 0x1000ea20
void CSphereZone::Translate(float *v)
{
    m_vCenter[0] = m_vCenter[0] + v[0]; m_vCenter[1] = m_vCenter[1] + v[1]; m_vCenter[2] = m_vCenter[2] + v[2];
}

// FUNCTION: SH3COLLISIONS 0x1000ea50
void CSphereZone::SetCenter(float *c)
{
    m_vCenter[0] = c[0]; m_vCenter[1] = c[1]; m_vCenter[2] = c[2];
}

// FUNCTION: SH3COLLISIONS 0x1000ea70
void CSphereZone::Grow(float *v)
{
    m_fRadius += v[0] != 0.0f ? v[0] : (v[1] != 0.0f ? v[1] : v[2]);
    if (m_fRadius < 0.0f)
        m_fRadius = 0;
}

// FUNCTION: SH3COLLISIONS 0x1000eac0
void CSphereZone::SetExtents(float *v)
{
    float r = (v[0] > v[1] ? v[0] : v[1]) > v[2] ? (v[0] > v[1] ? v[0] : v[1]) : v[2];
    m_fRadius = r > 0.0f ? r : 0.0f;
}

// FUNCTION: SH3COLLISIONS 0x1000eb50
void CSphereZone::GetSize(float *out)
{
    float d = m_fRadius + m_fRadius;
    out[0] = d;
    out[1] = d;
    out[2] = d;
}

// FUNCTION: SH3COLLISIONS 0x1000eb70
// The squared distance from p to the sphere (0 inside); closest gets the nearest point.
// As in the original, the distance used is max(0, -radius), i.e. always 0 for a real sphere, so
// the result is 0 and closest is p itself (the direction is normalized with an approximate
// square root first).
x87float CSphereZone::Distance2(float *p, float *closest)
{
    float d[3];
    d[0] = p[0] - m_vCenter[0];
    d[1] = p[1] - m_vCenter[1];
    d[2] = p[2] - m_vCenter[2];
    if (closest) {
        float l2 = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
        float l;
        *(unsigned int *)&l = (*(unsigned int *)&l2 >> 1) + 0x1FBC4B00;
        float k = 1.0f / l;
        d[0] *= k;
        d[1] *= k;
        d[2] *= k;
    }
    float r = -m_fRadius;
    if (r < 0.0f)
        r = 0.0f;
    if (closest) {
        closest[0] = d[0] * r + p[0];
        closest[1] = d[1] * r + p[1];
        closest[2] = d[2] * r + p[2];
    }
    return (x87float)r * r;    // unrounded on x86 (x87float)
}

// FUNCTION: SH3COLLISIONS 0x1000edf0
// Halves a box along an axis and adds the other half.
CBoxZone *CZonesMesh::SplitBox(int i, int axis)
{
    if (i < m_nBoxes && axis <= 2) {
        float b[6];
        b[0] = m_pBoxes[i].m_vMin[0];
        b[1] = m_pBoxes[i].m_vMin[1];
        b[2] = m_pBoxes[i].m_vMin[2];
        b[3] = m_pBoxes[i].m_vMax[0];
        b[4] = m_pBoxes[i].m_vMax[1];
        b[5] = m_pBoxes[i].m_vMax[2];
        float mid = (b[axis + 3] + b[axis]) * 0.5f;
        m_pBoxes[i].m_vMax[axis] = mid;
        b[axis] = mid;
        CBoxZone *z = AddBox(b);
        if (z) {
            z->m_nType = m_pBoxes[i].m_nType;
            z->m_pLinkTo = m_pBoxes[i].m_pLinkTo;
        }
        return z;
    }
    return 0;
}

// Allocators of the "Spheres" and "Boxes" property lists (CAllocListProp): (de)allocate the arrays.
// FUNCTION: SH3COLLISIONS 0x1000eea0
static void AllocSpheres(void *list, unsigned int count, bool alloc)
{
    CSphereZone **zones = (CSphereZone **)list;
    if (!zones)
        return;
    if (alloc)
        *zones = new CSphereZone[count];
    else
        delete[] *zones;
}

// FUNCTION: SH3COLLISIONS 0x1000ef20
static void AllocBoxes(void *list, unsigned int count, bool alloc)
{
    CBoxZone **zones = (CBoxZone **)list;
    if (!zones)
        return;
    if (alloc)
        *zones = new CBoxZone[count];
    else
        delete[] *zones;
}

// FUNCTION: SH3COLLISIONS 0x1000efa0
// The nearest zone hit by the ray org + t * dir (t < *dist).
CZone *CZonesMesh::RayIntersect(float *org, float *dir, float *dist, float *point, float *normal, bool (*filter)(CZone *))
{
    CZone *hit = 0;
    int i;
    for (i = 0; i < m_nSpheres; i++) {
        if (filter && !filter(&m_pSpheres[i]))
            continue;
        float *c = m_pSpheres[i].m_vCenter;
        float dx = c[0] - org[0];
        float dy = c[1] - org[1];
        float dz = c[2] - org[2];
        float b = dx * dir[0] + dy * dir[1] + dz * dir[2];
        if (!(b < 0.0f)) {                  // (NaN-aware forms of the original: a NaN goes on)
            float d2 = (dx * dx + dz * dz) + dy * dy - b * b;     // the original's summation order
            float r2 = c[3] * c[3];
            if (!(d2 > r2)) {
                float t = b - (float)sqrt(r2 - d2);
                if (t < *dist) {
                    *dist = t;
                    hit = &m_pSpheres[i];
                }
            }
        }
    }
    for (i = 0; i < m_nBoxes; i++) {
        if (filter && !filter(&m_pBoxes[i]))
            continue;
        float *box = m_pBoxes[i].m_vMin;
        float *n = normal;
        for (int k = 0; k < 3; k++, n += 3) {
            float plane;
            if (dir[k] < -FLT_MIN)
                plane = box[k + 3];
            else if (dir[k] > FLT_MIN)
                plane = box[k];
            else
                continue;
            float t = (-(-plane) - org[k]) / dir[k];
            if (!(t < 0.0f)) {              // (a NaN t goes on, as in the original)
                float u = t + 0.0001f;
                float q[3];
                q[0] = u * dir[0] + org[0];
                q[1] = u * dir[1] + org[1];
                q[2] = u * dir[2] + org[2];
                // the faces are inclusive on both sides (q == max is inside), as in the original
                if (q[0] >= box[0] && q[0] <= box[3] && q[1] >= box[1] && q[1] <= box[4]
                    && q[2] >= box[2] && q[2] <= box[5] && t < *dist) {
                    *dist = t;
                    hit = &m_pBoxes[i];
                    if (normal) {
                        normal[0] = normal[1] = normal[2] = 0;
                        n[0] = 1.0f;
                    }
                }
            }
        }
    }
    if (hit && point) {
        float t = *dist;
        point[0] = t * dir[0] + org[0];
        point[1] = t * dir[1] + org[1];
        point[2] = t * dir[2] + org[2];
    }
    return hit;
}

// The editable properties: the sphere and box lists with each zone's geometry (model space,
// relative to the parent), type, collision flag, armor and link.  (The "Min"/"Max" help texts are
// the original's copy-paste of the sphere text.)
// FUNCTION: SH3COLLISIONS 0x1000f2a0
CZonesCtrlClass::CZonesCtrlClass()
{
    ExportClass("SH3ZonesCtrl", "SH3ZonesCtrl User Data.", (RuntimeCategory)0x3EA,
        new CAllocListProp("Spheres", "Spherical zones list", (void *)offsetof(CZonesCtrl, m_Mesh.m_pSpheres), (void *)offsetof(CZonesCtrl, m_Mesh.m_nSpheres), sizeof(CSphereZone), AllocSpheres,
            new CGroupProp(0, 0, 0,
                new CCopyProp("Center", "struct{float x=0;float y=0;float z=0;}", "Sphere's center relative to the parent", (void *)offsetof(CSphereZone, m_vCenter), 0xC,
                new CCopyProp("Radius", "float", "The radius of the sphere in meters", (void *)offsetof(CSphereZone, m_fRadius), 4,
                new CCopyProp("Type", "int?=0", "The type of zone", (void *)offsetof(CSphereZone, m_nType), 4,
                new CCopyProp("Collision", "bool", "The zone is used for collision model", (void *)offsetof(CSphereZone, m_bCollision), 1,
                new CCopyProp("ArmorLevel", "float?=-1", "The armor level of zone: -1 means it has armor of general category", (void *)offsetof(CSphereZone, m_fArmor), 4,
                new CInstanceProp("LinkTo", "object", "Other object linked to zone.", (void *)offsetof(CSphereZone, m_pLinkTo), (sRuntimeInstance **)&sObject::globallist, 0, 0, 0)))))), 0),
        new CAllocListProp("Boxes", "Boxes zones list", (void *)offsetof(CZonesCtrl, m_Mesh.m_pBoxes), (void *)offsetof(CZonesCtrl, m_Mesh.m_nBoxes), sizeof(CBoxZone), AllocBoxes,
            new CGroupProp(0, 0, 0,
                new CCopyProp("Min", "struct{float x=0;float y=0;float z=0;}", "Sphere's center relative to the parent", (void *)offsetof(CBoxZone, m_vMin), 0xC,
                new CCopyProp("Max", "struct{float x=0;float y=0;float z=0;}", "Sphere's center relative to the parent", (void *)offsetof(CBoxZone, m_vMax), 0xC,
                new CCopyProp("Type", "int?=0", "The type of zone", (void *)offsetof(CBoxZone, m_nType), 4,
                new CCopyProp("ArmorLevel", "float?=-1", "The armor level of zone: -1 means it has armor of general category", (void *)offsetof(CBoxZone, m_fArmor), 4,
                new CInstanceProp("LinkTo", "object", "Other object linked to zone.", (void *)offsetof(CBoxZone, m_pLinkTo), (sRuntimeInstance **)&sObject::globallist, 0, 0, 0))))), 0), 0)));
}
ENG_ASSERT_OFFSET(CZonesCtrl, m_Mesh.m_pSpheres, 0x50);
ENG_ASSERT_OFFSET(CZonesCtrl, m_Mesh.m_nSpheres, 0x58);
ENG_ASSERT_OFFSET(CZonesCtrl, m_Mesh.m_pBoxes, 0x54);
ENG_ASSERT_OFFSET(CZonesCtrl, m_Mesh.m_nBoxes, 0x5c);
ENG_ASSERT_SIZE(CSphereZone, 0x2c);
ENG_ASSERT_SIZE(CBoxZone, 0x34);
ENG_ASSERT_OFFSET(CSphereZone, m_vCenter, 0x1c);
ENG_ASSERT_OFFSET(CSphereZone, m_fRadius, 0x28);
ENG_ASSERT_OFFSET(CSphereZone, m_nType, 0x8);
ENG_ASSERT_OFFSET(CSphereZone, m_bCollision, 0xc);
ENG_ASSERT_OFFSET(CSphereZone, m_fArmor, 0x10);
ENG_ASSERT_OFFSET(CSphereZone, m_pLinkTo, 0x14);
ENG_ASSERT_OFFSET(CBoxZone, m_vMin, 0x1c);
ENG_ASSERT_OFFSET(CBoxZone, m_vMax, 0x28);
ENG_ASSERT_OFFSET(CBoxZone, m_nType, 0x8);
ENG_ASSERT_OFFSET(CBoxZone, m_fArmor, 0x10);
ENG_ASSERT_OFFSET(CBoxZone, m_pLinkTo, 0x14);

// FUNCTION: SH3COLLISIONS 0x1000f6f0
void CZoneCollector::Report(CZone *zone)
{
    switch (zone->m_nShape) { case 0:
        STAB_DO(if (m_nSpheres >= 64) { m_nSpheres++; break; }) m_nSphereIdx[m_nSpheres] = (CSphereZone *)zone - m_pMesh->m_pSpheres + m_nSpheres;   // COL-09: count always, store only 64
        m_nSpheres++; break;
    case 1:
        STAB_DO(if (m_nBoxes >= 64) { m_nBoxes++; break; }) m_nBoxIdx[m_nBoxes] = (CBoxZone *)zone - m_pMesh->m_pBoxes + m_nBoxes;   // COL-09
        m_nBoxes++;
    }
}

// A new zones instance on an object replaces (deletes) any other zones instance in the same list:
// an object has at most one SH3ZonesCtrl.
// FUNCTION: SH3COLLISIONS 0x1000f770
CZonesCtrl::CZonesCtrl(sRuntimeInstance **list, unsigned int owner, bool flag) : sRefTarget(list)
{
    m_pDamage = 0;
    m_pStates = 0;
    m_nCargo = 1;
    m_nOwner = 0;
    m_node.owner = this;
    if (list) {
        m_pMesh = &m_Mesh;
        refcount++;
        sRuntimeInstance *p = *list;
        if (p->next) {
            while (p) {
                if (p->IsKindOf(ZONES_CLASSID) && p != this) {
                    sRuntimeInstance *next = (sRuntimeInstance *)p->next;
                    p->Remove();
                    ((sRefTarget *)p)->DeleteMe();
                    p = next;
                } else
                    p = (sRuntimeInstance *)p->next;
            }
        }
    } else if (!flag)
        m_pMesh = &m_Mesh;
}

// FUNCTION: SH3COLLISIONS 0x1000f840
bool CZonesCtrl::IsKindOf(unsigned int id)
{
    return id == ZONES_CLASSID || sRefTarget::IsKindOf(id);
}

// FUNCTION: SH3COLLISIONS 0x1000f870
// A copy shares the zone mesh of its source (m_pDamage: the instance that owns it).
CZonesCtrl::CZonesCtrl(CZonesCtrl &other) : sRefTarget(other)
{
    m_pDamage = other.m_pDamage ? other.m_pDamage : &other;
    m_pMesh = other.m_pMesh;
    m_nCargo = other.m_nCargo;
    m_nOwner = 0;
    m_node.owner = this;
    m_pStates = 0;
    int n;
    if (m_pMesh && (n = m_pMesh->m_nBoxes + m_pMesh->m_nSpheres) != 0)
        m_pStates = new CZoneState[n];
    if (m_pStates) {
        int i = 0;
        for (; i < m_pMesh->m_nSpheres; i++)
            m_pStates[i].m_pZone = &m_pMesh->m_pSpheres[i];
        for (int j = 0; j < m_pMesh->m_nBoxes; j++, i++)
            m_pStates[i].m_pZone = &m_pMesh->m_pBoxes[j];
    }
    m_pDamage->refcount++;
}

// FUNCTION: SH3COLLISIONS 0x1000f9b0
CZonesCtrl::~CZonesCtrl()
{
    DeleteBindings();
    delete[] m_pStates;
    if (m_pDamage)
        m_pDamage->DeleteMe();
}

// FUNCTION: SH3COLLISIONS 0x1000fa30
// Loads the zone lists, removes the zones of invalid type, creates the object's DamageEffects and
// the damage states.
// The clean-up and the DamageEffects controller happen only while CZonesCtrlClass's switch is
// off (CZonesCtrlClass::Enable(false); presumably the game, as opposed to the editor, which must
// keep the zones it is editing).  The DamageEffects controller is created stopped; it starts
// when the object is first damaged.
int CZonesCtrl::Load(char *data, int size)
{
    int res;
    if (m_pDamage)
        res = m_pDamage->Load(data, size);
    else
        res = sRuntimeInstance::Load(data, size);
    sAutoList **list = pprev;               // (the owner object's subObjects)
    sObject *owner = (sObject *)((char *)list - offsetof(sObject, subObjects));
    if (!CZonesCtrlClass::s_bEnabled) {
        m_pMesh->BuildCollision();
        CZoneCollector rep;
        rep.m_pMesh = m_pMesh;
        rep.m_nBoxes = 0;
        rep.m_nSpheres = 0;
        if (!m_pMesh->Validate(&rep, true)) {
            char text[256];
            sObject *obj = owner;
            STAB_DO(sprintf(text, "On object %.100s were removed", obj ? obj->name : "???")) STAB_ORIG(sprintf(text, "On object %s were removed", obj ? obj->name : "???"))   // COL-09: text[256] bounded (name cut, numbers dropped when full)
            int i;
            if (rep.m_nBoxes) {
                strcat(text, " boxes: ");
                for (i = 0; i < STAB_SEL(StabClamp(rep.m_nBoxes, 0, 64), rep.m_nBoxes); i++)
                    { STAB_DO(if (strlen(text) < 256 - 13 - 9 - 24) sprintf(text + strlen(text), "%d, ", rep.m_nBoxIdx[i])) STAB_ORIG(sprintf(text + strlen(text), "%d, ", rep.m_nBoxIdx[i])) }   // COL-09
            }
            if (rep.m_nSpheres) {
                strcat(text, " spheres:");
                for (i = 0; i < STAB_SEL(StabClamp(rep.m_nSpheres, 0, 64), rep.m_nSpheres); i++)
                    { STAB_DO(if (strlen(text) < 256 - 13 - 24) sprintf(text + strlen(text), "%d, ", rep.m_nSphereIdx[i])) STAB_ORIG(sprintf(text + strlen(text), "%d, ", rep.m_nSphereIdx[i])) }   // COL-09
            }
            strcat(text, "due to invalid typeID.\n");
            WriteLog(text);
        }
        if (!CZonesCtrlClass::s_bEnabled && !m_pDamage) {
            sRuntimeClass *de = sRuntimeClass::GetRuntimeClass("DamageEffects");
            if (de) {
                sRuntimeInstance **ctl = (sRuntimeInstance **)&owner->controllers;
                if (!(*ctl)->FindByID(0, de->GetClassID(), 0)) {
                    sController *c = (sController *)de->CreateInstance(ctl, 0, 0);
                    if (c) {
                        c->Assign(owner, 0, 0);
                        c->Stop();
                    }
                }
            }
        }
    }
    delete[] m_pStates;
    m_pStates = 0;
    if (GetZoneCount())
        m_pStates = new CZoneState[GetZoneCount()];
    if (m_pStates) {
        int i = 0;
        for (; i < m_pMesh->m_nSpheres; i++)
            m_pStates[i].m_pZone = &m_pMesh->m_pSpheres[i];
        for (int j = 0; j < m_pMesh->m_nBoxes; j++, i++)
            m_pStates[i].m_pZone = &m_pMesh->m_pBoxes[j];
    }
    return res;
}

// FUNCTION: SH3COLLISIONS 0x1000fda0
// Moves the zones with the hierarchy: registers each zone controller in the object list of the
// root, checks the zone types, finds the linked objects and links the zones.
void UpdateZones(sObject *obj)
{
    Transform3D tr;
    if (!s_pUpdateRoot) {
        s_pUpdateRoot = obj;
        CMsgFinder finder(0x506DC2C6);
        s_pObjList = (IObjList *)utl::FullHSweep::Sweep(s_pUpdateRoot, &finder, 0, 0x1C);
    }
    CZonesCtrl *z = (CZonesCtrl *)obj->subObjects->FindByID(0, ZONES_CLASSID, 0);
    if (z) {
        z->m_nOwner = (intptr_t)obj;     // COL-08: types >= the count are reset per zone below, as in the original; negative ones are left to the type-use guards (STAB_ZONETYPE, LinkZones)
        z->m_node.Remove();
        if (s_pObjList && z->m_pMesh->m_pColSpheres)
            s_pObjList->Add(&z->m_node);
        for (int i = 0; i < z->GetZoneCount(); i++) {
            if (g_pZonesProps && g_pZonesProps->m_nTypes <= z->m_pStates[i].m_pZone->m_nType) {
                WriteLog("On object %s there is a zone with type ID greater than maximum allowed\n", obj->name ? obj->name : "???");
                z->m_pStates[i].m_pZone->m_nType = 0;
            }
            z->m_pStates[i].FindLinkObject(s_pUpdateRoot);
            tr.Init(true, true);
            STAB_DO(if (g_pZonesProps) z->m_pStates[i].LinkZones(obj, &tr)) STAB_ORIG(z->m_pStates[i].LinkZones(obj, &tr))   // COL-08: LinkZones reads the zone types (no Zones.cfg)
        }
    }
    if (s_pUpdateRoot != obj && obj->sibling)
        UpdateZones(obj->sibling);
    if (obj->child)
        UpdateZones(obj->child);
    if (s_pUpdateRoot == obj) {
        s_pUpdateRoot = 0;
        s_pObjList = 0;
    }
}

// FUNCTION: SH3COLLISIONS 0x1000ff30
// The zone nearest to the sphere (p, r) over a hierarchy (obj 0: this one's object).
CZonesCtrl *CZonesCtrl::FindNearest(float *p, float r, float *dist, int *index, unsigned int flags, sObject *obj)
{
    CZonesCtrl *res = 0;
    CZonesCtrl *zc;
    if (!obj) {
        *dist = r;
        obj = (sObject *)m_nOwner; STAB_RETV(!obj, 0)   // COL-01: zones not yet placed (UpdateZones)
        zc = this;
    } else
        zc = (CZonesCtrl *)obj->subObjects->FindByID(0, ZONES_CLASSID, 0);
    if (zc) {
        float lp[3], cp[3];
        VectorInverseTransform(lp, obj->world, *(float (*)[3])p);
        for (int i = 0; i < zc->GetZoneCount(); i++) {
            float d = *dist;
            CZone *z = zc->m_pStates[i].m_pZone;
            if (z->m_nShape == 0) {
                CSphereZone *s = (CSphereZone *)z;
                d = (float)(r - SphereOverlap(lp, &r, s->m_vCenter, &s->m_fRadius, cp, 0));
            } else if (z->m_nShape == 1) {
                if (utl::IntersectSphereWithBB(lp, r, *(float (*)[2][3])((CBoxZone *)z)->m_vMin, cp))
                    d = (float)sqrt((lp[0] - cp[0]) * (lp[0] - cp[0]) + (lp[1] - cp[1]) * (lp[1] - cp[1]) + (lp[2] - cp[2]) * (lp[2] - cp[2]));
            }
            if (d < *dist) {
                *dist = d;
                *index = i;
                res = zc;
            }
        }
    }
    CZonesCtrl *sub;
    if ((flags & 2) && obj->sibling && (sub = FindNearest(p, r, dist, index, flags, obj->sibling)) != 0)
        res = sub;
    if ((flags & 1) && obj->child && (sub = FindNearest(p, r, dist, index, flags | 2, obj->child)) != 0)
        return sub;
    return res;
}

// FUNCTION: SH3COLLISIONS 0x10010210
void CZonesMesh::RemoveSphere(int i)
{
    if (i < m_nSpheres) {
        for (; i < m_nSpheres - 1; i++)
            m_pSpheres[i] = m_pSpheres[i + 1];
        m_nSpheres--;
    }
}

// FUNCTION: SH3COLLISIONS 0x100102a0
void CZonesMesh::RemoveBox(int i)
{
    if (i < m_nBoxes) {
        for (; i < m_nBoxes - 1; i++)
            m_pBoxes[i] = m_pBoxes[i + 1];
        m_nBoxes--;
    }
}

// FUNCTION: SH3COLLISIONS 0x10010320
// The collision spheres: a copy of the spheres marked "Collision".
void CZonesMesh::BuildCollision()
{
    if (m_pColSpheres) {
        delete[] m_pColSpheres;
        m_pColSpheres = 0;
    }
    m_nColSpheres = 0;
    int i;
    for (i = 0; i < m_nSpheres; i++)
        if (m_pSpheres[i].m_bCollision)
            m_nColSpheres++;
    if (m_nColSpheres) {
        m_pColSpheres = new CSphereZone[m_nColSpheres];
        m_nColSpheres = 0;
        for (i = 0; i < m_nSpheres; i++)
            if (m_pSpheres[i].m_bCollision)
                m_pColSpheres[m_nColSpheres++] = m_pSpheres[i];
    }
}

// FUNCTION: SH3COLLISIONS 0x100104b0
CSphereZone *CZonesMesh::AddSphere(float *sphere)
{
    CSphereZone *list = new CSphereZone[m_nSpheres + 1];
    if (!list)
        return 0;
    if (m_pSpheres) {
        for (int i = 0; i < m_nSpheres; i++)
            list[i] = m_pSpheres[i];
        delete[] m_pSpheres;
    }
    m_pSpheres = list;
    *(SSphereShape *)list[m_nSpheres].m_vCenter = *(SSphereShape *)sphere;     // center and radius as a whole

    m_nSpheres++;
    return &m_pSpheres[m_nSpheres - 1];
}

// FUNCTION: SH3COLLISIONS 0x10010630
CBoxZone *CZonesMesh::AddBox(float *box)
{
    if (!box)
        return 0;
    CBoxZone *list = new CBoxZone[m_nBoxes + 1];
    if (!list)
        return 0;
    if (m_pBoxes) {
        for (int i = 0; i < m_nBoxes; i++)
            list[i] = m_pBoxes[i];
        delete[] m_pBoxes;
    }
    m_pBoxes = list;
    float *v = m_pBoxes[m_nBoxes].m_vMin;
    v[0] = box[0];
    v[1] = box[1];
    v[2] = box[2];
    v = m_pBoxes[m_nBoxes].m_vMax;
    v[0] = box[3];
    v[1] = box[4]; v[2] = box[5];
    m_nBoxes++;
    return &m_pBoxes[m_nBoxes - 1];
}

// FUNCTION: SH3COLLISIONS 0x100101b0
// CBoxZone::operator=

// In-class and compiler-generated members:
// FUNCTION: SH3COLLISIONS 0x1000e0d0
// `vector constructor iterator'
// FUNCTION: SH3COLLISIONS 0x1000e5e0
// ??_GCZone
// FUNCTION: SH3COLLISIONS 0x1000e610
// CBoxZone::CBoxZone
// FUNCTION: SH3COLLISIONS 0x1000e9e0
// CSphereZone::CSphereZone
// FUNCTION: SH3COLLISIONS 0x1000eb20
// CSphereZone::SetHalfSize
// FUNCTION: SH3COLLISIONS 0x1000eb30
// CSphereZone::GetCenter
// FUNCTION: SH3COLLISIONS 0x1000eb40
// CSphereZone::GetHalfSize
// FUNCTION: SH3COLLISIONS 0x1000ec50
// CZonesCtrl::GetZoneCount
// FUNCTION: SH3COLLISIONS 0x1000ec70
// CZonesMesh::~CZonesMesh
// FUNCTION: SH3COLLISIONS 0x1000ecf0
// ??_ECSphereZone
// FUNCTION: SH3COLLISIONS 0x1000ed70
// ??_ECBoxZone
// FUNCTION: SH3COLLISIONS 0x1000f6c0
// ??_GCAllocListProp
// FUNCTION: SH3COLLISIONS 0x1000f6e0
// CZonesCtrlClass::GetClassID
// FUNCTION: SH3COLLISIONS 0x100100f0
// CZone::operator=
// FUNCTION: SH3COLLISIONS 0x10010130
// CZonesCtrl::Clone
// FUNCTION: SH3COLLISIONS 0x10010160
// CZonesCtrlClass::CreateInstance
// FUNCTION: SH3COLLISIONS 0x10010190
// ??_GCZonesMesh
// FUNCTION: SH3COLLISIONS 0x10010490
// ??_GCZonesCtrl
