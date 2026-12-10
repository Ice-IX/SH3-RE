// SimClampXform.h -- SimClamp1 and SimXform (out = T * v), shared by SH3Sim/Cannon.cpp, SH3Sim/SubTorpedoSys.cpp,
// SH3Sim/Submarine.cpp, SH3Sim/Torpedo.cpp.  Each file includes it where its own first copy stood (every call follows).
// Needs Transform3D (Kernel.h) first.
#ifndef SH3SIM_SIMCLAMPXFORM_H
#define SH3SIM_SIMCLAMPXFORM_H

__forceinline float SimClamp1(float x) { return x < -1.0f ? -1.0f : (x > 1.0f ? 1.0f : x); }
inline void SimXform(float *out, Transform3D &T, float *v)
{
    float a = T.m[0][0] * v[0] + T.m[0][1] * v[1] + T.m[0][2] * v[2] + T.t[0];
    float b = T.m[1][0] * v[0] + T.m[1][1] * v[1] + T.m[1][2] * v[2] + T.t[1];
    out[2] = T.m[2][0] * v[0] + T.m[2][1] * v[1] + T.m[2][2] * v[2] + T.t[2];
    out[0] = a;
    out[1] = b;
}

#endif
