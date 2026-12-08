/* vs\shared\sh3_math.h -- our math library (musl's libm, vs\thirdparty\musl): forced (/FI, vs\props\sh3.common.props)
 * into every TU of the VS2022 build, after toolchain_check.h.  STAGE3_PLAN 3b, the float model.
 *
 * The transcendental functions the game calls go to lm_sin etc. (sh3libm.lib, linked into every image), not to the
 * UCRT: the UCRT's results are not guaranteed to agree in the last bit between x86 and x64, nor between Windows
 * versions; musl's, compiled by us, are bit-identical on x86 SSE2 and x64 (re/experiments/libm).
 *
 * How: function-like macros, so that only calls change (a variable named `log` or `tan` stays itself).  The UCRT's
 * declarations are read first (<corecrt_math.h>, not <math.h>: a TU's own later #include <math.h> then still sees its
 * _USE_MATH_DEFINES).  The overloads a TU sees do not change: without <cmath>, sin(float) is the double function, as
 * before; where <cmath> comes in, its `float sin(float)` becomes `float lm_sin(float)`, calling lm_sinf.  std::sin is
 * not redirected (<cmath>'s `using ::sin;` is not a call): the game calls none (re/tests/test_libm_redirect.py).
 *
 * The float functions are the double function rounded to float, as the x86 UCRT's own (inline) sinf etc. are:
 * correctly rounded but on rare hard inputs, and the same on x86 and x64.
 *
 * SH3_MATH_NO_REDIRECT: only the declarations (lm_api.c, which defines them). */
#ifndef SH3_MATH_H
#define SH3_MATH_H
#include <corecrt_math.h>

/* every module that includes this links sh3libm.lib: the images find it on their LibraryPath (sh3.common.props, built
 * first through a ProjectReference), the native test suites' --vs2022 programs on their LIB (src\tests\vs2022.py) */
#pragma comment(lib, "sh3libm.lib")

#ifdef __cplusplus
extern "C" {
#endif
double __cdecl lm_sin(double x);
double __cdecl lm_cos(double x);
double __cdecl lm_tan(double x);
double __cdecl lm_asin(double x);
double __cdecl lm_acos(double x);
double __cdecl lm_atan(double x);
double __cdecl lm_atan2(double y, double x);
double __cdecl lm_exp(double x);
double __cdecl lm_log(double x);
double __cdecl lm_log10(double x);
double __cdecl lm_pow(double x, double y);
float __cdecl lm_sinf(float x);
float __cdecl lm_cosf(float x);
float __cdecl lm_tanf(float x);
float __cdecl lm_asinf(float x);
float __cdecl lm_acosf(float x);
float __cdecl lm_atanf(float x);
float __cdecl lm_atan2f(float y, float x);
float __cdecl lm_expf(float x);
float __cdecl lm_logf(float x);
float __cdecl lm_log10f(float x);
float __cdecl lm_powf(float x, float y);
#ifdef __cplusplus
}
#endif

#ifndef SH3_MATH_NO_REDIRECT
#define sin(x) lm_sin(x)
#define cos(x) lm_cos(x)
#define tan(x) lm_tan(x)
#define asin(x) lm_asin(x)
#define acos(x) lm_acos(x)
#define atan(x) lm_atan(x)
#define atan2(y, x) lm_atan2(y, x)
#define exp(x) lm_exp(x)
#define log(x) lm_log(x)
#define log10(x) lm_log10(x)
#define pow(x, y) lm_pow(x, y)
#define sinf(x) lm_sinf(x)
#define cosf(x) lm_cosf(x)
#define tanf(x) lm_tanf(x)
#define asinf(x) lm_asinf(x)
#define acosf(x) lm_acosf(x)
#define atanf(x) lm_atanf(x)
#define atan2f(y, x) lm_atan2f(y, x)
#define expf(x) lm_expf(x)
#define logf(x) lm_logf(x)
#define log10f(x) lm_log10f(x)
#define powf(x, y) lm_powf(x, y)
/* long double is double under MSVC: <cmath>'s long double overloads call these */
#define sinl(x) lm_sin(x)
#define cosl(x) lm_cos(x)
#define tanl(x) lm_tan(x)
#define asinl(x) lm_asin(x)
#define acosl(x) lm_acos(x)
#define atanl(x) lm_atan(x)
#define atan2l(y, x) lm_atan2(y, x)
#define expl(x) lm_exp(x)
#define logl(x) lm_log(x)
#define log10l(x) lm_log10(x)
#define powl(x, y) lm_pow(x, y)
#endif
#endif
