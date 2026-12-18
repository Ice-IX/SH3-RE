// test_ftol_ret.cpp - test_ftol.cpp's value sources, in a TU of their own (see there).
extern "C" double __cdecl RetD(volatile double *p) { return *p; }
extern "C" float __cdecl RetF(volatile float *p) { return *p; }
