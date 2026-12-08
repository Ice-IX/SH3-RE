/* vs\thirdparty\musl\include\endian.h -- for musl's src/internal/libm.h under MSVC: x86 and x64 are little-endian */
#ifndef SH3LIBM_ENDIAN_H
#define SH3LIBM_ENDIAN_H
#define __LITTLE_ENDIAN 1234
#define __BIG_ENDIAN 4321
#define __BYTE_ORDER __LITTLE_ENDIAN
#define LITTLE_ENDIAN __LITTLE_ENDIAN
#define BIG_ENDIAN __BIG_ENDIAN
#define BYTE_ORDER __BYTE_ORDER
#endif
