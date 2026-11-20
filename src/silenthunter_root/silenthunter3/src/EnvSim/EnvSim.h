// EnvSim.h - common includes of the EnvSim.act TUs (name not attested; the TUs' own headers
// are attested as e:\ubi_projects\silenthunter_root\silenthunter3\src\envsim\<Class>.h).
#ifndef ENVSIM_ENVSIM_H
#define ENVSIM_ENVSIM_H
#include "../Kernel/Kernel.h"
#include "../property/property.h"

#define GAMEROOT_CLASSID 0x775ABC28     // the game's scene root (game/scene.h)

// out = tr * v (0x10003630, called by Float and GeneratorControl; cdecl, a COMDAT).  /Ob1 calls it
// out of line, emitted ahead of the first TU that uses it (Float.cpp).  Name and home not attested.
__declspec(noinline) inline void VectorTransform(float (&out)[3], Transform3D &tr, float (&v)[3]) // FITTED: noinline device
{
    float x = tr.m[0][0] * v[0] + tr.m[0][1] * v[1] + tr.m[0][2] * v[2] + tr.t[0];
    float y = tr.m[1][0] * v[0] + tr.m[1][1] * v[1] + tr.m[1][2] * v[2] + tr.t[1];
    float z = tr.m[2][0] * v[0] + tr.m[2][1] * v[1] + tr.m[2][2] * v[2] + tr.t[2];
    out[2] = z;
    out[0] = x;
    out[1] = y;
}
#endif
