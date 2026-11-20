// CBCommon.h - declarations shared by the CameraBehavior.act translation units (name not
// attested: it has no __FILE__ and no EngAlloc).  re/docs/camerabehavior.md.
#ifndef CAMERABEHAVIOR_CBCOMMON_H
#define CAMERABEHAVIOR_CBCOMMON_H
#include <string.h>
#include "../../Kernel/Kernel.h"
#include "../../property/property.h"
#include "../../Utils/UtilsInterfaces.h"
// KERNEL_DEFER_OPERATORS (build.json): the client operators of EngOperators.h, except the scalar
// operator delete, which every TU defines at its end (cbo pass, as Particles.act): the ??_G of the
// property classes then head the end phase, as in the original objects (camerabehavior.md).
inline void *__cdecl operator new(unsigned int size) { return EngAlloc(size, 0, 0); }
inline void *__cdecl operator new[](unsigned int size) { return EngAlloc(size, 0, 0); }
KERNEL_API inline void *__cdecl operator new(unsigned int size, char const *file, int line) { return EngAlloc(size, file, line); }
inline void *__cdecl operator new[](unsigned int size, char const *file, int line) { return EngAlloc(size, file, line); }
inline void __cdecl operator delete[](void *p) { EngFree(p); }

#define FLD(type, p, ofs) (*(type *)((char *)(p) + (ofs)))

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
__forceinline void WorldToLocal(Transform3D &local, Transform3D &world, Transform3D &parent)
{
    VectorInverseTransform(local.t, parent, world.t);
    MatrixProductWithTranspose(local.m, world.m, parent.m);
}
void LocalFromWorld(Transform3D &local, Transform3D &world, Transform3D &parent);

// Sends a message to the objects of a hierarchy (utl::FullHSweep::Sweep); bAnswer: return the
// answers (CameraManager.act has the same class).  Its ??_G folds with AxisRotation's 0x100023e0.
struct sMessageSweep : public sVirtual
{
    int m_nMsg; unsigned int m_p1, m_p2; bool m_bAnswer;
    sMessageSweep(int msg, unsigned int p1, unsigned int p2, bool answer) { m_nMsg = msg; m_p1 = p1; m_p2 = p2; m_bAnswer = answer; }
    virtual int Message(int msg, unsigned int p1, unsigned int p2)
    {
        int r = p1 ? ((sVirtual *)p1)->Message(m_nMsg, m_p1, m_p2) : 0;
        return m_bAnswer ? r : 0;
    }
};

// The game camera (CameraManager.act's camera object; class not reconstructed here): IsKindOf
// tests this ID; +0x2A8 embeds the sea, whose vftable slot 17 returns the water height.
#define GAMECAMERA_CLASSID 0x775ABC28
struct CBSea
{
    virtual void v00(); virtual void v01(); virtual void v02(); virtual void v03(); virtual void v04();
    virtual void v05(); virtual void v06(); virtual void v07(); virtual void v08(); virtual void v09();
    virtual void v10(); virtual void v11(); virtual void v12(); virtual void v13(); virtual void v14();
    virtual void v15(); virtual void v16();
    virtual float GetHeight(float x, float z);      // slot 17
};
inline CBSea *CamSea(sObject *cam) { return (CBSea *)((char *)cam + 0x2A8); }

inline float DegToRad(float a) { return 0.017453292f * a; }
inline void SetVector(float *v, float x, float y, float z) { v[0] = x; v[1] = y; v[2] = z; }

#endif // CAMERABEHAVIOR_CBCOMMON_H
