// StaticObject.cpp - the "StaticObject" render controller (SH3Collisions.act, 0x100132b0-0x10014a1b;
// the image has no __FILE__ strings, so the file name is a reconstruction).  It marks its object
// as static inside the scene: a grid of square cells ("SquareLength", in tenths of a metre) is
// built over the object's geometry for the collision queries of the other objects, which find the
// static objects through a list (.bss 0x100206dc).  The class is attested by the export
// ?rtClass@?$TRuntime@VCStaticObject@@$0?FLFCJHGK@UsRenderController@@VCRuntimeProps@@@@2V...
#include <math.h>
#include <float.h>
#include <string.h>
#include <stdio.h>
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "../Utils/TRuntime.h"
#include "../Utils/Utils.h"
#include "../Stability/Stability.h"
#define STATICOBJECT_CLASSID  0xA4AD6896
#define GAMEROOT_CLASSID      0x775ABC28     // the game's scene root (game/scene.h)

struct Vec3 { float x, y, z; };             // FITTED

// The cell grid over a static object (0x30 bytes).  // our names
struct CCellGrid
{
    Vec3   m_vMin;                  // +0x00
    Vec3   m_vMax;                  // +0x0C
    float  m_fCell;                 // +0x18
    short *m_pCells;                // +0x1C  m_nWidth * m_nHeight cell indices (-1: empty)
    int    m_nWidth;                // +0x20
    int    m_nHeight;               // +0x24
    sObject **m_pFaces;             // +0x28  the objects of the cells, each list ends with 0
    int    m_nFaces;                // +0x2C

    CCellGrid(sObject *obj, float cell);
    ~CCellGrid()
    {
        if (m_pCells)
            EngFree(m_pCells);
        if (m_pFaces)
            EngFree(m_pFaces);
    }
    short GetCell(int x, int y);
    void Locate(float *p, int *x, int *z);
    void GetRange(sObject *obj, int *x0, int *x1, int *z0, int *z1);
    void RemoveObject(sObject *obj);
};

// A cell entry while the grid is built (8 bytes).   // FITTED
struct SCellEntry
{
    sObject *m_pObj;
    short    m_nNext;
    SCellEntry() { m_pObj = 0; m_nNext = -1; }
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

struct CZoneState;
int RayHit(sObject *obj, unsigned int flags, CZoneState **zone, float *normal);     // SH3ColManager.cpp
sObject *SphereObjectHit(sObject *obj, float *p, float radius, float *point, float *normal, float *depth, unsigned int flags);
void BoxCorner(float *dir, float *box, float *out);                                 // DamageEffects.cpp
bool PointInBox(float *box, float *p);                                              // ColisionableObject.cpp
static sObject *s_pCandidates[48];      // 0x100206e0 (our name)

// The list node by which other TUs find the static objects (vftable 0x100197f4).
template <class T> struct TListNode : public sAutoList     // our name
{
    T *owner;                       // +0x0C
    TListNode() : sAutoList(0) { owner = 0; }
};

// The bounding-box geometry given to an object without one (0xAC bytes, vftable 0x1001bca4).
class CStaticGeometry : public sGeometry    // our name
{
public:
    __forceinline CStaticGeometry() : sGeometry(0) {}     // FITTED: __forceinline
};

sAutoList *g_StaticObjects;         // 0x100206dc (SH3ColManager.cpp reads it)
// The corners of a cell (.data 0x10020208, used by the grid builder CCellGrid::CCellGrid).
// our name.
int g_nCubeCorners[8][3] = {
    { 0, 0, 0 }, { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 0, 1, 1 }, { 1, 0, 1 }, { 1, 1, 0 }, { 1, 1, 1 },
};

// Put on a large fixed scene object made of many parts (its children): the child
// objects are sorted into a horizontal grid once, so a collision query only tests the parts in
// the cells it touches instead of every part.
class CStaticObject : public TRuntime<CStaticObject, STATICOBJECT_CLASSID, sRenderController, CRuntimeProps>
{
public:
    typedef TRuntime<CStaticObject, STATICOBJECT_CLASSID, sRenderController, CRuntimeProps> Base;

