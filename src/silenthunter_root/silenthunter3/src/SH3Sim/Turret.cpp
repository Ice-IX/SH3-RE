// Turret.cpp - obj_Turret, the rotating gun mount (our file name; the runtime class name
// "obj_Turret" is attested).  TU 14 of the map in re/archive/docs/sh3sim.md: 0x10013b10-0x100156ff.  The
// class is declared in Turret.h (the gun weapons derive from it).  Member names are ours.
//
// Image: SH3Sim.act.  In game terms: the traversing and elevating mount of a gun, AA gun or
// searchlight.  The weapon (or AI) asks for a bearing/elevation with TurnYaw/TurnPitch; Update
// turns the "Train" object (yaw, about the vertical axis) and the "Barrel" object (pitch) towards
// it at the "Traverse/speed" and "Elevation/speed" rates, inside the traverse and elevation limits
// and never through a dead arc; CanBear answers whether a direction is inside the "Fire" sectors (the
// arcs where the gun may shoot, e.g. not into its own superstructure).  The mount stops working
// when the bound value *m_pBoundDamage reaches 0.6 (by its use, presumably the damage level of the part).
// Angles: the properties are in degrees; Init converts them to radians, yaw in [0, 2pi), pitch in
// [-pi/2, pi/2].
#include "Turret.h"
#include "SimParts.h"
#include <math.h>
#include "../Kernel/ArgLog.h"
static obj_TurretClass s_TurretClass;

// FUNCTION: SH3SIM 0x10013b10
sRuntimeInstance *obj_Turret::Clone()
{
    return new obj_Turret(*this);
}

// FUNCTION: SH3SIM 0x10013b40
unsigned int obj_Turret::GetClassID()
{
    return TURRET_CLASSID;
}

// FUNCTION: SH3SIM 0x10013b50
sRuntimeInstance *obj_TurretClass::CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
{
    return new obj_Turret(list, (sObject *)id0);
}

