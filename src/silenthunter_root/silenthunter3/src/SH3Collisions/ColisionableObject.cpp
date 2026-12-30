// ColisionableObject.cpp - the "ColisionableObject" render controller (SH3Collisions.act,
// 0x10001670-0x1000521f; the image has no __FILE__ strings, so the file name is a reconstruction;
// the class name is attested by its runtime class, "ColObjectCtrl Render Controller.").  The
// collision and damage state of a ship: armour, hit points, crash depth and speed, rebound; its
// net object (message 0x47), the hit listeners (CHitListeners) and the movement constraint
// (CMoveConstraint, used by TerrainCollider).  The controller: 0x1CC bytes, bases sRenderController,
// CObjList, CCollisionFx, CColObjNet, ISaveLoad (our member names).
#include <string.h>
#include <math.h>
#include <float.h>
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "../Utils/Utils.h"
#include "SH3ColMessages.h"
#include "AmmoDamageInfo.h"
#include "ColisionableObject.h"
#include "SH3ZonesCtrl.h"
#include "../Stability/Stability.h"
#include <set>      // COL-12
#include "DamageEffects.h"   // DamageEffects (CreateDamage sets its m_vDir)
#include "SH3ColManager.h"   // COLMANAGER_CLASSID
#include "ColModHooks.h"     // the mod API's hook macros (5E E3: the damage hooks below)
#define ZONESPROPS_CLASSID      0x346F3CD1      // SH3ZonesProps.cpp
#define HYDRO_CLASSID           0x2DD7AA02      // the ship's rigid body (another DLL)
#define HALFBODY_CLASSID        0x2DD74AF8      // the rigid body of a broken half (another DLL)
#define TORPEDO_CLASSID         0x2F39AE75      // SH3Sim's amun_Torpedo (Sim/Torpedo.h; was misnamed SHOOTER_CLASSID)
#define NOSINK_CLASSID          0x2E7A6593      // our name

#include "SH3ZonesProps.h"   // CZoneType, CZonesProps, CZonesPropsData (were views here)

// The zone properties' user data (SH3ZonesProps.cpp's CZonesPropsData +0x1C).   // our view
// A2-SIM-01: a zone type by index; with the fixes on, a type < 0 (-1: no type) gives SH3ZonesProps.cpp's
// default record instead of &types[-1] (a read of the heap in front of the array).
void *StabNoZoneType();             // SH3ZonesProps.cpp
// A2-SIM-01: a zone type by index; with the fixes on, type -1 (no type) gives the neutral record of
// SH3ZonesProps.cpp StabNoZoneType (damage factor 0: the original's effect) instead of reading the heap in front of
// the array. Loaded data never gets here with type -1 (CZonesCtrl::Load removes those zones); see StabNoZoneType.
#define STAB_ZONETYPE(types, type) STAB_SEL((type) < 0 ? (CZoneType *)StabNoZoneType() : &(types)[type], &(types)[type])

#include "../Sim/Amun.h"   // CSimAmmo: ApplyDamage's shot (was the CShooter view)

// The sweep of Sink: damages every zone of the hierarchy from a random point (vftable 0x10019730).
struct CSinkSweep : public sVirtual
{
    float m_vPoint[3];              // +0x04
    ColisionableObject *m_pOwner;   // +0x10
    CSinkSweep(ColisionableObject *owner) { m_vPoint[2] = 0; m_vPoint[1] = 0; m_vPoint[0] = 0; m_pOwner = owner; }
    virtual intptr_t Message(int msg, uintptr_t p1, uintptr_t p2);
};

#include "../Kernel/FastMath.h"   // FastSqrt
inline CZonesProps *ZonesProps(sRuntimeInstance *p) { return ((CZonesPropsData *)p)->m_pProps; }

typedef intptr_t (*ZoneFn)(sObject *obj, CZoneState *zone, void *ctx);   // X3: pointer-sized (sh3.exe's callbacks return the zone state)
sObject *SweepZones(sObject *obj, ZoneFn fn, void *ctx);            // SH3ZonesCtrl.cpp
void UpdateZones(sObject *obj);                                     // SH3ZonesCtrl.cpp
sObject *SphereObjectHit(sObject *obj, float *p, float radius, float *point, float *normal, float *depth, unsigned int flags);  // SH3ColManager.cpp
void ReparentChildren(sObject *obj, sObject *parent);               // DamageMessages.cpp
bool IsSubmerged(sObject *obj, unsigned int flags);                 // DamageMessages.cpp
float RandomRange(float min, float max);                            // AmmoDamageInfo.cpp

class ColisionableObjectClass : public CRuntimeProps, public IRuntimeSwitch
{
public:
    ColisionableObjectClass();
    virtual unsigned int GetClassID() { return COLOBJECT_CLASSID; }
    virtual intptr_t Message(int msg, uintptr_t p1, uintptr_t p2);
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, uintptr_t id0, uintptr_t);
    virtual void Enable(bool enable);

    static bool s_bEnabled;
};

bool ColisionableObjectClass::s_bEnabled = true;    // 0x1002008c
sAmmoDamageInfo g_DefaultAmmoInfo(0, 0);                // 0x100202d8: set up by the class (our name)
ColisionableObjectClass g_ColisionableObjectClass;  // 0x10020310
sAutoList *g_ColisionableObjects;                            // 0x100202d4: the list of the controllers (our name)
static sRuntimeClass *s_pDamageEffectsClass;        // 0x100202d0 (our name)

// FUNCTION: SH3COLLISIONS 0x10001670
void CObjList::Add(sAutoList *node) { node->Link(&m_pHead); }

// FUNCTION: SH3COLLISIONS 0x10001690
void CObjList::Remove(sAutoList *node) { node->Remove(); }

// FUNCTION: SH3COLLISIONS 0x100016a0
void TransformPoint(float *r, float *tr, float *v)
{   // all three rows before the stores: r may be v (SH3ColManager's RelativeTransform)
    float x = (tr[2] * v[2] + tr[1] * v[1]) + tr[0] * v[0] + tr[9], y = (tr[5] * v[2] + tr[3] * v[0]) + tr[4] * v[1] + tr[10];
    float z = (tr[8] * v[2] + tr[6] * v[0]) + tr[7] * v[1] + tr[11];
    r[2] = z; r[0] = x; r[1] = y;
}

// FUNCTION: SH3COLLISIONS 0x10001700
void ScaleVector(float *r, float *v, float s)       // our name
{
    r[0] = s * v[0];
    r[1] = s * v[1];
    r[2] = s * v[2];
}

// FUNCTION: SH3COLLISIONS 0x10001730
bool PointInBox(float *box, float *p)
{
    return p[0] >= box[0] && p[0] <= box[3] && p[1] >= box[1] && p[1] <= box[4] && p[2] >= box[2] && p[2] <= box[5];
}

// FUNCTION: SH3COLLISIONS 0x10001790
void ColisionableObjectClass::Enable(bool enable) { s_bEnabled = enable; }

// FUNCTION: SH3COLLISIONS 0x100017a0
sRuntimeClass *ColisionableObject::GetRuntimeClass()
{
    return ColisionableObjectClass::s_bEnabled ? &g_ColisionableObjectClass : 0;
}

// FUNCTION: SH3COLLISIONS 0x100017b0
// Start's zone check: warns about zone types that destroy the ship or affect the flotation of an
// object without a controller.   // our name
static intptr_t CheckZone(sObject *obj, CZoneState *zone_, void *ctx)
{
    ColisionableObject *col = (ColisionableObject *)ctx;
    if (!col)
        return 0;
    STAB_RETV(!col->m_pZonesProps || !ZonesProps(col->m_pZonesProps), (intptr_t)zone_) CZoneState *zone = zone_;   // COL-08: no zone properties (Zones.cfg missing): no check
    sObject *self = (sObject *)col->target;
    CZonesProps *props = ZonesProps(col->m_pZonesProps);
    if (obj == self) {
        int type = zone->m_pZone->m_nType;
        if (STAB_ZONETYPE(props->m_pTypes, type)->m_bDestructible && zone->m_fLevel < 1.0f)   // A2-SIM-01: type -1
            WriteLog("The Ship %s has a zone of type %s which destroys the ship. This might cause application to crash!\n",
                self->name ? self->name : "NO NAME", props->m_pTypeNames[type]);
    } else if (STAB_ZONETYPE(props->m_pTypes, zone->m_pZone->m_nType)->m_fFlotability > 0.0f) {   // A2-SIM-01: type -1
        if (!(*(sRuntimeInstance **)&obj->renderControllers)->FindByID(0, COLOBJECT_CLASSID, 0))
            WriteLog("The object %s on ship %s has a zone which affect flotability. This might be useles!\n",
                obj->name ? obj->name : "NO NAME", self->name ? self->name : "NO NAME");
    }
    return (intptr_t)zone_;
}

// FUNCTION: SH3COLLISIONS 0x100018f0
// The armour of a zone: its own, or its type's (negative: a factor of the object's armour).
float ColisionableObject::GetArmor(CZone *zone, CZoneType *type)
{
    if (zone->m_fArmor >= 0.0f)
        return zone->m_fArmor;
    if (type->m_fArmor >= 0.0f)
        return -(type->m_fArmor * zone->m_fArmor);
    return -(-(m_fArmor * type->m_fArmor) * zone->m_fArmor);
}

