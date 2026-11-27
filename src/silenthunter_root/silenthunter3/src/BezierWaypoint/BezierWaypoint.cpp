// BezierWaypoint.cpp - BezierWaypoint.act: "BezierWP", a controller that turns a chain of
// waypoint objects into cubic curves (sBezier, exported) for the camera path code.
// Reconstructed from the shipped BezierWaypoint.act (re/docs/bezierwaypoint.md).  The function
// order of the original object is reproduced by the definition order below:
//  * sBezier::Init/Draw are in-class (header): they come first, before the implicit copy
//    constructor and operator= of the exported class;
//  * the BezierWP constructor waits for the inline sBezier constructor defined at the end, and
//    the virtuals defined right after it wait for functions defined later (DrawPath,
//    FindInHierarchy, Rotate, Sub, the vector helpers, operator delete): all of them are
//    compiled in the end phase, after GetLength, in definition order; IsKindOf and Assign are
//    in-class (generated with the vftable when the constructor is compiled);
//  * operator delete is defined late (KERNEL_DEFER_OPERATORS), so the scalar deleting
//    destructors come in the end phase too.
// __LINE__ values: the props constructor's EngAlloc lines 36-44, the BezierWP constructor's 59
// (keep them).  The runtime-class object is defined before its constructor: its implicit
// destructor is compiled first (property.dll import order).  Not reproduced: the placement of the four property-class scalar deleting destructors (re/docs/bezierwaypoint.md).
#include "../Stability/Stability.h"
#include <string.h>
#include <math.h>
#include "BezierWaypoint.h"
// Small vector helpers, defined at the end of the TU (their position steers the function order).
inline void Rotate(float (&out)[3], float (&m)[3][3], float (&v)[3]);
inline void Sub(float (&out)[3], float (&a)[3], float (&b)[3]);
inline bool IsNilID(unsigned int *id);
inline void VecCopy(float (&d)[3], float (&s)[3]);
inline void VecAdd(float (&o)[3], float (&a)[3], float (&b)[3]);
inline void VecScale(float (&v)[3], float s);
// The class name doubles as the tag that marks property-format data in Load.
char *BezierWPName = "BezierWP";
CBezierWPProps BezierWPProps(BezierWPName);
// Registers "BezierWP" with property.dll: the members below are the editor fields and saved data.
// FUNCTION: BEZIERWAYPOINT 0x100011f0
CBezierWPProps::CBezierWPProps(char *name)
{
    ExportClass(name, "Bezier waypoint object", (RuntimeCategory)1000,
        new(__FILE__, __LINE__) CCopyProp("Link", "object->BezierWP", "The next waypoint", &((BezierWP *)0)->m_Link, 8,
        new(__FILE__, __LINE__) CCopyProp("Tangent", "struct {float x; float y; float z;}", "Tangent", &((BezierWP *)0)->m_Tangent, 12,
        new(__FILE__, __LINE__) CCopyProp("Speed", "float", "Speed", &((BezierWP *)0)->m_fSpeed, 4,
        new(__FILE__, __LINE__) CCopyProp("WaitTime", "float", "Waiting time", &((BezierWP *)0)->m_fWaitTime, 4,
        new(__FILE__, __LINE__) CCopyProp("Flags", "enum { LinInterpSpeed = 1 }", "Misc flags", &((BezierWP *)0)->m_nFlags, 4,
        new(__FILE__, __LINE__) CListProp("Events", "Generate events", &((BezierWP *)0)->m_pEvents, &((BezierWP *)0)->m_nEvents, 8,
            new(__FILE__, __LINE__) CGroupProp("", "", 0,
            new(__FILE__, __LINE__) CAllocStrProp("SetName", "Name of the morph set", &((sBezierEvent *)0)->name,
            new(__FILE__, __LINE__) CCopyProp("Coef", "float", "Coef between 0 and 1", &((sBezierEvent *)0)->coef, 4, NULL)), NULL),
        NULL)))))));
}

