/* vs/x64/audit_asserts.h - forced in front of every TU by vs/x64/audit_compile.py (stage 3c X1 audit only; never
 * part of a build).
 *
 * The engine headers' layout assertions (ENG_STATIC_ASSERT / ENG_ASSERT_SIZE / ENG_ASSERT_OFFSET, each header's
 * block is #ifndef ENG_STATIC_ASSERT, as the layout test src/tests/layout uses it) are negative-size arrays: on x64
 * the failing ones stop every TU after 100 errors and hide the rest.  Here a failing assertion is a deprecation
 * warning (C4996 "SH3_X64_AUDIT_ASSERT_FAILS") at the assertion's line instead, so the compile goes on and the
 * report still lists every failing assertion. */
#ifndef SH3_X64_AUDIT_ASSERTS_H
#define SH3_X64_AUDIT_ASSERTS_H
#include <stddef.h>
#define ENG_CAT2_(a, b) a##b
#define ENG_CAT_(a, b) ENG_CAT2_(a, b)
#ifdef __cplusplus
template <bool B> struct sh3_x64_audit_assert { typedef char t; };
template <> struct [[deprecated("SH3_X64_AUDIT_ASSERT_FAILS")]] sh3_x64_audit_assert<false> { typedef char t; };
#define ENG_STATIC_ASSERT(cond) typedef sh3_x64_audit_assert<(bool)(cond)>::t ENG_CAT_(eng_static_assert_, __LINE__)[1]
#else
#define ENG_STATIC_ASSERT(cond) typedef char ENG_CAT_(eng_static_assert_, __LINE__)[1]
#endif
#define ENG_ASSERT_SIZE(type, size) ENG_STATIC_ASSERT(sizeof(type) == (size))
#define ENG_ASSERT_OFFSET(type, member, off) ENG_STATIC_ASSERT(offsetof(type, member) == (off))
#define ENG_ASSERT_ARCH(value, x86, x64) ENG_STATIC_ASSERT((value) == (sizeof(void *) == 4 ? (x86) : (x64)))
#endif