    float      m_fSquareLength;     // +0x48  "SquareLength" (200)
    CCellGrid *m_pGrid;             // +0x4C
    TListNode<CStaticObject> m_node;    // +0x50

    CStaticObject(sRuntimeInstance **list, sObject *owner);
    CStaticObject(CStaticObject &other);
    __forceinline virtual ~CStaticObject()      // FITTED: __forceinline (inlined into ??_G)
    {
        if (m_pGrid)
            delete m_pGrid;
    }
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool render);
    virtual sObject *Collide(float *sphere, float *point);     // 16  our name and signature
    virtual sObject *Collide2(sRayTracingParams *ray);        // 17  our name and signature

    void BuildGrid();
};

// FUNCTION: SH3COLLISIONS 0x100132b0
short CCellGrid::GetCell(int x, int y)
{
    if (x >= 0 && y >= 0 && x < m_nWidth && y < m_nHeight)
        return m_pCells[m_nWidth * y + x];
    return -1;
}

// FUNCTION: SH3COLLISIONS 0x10013360
// The nearest exit of a ray from a box (the faces the ray points to): the parameter if it is below
// tmax, and the face normal.   // our name
float RayBoxExit(float *box, float *org, float *dir, float tmax, float *normal)
{
    float *d = dir;
    float *n = normal;
    int k = 3;
    do {
        int i = d - dir;
        float face;
        if (*d < -FLT_MIN)
            face = box[i + 3];
        else if (*d > FLT_MIN)
            face = box[i];
        else
            goto next;
        {
            float t = (face - org[i]) / *d;
            if (t >= 0.0f) {
                float u = t + 0.0001f;
                float x = u * dir[0] + org[0];
                float y = u * dir[1] + org[1];
                float z = u * dir[2] + org[2];
                if (box[0] <= x && x <= box[3] && box[1] <= y && y <= box[4] && box[2] <= z && z <= box[5] && t < tmax) {
                    tmax = t;
                    if (normal) {
                        normal[2] = 0;
                        normal[1] = 0;
                        normal[0] = 0;
                        *n = 1.0f;
                    }
                }
            }
        }
next:
        d++;
        n += 3;
    } while (--k);
    return tmax;
}

// FUNCTION: SH3COLLISIONS 0x100134c0
void GrowBox(float *box, float *p)     // our name
{
    if (p[0] < box[0])
        box[0] = p[0];
    else if (p[0] > box[3])
        box[3] = p[0];
    if (p[1] < box[1])
        box[1] = p[1];
    else if (p[1] > box[4])
        box[4] = p[1];
    if (p[2] < box[2])
        box[2] = p[2];
    else if (p[2] > box[5])
        box[5] = p[2];
}

// The cell (x, z) of a point in the grid's (object's local) space, clamped to the grid.  The z clamp
// to m_nHeight (not m_nHeight - 1) is the original's off-by-one; callers re-check the range.
// FUNCTION: SH3COLLISIONS 0x10013540
void CCellGrid::Locate(float *p, int *x, int *z)
{
    *x = (int)floor((p[0] - m_vMin.x) / m_fCell);
    if (*x < 0)
        *x = 0;
    if (*x >= m_nWidth)
        *x = m_nWidth - 1;
    *z = (int)floor((p[2] - m_vMin.z) / m_fCell);
    if (*z < 0)
        *z = 0;
    if (*z >= m_nHeight)
        *z = m_nHeight;
}

