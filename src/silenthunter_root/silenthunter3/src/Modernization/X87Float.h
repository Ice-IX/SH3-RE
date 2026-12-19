// X87Float.h - x86's x87 float chains on x64 (stage 3c, X3 round 4: docs/modernization/STAGE3C_WORKPLAN.md section
// 10; the user's decision "b": double intermediates).
//
// The x86 build (/arch:SSE2) still computes on the x87 stack where a float value arrives in st0 (a function's float
// return value) and the expression goes on there: x86 keeps 53 bits between the operations (FloatState.h: _PC_53)
// and rounds to float once, where it stores the value (fstp dword: a float variable, an argument).  x64 (SSE) rounds
// every operation to float, so the two can be 1 ulp apart.
//
// x87float is the type of such an intermediate: float on x86 (the expression, its type and its code are as before)
// and double on x64, where (float)((x87float)a * b + c) rounds as x86 does: an x87 operation at 53 bits is the double
// operation, and the store to a float is the cast.  The x87's wider exponent range would differ only for an
// intermediate outside double's range, which a few operations on float values do not reach (a product or quotient
// of up to six floats stays between 2^-894 and 2^768).
//
// vs/x87_sites.py lists the x86 functions with x87 float chains; docs/modernization/X64_X87_SITES.tsv gives each
// one's status and its proof (src/tests/diff/run_diff_x64.py compares the testable ones on x86 and x64).
#ifndef SH3_X87FLOAT_H
#define SH3_X87FLOAT_H

#if defined(_M_X64)
typedef double x87float;
#else
typedef float x87float;
#endif

// X87_STORED(e): an x87float expression that x86 stores as a float (fstp dword) before it goes on with it (a
// compare, an SSE step).  x64: the conversion to float.  x86: the expression as it is, a float already; written
// where an explicit (float) would make the x86 compiler schedule the code around it differently (X3 round 5,
// STAGE3C_WORKPLAN section 11: amun_Torpedo::Update).
#if defined(_M_X64)
#define X87_STORED(e) ((float)(e))
#else
#define X87_STORED(e) (e)
#endif

#endif
