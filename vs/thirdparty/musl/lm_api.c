/* vs\thirdparty\musl\lm_api.c -- sh3libm's entry points: the __cdecl lm_* functions vs\shared\sh3_math.h declares
 * and redirects the game's calls to.
 *
 * Each only passes on the result of musl's function (musl_*, __vectorcall: musl_names.h): no arithmetic is done
 * here, so the x87 return register of a __cdecl function on x86 (st0) only carries a value, exact; the same
 * results on x86 (x87 or SSE2 callers) and x64.  The float functions are musl's double function rounded to float
 * (one SSE conversion): correctly rounded except on rare hard inputs, as the x86 UCRT's inline sinf etc. are;
 * musl's own float functions are faithful only (up to 19% of results 1 ulp off, re/experiments/libm).
 * Kept in its own file and never /GL, so the forwarding is never merged into a caller. */
#define SH3_MATH_NO_REDIRECT
#include "sh3_math.h"

double __cdecl lm_sin(double x) { return musl_sin(x); }
double __cdecl lm_cos(double x) { return musl_cos(x); }
double __cdecl lm_tan(double x) { return musl_tan(x); }
double __cdecl lm_asin(double x) { return musl_asin(x); }
double __cdecl lm_acos(double x) { return musl_acos(x); }
double __cdecl lm_atan(double x) { return musl_atan(x); }
double __cdecl lm_atan2(double y, double x) { return musl_atan2(y, x); }
double __cdecl lm_exp(double x) { return musl_exp(x); }
double __cdecl lm_log(double x) { return musl_log(x); }
double __cdecl lm_log10(double x) { return musl_log10(x); }
double __cdecl lm_pow(double x, double y) { return musl_pow(x, y); }

float __cdecl lm_sinf(float x) { return (float)musl_sin(x); }
float __cdecl lm_cosf(float x) { return (float)musl_cos(x); }
float __cdecl lm_tanf(float x) { return (float)musl_tan(x); }
float __cdecl lm_asinf(float x) { return (float)musl_asin(x); }
float __cdecl lm_acosf(float x) { return (float)musl_acos(x); }
float __cdecl lm_atanf(float x) { return (float)musl_atan(x); }
float __cdecl lm_atan2f(float y, float x) { return (float)musl_atan2(y, x); }
float __cdecl lm_expf(float x) { return (float)musl_exp(x); }
float __cdecl lm_logf(float x) { return (float)musl_log(x); }
float __cdecl lm_log10f(float x) { return (float)musl_log10(x); }
float __cdecl lm_powf(float x, float y) { return (float)musl_pow(x, y); }