// The extreme point of an object's box in a direction, in its parent's space.   // FITTED
static __forceinline void Extreme(sObject *obj, float *dir, float *p)
{
    BoxCorner(dir, obj->geometry->bboxMin, p);      // the corner, then transformed in place
    Transform3D &m = obj->local;
    float x = (p[1] * m.m[0][1] + p[2] * m.m[0][2]) + p[0] * m.m[0][0] + m.t[0];
    float y = (p[1] * m.m[1][1] + p[2] * m.m[1][2]) + p[0] * m.m[1][0] + m.t[1];
    p[2] = (p[1] * m.m[2][1] + p[2] * m.m[2][2]) + p[0] * m.m[2][0] + m.t[2]; p[0] = x; p[1] = y;
}

// FUNCTION: SH3COLLISIONS 0x100135c0
// The cells an object's box covers (x0..x1, z0..z1).
void CCellGrid::GetRange(sObject *obj, int *x0, int *x1, int *z0, int *z1)
{
    float d[3], p[3];
    int dummy;
    d[0] = obj->local.m[0][0];
    d[1] = obj->local.m[0][1];
    d[2] = obj->local.m[0][2];
    Extreme(obj, d, p);
    Locate(p, x1, &dummy);
    d[0] = -d[0];
    d[1] = -d[1];
    d[2] = -d[2];
    Extreme(obj, d, p);
    Locate(p, x0, &dummy);
    d[0] = obj->local.m[2][0];
    d[1] = obj->local.m[2][1];
    d[2] = obj->local.m[2][2];
    Extreme(obj, d, p);
    Locate(p, &dummy, z1);
    d[0] = -d[0];
    d[1] = -d[1];
    d[2] = -d[2];
    Extreme(obj, d, p);
    Locate(p, &dummy, z0);
}

// FUNCTION: SH3COLLISIONS 0x10013880
// Removes an object from the cells it covers (the last entry of the cell takes its place).
void CCellGrid::RemoveObject(sObject *obj)
{
    if (!obj || !obj->geometry)
        return;
    int x0, x1, z0, z1;
    GetRange(obj, &x0, &x1, &z0, &z1);
    for (int x = x0; x <= x1; x++)
        for (int z = z0; z <= z1; z++) {
            if (x < 0 || z < 0 || x >= m_nWidth || z >= m_nHeight)
                continue;
            short s = m_pCells[m_nWidth * z + x];
            while (s != -1) {
                sObject *o = s == -1 ? 0 : m_pFaces[s];
                short last = s;
                if (o == obj) {
                    while (last != -1) {
                        short n = last + 1;
                        if (!m_pFaces[n] || n == -1)
                            break;
                        last = n;
                        if (!m_pFaces[n])
                            last = -1;
                    }
                    m_pFaces[s] = m_pFaces[last];
                    m_pFaces[last] = 0;
                }
                if (s == -1 || !m_pFaces[++s])
                    break;
            }
        }
}

// FUNCTION: SH3COLLISIONS 0x100139e0
template <>
CStaticObject::Base::RuntimeClass::RuntimeClass()
{
    ExportClass("StaticObject", "Mark this object to be static inside scene", (RuntimeCategory)1000,
        new CCopyProp("SquareLength", "float", "The length of the square cell [m]", (void *)offsetof(CStaticObject, m_fSquareLength), 4, 0));
}
ENG_ASSERT_OFFSET(CStaticObject, m_fSquareLength, 0x48);
template <> CStaticObject::Base::RuntimeClass CStaticObject::Base::rtClass;
#if _MSC_VER >= 1900    // C++: without an initializer the line above only declares it (VC7.1 defined it)
template <> CStaticObject::Base::RuntimeClass CStaticObject::Base::rtClass{};
#endif

// FUNCTION: SH3COLLISIONS 0x10013a50
CStaticObject::CStaticObject(sRuntimeInstance **list, sObject *owner) : Base(list, owner)
{
    m_fSquareLength = 200.0f;
    m_pGrid = 0;
}

// FUNCTION: SH3COLLISIONS 0x10013aa0
CStaticObject::CStaticObject(CStaticObject &other) : Base(other)
{
    m_fSquareLength = other.m_fSquareLength;
    m_pGrid = 0;
}

