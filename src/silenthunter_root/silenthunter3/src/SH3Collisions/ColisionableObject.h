// ColisionableObject.h - the helper classes of ColisionableObject.cpp shared with SH3ColManager.cpp
// (our file name; the image has no __FILE__ strings).  // our names
#ifndef SH3COLLISIONS_COLISIONABLEOBJECT_H
#define SH3COLLISIONS_COLISIONABLEOBJECT_H
#include "../Kernel/Kernel.h"
#include <vector>
#include "SH3ColMessages.h"
#ifndef SH3_STL_PAD    // VC7.1: empty (VS2022: vs/shared/toolchain_check.h)
#define SH3_STL_PAD
#endif

#define COLOBJECT_CLASSID   0x3420F55B

// The hit notifications of an explosive object (as in Explossive.cpp).
class IExplosive
{
public:
    virtual ~IExplosive() {}
    virtual bool OnHit(char *hit) { return false; }
    virtual bool OnCollision(char *hit) { return false; }
    virtual bool OnImpact(char *hit) { return false; }
};

// The registry of the hit listeners (SH3ColManager's MSG_GET_COLMGR; vftable 0x10019630).
class IHitListeners
{
public:
    virtual ~IHitListeners() {}
    virtual bool Register(IExplosive *l) = 0;
    virtual bool Unregister(IExplosive *l) = 0;
};

// COL-12: the registries that are alive (ColisionableObject.cpp), so that a listener can unregister in its
// destructor only from a registry that still exists.  Tracked only with the fixes on.
void ColTrackHitListeners(void *reg, bool alive);
bool ColHitListenersAlive(void *reg);

// vftable 0x10019ee4
class CHitListeners : public IHitListeners
{
public:
    std::vector<IExplosive *> m_List; SH3_STL_PAD   // +0x04

    CHitListeners() { m_List.reserve(10); ColTrackHitListeners(this, true); }    // COL-12
    virtual ~CHitListeners() { ColTrackHitListeners(this, false); }               // COL-12
    // In-class virtuals (Unregister 0x10004620, Register 0x100046d0): their IL comes with the vftable,
    // after the TU's template instances, and the vector members they first use (erase, push_back,
    // insert, _Insert_n) are compiled after them, inlined from IL as in the original.
    virtual bool Unregister(IExplosive *l)
    {
        if (!l)
            return false;
        std::vector<IExplosive *>::iterator it = m_List.begin();
        for (; it != m_List.end(); ++it)
            if (*it == l)
                break;
        if (it == m_List.end())
            return false;
        m_List.erase(it);
        return true;
    }
    virtual bool Register(IExplosive *l)
    {
        if (!l)
            return false;
        std::vector<IExplosive *>::iterator it = m_List.begin();
        for (; it != m_List.end(); ++it)
            if (*it == l)
                break;
        if (it != m_List.end())
            return false;
        m_List.push_back(l);
        return true;
    }
    void OnHit(char *hit);
};

// The sweep that asks every swept instance a message (SH3ColManager.cpp; vftable 0x1001af10).
struct CMsgFinder : public sVirtual
{
    int m_nMsg;
    CMsgFinder(int msg) { m_nMsg = msg; }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
};

// The sweep that sends a message with its parameters to every swept instance (vftable 0x10019720;
// ObjectRemains' CreateRemains).
struct CMsgSender : public sVirtual
{
    int          m_nMsg;            // +0x04
    unsigned int m_p1;              // +0x08
    unsigned int m_p2;              // +0x0C
    bool         m_bStop;           // +0x10  the sweep stops at the first answer
    CMsgSender(int msg, unsigned int p1, unsigned int p2, bool stop) { m_nMsg = msg; m_p1 = p1; m_p2 = p2; m_bStop = stop; }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
};

// The movement constraint of a colliding object (TerrainCollider's second base; vftable 0x10019f84).
class CMoveConstraint
{
public:
    float m_vNormal[3];             // +0x04
    float m_fDepth;                 // +0x10

    CMoveConstraint();
    CMoveConstraint(const CMoveConstraint &other);
    virtual void Constrain(float (&from)[3], float (&to)[3]);
    virtual void Clear(float *out);
    virtual void Reset();
};