// FUNCTION: SH3COLLISIONS 0x10001940
intptr_t CMsgSender::Message(int msg, uintptr_t p1, uintptr_t p2)
{
    sRuntimeInstance *inst = (sRuntimeInstance *)p1;
    intptr_t res = inst ? inst->Message(m_nMsg, m_p1, m_p2) : 0;
    return m_bStop ? res : 0;
}

// FUNCTION: SH3COLLISIONS 0x10001980
// Sends MSG_COL_SETNET to every controller of a hierarchy.   // our name
void SetNetHierarchy(sObject *obj, bool set, bool breakable)
{
    if (obj) {
        bool net[2];
        net[0] = breakable;
        net[1] = set;
        CMsgSender sender(MSG_COL_SETNET, (uintptr_t)net, 0, false);
        utl::FullHSweep::Sweep(obj, &sender, 0, 0x1D);
    }
}

// FUNCTION: SH3COLLISIONS 0x100019f0
// Starts (or creates) the DamageEffects controller of a damaged zone.
void ColisionableObject::CreateDamage(sObject *obj, CZoneState *zone_, float *dir)
{
    CZoneState *zone = zone_;
    if (obj && m_pZonesProps && ZonesProps(m_pZonesProps) && (zone->m_fLevel > 0.0f || zone->m_fDelta > 0.0f)
        && s_pDamageEffectsClass) {
        sRuntimeInstance *de = obj->controllers->FindByID(0, DAMAGEEFFECTS_CLASSID, 0);
        if (!de) {
            sObject *root = (sObject *)target;
            for (sObject *p = root->parent; p; p = p->parent)
                root = p;
            de = s_pDamageEffectsClass->CreateInstance((sRuntimeInstance **)&obj->controllers, (uintptr_t)root, (uintptr_t)this);
            if (!de)
                return;
            ((sController *)de)->Assign(obj, 0, 0);
            ((sController *)de)->Reset();
        }
        ((sController *)de)->running = true;
        if (dir) {
            float *d = ((DamageEffects *)de)->m_vDir;
            d[0] = dir[0];
            d[1] = dir[1];
            d[2] = dir[2];
        }
    }
}

// FUNCTION: SH3COLLISIONS 0x10001ad0
intptr_t CSinkSweep::Message(int msg, uintptr_t p1, uintptr_t p2)
{
    sObject *obj = (sObject *)p1;
    sObject *self = (sObject *)m_pOwner->target;
    CZonesCtrl *zones;
    if (obj == self)
        zones = (CZonesCtrl *)m_pOwner->m_pZones;
    else
        zones = (CZonesCtrl *)obj->subObjects->FindByID(0, ZONES_CLASSID, 0);
    if (zones && zones->m_pStates) {
        int n = zones->GetZoneCount();
        float p[3];
        if (obj == (sObject *)m_pOwner->target) {
            p[0] = m_vPoint[0];
            p[1] = m_vPoint[1];
            p[2] = m_vPoint[2];
        } else {
            TransformPoint(p, &self->world.m[0][0], m_vPoint);
            VectorInverseTransform(p, obj->world, p);
        }
        for (int i = 0; i < n; i++) {
            CZoneState *z = &zones->m_pStates[i];
            float d = (float)z->m_pZone->Distance2(p, 0);
            z->GetType();
            float level;
            if (z->GetType()->m_fFlotability <= 0.0f)
                level = (float)(Random32() * 2.3283064365386963e-10);
            else
                level = 1.0f;
            z->SetDamage(level, true, m_pOwner->m_nDamageType, FastSqrt(d) * 3.0f);
            m_pOwner->CreateDamage(obj, z, 0);
        }
    }
    return 0;
}

// A hit of enough damage low in the hull near the break line breaks the ship in two.
// Conditions: the ship has two halves, the damage is at least 10, the hit is at or below the
// ship's waterline (local y <= 0) and the ship is not deeper than -1.  The damage is normalized
// (damage / EF * 10, scaled up as the ship loses hit points); the distance to the break line
// along the keel must be within 10% of the ship's length (0.3 without a geometry).  The break
// chance in percent is then (1 - 10 * relative distance) * normalized damage.
// FUNCTION: SH3COLLISIONS 0x10001c80
bool ColisionableObject::CanBreak(sRuntimeInstance *ammo, float *p, float damage)
{
    if (!m_bBreakable) return false;
    sObject *obj = (sObject *)target;
    if (!(damage < 10.0f) && !(p[1] > 0.0f) && !(obj->local.t[1] < -1.0f)) {    // NaN passes (original's tests)
        damage = damage / ((sAmmoDamageInfo *)ammo)->m_fEF * 10.0f;
        if (m_fHitPointsLeft < 0.0f)
            damage = (1.0f - m_fHitPointsLeft / m_fHitPoints) * damage;
        sGeometry *g = obj->geometry;
        float d = (float)fabs(p[2] - m_fBreakZ);
        if (!g) {
            if (d > 0.3f)
                return false;
        } else {
            d = d / (g->bboxMax[2] - g->bboxMin[2]);
            if (d > 0.1f)
                return false;
        }
        return RandomRange(0.0f, 100.0f) < (1.0f - d * 10.0f) * damage;
    }
    return false;
}

// FUNCTION: SH3COLLISIONS 0x10001da0
// The two halves of a breakable ship: children named as the ship plus two characters.
bool ColisionableObject::FindHalves()
{
    sObject *obj = (sObject *)target;
    if (!obj)
        return false;
    sObject *c = obj->child;
    if (!c || !obj->name)
        return false;
    int len = strlen(obj->name);
    int n = 0;
    sObject **h = m_pHalves;
    do {
        char *name = c->name;
        if (name && strlen(name) == (unsigned int)(len + 2) && !strncmp(obj->name, name, len) && c->geometry) {
            n++;
            *h++ = c;
        }
    } while (n != 2 && (c = c->sibling) != 0);
    return m_pHalves[1] != 0;
}

// FUNCTION: SH3COLLISIONS 0x10001e70
// Breaks the ship: the children go to the half they are over, the halves replace the ship.
void ColisionableObject::Break(float *pos)
{
    sObject *obj = (sObject *)target;
    sObject *parent = obj->parent;
    if (!parent)
        return;
    m_nState = 3;
    for (sObject *c = obj->child; c;) {
        sObject *next = c->sibling;
        if (c->visible) {
            for (int i = 0; i < 2; i++) {
                float p[3];
                VectorInverseTransform(p, m_pHalves[i]->local, *(float (*)[3])c->local.t);
                sGeometry *g = m_pHalves[i]->geometry;
                if (g->bboxMin[0] < p[0] && g->bboxMin[2] < p[2] && p[0] < g->bboxMax[0] && p[2] < g->bboxMax[2]) {
                    if (c != m_pHalves[i])
                        c->ChangeParent(m_pHalves[i], true);
                    break;
                }
            }
        }
        c = next;
    }
    bool net[2], off[2];            // off: the broken ship's own hierarchy leaves the net
    net[0] = m_bBreakable; net[1] = true;
    unsigned char world = MsgNet::GetDefaultIDManager()->SetCrtWorld(m_ID.machine);
    int i;
    for (i = 0; i < 2; i++) {
        if (m_pHalves[i]) {
            sController *ctl = utl::FindCtl(m_pHalves[i], COLOBJECT_CLASSID, false);
            if (ctl)
                ctl->Message(MSG_COL_SETNET, (uintptr_t)net, 0);
            m_pHalves[i]->ChangeParent(parent, true);
        }
    }
    MsgNet::GetDefaultIDManager()->SetCrtWorld(world);
    if (m_pBody)
        m_pBody->BreakUp(m_pHalves, 2);
    if (m_bBreakable && !m_ID.IsNil()) {
        CShipBrakeMessage *msg = (CShipBrakeMessage *)IObjectCreator::Create(0x4F);
        if (msg) {
            msg->m_bStatic = false;
            msg->m_To = m_ID;
            msg->m_Pos.a = *(int *)&m_vBreak[0];
            msg->m_Pos.b = *(int *)&m_vBreak[1];
            msg->m_Pos.c = *(int *)&m_vBreak[2];
            MsgNet::GetDefaultMessenger()->Post(static_cast<IMessage *>(msg), 0, 0);
        }
    }
    off[0] = m_bBreakable; off[1] = false;
    { CMsgSender sender(MSG_COL_SETNET, (uintptr_t)off, 0, false);
    utl::FullHSweep::Sweep(obj, &sender, 0, 0x1D); }   // (the sender dies before the node leaves the list)
    m_Node.Remove();
    for (i = 0; i < 2; i++) {
        sObject *h = m_pHalves[i];
        if (h) {
            h->visible = true;
            sController *body = utl::FindCtl(h, HALFBODY_CLASSID, false);
            if (body) {
                body->Reset();
                float imp[3];
                imp[0] = ((CSimUnit *)body)->m_vCenter[0] * -10.0f;
                imp[1] = ((CSimUnit *)body)->m_vCenter[1] * -10.0f;
                imp[2] = ((CSimUnit *)body)->m_vCenter[2] * -10.0f;
                ((CSimUnit *)body)->ApplyImpulse(pos, imp);
            }
            sRuntimeInstance *col = (*(sRuntimeInstance **)&h->renderControllers)->FindByID(0, COLOBJECT_CLASSID, 0);
            if (col) {
                ((ColisionableObject *)col)->Reset();
                ((ColisionableObject *)col)->Action(0);
                ((ColisionableObject *)col)->m_fHitPointsLeft = 0;
            }
        }
    }
    parent->RemoveChild(obj, m_bBreakable, true);
}

