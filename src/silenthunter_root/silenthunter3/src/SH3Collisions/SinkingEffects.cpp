// SinkingEffects.cpp - the "SinkingEffects" controller (SH3Collisions.act, 0x10012ea0-0x100132a7;
// the image has no __FILE__ strings, so the file name is a reconstruction; the class name is
// attested by its runtime class).  The visual effects of a sinking object: debris objects (the
// Debris controllers' list) are thrown around it.  Its runtime class can be switched off through
// the IRuntimeSwitch it returns for message MSG_GET_SWITCH (as AmmoDamageInfo's).
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "../Utils/Utils.h"
#include <math.h>
#include "../Stability/Stability.h"
struct TListNodeV : public sAutoList { void *owner; };      // FITTED view (Debris.cpp's list node)
extern sAutoList *g_DebrisList;                             // Debris.cpp (0x1002047c)
float RandomRange(float min, float max);                    // AmmoDamageInfo.cpp
void TransformPoint(float *r, float *tr, float *v);         // ColisionableObject.cpp

#define SINKINGEFFECTS_CLASSID 0xC3F9B5AF
#define MSG_GET_SWITCH         0x2711          // FITTED name

// Switches a runtime class on and off (as in AmmoDamageInfo.h).
struct IRuntimeSwitch
{
    virtual void Enable(bool enable) = 0;
};

// Attached to a ship model: while the hull goes down bow- or stern-first, wreckage is spawned
// along the deck line where it meets the water, so a sinking ship leaves a trail of floating
// debris.  Owner must be the game's scene root (class 0x775ABC28), else the controller removes
// itself.
class CSinkingEffects : public sController
{
public:
    int      m_n40;                 // +0x40  (float) deck length already covered by debris
    int      m_n44;                 // +0x44  (float) deck line length (bounding box, model units)
    int      m_nDebris;             // +0x48  the number of debris objects in the library
    bool     m_bStarted;            // +0x4C
    sObject *m_pOwner;              // +0x50

    CSinkingEffects(sRuntimeInstance **list, sObject *owner) : sController(list)
    {
        m_n40 = 0; m_n44 = 0; m_nDebris = 0; m_bStarted = false;
        m_pOwner = owner;
    }
    __forceinline CSinkingEffects(CSinkingEffects &other) : sController(other)     // FITTED: __forceinline
    {
        m_pOwner = other.m_pOwner;
        m_n40 = 0; m_n44 = 0; m_nDebris = 0; m_bStarted = false;
    }
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeInstance *Clone() { return new CSinkingEffects(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);

    static bool s_bEnabled;
};

class CSinkingEffectsClass : public CRuntimeProps, public IRuntimeSwitch
{
public:
    CSinkingEffectsClass()
    {
        ExportClass("SinkingEffects", "The visual effects when sinking object", (RuntimeCategory)1000, 0);
    }
    virtual unsigned int GetClassID() { return SINKINGEFFECTS_CLASSID; }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new CSinkingEffects(list, (sObject *)id0);
    }
    virtual void Enable(bool enable);
};

bool CSinkingEffects::s_bEnabled = true;
CSinkingEffectsClass g_SinkingEffectsClass;

// FUNCTION: SH3COLLISIONS 0x10012ea0
void CSinkingEffectsClass::Enable(bool enable) { CSinkingEffects::s_bEnabled = enable; }

// FUNCTION: SH3COLLISIONS 0x10012eb0
int CSinkingEffectsClass::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == MSG_GET_SWITCH)
        return (int)(IRuntimeSwitch *)this;
    return 0;
}

// FUNCTION: SH3COLLISIONS 0x10012ed0
unsigned int CSinkingEffects::GetClassID() { return SINKINGEFFECTS_CLASSID; }

// FUNCTION: SH3COLLISIONS 0x10012ee0
bool CSinkingEffects::IsKindOf(unsigned int classID) { return classID == SINKINGEFFECTS_CLASSID || sController::IsKindOf(classID); }

// FUNCTION: SH3COLLISIONS 0x10012f10
sRuntimeClass *CSinkingEffects::GetRuntimeClass() { return s_bEnabled ? &g_SinkingEffectsClass : 0; }