// The cell grid over the children of an object: each cell lists the children whose box covers it.
// Grid layout: a 2D grid in the horizontal x/z plane (height is ignored) over the box of all
// children.  Building uses a linked list per cell (SCellEntry, at most 6 entries per child); the
// result is packed into m_pFaces as consecutive 0-terminated runs, and each cell keeps the index
// of its run (-1 = empty cell).
// FUNCTION: SH3COLLISIONS 0x100143a0
CCellGrid::CCellGrid(sObject *obj, float cell)
{
    m_fCell = cell;
    m_pCells = 0;
    m_nWidth = 0;
    m_nHeight = 0;
    m_pFaces = 0;
    m_nFaces = 0;
    m_vMin.z = m_vMin.y = m_vMin.x = 0;
    m_vMax.z = m_vMax.y = m_vMax.x = 0;
    STAB_RET(!(cell > 0.0f)) if (!obj)   // COL-18: a zero/negative cell size gives an infinite width (empty grid instead)
        return;
    int n = 0;
    sObject *c;
    for (c = obj->child; c; c = c->sibling) {
        if (!c->geometry)
            continue;
        for (int (*k)[3] = g_nCubeCorners; k < g_nCubeCorners + 8; k++) {
            float *b = c->geometry->bboxMin;
            float x = b[(*k)[0] * 3];
            float y = b[(*k)[1] * 3 + 1];
            float z = b[(*k)[2] * 3 + 2];
            float p[3];
            p[0] = ((x * c->local.m[0][0] + y * c->local.m[0][1]) + z * c->local.m[0][2]) + c->local.t[0];
            p[1] = ((x * c->local.m[1][0] + y * c->local.m[1][1]) + z * c->local.m[1][2]) + c->local.t[1];
            p[2] = (y * c->local.m[2][1] + z * c->local.m[2][2]) + x * c->local.m[2][0] + c->local.t[2];
            GrowBox(&m_vMin.x, p);
        }
        n++;
    }
    m_nWidth = (int)floor((m_vMax.x - m_vMin.x) / m_fCell) + 1;
    m_nHeight = (int)floor((m_vMax.z - m_vMin.z) / m_fCell) + 1;
    m_pCells = (short *)EngAlloc(m_nWidth * m_nHeight * 2, 0, 0);
    memset(m_pCells, 0xFF, m_nHeight * m_nWidth * 2);
    int max = n * 6;
    SCellEntry *e = new SCellEntry[max];
    m_nFaces = 0;
    for (c = obj->child; c; c = c->sibling) {
        if (!c->geometry)
            continue;
        int x0, x1, z0, z1;
        GetRange(c, &x0, &x1, &z0, &z1);
        for (int x = x0; x <= x1; x++)
            for (int z = z0; z <= z1; z++) {
                STAB_DO(if (m_nFaces >= max) { WriteLog("Error when constructing static collisionable model for %s. Array overflow\n", obj->name); goto done; }) bool first = false;   // COL-18: room tested before the writes (m_nFaces = i + 2 can reach max)
                short s;
                if (x < 0 || z < 0)
                    first = true;
                else if (x >= m_nWidth || z >= m_nHeight || (s = m_pCells[m_nWidth * z + x]) == -1) {
                    if (z >= 0 && x < m_nWidth && z < m_nHeight)
                        m_pCells[m_nWidth * z + x] = (short)m_nFaces;
                    first = true;
                } else {
                    while (e[s].m_nNext != -1)
                        s = e[s].m_nNext;
                    e[s].m_nNext = (short)m_nFaces;
                }
                e[m_nFaces].m_pObj = c;
                int i = m_nFaces++;
                if (m_nFaces >= max) {
                    WriteLog("Error when constructing static collisionable model for %s. Array overflow\n", obj->name);
                    goto done;
                }
                if (first)
                    m_nFaces = i + 2;
            }
    }
done:
    if (m_nFaces) {
        m_nFaces++;
        m_pFaces = (sObject **)EngAlloc(m_nFaces * 4 + 4, 0, 0);
    }
    short k = 0;
    if (m_pFaces) {
        for (int x = 0; x < m_nWidth; x++)
            for (int z = 0; z < m_nHeight; z++) {
                if (x < 0 || z < 0)
                    continue;
                if (x < m_nWidth && z < m_nHeight) {
                    short *cp = &m_pCells[m_nWidth * z + x];
                    short s = *cp;
                    if (s != -1) {
                        *cp = k;
                        if (k < m_nFaces)
                            m_pFaces[k++] = e[s].m_pObj;
                        for (s = e[s].m_nNext; s != -1; s = e[s].m_nNext)
                            if (k < m_nFaces)
                                m_pFaces[k++] = e[s].m_pObj;
                        if (k < m_nFaces)
                            m_pFaces[k++] = 0;
                        continue;
                    }
                }
                if (z >= 0 && x < m_nWidth && z < m_nHeight)
                    m_pCells[m_nWidth * z + x] = -1;
            }
        m_pFaces[m_nFaces] = 0;
    }
    EngFree(e);
}

