// SimInline.h -- the inline helpers shared by SH3Sim's objects (our names; the original inlines them).  Each file
// includes it where its first own copy stood: every caller follows.  Needs the Sim.cpp declarations
// (SimFindByName, SimWriteFloats / SimReadFloats, CMsgStream), sObject / sRuntimeInstance, EngAlloc and Random32.
#ifndef SH3SIM_SIMINLINE_H
#define SH3SIM_SIMINLINE_H
#include <math.h>

// SimFindByName behind the original's inline null tests (our name).
__forceinline sObject *SimFindNamed(sObject *obj, char *name)
{
    if (obj && name && *name)
        return SimFindByName(obj, name);
    return 0;
}

// SimFindCtl's non-recursive search, inline (Sim.cpp keeps its out-of-line, recursive copy).   // FITTED helper
__forceinline sRuntimeInstance *SimFindCtlHere(sObject *obj, unsigned int id)
{
    if (obj) {
        sRuntimeInstance *c;
        for (c = (sRuntimeInstance *)obj->_unk_0xa0; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
        for (c = obj->controllers; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
    }
    return 0;
}

// The first sub-object or controller of obj of a class (forceinline: inlined twice in the original).   // FITTED helper
__forceinline sRuntimeInstance *SubFind(sObject *obj, unsigned int id)
{
    if (obj) {
        sRuntimeInstance *c;
        for (c = obj->subObjects; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
        for (c = (sRuntimeInstance *)obj->_unk_0xa0; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
        for (c = obj->controllers; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
    }
    return 0;
}

// A copy of a block (0 for none or an empty one).   // FITTED
inline void *SimDupBlock(const void *src, unsigned int size)
{
    if (src && size) {
        void *p = EngAlloc(size, 0, 0);
        memcpy(p, src, size);
        return p;
    }
    return 0;
}

inline void SimSerFloats(CMsgStream *s, float *v, unsigned int n)        // FITTED
{
    if (s->writing)
        SimWriteFloats(s, v, n);
    else
        SimReadFloats(s, v, n);
}

// The angular distance of two angles in [0, pi].   // FITTED
inline float SimAngDist(float d)
{
    if (d < 0)
        d = -d;
    if (d <= 3.1415925f)
        return d;
    return 6.2831850f - d;
}

// Vector helpers on positions (the original addresses the frame's position through a pointer).   // FITTED
inline void SimSub3(float *d, const float *a, const float *b)
{
    d[0] = a[0] - b[0];
    d[1] = a[1] - b[1];
    d[2] = a[2] - b[2];
}

inline void SimMad3(float *d, const float *a, float k, const float *b)
{
    d[0] = a[0] * k + b[0];
    d[1] = a[1] * k + b[1];
    d[2] = a[2] * k + b[2];
}

// A fast square root through the float's exponent.   // FITTED
__forceinline float SimFastSqrt(float x) { *(unsigned int *)&x = (*(unsigned int *)&x >> 1) + 0x1FBC4B00; return x; }

// An exponentially distributed random time (log of a uniform 32-bit value).   // FITTED
__forceinline float SimRandExp() { return 22.18071f - (float)log((float)Random32() + 1.1754944e-38f); }

#endif