// The controller.  Its constructor is compiled late (it inlines sBezier::sBezier, defined at
// the end), as are the functions up to ClearLink (they use functions defined further down).
// FUNCTION: BEZIERWAYPOINT 0x10001bd0
BezierWP::BezierWP(sRuntimeInstance **list, sObject *root) : sController(list)
{
    for (int i = 2; i >= 0; i--) m_Tangent[i] = 0;
    for (int j = 1; j >= 0; j--) m_Link[j] = 0;
    m_fSpeed = 10.0f; m_fWaitTime = 0;
    m_pBezier = NULL; m_pNext = NULL; m_nFlags = 1;
    m_bComputed = false; m_bDrawn = false;
    m_pEvents = NULL; m_nEvents = 0; m_pRoot = root;
    m_pBezier = new(__FILE__, __LINE__) sBezier;
    m_bInit = false;
}

// Frees the curve and the event list (the event names are EngAlloc'd strings, CAllocStrProp).
// FUNCTION: BEZIERWAYPOINT 0x10001ce0
BezierWP::~BezierWP()
{
    if (m_pBezier)
        delete m_pBezier;
    if (m_pEvents) {
        for (int i = 0; i < m_nEvents; i++)
            if (m_pEvents[i].name)
                EngFree(m_pEvents[i].name);
        EngFree(m_pEvents);
    }
}

// IBezierWaypoint::Draw: draws the chain starting here.  m_bDrawn is a parity flag rather than a
// "visible" state: each call flips it, DrawPath stops at a waypoint whose flag already has the new
// value, so a closed loop of waypoints is drawn once and the recursion ends.
// FUNCTION: BEZIERWAYPOINT 0x10001d50
void BezierWP::Draw(sCamera *cam)
{
    DrawPath(cam, 1 - m_bDrawn);
}

// FUNCTION: BEZIERWAYPOINT 0x10001d70
void BezierWP::SetTangent(float (&t)[3])
{
    VecCopy(m_Tangent, t);
}

// Builds the curve from this waypoint to the next one, at most once per frame (Action clears
// m_bComputed).  The next waypoint is resolved from the link ID on first use: under m_pRoot first,
// then among all objects.  The end tangent is the next waypoint's own tangent, or, when that is
// zero, the direction towards it scaled to 0.01.  Tangents are stored in the parent's frame and
// rotated into world space here.  Without a next waypoint the curve degenerates to the point.
// FUNCTION: BEZIERWAYPOINT 0x10001d90
sBezier *BezierWP::UpdateBezier(bool recurse)
{
    if (!m_bComputed) {
        m_bComputed = true;
        if (!m_pNext && !IsNilID(m_Link)) {
            sRuntimeInstance *o = NULL;
            if (m_pRoot)
                o = FindInHierarchy(m_pRoot, m_Link[0], m_Link[1], true);
            if (o || (o = sObject::globallist->FindByID(m_Link[0], m_Link[1], 0)) != NULL)
                m_pNext = (BezierWP *)o->FindSubObjectByID(0, BEZIERWP_CLASSID, 0);
        }
        if (m_pNext) {
            float t1[3];
            if (m_pNext->m_Tangent[0] == 0 && m_pNext->m_Tangent[1] == 0 && m_pNext->m_Tangent[2] == 0) {
                Sub(t1, ((sObject *)m_pNext->target)->world.t, ((sObject *)target)->world.t);
                STAB_DO(if (t1[0] * t1[0] + t1[1] * t1[1] + t1[2] * t1[2] >= 1e-12f) Normalize(t1, t1)) STAB_ORIG(Normalize(t1, t1))   // COL-100: coincident waypoints: a zero tangent, not NaN
                t1[0] *= 0.01f;
                t1[1] *= 0.01f;
                t1[2] *= 0.01f;
            } else {
                t1[0] = m_pNext->m_Tangent[0];
                t1[1] = m_pNext->m_Tangent[1];
                t1[2] = m_pNext->m_Tangent[2];
            }
            if (recurse)
                m_pNext->UpdateBezier(recurse);
            sObject *obj = (sObject *)target;
            float a[3], b[3];
            STAB_DO(if (obj->parent) Rotate(a, obj->parent->world.m, m_Tangent); else VecCopy(a, m_Tangent)) STAB_ORIG(Rotate(a, obj->parent->world.m, m_Tangent))   // COL-100: no parent: identity
            STAB_DO(if (obj->parent) Rotate(b, obj->parent->world.m, t1); else VecCopy(b, t1)) STAB_ORIG(Rotate(b, obj->parent->world.m, t1))   // COL-100
            m_pBezier->Init(obj->world.t, ((sObject *)m_pNext->target)->world.t, a, b);
        } else {
            sObject *obj = (sObject *)target;
            float a[3];
            STAB_DO(if (obj->parent) Rotate(a, obj->parent->world.m, m_Tangent); else VecCopy(a, m_Tangent)) STAB_ORIG(Rotate(a, obj->parent->world.m, m_Tangent))   // COL-100: no parent: identity
            m_pBezier->Init(obj->world.t, obj->world.t, a, a);
        }
    }
    return m_pBezier;
}