// FUNCTION: SH3COLLISIONS 0x100022f0
bool CSphereZone::Contains(float *p)
{
    float dx = p[0] - m_vCenter[0];
    float dy = p[1] - m_vCenter[1];
    float dz = p[2] - m_vCenter[2];
    return (dx * dx + dz * dz) + dy * dy < m_fRadius * m_fRadius;
}

// FUNCTION: SH3COLLISIONS 0x100024f0
void ColisionableObject::ComputeCenter()
{
    if (!m_bCenterValid) {
        sObject *obj = (sObject *)target;
        TransformPoint(m_vCenter, &obj->world.m[0][0], obj->geometry->center);
        TransformPoint(m_vLocalCenter, &m_Local.m[0][0], obj->geometry->center);
        m_bCenterValid = true;
    }
}

// FUNCTION: SH3COLLISIONS 0x10002550
ColisionableObjectClass::ColisionableObjectClass()
{
    ExportClass("ColisionableObject", "ColObjectCtrl Render Controller.", (RuntimeCategory)1001,
        new CCopyProp("ArmorLevel", "float", "The armor level in cm [0..100]", (void *)offsetof(ColisionableObject, m_fArmor), 4,
        new CCopyProp("Hit_Points", "float", "The amount of hitpoints this ship can take", (void *)offsetof(ColisionableObject, m_fHitPoints), 4,
        new CCopyProp("CrashDepth", "float", "The maximum depth this ship survives", (void *)offsetof(ColisionableObject, m_fCrashDepth), 4,
        new CCopyProp("CrashSpeed", "float", "The number of hitpoints to be acumulated in 1 sec when ship under crash depth", (void *)offsetof(ColisionableObject, m_fCrashSpeed), 4,
        new CCopyProp("Rebound", "float?=0.45", "The rebound coeficient [0..1] to be used when colliding with other objects", (void *)offsetof(ColisionableObject, m_fRebound), 4, 0))))));
    g_DefaultAmmoInfo.m_fMinRadius = 0.025f;
    g_DefaultAmmoInfo.m_fMaxRadius = 0.1f;
    g_DefaultAmmoInfo.m_fMinEF = 20.0f;
    g_DefaultAmmoInfo.m_fMaxEF = 25.0f;
    g_DefaultAmmoInfo.m_fAP = 100.0f;
    g_DefaultAmmoInfo.Randomize();
}
ENG_ASSERT_OFFSET(ColisionableObject, m_fArmor, 0xb0);
ENG_ASSERT_OFFSET(ColisionableObject, m_fHitPoints, 0xb4);
ENG_ASSERT_OFFSET(ColisionableObject, m_fCrashDepth, 0xc0);
ENG_ASSERT_OFFSET(ColisionableObject, m_fCrashSpeed, 0xc4);
ENG_ASSERT_OFFSET(ColisionableObject, m_fRebound, 0xbc);

// FUNCTION: SH3COLLISIONS 0x10002730
// The first Action: the halves, the zones and the hydro controller; links the controller.
bool ColisionableObject::Start()
{
    sObject *obj = (sObject *)target;
    if (!obj->geometry) {
        sAutoList::Remove();
        sRefTarget::DeleteMe();
        return false;
    }
    if (m_nState != 1) {
        if (FindHalves()) {
            sObject **ph = m_pHalves;
            for (int n = 2; n; n--, ph++) {
                sObject *h = *ph;
                if (!h)
                    continue;
                h->visible = false;
                ColisionableObject *col = (ColisionableObject *)(*(sRuntimeInstance **)&h->renderControllers)->FindByID(0, COLOBJECT_CLASSID, 0);
                if (!col) {
                    col = (ColisionableObject *)Clone();
                    col->m_fHitPointsLeft *= 0.5f;
                    col->m_fHitPoints *= 0.5f;
                    col->Link((sAutoList **)&h->renderControllers);
                    col->Assign(h, 0, 0);
                }
                col->Stop();
                float a[3], b[3];
                a[2] = h->geometry->bboxMin[2];
                b[2] = h->geometry->bboxMax[2];
                a[0] = 0;
                a[1] = 0;
                b[0] = 0;
                b[1] = 0;
                TransformPoint(a, &h->local.m[0][0], a);
                TransformPoint(b, &h->local.m[0][0], b);
                float z = a[2];
                if (fabs(b[2]) < fabs(a[2]))
                    z = b[2];
                if (m_fBreakZ != 0.0f)
                    z = (z + m_fBreakZ) * 0.5f;
                m_fBreakZ = z;
            }
        }
        m_pZones = obj->subObjects->FindByID(0, ZONES_CLASSID, 0);
        UpdateZones(obj);
        if (m_pZonesProps)
            SweepZones(obj, CheckZone, this);
        m_fHitPointsLeft = m_fHitPoints;
        m_nState = 1;
        m_fCrashDepth *= 0.1f;
    }
    if (!s_pDamageEffectsClass)
        s_pDamageEffectsClass = sRuntimeClass::GetRuntimeClass("DamageEffects");
    m_pBody = (CSimUnit *)utl::FindCtl(obj, HYDRO_CLASSID, false);
    if (!m_pBody)
        WriteLog("The ship %s has no hydro controller. The collisions won't properly work without it\n",
            obj->name ? obj->name : "NO NAME");
    else if (!m_pBody->m_bStarted) {
        m_pBody->Action(0);
        if (!m_pBody->m_bStarted)
            return false;
    }
    sObject *root = obj;
    for (sObject *p = obj->parent; p; p = p->parent)
        root = p;
    m_pColMgr = root->subObjects->FindByID(0, COLMANAGER_CLASSID, 0);
    m_Node.owner = this;
    m_Node.Remove();
    m_Node.Link(&g_ColisionableObjects);
    m_nState = 0;
    return true;
}

// FUNCTION: SH3COLLISIONS 0x10002a10
void *ColisionableObject::GetInterface(unsigned int iid, unsigned short role)
{
    if (iid == 0x47)
        return static_cast<CColObjNet *>(this);     // the net object
    if (iid == COLNET_SAVELOAD_IID)
        return static_cast<ISaveLoad *>(this);
    if (iid == MSGNET_IMESSAGE_IID && role == 0)
        return static_cast<IMessage *>(this);
    return 0;
}

// Messages: the collision effect slots, network registration on/off (MSG_COL_SETNET: p1 points
// to {breakable, register}), the hit listener registry, a shift of the stored transforms by a
// vector (MSG_COL_MOVE; the saved rigid-body transform is in 10x units) and the object list.
// FUNCTION: SH3COLLISIONS 0x10002a60
intptr_t ColisionableObject::Message(int msg, uintptr_t p1, uintptr_t p2)
{
    switch (msg) {
    case MSG_COL_GETFX:
        return (intptr_t)static_cast<CCollisionFx *>(this);
    case MSG_COL_SETNET: {
        bool *net = (bool *)p1;
        if (net[1]) {
            m_bBreakable = net[0];
            if (m_ID.IsNil())
                m_ID = MsgNet::GetDefaultIDManager()->RegisterObject(static_cast<IBaseObject *>(this));
            m_pDamageMsg->m_To = m_ID;
            return 0;
        }
        MsgNet::GetDefaultIDManager()->ReleaseID(m_ID);
        m_ID.SetNil();
        return 0;
    }
    case MSG_COL_LISTENERS:
        return (intptr_t)m_pListeners;
    case MSG_COL_MOVE: {
        float *v = (float *)p2;
        m_Local.t[0] -= v[0];
        m_Local.t[1] -= v[1];
        m_Local.t[2] -= v[2];
        m_Saved.t[0] -= v[0] * 10.0f;
        m_Saved.t[1] -= v[1] * 10.0f;
        m_Saved.t[2] -= v[2] * 10.0f;
        m_bCenterValid = false;
        return 0;
    }
    case MSG_COL_GETLIST:
        return (intptr_t)static_cast<CObjList *>(this);
    }
    return sRenderController::Message(msg, p1, p2);
}