// FUNCTION: SH3SIM 0x10013b80
obj_TurretClass::obj_TurretClass()
{
    ExportClass("obj_Turret", "obj_Turret Controller.", (RuntimeCategory)1002,
        new CGroupProp("Debug", "Debug display settings.", 0,
            new CCopyProp("show_restr", "bool", "Display the turret's restrictions.", (void *)offsetof(obj_Turret, m_bShowRestr), 1,
            new CCopyProp("restr_dist", "float", "Restrictions cone size [m].", (void *)offsetof(obj_Turret, m_fRestrDist), 4,0)),
        new CAllocStrProp("Train", "Visual train object.", (char **)offsetof(obj_Turret, m_pTrain),
        new CAllocStrProp("Barrel", "Visual barrel object.", (char **)offsetof(obj_Turret, m_pBarrel),
        new CGroupProp("Traverse", "Traverse restrictions.", 0,
            new CCopyProp("min", "float", "[deg].", (void *)offsetof(obj_Turret, m_nTravMin), 4,
            new CCopyProp("max", "float", "[deg].", (void *)offsetof(obj_Turret, m_fTravMax), 4,
            new CCopyProp("speed", "float", "[deg/s].", (void *)offsetof(obj_Turret, m_Yaw.m_fSpeed), 4,
            new CAllocStrProp("anm_train", "", (char **)offsetof(obj_Turret, m_pObj104),
            new CAllocStrProp("anm_human", "", (char **)offsetof(obj_Turret, m_pObj104[1]),0))))),
        new CGroupProp("Elevation", "Elevation restrictions.", 0,
            new CCopyProp("min", "float", "[deg].", (void *)offsetof(obj_Turret, m_fElevMin), 4,
            new CCopyProp("max", "float", "[deg].", (void *)offsetof(obj_Turret, m_fElevMax), 4,
            new CCopyProp("speed", "float", "[deg/s].", (void *)offsetof(obj_Turret, m_Pitch.m_fSpeed), 4,
            new CAllocStrProp("anm_barel", "", (char **)offsetof(obj_Turret, m_pObj10C),
            new CAllocStrProp("anm_human", "", (char **)offsetof(obj_Turret, m_pObj10C[1]),0))))),
        new CListProp("Fire", "Fire restrictions.", (void *)offsetof(obj_Turret, m_pRecs), (void *)offsetof(obj_Turret, m_nRecs), sizeof(STurretRec),
            new CGroupProp("", "", 0,
                new CCopyProp("trav_min", "float?=0", "[deg].", (void *)offsetof(STurretRec, m_fTravMin), 4,
                new CCopyProp("trav_max", "float?=360", "[deg].", (void *)offsetof(STurretRec, m_fTravMax), 4,
                new CCopyProp("elev_min", "float?=-90", "[deg].", (void *)offsetof(STurretRec, m_fElevMin), 4,
                new CCopyProp("elev_max", "float?=90", "[deg].", (void *)offsetof(STurretRec, m_fElevMax), 4,0)))),0),0)))))));
}
ENG_ASSERT_OFFSET(obj_Turret, m_Yaw.m_fSpeed, 0xe4);
ENG_ASSERT_OFFSET(obj_Turret, m_Pitch.m_fSpeed, 0x100);
ENG_ASSERT_OFFSET(obj_Turret, m_bShowRestr, 0xac);
ENG_ASSERT_OFFSET(obj_Turret, m_fRestrDist, 0xb0);
ENG_ASSERT_OFFSET(obj_Turret, m_nTravMin, 0xbc);
ENG_ASSERT_OFFSET(obj_Turret, m_fTravMax, 0xc0);
ENG_ASSERT_OFFSET(obj_Turret, m_pObj104, 0x104);
ENG_ASSERT_OFFSET(obj_Turret, m_fElevMin, 0xc4);
ENG_ASSERT_OFFSET(obj_Turret, m_fElevMax, 0xc8);
ENG_ASSERT_OFFSET(obj_Turret, m_pObj10C, 0x10c);
ENG_ASSERT_OFFSET(obj_Turret, m_pTrain, 0xb4);
ENG_ASSERT_OFFSET(obj_Turret, m_pBarrel, 0xb8);
ENG_ASSERT_OFFSET(obj_Turret, m_pRecs, 0x114);
ENG_ASSERT_OFFSET(obj_Turret, m_nRecs, 0x118);
ENG_ASSERT_SIZE(STurretRec, 0x10);
ENG_ASSERT_OFFSET(STurretRec, m_fTravMin, 0x0);
ENG_ASSERT_OFFSET(STurretRec, m_fTravMax, 0x4);
ENG_ASSERT_OFFSET(STurretRec, m_fElevMin, 0x8);
ENG_ASSERT_OFFSET(STurretRec, m_fElevMax, 0xc);

// FUNCTION: SH3SIM 0x100141a0
obj_Turret::obj_Turret(sRuntimeInstance **list, sObject *owner) : CSimAttached(list, owner)
{
    m_bShowRestr = false;
    m_pTrain = 0;
    m_pBarrel = 0;
    m_nTravMin = 0;
    m_Yaw.m_fStart = m_Yaw.m_fZero = 0;
    m_Yaw.m_fRest = 0;
    m_Yaw.m_fOrdered = 0;
    m_Yaw.m_fTarget = 0;
    m_Yaw.m_fAngle = 0;
    m_fRestrDist = 200.0f;
    m_fTravMax = 360.0f;
    m_Yaw.m_fSpeed = 20.0f;
    memset(m_pObj104, 0, sizeof(m_pObj104));
    m_Pitch.m_fStart = m_Pitch.m_fZero = 0;
    m_Pitch.m_fRest = 0;
    m_Pitch.m_fOrdered = 0;
    m_Pitch.m_fTarget = 0;
    m_Pitch.m_fAngle = 0;
    m_fElevMin = -90.0f;
    m_fElevMax = 90.0f;
    m_Pitch.m_fSpeed = 10.0f;
    memset(m_pObj10C, 0, sizeof(m_pObj10C));
    m_pRecs = 0;
    m_nRecs = 0;
}

