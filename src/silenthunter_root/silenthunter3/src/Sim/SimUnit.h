// SimUnit.h - the unit base controllers of SH3Sim.act (file and class names are ours; the code of
// their out-of-line members is the code-only object 0x10030030-0x1003168e, TU 38 of the map in
// re/archive/docs/sh3sim.md, reconstructed as SimUnit.cpp).  CSimUnitBase is a rigid body (mass, inverse
// inertia, momentum, forces) driving its target object; CSimUnit adds the bounding box.
//
// Physics conventions (from the code): positions in metres in the simulation, the scene object
// at 1/10 of that; y is up (the sea surface is y = 0 plus the wave height); time in seconds, so
// velocities are in m/s.  Forces and torques are accumulated per frame (AddForce, in the body
// frame) and cleared after each integration step; impulses (ApplyImpulse) change the momenta
// at once.  Part of SH3Sim.act.
#ifndef SIM_SIMUNIT_H
#define SIM_SIMUNIT_H
#include <string.h>
#include "Sim.h"

#define SIMUNITBASE_CLASSID     0x2DD74AF8
#define SIMUNIT_CLASSID         0xCFEBB343
#define SIMIMPULSE_CLASSID      0x2DD74AF9
#define SIMMSG_MOVEBY           0x4A342CBD      // p2: float[3], scene units: the position moves back

// A 3x3 matrix copied as a struct.
struct SSimMat3
{
    float m[3][3];
    void Zero()
    {
        memset(m, 0, sizeof(m));
    }
};

// Transform3D's layout with an inline default constructor (the client view's constructor is an
// import).
struct SSimFrame
{
    SSimMat3 r;                             // +0x00
    float    t[3];                          // +0x24  position (metres: the target's local.t * 10)
    bool     flag;                          // +0x30

    SSimFrame() { flag = false; }
    Transform3D &T() { return *(Transform3D *)this; }
};

struct SSimV3 { float x, y, z; };
inline void SimScale(float *d, const float *s, float k) { d[0] = s[0] * k; d[1] = s[1] * k; d[2] = s[2] * k; }
inline void SimZero(float *v) { v[0] = v[1] = v[2] = 0; }
inline void SimCopy(float *d, const float *s) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; }
// out = m * v (v may be out)
inline void SimMul(float *out, SSimMat3 &m, float *v)
{
    float a = m.m[0][0] * v[0] + m.m[0][1] * v[1] + m.m[0][2] * v[2];
    float b = m.m[1][0] * v[0] + m.m[1][1] * v[1] + m.m[1][2] * v[2];
    out[2] = m.m[2][0] * v[0] + m.m[2][1] * v[1] + m.m[2][2] * v[2];
    out[0] = a;
    out[1] = b;
}
inline void SimAdd(float *d, const float *s) { d[0] += s[0]; d[1] += s[1]; d[2] += s[2]; }
// The target's matrices after its local transform changed.
inline void SimRefresh(sObject *obj)
{
    if (obj->renderFlags & 4)
        obj->Action(0);
    else {
        obj->UpdateMatrix(0);
        if (obj->child)
            SimUpdateMatrices(obj->child, 3, true);
    }
}

// The rigid body every moving unit (ship, submarine, airplane, ammunition) derives from.
// vftable 0x10039638; ctor 0x10030220, copy ctor 0x10030340.
class CSimUnitBase : public CSimController
{
public:
    float     m_fMass;                      // +0x58  used as the INVERSE mass (velocity = momentum x m_fMass); 1 by default
    SSimMat3  m_I;                          // +0x5C  inverse inertia (body), per unit mass
    float     m_vCenter[3];                 // +0x80  centre of mass relative to the object's origin (scene units)
    SSimFrame m_Frame;                      // +0x8C  the body's rotation and position (metres)
    float     m_vP[3];                      // +0xC0  momentum
    float     m_vL[3];                      // +0xCC  angular momentum
    float     m_vF[3];                      // +0xD8  force
    float     m_vT[3];                      // +0xE4  torque
    int       m_nLastDt;                    // +0xF0  the last frame's dt (s), stored as a float by Update
    float     m_vV[3];                      // +0xF4  velocity (m/s, world frame)
    float     m_vW[3];                      // +0x100 angular velocity (rad/s, world frame)