// The damage of an explosion to the zones of a hierarchy (recursive over the children).
// The mod API's damage hooks (5E E3), in the VS2022 DLL only (plain code in VC7.1):
//   SH3F_DAMAGE: HitDamage asks for the factor of a hit after the hull's damage (the community patch's included) and
//     scales the hull's hit points with it; ZoneDamage scales its zones by s_modDamage, which HitDamage sets only
//     around its ZoneDamage call and only for a factor other than 1 (the direct hit's zone follows the hull's damage).
//     CrashDamage asks once per frame, at the first pressure damage, and scales the zones' and the hull's.
//   SH3EV_DAMAGE: at the end of HitDamage, while a mod listens.
//   SH3OV_DAMAGE (part 2): Hit after the filter (the hull's hit points; the zones' factor joins the filter's, and the
//     direct hit's zone takes the game's hull damage times it: modDirect), Sink at Action's hull failure, Flood in
//     Action after CrashDamage (each zone; written only when the answer differs).
#if defined(SH3MOD_DLL)
static float s_modDamage = 1.0f;    // ZoneDamage's factor while HitDamage runs it (1: none)
static float ModHull(float left, float full)   // the hull's damage 0..1
{
    float d = full > 0.0f ? 1.0f - left / full : 0.0f;
    return d > 0.0f ? (d < 1.0f ? d : 1.0f) : 0.0f;
}
static __declspec(noinline) float ModDamageFactor(CSimUnit *body, int type, float left, float full, float amount)
{
    SH3CtxDamage c = { sizeof(c), ColModUnit(body), type, ModHull(left, full), amount };
    return SH3MOD_FILTER_F32(SH3F_DAMAGE, &c, 1.0f);
}
static __declspec(noinline) void ModDamageEvent(CSimUnit *body, int type, float before, float left, float full)
{
    SH3EvDamage ev = { sizeof(ev), ColModUnit(body), type, ModHull(before, full), ModHull(left, full), before - left };
    SH3MOD_DLL_RAISE(SH3EV_DAMAGE, &ev);
}
static __declspec(noinline) void ModDamageHit(CSimUnit *body, int type, float left, float full, int direct,
                                              float *hull, float *zoneK, float *directDamage)
{
    SH3ModOverrideMatch m = ColModMatch(body);
    if (!m.unit)
        return;
    SH3DamageHit c = { sizeof(c), m.unit, type, ModHull(left, full), *hull, left, full, direct };
    SH3DamageOutcome o = { *hull, 1.0f };
    if (SH3MOD_OVERRIDE_AT(SH3OV_DAMAGE, &m, SH3MOD_DAMAGE_HIT, &c, &o) != SH3MOD_OK)
        return;
    if (o.zoneFactor != 1.0f || o.hullHitPoints != *hull)
        *directDamage = *hull * o.zoneFactor;
    if (o.hullHitPoints != *hull)
        *hull = o.hullHitPoints;
    if (o.zoneFactor != 1.0f)
        *zoneK *= o.zoneFactor;
}
static __declspec(noinline) void ModZonesFlood(CSimUnit *body, CZonesCtrl *zones, float dt)
{
    if (!zones || !zones->m_pStates)
        return;
    SH3ModOverrideMatch m = ColModMatch(body);
    if (!m.unit)
        return;
    int n = zones->CZonesCtrl::GetZoneCount();          // (as CZoneState::GetType below: no virtual calls)
    if (n > 1024)
        n = 1024;                   // (a model has far fewer zones; DamageEffects sends the first 128)
    for (int i = 0; i < n; i++) {
        CZoneState *z = &zones->m_pStates[i];
        CZoneType *t = g_pZonesProps ? STAB_ZONETYPE(g_pZonesProps->m_pTypes, z->m_pZone->m_nType) : 0;
        SH3ZoneFlood c = { sizeof(c), m.unit, i, z->m_pZone->m_nType, t ? t->m_nCategory : -1, z->m_fLevel, z->m_fWater,
                           z->m_fFlood, dt, 0 };
        float f = z->m_fFlood;
        if (SH3MOD_OVERRIDE_AT(SH3OV_DAMAGE, &m, SH3MOD_DAMAGE_FLOOD, &c, &f) == SH3MOD_OK && f != z->m_fFlood)
            z->m_fFlood = f;
    }
}
static __declspec(noinline) bool ModDamageSinks(CSimUnit *body, int type)   // the hull failed: the owner's Sink (true: it sinks)
{
    SH3ModOverrideMatch m = ColModMatch(body);
    if (!m.unit)
        return true;
    SH3DamageSink c = { sizeof(c), m.unit, type };
    sh3i32 sinks = 1;
    return SH3MOD_OVERRIDE_AT(SH3OV_DAMAGE, &m, SH3MOD_DAMAGE_SINK, &c, &sinks) != SH3MOD_OK || sinks != 0;
}
#define COLMOD_ZONE(zd)         if (s_modDamage != 1.0f) zd *= s_modDamage;
#define COLMOD_HIT_BEGIN        float modK = 1.0f, modDirect = -1.0f; const bool modListen = SH3MOD_DLL_LISTENING(SH3EV_DAMAGE); \
                                const float modBefore = modListen ? m_fHitPointsLeft : 0.0f;
#define COLMOD_HIT_FACTOR(type) if (SH3MOD_FILTERING(SH3F_DAMAGE)) { \
                                    modK = ModDamageFactor(m_pBody, type, m_fHitPointsLeft, m_fHitPoints, hit->m_fDamage); \
                                    if (modK != 1.0f) hit->m_fDamage *= modK; } \
                                if (SH3MOD_OWNED(SH3OV_DAMAGE)) ModDamageHit(m_pBody, type, m_fHitPointsLeft, m_fHitPoints, \
                                    !(ammo->m_fMaxRadius > 0.0f) && hit->m_pZone, &hit->m_fDamage, &modK, &modDirect);
#define COLMOD_DIRECT(x)        (modDirect >= 0.0f ? modDirect : (x))
#define COLMOD_SINKS            && (!SH3MOD_OWNED(SH3OV_DAMAGE) || ModDamageSinks(m_pBody, m_nDamageType))
#define COLMOD_FLOOD(dt)        if (SH3MOD_OWNED(SH3OV_DAMAGE)) ModZonesFlood(m_pBody, (CZonesCtrl *)m_pZones, dt);
#define COLMOD_ZONES_BEGIN      if (modK != 1.0f) s_modDamage = modK;
#define COLMOD_ZONES_END        if (modK != 1.0f) s_modDamage = 1.0f;
#define COLMOD_HIT_END(type)    if (modListen) ModDamageEvent(m_pBody, type, modBefore, m_fHitPointsLeft, m_fHitPoints);
#define COLMOD_PRESSURE_BEGIN   float modK = -1.0f;     // (asked at the first damage)
static __declspec(noinline) float ModCrushDepth(CSimUnit *body, float crash)    // SH3F_CRUSH_DEPTH (0.13): scene units
{
    SH3CtxCrushDepth c = { sizeof(c), ColModUnit(body) };
    float game = crash * 10.0f;
    float v = SH3MOD_FILTER_F32(SH3F_CRUSH_DEPTH, &c, game);
    return v == game || !(v > 0.0f) || !(v - v == 0.0f) ? crash : v * 0.1f;
}
#define COLMOD_CRUSH_BEGIN      float modCrash = m_fCrashDepth; if (SH3MOD_FILTERING(SH3F_CRUSH_DEPTH)) modCrash = ModCrushDepth(m_pBody, modCrash);
#define COLMOD_CRASH            modCrash
#define COLMOD_PRESSURE(d)      if (SH3MOD_FILTERING(SH3F_DAMAGE)) { if (modK < 0.0f) \
                                    modK = ModDamageFactor(m_pBody, 4, m_fHitPointsLeft, m_fHitPoints, d); \
                                    if (modK != 1.0f) d *= modK; }
#else
#define COLMOD_ZONE(zd)
#define COLMOD_HIT_BEGIN
#define COLMOD_HIT_FACTOR(type)
#define COLMOD_DIRECT(x)        (x)
#define COLMOD_SINKS
#define COLMOD_FLOOD(dt)
#define COLMOD_ZONES_BEGIN
#define COLMOD_ZONES_END
#define COLMOD_HIT_END(type)
#define COLMOD_PRESSURE_BEGIN
#define COLMOD_PRESSURE(d)
#define COLMOD_CRUSH_BEGIN
#define COLMOD_CRASH            m_fCrashDepth
#endif

// Every zone in splash range takes AmmoDamageInfo::GetDamage(distance, zone armor) scaled by its
// type's damage factor (1 / HitPoints, so 1.0 = destroyed); `below` tells whether the nearest
// point of the zone is under water (flooding).  The return value is the summed "value" of the
// damaged zones (their weight in the ship's total damage).
// FUNCTION: SH3COLLISIONS 0x10002bd0
float ColisionableObject::ZoneDamage(sRuntimeInstance *ammo_, SRayHit *hit, sObject *obj, int type)
{
    sAmmoDamageInfo *ammo = (sAmmoDamageInfo *)ammo_;
    if (m_bInvulnerable)
        return 0.0f;
    CZonesProps *props = STAB_SEL(m_pZonesProps ? ZonesProps(m_pZonesProps) : 0, ZonesProps(m_pZonesProps));   // COL-08: no zone properties
    float total = 0.0f;
    CZonesCtrl *zones;
    if (obj == (sObject *)target)
        zones = (CZonesCtrl *)m_pZones;
    else
        zones = (CZonesCtrl *)obj->subObjects->FindByID(0, ZONES_CLASSID, 0);
    if (STAB_SEL(zones && zones->m_pStates && props, zones && zones->m_pStates)) {   // COL-08
        int n = zones->GetZoneCount();
        float lp[3];
        VectorInverseTransform(lp, obj->world, hit->m_vFrom);
        int pen = ammo->Penetrates(obj, hit);   // GetDamage's mode (0 / 1 / 2)
        for (int i = 0; i < n; i++) {
            CZoneState *z = &zones->m_pStates[i];
            CZoneType *t = STAB_ZONETYPE(props->m_pTypes, z->m_pZone->m_nType);   // A2-SIM-01: type -1
            if (!t)
                continue;
            float closest[3];
            float d2 = (float)z->m_pZone->Distance2(lp, closest);
            float dist = d2 > FLT_MIN ? FastSqrt(d2) : 0.0f;
            float armor = GetArmor(z->m_pZone, t);
            float dmg = ammo->GetDamage(dist, armor, pen);
            if (dmg > 0.0f) { float zd = dmg * t->m_fDamageFactor; COLMOD_ZONE(zd)
                float extra = (dist * 40.0f + 5.0f) * 0.04f;
                if (t->m_nCargo && extra < t->m_fExplodingTime)
                    extra = t->m_fExplodingTime;    // (the delay; the excess damage SetDamage returns is summed)
                extra = (float)z->SetDamage(zd, closest[1] + obj->world.t[1] < 0.0f, type, extra);
                total = (float)z->GetType()->m_nHitPoints * extra + total;
                float s = ammo->m_fEF * 100.0f;
                float dir[3];
                dir[0] = s * hit->m_vDir[0];
                dir[1] = s * hit->m_vDir[1];
                dir[2] = s * hit->m_vDir[2];
                CreateDamage(obj, z, dir);
            }
        }
    }
    if (obj != (sObject *)target && obj->sibling)
        total += ZoneDamage(ammo, hit, obj->sibling, type);
    if (obj->child)
        total += ZoneDamage(ammo, hit, obj->child, type);
    return total;
}