// r = tr * v (a point by a Transform3D) and r = m * v (rotation only): ColisionableObject.cpp's
// 0x100016a0 and RestrictMovement.cpp's 0x10008aa0, called by the other TUs; the inline form is
// the expansion other TUs have in place.   // our names
void TransformPoint(float *r, float *tr, float *v);
void RotateVector(float *r, float *m, float *v);
bool PointInBox(float *box, float *p);              // ColisionableObject.cpp (0x10001730)
inline void TransformPointInline(float *r, float *tr, float *v)
{   // alias-safe (r may be v): the rows first, then the stores; the grouping of the out-of-line copy
    float x = (tr[2] * v[2] + tr[1] * v[1]) + tr[0] * v[0] + tr[9], y = (tr[5] * v[2] + tr[3] * v[0]) + tr[4] * v[1] + tr[10];
    float z = (tr[8] * v[2] + tr[6] * v[0]) + tr[7] * v[1] + tr[11];
    r[2] = z; r[0] = x; r[1] = y;
}

// A list of linked nodes (ColisionableObject's base at +0x40; vftables 0x1001963c/0x10019648).  // our names
class IObjList
{
public:
    virtual ~IObjList() {}
    virtual void Add(sAutoList *node) = 0;
    virtual void Remove(sAutoList *node) = 0;
};

class CObjList : public IObjList
{
public:
    sAutoList *m_pHead;             // +0x04

    CObjList() { m_pHead = 0; }
    virtual ~CObjList()
    {
        while (m_pHead)
            m_pHead->Remove();
    }
    virtual void Add(sAutoList *node);
    virtual void Remove(sAutoList *node);
};

// The rigid body of a ship (ColisionableObject +0xC8; another DLL's controller).  Only the slots
// SH3Collisions calls are named.   // our names and signatures
struct CRigidBody : public sController
{
    bool        m_bStarted;         // +0x40
    char        _pad41[0x58 - 0x41];
    float       m_fMass;            // +0x58
    char        _pad5C[0x80 - 0x5C];
    float       m_vCenter[3];       // +0x80  centre of mass
    Transform3D m_Transform;        // +0x8C

    virtual void v14() = 0;
    virtual void v15() = 0;
    virtual void v16() = 0;
    virtual void v17() = 0;
    virtual void v18() = 0;
    virtual sController *FindShooter(int id) = 0;                               // 19
    virtual void v20() = 0;
    virtual void v21() = 0;
    virtual void v22() = 0;
    virtual void v23() = 0;
    virtual void v24() = 0;
    virtual float GetEnergy() = 0;                                              // 25
    virtual void GetPointVelocity(float *v, float *p) = 0;                      // 26
    virtual float GetPairFactor(float *dir, float *p, CRigidBody *b, float *pb) = 0;    // 27
    virtual float GetFactor(float *dir, float *p) = 0;                          // 28
    virtual void ApplyImpulse(float *imp, float *p) = 0;                        // 29
    virtual void v30() = 0;
    virtual void ApplyTorque(float *imp, float *p, float t) = 0;                // 31
    virtual void SetHalves(sObject **halves, int n) = 0;                        // 32
    virtual void SetPosition(float *p, bool) = 0;                               // 33
    virtual void v34() = 0;
    virtual void v35() = 0;
    virtual void UpdateTransform(int) = 0;                                      // 36
};

class ColisionableObject;

// The record of a collision between two objects (Action, CollidePair) or with the terrain (the
// common 0x40 head).   // our names
struct SColPair
{
    ColisionableObject *m_pA;       // +0x00
    ColisionableObject *m_pB;       // +0x04
    sObject    *m_pObjA;            // +0x08
    sObject    *m_pObjB;            // +0x0C
    float       m_vNormal[3];       // +0x10
    float       m_vPointA[3];       // +0x1C
    float       m_vPointB[3];       // +0x28
    float       m_vImpulse[3];      // +0x34
    float       m_fEnergyA;         // +0x40
    float       m_fEnergyB;         // +0x44
};

struct STerrainHit
{
    float       m_vLocal[3];        // +0x00
    float       m_vPoint[3];        // +0x0C
    float       m_vNormal[3];       // +0x18
    int         m_nCellX;           // +0x24
    int         m_nCellZ;           // +0x28
    float       m_fEnergy;          // +0x2C  energy lost in the impact
    CRigidBody *m_pBody;            // +0x30
    ColisionableObject *m_pObject;  // +0x34
    sObject    *m_pHit;             // +0x38
    float       m_fDepth;           // +0x3C
};

struct CZoneState;

