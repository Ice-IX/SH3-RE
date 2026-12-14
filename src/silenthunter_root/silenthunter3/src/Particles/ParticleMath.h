// ParticleMath.h -- MatVec and Random, shared by ParticleGenerator.cpp and FastParticleGenerator.cpp.  Both files
// declare them early and include this late, where their definitions stood; ICF keeps FastParticleGenerator's
// out-of-line copies (the addresses below).  Needs Random32 first.
#ifndef PARTICLES_PARTICLEMATH_H
#define PARTICLES_PARTICLEMATH_H

// out = m * v
// FUNCTION: PARTICLES 0x10002070
inline void MatVec(float (&out)[3], float (&m)[3][3], float (&v)[3])
{
    float x = m[0][0] * v[0] + m[0][1] * v[1] + m[0][2] * v[2];
    float y = m[1][0] * v[0] + m[1][1] * v[1] + m[1][2] * v[2];
    float z = m[2][0] * v[0] + m[2][1] * v[1] + m[2][2] * v[2];
    out[2] = z;
    out[0] = x;
    out[1] = y;
}

// a random value in [a, b)
// FUNCTION: PARTICLES 0x100020d0
inline float Random(float a, float b)
{
    if (a >= b)
        return b;
    return (float)(a + (b - a) * (Random32() * (1.0 / 4294967296.0)));
}

#endif