// The damage of the zones under their crash depth and of the hull under the crash depth.
// Depths are measured along the ship's up axis from the sea surface and shrink with the damage
// already taken (ratio = remaining / full hit points): a damaged hull fails shallower.  Damage
// starts at 80% (zones) or 70% (hull) of that limit and grows linearly up to CrashSpeed hit points
// per second at the limit (damage type 4 = pressure).  m_fHitPointsLeft holds the
// remaining hit points and m_fHitPoints the full value.
// FUNCTION: SH3COLLISIONS 0x10002e70
float ColisionableObject::CrashDamage(sObject *obj, float dt)
{
    CZonesCtrl *zones;
    if (!m_bInvulnerable && (zones = (CZonesCtrl *)m_pZones) != 0 && zones->m_pStates && m_fHitPointsLeft > 0.0f && m_fHitPointsLeft <= m_fHitPoints) {
        float ratio = m_fHitPointsLeft / m_fHitPoints; COLMOD_PRESSURE_BEGIN
        float ux = obj->world.m[1][0];
        float uy = obj->world.m[1][1];
        float uz = obj->world.m[1][2];
        float ty = obj->world.t[1];
        int n = zones->GetZoneCount();
        for (int i = 0; i < n; i++) {
            CZoneState *z = &zones->m_pStates[i];
            if (z->GetType()->m_fCrashDepth > 0.0f) {
                float lim = ratio * z->GetType()->m_fCrashDepth;
                float lim8 = lim * 0.8f;
                float *c = z->m_pZone->GetCenter();
                float depth = -(c[0] * ux + c[1] * uy + c[2] * uz + ty);
                if (lim8 < depth) {
                    float dmg = (depth - lim8) / (lim - lim8) * m_fCrashSpeed * dt; COLMOD_PRESSURE(dmg) z->SetDamage(dmg * z->GetType()->m_fDamageFactor, true, 4, 0);
                    CreateDamage(obj, z, 0);
                }
            }
        }
        float k; COLMOD_CRUSH_BEGIN
        if (COLMOD_CRASH > 1.0f)
            k = (COLMOD_CRASH - 1.0f) * ratio + 1.0f;
        else
            k = ratio * COLMOD_CRASH;
        float k7 = k * 0.7f;
        float x, yz;
        if (m_pBody) {
            yz = uy * m_pBody->m_vCenter[1] + uz * m_pBody->m_vCenter[2];
            x = m_pBody->m_vCenter[0];
        } else {
            yz = uy * obj->world.t[1] + uz * obj->world.t[2];
            x = obj->world.t[0];
        }
        float depth = -(ux * x + yz + ty);
        if (k7 < depth) {
            float dmg = (depth - k7) / (k - k7) * m_fCrashSpeed * dt; COLMOD_PRESSURE(dmg)
            if (dmg > 0.0f) {
                m_nDamageType = 4;
                m_fHitPointsLeft -= dmg;
                return 0.0f;
            }
        }
    }
    return 0.0f;
}

// FUNCTION: SH3COLLISIONS 0x10003100
// Sinks the ship: every zone is damaged from a random point of the bounding box.
void ColisionableObject::Sink()
{
    m_nState = 3;
    CSinkSweep sweep(this);
    sObject *obj = (sObject *)target;
    if (obj->geometry) {
        int i = (int)(2.0 * (Random32() * 2.3283064365386963e-10));
        int j = (int)(2.0 * (Random32() * 2.3283064365386963e-10));
        // (the geometry is read again at every use)
        sweep.m_vPoint[0] = (&obj->geometry->bboxMin[0])[i * 3];
        float hi = obj->geometry->bboxMax[1];
        float lo = obj->geometry->bboxMin[1];
        // (the height straight into the sweep point)
        if (lo >= hi) sweep.m_vPoint[1] = hi; else
            sweep.m_vPoint[1] = (float)((hi - lo) * (Random32() * 2.3283064365386963e-10) + lo);
        sweep.m_vPoint[2] = (&obj->geometry->bboxMin[2])[j * 3];
    }
    obj->HierarchySweep(&sweep, 0, 1);
}

// FUNCTION: SH3COLLISIONS 0x10003230
void ColisionableObject::AddBreak(float *v)
{
    if (m_pHalves[1] && m_bBreakable && ((sObject *)target)->parent) {
        m_vBreak[0] += v[0];
        m_vBreak[1] += v[1];
        m_vBreak[2] += v[2];
        Break(m_vBreak);
    }
}

// FUNCTION: SH3COLLISIONS 0x100034e0
ColisionableObject::~ColisionableObject()
{
    delete m_pListeners;
    if (m_pDamageMsg) {
        m_pDamageMsg->m_bStatic = false;
        m_pDamageMsg->DeleteMe();
    }
}

// FUNCTION: SH3COLLISIONS 0x10003590
bool ColisionableObject::IsKindOf(unsigned int id)
{
    return id == COLOBJECT_CLASSID || sRenderController::IsKindOf(id);
}

// The damage of a hit: the hull's hit points, then the zones (direct hit or explosion radius).
// type: 1 shell/torpedo hit, 3 collision, 4 pressure (the type is kept in m_nDamageType for the
// sinking logic).  A splash hit on the hull uses the depth of the explosion sphere in the hull
// as distance.  A hit that breaks the keel (CanBreak) adds an upward break impulse, capped by the
// rigid body's mass.
// FUNCTION: SH3COLLISIONS 0x10003600
float ColisionableObject::HitDamage(sRuntimeInstance *ammo_, sRuntimeInstance *zones, SRayHit *hit, int type)
{
    sAmmoDamageInfo *ammo = (sAmmoDamageInfo *)ammo_;
    if (m_bInvulnerable)
        return 0.0f;
    COLMOD_HIT_BEGIN
    if (type == 1 || type == 3) {
        hit->m_fDamage = 0; CPCOL_HULL_BEGIN(zones, type, ammo)    // (community patch: AmmoDamageInfo.h)
        if (hit->m_pHit == (sObject *)target || !(ammo->m_fMaxRadius > FLT_MIN))     // (NaN: direct)
            hit->m_fDamage = ammo->GetDamage(0.0f, m_fArmor, 1);
        else {
            float point[3], normal[3];
            float depth = 0.0f;
            if (SphereObjectHit((sObject *)target, hit->m_vFrom, ammo->m_fMaxRadius, point, normal, &depth, 0))
                hit->m_fDamage = ammo->GetDamage(ammo->m_fMaxRadius - depth, m_fArmor, 1);
        } CPCOL_HULL_END(zones, type) COLMOD_HIT_FACTOR(type)
        if (!(hit->m_fDamage < FLT_MIN)) {     // (NaN counts, as the original)
            m_nDamageType = type;
            m_fHitPointsLeft -= hit->m_fDamage;
        }
    }
    float total = 0.0f > -m_fHitPointsLeft ? 0.0f : -m_fHitPointsLeft;   // (a max(0, x) macro: one store)
    if (ammo->m_fMaxRadius > 0.0f) { COLMOD_ZONES_BEGIN total += ZoneDamage(ammo, hit, hit->m_pObject, type); COLMOD_ZONES_END } else {
        CZoneState *z = hit->m_pZone;
        if (z) {
            if (COLMOD_DIRECT(hit->m_fDamage) < FLT_MIN)
                return 0.0f;
            float r = (float)z->SetDamage(COLMOD_DIRECT(hit->m_fDamage) * hit->m_pZoneType->m_fDamageFactor, false, type, 0);
            total = (float)z->GetType()->m_nHitPoints * r + total;
            sObject *o = hit->m_pHit;
            if (!o)
                o = hit->m_pObject;
            float s = hit->m_fDamage * 100.0f;
            float dir[3];
            dir[0] = s * hit->m_vDir[0];
            dir[1] = s * hit->m_vDir[1];
            dir[2] = s * hit->m_vDir[2];
            CreateDamage(o, z, dir);
        }
    }
    if (CanBreak(ammo, hit->m_vLocal, total)) {
        total *= 1000.0f;
        if (m_pBody) {
            float lim = 2.0f / m_pBody->m_fMass;
            if (lim < total)
                total = lim;
        }
        float v[3];
        v[0] = total * 0.0f;
        v[1] = total;
        v[2] = v[0];
        AddBreak(v);
    }
    COLMOD_HIT_END(type)
    return total;
}