// The result of a ray or sphere query (SH3ColManager's static record, .bss 0x100205d0).
struct SRayHit
{
    float       m_vPoint[3];        // +0x00
    float       m_vLocal[3];        // +0x0C
    float       m_vNormal[3];       // +0x18
    float       m_vDir[3];          // +0x24
    float       m_vFrom[3];         // +0x30
    sObject    *m_pObject;          // +0x3C
    sObject    *m_pHit;             // +0x40
    void       *m_pSource;          // +0x44
    union { int m_n48; void *m_pAmmo; };        // +0x48  the ammunition
    union { int m_n4C; float m_fDamage; };      // +0x4C  the damage of the hit
    CZoneState *m_pZone;            // +0x50
    void       *m_pZoneType;        // +0x54
    CRigidBody *m_pBody;            // +0x58
    ColisionableObject *m_pColObj;  // +0x5C
};

// The collision effect slots of a colliding object (SH3CollisionEffects.cpp's CCollisionFx; the
// controller's base at +0x74).   // our name
#ifndef SH3COL_CCOLLISIONFX
#define SH3COL_CCOLLISIONFX
struct CCollisionFx
{
    sObject     *m_pObject;         // +0x00
    sAutoPointer m_pEffect;         // +0x04
    float        m_fTimer[3];       // +0x30

    CCollisionFx() { m_pObject = 0; m_fTimer[0] = 0; m_fTimer[1] = 0; m_fTimer[2] = 0; }
    void Update(float dt);
    sObject *Launch(int effect, float (*pos)[3]);

    static sObject *s_pEffects[3];          // SH3CollisionEffects.cpp
    static sRuntimeClass *s_pLauncherClass;
};
#endif

// The list node by which other TUs find the controllers (vftable 0x100197f4).   // FITTED
#ifndef SH3COL_TLISTNODE
#define SH3COL_TLISTNODE
template <class T> struct TListNode : public sAutoList
{
    T *owner;                       // +0x0C
    TListNode() : sAutoList(0) { owner = 0; }
};
#endif

// The net object of a controller (message 0x47; vftables 0x10019bb4/0x10019b48).   // our name
class CColObjNet : public TColMessage<0x47>
{
public:
    CColObjNet() : TColMessage<0x47>(true) {}
    virtual ~CColObjNet()
    {
        if (m_bStatic && (m_Flags & 0x84))
            MsgNet::GetDefaultMessenger()->CancelMessage(this);
    }
    virtual void *GetInterface(unsigned int iid, unsigned short role)
    {
        if (iid == MSGNET_IMESSAGE_IID && role == 0)
            return static_cast<IMessage *>(this);
        return 0;
    }
    virtual unsigned short GetRole() { return 0; }
    virtual unsigned int GetPhysicalDest() { return 2; }   // (0x10005da0, ICF-folded)
};

#define MSG_COL_SETNET     0xF2127783      // our names
#define MSG_COL_GETFX       0x49D021E3
#define MSG_COL_GETLIST     0x506DC2C6
#define MSG_COL_LISTENERS   0x095BC8D4
#define MSG_COL_MOVE        0x4A342CBD
#define COLNET_SAVELOAD_IID 0xDC4D7B64

