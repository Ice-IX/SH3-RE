// WatchMan.cpp - "WatchMan" and "WatchOfficer" (SH3Controllers.act, __FILE__ .\WatchMan.cpp;
// EngAlloc lines 27-31 and 236-237 must stay).
// SetSector, StartRotate, RotateToTarget, Action and the turn helper 0x10012880 follow the original
// (2026-11-04).
#include "WatchMan.h"
#include "../Stability/Stability.h"

STAB_SWITCH(FixLookoutDeadAhead, 1)
STAB_SWITCH(FixLookoutSweepSpeed, 1)
// FUNCTION: SH3CONTROLLERS 0x10012180
WatchManClass::WatchManClass()
{
    ExportClass("WatchMan", "WatchMan on the deck.", (RuntimeCategory)1000,
// "WatchMan": turns a lookout figure (its head/binoculars object) about the vertical axis.
// Properties (degrees; converted to radians on the first Action):
//   LeftLimit, RightLimit  the watch sector, as bearings relative to the rest orientation
//   IniAngle               starting bearing inside the sector
//   RotSpeed               sweep speed, degrees per second (0.1 in the constructor)
//   Active                 sweeping at start
// While active the figure sweeps back and forth between the limits; RotateToTarget turns it
// towards the local variable "ContactBearing" of the object (degrees, set by the game's
// sensor code) at 50 times the sweep speed; RotateToRest turns it back.  The crew state
// machines drive it through the actions of SM_WatchMan.cpp (the IWatchMan interface,
// Message 0xDAF54344).  The orientation is computed relative to the first ancestor of kind 9
// (the unit), so the figure turns with the boat.
// "WatchOfficer" (below) only stores two object links (SocleUZO, SpeakingTrumpet) and answers
// the watch interface with no-ops.
//
// (The comment lines here pad the EngAlloc calls to their original lines 27-31.)
        new(__FILE__, __LINE__) CCopyProp("LeftLimit", "float", "Left", (void *)offsetof(WatchMan, m_fLeft), 4,
        new(__FILE__, __LINE__) CCopyProp("RightLimit", "float", "Right", (void *)offsetof(WatchMan, m_fRight), 4,
        new(__FILE__, __LINE__) CCopyProp("IniAngle", "float", "Initial angle inside the sector", (void *)offsetof(WatchMan, m_fIniAngle), 4,
        new(__FILE__, __LINE__) CCopyProp("RotSpeed", "float", "Rot speed", (void *)offsetof(WatchMan, m_fRotSpeed), 4,
        new(__FILE__, __LINE__) CCopyProp("Active", "bool", "Initially active or not", (void *)offsetof(WatchMan, m_bActive), 1, 0))))));
}
ENG_ASSERT_OFFSET(WatchMan, m_fLeft, 0x48);
ENG_ASSERT_OFFSET(WatchMan, m_fRight, 0x4c);
ENG_ASSERT_OFFSET(WatchMan, m_fIniAngle, 0x50);
ENG_ASSERT_OFFSET(WatchMan, m_fRotSpeed, 0x44);
ENG_ASSERT_OFFSET(WatchMan, m_bActive, 0x54);
WatchManClass g_WatchManClass;

// FUNCTION: SH3CONTROLLERS 0x10012310
WatchMan::WatchMan(WatchMan &other) : sController(other)
{
    m_nA8 = 0;
    m_fRotSpeed = other.m_fRotSpeed;
    m_fLeft = other.m_fLeft;
    m_fRight = other.m_fRight;
    m_fIniAngle = other.m_fIniAngle;
    m_bActive = other.m_bActive;
    m_n58 = other.m_n58;
    m_fAngle = other.m_fAngle;
    m_fTarget = other.m_fTarget;
    m_fRest = other.m_fRest;
    m_Rest.Init(true, true);
    m_bTargetSet = other.m_bTargetSet;
    // COL-85: a clone of a lookout that has run carries radians in every field (the clone's first Action
    // converts them again in the original)
    m_nRadMask = other.m_nA8 ? 7 : other.m_nRadMask;
}

// FUNCTION: SH3CONTROLLERS 0x100123f0
sRuntimeClass *WatchMan::GetRuntimeClass() { return &g_WatchManClass; }

// FUNCTION: SH3CONTROLLERS 0x10012400
void WatchMan::SetSector(float from, float to)
{
    if (from < 0.0f)
        from = 0.0f;
    else if (from > 360.0f)
        from = 360.0f;
    if (to < 0.0f)
        to = 0.0f;
    else if (to > 360.0f)
        to = 360.0f;
    m_fLeft = from * 0.017453292f;
    m_fRight = to * 0.017453292f;
    m_nRadMask |= 2;        // COL-85
}

