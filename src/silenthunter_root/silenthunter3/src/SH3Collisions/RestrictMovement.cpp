// RestrictMovement.cpp - the "RestrictMovement" controller (SH3Collisions.act, 0x10008a20-0x10009033;
// the image has no __FILE__ strings, so the file name is a reconstruction).  It keeps its object
// away from the walls of a collision model ("Model") using a bounding sphere ("Radius").
// Every function is reconstructed, the collision code (RotateVector, Push, Action) included
// (re/archive/docs/sh3collisions.md, seventh pass).
#include <string.h>
#include <math.h>
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "../Utils/Utils.h"
#include "../Stability/Stability.h"
#define RESTRICTMOVEMENT_CLASSID 0xF321AC32
#define MSG_RM_STOP              0xCE48E004
#define MSG_RM_RESET             0xCE48E005

// For an object that moves inside or around a model it must not pass through: the object is a
// sphere that may not penetrate the triangles of the named collision model, which is searched
// below the owner object.
class RestrictMovement : public sController
{
public:
    bool  m_bInit;                  // +0x40
    float m_fRadius;                // +0x44  "Radius"
    char  m_szModel[0x40];          // +0x48  "Model" (CStrProp, 0x20 used by the property)
    int   m_nLastX;                 // +0x88  (float) the last position
    int   m_nLastY;                 // +0x8C
    int   m_nLastZ;                 // +0x90
    sObject *m_pModel;              // +0x94
    sObject *m_pOwner;              // +0x98

    inline RestrictMovement(sRuntimeInstance **list, sObject *owner) : sController(list)
    {
        m_bInit = false; m_fRadius = 0; m_pModel = 0; m_szModel[0] = 0; m_pOwner = owner;
        m_nLastZ = 0; m_nLastY = 0; m_nLastX = 0;
    }
    RestrictMovement(RestrictMovement &other);
    virtual ~RestrictMovement() {}
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeInstance *Clone();
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    void Push(float *sphere);
};

class RestrictMovementClass : public CRuntimeProps
{
public:
    RestrictMovementClass();
    virtual unsigned int GetClassID() { return RESTRICTMOVEMENT_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new RestrictMovement(list, (sObject *)id0);
    }
};

// FUNCTION: SH3COLLISIONS 0x10008a20
unsigned int RestrictMovement::GetClassID() { return RESTRICTMOVEMENT_CLASSID; }

// FUNCTION: SH3COLLISIONS 0x10008a30
bool RestrictMovement::IsKindOf(unsigned int classID) { return classID == RESTRICTMOVEMENT_CLASSID || sController::IsKindOf(classID); }

RestrictMovementClass g_RestrictMovementClass;

// FUNCTION: SH3COLLISIONS 0x10008a60
sRuntimeClass *RestrictMovement::GetRuntimeClass() { return &g_RestrictMovementClass; }

// The two control messages stop and restart the controller (sController::Stop / Reset).
// FUNCTION: SH3COLLISIONS 0x10008a70
int RestrictMovement::Message(int msg, unsigned int p1, unsigned int p2)
{
    switch (msg) {
    case MSG_RM_STOP: Stop(); break;
    case MSG_RM_RESET: Reset(); break;
    }
    return 0;
}

// FUNCTION: SH3COLLISIONS 0x10008aa0
// r = m * v (also called by SH3ColManager.cpp)   // our name
void RotateVector(float *r, float *m, float *v)
{   // all three rows before the stores: Push calls it with r == v
    float x = (m[2] * v[2] + m[1] * v[1]) + m[0] * v[0], y = (m[5] * v[2] + m[3] * v[0]) + m[4] * v[1];
    float z = (m[8] * v[2] + m[6] * v[0]) + m[7] * v[1];
    r[2] = z; r[0] = x; r[1] = y;
}

// FUNCTION: SH3COLLISIONS 0x10008b00
RestrictMovementClass::RestrictMovementClass()
{
    ExportClass("RestrictMovement", "Keep an object away from walls.", (RuntimeCategory)1000,
        new CCopyProp("Radius", "float", "Bounding Sphere Radius", (void *)offsetof(RestrictMovement, m_fRadius), 4,
        new CStrProp("Model", "Collision Model Name", (void *)offsetof(RestrictMovement, m_szModel), 0x20, 0)));
}
ENG_ASSERT_OFFSET(RestrictMovement, m_fRadius, 0x44);
ENG_ASSERT_OFFSET(RestrictMovement, m_szModel, 0x48);

// FUNCTION: SH3COLLISIONS 0x10008bd0
RestrictMovement::RestrictMovement(RestrictMovement &other) : sController(other)
{
    m_bInit = false;
    m_fRadius = other.m_fRadius;
    m_pModel = other.m_pModel;
    m_pOwner = other.m_pOwner;
    strcpy(m_szModel, other.m_szModel);
    m_nLastZ = 0; m_nLastY = 0; m_nLastX = 0;
}