// FUNCTION: SH3COLLISIONS 0x100039f0
void CHitListeners::OnHit(SRayHit *hit)
{ STAB_DO(std::vector<IExplosive *> list(m_List); for (std::vector<IExplosive *>::iterator it = list.begin(); it != list.end(); ++it) (*it)->OnHit(hit); return)   // COL-16: a copy, as NotifyImpact (a listener may (un)register in its OnHit)
    for (std::vector<IExplosive *>::iterator it = m_List.begin(); it != m_List.end(); ++it)
        (*it)->OnHit(hit);
}

// Every tick: start-up on the first tick, the crash-depth damage, then the sinking logic:
//   m_nState 0 = afloat, 1 = set-up done (Start), 2 = sunk (removed), 3 = sinking / broken.
// The sink timer runs while m_nSinkFrames is non-zero (it is set from outside this TU, through
// the controller's layout); after 30 s the ship counts as sunk: its rigid body stops and, if it is
// breakable and submerged, its sub-objects are handed to the parent and the ship is removed (with
// a CObjectDestroyedMessage to the other machines).  When the hit points run out the ship is
// sunk (Sink) and a CShipDiedMessage carries the random seed so all machines sink it the same way.
// FUNCTION: SH3COLLISIONS 0x10003a40
void ColisionableObject::Action(float dt)
{
    CCollisionFx::Update(dt);
    sObject *obj = (sObject *)target;
    if (!obj)
        return;
    if (!m_bStarted) {
        m_pObject = obj;
        if (!Start())
            return;
        obj->UpdateMatrix(1);
        ComputeCenter();
        utl::ComputeBoundingBox(obj, *(float (*)[2][3])m_vBox);
        m_bStarted = true;
    }
    m_Saved = m_pBody ? m_pBody->m_Frame.T() : obj->local;
    m_Local = obj->world;
    CrashDamage(obj, dt); COLMOD_FLOOD(dt)
    if (m_nState != 2) {
        if (!m_nSinkFrames)
            m_fSinkTime = 0;
        else {
            m_nSinkFrames--;
            m_fSinkTime += dt;
            if (m_fSinkTime > 30.0f && m_pBody && !m_pBody->IsKindOf(NOSINK_CLASSID)) {
                m_nState = 2;
                m_fSinkTime = 5.0f;
                m_pBody->Stop();
                if (!m_bBreakable || !IsSubmerged(obj, 1))
                    return;
                if (!m_ID.IsNil()) {
                    CObjectDestroyedMessage *msg = new CObjectDestroyedMessage(false);
                    msg->m_To = m_ID;
                    MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
                }
                SetNetHierarchy(obj, false, m_bBreakable);
                ReparentChildren(obj, obj->parent);
                m_Node.Remove();
                obj->parent->RemoveChild(obj, true, true);
                return;
            }
        }
    }
    if (m_nState == 0 && m_fHitPointsLeft <= 0.0f && m_bBreakable COLMOD_SINKS) {
        if (!m_ID.IsNil()) {
            CShipDiedMessage *msg = new CShipDiedMessage(false);
            if (msg) {
                msg->m_nShip = Random32();
                msg->m_To = m_ID;
                MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
            }
        }
        m_fHitPointsLeft = 0;
        Sink();
    }
}

// Network state sync of the ship: state, remaining hit points and sink timer.
// FUNCTION: SH3COLLISIONS 0x10003cd0
void ColisionableObject::Serialize(CMsgStream *s)
{
    if (!m_bStarted) {
        Action(0);
        if (!m_bStarted)
            return;
    }
    CColMsgStream *cs = (CColMsgStream *)s;
    cs->SerializeInt(m_nState);
    cs->SerializeInt(*(int *)&m_fHitPointsLeft);
    cs->SerializeInt(*(int *)&m_fSinkTime);
}

// The damage of an ammunition hit: finds the zone hit, rolls the penetration of the zone, sends the
// hit to the other machines, then applies it (HitDamage) and tells the listeners.
// The zone's type modifies the shot: unless the shooter is aiming at this very zone type of this
// ship (own[]), the shot only gets the zone's damage multiplier when a roll against the type's
// hit chance succeeds and the AP penetrates; then EF and the splash radii are multiplied by it.
// The posted CAmmoDamageMessage carries the random seed, so the receiving machine replays the
// same rolls (HandleMessage).
// FUNCTION: SH3COLLISIONS 0x10003d60
int ColisionableObject::ApplyDamage(sRuntimeInstance *ammo_, sRuntimeInstance *expl_, SRayHit *hit, bool net)
{
    STAB_RETV(!ammo_, 0) if (!hit)   // COL-01/COL-02: no AmmoDamageInfo: ammo->Randomize() on NULL
        return 0;
    sAmmoDamageInfo *ammo = (sAmmoDamageInfo *)ammo_;
    CSimAmmo *expl = (CSimAmmo *)expl_;
    ammo->Randomize();
    if (ammo->m_nExplosive == 1)
        net = false;
    sObject *obj = (sObject *)target;
    CZonesProps *props = m_pZonesProps ? ZonesProps(m_pZonesProps) : 0;
    CZonesCtrl *zones = 0;          // also HitDamage's (unread) second argument, as in the original.  A3-COL-08: zeroed before the branches as the original (0x10003d6a); it was uninitialised when hit->m_pZone is preset
    if (!hit->m_pZone) {
        hit->m_pZoneType = props ? &props->m_pTypes[(unsigned short)props->m_nDefault] : 0;
        float lp[3];
        if (!hit->m_pHit || !(zones = (CZonesCtrl *)hit->m_pHit->subObjects->FindByID(0, ZONES_CLASSID, 0))) {
            zones = (CZonesCtrl *)m_pZones;
            VectorInverseTransform(lp, hit->m_pObject->world, hit->m_vPoint);
            if (!zones)
                goto nozone;
        } else
            VectorInverseTransform(lp, hit->m_pHit->world, hit->m_vPoint);
        if (zones->m_pMesh) {
            for (int i = 0; i < zones->GetZoneCount(); i++) {
                CZone *z = zones->m_pStates[i].m_pZone;
                bool in;
                if (z->m_nShape == 0)
                    in = ((CSphereZone *)z)->Contains(lp);
                else if (z->m_nShape == 1)
                    in = PointInBox(((CBoxZone *)z)->m_vMin, lp);
                else
                    continue;
                if (in) {
                    hit->m_pZone = &zones->m_pStates[i];
                    break;
                }
            }
            if (hit->m_pZone)
                hit->m_pZoneType = props ? STAB_ZONETYPE(props->m_pTypes, hit->m_pZone->m_pZone->m_nType) : 0;   // A2-SIM-01: type -1
        }
    } else
        hit->m_pZoneType = props ? STAB_ZONETYPE(props->m_pTypes, hit->m_pZone->m_pZone->m_nType) : 0;   // A2-SIM-01: type -1
nozone:
    STAB_DO(if (!props) hit->m_pZone = 0)   // A2-SIM-01: without zone properties (m_pZoneType 0) the hit counts as zoneless: GetArmor and HitDamage read the zone type
    {
    sAmmoDamageInfo local(*ammo);
    CZoneState *zone = hit->m_pZone;
    if (STAB_SEL(zone && expl && expl->IsKindOf(TORPEDO_CLASSID) && zone->GetType(), zone && expl && expl->IsKindOf(TORPEDO_CLASSID))) {   // COL-08: GetType() is 0 without zone properties
        int *own = (int *)expl->m_pTargetInfo;
        if (!own || own[0] == -1 || own[0] != zone->GetType()->m_nCategory || own[1] != (int)obj->ID[0] || own[2] != (int)obj->ID[1]) {
            if (zone->GetType()->m_fCriticalChance <= FLT_MIN)
                goto done;
            float r = RandomRange(0.0f, 1.0f);
            if (zone->GetType()->m_fCriticalChance <= r || ammo->Penetrates(obj, hit) != 2)
                goto done;
        }
        CZoneType *t = hit->m_pZoneType;
        local.m_fEF *= t->m_fMultiplier;
        ammo = &local;
        local.m_fMinRadius = local.m_fMinRadius * t->m_fMultiplier * 10.0f;
        local.m_fMaxRadius = local.m_fMaxRadius * t->m_fMultiplier * 10.0f;
    }
done:
    hit->m_pAmmo = ammo;
    if (STAB_SEL(net && expl, net)) {   // COL-02: a plain AmmoDamageInfo with m_nExplosive != 1 and no shooter
        if (expl->m_Link.m_pTarget) {
            SSimFound *r = (SSimFound *)expl->m_Link.m_pTarget->Message(0x9B191BF3, 0x4B911073, 0);   // SIMMSG_QUERYKIND: the shooter's SSimFound
            if (!r || !r->m_p)
                m_nAttacker = -1;
            else
                m_nAttacker = (short)r->m_p->m_ID.id;   // its CUnit's network id (CUnit +0x3C)
        }
        if (m_pDamageMsg && !m_ID.IsNil()) {
            m_pDamageMsg->m_nSeed = Random32();
            m_pDamageMsg->m_nShooter = expl->GetSlot();
            m_pDamageMsg->m_nFlags = 0;
            m_pDamageMsg->m_nAttacker = m_nAttacker;
            if (hit->m_pHit == (sObject *)target)
                m_pDamageMsg->m_nFlags |= 2;
            VectorInverseTransform(*(float (*)[3])m_pDamageMsg->m_vPos, obj->world, hit->m_vFrom);
            MsgNet::GetDefaultMessenger()->Post(m_pDamageMsg, 0, 0);
        }
    }
    if (!hit->m_pZone)
        hit->m_fDamage = ammo->GetDamage(0, m_fArmor, 1);
    else
        hit->m_fDamage = ammo->GetDamage(0, GetArmor(hit->m_pZone->m_pZone,
            hit->m_pZoneType), hit->m_pHit == (sObject *)target);
    HitDamage(ammo, (sRuntimeInstance *)zones, hit, 1);
    if (expl)
        expl->Hit(hit);
    if (hit->m_pSource)
        m_pListeners->OnHit(hit);
    return 1;
    }
}
ENG_ASSERT_OFFSET(CUnit, m_ID, 0x3c);   // the attacker id read above

