// Turret.cpp - obj_Turret, the rotating gun mount (our file name; the runtime class name
// "obj_Turret" is attested).  TU 14 of the map in re/docs/sh3sim.md: 0x10013b10-0x100156ff.  The
// class is declared in Turret.h (the gun weapons derive from it).  Member names are ours.
//
// Image: SH3Sim.act.  In game terms: the traversing and elevating mount of a gun, AA gun or
// searchlight.  The weapon (or AI) asks for a bearing/elevation with TurnYaw/TurnPitch; Update
// turns the "Train" object (yaw, about the vertical axis) and the "Barrel" object (pitch) towards
// it at the "Traverse/speed" and "Elevation/speed" rates, inside the traverse and elevation limits
// and never through a dead arc; vf26 answers whether a direction is inside the "Fire" sectors (the
// arcs where the gun may shoot, e.g. not into its own superstructure).  The mount stops working
// when the bound value *m_pA4 reaches 0.6 (by its use, presumably the damage level of the part).
// Angles: the properties are in degrees; Init converts them to radians, yaw in [0, 2pi), pitch in
// [-pi/2, pi/2].
#include "Turret.h"
#include "SimParts.h"
#include <math.h>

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
            new CCopyProp("show_restr", "bool", "Display the turret's restrictions.", (void *)0xAC, 1,
            new CCopyProp("restr_dist", "float", "Restrictions cone size [m].", (void *)0xB0, 4,0)),
        new CAllocStrProp("Train", "Visual train object.", (char **)offsetof(obj_Turret, m_pB4),
        new CAllocStrProp("Barrel", "Visual barrel object.", (char **)offsetof(obj_Turret, m_pB8),
        new CGroupProp("Traverse", "Traverse restrictions.", 0,
            new CCopyProp("min", "float", "[deg].", (void *)0xBC, 4,
            new CCopyProp("max", "float", "[deg].", (void *)0xC0, 4,
            new CCopyProp("speed", "float", "[deg/s].", (void *)0xE4, 4,
            new CAllocStrProp("anm_train", "", (char **)0x104,
            new CAllocStrProp("anm_human", "", (char **)0x108,0))))),
        new CGroupProp("Elevation", "Elevation restrictions.", 0,
            new CCopyProp("min", "float", "[deg].", (void *)0xC4, 4,
            new CCopyProp("max", "float", "[deg].", (void *)0xC8, 4,
            new CCopyProp("speed", "float", "[deg/s].", (void *)0x100, 4,
            new CAllocStrProp("anm_barel", "", (char **)0x10C,
            new CAllocStrProp("anm_human", "", (char **)0x110,0))))),
        new CListProp("Fire", "Fire restrictions.", (void *)offsetof(obj_Turret, m_pRecs), (void *)offsetof(obj_Turret, m_nRecs), 16,
            new CGroupProp("", "", 0,
                new CCopyProp("trav_min", "float?=0", "[deg].", 0, 4,
                new CCopyProp("trav_max", "float?=360", "[deg].", (void *)0x4, 4,
                new CCopyProp("elev_min", "float?=-90", "[deg].", (void *)0x8, 4,
                new CCopyProp("elev_max", "float?=90", "[deg].", (void *)0xC, 4,0)))),0),0)))))));
}
ENG_ASSERT_OFFSET(obj_Turret, m_pB4, 0xb4);
ENG_ASSERT_OFFSET(obj_Turret, m_pB8, 0xb8);
ENG_ASSERT_OFFSET(obj_Turret, m_pRecs, 0x114);
ENG_ASSERT_OFFSET(obj_Turret, m_nRecs, 0x118);

