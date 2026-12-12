// RayTracing.h - sObject::rtp's type, the ray of sObject::RayIntersect / sCamera::Pick (Kernel.dll,
// .data 0x100771d0).  Kernel.h only declares it; Kernel's Object.cpp and the clients that fill the ray
// (SH3Collisions' manager, static objects and terrain collider) include this definition.
#ifndef KERNEL_RAYTRACING_H
#define KERNEL_RAYTRACING_H
#include "Kernel.h"

// Not exported from the DLL (a dllexport struct would emit sRayTracingParams::operator= in Object);
// the clients declare it KERNEL_API, as Kernel.h does (sObject::rtp is a dll-interface member).
#ifndef KERNEL_EXPORTS
struct KERNEL_API sRayTracingParams
#else
struct sRayTracingParams
#endif
{
    bool (__cdecl *filter)(sObject *);     // +0x00
    float   org[3];                        // +0x04
    float   dir[3];                        // +0x10
    float   tmin;                          // +0x1C
    float   tmax;                          // +0x20
    sObject *hit;                          // +0x24
};

#endif // KERNEL_RAYTRACING_H
