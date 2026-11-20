// utlObject.h - part of the public interface of Utils.dll (see Utils.h).
#ifndef UTILS_UTLOBJECT_H
#define UTILS_UTLOBJECT_H

#include "UtilsDefs.h"

namespace utl {

// Member-level export: the export table has no implicit member (operator=) of FullHSweep.
struct FullHSweep
{
    static UTILS_API sRuntimeInstance *__cdecl Sweep(sObject *root, sVirtual *finder, unsigned int flags, int depth);
};

UTILS_API sController *__cdecl FindCtl(sObject *obj, unsigned int classID, bool recursive);
UTILS_API sObject *__cdecl FindSubObjectByName(sObject *obj, char *name);
UTILS_API sObject *__cdecl FindSubObjectByInstance(sObject *obj, unsigned int);
UTILS_API void __cdecl FadeObject(sObject *obj, float);
UTILS_API sObject *__cdecl CloneObject(sObject *src, sObject *parent, float (*pos)[3]);
UTILS_API bool __cdecl Solve3x3System(float (&m)[3][3], float (&b)[3], float (&x)[3]);
UTILS_API float __cdecl GetDistance(float (&)[3], float (&)[3], float (&)[3], float (&)[3], float (*)[3]);
UTILS_API float __cdecl GetDistance(float (&)[3], float (&)[3], float (&)[3], float (&)[3], float (&)[3], float (&)[3], Quat *);
UTILS_API bool __cdecl IntersectBBwithBB(Transform3D &, float (&)[2][3], Transform3D &, float (&)[2][3]);
UTILS_API bool __cdecl IntersectSphereWithBB(float (&)[3], float, float (&)[2][3], float (&)[3]);
UTILS_API bool __cdecl IntersectSphereMesh(sGeometry *, Quat &, float (&)[3], float (&)[3], float &);
UTILS_API void __cdecl ComputeBoundingSphere(sObject *, float (&)[3], float &);
UTILS_API void __cdecl ComputeBoundingBox(sObject *, float (&)[2][3]);

} // namespace utl

#endif // UTILS_UTLOBJECT_H