// Sets the link ID and derives an automatic tangent from the horizontal (y = 0) offset between
// this waypoint and `from`: taken as is when the link was empty, else averaged with the current
// tangent.  The final VecScale multiplies the normalised tangent by its former length (what
// Normalize returns), i.e. it keeps the vector as it was; that is how the original computes it.
// `from` inherits the tangent when it has no link of its own.
// FUNCTION: BEZIERWAYPOINT 0x10001f70
void BezierWP::SetLink(unsigned int *id, BezierWP *from)
{
    STAB_DO(m_pNext = 0; m_bComputed = false) m_Link[0] = id[0];   // COL-94: re-resolve the next waypoint
    m_Link[1] = id[1];
    float *b = ((sObject *)target)->world.t;
    float *a = ((sObject *)from->target)->world.t;
    float d[3];
    d[0] = a[0] - b[0];
    d[1] = 0;
    d[2] = a[2] - b[2];
    if (IsNilID(m_Link)) {
        VecCopy(m_Tangent, d);
    } else {
        VecAdd(m_Tangent, m_Tangent, d);
        VecScale(m_Tangent, 0.5f);
    }
    VecScale(m_Tangent, Normalize(m_Tangent, m_Tangent));
    if (IsNilID(from->m_Link))
        VecCopy(from->m_Tangent, m_Tangent);
}

// Removes the link; the formerly linked waypoint gets its automatic (zero) tangent back if it
// is the end of a chain itself.
// FUNCTION: BEZIERWAYPOINT 0x10002060
void BezierWP::ClearLink()
{
    sRuntimeInstance *o = sObject::globallist->FindByID(m_Link[0], m_Link[1], 0);
    if (o) {
        BezierWP *n = (BezierWP *)o->FindSubObjectByID(0, BEZIERWP_CLASSID, 0);
        if (n && IsNilID(n->m_Link))
            n->m_Tangent[0] = n->m_Tangent[1] = n->m_Tangent[2] = 0;
    }
    m_Link[0] = m_Link[1] = 0; STAB_DO(m_pNext = 0; m_bComputed = false)   // COL-94
}

// FUNCTION: BEZIERWAYPOINT 0x10001490
unsigned int BezierWP::GetClassID()
{
    return BEZIERWP_CLASSID;
}

// FUNCTION: BEZIERWAYPOINT 0x100014a0
sRuntimeClass *BezierWP::GetRuntimeClass()
{
    return &BezierWPProps;
}

// Per-frame update.  On the first frame the waypoint's own geometry (its editor marker) is
// deleted (presumably a marker mesh), so waypoints are not rendered; every frame the curve is marked stale.
// FUNCTION: BEZIERWAYPOINT 0x100014b0
void BezierWP::Action(float dt)
{
    if (!m_bInit) {
        m_bInit = true;
        if (target && ((sObject *)target)->geometry) {
            ((sObject *)target)->geometry->DeleteMe();
            ((sObject *)target)->geometry = NULL;
        }
    }
    m_bComputed = false;
}

