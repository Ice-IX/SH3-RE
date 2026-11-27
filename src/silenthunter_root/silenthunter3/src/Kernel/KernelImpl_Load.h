// KernelImpl_Load.h - private declarations of Kernel.dll's Load.cpp (not seen by clients).
// The header-inline helpers it shares with the lights object (TransformPoint, ...) are in
// KernelImpl.h.
#ifndef KERNEL_KERNELIMPL_LOAD_H
#define KERNEL_KERNELIMPL_LOAD_H

#include "KernelImpl.h"

// Rendering-TU state used by the loader (OTLENG_dx.CPP / TEXMGR_dx.CPP; names chosen, not
// exported).
// (types and names match OTLENG's definitions, KernelImpl_D3D.h; d3d9.h is not included here)
extern struct IDirect3D9 *pD3D;             // 0x100775a0
extern struct _D3DDISPLAYMODE DesktopMode;  // 0x10077334
extern struct _D3DPRESENT_PARAMETERS_ PresentParams;   // 0x100685c4
#define D3DAdapterFormat    (((unsigned int *)&DesktopMode)[3])     // .Format (0x10077340)
#define D3DCompressedFormat (((unsigned int *)&PresentParams)[10])  // .AutoDepthStencilFormat (0x100685ec)
// NullTextureSlot (0x10077ca8) is a function-local static of cEngAnswer::Answer (Load.cpp)

// IDirect3D9::CheckDeviceFormat (vtable +0x28)
typedef long (__stdcall *D3DCheckFormatFn)(void *, unsigned int, unsigned int, unsigned int,
                                           unsigned int, unsigned int, unsigned int);
#define D3D_CHECKFORMAT(a, t, af, u, r, f) \
    ((D3DCheckFormatFn)((*(void ***)pD3D)[0x28 / 4]))(pD3D, a, t, af, u, r, f)

// A texture from file data (CreateTexture, texture data chunk): the one already loaded under
// that path, else a new one; none when the device cannot take the compressed format (12).
// Inlined at both sites in Kernel.dll.
// FITTED: __forceinline steers register allocation (t in esi via the return join); plain inline is not inlined by our LTCG
__forceinline sTexture *NewTexture(char *path, char *buf, MatFlag flag, TexFormat tf)
{
    if (tf == 0xc && D3D_CHECKFORMAT(0, 1, D3DAdapterFormat, 2, 3, D3DCompressedFormat))
        return 0;
    sTexture *t = Tex.GetTexture(path);
    if (t)
        return t;
    return new(__FILE__, __LINE__) sTexture(path, buf, flag, tf, 0, 0,
                                            (DataFormat)2, (TexType)0, 1, (sRuntimeInstance **)&sTexture::globallist, true);
}

// Transform3D::Init (Math.cpp), which LTCG inlined into sObject::Load in Kernel.dll.  Our link
// keeps that call out of line (LTCG's global inlining budget: it inlines it only in smaller
// links), so the loader carries the same body as a forced inline.  Folding the constant
// arguments is what keeps the identity loop rolled, as in the original (a plain loop is
// fully unrolled by cl).
// FITTED: stands in for Transform3D::Init, which the original LTCG inlined under its whole-link budget (ours keeps the call)
__forceinline void InitTransform(Transform3D &tr, bool rotation, bool translation)
{
    if (rotation) {
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 3; j++)
                tr.m[i][j] = i == j ? 1.0f : 0.0f;
    }
    if (translation)
        tr.t[0] = tr.t[1] = tr.t[2] = 0.0f;
}

// sObject: render controllers (sAutoList chain, +0xA0)
#define OBJ_RCLIST(o)       (*(sRuntimeInstance **)&((sObject *)(o))->_unk_0xa0)

// 3 16-bit indices, copied as a whole
struct sTri16
{
    unsigned short i[3];
};

// sGeometry fields Kernel.h leaves anonymous
#define GEO_TEXIDX(g, k)    (((unsigned short (**)[3])&(g)->_unk_0x48)[k])   // 4 index sets, 6 bytes per face
#define GEO_TEXCOORDS(g)    (*(float (**)[2])&(g)->texCoords)
#define GEO_COLORS(g)       (*(unsigned int **)&(g)->_unk_0x64)
#define GEO_ORDER(g)        (*(unsigned short **)&(g)->_unk_0x6c)         // face -> sorted position
#define GEO_STRIPS(g)       (*(unsigned char **)&(g)->_unk_0x9c)
#define GEO_FLAGS(g)        ((g)->_unk_0xa5)

// sMaterial: the colour of the chunk before the alpha was forced (+0x40)
#define MAT_SRCCOLOR(m)     (*(unsigned int *)((char *)(m) + 0x40))

#include "../Stability/Stability.h"   // stage-2 fixes of Load.cpp (here: Load.cpp has no free line and passes __LINE__)
#endif // KERNEL_KERNELIMPL_LOAD_H