// FUNCTION: SH3COLLISIONS 0x10013b00
// A sphere (centre, radius) against the objects of the cell its nearest box point is in.
sObject *CStaticObject::Collide(float *sphere, float *point)
{
    if (!target || !m_pGrid)
        return 0;
    float lp[3], bp[3];
    VectorInverseTransform(lp, ((sObject *)target)->world, *(float (*)[3])sphere);
    if (!utl::IntersectSphereWithBB(lp, sphere[3], *(float (*)[2][3])m_pGrid, bp))
        return 0;
    int n = 0;
    int x, z;
    m_pGrid->Locate(bp, &x, &z);
    CCellGrid *grid = m_pGrid;
    short s = grid->GetCell(x, z);
    if (s != -1) {
        for (;;) {
            sObject *o = grid->m_pFaces[s];
            s_pCandidates[n] = o;
            if (o)
                n++;
            if (n > 47 || s == -1)
                break;
            grid = m_pGrid;
            s++;
            if (!grid->m_pFaces[s] || s == -1)
                break;
        }
    }
    float depth = 0;
    for (int i = 0; i < n; i++) {
        float normal[3];
        bool v = s_pCandidates[i]->visible;
        s_pCandidates[i]->visible = true;
        sObject *hit = SphereObjectHit(s_pCandidates[i], sphere, sphere[3], bp, normal, &depth, 1);
        s_pCandidates[i]->visible = v;
        if (hit) {
            point[2] = bp[0] * hit->world.m[2][0] + bp[2] * hit->world.m[2][2] + bp[1] * hit->world.m[2][1] + hit->world.t[2];
            point[0] = bp[0] * hit->world.m[0][0] + bp[2] * hit->world.m[0][2] + bp[1] * hit->world.m[0][1] + hit->world.t[0];
            point[1] = bp[0] * hit->world.m[1][0] + bp[2] * hit->world.m[1][2] + bp[1] * hit->world.m[1][1] + hit->world.t[1];
            return hit;
        }
    }
    return 0;
}