// Debug/editor drawing of the path: the curve to the next waypoint as 20 magenta (0xff00ff) line
// segments in world space, then the rest of the chain (see Draw for the `on` parity flag).  Only
// waypoints that still have geometry are drawn, i.e. before their first Action.
// FUNCTION: BEZIERWAYPOINT 0x100014f0
void BezierWP::DrawPath(sCamera *cam, unsigned char on)
{
    if (target && ((sObject *)target)->geometry) {
        ((sObject *)target)->visible = true;
        UpdateBezier(true);
        if (m_pNext && m_bDrawn != on) {
            m_bDrawn = on;
            Transform3D tr;
            cam->world.Inverse(tr);
            sCamera::LoadModelViewMatrix(&tr);
            cam->BeginLines(true);
            float p[3];
            m_pBezier->GetPoint(p, 0);
            cam->MoveTo3D(p, 0xff00ff);
            for (float t = 0; t < 1.0f; t += 0.05f) {
                m_pBezier->GetPoint(p, t);
                cam->LineTo3D(p, 0u);
            }
            m_pBezier->GetPoint(p, 1.0f);
            cam->LineTo3D(p, 0u);
            cam->EndLines();
            sCamera::LoadModelViewMatrix(NULL);
            m_pNext->DrawPath(cam, on);
        }
    }
}

// Depth-first search of obj's children for an object ID; a zero ID half matches anything.
// FUNCTION: BEZIERWAYPOINT 0x10001620
sObject *BezierWP::FindInHierarchy(sObject *obj, unsigned int id0, unsigned int id1, bool recurse)
{
    for (sObject *o = obj->child; o; o = o->sibling) {
        if ((!id0 || o->ID[0] == id0) && (!id1 || o->ID[1] == id1))
            return o;
        if (recurse) {
            sObject *r = FindInHierarchy(o, id0, id1, true);
            if (r)
                return r;
        }
    }
    return NULL;
}

// The IBezierWaypoint accessors.  GetLink returns NULL for an empty (all-zero) link.
// FUNCTION: BEZIERWAYPOINT 0x10001680
float BezierWP::GetSpeed() { return m_fSpeed; }
// FUNCTION: BEZIERWAYPOINT 0x10001690
void BezierWP::SetSpeed(float speed) { m_fSpeed = speed; }
// FUNCTION: BEZIERWAYPOINT 0x100016a0
int BezierWP::IsLinInterpSpeed() { return m_nFlags & 1; }
// FUNCTION: BEZIERWAYPOINT 0x100016b0
void BezierWP::SetLinInterpSpeed(bool on) { if (on) m_nFlags |= 1; else m_nFlags &= ~1; }
// FUNCTION: BEZIERWAYPOINT 0x100016d0
IBezierWaypoint *BezierWP::GetNext() { if (m_pNext) return (IBezierWaypoint *)m_pNext->Message(BEZIERWP_INTERFACE, 0, 0); return 0; }
// FUNCTION: BEZIERWAYPOINT 0x100016f0
sBezier *BezierWP::GetBezier() { return UpdateBezier(false); }
// FUNCTION: BEZIERWAYPOINT 0x10001700
float BezierWP::GetWaitTime() { return m_fWaitTime; }
// FUNCTION: BEZIERWAYPOINT 0x10001710
unsigned int *BezierWP::GetLink() { unsigned int *id = m_Link; if (!id[0] && !id[1]) return 0; return id; }
// FUNCTION: BEZIERWAYPOINT 0x10001730
float *BezierWP::GetTangent() { return m_Tangent; }
// FUNCTION: BEZIERWAYPOINT 0x10001740
int BezierWP::GetEventCount() { return m_nEvents; }
// FUNCTION: BEZIERWAYPOINT 0x10001750
float BezierWP::GetEventCoef(int i) { STAB_RETV(i < 0 || i >= m_nEvents || !m_pEvents, 0.0f) return m_pEvents[i].coef; }
// FUNCTION: BEZIERWAYPOINT 0x10001760
char *BezierWP::GetEventName(int i) { STAB_RETV(i < 0 || i >= m_nEvents || !m_pEvents, 0) return m_pEvents[i].name; }
// FUNCTION: BEZIERWAYPOINT 0x10001770
char *BezierWP::GetName() { return ((sObject *)target)->name; }
// FUNCTION: BEZIERWAYPOINT 0x10001780
int BezierWP::Message(int msg, unsigned int p1, unsigned int p2) { if (msg == BEZIERWP_INTERFACE) return (int)(IBezierWaypoint *)this; return 0; }

