// KernelImpl.h - implementation-only declarations of Kernel.dll (not seen by clients).
//
// Kernel.h is the public header; compiled with KERNEL_EXPORTS it is the DLL's view, with the
// header-inline bodies the original emitted in its first object.  What lives here was never
// exported: sBind (late binding records), the binding hash table and the allocator globals.
#ifndef KERNEL_KERNELIMPL_H
#define KERNEL_KERNELIMPL_H

#include "Kernel.h"

// A pending reference by ID: sRuntimeInstance::Bind() records one, SolveLateBindings()
// resolves it.  Size 0x2C (EngAlloc'd in Bind); vftable 0x1005681c; it keeps the inherited
// sRuntimeInstance class ID (4).  Its scalar/vector deleting dtor is 0x10007440 (emitted in
// the Load.cpp TU, the first object that needs it after LTCG inlined Bind there).
struct sBind : public sRuntimeInstance
{
    sRuntimeInstance  *owner;       // +0x18  the instance that asked (key of the hash entry, with target)
    sRuntimeInstance **target;      // +0x1C  where the resolved pointer is written
    sRuntimeInstance **list;        // +0x20  list to search (FindByID), 0: GlobalFind
    int                user;        // +0x24
    void (__cdecl *callback)(sBind *);   // +0x28

    sBind(unsigned int *id) : sRuntimeInstance((sRuntimeInstance **)&sRuntimeInstance::bindlist)
    {
        ID[0] = id[0];
        ID[1] = id[1];
    }
};

// The lights object's light-state table (0x100776a0; its dynamic initializer 0x100069c0 is the
// first one of the image).  Used by Object.cpp (sCamera::UpdateLights) and Load.cpp.
struct sLightSlot
{
    int     index;                         // D3D light index; 8: the ambient light
    sLight *light;
    int     frame;                         // frame of the last position/direction update
    bool    enabled;

    sLightSlot() { index = 0; frame = 0; light = 0; enabled = true; }
};
// 8 device lights + the ambient slot, and the device lights in least-recently-used order.
// Its ctor 0x100069c0 (LTCG: this in eax; the slot ctors unrolled) is called by the first
// dynamic initializer of the image (0x10047930).
struct sLightTable
{
    sLightSlot  slot[9];                   // +0x00
    signed char order[8];                  // +0x90  order[0]: the light to reuse next
};
extern sLightTable LightTable;             // 0x100776a0
#define LightSlots (LightTable.slot)
void __stdcall ResetLightSlots(sLightTable *t);   // 0x10006b60 (lights object)
// The light-state code of the lights object (OTLENG's sCamera::LowRender calls it).
// 0x10006c80, LTCG: l in ecx, on in al.
void __stdcall ActivateLight(sLight *l, bool on, sLightTable *t, Transform3D *tr, int frame);

// ---------------------------------------------------------------------------
// Header inline helpers of the original (not exported).  The first object emits the
// out-of-line copies right after Transform3D's inlines, with LTCG register conventions:
// TransformPoint 0x10001120, ComposeTransform 0x10001180, RelativeTransform 0x100011f0
// (VectorCopy is always inlined).  Here they follow Kernel.h, so a scratch link emits them
// after the other header inlines; only their placement differs.
// ---------------------------------------------------------------------------

// a vector copied as a whole
struct sVec3
{
    float v[3];
};

inline void VectorCopy(float (&d)[3], float (&s)[3])
{
    *(sVec3 *)d = *(sVec3 *)s;
}

// float -> int for 0 <= f < 2^23 (mantissa of f + 2^23)
inline unsigned int FastFtoi(float f)
{
    f += 8388608.0f;
    return *(unsigned int *)&f & 0x7fffff;
}