// FUNCTION: SH3SIM 0x100141a0
obj_Turret::obj_Turret(sRuntimeInstance **list, sObject *owner) : CSimAttached(list, owner)
{
    m_bAC = false;
    m_pB4 = 0;
    m_pB8 = 0;
    m_nBC = 0;
    m_Yaw.m_f0 = m_Yaw.m_f4 = 0;
    m_Yaw.m_f8 = 0;
    m_Yaw.m_fC = 0;
    m_Yaw.m_f10 = 0;
    m_Yaw.m_f14 = 0;
    m_fB0 = 200.0f;
    m_fC0 = 360.0f;
    m_Yaw.m_fSpeed = 20.0f;
    memset(m_pObj104, 0, sizeof(m_pObj104));
    m_Pitch.m_f0 = m_Pitch.m_f4 = 0;
    m_Pitch.m_f8 = 0;
    m_Pitch.m_fC = 0;
    m_Pitch.m_f10 = 0;
    m_Pitch.m_f14 = 0;
    m_fC4 = -90.0f;
    m_fC8 = 90.0f;
    m_Pitch.m_fSpeed = 10.0f;
    memset(m_pObj10C, 0, sizeof(m_pObj10C));
    m_pRecs = 0;
    m_nRecs = 0;
}

// FUNCTION: SH3SIM 0x100142a0 ??_Gobj_Turret@@UAEPAXI@Z

