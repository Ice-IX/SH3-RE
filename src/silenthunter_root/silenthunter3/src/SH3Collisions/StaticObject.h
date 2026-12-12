// StaticObject.h - the "StaticObject" render controller (StaticObject.cpp) and its cell grid, shared with
// SH3ColManager.cpp, TerrainCollider.cpp and Explossive.cpp (our file name; the class name is attested).
#ifndef SH3COL_STATICOBJECT_H
#define SH3COL_STATICOBJECT_H
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "../Utils/TRuntime.h"
#include "../Kernel/RayTracing.h"   // sRayTracingParams (Collide2)

#define STATICOBJECT_CLASSID  0xA4AD6896

struct Vec3                                 // FITTED
{
    float x, y, z;
    Vec3 &operator-=(const Vec3 &o) { x -= o.x; y -= o.y; z -= o.z; return *this; }   // (TerrainCollider.cpp)
};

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

// The list node by which other TUs find the static objects (vftable 0x100197f4).
#ifndef SH3COL_TLISTNODE
#define SH3COL_TLISTNODE
template <class T> struct TListNode : public sAutoList     // our name
{
    T *owner;                       // +0x0C
    TListNode() : sAutoList(0) { owner = 0; }
};
#endif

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

extern sAutoList *g_StaticObjects;  // 0x100206dc: the static objects (TListNode<CStaticObject>)

#endif // SH3COL_STATICOBJECT_H
