// CBCommon.h - declarations shared by the CameraBehavior.act translation units (name not
// attested: it has no __FILE__ and no EngAlloc).  re/archive/docs/camerabehavior.md.
#ifndef CAMERABEHAVIOR_CBCOMMON_H
#define CAMERABEHAVIOR_CBCOMMON_H
#include <string.h>
#include "../../Kernel/Kernel.h"
#include "../../property/property.h"
#include "../../Utils/UtilsInterfaces.h"


// The exported classes (CFollowPath, CFreeMove, COptical).
#ifdef CAMERABEHAVIOR_EXPORTS
#define CAMERABEHAVIOR_API __declspec(dllexport)
#else
#define CAMERABEHAVIOR_API __declspec(dllimport)
#endif

// out = v * s (AxisRotation.cpp 0x100019b0, called by ElasticPendulum).
void ScaleVector(float *out, float *v, float s);

// out = tr * v (rotation, then translation).  Defined in AxisRender.cpp (0x100010c0) and
// called by FreeMove, ShocksCollision and Springs.
void TransformPoint(float *out, Transform3D *tr, float *v);

// local = world relative to parent.  CameraPositioner::Apply inlines it; the out-of-line copy
// LocalFromWorld (CameraPositioner.cpp, 0x10003990) is called by SubFolow.
inline void WorldToLocal(Transform3D &local, Transform3D &world, Transform3D &parent)
{
    VectorInverseTransform(local.t, parent, world.t);
    MatrixProductWithTranspose(local.m, world.m, parent.m);
}
void LocalFromWorld(Transform3D &local, Transform3D &world, Transform3D &parent);

// Sends a message to the objects of a hierarchy (utl::FullHSweep::Sweep); bAnswer: return the
// answers (CameraManager.act has the same class).  Its ??_G folds with AxisRotation's 0x100023e0.
struct sMessageSweep : public sVirtual
{
    int m_nMsg; uintptr_t m_p1, m_p2; bool m_bAnswer;     // X3: the parameters and the answer may be pointers (pointer-sized)
    sMessageSweep(int msg, uintptr_t p1, uintptr_t p2, bool answer) { m_nMsg = msg; m_p1 = p1; m_p2 = p2; m_bAnswer = answer; }
    virtual intptr_t Message(int msg, uintptr_t p1, uintptr_t p2)
    {
        intptr_t r = p1 ? ((sVirtual *)p1)->Message(m_nMsg, m_p1, m_p2) : 0;
        return m_bAnswer ? r : 0;
    }
};

// The game camera (CameraManager.act's camera object; class not reconstructed here): IsKindOf
// tests this ID; +0x2A8 embeds the sea, whose vftable slot 17 returns the water height.
#define GAMECAMERA_CLASSID 0x775ABC28
#include "../../game/GameSim.h"   // CGameSim (the game root): its sea, m_water (CWaterObject::GetHeight)
inline CWaterObject *CamSea(sObject *cam) { return &((CGameSim *)cam)->m_water; }

inline float DegToRad(float a) { return 0.017453292f * a; }
inline void SetVector(float *v, float x, float y, float z) { v[0] = x; v[1] = y; v[2] = z; }

#endif // CAMERABEHAVIOR_CBCOMMON_H