// The network messages of a ship (multiplayer): 0x4D ship died (sink with the sender's seed),
// 0x4E object destroyed (remove it), 0x4F ship broke (break at the given point), 0x50 ammunition
// damage (rebuild the hit from the message and replay ApplyDamage with the sender's seed).
// FUNCTION: SH3COLLISIONS 0x100041e0
bool ColisionableObject::HandleMessage(IBaseObject *sender)
{
    if (!m_bStarted) {
        Action(0);
        if (!m_bStarted)
            return true;
    }
    sObject *obj = (sObject *)target;
    if (!sender)
        return false;
    switch (sender->GetObjectType()) {
    case 0x4D: {
        unsigned int seed = Random32();
        RandomSeed(((CShipDiedMessage *)sender)->m_nShip);
        Sink();
        RandomSeed(seed);
        return true;
    }
    case 0x4E:
        m_nState = 2;
        SetNetHierarchy(obj, false, m_bBreakable);
        ReparentChildren(obj, obj->parent);
        m_Node.Remove();
        obj->parent->RemoveChild(obj, false, true);
        return true;
    case 0x4F:
        m_vBreak[0] = *(float *)&((CShipBrakeMessage *)sender)->m_Pos.a;
        m_vBreak[1] = *(float *)&((CShipBrakeMessage *)sender)->m_Pos.b;
        m_vBreak[2] = *(float *)&((CShipBrakeMessage *)sender)->m_Pos.c;
        Break(m_vBreak);
        return true;
    case 0x50:
        break;
    default:
        Trace("NET: Invalid message %d received by collisionable", sender->GetObjectType());
        return false;
    }
    CAmmoDamageMessage *msg = (CAmmoDamageMessage *)sender;
    static SRayHit s_NetHit;    // 0x10020330: the hit of a received CAmmoDamageMessage (our name; its own .bss section)
    s_NetHit.m_vLocal[0] = msg->m_vPos[0];
    s_NetHit.m_vLocal[1] = msg->m_vPos[1];
    s_NetHit.m_vLocal[2] = msg->m_vPos[2];
    TransformPoint(s_NetHit.m_vPoint, &obj->world.m[0][0], s_NetHit.m_vLocal);
    s_NetHit.m_vFrom[2] = s_NetHit.m_vPoint[2];
    s_NetHit.m_pColObj = this;
    s_NetHit.m_vFrom[0] = s_NetHit.m_vPoint[0];
    s_NetHit.m_vFrom[1] = s_NetHit.m_vPoint[1];
    s_NetHit.m_pBody = m_pBody;
    int index = 0;
    s_NetHit.m_pObject = obj;
    if (!(msg->m_nFlags & 2)) {
        float dist;
        CZonesCtrl *zones = STAB_SEL(m_pZones ? ((CZonesCtrl *)m_pZones)->FindNearest(s_NetHit.m_vPoint, 0.0001f, &dist, &index, 1, 0) : 0, ((CZonesCtrl *)m_pZones)->FindNearest(s_NetHit.m_vPoint, 0.0001f, &dist, &index, 1, 0));   // COL-01: a ship without zones takes the no-zone path
        if (zones) {
            s_NetHit.m_pZone = &zones->m_pStates[index];
            s_NetHit.m_pHit = (sObject *)zones->m_nOwner;
            goto found;
        }
        obj = 0;
    }
    s_NetHit.m_pHit = obj;
    s_NetHit.m_pZone = 0;
found: STAB_RETV(!m_pBody, true)   // COL-01: no hydro controller: FindShooter on NULL
    s_NetHit.m_pSource = m_pBody->Get44988(msg->m_nShooter);
    if (!s_NetHit.m_pSource)
        s_NetHit.m_pAmmo = 0;
    else
        s_NetHit.m_pAmmo = ((sObject *)((sController *)s_NetHit.m_pSource)->target)->subObjects->FindByID(0, AMMODAMAGEINFO_CLASSID, 0);
    unsigned int seed = Random32();
    RandomSeed(msg->m_nSeed);
    ApplyDamage(STAB_SEL(s_NetHit.m_pAmmo ? (sRuntimeInstance *)s_NetHit.m_pAmmo : (sRuntimeInstance *)&g_DefaultAmmoInfo, (sRuntimeInstance *)s_NetHit.m_pAmmo), (sRuntimeInstance *)s_NetHit.m_pSource, &s_NetHit, false);   // COL-01: shooter (or its AmmoDamageInfo) gone here: replayed with the default ammunition
    m_nAttacker = msg->m_nAttacker;
    RandomSeed(seed);
    return true;
}

// COL-12: the live CHitListeners (ColisionableObject's and SH3ColManager's).  A ShipDamageState that dies
// before its ColisionableObject unregisters itself; one that dies after it (the normal unload: ~sObject frees
// the RCL first) finds its registry gone here and leaves it alone.  A registry allocated later at the same
// address is harmless: Unregister of a listener it does not hold does nothing.
// Objects are created and deleted on the main thread only (no loader threads in the game), so no lock.
static std::set<void *> *s_pHitListeners;

void ColTrackHitListeners(void *reg, bool alive)
{
    if (!StabOn())
        return;
    if (alive) {
        if (!s_pHitListeners)
            s_pHitListeners = new std::set<void *>;
        s_pHitListeners->insert(reg);
    } else if (s_pHitListeners) {
        s_pHitListeners->erase(reg);
    }
}

bool ColHitListenersAlive(void *reg)
{
    return reg && s_pHitListeners && s_pHitListeners->find(reg) != s_pHitListeners->end();
}

// Register/Unregister are in-class virtuals (ColisionableObject.h).
// FUNCTION: SH3COLLISIONS 0x10004620
// CHitListeners::Unregister
// FUNCTION: SH3COLLISIONS 0x100046d0
// CHitListeners::Register

// Defaults: armor 0, 120 hit points, rebound 0.45, crash depth 300 (multiplied by 0.1 in Start),
// crash speed 1 hit point per second.  `owner` is the world: its SH3ZonesProps user data (the
// shared Zones.cfg) is looked up there and created if missing.
// FUNCTION: SH3COLLISIONS 0x10004ac0
ColisionableObject::ColisionableObject(sRuntimeInstance **list, sObject *owner) : sRenderController(list)
{
    m_fArmor = 0;
    m_fHitPoints = 120.0f;
    m_fHitPointsLeft = 120.0f;
    m_fRebound = 0.45f;
    m_fCrashDepth = 300.0f;
    m_fCrashSpeed = 1.0f;
    m_bBreakable = true;
    m_bInvulnerable = false;
    m_nDamageType = 0;
    m_nState = 0;
    m_bStarted = false;
    m_pBody = 0;
    m_pDamageMsg = (CAmmoDamageMessage *)IObjectCreator::Create(0x50);
    m_pDamageMsg->m_bStatic = true;
    m_nAttacker = -1;
    m_Local.Init(true, true);
    m_Saved.Init(true, true);
    m_pListeners = new CHitListeners;
    m_Flags = 4;
    m_unused_1C0 = 0;
    m_unused_1BD = false;
    m_unused_1C4 = false;
    m_fDist2 = 0;
    m_fBreakZ = 0;
    m_vBreak[2] = m_vBreak[1] = m_vBreak[0] = 0;
    m_pHalves[0] = 0;
    m_pHalves[1] = 0;
    m_nSinkFrames = 0;
    m_fSinkTime = 0;
    m_bCenterValid = false;
    m_pColMgr = 0;
    if (!owner) {
        if (list)
            WriteMessage("There is something wrong with creation of collision controller! There is no world!");
        return;
    }
    m_pZonesProps = 0;
    for (m_pZonesProps = owner->subObjects; m_pZonesProps && !m_pZonesProps->IsKindOf(ZONESPROPS_CLASSID);
         m_pZonesProps = (sRuntimeInstance *)m_pZonesProps->next)
        ;
    if (!m_pZonesProps) {
        m_pZonesProps = sRuntimeClass::Create("SH3ZonesProps", &owner->subObjects, (uintptr_t)owner, 0);
        if (!m_pZonesProps)
            WriteMessage("Could not create the ZonesProps user data!");
    }
}

