// MultiSample.cpp - multisample antialiasing (MSAA) for the functional Kernel.dll (re/tools/build_kernel.py
// defines KERNEL_MSAA; design: docs/modernization/RESOLUTION_DESIGN.md "Antialiasing", verification:
// docs/dll-rebuild/KERNEL_ASSESSMENT.md section 11).  Not part of the original DLL.
//
// Design: the swap chain stays exactly as Init3DEngine creates it (COPY, lockable back buffer, the Present
// rectangles, PresentParams untouched).  The game renders into a multisampled render target of the back
// buffer's size and format, with a multisampled depth-stencil surface of the auto depth format; before each
// Present the target is resolved into the back buffer (StretchRect, same size, no filter).  So Present,
// the screenshot read-back (GetScreenPixels locks the back buffer after Present), the contents a COPY swap
// keeps between frames (the target keeps them too) and every PresentParams reader (GetViewport, the 2D
// mapping, render-target passes) behave as without antialiasing.  The render-target passes
// (sCamera::SetRenderTarget) save GetRenderTarget / GetDepthStencilSurface, which are then this target and
// this depth surface, put their own non-multisampled depth surface with their texture, and restore ours:
// a multisampled depth surface never meets a texture target.  GrabScreen copies from this target (a
// same-size StretchRect from a multisampled source is a resolve).  Occlusion queries are counted
// on the plain back buffer (MS_QueryBegin), where one pixel is one count on every driver.
//
// It is a plain (non-/GL) object, like ActionOrder.cpp: no IL in the LTCG link (the link sits on its
// whole-program inline budget) and no Kernel.h (the exported classes' inline members would be emitted).
// The /GL TUs reach it through the KERNEL_MSAA hooks of KernelImpl_D3D.h, each behind a test of MsRequest or
// MsActive, so with no request (sh3.exe without AntiAliasing, every other client) no hook calls anything.
// To keep the budget, the original's SetAntiAliasing is compiled here too (below), and nothing but the
// LTCG-internal state the hooks need is referenced from here (not bInScene: a reference from a native
// object changes LTCG's code for InitRenderStates, which stores it).
#include <windows.h>
#include <d3d9.h>
#if _MSC_VER >= 1900       // VS2022 only (VC7.1: the 9.0a d3d9.h says 31; a VC7.1 #include takes a $L number)
#include "D3DSdkVersion.h"   // D3D_SDK_VERSION 31, as v2.0 (the Windows SDK d3d9.h says 32)
#endif
#include <stdio.h>
#include "MultiSample.h"
#include "MultiSampleCalc.h"

// Kernel's device state (OTLENG_dx.CPP, TEXMGR_dx.CPP)
extern IDirect3D9 *pD3D;
extern IDirect3DDevice9 *pD3DDevice;
extern D3DPRESENT_PARAMETERS PresentParams;
extern IDirect3DSurface9 *pRenderTargetSurface;
extern void (__cdecl *WriteMessage)(char *);

extern "C" {
int MsRequest = 0;      // SetMultiSampling: the requested count (0 = off); the hooks test it
int MsActive = 0;       // the count of the multisampled main target in use (0 = none); the hooks test it
}

static int MsQualityReq = 0;
static int MsQuality = 0;
static int MsStatus = KERNEL_MS_OFF;
static bool MsGaveUp = false;           // creation failed / unsupported: no retry until the next reset
static IDirect3DSurface9 *MsTarget = 0; // the multisampled render target
static IDirect3DSurface9 *MsDepth = 0;  // its depth-stencil surface (0 without an auto depth buffer)
static IDirect3DSurface9 *MsAutoDepth = 0;  // the device's own depth surface, put back at reset / close
static bool QueryRedirected = false;    // an occlusion query draws into the back buffer (MS_QueryBegin)
static D3DVIEWPORT9 QueryViewport;      // the viewport to put back with MsTarget
static int MsLastLogged = -1;

static void Message(const char *text)
{
    if (WriteMessage)
        WriteMessage((char *)text);
}