// FUNCTION: SH3SIM 0x100142a0 ??_Gobj_Turret@@UAEPAXI@Z

// FUNCTION: SH3SIM 0x100142c0
obj_Turret::obj_Turret(obj_Turret &other) : CSimAttached(other)
{
    m_bShowRestr = other.m_bShowRestr;
    m_fRestrDist = other.m_fRestrDist;
    m_pTrain = other.m_pTrain;
    m_pBarrel = other.m_pBarrel;
    m_nTravMin = other.m_nTravMin;
    m_fTravMax = other.m_fTravMax;
    m_Yaw = other.m_Yaw;
    m_pObj104[0] = other.m_pObj104[0];
    m_pObj104[1] = other.m_pObj104[1];
    m_fElevMin = other.m_fElevMin;
    m_fElevMax = other.m_fElevMax;
    m_Pitch = other.m_Pitch;
    m_pObj10C[0] = other.m_pObj10C[0];
    m_pObj10C[1] = other.m_pObj10C[1];
    m_nRecs = other.m_nRecs;
    unsigned int size = m_nRecs << 4;
    if (other.m_pRecs && size) {
        m_pRecs = (STurretRec *)EngAlloc(size, 0, 0);
        memcpy(m_pRecs, other.m_pRecs, size);
    } else
        m_pRecs = 0;
}

// FUNCTION: SH3SIM 0x100143f0
obj_Turret::~obj_Turret()
{
    if (m_pRoot == this) {
        if (m_pTrain)
            EngFree(m_pTrain);
        if (m_pBarrel)
            EngFree(m_pBarrel);
        for (int i = 0; i < 2; i++)
            if (m_pObj104[i])
                EngFree(m_pObj104[i]);
        for (int j = 0; j < 2; j++)
            if (m_pObj10C[j])
                EngFree(m_pObj10C[j]);
    }
    if (m_pRecs)
        EngFree(m_pRecs);
}

// FUNCTION: SH3SIM 0x100144a0
sRuntimeClass *obj_Turret::GetRuntimeClass()
{
    return &s_TurretClass;
}

// The turret's visual parts (+0x104/+0x108 yaw, +0x10C/+0x110 pitch) are anim.act's IExtAnim: SetValue sets the
// angle, GetMin / GetMax give the part's own limits (were the CSimTurretPart view).
#include "../anim/ExtAnim.h"

#include "SimInline.h"   // SimFindNamed, SimFindCtlHere, SubFind, SimDupBlock, SimSerFloats, SimAngDist, SimSub3, SimMad3, SimFastSqrt, SimRandExp

