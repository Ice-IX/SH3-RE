/* vs\thirdparty\musl\include\features.h -- for musl's sources under MSVC (in place of musl's src/include/features.h):
 * a static library, so no symbol visibility and no weak aliases */
#ifndef SH3LIBM_FEATURES_H
#define SH3LIBM_FEATURES_H
#define hidden
#define weak_alias(old, new)
#define weak
#endif