struct sVec3 { float x, y, z; };    // lets Load copy the tangent as one 12-byte struct

// Loads the saved controller data.  Two formats: the property-format block (the class name
// "BezierWP" at offset 8) goes to property.dll; anything else is the older fixed record
// {link ID (2 x uint32), tangent (3 floats), speed (float)}, with the flags reset to
// LinInterpSpeed.
// FUNCTION: BEZIERWAYPOINT 0x100017a0
int BezierWP::Load(char *data, int size)
{
    if (!data)
        return 0;
    STAB_RETV(size < 17, 0) char *p = data + 8;   // COL-100 / A2-CPK-06: too short for the name test (8 + "BezierWP\0")
    if (!strcmp(p, BezierWPName)) {
        GetRuntimeClass()->Load(this, data, size);
        return 1;
    }
    STAB_RETV(size < 24, 0)     // COL-100 / A2-CPK-06: the 24-byte limit only for the old fixed record (the record read past the block)
    m_Link[0] = ((unsigned int *)data)[0];
    m_Link[1] = ((unsigned int *)data)[1];
    *(sVec3 *)m_Tangent = *(sVec3 *)p;
    m_fSpeed = ((float *)p)[3];
    m_nFlags = 1;
    return 1;
}

// FUNCTION: BEZIERWAYPOINT 0x10001850
char *BezierWP::GetData(int what, int *size)
{
    if (GetRuntimeClass())
        return GetRuntimeClass()->GetData(this, what, size);
    return 0;
}

// out = m * v (m row-major 3x3); computed into a temporary so out may alias v.
// FUNCTION: BEZIERWAYPOINT 0x10001880
inline void Rotate(float (&out)[3], float (&m)[3][3], float (&v)[3])
{
    float r[3];
    r[0] = m[0][0] * v[0] + m[0][1] * v[1] + m[0][2] * v[2];
    r[1] = m[1][0] * v[0] + m[1][1] * v[1] + m[1][2] * v[2];
    r[2] = m[2][0] * v[0] + m[2][1] * v[1] + m[2][2] * v[2];
    out[2] = r[2];
    out[0] = r[0];
    out[1] = r[1];
}

// FUNCTION: BEZIERWAYPOINT 0x100018e0
inline void Sub(float (&out)[3], float (&a)[3], float (&b)[3])
{
    out[0] = a[0] - b[0];
    out[1] = a[1] - b[1];
    out[2] = a[2] - b[2];
}

inline bool IsNilID(unsigned int *id) { return !id[0] && !id[1]; }
inline void VecCopy(float (&d)[3], float (&s)[3]) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; }
inline void VecAdd(float (&o)[3], float (&a)[3], float (&b)[3]) { o[0] = a[0] + b[0]; o[1] = a[1] + b[1]; o[2] = a[2] + b[2]; }
inline void VecScale(float (&v)[3], float s) { v[0] *= s; v[1] *= s; v[2] *= s; }

inline void __cdecl operator delete(void *p) { EngFree(p); }    // engine heap (KERNEL_DEFER_OPERATORS: defined here, late)

// FUNCTION: BEZIERWAYPOINT 0x10001990
inline sBezier::sBezier()
{
    for (int i = 0; i < 3; i++)
        coefs[i].w = coefs[i].x = coefs[i].y = coefs[i].z = 0;
    length = 0;
}