// out = tr applied to the point v (0x10001120, LTCG convention eax = tr, ecx = v, edx = out;
// inlined into the lights' Affect tests).
// defined in Kernel.cpp (the first object, 0x10001120).  noinline: our LTCG would otherwise
// inline it into LowRender cross-module (LowRender 80% -> 23%); the original kept the call.
__declspec(noinline) void TransformPoint(Transform3D &tr, float (&v)[3], float (&out)[3]);

// out = local in the frame of parent (0x10001180)
#ifdef KERNEL_K1_ACTION_ORDER
// The functional build (build_kernel.py; KERNEL_ASSESSMENT.md section 13): the rows as a loop.  cl 13.10
// sorts the operands of `+` chains by temp-number keys, not by spelling; this form makes our LTCG emit the
// original's out-of-line copy 0x10001180 instruction for instruction (each row (m[i][1]*t1 + m[i][2]*t2)
// + m[i][0]*t0 + t[i]), where the statement form below sums rows y / z as (m[i][1]*t1 + m[i][0]*t0) +
// m[i][2]*t2.  In that build no function inlines ComposeTransform (sTransform3DController::Action calls
// ActionComposeOriginal), and every other function's code is unchanged (kmsaa/fncmp.py).  The byte-level
// tools keep the statement form: its inline copies in sTransform3DController::Action are closer to the
// original's (ltcgmatch 28 byte diffs against 36 with the loop).
inline void ComposeTransform(Transform3D &out, Transform3D &local, Transform3D &parent)
{
    float t[3];
    for (int i = 0; i < 3; i++) {
        float *r = parent.m[i];
        t[i] = r[0] * local.t[0] + r[1] * local.t[1] + r[2] * local.t[2] + parent.t[i];
    }
    out.t[2] = t[2];
    out.t[0] = t[0];
    out.t[1] = t[1];
    MatrixProduct(out.m, local.m, parent.m);
}
#else
inline void ComposeTransform(Transform3D &out, Transform3D &local, Transform3D &parent)
{
    float x = parent.m[0][2] * local.t[2] + parent.m[0][1] * local.t[1] + local.t[0] * parent.m[0][0] + parent.t[0];
    float y = parent.m[1][1] * local.t[1] + parent.m[1][0] * local.t[0] + parent.m[1][2] * local.t[2] + parent.t[1];
    out.t[2] = parent.m[2][1] * local.t[1] + parent.m[2][0] * local.t[0] + parent.m[2][2] * local.t[2] + parent.t[2];
    out.t[0] = x;
    out.t[1] = y;
    MatrixProduct(out.m, local.m, parent.m);
}
#endif

// out = world relative to parent (0x100011f0)
inline void RelativeTransform(Transform3D &out, Transform3D &world, Transform3D &parent)
{
    float d[3];
    d[0] = world.t[0] - parent.t[0];
    d[1] = world.t[1] - parent.t[1];
    d[2] = world.t[2] - parent.t[2];
    out.t[0] = d[0] * parent.m[0][0] + d[1] * parent.m[1][0] + d[2] * parent.m[2][0];
    out.t[1] = d[0] * parent.m[0][1] + d[1] * parent.m[1][1] + d[2] * parent.m[2][1];
    out.t[2] = d[0] * parent.m[0][2] + d[1] * parent.m[1][2] + d[2] * parent.m[2][2];
    MatrixProductWithTranspose(out.m, world.m, parent.m);
}


// Stage-2 fixes (Stability/Stability.h): included only in the fixed build.  Even an empty #include changes the
// LTCG (/GL) intermediate code of the TU, which the byte-level relink is sensitive to (test_relink_kernel symdiff);
// the reference build gets the no-op macros here instead.
#ifdef STAB_ENABLED
#include "../Stability/Stability.h"
#elif !defined(STAB_RET)
#define STAB_RET(cond)
#define STAB_RETV(cond, v)
#define STAB_DO(stmt)
#define STAB_ORIG(stmt)         stmt;
#define STAB_SEL(fixed, orig)   orig
#endif
#endif // KERNEL_KERNELIMPL_H