// ------------------------------------------------------------------------------- exports
extern "C" __declspec(dllexport) int __cdecl SetMultiSampling(int samples, int quality)
{
    MsRequest = ms::NormalizeRequest(samples);
    MsQualityReq = quality < 0 ? 0 : quality;
    MsGaveUp = false;
    if (!MsActive)
        MsStatus = MsRequest ? KERNEL_MS_PENDING : KERNEL_MS_OFF;
    return MsRequest;
}

extern "C" __declspec(dllexport) int __cdecl GetMultiSampling(int *quality, int *status, int *queryScale)
{
    if (quality)
        *quality = MsActive ? MsQuality : 0;
    if (status)
        *status = MsStatus;
    if (queryScale)
        *queryScale = 1;                // always pixels (MS_QueryBegin)
    return MsActive;
}

// ------------------------------------------------------------------------------- selection
struct MsFormats
{
    D3DFORMAT target, depth;
    BOOL windowed, hasDepth;
    DWORD levelsTarget, levelsDepth;
};

static bool Supported(int n, void *ctx)
{
    MsFormats *f = (MsFormats *)ctx;
    f->levelsTarget = f->levelsDepth = 0;
    if (pD3D->CheckDeviceMultiSampleType(0, D3DDEVTYPE_HAL, f->target, f->windowed, (D3DMULTISAMPLE_TYPE)n,
                                         &f->levelsTarget) != D3D_OK)
        return false;
    if (!f->hasDepth) {
        f->levelsDepth = f->levelsTarget;
        return true;
    }
    return pD3D->CheckDeviceMultiSampleType(0, D3DDEVTYPE_HAL, f->depth, f->windowed, (D3DMULTISAMPLE_TYPE)n,
                                            &f->levelsDepth) == D3D_OK;
}

static void Release(IDirect3DSurface9 *&s)
{
    if (s)
        s->Release();
    s = 0;
}

// ------------------------------------------------------------------------------- the main target
static void Log(const char *what, int n, int detail)
{
    // (static, not a local buffer: a /GS-protected function here would pull the CRT's security cookie in
    // earlier and move the .data layout of the LTCG objects behind it)
    static char text[200];
    sprintf(text, "Kernel multisampling: %s (requested %d, samples %d, quality %d, %d)", what,
            MsRequest, n, MsQuality, detail);
    Message(text);
}

// Creates the multisampled target and depth surface and makes them the device's; false if none.
static bool Create()
{
    if (!pD3D || !pD3DDevice || !MsRequest || MsActive || MsGaveUp || pRenderTargetSurface)
        return MsActive != 0;
    if (pD3DDevice->TestCooperativeLevel() != D3D_OK)
        return false;                                   // lost: try again after the reset
    IDirect3DSurface9 *bb = 0;
    if (pD3DDevice->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb) != D3D_OK || !bb)
        return false;
    D3DSURFACE_DESC bd;
    bb->GetDesc(&bd);
    if (bd.MultiSampleType != D3DMULTISAMPLE_NONE) {    // SetAntiAliasing's multisampled swap chain
        bb->Release();
        MsGaveUp = true;
        MsStatus = KERNEL_MS_SWAPCHAIN;
        Log("the back buffer is multisampled already: not used", 0, bd.MultiSampleType);
        return false;
    }
    MsFormats f;
    f.target = bd.Format;
    f.depth = PresentParams.AutoDepthStencilFormat;
    f.windowed = PresentParams.Windowed;
    f.hasDepth = PresentParams.EnableAutoDepthStencil && f.depth != D3DFMT_UNKNOWN;
    int below = 0, n;
    HRESULT hrT = D3D_OK, hrD = D3D_OK;
    bool any = false;
    while ((n = ms::PickSamples(MsRequest, below, Supported, &f)) != 0) {
        any = true;
        int q = ms::PickQuality(MsQualityReq, f.levelsTarget, f.levelsDepth);
        hrT = pD3DDevice->CreateRenderTarget(bd.Width, bd.Height, bd.Format, (D3DMULTISAMPLE_TYPE)n, q, FALSE,
                                             &MsTarget, 0);
        hrD = D3D_OK;
        if (hrT == D3D_OK && f.hasDepth)
            hrD = pD3DDevice->CreateDepthStencilSurface(bd.Width, bd.Height, f.depth, (D3DMULTISAMPLE_TYPE)n, q,
                                                        FALSE, &MsDepth, 0);
        if (hrT == D3D_OK && hrD == D3D_OK && MsTarget && (MsDepth || !f.hasDepth)) {
            MsQuality = q;
            break;
        }
        Release(MsTarget);
        Release(MsDepth);
        below = n;
    }
    if (!n) {
        bb->Release();
        MsGaveUp = true;
        MsStatus = any ? KERNEL_MS_CREATE_FAILED : KERNEL_MS_UNSUPPORTED;
        Log(any ? "the multisampled surfaces could not be created: off" :
                  "no supported sample count for the back-buffer and depth formats: off", 0, any ? (int)hrT : 0);
        return false;
    }
    D3DVIEWPORT9 vp;
    pD3DDevice->GetViewport(&vp);
    pD3DDevice->GetDepthStencilSurface(&MsAutoDepth);
    pD3DDevice->SetRenderTarget(0, MsTarget);           // (resets the viewport to the whole target)
    pD3DDevice->SetDepthStencilSurface(MsDepth);
    pD3DDevice->Clear(0, 0, D3DCLEAR_TARGET | (MsDepth ? D3DCLEAR_ZBUFFER : 0) |
                            (MsDepth && ms::HasStencil(f.depth) ? D3DCLEAR_STENCIL : 0), 0, 1.0f, 0);
    bb->Release();
    MsActive = n;
    pD3DDevice->SetViewport(&vp);
    MsStatus = KERNEL_MS_ACTIVE;
    if (MsLastLogged != n) {
        Log("active", n, 0);
        MsLastLogged = n;
    }
    return true;
}