// Point on the curve at parameter t (0 = this waypoint, 1 = the next one).
// FUNCTION: BEZIERWAYPOINT 0x100019d0
void sBezier::GetPoint(float (&p)[3], float t)
{
    float t2 = t * t;
    float t3 = t * t * t;
    p[0] = t3 * coefs[0].z + t2 * coefs[0].y + t * coefs[0].x + coefs[0].w;
    p[1] = t3 * coefs[1].z + t2 * coefs[1].y + t * coefs[1].x + coefs[1].w;
    p[2] = t3 * coefs[2].z + t2 * coefs[2].y + t * coefs[2].x + coefs[2].w;
}

// Derivative dp/dt = 3 z t^2 + 2 y t + x (not normalised).
// FUNCTION: BEZIERWAYPOINT 0x10001a40
void sBezier::GetTangent(float (&p)[3], float t)
{
    float t2 = t + t;
    float t3 = t * t * 3.0f;
    p[0] = t3 * coefs[0].z + t2 * coefs[0].y + coefs[0].x;
    p[1] = t3 * coefs[1].z + t2 * coefs[1].y + coefs[1].x;
    p[2] = t3 * coefs[2].z + t2 * coefs[2].y + coefs[2].x;
}

// Arc length, approximated by the polyline through the points at t = step, 2 step, ... and 1;
// computed once and cached in `length` (Init resets it).
// FUNCTION: BEZIERWAYPOINT 0x10001a90
float sBezier::GetLength(float step)
{
    if (length != 0.0f)
        return length;
    float prev[3], cur[3], d[3];
    GetPoint(prev, 0);
    for (float t = step; t < 1.0f; t += step) {
        GetPoint(cur, t);
        d[0] = cur[0] - prev[0];
        d[1] = cur[1] - prev[1];
        d[2] = cur[2] - prev[2];
        prev[0] = cur[0];
        prev[1] = cur[1];
        prev[2] = cur[2];
        length += (float)sqrt(d[2] * d[2] + d[1] * d[1] + d[0] * d[0]);
    }
    GetPoint(cur, 1.0f);
    d[0] = cur[0] - prev[0];
    d[1] = cur[1] - prev[1];
    d[2] = cur[2] - prev[2];
    length += (float)sqrt(d[2] * d[2] + d[1] * d[1] + d[0] * d[0]);
    return length;
}

// Header-inline members and compiler-generated functions (bound by content):
// FUNCTION: BEZIERWAYPOINT 0x10001000
//   sBezier::Init (in-class, BezierWaypoint.h)
// FUNCTION: BEZIERWAYPOINT 0x10001070
//   sBezier::Draw (in-class, BezierWaypoint.h)
// FUNCTION: BEZIERWAYPOINT 0x10001150
//   sBezier::sBezier(const sBezier &) (implicit, exported)
// FUNCTION: BEZIERWAYPOINT 0x10001180
//   sBezier::operator= (implicit, exported)
// FUNCTION: BEZIERWAYPOINT 0x10001910
//   CGroupProp scalar deleting destructor (local vftable of the dllimport class)
// FUNCTION: BEZIERWAYPOINT 0x10001930
//   CListProp scalar deleting destructor
// FUNCTION: BEZIERWAYPOINT 0x10001950
//   CCopyProp scalar deleting destructor
// FUNCTION: BEZIERWAYPOINT 0x10001970
//   CAllocStrProp scalar deleting destructor
// FUNCTION: BEZIERWAYPOINT 0x10001bb0
//   CBezierWPProps scalar deleting destructor
// FUNCTION: BEZIERWAYPOINT 0x10001c90
//   BezierWP::IsKindOf (in-class)
// FUNCTION: BEZIERWAYPOINT 0x10001cc0
//   BezierWP::Assign (in-class)
// FUNCTION: BEZIERWAYPOINT 0x100020b0
//   CBezierWPProps::CreateInstance (in-class, BezierWaypoint.h line 80)
// FUNCTION: BEZIERWAYPOINT 0x100020f0
//   BezierWP scalar deleting destructor
// FUNCTION: BEZIERWAYPOINT 0x100024b0
//   dynamic initializer of the CBezierWPProps global ($E2)
// FUNCTION: BEZIERWAYPOINT 0x100024d0
//   its atexit thunk ($E3)
