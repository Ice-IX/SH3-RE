/* vs\thirdparty\musl\include\musl_names.h -- forced (/FI) into every file of sh3libm (musl's sources and lm_api.c).
 *
 * The UCRT's <math.h> is read first, untouched; then the public names musl defines become musl_sin etc., so that
 * musl's definitions do not meet the UCRT's declarations of the same names (__cdecl, dllimport).  The library is
 * compiled /Gv, so musl_* are __vectorcall: on x86 a result comes back in xmm0, never through the x87 register
 * (a __cdecl function returns in st0, and MSVC then does its last operation on the x87 unit, which rounded some
 * results differently from x64; re/experiments/libm).  The game calls the __cdecl lm_* functions of lm_api.c,
 * which only pass a musl_* result on.  sqrt and fabs stay the compiler's (the SSE2 instructions: exact). */
#ifndef SH3LIBM_MUSL_NAMES_H
#define SH3LIBM_MUSL_NAMES_H
#include <math.h>
#include "features.h"           /* musl's build forces its features.h into every file too (libm.h uses `hidden`) */

#define sin musl_sin
#define cos musl_cos
#define tan musl_tan
#define asin musl_asin
#define acos musl_acos
#define atan musl_atan
#define atan2 musl_atan2
#define exp musl_exp
#define log musl_log
#define log10 musl_log10
#define pow musl_pow
#define scalbn musl_scalbn

double musl_sin(double), musl_cos(double), musl_tan(double);
double musl_asin(double), musl_acos(double), musl_atan(double), musl_atan2(double, double);
double musl_exp(double), musl_log(double), musl_log10(double), musl_pow(double, double);
double musl_scalbn(double, int);

#pragma warning(disable: 4116)  /* unnamed type definition in parentheses: libm.h's union punning */
#pragma warning(disable: 4146)  /* unary minus on an unsigned operand (intended) */
#pragma warning(disable: 4244 4245 4305)    /* the implicit conversions of the C sources */
#pragma warning(disable: 4018)  /* signed / unsigned comparison */
#pragma warning(disable: 4723)  /* potential divide by 0: __math_divzero and log10(0) divide by zero on purpose */
#endif