    CSimUnitBase(sRuntimeInstance **list, sObject *owner);
    CSimUnitBase(CSimUnitBase &other);
    virtual unsigned int GetClassID();                                     // 0x100300d0
    virtual bool IsKindOf(unsigned int id) { return id == SIMUNITBASE_CLASSID || CSimController::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);   // 0x10031170
    virtual sRuntimeInstance *Clone();                                     // 0x100300e0
    virtual int Init();                                                    // 0x10030ae0
    virtual void Update(float dt);                    // 0x10030b50 (obj_Hydro::Update calls it)
    virtual void CreateNet();                                              // 0x10030490
    // 25-31: the physics interface.  r arguments are lever arms from the centre of mass (body
    // frame); GetImpulseFactor / GetPairImpulseFactor return the effective mass along a contact normal for one
    // body / a pair of bodies (used for collision impulses); AddDelayedImpulse queues an impulse
    // (e.g. a hit) to be applied after `delay` seconds.
    virtual float GetEnergy();                                             // 25 0x100305b0
    virtual void GetPointVelocity(float *out, float *r);                   // 26 0x10030610
    virtual float GetPairImpulseFactor(float *, float *, float *, float *);                // 27 0x10030780
    virtual float GetImpulseFactor(float *n, float *r);                    // 28 0x100306c0
    virtual void ApplyImpulse(float *j, float *r);                         // 29 0x10030920
    virtual void AddForce(float *f, float *r);                             // 30 0x10030a10
    virtual sController *AddDelayedImpulse(float *j, float *r, float delay); // 31 0x10030aa0
    virtual void BreakUp(sObject **, int) {}                                         // 0x100043d0 (emitted with Airplane)
    virtual void MoveTo(float *pos, int);                                  // 33 0x10031060
    virtual void SetState(float *pos, SSimMat3 &rot, bool resetMotion, bool resetForces); // 34 0x100304f0
    virtual void ComputeForces(float) {}                                            // 0x1002f190  called at the start of every integration sub-step (dt): derived units add their forces here
    virtual void ToTarget(bool refresh);                                   // 36 0x10030f50
};

// A rigid body sized by the target geometry's bounding box (metres): the box gives the inertia
// (a solid box); GetWetArea (the area seen from a direction within a height band), GetLight and
// GetNoise (noise) are what the AI sensors measure (cmdr_AIFight::Detect, AIFight.cpp).
// vftable 0x10039598; copy ctor 0x100311f0.
class CSimUnit : public CSimUnitBase
{
public:
    float m_vBoxMin[3];                     // +0x10C  box min
    float m_vBoxMax[3];                     // +0x118  box max
    float m_vBoxSize[3];                    // +0x124  box size

    CSimUnit(sRuntimeInstance **list, sObject *owner) : CSimUnitBase(list, owner)
    {
        SimZero(m_vBoxMin);
        SimZero(m_vBoxMax);
        SimZero(m_vBoxSize);
    }
    CSimUnit(CSimUnit &other);
    virtual unsigned int GetClassID();                                     // 0x10030110
    virtual bool IsKindOf(unsigned int id) { return id == SIMUNIT_CLASSID || CSimUnitBase::IsKindOf(id); }
    virtual sRuntimeInstance *Clone();                                     // 0x10030120
    virtual int Init();                                                    // 0x10031270
    virtual float GetWetArea(float *dir, float lo, float hi);              // 37 0x100313f0  box area seen along dir, for the slice of heights lo..hi
    virtual float GetLight(float *dir);               // 38 0x100314c0 (unit_Ship::GetLight calls it)  light falling on the side dir
    virtual float GetNoise() { return 1e-6f; }                                 // 0x10004410 (emitted with Airplane)  the unit's noise (sensors' Noise factor)

    void SetBox(float *box);
};

class CUnit;

// A pointer to an object found below the target, cleared when that object dies (m_Link
// notifies m_p): the game's record of the unit (SimData's CUnit).
struct SSimFound
{
    CUnit    *m_p;                          // +0x00
    CSimLink  m_Link;                       // +0x04

    SSimFound() { m_p = 0; m_Link.m_ppNotify = (void **)&m_p; }
    void Find(sRefTarget *obj);
};

#endif // SIM_SIMUNIT_H