// FUNCTION: SH3CONTROLLERS 0x100124a0
void WatchMan::StartRotate(float speed, bool b)
{
    m_fTarget = -1.0f;
    m_bTargetSet = false;   // COL-86
    m_bActive = true;
    if (!(speed < 0.0f) && speed > 0.0f) {
        m_fRotSpeed = speed * 0.017453292f;
        m_nRadMask |= 1;    // COL-85
    }
}

#include "../Utils/UtilsInterfaces.h"
// FUNCTION: SH3CONTROLLERS 0x100124f0
void WatchMan::RotateToTarget()
{
    IVariables *v = GetLocalVarsFrom((sRefTarget *)target);
    if (v) {
        float b = v->GetFloat("ContactBearing");
        m_bActive = false;
        m_fTarget = b * 0.017453292f;
        // COL-86: a real bearing, also exactly 0 (dead ahead); a missing variable (reads 0) is no target, as before.  Behind the switch: off, no IsEqual call (1.4b 0x100124f0 makes none; F-01)
        m_bTargetSet = STAB_FIX(FixLookoutDeadAhead) && (b != 0.0f || v->IsEqual("ContactBearing", 0.0f));
    }
}
#line 68 // LAYOUT

// FUNCTION: SH3CONTROLLERS 0x10012580
WatchOfficerClass::WatchOfficerClass()
{
    ExportClass("WatchOfficer", "WatchOfficer Action Controller.", (RuntimeCategory)1000,
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
        new(__FILE__, __LINE__) EffInstanceProp("SocleUZO", "object", "The socle of the UZO from the ship", (void *)0x44, (sRuntimeInstance **)&sObject::globallist, 0, 0,
        new(__FILE__, __LINE__) EffInstanceProp("SpeakingTrumpet", "object", "The speaking trumpet", (void *)0x48, (sRuntimeInstance **)&sObject::globallist, 0, 0, 0)));
}
WatchOfficerClass g_WatchOfficer;

// FUNCTION: SH3CONTROLLERS 0x100126a0
sRuntimeClass *WatchOfficer::GetRuntimeClass() { return &g_WatchOfficer; }

// FUNCTION: SH3CONTROLLERS 0x100127d0
WatchMan::WatchMan(sRuntimeInstance **list, unsigned int id) : sController(list),
    m_fRotSpeed(0.1f),
    m_fLeft(0),
    m_fRight(0),
    m_fIniAngle(0),
    m_bActive(true),
    m_n58(1),
    m_fAngle(0),
    m_fTarget(-1.0f),
    m_fRest(0)
{
    m_nA8 = 0;
    m_Rest.Init(true, true);
    m_bTargetSet = false;
    m_nRadMask = 0;
}

// COL-86 (B, FixLookoutDeadAhead): a target bearing is pending.  The original tests m_fTarget > 0, so a contact
// exactly dead ahead (bearing 0) counts as "no target": the lookout keeps sweeping and stays "watching".  The fix
// adds a marker set by RotateToTarget; a rest heading of 0 (RotateToRest) keeps the original bearing test.
static inline bool WatchHasTarget(WatchMan *w)
{
    return w->m_fTarget > 0.0f || (w->m_bTargetSet && STAB_FIX(FixLookoutDeadAhead));
}

// the sign of x (-1, 1)
static inline int WatchSign(float x) { return x < 0.0f ? -1 : 1; }
#define WATCH_ANGLES(w) ((float *)((char *)(w) + 0x9C))     // the rest orientation (ToRadAngles)
#define WATCH_REF(w)    FLD(sObject *, w, 0xA8)             // the first ancestor moved by a unit

// FUNCTION: SH3CONTROLLERS 0x10012880
void WatchMan::Turn(float dt)
{
    if (!WATCH_REF(this))
        return;
    sObject *obj = (sObject *)target;
    if (WatchHasTarget(this)) {     // COL-86 (FixLookoutDeadAhead); originally m_fTarget > 0.0f
        float old = m_fAngle; int s = WatchSign(m_fTarget - old);
        m_fAngle = s * m_fRotSpeed * dt * 50.0f + m_fAngle;
        if (WatchSign(m_fTarget - m_fAngle) != WatchSign(m_fTarget - old)) {   // the target was passed
            m_fTarget = -1.0f;
            m_bTargetSet = false;
        }
    } else
        m_fAngle = m_n58 * m_fRotSpeed * dt + m_fAngle;
    WATCH_ANGLES(this)[1] = m_fAngle;
    m_Rest.SetRotation(WATCH_ANGLES(this)[0], -m_fAngle, WATCH_ANGLES(this)[2], (AxisMode)3);
    TransformPoint(obj->world.t, &WATCH_REF(this)->world, m_Rest.t);
    MatrixProduct(obj->world.m, m_Rest.m, WATCH_REF(this)->world.m);
    obj->world.flag = true;
}

