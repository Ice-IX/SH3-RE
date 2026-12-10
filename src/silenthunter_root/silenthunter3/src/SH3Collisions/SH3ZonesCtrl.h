// SH3ZonesCtrl.h - the zones user data and its geometry (SH3ZonesCtrl.cpp), shared with
// SH3ColManager.cpp (our file name; the image has no __FILE__ strings).
#ifndef SH3COLLISIONS_SH3ZONESCTRL_H
#define SH3COLLISIONS_SH3ZONESCTRL_H
#include "../Kernel/Kernel.h"
#include "../property/property.h"

#define ZONES_CLASSID       0x1D477B17
#define MSG_ZONES_GETSWITCH 0x1D477B18      // our name: the runtime class' IRuntimeSwitch
#define MSG_ZONES_GETMESH   10000           // our names (Debris.cpp)
#define MSG_ZONES_GETSELF   10001
#define MSG_ZONES_COUNT     10002
#define MSG_ZONES_SETMODE   10003
#define MSG_ZONES_GETDATA   10004

// Switches a runtime class on and off (as in AmmoDamageInfo.h).
#ifndef SH3COL_IRUNTIMESWITCH
#define SH3COL_IRUNTIMESWITCH
struct IRuntimeSwitch
{
    virtual void Enable(bool enable) = 0;
};
#endif

// A damage zone: a sphere or a box.   // our names
// Zones are the hit boxes of a ship model (in model space): a hit or collision is assigned to
// the zone it lands in, and the zone's type (an entry of Data\Zones.cfg, SH3ZonesProps.cpp)
// decides hit points, armor, flooding and effects.
class CZone
{
public:
    int          m_nShape;          // +0x04  0 sphere, 1 box
    int          m_nType;           // +0x08  "Type" (index into the zone types of Zones.cfg; -1 none)
    bool         m_bCollision;      // +0x0C  "Collision" (the zone also takes part in ship-ship collisions)
    float        m_fArmor;          // +0x10  "ArmorLevel" (-1: the zone type's armor)
    sRefTarget  *m_pLinkTo;         // +0x14  "LinkTo" (an object property: the linked object, whose ID finds the
                                    //        sub-object the zone follows; DamageEffects.cpp)
    sRefTarget  *m_pLink;           // +0x18  the resolved link object

    CZone(int shape)
    {
        m_nShape = shape; m_nType = -1; m_bCollision = false; m_fArmor = -1.0f; m_pLinkTo = 0; m_pLink = 0;
    }
    virtual ~CZone() { if (m_pLink) m_pLink->DeleteMe(); }
    virtual CZone &operator=(const CZone &o)
    {
        m_nShape = o.m_nShape;
        m_nType = o.m_nType;
        m_pLink = o.m_pLink;
        if (m_pLink)
            m_pLink->refcount++;
        m_pLinkTo = o.m_pLinkTo;
        m_fArmor = o.m_fArmor;
        m_bCollision = o.m_bCollision;
        return *this;
    }
    virtual void SetCenter(float *c) = 0;
    virtual void Translate(float *v) = 0;
    virtual void Grow(float *v) = 0;
    virtual void SetExtents(float *v) = 0;
    virtual void SetHalfSize(float s, int axis) = 0;
    virtual float *GetCenter() = 0;
    virtual float GetHalfSize(int axis) = 0;
    virtual void GetSize(float *out) = 0;
    virtual float Distance2(float *p, float *closest) = 0;
};
struct SColVec3 { float v[3]; };    // our name: a vector copied as a whole (*(SColVec3 *)d = *(SColVec3 *)s)
class CBoxZone : public CZone
{
public:
    float m_vMin[3];                // +0x1C  "Min"
    float m_vMax[3];                // +0x28  "Max"

    CBoxZone() : CZone(1)
    {
        m_vMin[0] = m_vMin[1] = m_vMin[2] = 0;
        m_vMax[0] = m_vMax[1] = m_vMax[2] = 0;
    }
    virtual void SetCenter(float *c);
    virtual void Translate(float *v);
    virtual void Grow(float *v);
    virtual void SetExtents(float *v);
    virtual void SetHalfSize(float s, int axis);
    virtual float *GetCenter();
    virtual float GetHalfSize(int axis);
    virtual void GetSize(float *out);
    virtual float Distance2(float *p, float *closest);
};
struct SSphereShape { float m_vCenter[3]; float m_fRadius; };    // FITTED: the sphere as one 16-byte base (copied as a block)
class CSphereZone : public CZone, public SSphereShape
{
public:
    // float m_vCenter[3];          // +0x1C  "Center"
    // float m_fRadius;             // +0x28  "Radius"

    CSphereZone() : CZone(0)
    {
        m_bCollision = true;
        m_vCenter[0] = m_vCenter[1] = m_vCenter[2] = 0;
        m_fRadius = 0;
    }
    virtual void SetCenter(float *c);
    virtual void Translate(float *v);
    virtual void Grow(float *v);
    virtual void SetExtents(float *v);
    virtual void SetHalfSize(float s, int axis) { m_fRadius = s; }
    virtual float *GetCenter() { return m_vCenter; }
    virtual float GetHalfSize(int axis) { return m_fRadius; }
    virtual void GetSize(float *out);
    virtual float Distance2(float *p, float *closest);
    bool Contains(float *p);        // ColisionableObject.cpp (0x100022f0)
};

// A zone's shape data as the original reads it in DamageEffects.cpp: the floats at +0x1C (a box's min and max, a
// sphere's centre and radius).  Read through CSphereZone's second base the code differs.   // our name
inline float *ZoneShapeData(CZone *z) { return (float *)((char *)z + 0x1C); }

// The receiver of Validate's bad zones.   // our name
struct IZoneReport
{
    virtual void Report(CZone *zone) = 0;
};

