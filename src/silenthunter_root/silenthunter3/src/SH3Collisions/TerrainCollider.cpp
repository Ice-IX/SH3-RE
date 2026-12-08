// TerrainCollider.cpp - the "TerrainCollider" controller (SH3Collisions.act, 0x10014a20-0x100156da;
// the image has no __FILE__ strings, so the file name is a reconstruction).  It keeps its object
// above the terrain using a sphere model ("Radius", in tenths of a metre).  Its second base is the
// movement constraint of ColisionableObject.cpp (constructors 0x10005060/0x10005080), returned by
// the message MSG_GET_CONSTRAINT.  The class is attested by the export
// ?rtClass@?$TRuntime@VCTerrainCollider@@$0?DFLPJEPF@UsController@@VCRuntimeProps@@@@2V...
#include <math.h>
#include <float.h>
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "../Utils/TRuntime.h"
#include "../Utils/UtilsMisc.h"
#include "../Utils/Utils.h"

#define TERRAINCOLLIDER_CLASSID 0xCA406B0B
#define COLMANAGER_CLASSID      0x36261551      // SH3ColManager.cpp
#define MSG_SET_MASK            0xFACB8AF1      // p2 ? mask |= p1 : mask &= ~p1
#define MSG_RM_RESET            0xCE48E005      // re-reads the object's position (as RestrictMovement)
#define MSG_GET_CONSTRAINT      0x1651784D      // returns the CMoveConstraint base
#define MSG_MOVE_OFFSET         0x4A342CBD      // offset -= *(float (*)[3])p2

struct Vec3                                 // FITTED
{
    float x, y, z;
    Vec3 &operator-=(const Vec3 &o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
};

// The movement constraint of a colliding object (ColisionableObject.cpp).  // our names
class CMoveConstraint
{
public:
    float m_vNormal[3];             // +0x04
    float m_fDepth;                 // +0x10