// FUNCTION: SH3COLLISIONS 0x10004d60
ColisionableObject::ColisionableObject(ColisionableObject &other) : sRenderController(other)
{
    m_fArmor = other.m_fArmor;
    m_fHitPointsLeft = other.m_fHitPointsLeft;
    m_fHitPoints = other.m_fHitPoints;
    m_fRebound = other.m_fRebound;
    m_fCrashDepth = other.m_fCrashDepth;
    m_fCrashSpeed = other.m_fCrashSpeed;
    m_bBreakable = other.m_bBreakable;
    m_bInvulnerable = other.m_bInvulnerable;
    m_nDamageType = 0;
    m_nState = 0;
    m_bStarted = false;
    m_pBody = 0;
    m_pDamageMsg = (CAmmoDamageMessage *)IObjectCreator::Create(0x50);
    m_pDamageMsg->m_bStatic = true;
    m_nAttacker = -1;
    m_Local.Init(true, true);
    m_Saved.Init(true, true);
    m_pListeners = new CHitListeners;
    m_unused_1BD = false;
    m_unused_1C0 = 0;
    m_unused_1C4 = false;
    m_fDist2 = 0;
    m_fBreakZ = 0;
    m_Flags = 4;
    m_vBreak[2] = m_vBreak[1] = m_vBreak[0] = 0;
    m_pHalves[0] = 0;
    m_pHalves[1] = 0;
    m_nSinkFrames = 0;
    m_fSinkTime = 0;
    m_bCenterValid = false;
    m_pColMgr = 0;
    m_pZonesProps = other.m_pZonesProps;
    m_unused_1BD = other.m_unused_1BD;
}

// FUNCTION: SH3COLLISIONS 0x10004fa0
// Tells the listeners of an impact (on a copy of the listener list).
void ColisionableObject::NotifyImpact(STerrainHit *hit)
{
    m_nSinkFrames = 3;
    std::vector<IExplosive *> list(m_pListeners->m_List);
    for (std::vector<IExplosive *>::iterator it = list.begin(); it != list.end(); ++it)
        (*it)->OnImpact(hit);
}

// FUNCTION: SH3COLLISIONS 0x10005000
sRuntimeInstance *ColisionableObject::Clone()
{
    return new ColisionableObject(*this);
}

// FUNCTION: SH3COLLISIONS 0x10005030
sRuntimeInstance *ColisionableObjectClass::CreateInstance(sRuntimeInstance **list, uintptr_t id0, uintptr_t)
{
    return new ColisionableObject(list, (sObject *)id0);
}

// FUNCTION: SH3COLLISIONS 0x10005060
CMoveConstraint::CMoveConstraint()
{
    m_vNormal[0] = m_vNormal[1] = m_vNormal[2] = 0;
    m_fDepth = 0;
}

// FUNCTION: SH3COLLISIONS 0x10005080
CMoveConstraint::CMoveConstraint(const CMoveConstraint &other)
{
    m_vNormal[0] = other.m_vNormal[0];
    m_vNormal[1] = other.m_vNormal[1];
    m_vNormal[2] = other.m_vNormal[2];
    m_fDepth = other.m_fDepth;
}

// FUNCTION: SH3COLLISIONS 0x100050b0
// Removes from a movement the part against the constraint plane and grows the constraint.
void CMoveConstraint::Constrain(float (&from)[3], float (&to)[3])
{
    if (m_fDepth == 0.0f) {
        m_fDepth = Normalize(m_vNormal, from);
        to[0] = from[0];
        to[1] = from[1];
        to[2] = from[2];
        return;
    }
    float d = m_vNormal[0] * from[0] + (m_vNormal[1] * from[1] + m_vNormal[2] * from[2]);
    float t[3];
    if (d >= 0.0f) {
        if (d > m_fDepth)
            m_fDepth = d;
        ScaleVector(t, m_vNormal, d);
        to[0] = from[0] - t[0];
        to[1] = from[1] - t[1];
        to[2] = from[2] - t[2];
    } else {
        // this branch of 1.4b stores t[1] and t[2] as floats before the subtractions (t[0] stays in a register);
        // `volatile` keeps that rounding under x87 (VC7.1 build), under SSE2 a float is rounded anyway
        // (TEST_DECISIONS.md item 16, FNSIM-2)
        ScaleVector(t, m_vNormal, d);
        volatile float t1 = t[1], t2 = t[2];
        to[0] = from[0] - t[0];
        to[1] = from[1] - t1; to[2] = from[2] - t2;
    }
    ScaleVector(m_vNormal, m_vNormal, m_fDepth);
    m_vNormal[0] += to[0];
    m_vNormal[1] += to[1];
    m_vNormal[2] += to[2];
    m_fDepth = Normalize(m_vNormal, m_vNormal);
}

// FUNCTION: SH3COLLISIONS 0x10005210
void CMoveConstraint::Reset()
{
    m_vNormal[0] = m_vNormal[1] = m_vNormal[2] = 0;
    m_fDepth = 0;
}

// FUNCTION: SH3COLLISIONS 0x100051f0
void CMoveConstraint::Clear(float *out)
{
    float d = m_fDepth;
    out[0] = d * m_vNormal[0];
    out[1] = d * m_vNormal[1];
    out[2] = d * m_vNormal[2];
}

// (0x10012eb0: folded with SinkingEffects' Message)
intptr_t ColisionableObjectClass::Message(int msg, uintptr_t p1, uintptr_t p2)
{
    // folded with SinkingEffects' (MSG_GET_SWITCH returns the IRuntimeSwitch)
    if (msg == 0x2711)
        return (intptr_t)(IRuntimeSwitch *)this;
    return 0;
}

// In-class, compiler-generated and STL members:
// FUNCTION: SH3COLLISIONS 0x10001c60
// ??_GCMsgFinder
// FUNCTION: SH3COLLISIONS 0x10002720
// ColisionableObjectClass::GetClassID
// FUNCTION: SH3COLLISIONS 0x10002460
// ??_GIHitListeners
// FUNCTION: SH3COLLISIONS 0x100046a0
// ??_GCHitListeners
// FUNCTION: SH3COLLISIONS 0x10002480
// ??_GIObjList
// FUNCTION: SH3COLLISIONS 0x100024a0
// ??_GCObjList
// FUNCTION: SH3COLLISIONS 0x10001890
// ColisionableObject::BeforeRender
// FUNCTION: SH3COLLISIONS 0x100018a0
// ColisionableObject::ConfigObject
// FUNCTION: SH3COLLISIONS 0x100018c0
// ColisionableObject::InstantSave
// FUNCTION: SH3COLLISIONS 0x100021c0
// ??_G TColMessage<0x47>
// FUNCTION: SH3COLLISIONS 0x10003290
// CColObjNet::~CColObjNet
// FUNCTION: SH3COLLISIONS 0x10003300
// ??_GCColObjNet
// FUNCTION: SH3COLLISIONS 0x10003a20
// ??_GColisionableObject
// FUNCTION: SH3COLLISIONS 0x10003850
// vector<IExplosive *>::_Buy
// FUNCTION: SH3COLLISIONS 0x100038a0
// vector<IExplosive *>::_Tidy
// FUNCTION: SH3COLLISIONS 0x100038d0
// _Uninit_copy (const_iterator)
// FUNCTION: SH3COLLISIONS 0x10004470
// vector<IExplosive *>::_Ucopy (const_iterator)
// FUNCTION: SH3COLLISIONS 0x10004490
// vector<IExplosive *> copy constructor
// FUNCTION: SH3COLLISIONS 0x10004530
// vector<IExplosive *>::reserve
// FUNCTION: SH3COLLISIONS 0x10004660
// vector<IExplosive *>::erase
// FUNCTION: SH3COLLISIONS 0x10004710
// vector<IExplosive *>::push_back
// FUNCTION: SH3COLLISIONS 0x10004760
// vector<IExplosive *>::insert
// FUNCTION: SH3COLLISIONS 0x100047b0
// vector<IExplosive *>::_Insert_n
// FUNCTION: SH3COLLISIONS 0x10004a90
// _Uninit_copy (IExplosive **)
// FUNCTION: SH3COLLISIONS 0x10002210
// std::logic_error/length_error dtor (ICF)
// FUNCTION: SH3COLLISIONS 0x10002240
// ??_G std::logic_error
// FUNCTION: SH3COLLISIONS 0x10002280
// ??_G std::length_error
// FUNCTION: SH3COLLISIONS 0x100022b0
// std::logic_error copy constructor
// FUNCTION: SH3COLLISIONS 0x10003320
// std::length_error copy constructor
// FUNCTION: SH3COLLISIONS 0x10003350
// allocator<IExplosive *>::construct
// FUNCTION: SH3COLLISIONS 0x100039a0
// CObjectDestroyedMessage(bool)
// FUNCTION: SH3COLLISIONS 0x100035c0
// ??_E ColisionableObject (adjustor)
// FUNCTION: SH3COLLISIONS 0x100035d0
// ??_E ColisionableObject (adjustor)
// FUNCTION: SH3COLLISIONS 0x100035e0
// ??_E ColisionableObject (adjustor)
// FUNCTION: SH3COLLISIONS 0x100035f0
// ??_E ColisionableObject (adjustor)
// FUNCTION: SH3COLLISIONS 0x100023a0
// ??_G TColMessage<0x4D>
// FUNCTION: SH3COLLISIONS 0x100023f0
// ??_G TColMessage<0x4E>
// FUNCTION: SH3COLLISIONS 0x100033c0
// a ??_G of the TU (ICF)
