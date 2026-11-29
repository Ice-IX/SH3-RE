// D3DSdkVersion.h - the D3D_SDK_VERSION Kernel.dll passes to Direct3DCreate9: 31, the value of the DirectX 9.0a
// headers v2.0 was built with (the original Kernel.dll passes 31 too).  Include it after <d3d9.h>.
//
// The VS2022 build (stage 3a) takes d3d9.h from the Windows SDK, whose D3D_SDK_VERSION is 32 (as the December 2004
// 9.0c headers); d3d9.dll may select version-dependent behaviour by it, so 3a keeps v2.0's 31.  A /D
// cannot override d3d9.h's own #define, so the value is pinned here, after the header.  VS2022 only: under VC7.1
// (the 9.0a headers) it is 31 already, and the includes are guarded with _MSC_VER >= 1900 (a VC7.1 #include takes a
// $L number and moves code).
// Used by OTLENG_dx.CPP (through KernelImpl_D3D.h) and MultiSample.cpp.
#ifndef KERNEL_D3DSDKVERSION_H
#define KERNEL_D3DSDKVERSION_H

#ifndef DIRECT3D_VERSION
#error D3DSdkVersion.h: include <d3d9.h> first
#endif

#undef D3D_SDK_VERSION
#define D3D_SDK_VERSION 31

#endif
