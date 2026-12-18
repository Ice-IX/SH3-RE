// KernelImpl_Object.h - private declarations of Kernel.dll's scene-graph TU (Object.cpp).
//
// (The members are Kernel.h's.)
#ifndef KERNEL_KERNELIMPL_OBJECT_H
#define KERNEL_KERNELIMPL_OBJECT_H

#include <d3d9.h>       // the device state below (as KernelImpl_D3D.h, before the engine headers)
#include "KernelImpl.h"


// sObject
#define OBJ_FLAGS(o)    ((o)->objFlags)                // 8: remove from parent, 0x10: and delete

// A visible-sector record (0x8 bytes), sSector::visibleSectors chain.  Its ctor
// sVisSector(sSector *, sVisSector **) is a header inline (0x10002600).
struct sVisSectorRec
{
    sSector       *sector;
    sVisSectorRec *next;

    sVisSectorRec(sSector *s, sVisSectorRec **list) { sector = s; next = *list; *list = this; }
};

// sGeometry's bounding box (+0x70, copied as a whole)
struct sBox
{
    float bmin[3];
    float bmax[3];
};

#include "RayTracing.h"   // sRayTracingParams (sObject::rtp)

// r = m * v (math TU, 0x1000a250; global, not exported)
void VectorRotate(float (&r)[3], float (&m)[3][3], float (&v)[3]);

// sCamera::pool / bp are arrays in the DLL (float pool[10000], float *bp[1000]; Kernel.h's
// DLL view, defined in Object.cpp); the client view declares pointers (same decorated name).
#define CAM_POOL    ((float *)&sCamera::pool)
#define CAM_BP      ((float **)&sCamera::bp)
// A block of the pool (SortObject): x86 as 1.4b, [0] the object, [1] z, [2] the material, [3..14] a bitmap's 12
// parameters.  x64 (X3): a pointer takes two floats, so [0..1] the object, [2..3] the material, [4] z, [5..16] the
// parameters.  CAM_PAR(b, i) takes 1.4b's index i (3..14).
#define CAM_HDR         ENG_X64_OR_X86(5, 3)
#define CAM_Z(b)        ((b)[ENG_X64_OR_X86(4, 1)])
#define CAM_OBJ(b)      (*(sObject **)(b))
#define CAM_MAT(b)      (*(sMaterial **)((b) + 2))
#define CAM_PAR(b, i)   ((b)[CAM_HDR - 3 + (i)])

// Rendering-TU state used here (OTLENG_dx.CPP; names chosen, not exported).
// (types and names match OTLENG's definitions, KernelImpl_D3D.h)
extern IDirect3DDevice9 *pD3DDevice;       // 0x100775a4
extern unsigned char bZWriteEnabled;       // 0x10068618 cached D3DRS_ZWRITEENABLE
extern int nCullMode;                      // 0x10068614 cached D3DRS_CULLMODE
extern D3DPRESENT_PARAMETERS PresentParams;   // 0x100685c4
#define ScreenWidth  ((int)PresentParams.BackBufferWidth)     // back buffer size
#define ScreenHeight ((int)PresentParams.BackBufferHeight)
extern signed char cPendingFlush;          // 0x100775dd
extern unsigned char bNoFlush;             // 0x10077292
extern signed char nActiveStages;          // 0x10077290 (signed: DrawPrimitive's movsx) texture stages the batch uses
// The built-in font (rendering TU's .data, after sMaterial::PSMode and the engine banner):
// 180 rows of 32 pixels (0x10068178) and the x position of each glyph in its texture row
// (0x10068448, indexed by character - 0x20; a row restarts where the value drops).
extern unsigned int FontBits[180];
extern unsigned char FontX[];
void FlushPrimitives();                    // 0x10011bc0
// sLightSlot / LightSlots: KernelImpl.h


// The material last activated (ActivateMaterial; defined in the rendering TU, not exported).
extern sMaterial *ActiveMaterial;

// ---------------------------------------------------------------------------
// Header inline helper with an out-of-line copy in this object: 0x1000c5e0.  The shared ones
// (VectorCopy, ComposeTransform, RelativeTransform, TransformPoint) are in KernelImpl.h.
// ---------------------------------------------------------------------------
// d = a + b (always inlined; sGeometry::ComputeNormals)
inline void VectorAdd(float (&d)[3], float (&a)[3], float (&b)[3])
{
    d[0] = a[0] + b[0];
    d[1] = a[1] + b[1];
    d[2] = a[2] + b[2];
}

// d = p + s * v: the point at distance s along a ray (0x1000c5e0).
inline void VectorMulAdd(float (&d)[3], float (&p)[3], float s, float (&v)[3])
{
    d[0] = s * v[0] + p[0];
    d[1] = s * v[1] + p[1];
    d[2] = s * v[2] + p[2];
}

#endif // KERNEL_KERNELIMPL_OBJECT_H