// Gives the device its own back buffer and depth surface again and releases ours.
static void Destroy()
{
    if (!pD3DDevice)
        return;
    if (MsActive) {
        IDirect3DSurface9 *bb = 0;
        if (pD3DDevice->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb) == D3D_OK && bb) {
            pD3DDevice->SetRenderTarget(0, bb);
            bb->Release();
        }
        pD3DDevice->SetDepthStencilSurface(MsAutoDepth);
    }
    Release(MsAutoDepth);
    Release(MsTarget);
    Release(MsDepth);
    MsActive = 0;
    QueryRedirected = false;
}

// ------------------------------------------------------------------------------- hooks
static void QueryRestore();

// PresentFrame, after EndScene and before Present: resolve into the back buffer; the first time (and the
// first frame after a reset that could not create the target) create the target for the next frame.
extern "C" void MS_Frame(void)
{
    if (!MsActive) {
        Create();
        return;
    }
    QueryRestore();                     // (a query that was never polled)
    IDirect3DSurface9 *bb = 0;
    if (pD3DDevice->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb) == D3D_OK && bb) {
        pD3DDevice->StretchRect(MsTarget, 0, bb, 0, D3DTEXF_NONE);
        bb->Release();
    }
    // A3-KES-02: SetMultiSampling(0) while the target is active.  This frame was rendered into the target and
    // is resolved above; now give the device its back buffer and depth surface back, so the next frames are
    // drawn (and presented) without the target.  Before, the hook was skipped from then on and Present showed
    // the last resolved picture until the next device reset.  (Not while a texture target is set: Destroy
    // would replace it; PresentFrame does not run inside such a pass, the test only mirrors Create's.)
    if (!MsRequest && !pRenderTargetSurface) {
        Destroy();
        MsStatus = KERNEL_MS_OFF;
    }
}

// ResetDevice, before Reset: every D3DPOOL_DEFAULT surface must be released
extern "C" void MS_BeforeReset(void)
{
    Destroy();
    MsStatus = MsRequest ? KERNEL_MS_PENDING : KERNEL_MS_OFF;
}

// ResetDevice, after a successful Reset (before InitRenderStates): the target again
extern "C" void MS_AfterReset(void)
{
    MsGaveUp = false;
    Create();
}

// Close3DEngine, before the device is released
extern "C" void MS_Close(void)
{
    Destroy();
    MsStatus = MsRequest ? KERNEL_MS_PENDING : KERNEL_MS_OFF;
}