    CMoveConstraint();
    CMoveConstraint(const CMoveConstraint &other);
    virtual void Constrain(float (&from)[3], float (&to)[3]);  // 0x100050b0
    virtual void Clear(float *out);                                      // 0x100051f0
    virtual void Reset();
};

// Views of other TUs' classes (only the members used here).   // FITTED
template <class T> struct TListNodeV : public sAutoList { T *owner; };
struct CCellGridV                           // StaticObject.cpp's CCellGrid
{
    float  m_vMin[3];
    float  m_vMax[3];
    float  m_fCell;
    short *m_pCells;                // +0x1C
    int    m_nWidth;                // +0x20
    int    m_nHeight;               // +0x24
    sObject **m_pFaces;             // +0x28
    int    m_nFaces;
};
struct CCellGrid { void Locate(float *p, int *x, int *z); };    // StaticObject.cpp (0x10013540)
struct KERNEL_API sRayTracingParams;
struct CStaticObjectV : public sRenderController
{   char        _pad40[0x48 - 0x40];    // TRuntime's members (StaticObject.cpp)
    float       m_fSquareLength;    // +0x48
    CCellGridV *m_pGrid;            // +0x4C
    virtual sObject *Collide(float *sphere, float *point) = 0;     // 16
    virtual sObject *Collide2(sRayTracingParams *ray) = 0;         // 17
};
struct CColObjV : public sRenderController  // ColisionableObject
{
    char  _pad40[0x154 - 0x40];
    float m_vBox[6];                // +0x154
};
struct STerrainHitV { char _pad[0x18]; float m_vNormal[3]; char _pad24[0x3C - 0x24]; float m_fDepth; };
struct CColMgrV : public sController
{
    virtual void v14() = 0;
    virtual STerrainHitV *TerrainCollide(float *p, float radius, sRayTracingParams *ray) = 0;   // 15
};
// sObject::rtp (Kernel's ray; the type is not exported; as in SH3ColManager.cpp).
struct KERNEL_API sRayTracingParams
{
    bool (__cdecl *filter)(sObject *);     // +0x00
    float   org[3];                        // +0x04
    float   dir[3];                        // +0x10
    float   tmin;                          // +0x1C
    float   tmax;                          // +0x20
    sObject *hit;                          // +0x24
};
extern sAutoList *g_StaticObjects;          // StaticObject.cpp
extern sAutoList *g_ColisionableObjects;             // ColisionableObject.cpp
sObject *SphereObjectHit(sObject *obj, float *p, float radius, float *point, float *normal, float *depth, unsigned int flags);

class CTerrainCollider : public TRuntime<CTerrainCollider, TERRAINCOLLIDER_CLASSID, sController, CRuntimeProps>,
                         public CMoveConstraint
{
public:
    typedef TRuntime<CTerrainCollider, TERRAINCOLLIDER_CLASSID, sController, CRuntimeProps> Base;

    float    m_fRadius;             // +0x5C  "Radius" (0.2)
    int      m_n60;                 // +0x60  an instance notified after a collision (never set in this TU)
    int      m_n64;                 // +0x64  the message it is sent
    int      m_n68;                 // +0x68  the SH3ColManager (CColMgrV *), found on the first tick
    sObject *m_pReference;          // +0x6C  the object the offset is relative to
    Vec3     m_vOffset;             // +0x70  last good position (relative to m_pReference while Action runs)
    unsigned int m_nMask;           // +0x7C  (-1) what to collide with: bit 0 terrain, bit 2 collisionable objects

    CTerrainCollider(sRuntimeInstance **list, sObject *owner);
    CTerrainCollider(CTerrainCollider &other);
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual void Action(float dt);
    virtual void Reset();
    virtual ~CTerrainCollider() {}  // user-declared: ??_G 0x10014b60 resets both vptrs first
    bool Collide();
};

// FUNCTION: SH3COLLISIONS 0x10014a20
void CTerrainCollider::Reset()
{
    sController::Reset();
    m_bFlag = false;
}

// FUNCTION: SH3COLLISIONS 0x10014a80
template <>
CTerrainCollider::Base::RuntimeClass::RuntimeClass()
{
    ExportClass("TerrainCollider", "Collide the object with terrain using a sphere model", (RuntimeCategory)1000,
        new CCopyProp("Radius", "float", "The radius of sphere modelling the object [0.1m]", (void *)offsetof(CTerrainCollider, m_fRadius), 4, 0));
}
ENG_ASSERT_OFFSET(CTerrainCollider, m_fRadius, 0x5c);
template <> CTerrainCollider::Base::RuntimeClass CTerrainCollider::Base::rtClass;
#if _MSC_VER >= 1900    // C++: without an initializer the line above only declares it (VC7.1 defined it)
template <> CTerrainCollider::Base::RuntimeClass CTerrainCollider::Base::rtClass{};
#endif

// FUNCTION: SH3COLLISIONS 0x10014b00
CTerrainCollider::CTerrainCollider(sRuntimeInstance **list, sObject *owner) : Base(list, owner)
{
    m_n60 = 0;
    m_n64 = 0;
    m_n68 = 0;
    m_pReference = 0;
    m_fRadius = 0.2f;
    m_nMask = 0xFFFFFFFF;
}

// FUNCTION: SH3COLLISIONS 0x10014b90
CTerrainCollider::CTerrainCollider(CTerrainCollider &other) : Base(other), CMoveConstraint(other)
{
    m_n60 = 0;
    m_n64 = 0;
    m_fRadius = other.m_fRadius;
    m_nMask = other.m_nMask;
    m_n68 = 0;
    m_pReference = 0;
}

// The fast inverse square root on a by-value copy (FLOAT_RESTORE.md 2026-11-30): the original takes the bits of a
// stored copy of q and keeps q itself as an x87 value for y * y * q (as SH3ColManager's ColInvSqrt).
static inline float TcInvSqrt(float f) { *(int *)&f = 0x5F3485BD - (*(int *)&f >> 1); return f; }

// The sphere against the static objects' cells, the terrain and the collisionable objects' box
// ellipsoids, repeated (at most four times) while something moved it.
// Static objects: first a ray from the last good position (m_vOffset) to the new one, so a fast
// object cannot pass through a wall between two frames; then the sphere against the faces in the
// static object's grid cell, pushed out along each face normal (through the move constraint).
// Terrain (mask bit 0): the collision manager's sphere-terrain test, pushed out by its depth.
// Collisionable objects (mask bit 2): inside twice the other object's radius, the sphere is kept
// outside an ellipsoid around that object's box (half extents * 1.2 + radius + 0.1), projected
// onto the ellipsoid surface with the fast inverse square root (integer magic constant).
// FUNCTION: SH3COLLISIONS 0x10014bf0
bool CTerrainCollider::Collide()
{
    sObject *obj = (sObject *)target;
    bool again = true;
    // (one flag: the original has no separate "moved")
    int iter = 0;
    do {
        if (!again) break; again = false;
        sAutoList *n;
        for (n = g_StaticObjects; n; n = n->next) {
            CStaticObjectV *so = ((TListNodeV<CStaticObjectV> *)n)->owner;
            float *pos = obj->world.t;
            float d[3];
            d[0] = pos[0] - m_vOffset.x;
            d[1] = pos[1] - m_vOffset.y;
            d[2] = pos[2] - m_vOffset.z;
            sRayTracingParams ray;      // the direction and the length are normalized into the ray
            // (the original's grouping; unparenthesised, cl summed (d2 d2 + d0 d0) + d1 d1)
            if ((d[1] * d[1] + d[0] * d[0]) + d[2] * d[2] > FLT_MIN && (ray.tmax = Normalize(ray.dir, d)) > m_fRadius) {

                ray.org[0] = m_vOffset.x;
                ray.org[1] = m_vOffset.y;
                ray.org[2] = m_vOffset.z;



                ray.tmin = 0;

                sObject::rtp.filter = 0;
                sObject::rtp.hit = 0;
                if (so->Collide2(&ray)) {
                    pos[0] = ray.dir[0] * ray.tmax + m_vOffset.x;
                    pos[1] = ray.dir[1] * ray.tmax + m_vOffset.y;
                    pos[2] = ray.dir[2] * ray.tmax + m_vOffset.z;
                    VectorInverseTransform(*(float (*)[3])obj->local.t, obj->parent->world, *(float (*)[3])pos);
                }
            }
            float lp[3], bp[3];
            VectorInverseTransform(lp, ((sObject *)so->target)->world, *(float (*)[3])pos);
            CCellGridV *g = so->m_pGrid;
            if (!g || !utl::IntersectSphereWithBB(lp, m_fRadius, *(float (*)[2][3])g, bp))
                continue;
            int x, z;
            ((CCellGrid *)so->m_pGrid)->Locate(bp, &x, &z);
            g = so->m_pGrid;
            short s;
            if (x < 0 || z < 0 || x >= g->m_nWidth || z >= g->m_nHeight || (s = g->m_pCells[g->m_nWidth * z + x]) == -1)
                continue;
            while (s != -1) {
                if (g->m_pFaces[s]) {
                    float depth = 0;
                    float normal[3];
                    sObject *o = g->m_pFaces[s];
                    bool v = o->visible;
                    o->visible = true;
                    sObject *hit = SphereObjectHit(so->m_pGrid->m_pFaces[s], pos, m_fRadius, lp, normal, &depth, 1);
                    so->m_pGrid->m_pFaces[s]->visible = v;
                    if (hit && !(depth < FLT_MIN)) {
                        // FLOAT_RESTORE.md (2026-11-30): the scaled normal in m (the original stores it there and
                        // reads it back for the rotation; as a, b, c locals all three stayed unrounded x87 values),
                        // the rows with the original's grouping, stored z first.  cl still keeps m[0] unrounded.
                        float m[3];
                        m[0] = normal[0] * depth;
                        again = true;
                        m[1] = normal[1] * depth;
                        m[2] = normal[2] * depth;
                        float *w = &hit->world.m[0][0];
                        float x = (m[2] * w[2] + m[1] * w[1]) + m[0] * w[0];
                        float y = (m[2] * w[5] + m[1] * w[4]) + m[0] * w[3];
                        float z = (m[2] * w[8] + m[1] * w[7]) + m[0] * w[6];
                        m[2] = z;
                        m[0] = x;
                        m[1] = y;
                        Constrain(m, m);
                        pos[0] = m[0] + pos[0];
                        obj->world.t[1] = m[1] + obj->world.t[1];
                        obj->world.t[2] = m[2] + obj->world.t[2];
                        VectorInverseTransform(*(float (*)[3])obj->local.t, obj->parent->world, *(float (*)[3])pos);
                        obj->local.flag = true;
                    }
                }
                g = so->m_pGrid;
                s++;
                if (!g->m_pFaces[s] || s == -1)
                    break;
            }
        }
        if (m_nMask & 1) {
            float *pos = obj->world.t;
            STerrainHitV *h = ((CColMgrV *)m_n68)->TerrainCollide(pos, m_fRadius, 0);
            if (h) {
                float k = h->m_fDepth;
                float *lt = obj->local.t;
                again = true;
                lt[0] = k * h->m_vNormal[0];
                obj->local.t[1] = k * h->m_vNormal[1];
                obj->local.t[2] = k * h->m_vNormal[2];
                float m[3];
                Constrain(*(float (*)[3])lt, m);
                pos[0] = m[0] + pos[0];
                obj->world.t[1] = m[1] + obj->world.t[1];
                obj->world.t[2] = m[2] + obj->world.t[2];
                VectorInverseTransform(*(float (*)[3])lt, obj->parent->world, *(float (*)[3])pos);
                obj->local.flag = true;
            }
        }
        if ((m_nMask & 4) && (n = g_ColisionableObjects) != 0) {
            float *pos = obj->world.t;
            do {
                CColObjV *col = ((TListNodeV<CColObjV> *)n)->owner;
                sObject *co = (sObject *)col->target;
                float d[3];
                d[0] = pos[0] - co->world.t[0];
                d[1] = obj->world.t[1] - co->world.t[1];
                d[2] = obj->world.t[2] - co->world.t[2];
                float r = co->geometry->radius;
                r = r + r;
                if (d[0] * d[0] + d[1] * d[1] + d[2] * d[2] <= r * r) {
                    VectorInverseRotate(d, co->world.m, d);
                    float rr = m_fRadius + 0.1f;
                    float ex = (float)fabs(col->m_vBox[(d[0] >= 0.0f) * 3]) * 1.2f + rr;
                    ex = 1.0f / (ex * ex);
                    float ey = (float)fabs(col->m_vBox[(d[1] >= 0.0f) * 3 + 1]) * 1.2f + rr;
                    ey = 1.0f / (ey * ey);
                    float ez = (float)fabs(col->m_vBox[(d[2] >= 0.0f) * 3 + 2]) * 1.2f + rr;
                    ez = 1.0f / (ez * ez);
                    float q = ex * d[0] * d[0] + ey * d[1] * d[1] + d[2] * ez * d[2];
                    if (q <= 1.0f) {
                        float y = TcInvSqrt(q);
                        float sc = (1.5f - y * y * q * 0.5f) * y;
                        float e[3];
                        e[0] = d[0] * sc;
                        e[1] = d[1] * sc;
                        e[2] = sc * d[2];
                        d[0] -= e[0];
                        d[1] -= e[1];
                        d[2] -= e[2];
                        float nr[3];
                        nr[0] = e[0] * ex;
                        nr[1] = e[1] * ey;
                        nr[2] = e[2] * ez;
                        FastNormalize(nr, nr);
                        float k = nr[0] * d[0] + nr[1] * d[1] + nr[2] * d[2];
                        e[0] = (d[0] - nr[0] * k) + e[0];
                        e[1] = (d[1] - k * nr[1]) + e[1];
                        e[2] = (d[2] - k * nr[2]) + e[2];
                        obj->world.t[2] = e[0] * co->world.m[2][0] + e[1] * co->world.m[2][1] + e[2] * co->world.m[2][2] + co->world.t[2];
                        pos[0] = e[0] * co->world.m[0][0] + e[1] * co->world.m[0][1] + e[2] * co->world.m[0][2] + co->world.t[0];
                        obj->world.t[1] = e[0] * co->world.m[1][0] + e[1] * co->world.m[1][1] + e[2] * co->world.m[1][2] + co->world.t[1];
                        obj->world.flag = true;
                        VectorInverseTransform(*(float (*)[3])obj->local.t, obj->parent->world, *(float (*)[3])pos);
                        obj->local.flag = false;
                        again = true;
                    }
                }
                n = n->next;
            } while (n);
        }
        // (the result is the last pass's flag: true when the object still moved after four passes)
    } while (++iter < 4);


    return again;

}

// The first frame finds the collision manager and the reference object (class 9); then the offset
// to the reference is collided and kept.  Keeping the offset relative to the reference (the
// nearest ancestor of kind 9, an sSector: a part of the world) means that a move of the sector
// itself (re-centring the world) is not collided, only the object's own motion.
// FUNCTION: SH3COLLISIONS 0x100153a0
void CTerrainCollider::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (!obj)
        return;
    if (obj->local.flag)
        obj->UpdateMatrix(0);
    if (!m_bFlag) {
        m_n68 = (int)(m_pOwner ? m_pOwner->subObjects->FindByID(0, COLMANAGER_CLASSID, 0) : 0);
        if (!m_n68) {
            WriteLog("No collision manager, the terrain collider on object %s is useless\n", obj->name ? obj->name : "UNKNOWN");
            Remove();
            DeleteMe();
            return;
        }
        for (m_pReference = obj->parent; m_pReference && !m_pReference->IsKindOf(9); m_pReference = m_pReference->parent)
            ;
        if (m_pReference) {
            m_vOffset.x = obj->world.t[0] - m_pReference->world.t[0];
            m_vOffset.y = obj->world.t[1] - m_pReference->world.t[1];
            m_vOffset.z = obj->world.t[2] - m_pReference->world.t[2];
            m_bFlag = true;
            return;
        }
        m_vOffset.x = obj->world.t[0];
        m_vOffset.y = obj->world.t[1];
        m_vOffset.z = obj->world.t[2];
        m_bFlag = true;
        return;
    }
    if (m_pReference) {
        m_vOffset.x += m_pReference->world.t[0];
        m_vOffset.y += m_pReference->world.t[1];
        m_vOffset.z += m_pReference->world.t[2];
    }
    if (Collide() && m_n60)
        ((sRuntimeInstance *)m_n60)->Message(m_n64, 0, 0);
    if (m_pReference) {
        m_vOffset.x = obj->world.t[0] - m_pReference->world.t[0];
        m_vOffset.y = obj->world.t[1] - m_pReference->world.t[1];
        m_vOffset.z = obj->world.t[2] - m_pReference->world.t[2];
    } else {
        m_vOffset.x = obj->world.t[0];
        m_vOffset.y = obj->world.t[1];
        m_vOffset.z = obj->world.t[2];
    }
    CMoveConstraint::Reset();
}

