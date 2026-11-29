// KernelImpl_D3D.h - Direct3D 9 state shared by Kernel.dll's D3D TUs (OTLENG_dx.CPP, TEXMGR_dx.CPP,
// tga.cpp, the lights object).  Implementation only: never seen by clients.
//
// Headers: the DirectX 9.0a SDK include directory (E:\tools\dxsdk_2003\Include), used in place
// (build.json).  Its d3dx9.lib is the one Kernel.dll links (kernel.md "DirectX SDK provenance");
// Direct3DCreate9 is called with its D3D_SDK_VERSION, 31 (the December 2004 9.0c headers say 32; D3DSdkVersion.h
// pins 31 for the VS2022 build, whose d3d9.h is the Windows SDK's).
// The variable names are invented (the DLL exports none of them); addresses are the original's.
// Names already used by Object.cpp / Load.cpp (KernelImpl_Object.h, KernelImpl_Load.h) are kept.
#ifndef KERNEL_KERNELIMPL_D3D_H
#define KERNEL_KERNELIMPL_D3D_H

#include <d3d9.h>
#include <d3dx9.h>
#if _MSC_VER >= 1900       // VS2022 only (VC7.1: the 9.0a d3d9.h says 31; a VC7.1 #include takes a $L number)
#include "D3DSdkVersion.h"   // D3D_SDK_VERSION 31, as v2.0 (the Windows SDK d3d9.h says 32)
#endif

#include "KernelImpl.h"

// --- OTLENG_dx.CPP: device and adapter state ---------------------------------------------
extern IDirect3D9            *pD3D;             // 0x100775a0
extern IDirect3DDevice9      *pD3DDevice;       // 0x100775a4
extern D3DPRESENT_PARAMETERS  PresentParams;    // 0x100685c4 (14 dwords, zeroed by Init3DEngine;
                                                // Object.cpp's ScreenWidth/ScreenHeight are its
                                                // BackBufferWidth/Height)
extern D3DDISPLAYMODE         DesktopMode;      // 0x10077334 (.Format = 0x10077340, Load.cpp's
                                                // D3DAdapterFormat)
extern D3DCAPS9               DeviceCaps;       // 0x100773d8
// floor(log2(n)) through the float exponent (0x10010ac0; TEXMGR calls it)
int Log2(int n);
// first depth/stencil format of the bpp's list that the device accepts with target
// (0x10010bc0; LTCG: bpp in eax, rtype in ebx; TEXMGR calls it for render-target textures)
D3DFORMAT FindDepthFormat(int bpp, D3DFORMAT target, bool stencil, D3DRESOURCETYPE rtype);

// --- format tables (Init3DEngine and TEXMGR) ------------------------------------------------
// TexFormats and DataFormatBytes are OTLENG_dx.CPP's (its .rdata block 0x10056488-0x1005681b,
// with ChooseFormat's fallback lists between them); the bit tables are TEXMGR_dx.CPP's.
extern const D3DFORMAT TexFormats[39];               // 0x10056780
extern const unsigned char FormatColorBits[39];      // 0x100568f4
extern const unsigned char FormatStencilBits[39];    // 0x1005691c
extern const unsigned char FormatDepthBits[39];      // 0x10056944
extern const unsigned char FormatAlphaBits[39];      // 0x1005696c
// bytes per pixel of a DataFormat (0x10056488)
extern const int DataFormatBytes[8];

// An sTexture's device objects (sTexture::data, malloc 0x28) and the per-stage cache of
// sTextureManager::MakeActive (TextureStages, 0x100692e0): the sampler states it last set.
struct sTexData
{
    IDirect3DBaseTexture9 *tex;    // +0x00
    IDirect3DTexture9 *depthTex;   // +0x04  render targets: depth texture (TexFormat 0xc: bound instead)
    IDirect3DSurface9 *depthSurf;  // +0x08  its level 0 / the depth-stencil surface
    DWORD minFilter;               // +0x0C  D3DSAMP_MINFILTER
    DWORD mipFilter;               // +0x10  D3DSAMP_MIPFILTER
    DWORD magFilter;               // +0x14  D3DSAMP_MAGFILTER
    DWORD addressU;                // +0x18
    DWORD addressV;                // +0x1C
    float anisotropy;              // +0x20  D3DSAMP_MAXANISOTROPY
    bool  autoMip;                 // +0x24

