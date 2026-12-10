// Vec3Inline.h -- float[3] vector helpers, shared by BezierWaypoint/BezierWaypoint.cpp, Kernel/Object.cpp,
// LipsSync/EyeBall.cpp, Particles/FastParticleGenerator.cpp, Particles/ParticleGenerator.cpp, SH3Sound/SHSound.cpp.
// Each file includes it where its own first copy stood (every call follows).  Needs Transform3D (Kernel.h) for
// TransformPoint first.
#ifndef KERNEL_VEC3INLINE_H
#define KERNEL_VEC3INLINE_H

inline void VecCopy(float (&d)[3], float (&s)[3]) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; }
inline void VecAdd(float (&o)[3], float (&a)[3], float (&b)[3]) { o[0] = a[0] + b[0]; o[1] = a[1] + b[1]; o[2] = a[2] + b[2]; }
inline void VecScale(float (&v)[3], float s) { v[0] *= s; v[1] *= s; v[2] *= s; }
inline void VectorSub(float (&d)[3], float (&a)[3], float (&b)[3]) { d[0] = a[0] - b[0]; d[1] = a[1] - b[1]; d[2] = a[2] - b[2]; }
inline void TransformPoint(float *out, Transform3D &t, float *v)
{
    float x = t.m[0][2] * v[2] + t.m[0][1] * v[1] + t.m[0][0] * v[0] + t.t[0];
    float y = t.m[1][2] * v[2] + t.m[1][0] * v[0] + t.m[1][1] * v[1] + t.t[1];
    out[2] = t.m[2][2] * v[2] + t.m[2][0] * v[0] + t.m[2][1] * v[1] + t.t[2];
    out[0] = x;
    out[1] = y;
}

#endif
