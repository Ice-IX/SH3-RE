// KernelImpl_Load.h - private declarations of Kernel.dll's Load.cpp (not seen by clients).
// The header-inline helpers it shares with the lights object (TransformPoint, ...) are in
// KernelImpl.h.
#ifndef KERNEL_KERNELIMPL_LOAD_H
#define KERNEL_KERNELIMPL_LOAD_H

#include <d3d9.h>       // the device state below (as KernelImpl_D3D.h, before the engine headers)
#include "KernelImpl.h"

// Rendering-TU state used by the loader (OTLENG_dx.CPP / TEXMGR_dx.CPP; names chosen, not
// exported).
// (types and names match OTLENG's definitions, KernelImpl_D3D.h)
extern IDirect3D9 *pD3D;                    // 0x100775a0
extern D3DDISPLAYMODE DesktopMode;          // 0x10077334
extern D3DPRESENT_PARAMETERS PresentParams; // 0x100685c4
// NullTextureSlot (0x10077ca8) is a function-local static of cEngAnswer::Answer (Load.cpp)

// A texture from file data (CreateTexture, texture data chunk): the one already loaded under
// that path, else a new one; none when the device cannot take the compressed format (12).
// Inlined at both sites in Kernel.dll.
inline sTexture *NewTexture(char *path, char *buf, MatFlag flag, TexFormat tf)
{
    if (tf == 0xc && pD3D->CheckDeviceFormat(0, D3DDEVTYPE_HAL, DesktopMode.Format, D3DUSAGE_DEPTHSTENCIL,
                                             D3DRTYPE_TEXTURE, PresentParams.AutoDepthStencilFormat))
        return 0;
    sTexture *t = Tex.GetTexture(path);
    if (t)
        return t;
    return new(__FILE__, __LINE__) sTexture(path, buf, flag, tf, 0, 0,
                                            (DataFormat)2, (TexType)0, 1, (sRuntimeInstance **)&sTexture::globallist, true);
}

// Transform3D::Init (Math.cpp) as an inline: 1.4b inlines it into sObject::Load.
inline void InitTransform(Transform3D &tr, bool rotation, bool translation)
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

// 3 16-bit indices, copied as a whole
struct sTri16
{
    unsigned short i[3];
};

// sGeometry's untyped buffers as the loader uses them
#define GEO_TEXCOORDS(g)    (*(float (**)[2])&(g)->texCoords)
#define GEO_COLORS(g)       (*(unsigned int **)&(g)->vertexColors)
#define GEO_ORDER(g)        (*(unsigned short **)&(g)->faceOrder)         // face -> sorted position
#define GEO_FLAGS(g)        ((g)->_unk_0xa5)

// sMaterial: the colour of the chunk before the alpha was forced (+0x40)

#include "../Stability/Stability.h"   // stage-2 fixes of Load.cpp
#endif // KERNEL_KERNELIMPL_LOAD_H