// A value clamped into [lo, hi].
inline float SimClampTo(float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

#define TURRET_PART(p) ((IExtAnim *)(p))            // (the name, then the part: m_pObj104 / m_pObj10C)
#define OBJ_M(o) (((sObject *)(o))->local.m)

// Bind the turret: find the visual parts' animation controllers and narrow the limits to theirs,
// find the train and barrel objects, inherit the restrictions of the turrets above, convert the
// limits to radians and set the parts to the start angles.
// FUNCTION: SH3SIM 0x100144b0
int obj_Turret::Init()
{
    if (CSimAttached::Init())
        return 1;
    char *parts[4];
    parts[0] = m_pObj104[0];
    parts[1] = m_pObj104[1];
    parts[2] = m_pObj10C[0];
    parts[3] = m_pObj10C[1];
    char **pp = parts;
    for (int i = 0; i < 2; i++, pp += 2) {
        char **p = pp;
        for (unsigned int j = 0; j < 2; j++, p++) {
            sObject *o = SimFindNamed((sObject *)target, *p);
            *p = (char *)o;
            if (o) {
                *p = (char *)SimFindCtlHere(o, 0xA42D1514);
                if (!*p) {
                    *p = (char *)SimFindCtlHere(o, 0xEF37EFE4);
                    if (!*p)
                        continue;
                }
                sRuntimeInstance *c = (sRuntimeInstance *)*p;
                *p = !c ? 0 : (char *)c->Message(0x8EDF18B4, 0, 0);
                if (!*p)
                    return 2;
            }
        }
    }
    unsigned int k;
    for (k = 0; k < 2; k++) {
        m_pObj104[k] = parts[k];
        if (m_pObj104[k] && (TURRET_PART(m_pObj104[k])->GetMin() != 0 || TURRET_PART(m_pObj104[k])->GetMax() != 360.0f)) {
            *(float *)&m_nTravMin = SimClampTo(TURRET_PART(m_pObj104[k])->GetMin(), *(float *)&m_nTravMin, m_fTravMax);
            m_fTravMax = SimClampTo(TURRET_PART(m_pObj104[k])->GetMax(), *(float *)&m_nTravMin, m_fTravMax);
        }
    }
    for (k = 0; k < 2; k++) {
        m_pObj10C[k] = parts[k + 2];
        if (m_pObj10C[k] && (TURRET_PART(m_pObj10C[k])->GetMin() != -90.0f || TURRET_PART(m_pObj10C[k])->GetMax() != 90.0f)) {
            m_fElevMin = SimClampTo(TURRET_PART(m_pObj10C[k])->GetMin(), m_fElevMin, m_fElevMax);
            m_fElevMax = SimClampTo(TURRET_PART(m_pObj10C[k])->GetMax(), m_fElevMin, m_fElevMax);
        }
    }
    if (m_pTrain && *m_pTrain) {
        m_pTrain = (char *)SimFindNamed((sObject *)target, m_pTrain);
        if (!m_pTrain)
            return 1;
    } else
        m_pTrain = (char *)target;
    sObject *train = (sObject *)m_pTrain;
    m_pBarrel = (char *)SimFindNamed(train, m_pBarrel);
    float v[3];
    float (*tm)[3] = OBJ_M(train);
    v[0] = tm[0][2];
    v[2] = tm[2][2];
    m_Yaw.m_fZero = (float)atan2(v[0], v[2]);
    v[1] = tm[1][2];
    for (sObject *o = train; o; o = o->parent) {
        for (sRuntimeInstance *c = o->subObjects; c; c = (sRuntimeInstance *)c->next) {
            if (c->IsKindOf(TURRET_CLASSID)) {
                obj_Turret *t = (obj_Turret *)c;
                if (t->m_bShowRestr)
                    m_bShowRestr = true;
                if (t->m_fRestrDist > m_fRestrDist)
                    m_fRestrDist = t->m_fRestrDist;
                if (*(float *)&t->m_nTravMin != 0 || *(int *)&t->m_fTravMax != 0x43B40000) {
                    float lo = *(float *)&m_nTravMin;
                    *(float *)&m_nTravMin = SimClampAngle(*(float *)&t->m_nTravMin, lo, m_fTravMax);
                    m_fTravMax = SimClampAngle(t->m_fTravMax, lo, m_fTravMax);
                }
                if (*(int *)&t->m_fElevMin != 0xC2B40000 || *(int *)&t->m_fElevMax != 0x42B40000) {
                    float lo = m_fElevMin;
                    m_fElevMin = SimClampTo(t->m_fElevMin, lo, m_fElevMax);
                    m_fElevMax = SimClampTo(t->m_fElevMax, lo, m_fElevMax);
                }
                if (t->m_nRecs) {
                    if (m_pRecs)
                        EngFree(m_pRecs);
                    m_nRecs = t->m_nRecs;
                    m_pRecs = (STurretRec *)SimDupBlock(t->m_pRecs, m_nRecs << 4);
                }
                break;
            }
        }
        if (o != (sObject *)m_pTrain) {
            if (o == ((sController *)m_Link.m_pTarget)->target) {
                float a = (float)atan2(v[0], v[2]);
                m_Yaw.m_fTarget = a;
                m_Yaw.m_fZero = a - m_Yaw.m_fZero;
                if (a < 0)
                    m_Yaw.m_fTarget = a + 6.2831850f;
                m_Yaw.m_fStart = m_Yaw.m_fAngle = m_Yaw.m_fTarget;
                break;
            }
            float (*m)[3] = OBJ_M(o);
            float x = (v[1] * m[0][1] + v[2] * m[0][2]) + v[0] * m[0][0];
            float y = (v[2] * m[1][2] + v[0] * m[1][0]) + v[1] * m[1][1];
            v[2] = (v[2] * m[2][2] + v[0] * m[2][0]) + v[1] * m[2][1];
            v[0] = x;
            v[1] = y;
        }
    }
    *(float *)&m_nTravMin = SimClampTo(*(float *)&m_nTravMin * 0.017453292f, 0, 6.2831850f);
    m_fTravMax = SimClampTo(m_fTravMax * 0.017453292f, 0, 6.2831850f);
    m_Yaw.m_fSpeed *= 0.017453292f;
    TurnYaw(m_Yaw.m_fTarget);
    sObject *barrel = (sObject *)m_pBarrel;
    if (barrel) {
        v[0] = OBJ_M(barrel)[0][2];
        float z = OBJ_M(barrel)[2][2];
        v[1] = OBJ_M(barrel)[1][2];
        m_Pitch.m_fZero = (float)atan2(v[0], z);
        for (sObject *o = barrel->parent; o; o = o->parent) {
            if (o == (sObject *)m_pTrain) {
                float a = (float)atan2(v[0], z);
                m_Pitch.m_fStart = m_Pitch.m_fAngle = m_Pitch.m_fTarget = a;
                m_Pitch.m_fZero = a - m_Pitch.m_fZero;
                break;
            }
            float (*m)[3] = OBJ_M(o);
            float x = (v[1] * m[0][1] + z * m[0][2]) + v[0] * m[0][0];
            float y = (z * m[1][2] + v[0] * m[1][0]) + v[1] * m[1][1];
            z = (z * m[2][2] + v[0] * m[2][0]) + v[1] * m[2][1];
            v[0] = x;
            v[1] = y;
        }
    }
    m_fElevMin = SimClampTo(m_fElevMin * 0.017453292f, -1.5707963f, 1.5707963f);
    m_fElevMax = SimClampTo(m_fElevMax * 0.017453292f, -1.5707963f, 1.5707963f);
    m_Pitch.m_fSpeed *= 0.017453292f;
    TurnPitch(m_Pitch.m_fTarget);
    for (int r = 0; r < m_nRecs; r++) {
        STurretRec *f = &m_pRecs[r];
        f->m_fTravMin = SimClampTo(f->m_fTravMin * 0.017453292f, 0, 6.2831850f);
        f->m_fTravMax = SimClampTo(f->m_fTravMax * 0.017453292f, 0, 6.2831850f);
        f->m_fElevMin = SimClampTo(f->m_fElevMin * 0.017453292f, -1.5707963f, 1.5707963f);
        f->m_fElevMax = SimClampTo(f->m_fElevMax * 0.017453292f, -1.5707963f, 1.5707963f);
    }
    float ya = m_Yaw.m_fAngle - m_Yaw.m_fZero;
    SimWrap(&ya, 0, 6.2831850f);
    if (m_pObj104[1])
        TURRET_PART(m_pObj104[1])->SetValue(ya * 57.295784f, -1);
    if (m_pObj104[0])
        TURRET_PART(m_pObj104[0])->SetValue(ya * 57.295784f, -1);
    else if (m_pTrain) {
        float (*m)[3] = OBJ_M(m_pTrain);
        float s = (float)sin(ya);
        float c = (float)cos(ya);
        m[2][2] = c;
        m[0][0] = c;
        m[0][2] = s;
        m[2][0] = -s;
    }
    float pa = m_Pitch.m_fAngle - m_Pitch.m_fZero;
    SimWrap(&pa, -3.1415925f, 3.1415925f);
    if (m_pObj10C[1])
        TURRET_PART(m_pObj10C[1])->SetValue(pa * 57.295784f, -1);
    if (m_pObj10C[0])
        TURRET_PART(m_pObj10C[0])->SetValue(pa * 57.295784f, -1);
    else if (m_pBarrel) {
        float c = fastcos(pa);
        float s = fastsin(pa);
        float (*m)[3] = OBJ_M(m_pBarrel);
        m[2][2] = c;
        m[1][1] = c;
        m[1][2] = s;
        m[2][1] = -s;
    }
    ((sObject *)m_pTrain)->local.flag = true;
    m_fRestrDist *= 0.1f;
    return 0;
}


// Can the mount bear on this direction (yaw/pitch in its own frame, radians)?  Not when disabled,
// not outside the traverse/elevation limits, and, if "Fire" sectors exist, only inside one.
// FUNCTION: SH3SIM 0x10015070
bool obj_Turret::CanBear(float yaw, float pitch)
{
    if (*m_pBoundDamage >= 0.6f)
        return false;
    SimWrap(&yaw, 0, 6.2831850f);
    if (SimClampAngle(yaw, *(float *)&m_nTravMin, m_fTravMax) != yaw)
        return false;
    SimWrap(&pitch, -3.1415925f, 3.1415925f);
    float p = pitch < m_fElevMin ? m_fElevMin : (pitch > m_fElevMax ? m_fElevMax : pitch);
    if (p != pitch)
        return false;
    if (!m_nRecs)
        return true;
    for (int i = 0; i < m_nRecs; i++) {
        STurretRec *r = &m_pRecs[i];
        if (SimClampAngle(yaw, r->m_fTravMin, r->m_fTravMax) == yaw) {
            float q = pitch < r->m_fElevMin ? r->m_fElevMin : (pitch > r->m_fElevMax ? r->m_fElevMax : pitch);
            if (q == pitch)
                return true;
        }
    }
    return false;
}

// Is the current aim inside a "Fire" sector (i.e. may the gun shoot now)?
// FUNCTION: SH3SIM 0x100151e0
bool obj_Turret::IsAimInSector()
{
    bool ok = m_nRecs == 0;
    for (int i = 0; !ok && i < m_nRecs; i++) {
        STurretRec *r = &m_pRecs[i];
        if (SimClampAngle(m_Yaw.m_fAngle, r->m_fTravMin, r->m_fTravMax) == m_Yaw.m_fAngle) {
            float p = m_Pitch.m_fAngle;
            float q = p < r->m_fElevMin ? r->m_fElevMin : (p > r->m_fElevMax ? r->m_fElevMax : p);
            if (q == m_Pitch.m_fAngle)
                ok = true;
        }
    }
    return ok;
}

// Turns the mount towards the ordered angles.  Nothing moves when the mount is under water (the
// object's height below -0.2 units, i.e. 2 m, e.g. a submerged U-boat's deck gun), disabled, or on
// target.  Yaw goes the shorter way round unless a traverse limit lies in between (then the long
// way); pitch approaches at its speed.  The new angles are written to the animation parts if the
// model has them, else directly into the train/barrel matrices.
// FUNCTION: SH3SIM 0x100152c0
void obj_Turret::Update(float dt)
{
    if (((sObject *)target)->world.t[1] < -0.2f)
        return;
    if (*m_pBoundDamage >= 0.6f)
        return;
    if (m_Yaw.m_fTarget == m_Yaw.m_fAngle && m_Pitch.m_fTarget == m_Pitch.m_fAngle)
        return;
    float d = m_Yaw.m_fTarget - m_Yaw.m_fAngle;
    if (d != 0) {
        float ad = (float)fabs(d);
        float sg = d < 0 ? -1.0f : 1.0f;
        if (ad > 3.1415925f) {
            sg = -sg;
            ad = 6.2831850f - ad;
        }
        if (*(float *)&m_nTravMin != 0 || *(int *)&m_fTravMax != 0x40C90FDA) {
            float x, y;
            if (sg > 0) {
                x = m_Yaw.m_fTarget;
                y = m_Yaw.m_fAngle;
            } else {
                x = m_Yaw.m_fAngle;
                y = m_Yaw.m_fTarget;
            }
            if (SimClampAngle(*(float *)&m_nTravMin, x, y) != *(float *)&m_nTravMin || SimClampAngle(m_fTravMax, x, y) != m_fTravMax ||
                (x == *(float *)&m_nTravMin && y == m_fTravMax)) {
                sg = -sg;
                ad = 6.2831850f - ad;
            }
        }
        float step = dt * m_Yaw.m_fSpeed;
        if (!(step < ad))
            step = ad;
        m_Yaw.m_fAngle += step * sg;
        SimWrap(&m_Yaw.m_fAngle, 0, 6.2831850f);
        m_Yaw.m_fAngle = SimClampAngle(m_Yaw.m_fAngle, *(float *)&m_nTravMin, m_fTravMax);
    }
    SimApproach(&m_Pitch.m_fAngle, m_Pitch.m_fTarget, m_Pitch.m_fSpeed, dt);
    float ya = m_Yaw.m_fAngle - m_Yaw.m_fZero;
    SimWrap(&ya, 0, 6.2831850f);
    if (m_pObj104[1])
        ((IExtAnim *)m_pObj104[1])->SetValue(ya * 57.295784f, -1);
    if (m_pObj104[0])
        ((IExtAnim *)m_pObj104[0])->SetValue(ya * 57.295784f, -1);
    else if (m_pTrain)
        SimRotate(((sObject *)m_pTrain)->local.m, 0, 2, fastsin(ya), fastcos(ya));
    float pa = m_Pitch.m_fAngle - m_Pitch.m_fZero;
    SimWrap(&pa, -3.1415925f, 3.1415925f);
    if (m_pObj10C[1])
        ((IExtAnim *)m_pObj10C[1])->SetValue(pa * 57.295784f, -1);
    if (m_pObj10C[0])
        ((IExtAnim *)m_pObj10C[0])->SetValue(pa * 57.295784f, -1);
    else if (m_pBarrel)
        SimRotate(((sObject *)m_pBarrel)->local.m, 1, 2, fastsin(pa), fastcos(pa));
    ((sObject *)m_pTrain)->local.flag = true;
}

// Order a traverse angle (relative to the mount's rest direction m_fRest), clamped into the arc.
// FUNCTION: SH3SIM 0x10014fa0
void obj_Turret::TurnYaw(float d)
{
    m_Yaw.m_fOrdered = d + m_Yaw.m_fRest;
    SimWrap(&m_Yaw.m_fOrdered, 0, 6.2831850f);
    m_Yaw.m_fTarget = SimClampAngle(m_Yaw.m_fOrdered, *(float *)&m_nTravMin, m_fTravMax);
}

// Order an elevation angle, clamped to the elevation limits.
// FUNCTION: SH3SIM 0x10014ff0
void obj_Turret::TurnPitch(float d)
{
    m_Pitch.m_fOrdered = d + m_Pitch.m_fRest;
    SimWrap(&m_Pitch.m_fOrdered, -3.1415925f, 3.1415925f);
    m_Pitch.m_fTarget = SimClamp(m_Pitch.m_fOrdered, m_fElevMin, m_fElevMax);
}


// Clamp an angle into the arc [lo, hi] (which may wrap): outside it, the nearer end.   // our name
// FUNCTION: SH3SIM 0x10015640
float SimClampAngle(float a, float lo, float hi)
{ SH3_ARGLOG(SH3ArgRec("SH3Sim!SimClampAngle").F(0, a).F(1, lo).F(2, hi));
    if ((lo <= hi && (a < lo || a > hi)) || (lo > hi && a < lo && a > hi))
        return SimAngDist(lo - a) < SimAngDist(hi - a) ? lo : hi;
    return a;
}