    sTexData()
    {
        tex = 0; depthTex = 0; depthSurf = 0;
        minFilter = D3DTEXF_POINT; mipFilter = D3DTEXF_NONE; magFilter = D3DTEXF_POINT;
        addressU = D3DTADDRESS_WRAP; addressV = D3DTADDRESS_WRAP;
        anisotropy = 1.0f; autoMip = false;
    }
};
extern sTexData TextureStages[4];                   // 0x100692e0 (TEXMGR .data)
extern IDirect3DSurface9 *pRenderTargetSurface;     // 0x100775f0 (OTLENG; TEXMGR's GrabScreen reads it)

// --- OTLENG part 2 (draw lists, shaders, queries): shared declarations ----------------------
// A geometry's device buffers.  Size 0x44, vftable 0x10056290 (sRefTarget's slots, own dtor
// 0x10010ae0); created by sGeometry/sPointSpriteGeometry::CreateDrawList in the DrawLists chain,
// shared (refcounted) by the batches of one geometry.
struct sDrawList : public sRefTarget
{
    IDirect3DVertexBuffer9 *vb;    // +0x28
    IDirect3DIndexBuffer9  *ib;    // +0x2C
    int          stride;           // +0x30
    unsigned int fvf;              // +0x34
    unsigned int numVertices;      // +0x38
    int         *remap;            // +0x3C  dynamic buffers: face * 4 + corner of each vertex
    unsigned int usage;            // +0x40  D3DUSAGE_* of the buffers
    bool         rebased;          // K-CreateDrawList16: indices relative to each batch's startVertex (more
                                   //   than 65536 vertices; DrawBatch passes startVertex as BaseVertexIndex)

    sDrawList(sRuntimeInstance **list) : sRefTarget(list) { vb = 0; ib = 0; remap = 0; rebased = false; }
    virtual ~sDrawList()
    {
        if (vb) vb->Release();
        if (ib) ib->Release();
        if (remap) EngFree(remap);
    }
};

// One material's range of a draw list (0x1C bytes, EngAlloc'd)
struct sDrawBatch
{
    sDrawList *dl;                 // +0x00
    int  startVertex;              // +0x04  (non-indexed lists: + first primitive)
    int  startIndex;               // +0x08
    int  numVertices;              // +0x0C
    int  primCount;                // +0x10  primitives drawn (SetDrawListRange)
    int  firstIndex;               // +0x14
    int  totalPrims;               // +0x18
};

// sGeometry +0xA0: a count byte, then count packed {material, batch} entries
#pragma pack(push, 1)
struct sDrawListEntry
{
    unsigned char material;
    sDrawBatch   *batch;
};
struct sDrawListHeader
{
    unsigned char  count;
    sDrawListEntry e[1];
};
#pragma pack(pop)