// ------------------------------------------------------------------------------- SetAntiAliasing
// OTLENG_dx.CPP's SetAntiAliasing (KERNEL 0x10010b30; exported, called by no game image), compiled here
// in the functional build, statement for statement (OTLENG_dx.CPP has it under #ifndef KERNEL_MSAA, and its
// AntiAlias is then not static).  Moving it out of the LTCG link takes its IL out: the link sits on its
// whole-program inline budget, and the hooks' IL alone would make 15 functions in five TUs inline less
// (KERNEL_ASSESSMENT.md section 11).  The swap-chain multisampling it selects is the original's
// (Init3DEngine: DISCARD, no lockable back buffer); SetMultiSampling does not use it.
extern D3DMULTISAMPLE_TYPE AntiAlias;   // OTLENG_dx.CPP 0x100775a8 (read by Init3DEngine)

__declspec(dllexport) int SetAntiAliasing(unsigned char samples, bool windowed)
{
    AntiAlias = D3DMULTISAMPLE_NONE;
    if (samples) {
        if (samples > 16)
            samples = 16;
        IDirect3D9 *d3d = Direct3DCreate9(D3D_SDK_VERSION);
        if (!d3d)
            return 0;
        D3DDISPLAYMODE mode;
        d3d->GetAdapterDisplayMode(0, &mode);
        while (samples) {
            if (d3d->CheckDeviceMultiSampleType(0, D3DDEVTYPE_HAL, mode.Format, !windowed,
                                                (D3DMULTISAMPLE_TYPE)samples, 0) == D3D_OK)
                break;
            samples--;
        }
        AntiAlias = (D3DMULTISAMPLE_TYPE)samples;
        d3d->Release();
    }
    return samples;
}

// ------------------------------------------------------------------------------- GrabScreen
// GrabScreen (TEXMGR_dx.CPP; sTexture::Load and sTexture::Update call it for the DataFormat 3 screen
// copies, e.g. sh3.exe's "SunBackBuffer") without a texture target: the source is the multisampled target
// (AddRef'ed like GetBackBuffer's surface, which GrabScreen releases).  Copying a same-size rectangle out
// of a multisampled render target into the non-multisampled texture surface is a resolve (StretchRect,
// D3DTEXF_NONE).
extern "C" IDirect3DSurface9 *MS_MainTarget(void)
{
    if (MsTarget)
        MsTarget->AddRef();
    return MsTarget;
}

// Occlusion queries (StartCounter after the query's begin, Poll after its end).  On a multisampled target some
// drivers count samples, others pixels.  Up to 2026-12-02 a test square measured which, and the counts were
// divided to match: on one card that said samples at 4x and pixels at 8x, and at 8x the sun halo was several times
// brighter than without antialiasing (its quads were counted in samples all the same).  So the query's quads go to the device's own back buffer, which is not multisampled.  It has
// no depth surface then: the halo's quads lie on the near plane and pass the depth test anyway.  What they
// write there is overwritten by the next resolve (MS_Frame).  GrabScreen still copies from MsTarget.
// With a texture target set, nothing changes: that one is not multisampled.
static void QueryRestore()
{
    if (!QueryRedirected)
        return;
    QueryRedirected = false;
    pD3DDevice->SetRenderTarget(0, MsTarget);           // (resets the viewport to the whole target)
    pD3DDevice->SetDepthStencilSurface(MsDepth);
    pD3DDevice->SetViewport(&QueryViewport);
}

extern "C" void MS_QueryBegin(void *)
{
    if (QueryRedirected || pRenderTargetSurface)
        return;
    IDirect3DSurface9 *bb = 0;
    if (pD3DDevice->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb) != D3D_OK || !bb)
        return;
    pD3DDevice->GetViewport(&QueryViewport);
    pD3DDevice->SetDepthStencilSurface(0);              // a multisampled depth surface does not fit the back buffer
    if (pD3DDevice->SetRenderTarget(0, bb) == D3D_OK) {
        pD3DDevice->SetViewport(&QueryViewport);
        QueryRedirected = true;
    } else
        pD3DDevice->SetDepthStencilSurface(MsDepth);
    bb->Release();
}

extern "C" unsigned int MS_QueryResult(void *, unsigned int r)
{
    QueryRestore();
    return r;
}
