// Placeholder1.cpp - FITTED (not recovered source), for the from-source link only
// (re/layouts/sh3collisions_src.py); not part of the hybrid relink (re/layouts/sh3collisions.py).
//
// The original's Rich header counts 313 import records (Import0) for the 232 imports it keeps: 81
// imports were referenced only by functions /OPT:REF discarded (phantoms, docs/sh3collisions.md).
// Which functions those were is unknown.  Placeholder1-4.cpp stand for the discarded callers: one
// unreferenced (hence discarded) function per phantom import, with the per-DLL counts of the
// hybrid's fit (layouts/sh3collisions_phantoms.json): Kernel 36 here, MessageNet 23 in
// Placeholder2.cpp, Utils 13 and property 5 in Placeholder3.cpp, MSVCP71 3 and MSVCR71 1 in
// Placeholder4.cpp.  The callees are exports SH3Collisions.act does not import; they are not
// evidence.  The four objects also take the four Rich C++ object slots the 18 game TUs and the
// CRT leave (25).

struct sMaterial;
struct sRuntimeInstance;
struct Quat;
struct Transform3D;
enum EngineCaps { ENGINECAPS_0 };
enum GetMatrixMode { GETMATRIXMODE_0 };
enum PixelFormat { PIXELFORMAT_0 };
enum DataType { DATATYPE_0 };
enum SwapSrc { SWAPSRC_0 };
enum SwapTgt { SWAPTGT_0 };

__declspec(dllimport) void __cdecl ActivateMaterial(sMaterial *, bool);
__declspec(dllimport) unsigned int __cdecl BufferSwap();
__declspec(dllimport) void __cdecl Close3DEngine();
__declspec(dllimport) void __cdecl ColorToQuat(unsigned int, Quat &, bool);
__declspec(dllimport) void __cdecl ColorToVector(unsigned int, float (&)[3], bool);
__declspec(dllimport) void __cdecl GetBezierCoefs(Quat &, float, float, float, float);
__declspec(dllimport) float __cdecl GetDefBezierTangents(float *, int, int, int, float *);
__declspec(dllimport) unsigned int __cdecl GetEngineCaps(EngineCaps);
__declspec(dllimport) void __cdecl GetLineFrom2Points(float (&)[3], float (&)[3], float (&)[3]);
__declspec(dllimport) void __cdecl GetMatrix(float (&)[3][3], float (&)[3], float (&)[3], GetMatrixMode);
__declspec(dllimport) void __cdecl GetNormalVector(float (&)[3], float (&)[3]);
__declspec(dllimport) void __cdecl GetReflexionTransform(Quat &, Transform3D &);
__declspec(dllimport) void __cdecl GetScreenPixels(int, int, int, int, void *, PixelFormat *, DataType *);
__declspec(dllimport) void __cdecl GetViewport(int &, int &);
__declspec(dllimport) sRuntimeInstance *__cdecl GlobalFind(unsigned int *);
__declspec(dllimport) bool __cdecl Init3DEngine(int, int, int, bool, int, bool, unsigned int);
__declspec(dllimport) void __cdecl MatrixToQuat(float (&)[3][3], Quat &);
__declspec(dllimport) void __cdecl MatrixTranspose(float (&)[3][3]);
__declspec(dllimport) bool __cdecl PointInsideEqPolygon(float (*)[3], int, float *, float);
__declspec(dllimport) bool __cdecl PointInsideEqPolyhedron(Quat *, int, float (&)[3], float);
__declspec(dllimport) int __cdecl PointInsideExtendedTriangleQuad(float (&)[3], float (&)[3], float (&)[3], float (&)[3], float (&)[3], float, float (*)[3]);
__declspec(dllimport) float __cdecl PointProjectionOnLine(float (&)[3], float (&)[3], float (&)[3], bool);
__declspec(dllimport) void __cdecl QuatProduct(Quat &, Quat &, Quat &);
__declspec(dllimport) unsigned int __cdecl QuatToColor(Quat &);
__declspec(dllimport) void __cdecl QuatToMatrix(Quat &, float (&)[3][3]);
__declspec(dllimport) void __cdecl QuatToVersorAngle(Quat &, Quat &);
__declspec(dllimport) void __cdecl Reflect(float (&)[3], float (&)[3], float (&)[3]);
__declspec(dllimport) int __cdecl SetAntiAliasing(unsigned char, bool);
__declspec(dllimport) void __cdecl SetSwapInterval(int);
__declspec(dllimport) void __cdecl SetSwapSource(SwapSrc, int, int, int, int);
__declspec(dllimport) void __cdecl SetSwapTarget(SwapTgt, int, int, int, int);
__declspec(dllimport) void __cdecl SetViewport(int, int);
__declspec(dllimport) void __cdecl VectorialProduct(float (&)[3], float (&)[3], float (&)[3]);
__declspec(dllimport) void __cdecl VersorAngleToQuat(Quat &, Quat &);
__declspec(dllimport) void __cdecl copyoverlap(void *, void *, int);
__declspec(dllimport) unsigned int __cdecl dwrev(unsigned int);

void ColPhantomKernel(Quat &q, Transform3D &tr, float (&v)[3], float (&m)[3][3], int &a)    // FITTED
{
    ActivateMaterial(0, false);
    BufferSwap();
    Close3DEngine();
    ColorToQuat(0, q, false);
    ColorToVector(0, v, false);
    GetBezierCoefs(q, 0, 0, 0, 0);
    GetDefBezierTangents(0, 0, 0, 0, 0);
    GetEngineCaps(ENGINECAPS_0);
    GetLineFrom2Points(v, v, v);
    GetMatrix(m, v, v, GETMATRIXMODE_0);
    GetNormalVector(v, v);
    GetReflexionTransform(q, tr);
    GetScreenPixels(0, 0, 0, 0, 0, 0, 0);
    GetViewport(a, a);
    GlobalFind(0);
    Init3DEngine(0, 0, 0, false, 0, false, 0);
    MatrixToQuat(m, q);
    MatrixTranspose(m);
    PointInsideEqPolygon(0, 0, 0, 0);
    PointInsideEqPolyhedron(0, 0, v, 0);
    PointInsideExtendedTriangleQuad(v, v, v, v, v, 0, 0);
    PointProjectionOnLine(v, v, v, false);
    QuatProduct(q, q, q);
    QuatToColor(q);
    QuatToMatrix(q, m);
    QuatToVersorAngle(q, q);
    Reflect(v, v, v);
    SetAntiAliasing(0, false);
    SetSwapInterval(0);
    SetSwapSource(SWAPSRC_0, 0, 0, 0, 0);
    SetSwapTarget(SWAPTGT_0, 0, 0, 0, 0);
    SetViewport(0, 0);
    VectorialProduct(v, v, v);
    VersorAngleToQuat(q, q);
    copyoverlap(0, 0, 0);
    dwrev(0);
}
