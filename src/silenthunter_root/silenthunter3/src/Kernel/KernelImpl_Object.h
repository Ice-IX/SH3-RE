// KernelImpl_Object.h - private declarations of Kernel.dll's scene-graph TU (Object.cpp).
//
// Kernel.h keeps the client layout of sObject/sGeometry/sMaterial; the fields it leaves
// anonymous (_unk_*/_pad_*) are reached here through FLD(), with the meaning noted.
#ifndef KERNEL_KERNELIMPL_OBJECT_H
#define KERNEL_KERNELIMPL_OBJECT_H

#include "KernelImpl.h"

// Field at a byte offset of `this` (for members Kernel.h leaves anonymous).
#define FLD(type, off)      (*(type *)((char *)this + (off)))
#define FLDP(p, type, off)  (*(type *)((char *)(p) + (off)))

// sObject
#define OBJ_RCL(o)      FLDP(o, sController *, 0xA0)   // render controllers (sAutoList chain)
#define OBJ_SECTOR(o)   FLDP(o, sSector *, 0xA4)       // current sector (ComputeCurrentSector)
#define OBJ_FLAGS(o)    ((o)->_unk_0xae)                // 8: remove from parent, 0x10: and delete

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

// sObject::rtp: the ray of sObject::RayIntersect / sCamera::Pick (0x100771d0).  Not exported:
// the DLL has no sRayTracingParams::operator= (a dllexport struct would emit one in Object).
struct sRayTracingParams
{
    bool (__cdecl *filter)(sObject *);     // +0x00
    float   org[3];                        // +0x04
    float   dir[3];                        // +0x10
    float   tmin;                          // +0x1C
    float   tmax;                          // +0x20
    sObject *hit;                          // +0x24
};

// r = m * v (math TU, 0x1000a250; global, not exported)
void VectorRotate(float (&r)[3], float (&m)[3][3], float (&v)[3]);

// sCamera fields Kernel.h leaves anonymous
#define CAM_LIGHTS(c)       (&FLDP(c, sLight *, 0x10C))   // lights affecting the view (20)
#define CAM_NLIGHTS(c)      FLDP(c, int, 0x15C)
#define CAM_LIGHTSTATE(c)   FLDP(c, unsigned int, 0x1D4)   // sCamera::dLightState when updated

// sCamera::pool / bp are arrays in the DLL (float pool[10000], float *bp[1000]; Kernel.h's
// DLL view, defined in Object.cpp); the client view declares pointers (same decorated name).
#define CAM_POOL    ((float *)&sCamera::pool)
#define CAM_BP      ((float **)&sCamera::bp)

// Rendering-TU state used here (OTLENG_dx.CPP; names chosen, not exported).
// (types and names match OTLENG's definitions, KernelImpl_D3D.h; d3d9.h is not included here)
extern struct IDirect3DDevice9 *pD3DDevice;  // 0x100775a4
extern unsigned char bZWriteEnabled;       // 0x10068618 cached D3DRS_ZWRITEENABLE
extern int nCullMode;                      // 0x10068614 cached D3DRS_CULLMODE
extern struct _D3DPRESENT_PARAMETERS_ PresentParams;   // 0x100685c4
#define ScreenWidth  (((int *)&PresentParams)[0])     // back buffer size
#define ScreenHeight (((int *)&PresentParams)[1])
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

// IDirect3DDevice9 calls by vtable offset (SetRenderState +0xE4, LightEnable +0xD4)
typedef long (__stdcall *D3DDevFn2)(void *, unsigned int, unsigned int);
#define D3DDEV_CALL(off, a, b) ((D3DDevFn2)((*(void ***)pD3DDevice)[(off) / 4]))(pD3DDevice, a, b)

// The material last activated (ActivateMaterial; defined in the rendering TU, not exported).
extern sMaterial *ActiveMaterial;

// ---------------------------------------------------------------------------
// Header inline helper of the original emitted by this object (LTCG register convention):
// 0x1000c5e0.  The shared ones (VectorCopy, ComposeTransform, RelativeTransform,
// TransformPoint) are in KernelImpl.h.
// ---------------------------------------------------------------------------
// d = a + b (always inlined; sGeometry::ComputeNormals)
inline void VectorAdd(float (&d)[3], float (&a)[3], float (&b)[3])
{
    d[0] = a[0] + b[0];
    d[1] = a[1] + b[1];
    d[2] = a[2] + b[2];
}

// d = p + s * v: the point at distance s along a ray (0x1000c5e0).  This parameter order
// gives the original's LTCG registers: d in edx, p in ecx, v in eax, s on the stack.
inline void VectorMulAdd(float (&d)[3], float (&p)[3], float s, float (&v)[3])
{
    d[0] = s * v[0] + p[0];
    d[1] = s * v[1] + p[1];
    d[2] = s * v[2] + p[2];
}

#endif // KERNEL_KERNELIMPL_OBJECT_H
