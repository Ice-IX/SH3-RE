// Placeholder1.cpp - FITTED (not recovered source), for the from-source link only
// (re/layouts/envsim_src.py); not part of the hybrid relink (re/layouts/envsim.py).
//
// The original image counts 274 import records in its Rich header (Import0) for the 211 imports
// it keeps: 63 imports were referenced only by functions /OPT:REF discarded (phantoms, docs/envsim.md).
// Which functions those were is unknown.  This object stands for the discarded callers of the
// engine DLLs: one unreferenced (hence discarded) function per phantom import, the per-DLL counts
// of the hybrid's fit (layouts/envsim_phantoms.json: Kernel 14 here; MessageNet 3 of 10 and
// FileManager 1 in Placeholder3.cpp, Utils 6 in Placeholder4.cpp).  The callees are exports EnvSim.act does not import, chosen among the free functions;
// they are not evidence.  The four placeholders also take the four Rich C++ object slots the 19 game TUs leave (24 =
// 23 + the CRT's dllmain).

struct sMaterial;
struct sRuntimeInstance;
struct sObject;
struct sController;
struct Quat;
struct Transform3D;
enum EngineCaps { ENGINECAPS_0 };
class IVariables;

__declspec(dllimport) void __cdecl ActivateMaterial(sMaterial *, bool);
__declspec(dllimport) unsigned int __cdecl BufferSwap();
__declspec(dllimport) void __cdecl Close3DEngine();
__declspec(dllimport) void __cdecl ComputeFaceNormal(Quat &, float (&)[3], float (&)[3], float (&)[3], bool);
__declspec(dllimport) void __cdecl GetBezierCoefs(Quat &, float, float, float, float);
__declspec(dllimport) float __cdecl GetDefBezierTangents(float *, int, int, int, float *);
__declspec(dllimport) unsigned int __cdecl GetEngineCaps(EngineCaps);
__declspec(dllimport) void __cdecl GetLineFrom2Points(float (&)[3], float (&)[3], float (&)[3]);
__declspec(dllimport) void __cdecl GetNormalVector(float (&)[3], float (&)[3]);
__declspec(dllimport) void __cdecl GetReflexionTransform(Quat &, Transform3D &);
__declspec(dllimport) void __cdecl GetViewport(int &, int &);
__declspec(dllimport) sRuntimeInstance *__cdecl GlobalFind(unsigned int *);
__declspec(dllimport) void __cdecl MatrixProductWithTranspose(float (&)[3][3], float (&)[3][3], float (&)[3][3]);
__declspec(dllimport) void __cdecl MatrixToQuat(float (&)[3][3], Quat &);

void EnvPhantomKernel(Quat &q, Transform3D &tr, float (&v)[3], float (&m)[3][3], int &a)
{
    ActivateMaterial(0, false);
    BufferSwap();
    Close3DEngine();
    ComputeFaceNormal(q, v, v, v, false);
    GetBezierCoefs(q, 0, 0, 0, 0);
    GetDefBezierTangents(0, 0, 0, 0, 0);
    GetEngineCaps(ENGINECAPS_0);
    GetLineFrom2Points(v, v, v);
    GetNormalVector(v, v);
    GetReflexionTransform(q, tr);
    GetViewport(a, a);
    GlobalFind(0);
    MatrixProductWithTranspose(m, m, m);
    MatrixToQuat(m, q);
}
