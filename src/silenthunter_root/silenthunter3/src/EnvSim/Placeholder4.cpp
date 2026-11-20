// Placeholder4.cpp - FITTED (not recovered source), for the from-source link only
// (re/layouts/envsim_src.py); see Placeholder1.cpp.  The discarded callers of the Utils.dll phantoms (6).

struct sObject;
struct sController;

namespace utl {
__declspec(dllimport) void __cdecl ComputeBoundingBox(sObject *, float (&)[2][3]);
__declspec(dllimport) void __cdecl ComputeBoundingSphere(sObject *, float (&)[3], float &);
__declspec(dllimport) void __cdecl FadeObject(sObject *, float);
__declspec(dllimport) sController *__cdecl FindCtl(sObject *, unsigned int, bool);
}
__declspec(dllimport) bool __cdecl CreateLibrary(unsigned int);
__declspec(dllimport) bool __cdecl DeleteLibrary(unsigned int);

void EnvPhantomUtils(sObject *obj, float (&b)[2][3], float (&c)[3], float &r)
{
    utl::ComputeBoundingBox(obj, b);
    utl::ComputeBoundingSphere(obj, c, r);
    utl::FadeObject(obj, 0);
    utl::FindCtl(obj, 0, false);
    CreateLibrary(0);
    DeleteLibrary(0);
}