// Counts the debris objects (Debris.cpp's list), then, while the object crosses the water plane,
// throws debris around the crossing line of its bounding box (one per unit of the crossed length).
// The deck line runs fore-aft (z) along the top of the bounding box at mid-width; ha/hb are the
// world heights of its two ends (sea level is y = 0).  When they have opposite signs the
// submerged fraction f of the line is known, and new debris is spawned until f * length pieces
// have been placed: a random point across the beam at mid-height, at the waterline position along
// the hull, converted into the space of the nearest ancestor of kind 9 (sSector) and cloned there from a
// random entry of the Debris library.
// FUNCTION: SH3COLLISIONS 0x10012fc0
void CSinkingEffects::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (!obj)
        return;
    float &done = *(float *)&m_n40;
    float &length = *(float *)&m_n44;
    if (!m_bStarted) {
        for (sAutoList *n = g_DebrisList; n; n = n->next)
            m_nDebris++;
        if (!m_nDebris)
            WriteLog("Error: No Debris in library!\n");
        if (!m_pOwner || !m_pOwner->IsKindOf(0x775ABC28) || !obj->geometry || !m_nDebris) {
            Remove();
            DeleteMe();
            return;
        }
    }
    sGeometry *g = obj->geometry;
    float a[3], b[3];
    a[1] = g->bboxMax[1];
    a[2] = g->bboxMin[2];
    b[1] = g->bboxMax[1];
    a[0] = (g->bboxMax[0] + g->bboxMin[0]) * 0.5f;
    b[2] = g->bboxMax[2];
    b[0] = (g->bboxMax[0] + g->bboxMin[0]) * 0.5f;
    if (!m_bStarted) {
        m_bStarted = true;
        float dx = a[0] - b[0];
        length = (float)sqrt(dx * dx + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]));
    }
    float m0 = obj->world.m[1][0], m1 = obj->world.m[1][1], m2 = obj->world.m[1][2], ty = obj->world.t[1]; float ha = m0 * a[0] + m1 * a[1] + m2 * a[2] + ty;
    float hb = b[0] * m0 + m1 * b[1] + m2 * b[2] + ty;
    if (hb * ha < 0.0f) {
        // the submerged end's share of the length
        float low = (float)fabs(ha < 0.0f ? ha : hb);
        //
        float f = low / ((float)fabs(ha) + (float)fabs(hb));
        if (done < f * length) {
            int n = (int)(f * length - done);
            if (n > 0) {
                done = n + done;
                do {
                    float p[3];
                    p[0] = RandomRange(obj->geometry->bboxMin[0], obj->geometry->bboxMax[0]);
                    p[1] = (obj->geometry->bboxMax[1] + obj->geometry->bboxMin[1]) * 0.5f;
                    float t = ha < 0.0f ? f : 1.0f - f;
                    float lo = obj->geometry->bboxMin[2];
                    //
                    p[2] = (obj->geometry->bboxMax[2] - lo) * t + lo;
                    TransformPoint(p, &obj->world.m[0][0], p);
                    int nd = m_nDebris; int k = (int)(Random32() * 2.3283064365386963e-10 * nd);
                    sAutoList *d;
                    for (d = g_DebrisList; k > 0 && d; d = d->next)
                        k--;
                    STAB_DO(if (!d) continue) sObject *o = obj;   // COL-21: the debris list is shorter than the cached count
                    do {
                        if (o->IsKindOf(9)) {
                            VectorInverseTransform(p, o->world, p);
                            utl::CloneObject((sObject *)((sController *)((TListNodeV *)d)->owner)->target, o, &p);
                            break;
                        }
                        o = o->parent;
                    } while (o);
                } while (--n);
            }
        }
    }
}

// In-class members emitted with the vftables (bound by sh3match):
// FUNCTION: SH3COLLISIONS 0x10012f20
// CSinkingEffects::Clone
// FUNCTION: SH3COLLISIONS 0x10012f70
// CSinkingEffectsClass::CreateInstance