// FUNCTION: SH3CONTROLLERS 0x10012a20
void WatchMan::Action(float dt)
{
    if (!m_bActive || m_fLeft == m_fRight) {
        if (WatchHasTarget(this))   // COL-86 (FixLookoutDeadAhead); originally m_fTarget > 0.0f
            Turn(dt);
        else
            Turn(0.0f);
        return;
    }
    sObject *o = (sObject *)target;
    if (!WATCH_REF(this)) {
        // COL-85 (B, FixLookoutSweepSpeed): convert from degrees only what SetSector / StartRotate (which store
        // radians) or a running source of a clone has not set yet; the original converts all four again.
        unsigned char rad = STAB_FIX(FixLookoutSweepSpeed) ? m_nRadMask : 0;
        if (!(rad & 1))
            m_fRotSpeed *= 0.017453292f;
        WATCH_REF(this) = o;
        if (!(rad & 2)) {
            m_fLeft *= 0.017453292f;
            m_fRight *= 0.017453292f;
        }
        if (!(rad & 4))
            m_fIniAngle *= 0.017453292f;
        m_nRadMask = 7;
        o->UpdateMatrix(2);
        FLD(unsigned char, o, 0xB1) |= 4;
        Transform3D l = o->local;
        for (;;) {
            o = o->parent; STAB_DO(if (!o) break)   // COL-79: no kind-9 ancestor
            if (o->IsKindOf(9))
                break;
            float x = m_Rest.t[0], y = m_Rest.t[1], z = m_Rest.t[2];
            float r0 = l.m[0][1] * y + l.m[0][2] * z, r1 = l.m[1][1] * y + l.m[1][2] * z, r2 = l.m[2][2] * z + l.m[2][0] * x;
            r0 = r0 + l.m[0][0] * x + l.t[0]; r1 = r1 + l.m[1][0] * x + l.t[1]; r2 = r2 + l.m[2][1] * y + l.t[2];
            m_Rest.t[2] = r2; m_Rest.t[0] = r0; m_Rest.t[1] = r1;
            MatrixProduct(m_Rest.m, m_Rest.m, l.m);
            l = o->local;
            WATCH_REF(this) = o;
        }
        m_Rest.ToRadAngles(*(float (*)[3])WATCH_ANGLES(this), (AxisMode)3);
        float r = -WATCH_ANGLES(this)[1];
        m_fRest = r;
        if (r < 0.0f)
            m_fRest = r + 6.283185f;
        if (m_fIniAngle < m_fLeft)
            m_fIniAngle = m_fLeft;
        if (m_fRight < m_fIniAngle)
            m_fIniAngle = m_fRight;
        m_fAngle = m_fIniAngle;
        Turn(dt);
    }
    if (m_fAngle <= m_fRight) {
        if (m_fAngle < m_fLeft)
            m_n58 = 1;
        Turn(dt);
        return;
    }
    m_n58 = -1;
    Turn(dt);
}

// Header (WatchMan.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x10012300
// WatchMan::GetClassID (folded with WatchManClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x100123a0
// WatchMan::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x100123d0
// WatchMan::Message
// FUNCTION: SH3CONTROLLERS 0x10012480
// WatchMan::GetSector
// FUNCTION: SH3CONTROLLERS 0x100124e0
// WatchMan::StopRotate
// FUNCTION: SH3CONTROLLERS 0x10012520
// WatchMan::RotateToRest
// FUNCTION: SH3CONTROLLERS 0x10012530
// WatchMan::IsAtMargin
// FUNCTION: SH3CONTROLLERS 0x10012560
// WatchMan::IsWatchActive
// FUNCTION: SH3CONTROLLERS 0x10012650
// WatchOfficer::GetClassID (folded with WatchOfficerClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10012660
// WatchOfficer::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10012690
// WatchOfficer::IsAtMargin (folded with IsWatchActive)
// FUNCTION: SH3CONTROLLERS 0x100126b0
// WatchOfficer::Action (ICF-folded with EnvMap::Action)
// FUNCTION: SH3CONTROLLERS 0x100126c0
// WatchOfficer::SetSector (folded with GetSector, StartRotate)
// FUNCTION: SH3CONTROLLERS 0x100126d0
// WatchOfficer::StopRotate (folded with RotateToTarget, RotateToRest)
// FUNCTION: SH3CONTROLLERS 0x100126e0
// WatchMan::Clone
// FUNCTION: SH3CONTROLLERS 0x10012710
// WatchOfficer::Clone
// FUNCTION: SH3CONTROLLERS 0x10012770
// WatchOfficerClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x10012850
// WatchMan::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x100129b0
// WatchOfficer::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x100129e0
// WatchManClass::CreateInstance