// Pushes the object out of the model's mesh (up to four steps).
// `sphere` = {centre x, y, z, radius}; the centre is taken into the model's space, and while the
// sphere intersects the mesh the object is moved along the contact normal by the penetration
// depth plus 0.5% (so it ends up just outside), converted back into the parent's space.
// FUNCTION: SH3COLLISIONS 0x10008c40
void RestrictMovement::Push(float *sphere)
{
    sObject *obj = (sObject *)target;
    for (int i = 0; i < 4; i++) {
        obj->UpdateMatrix(0);
        VectorInverseTransform(*(float (*)[3])sphere, m_pModel->world, obj->world.t);
        float depth = sphere[3];
        float p[3], n[3], d[3];
        STAB_RET(!m_pModel->geometry)     // COL-20: a model without geometry (IntersectSphereMesh reads it)
        if (!utl::IntersectSphereMesh(m_pModel->geometry, *(Quat *)sphere, p, n, depth))
            return;
        STAB_RET(!obj->parent)     // COL-20: a parentless object (VectorInverseRotate below reads its parent)
        float *m = &m_pModel->world.m[0][0];   // RotateVector(n, m, n) inlined, this site's grouping
        float rx = (n[1] * m[1] + n[2] * m[2]) + n[0] * m[0], ry = (n[1] * m[4] + n[2] * m[5]) + n[0] * m[3];
        n[2] = (n[1] * m[7] + n[2] * m[8]) + n[0] * m[6]; n[0] = rx; n[1] = ry;
        float k = (sphere[3] - depth) * 1.005f;
        n[0] *= k;
        n[1] *= k;
        n[2] *= k;
        VectorInverseRotate(d, obj->parent->world.m, n);
        obj->local.t[0] += d[0];
        obj->local.t[1] += d[1];
        obj->local.t[2] += d[2];
        obj->local.flag = true;
        obj->UpdateMatrix(0);
    }
}

// Moves the object from its last position to the new one in steps of half its radius, pushing it
// out of the model at each step.  Stepping keeps a fast object from tunnelling through a thin
// wall in one frame.  The sphere radius is "Radius", or the object's geometry radius when 0.  On
// the first tick the model is looked up by name; without it the controller deletes itself.
// FUNCTION: SH3COLLISIONS 0x10008d90
void RestrictMovement::Action(float dt)
{
    sObject *obj = (sObject *)target;
    float *last = (float *)&m_nLastX;
    if (!m_bInit) {
        sStdNameFinder finder(m_szModel);
        if (m_pOwner)
            m_pModel = m_pOwner->HierarchySweep(&finder, 0, 1);
        if (!m_pModel) {
            Remove();
            DeleteMe();
            return;
        }
        last[0] = obj->world.t[0];
        last[1] = obj->world.t[1];
        last[2] = obj->world.t[2];
        m_bInit = true;
    }
    float sphere[4];
    STAB_RET(m_fRadius == 0.0f && !obj->geometry) sphere[3] = m_fRadius == 0.0f ? obj->geometry->radius : m_fRadius;   // COL-20: Radius 0 without geometry
    float d[3];
    d[0] = obj->world.t[0] - last[0];
    d[1] = obj->world.t[1] - last[1];
    d[2] = obj->world.t[2] - last[2];
    float len = (float)sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    float step = sphere[3] * 0.5f;
    float s = step;
    if (STAB_SEL(step > 0.0f && s < len, s < len)) {   // COL-20: a step <= 0 never reaches len (only the final Push then)
        float inv = 1.0f / len;
        do {
            float k = inv * s;
            obj->world.t[0] = d[0] * k + last[0];
            obj->world.t[1] = d[1] * k + last[1];
            obj->world.t[2] = k * d[2] + last[2];
            Push(sphere);
            STAB_DO(volatile float n = s + step; if (n == s) break)     // COL-20: a step below half an ulp of s (the stored float) never reaches len; `volatile` keeps the no-progress test working under x87 (VC7.1 build); not needed under SSE2
            s += step;
        } while (s < len);
    }
    obj->world.t[0] = d[0] + last[0];
    obj->world.t[1] = d[1] + last[1];
    obj->world.t[2] = d[2] + last[2];
    Push(sphere);
    last[0] = obj->world.t[0];
    last[1] = obj->world.t[1];
    last[2] = obj->world.t[2];
}

// FUNCTION: SH3COLLISIONS 0x10008fa0
sRuntimeInstance *RestrictMovement::Clone() { return new RestrictMovement(*this); }

// In-class members emitted with the vftables:
// FUNCTION: SH3COLLISIONS 0x10008ba0
// ??_GRestrictMovement
// FUNCTION: SH3COLLISIONS 0x10008fd0
// RestrictMovementClass::CreateInstance