// Collects the indices of the zones Validate reports (Load; vftable 0x1001b214).   // our name
struct CZoneCollector : public IZoneReport
{
    class CZonesMesh *m_pMesh;      // +0x04
    int  m_nBoxIdx[64];             // +0x08
    int  m_nBoxes;                  // +0x108
    int  m_nSphereIdx[64];          // +0x10C
    int  m_nSpheres;                // +0x20C
    virtual void Report(CZone *zone);
};

// The zones of an object (CZonesCtrl +0x4C).   // our names
class CZonesMesh
{
public:
    CSphereZone *m_pSpheres;        // +0x04  "Spheres"
    CBoxZone    *m_pBoxes;          // +0x08  "Boxes"
    int          m_nSpheres;        // +0x0C
    int          m_nBoxes;          // +0x10
    CZone       *m_pAll;            // +0x14
    int          m_n18;             // +0x18

    CZonesMesh() { m_pSpheres = 0; m_pBoxes = 0; m_nSpheres = 0; m_nBoxes = 0; m_pAll = 0; m_n18 = 0; }
    virtual ~CZonesMesh()
    {
        delete[] m_pSpheres;
        delete[] m_pBoxes;
        delete[] m_pAll;
    }
    virtual void BuildCollision();                      // 1
    virtual CSphereZone *AddSphere(float *sphere);      // 2
    virtual CBoxZone *AddBox(float *box);               // 3
    virtual void RemoveSphere(int i);                   // 4
    virtual void RemoveBox(int i);                      // 5
    virtual CSphereZone *SplitSphere(int i, int axis);  // 6
    virtual CBoxZone *SplitBox(int i, int axis);        // 7
    virtual bool Validate(IZoneReport *report, bool remove);    // 8
    virtual CZone *RayIntersect(float *org, float *dir, float *dist, float *point, float *normal, bool (*filter)(CZone *));   // 9
    int GetCount() { return m_nBoxes + m_nSpheres; }
};

// The damage state of a zone (0x68 bytes, vftable 0x1001a520; DamageEffects.cpp, dtor 0x10007970): CZonesCtrl
// keeps one per zone (m_pStates).   // our names
struct CZoneTypeV;                  // a zone type of SH3ZonesProps.cpp (CZoneType), as each TU views it
struct CZoneState
{
    CZoneState *m_pParent;          // +0x04  the zone it is linked to
    CZoneState **m_pLinks;          // +0x08
    int   m_nLinks;                 // +0x0C
    CZone      *m_pZone;            // +0x10
    float m_fLevel;                 // +0x14  damage [0..1]
    int   m_nType;                  // +0x18  damage type
    float m_fFlood;                 // +0x1C
    float m_fWater;                 // +0x20
    sAutoPointer m_Effect;          // +0x24
    sAutoPointer *m_pLinkObj;       // +0x50
    float m_fWaterDelta;            // +0x54
    float m_fWaterTimer;            // +0x58
    float m_fDelta;                 // +0x5C
    float m_fTimer;                 // +0x60
    int   m_nNextType;              // +0x64

    CZoneState();
    virtual CZoneTypeV *GetType();                  // 0
    virtual float GetFlood();                       // 1
    virtual float GetTimeToSink();                  // 2
    virtual float SetDamage(float damage, bool below, int type, float delay);  // 3
    ~CZoneState();
    void Unlink(CZoneState *z);
    void AddLink(CZoneState *z);
    __declspec(noinline) void LinkTo(CZoneState *z);     // FITTED: noinline (the original calls it from LinkZones)
    void Update(float dt, float *plane);
    void FindLinkObject(sObject *obj);
    void LinkZones(sObject *obj, Transform3D *tr);
};

// The list node by which other TUs find the zones (vftable 0x100197f4, as Debris.cpp's).  // FITTED
#ifndef SH3COL_TLISTNODE
#define SH3COL_TLISTNODE
template <class T> struct TListNode : public sAutoList
{
    T *owner;                       // +0x0C
    TListNode() : sAutoList(0) { owner = 0; }
};
#endif

class CZonesCtrlClass;

// The "SH3ZonesCtrl" user data of a model: its damage zones (CZonesMesh) and, per zone, the
// run-time damage state (m_pStates, one CZoneState per zone).  The geometry is shared between
// clones through m_pMesh; m_Mesh is the instance's own copy when it was loaded or edited.
class CZonesCtrl : public sRefTarget, public IRuntimeSwitch
{
public:
    CZonesMesh  *m_pMesh;           // +0x2C
    int          m_n30;             // +0x30
    int          m_nCargo;          // +0x34  the cargo choice (CZoneType::GetCargo's argument; 1 at start)
    CZoneState  *m_pStates;         // +0x38
    TListNode<CZonesCtrl> m_node;   // +0x3C
    CZonesMesh   m_Mesh;            // +0x4C
    sRefTarget  *m_pDamage;         // +0x68

    CZonesCtrl(sRuntimeInstance **list, unsigned int owner, bool flag);
    CZonesCtrl(CZonesCtrl &other);
    virtual ~CZonesCtrl();
    virtual unsigned int GetClassID() { return ZONES_CLASSID; }
    virtual bool IsKindOf(unsigned int id);
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeInstance *Clone() { return new CZonesCtrl(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual int Load(char *data, int size);
    virtual char *GetData(int a, int *size);
    CZonesCtrl *FindNearest(float *p, float r, float *dist, int *index, unsigned int flags, sObject *obj);
    virtual int GetZoneCount()
    {
        if (CZonesMesh *mesh = m_pMesh)
            return mesh->GetCount();
        return 0;
    }
    virtual void Enable(bool enable);

    static bool s_bEnabled;
};

#endif
