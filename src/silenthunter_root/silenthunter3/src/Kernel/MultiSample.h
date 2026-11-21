// MultiSample.h - the multisample-antialiasing exports of the functional Kernel.dll (MultiSample.cpp;
// docs/modernization/RESOLUTION_DESIGN.md "Antialiasing", docs/dll-rebuild/KERNEL_ASSESSMENT.md
// section 11).  They are NOT exports of the original Kernel.dll: a client resolves them at run time
// (GetModuleHandleA("Kernel.dll") + GetProcAddress) and runs without antialiasing when they are missing,
// so it keeps its import table and still runs with the original DLL.  extern "C" __cdecl: the export
// names are the plain names below (they sort after every decorated name, so link gives them the
// ordinals after the original's 637 and every original ordinal stays).
#ifndef KERNEL_MULTISAMPLE_H
#define KERNEL_MULTISAMPLE_H

#define KERNEL_MS_SET_NAME "SetMultiSampling"
#define KERNEL_MS_GET_NAME "GetMultiSampling"

// int SetMultiSampling(int samples, int quality): asks for a multisampled main render target with
// `samples` samples (0 or 1 = off, 2..16, more = 16) at quality level `quality` (0 = the default;
// clamped to what the device offers).  Call it before Init3DEngine.  The count used is the highest
// count <= samples that the device supports for the back-buffer format and the depth-stencil format
// (windowed or full screen as created); none: off.  It takes effect at the first frame and again after
// every device reset.  Returns the normalized request.
typedef int (__cdecl *KernelSetMultiSamplingFn)(int samples, int quality);

// int GetMultiSampling(int *quality, int *status, int *queryScale): the active sample count (0 = no
// multisampling), its quality level, the status below and the occlusion-query scale (the count per
// pixel the calibration measured on the multisampled target; 1 = pixels).  Any pointer may be NULL.
typedef int (__cdecl *KernelGetMultiSamplingFn)(int *quality, int *status, int *queryScale);

enum KernelMsStatus
{
    KERNEL_MS_OFF = 0,              // not requested
    KERNEL_MS_PENDING = 1,          // requested; the device / the first frame does not exist yet
    KERNEL_MS_ACTIVE = 2,           // active (the count may be lower than requested)
    KERNEL_MS_UNSUPPORTED = 3,      // no count >= 2 for the back-buffer and depth-stencil formats: off
    KERNEL_MS_CREATE_FAILED = 4,    // the multisampled surfaces could not be created: off
    KERNEL_MS_SWAPCHAIN = 5         // the back buffer itself is multisampled (SetAntiAliasing): not used
};

#endif