// FUNCTION: SH3COLLISIONS 0x10013cd0
// A ray against the objects of the cells it crosses (sObject::rtp keeps the nearest hit).
sObject *CStaticObject::Collide2(sRayTracingParams *ray)
{
    if (!target || !m_pGrid)
        return 0;
    Transform3D &tr = ((sObject *)target)->world;
    float org[3], dir[3];
    VectorInverseTransform(org, tr, *(float (*)[3])ray->org);
    VectorInverseRotate(dir, tr.m, *(float (*)[3])ray->dir);
    float *box = &m_pGrid->m_vMin.x;
    if (!PointInBox(box, org) && RayBoxExit(box, org, dir, ray->tmax, 0) >= ray->tmax)
        return 0;
    sRayTracingParams &r = sObject::rtp;
    r.tmin = 0;
    r.tmax = ray->tmax;
    r.org[0] = ray->org[0];
    r.org[1] = ray->org[1];
    r.org[2] = ray->org[2];
    r.dir[0] = ray->dir[0];
    r.dir[1] = ray->dir[1];
    r.dir[2] = ray->dir[2];
    r.filter = 0;
    r.hit = 0;
    float end[3];
    float t = ray->tmax;
    end[0] = dir[0] * t + org[0];
    end[1] = dir[1] * t + org[1];
    end[2] = dir[2] * t + org[2];
    int x0, z0, x1, z1;
    m_pGrid->Locate(org, &x0, &z0);
    m_pGrid->Locate(end, &x1, &z1);
    int i;
    if (x1 < x0) {
        i = x0;
        x0 = x1;
        x1 = i;
    }
    if (z1 < z0) {
        i = z0;
        z0 = z1;
        z1 = i;
    }
    for (int x = x0; x <= x1; x++)
        for (int &z = z0; z <= z1; z++) {   // original bug (kept): z0 is never reset, so only x0's column is walked
            CCellGrid *grid = m_pGrid;
            if (x < 0 || z < 0 || x >= grid->m_nWidth || z >= grid->m_nHeight)
                continue;
            short s = grid->m_pCells[grid->m_nWidth * z + x];
            if (s == -1)
                continue;
            for (;;) {
                sObject *o = grid->m_pFaces[s];
                CZoneState *zone = 0;
                if (o) {
                    bool v = o->visible;
                    o->visible = true;
                    RayHit(o, 1, &zone, dir);
                    o->visible = v;
                }
                if (s == -1)
                    break;
                grid = m_pGrid;
                s++;
                if (!grid->m_pFaces[s] || s == -1)
                    break;
            }
        }
    if (r.hit) {
        ray->tmax = r.tmax;
        ray->hit = r.hit;
    }
    return r.hit;
}

// FUNCTION: SH3COLLISIONS 0x10013f60
// Draws the cell grid and, when the camera is over the object, the objects of its cell (debug).
bool CStaticObject::BeforeRender(sCamera *cam, Transform3D *tr, bool render)
{
    if (!m_pGrid)
        return true;
    sCamera::LoadModelViewMatrix(tr);
    cam->BeginLines(false);
    float p[3];
    int i;
    for (i = 0; i < m_pGrid->m_nWidth; i++) {
        CCellGrid *g = m_pGrid;
        p[0] = i * m_fSquareLength * 0.1f + g->m_vMin.x;
        p[1] = g->m_vMax.y;
        p[2] = g->m_vMin.z;
        cam->MoveTo3D(p, 0xFF0000FF);
        p[2] = m_pGrid->m_vMax.z;
        cam->LineTo3D(p, 0xFFFF);
    }
    for (i = 0; i < m_pGrid->m_nHeight; i++) {
        CCellGrid *g = m_pGrid;
        p[0] = g->m_vMin.x;
        p[1] = g->m_vMax.y;
        p[2] = i * m_fSquareLength * 0.1f + g->m_vMin.z;
        cam->MoveTo3D(p, 0xFF0000FF);
        p[0] = m_pGrid->m_vMax.x;
        cam->LineTo3D(p, 0xFFFF);
    }
    cam->EndLines();
    sCamera::LoadModelViewMatrix(0);
    VectorInverseTransform(p, ((sObject *)target)->world, *(float (*)[3])cam->world.t);
    CCellGrid *g = m_pGrid;
    if (p[0] >= g->m_vMin.x && p[0] <= g->m_vMax.x && p[1] >= g->m_vMin.y && p[1] <= g->m_vMax.y
        && p[2] >= g->m_vMin.z && p[2] <= g->m_vMax.z) {
        int w = cam->viewportRight;
        float sx = *(float *)((char *)cam + 0xBC);
        int h = cam->viewportBottom;
        float sy = *(float *)((char *)cam + 0xC0);
        static sMaterial s_Back(0x10101040, 0, 0, 0, 0, 0, 0, 0);
        cam->BeginDrawPrimitive(&s_Back, 4, false);
        cam->DrawBitmap(w * sx - 300.0f - 10.0f, h * sy - 40.0f, 300.0f, 120.0f, -1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0, 0, 1.0f, 1.0f);
        cam->EndDrawPrimitive();
        utl::CString text(0x80);
        char buf[64];
        int x, z;
        m_pGrid->Locate(p, &x, &z);
        sprintf(buf, "Square %d %d\n", x, z);
        text = buf;
        g = m_pGrid;
        if (x >= 0 && z >= 0 && x < g->m_nWidth && z < g->m_nHeight) {
            short s = g->m_pCells[g->m_nWidth * z + x];
            while (s != -1) {
                sObject *o = g->m_pFaces[s];
                if (o) {
                    text += o->name;
                    text += "\n";
                }
                g = m_pGrid;
                s++;
                if (!g->m_pFaces[s])
                    break;
            }
        }
        cam->WriteText((int)(w * sx - 300.0f) + 10, (int)(h * sy - 40.0f) - 10, 0, text.m_pBuf, 0xFFFFFFFF, -1);
    }
    return true;
}