// Messages: MSG_SET_MASK switches collision categories on/off, MSG_RM_RESET re-bases the last
// good position (after a teleport), MSG_GET_CONSTRAINT hands out the movement constraint,
// MSG_MOVE_OFFSET shifts the last good position back by the vector p2 points to.
// FUNCTION: SH3COLLISIONS 0x10015560
int CTerrainCollider::Message(int msg, unsigned int p1, unsigned int p2)
{
    switch (msg) {
    case MSG_SET_MASK:
        if (!p2)
            m_nMask &= ~p1;
        else
            m_nMask |= p1;
        return 1;
    case MSG_RM_RESET:
        {
            sObject *obj = (sObject *)target;
            obj->UpdateMatrix(0);
            if (m_pReference) {
                m_vOffset.x = obj->world.t[0] - m_pReference->world.t[0];
                m_vOffset.y = obj->world.t[1] - m_pReference->world.t[1];
                m_vOffset.z = obj->world.t[2] - m_pReference->world.t[2];
            } else {
                m_vOffset.x = obj->world.t[0];
                m_vOffset.y = obj->world.t[1];
                m_vOffset.z = obj->world.t[2];
            }
        }
        return 0;
    case MSG_GET_CONSTRAINT:
        return (int)(CMoveConstraint *)this;
    case MSG_MOVE_OFFSET:
        m_vOffset -= *(Vec3 *)p2;
        return 0;
    }
    return Base::Message(msg, p1, p2);
}

// In-class and template members emitted with the vftables (bound by sh3match):
// FUNCTION: SH3COLLISIONS 0x10014a30
// TRuntime::IsKindOf
// FUNCTION: SH3COLLISIONS 0x10014a60
// TRuntime::GetRuntimeClass
// FUNCTION: SH3COLLISIONS 0x10014a70
// CMoveConstraint::Reset adjustor thunk
// FUNCTION: SH3COLLISIONS 0x10014af0
// TRuntime::GetClassID
// FUNCTION: SH3COLLISIONS 0x10014b60
// ??_GCTerrainCollider
// FUNCTION: SH3COLLISIONS 0x10015680
// TRuntime::Clone
// FUNCTION: SH3COLLISIONS 0x100156b0
// TRuntime::RuntimeClass::CreateInstance