// FUNCTION: SH3SIM 0x100142c0
obj_Turret::obj_Turret(obj_Turret &other) : CSimAttached(other)
{
    m_bAC = other.m_bAC;
    m_fB0 = other.m_fB0;
    m_pB4 = other.m_pB4;
    m_pB8 = other.m_pB8;
    m_nBC = other.m_nBC;
    m_fC0 = other.m_fC0;
    m_Yaw = other.m_Yaw;
    m_pObj104[0] = other.m_pObj104[0];
    m_pObj104[1] = other.m_pObj104[1];
    m_fC4 = other.m_fC4;
    m_fC8 = other.m_fC8;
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
        if (m_pB4)
            EngFree(m_pB4);
        if (m_pB8)
            EngFree(m_pB8);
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

// The turret's visual parts (+0x104/+0x108 yaw, +0x10C/+0x110 pitch): slot 0 sets the angle,
// slots 4/5 give the part's own limits.   // our view
class CSimTurretPart
{
public:
    virtual void SetAngle(float a, int axis);
    virtual void vf1();
    virtual void vf2();
    virtual void vf3();
    virtual float GetMin();
    virtual float GetMax();
};

// SimFindByName behind the original's inline null tests (our name).
__forceinline sObject *SimFindNamed(sObject *obj, char *name)
{
    if (obj && name && *name)
        return SimFindByName(obj, name);
    return 0;
}

// SimFindCtl without the recursion, inlined here (Sim.cpp keeps its out-of-line copy).   // FITTED
__forceinline sRuntimeInstance *SimFindCtlHere(sObject *obj, unsigned int id)
{
    if (obj) {
        sRuntimeInstance *c;
        for (c = (sRuntimeInstance *)obj->_unk_0xa0; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
        for (c = obj->controllers; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
    }
    return 0;
}

// A copy of a block in engine memory (0 for none).   // FITTED (as KGun.cpp's)
inline void *SimDupBlock(const void *src, unsigned int size)
{
    if (src && size) {
        void *p = EngAlloc(size, 0, 0);
        memcpy(p, src, size);
        return p;
    }
    return 0;
}

// A value clamped into [lo, hi].   // FITTED
__forceinline float SimClampTo(float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

#define TURRET_PART(p) ((CSimTurretPart *)(p))      // our view
#define OBJ_M(o) (((sObject *)(o))->local.m)        // our view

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
                sRuntimeInstance *c = (sRuntimeInstance *)*p;   // a copy: cl keeps the null test (recipe 38)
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
            *(float *)&m_nBC = SimClampTo(TURRET_PART(m_pObj104[k])->GetMin(), *(float *)&m_nBC, m_fC0);
            m_fC0 = SimClampTo(TURRET_PART(m_pObj104[k])->GetMax(), *(float *)&m_nBC, m_fC0);
        }
    }
    for (k = 0; k < 2; k++) {
        m_pObj10C[k] = parts[k + 2];
        if (m_pObj10C[k] && (TURRET_PART(m_pObj10C[k])->GetMin() != -90.0f || TURRET_PART(m_pObj10C[k])->GetMax() != 90.0f)) {
            m_fC4 = SimClampTo(TURRET_PART(m_pObj10C[k])->GetMin(), m_fC4, m_fC8);
            m_fC8 = SimClampTo(TURRET_PART(m_pObj10C[k])->GetMax(), m_fC4, m_fC8);
        }
    }
    if (m_pB4 && *m_pB4) {
        m_pB4 = (char *)SimFindNamed((sObject *)target, m_pB4);
        if (!m_pB4)
            return 1;
    } else
        m_pB4 = (char *)target;
    sObject *train = (sObject *)m_pB4;
    m_pB8 = (char *)SimFindNamed(train, m_pB8);
    float v[3];
    float (*tm)[3] = OBJ_M(train);                  // FITTED local (the train matrix through a pointer)
    v[0] = tm[0][2];
    v[2] = tm[2][2];
    m_Yaw.m_f4 = (float)atan2(v[0], v[2]);
    v[1] = tm[1][2];
    for (sObject *o = train; o; o = o->parent) {
        for (sRuntimeInstance *c = o->subObjects; c; c = (sRuntimeInstance *)c->next) {
            if (c->IsKindOf(TURRET_CLASSID)) {
                obj_Turret *t = (obj_Turret *)c;
                if (t->m_bAC)
                    m_bAC = true;
                if (t->m_fB0 > m_fB0)
                    m_fB0 = t->m_fB0;
                if (*(float *)&t->m_nBC != 0 || *(int *)&t->m_fC0 != 0x43B40000) {
                    float lo = *(float *)&m_nBC;
                    *(float *)&m_nBC = SimClampAngle(*(float *)&t->m_nBC, lo, m_fC0);
                    m_fC0 = SimClampAngle(t->m_fC0, lo, m_fC0);
                }
                if (*(int *)&t->m_fC4 != 0xC2B40000 || *(int *)&t->m_fC8 != 0x42B40000) {
                    float lo = m_fC4;
                    m_fC4 = SimClampTo(t->m_fC4, lo, m_fC8);
                    m_fC8 = SimClampTo(t->m_fC8, lo, m_fC8);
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
        if (o != (sObject *)m_pB4) {
            if (o == ((sController *)m_Link.m_pTarget)->target) {
                float a = (float)atan2(v[0], v[2]);
                m_Yaw.m_f10 = a;
                m_Yaw.m_f4 = a - m_Yaw.m_f4;
                if (a < 0)
                    m_Yaw.m_f10 = a + 6.2831850f;
                m_Yaw.m_f0 = m_Yaw.m_f14 = m_Yaw.m_f10;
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
    *(float *)&m_nBC = SimClampTo(*(float *)&m_nBC * 0.017453292f, 0, 6.2831850f);
    m_fC0 = SimClampTo(m_fC0 * 0.017453292f, 0, 6.2831850f);
    m_Yaw.m_fSpeed *= 0.017453292f;
    TurnYaw(m_Yaw.m_f10);
    sObject *barrel = (sObject *)m_pB8;
    if (barrel) {
        v[0] = OBJ_M(barrel)[0][2];
        float z = OBJ_M(barrel)[2][2];
        v[1] = OBJ_M(barrel)[1][2];
        m_Pitch.m_f4 = (float)atan2(v[0], z);
        for (sObject *o = barrel->parent; o; o = o->parent) {
            if (o == (sObject *)m_pB4) {
                float a = (float)atan2(v[0], z);
                m_Pitch.m_f0 = m_Pitch.m_f14 = m_Pitch.m_f10 = a;
                m_Pitch.m_f4 = a - m_Pitch.m_f4;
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
    m_fC4 = SimClampTo(m_fC4 * 0.017453292f, -1.5707963f, 1.5707963f);
    m_fC8 = SimClampTo(m_fC8 * 0.017453292f, -1.5707963f, 1.5707963f);
    m_Pitch.m_fSpeed *= 0.017453292f;
    TurnPitch(m_Pitch.m_f10);
    for (int r = 0; r < m_nRecs; r++) {
        float *f = (float *)&m_pRecs[r];
        f[0] = SimClampTo(f[0] * 0.017453292f, 0, 6.2831850f);
        f[1] = SimClampTo(f[1] * 0.017453292f, 0, 6.2831850f);
        f[2] = SimClampTo(f[2] * 0.017453292f, -1.5707963f, 1.5707963f);
        f[3] = SimClampTo(f[3] * 0.017453292f, -1.5707963f, 1.5707963f);
    }
    float ya = m_Yaw.m_f14 - m_Yaw.m_f4;
    SimWrap(&ya, 0, 6.2831850f);
    if (m_pObj104[1])
        TURRET_PART(m_pObj104[1])->SetAngle(ya * 57.295784f, -1);
    if (m_pObj104[0])
        TURRET_PART(m_pObj104[0])->SetAngle(ya * 57.295784f, -1);
    else if (m_pB4) {
        float (*m)[3] = OBJ_M(m_pB4);
        float s = (float)sin(ya);
        float c = (float)cos(ya);
        m[2][2] = c;
        m[0][0] = c;
        m[0][2] = s;
        m[2][0] = -s;
    }
    float pa = m_Pitch.m_f14 - m_Pitch.m_f4;
    SimWrap(&pa, -3.1415925f, 3.1415925f);
    if (m_pObj10C[1])
        TURRET_PART(m_pObj10C[1])->SetAngle(pa * 57.295784f, -1);
    if (m_pObj10C[0])
        TURRET_PART(m_pObj10C[0])->SetAngle(pa * 57.295784f, -1);
    else if (m_pB8) {
        float c = fastcos(pa);
        float s = fastsin(pa);
        float (*m)[3] = OBJ_M(m_pB8);
        m[2][2] = c;
        m[1][1] = c;
        m[1][2] = s;
        m[2][1] = -s;
    }
    *((char *)m_pB4 + 0x68) = 1;
    m_fB0 *= 0.1f;
    return 0;
}

#define TREC_F(r, k) (((float *)(r))[k])     // a sector: yaw lo/hi, pitch lo/hi (FITTED)

// Can the mount bear on this direction (yaw/pitch in its own frame, radians)?  Not when disabled,
// not outside the traverse/elevation limits, and, if "Fire" sectors exist, only inside one.
// FUNCTION: SH3SIM 0x10015070
bool obj_Turret::vf26(float yaw, float pitch)
{
    if (*m_pA4 >= 0.6f)
        return false;
    SimWrap(&yaw, 0, 6.2831850f);
    if (SimClampAngle(yaw, *(float *)&m_nBC, m_fC0) != yaw)
        return false;
    SimWrap(&pitch, -3.1415925f, 3.1415925f);
    float p = pitch < m_fC4 ? m_fC4 : (pitch > m_fC8 ? m_fC8 : pitch);
    if (p != pitch)
        return false;
    if (!m_nRecs)
        return true;
    for (int i = 0; i < m_nRecs; i++) {
        STurretRec *r = &m_pRecs[i];
        if (SimClampAngle(yaw, TREC_F(r, 0), TREC_F(r, 1)) == yaw) {
            float q = pitch < TREC_F(r, 2) ? TREC_F(r, 2) : (pitch > TREC_F(r, 3) ? TREC_F(r, 3) : pitch);
            if (q == pitch)
                return true;
        }
    }
    return false;
}

// Is the current aim inside a "Fire" sector (i.e. may the gun shoot now)?
// FUNCTION: SH3SIM 0x100151e0
bool obj_Turret::vf27()
{
    bool ok = m_nRecs == 0;
    for (int i = 0; !ok && i < m_nRecs; i++) {
        STurretRec *r = &m_pRecs[i];
        if (SimClampAngle(m_Yaw.m_f14, TREC_F(r, 0), TREC_F(r, 1)) == m_Yaw.m_f14) {
            float p = m_Pitch.m_f14;
            float q = p < TREC_F(r, 2) ? TREC_F(r, 2) : (p > TREC_F(r, 3) ? TREC_F(r, 3) : p);
            if (q == m_Pitch.m_f14)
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
    if (((float *)((char *)target + 0x90))[1] < -0.2f)
        return;
    if (*m_pA4 >= 0.6f)
        return;
    if (m_Yaw.m_f10 == m_Yaw.m_f14 && m_Pitch.m_f10 == m_Pitch.m_f14)
        return;
    float d = m_Yaw.m_f10 - m_Yaw.m_f14;
    if (d != 0) {
        float ad = fabs(d);
        float sg = d < 0 ? -1.0f : 1.0f;
        if (ad > 3.1415925f) {
            sg = -sg;
            ad = 6.2831850f - ad;
        }
        if (*(float *)&m_nBC != 0 || *(int *)&m_fC0 != 0x40C90FDA) {
            float x, y;
            if (sg > 0) {
                x = m_Yaw.m_f10;
                y = m_Yaw.m_f14;
            } else {
                x = m_Yaw.m_f14;
                y = m_Yaw.m_f10;
            }
            if (SimClampAngle(*(float *)&m_nBC, x, y) != *(float *)&m_nBC || SimClampAngle(m_fC0, x, y) != m_fC0 ||
                (x == *(float *)&m_nBC && y == m_fC0)) {
                sg = -sg;
                ad = 6.2831850f - ad;
            }
        }
        float step = dt * m_Yaw.m_fSpeed;
        if (!(step < ad))
            step = ad;
        m_Yaw.m_f14 += step * sg;
        SimWrap(&m_Yaw.m_f14, 0, 6.2831850f);
        m_Yaw.m_f14 = SimClampAngle(m_Yaw.m_f14, *(float *)&m_nBC, m_fC0);
    }
    SimApproach(&m_Pitch.m_f14, m_Pitch.m_f10, m_Pitch.m_fSpeed, dt);
    float ya = m_Yaw.m_f14 - m_Yaw.m_f4;
    SimWrap(&ya, 0, 6.2831850f);
    if (m_pObj104[1])
        ((CSimTurretPart *)m_pObj104[1])->SetAngle(ya * 57.295784f, -1);
    if (m_pObj104[0])
        ((CSimTurretPart *)m_pObj104[0])->SetAngle(ya * 57.295784f, -1);
    else if (m_pB4)
        SimRotate(((sObject *)m_pB4)->local.m, 0, 2, fastsin(ya), fastcos(ya));
    float pa = m_Pitch.m_f14 - m_Pitch.m_f4;
    SimWrap(&pa, -3.1415925f, 3.1415925f);
    if (m_pObj10C[1])
        ((CSimTurretPart *)m_pObj10C[1])->SetAngle(pa * 57.295784f, -1);
    if (m_pObj10C[0])
        ((CSimTurretPart *)m_pObj10C[0])->SetAngle(pa * 57.295784f, -1);
    else if (m_pB8)
        SimRotate(((sObject *)m_pB8)->local.m, 1, 2, fastsin(pa), fastcos(pa));
    *((char *)m_pB4 + 0x68) = 1;
}

// Order a traverse angle (relative to the mount's rest direction m_f8), clamped into the arc.
// FUNCTION: SH3SIM 0x10014fa0
void obj_Turret::TurnYaw(float d)
{
    m_Yaw.m_fC = d + m_Yaw.m_f8;
    SimWrap(&m_Yaw.m_fC, 0, 6.2831850f);
    m_Yaw.m_f10 = SimClampAngle(m_Yaw.m_fC, *(float *)&m_nBC, m_fC0);
}

// Order an elevation angle, clamped to the elevation limits.
// FUNCTION: SH3SIM 0x10014ff0
void obj_Turret::TurnPitch(float d)
{
    m_Pitch.m_fC = d + m_Pitch.m_f8;
    SimWrap(&m_Pitch.m_fC, -3.1415925f, 3.1415925f);
    m_Pitch.m_f10 = SimClamp(m_Pitch.m_fC, m_fC4, m_fC8);
}

// The angular distance of two angles in [0, pi].   // FITTED
inline float SimAngDist(float d)
{
    if (d < 0)
        d = -d;
    if (d <= 3.1415925f)
        return d;
    return 6.2831850f - d;
}

// Clamp an angle into the arc [lo, hi] (which may wrap): outside it, the nearer end.   // our name
// FUNCTION: SH3SIM 0x10015640
float SimClampAngle(float a, float lo, float hi)
{
    if ((lo <= hi && (a < lo || a > hi)) || (lo > hi && a < lo && a > hi))
        return SimAngDist(lo - a) < SimAngDist(hi - a) ? lo : hi;
    return a;
}