// SquareLength is given in metres (default 200) and divided by 10 for the grid, which is in model
// units (the same x0.1 scaling as the radii of AmmoDamageInfo).
// FUNCTION: SH3COLLISIONS 0x10014830
void CStaticObject::BuildGrid()
{
    if (m_pGrid)
        delete m_pGrid;
    if (target)
        m_pGrid = new CCellGrid((sObject *)target, m_fSquareLength * 0.1f);
}

// One-time setup (only under the game's scene root): builds the grid, registers the object in
// g_StaticObjects (where TerrainCollider and SH3ColManager find it) and, for an object without a
// geometry, gives it a box geometry covering the grid so that culling and queries see it.
// FUNCTION: SH3COLLISIONS 0x100148b0
void CStaticObject::Action(float dt)
{
    if (m_bFlag)
        return;
    if (!m_pOwner || !m_pOwner->IsKindOf(GAMEROOT_CLASSID)) {
        Remove();
        DeleteMe();
        return;
    }
    BuildGrid();
    m_node.owner = this;
    m_node.Remove();
    m_node.Link(&g_StaticObjects);
    sObject *obj = (sObject *)target;
    if (obj && GetRuntimeClass()->category == 1001 && !obj->geometry) {
        obj->geometry = new CStaticGeometry();
        *(Vec3 *)obj->geometry->bboxMin = m_pGrid->m_vMin;
        *(Vec3 *)obj->geometry->bboxMax = m_pGrid->m_vMax;
    }
    m_bFlag = true;
}

// In-class and template members emitted with the vftables (bound by sh3match):
// FUNCTION: SH3COLLISIONS 0x100132f0
// TRuntime::GetClassID
// FUNCTION: SH3COLLISIONS 0x10013300
// TRuntime::IsKindOf
// FUNCTION: SH3COLLISIONS 0x10013330
// TRuntime::GetRuntimeClass
// FUNCTION: SH3COLLISIONS 0x10013340
// ??_G TRuntime
// FUNCTION: SH3COLLISIONS 0x10014340
// TRuntime::Clone
// FUNCTION: SH3COLLISIONS 0x10014370
// TRuntime::RuntimeClass::CreateInstance
// FUNCTION: SH3COLLISIONS 0x100149a0
// ??_GCStaticGeometry
// FUNCTION: SH3COLLISIONS 0x100149c0
// ??_GCStaticObject
