// Placeholder4.cpp - FITTED (not recovered source), for the from-source link only: the dead
// callers of the 3 MSVCP71.dll and the MSVCR71.dll phantom imports (see Placeholder1.cpp).  The
// callees are C exports SH3Collisions.act does not import; they are not evidence.
extern "C" {
__declspec(dllimport) short __cdecl _Dtest(double *);
__declspec(dllimport) double __cdecl _Cosh(double, double);
__declspec(dllimport) short __cdecl _Exp(double *, double, short);
__declspec(dllimport) char *__cdecl _strdup(const char *);
}

void ColPhantomCrt(double *d)    // FITTED
{
    _Dtest(d);
    _Cosh(0, 0);
    _Exp(d, 0, 0);
    _strdup(0);
}