// defined in the first half of OTLENG_dx.CPP (state caches also used by the second)
extern sRuntimeInstance *DrawLists;                 // 0x100775f8
extern IDirect3DVertexBuffer9 *CurStreamSource;     // 0x10077584
extern IDirect3DIndexBuffer9  *CurIndices;          // 0x10077588
extern IDirect3DVertexShader9 *CurVertexShader;     // 0x10077590
extern IDirect3DPixelShader9  *CurPixelShader;      // 0x10077594
extern ID3DXBuffer            *VSCode;              // 0x10077598 assembled vertex program
extern unsigned int VertexProcessing;               // 0x10077310 D3DCREATE_*_VERTEXPROCESSING
extern unsigned int TexCoordIndex[4];               // 0x10077294 per stage (MapTexCoord)
extern unsigned int TexCoordTCI[4];                 // 0x100772b4 D3DTSS_TEXCOORDINDEX value
// data of the second half of OTLENG_dx.CPP used by the first
extern DWORD FVFTexCount[8];                        // 0x1006866c D3DFVF_TEX1..TEX8
extern DWORD FVFTexFormat[3];                       // 0x1006868c D3DFVF_TEXTUREFORMAT2..4
extern float BumpEnv[4][6];                         // 0x10077608 SetBumpEnvParams cache
extern int   MaxMipLevel[4];                        // 0x10077668 SetMaxMipMapLevel cache
void InitRenderStates(bool reset);                  // 0x100177f0 (LTCG: reset in al)

// --- multisample antialiasing (functional build only: build_kernel.py defines KERNEL_MSAA) --------
// The hooks of MultiSample.cpp, on existing lines of OTLENG_dx.CPP / TEXMGR_dx.CPP (their __LINE__ values
// stay).  Each tests MsRequest or MsActive first, so without a SetMultiSampling request nothing is called.
// Without KERNEL_MSAA (ltcgmatch, the hybrid relink) every macro is the original's tokens or nothing.
// The link sits on its whole-program inline budget (kernel.md "Session 2026-11-05", K1.md section 3): the
// hooks' IL alone makes 15 functions in five TUs inline less.  So the functional build compiles
// SetAntiAliasing (exported, called by nothing in the DLL) in the plain object MultiSample.cpp instead
// (OTLENG_dx.CPP has it under #ifndef KERNEL_MSAA, AntiAlias is then not static): its IL leaves the link
// and every function except the hooked ones keeps its code (KERNEL_ASSESSMENT.md section 11).
#ifdef KERNEL_MSAA
extern "C" int MsRequest;                           // the requested sample count (0 = off)
extern "C" int MsActive;                            // the count of the multisampled main target (0 = none)
extern "C" void MS_Frame(void);
extern "C" void MS_BeforeReset(void);
extern "C" void MS_AfterReset(void);
extern "C" void MS_Close(void);
extern "C" IDirect3DSurface9 *MS_MainTarget(void);
extern "C" void MS_QueryBegin(void *q);
extern "C" unsigned int MS_QueryResult(void *q, unsigned int r);
#define MS_PRESENT()            if (MsRequest | MsActive) MS_Frame();   // PresentFrame, before Present (A3-KES-02: also while the target is still active after the request was withdrawn)
#define MS_BEFORE_RESET()       if (MsActive) MS_BeforeReset();     // ResetDevice, before Reset
#define MS_AFTER_RESET()        if (MsRequest) MS_AfterReset();     // ResetDevice, after a successful Reset
#define MS_CLOSE()              if (MsActive) MS_Close();           // Close3DEngine, before the device's Release
#define MS_GRAB_SOURCE(src)     if (MsActive) src = MS_MainTarget(); else   // GrabScreen without a texture target
#define MS_QUERY_BEGIN(q)       if (MsActive) MS_QueryBegin(q);     // sOcclusionQuery::StartCounter
#define MS_QUERY_RESULT(q, r)   (MsActive ? MS_QueryResult(q, r) : (r))   // sOcclusionQuery::Poll
#define MS_STATIC                                                   // AntiAlias (SetAntiAliasing: MultiSample.cpp)
#else
#define MS_PRESENT()
#define MS_BEFORE_RESET()
#define MS_AFTER_RESET()
#define MS_CLOSE()
#define MS_GRAB_SOURCE(src)
#define MS_QUERY_BEGIN(q)
#define MS_QUERY_RESULT(q, r)   (r)
#define MS_STATIC               static
#endif

#include "../Stability/Stability.h"     // the stage-2 fixes
#endif // KERNEL_KERNELIMPL_D3D_H