// The collisionable object controller (0x1CC bytes; class 0x3420F55B).   // our names
// Put on every ship, submarine and other unit that can be hit: it owns the hull's hit points and
// armor, routes hits to the damage zones, applies pressure (crash depth) damage, breaks the ship
// in two and decides when it has sunk, and mirrors all of that to the other machines in
// multiplayer (CColObjNet).
class ColisionableObject : public sRenderController, public CObjList, public CCollisionFx, public CColObjNet,
    public ISaveLoad
{
public:
    // (+0xA4..+0xAF: CCollisionFx::m_fTimer, the base at +0x74; no own member here, 2026-11-04)
    float       m_fArmor;           // +0xB0  "ArmorLevel" (cm of armor, 0..100 per the editor text)
    float       m_fHitPoints;       // +0xB4  "Hit_Points": the full hit points of the hull
    float       m_fMaxHitPoints;    // +0xB8  the REMAINING hit points (despite the our name)
    float       m_fRebound;         // +0xBC  "Rebound" (0..1, collision restitution)
    float       m_fCrashDepth;      // +0xC0  "CrashDepth" (metres in the data, x0.1 after Start)
    float       m_fCrashSpeed;      // +0xC4  "CrashSpeed" (hit points per second below crash depth)
    CRigidBody *m_pBody;            // +0xC8  the ship's hydrodynamics/rigid body controller
    sRuntimeInstance *m_pZonesProps;    // +0xCC  the world's SH3ZonesProps (Data\Zones.cfg)
    sRuntimeInstance *m_pZones;     // +0xD0  the object's SH3ZonesCtrl (damage zones)
    Transform3D m_Local;            // +0xD4  world transform of this frame
    Transform3D m_Saved;            // +0x108 rigid-body (or local) transform of this frame
    float       m_vCenter[3];       // +0x13C  world bounding sphere centre
    float       m_vLocalCenter[3];  // +0x148
    float       m_vBox[6];          // +0x154
    bool        m_bInvulnerable;    // +0x16C
    int         m_nDamageType;      // +0x170  type of the last damage (1 hit, 3 collision, 4 pressure)
    short       m_nAttacker;        // +0x174  network id of the last attacker (-1 none)
    int         m_nState;           // +0x178  0 afloat, 1 set up, 2 sunk, 3 sinking/broken
    sRuntimeInstance *m_pColMgr;    // +0x17C
    CHitListeners *m_pListeners;    // +0x180
    bool        m_bStarted;         // +0x184
    bool        m_bBreakable;       // +0x185
    TListNode<ColisionableObject> m_Node;   // +0x188
    CAmmoDamageMessage *m_pDamageMsg;       // +0x198
    sObject    *m_pHalves[2];       // +0x19C
    float       m_fBreakZ;          // +0x1A4
    float       m_vBreak[3];        // +0x1A8
    int         m_nSinkFrames;      // +0x1B4
    float       m_fSinkTime;        // +0x1B8
    bool        m_bCenterValid;     // +0x1BC
    bool        m_b1BD;             // +0x1BD
    int         m_n1C0;             // +0x1C0
    bool        m_b1C4;             // +0x1C4
    float       m_fDist2;           // +0x1C8

    ColisionableObject(sRuntimeInstance **list, sObject *owner);
    ColisionableObject(ColisionableObject &other);
    virtual ~ColisionableObject();
    virtual unsigned int GetClassID() { return COLOBJECT_CLASSID; }
    virtual bool IsKindOf(unsigned int id);
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeInstance *Clone();
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool) { return true; }
    virtual void Sink();                                        // 16
    // CColObjNet
    virtual void *GetInterface(unsigned int iid, unsigned short role);
    virtual bool HandleMessage(IBaseObject *sender);
    // (GetPhysicalDest: CColObjNet's, 2)
    virtual void Serialize(CMsgStream *s);
    // ISaveLoad
    virtual void ConfigObject(unsigned int cfg) { m_bBreakable = !(cfg & 1); }
    virtual int InstantSave(IMessenger *messenger, char const *const file, char const *const name)
    {
        if (m_bStarted)
            messenger->Post(static_cast<IMessage *>(this), 0, 0);
        return 1;
    }

    int ApplyDamage(sRuntimeInstance *ammo, sRuntimeInstance *expl, SRayHit *hit, bool net);
    bool Start();
    void CreateDamage(sObject *obj, CZoneState *zone, float *dir);
    bool CanBreak(sRuntimeInstance *ammo, float *p, float damage);
    bool FindHalves();
    void Break(float *pos);         // pos: the break point (always m_vBreak), the halves' impulse point
    float ZoneDamage(sRuntimeInstance *ammo, SRayHit *hit, sObject *obj, int type);
    float CrashDamage(sObject *obj, float dt);
    void AddBreak(float *v);
    float HitDamage(sRuntimeInstance *ammo, sRuntimeInstance *zones, SRayHit *hit, int type);   // zones: not read
    void NotifyImpact(char *hit);
    void ComputeCenter();
    void UpdateCenter()
    {
        sObject *obj = (sObject *)target;
        float *c = obj->geometry->center;
        float *w = &obj->world.m[0][0], *l = &m_Local.m[0][0];    // the original's grouping at this site
        float x = (w[1] * c[1] + w[2] * c[2]) + w[0] * c[0] + w[9], y = (w[4] * c[1] + w[5] * c[2]) + w[3] * c[0] + w[10];
        float z = (w[7] * c[1] + w[8] * c[2]) + w[6] * c[0] + w[11]; m_vCenter[0] = x; m_vCenter[1] = y; m_vCenter[2] = z;
        x = (l[1] * c[1] + l[2] * c[2]) + l[0] * c[0] + l[9]; y = (l[4] * c[1] + l[5] * c[2]) + l[3] * c[0] + l[10];
        z = (l[7] * c[1] + l[8] * c[2]) + l[6] * c[0] + l[11]; m_vLocalCenter[0] = x; m_vLocalCenter[1] = y; m_vLocalCenter[2] = z;
        m_bCenterValid = true;
    }
};

extern sAutoList *g_ColisionableObjects;     // ColisionableObject.cpp (.bss 0x100202d4)

#endif
