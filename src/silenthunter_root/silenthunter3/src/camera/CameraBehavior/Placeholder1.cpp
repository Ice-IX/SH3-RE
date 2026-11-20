// Placeholder1.cpp - FITTED (not recovered source), for the from-source link only
// (re/layouts/camerabehavior_src.py); not part of the hybrid relink (re/layouts/camerabehavior.py).
//
// The original's Rich header counts 178 import records (Import0) for the 172 imports it keeps:
// 6 imports were referenced only by functions /OPT:REF discarded (phantoms, docs/camerabehavior.md:
// 5 Kernel.dll, 1 CameraManager.act).  Which functions those were is unknown.  This object stands
// for the discarded callers of the 5 Kernel.dll phantoms: one unreferenced function (/O2 implies
// /Gy, so /OPT:REF drops it).  The callees are Kernel exports CameraBehavior.act does not import
// (as EnvSim's Placeholder1.cpp); they are not evidence.  The two placeholders also take the two
// Rich C++ object slots the 20 game TUs and the CRT's dllmain leave (23).

struct sMaterial;
enum EngineCaps { ENGINECAPS_0 };

__declspec(dllimport) void __cdecl ActivateMaterial(sMaterial *, bool);
__declspec(dllimport) unsigned int __cdecl BufferSwap();
__declspec(dllimport) void __cdecl Close3DEngine();
__declspec(dllimport) unsigned int __cdecl GetEngineCaps(EngineCaps);
__declspec(dllimport) void __cdecl GetViewport(int &, int &);

void CBPhantomKernel(int &a, int &b)
{
    ActivateMaterial(0, false);
    BufferSwap();
    Close3DEngine();
    GetEngineCaps(ENGINECAPS_0);
    GetViewport(a, b);
}
