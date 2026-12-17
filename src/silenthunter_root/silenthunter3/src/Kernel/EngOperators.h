// EngOperators.h - the inline global operator new/delete of engine clients (Kernel.dll
// exports no operator new/delete for them).  Included by Kernel.h.
#ifndef KERNEL_ENGOPERATORS_H
#define KERNEL_ENGOPERATORS_H

#ifndef KERNEL_EXPORTS
// sh3.exe imports no operator new/delete at all: every `new` in it is an inline
// call EngAlloc(size, 0, 0) (or EngAlloc(size, __FILE__, __LINE__) for the
// placement form) and every `delete` is EngFree().  The size is size_t (= unsigned int on x86, the same
// functions; x64 requires size_t: error C2821 otherwise).
inline void *__cdecl operator new(size_t size) { return EngAlloc(size, 0, 0); }
inline void *__cdecl operator new[](size_t size) { return EngAlloc(size, 0, 0); }
// Kernel.dll exports operator new(size, file, line); clients only ever inline it, so it is a
// dllimport inline.
KERNEL_API inline void *__cdecl operator new(size_t size, char const *file, int line) { return EngAlloc(size, file, line); }
inline void *__cdecl operator new[](size_t size, char const *file, int line) { return EngAlloc(size, file, line); }
inline void __cdecl operator delete(void *p) { EngFree(p); }
inline void __cdecl operator delete[](void *p) { EngFree(p); }
// The placement deletes that match new(size, __FILE__, __LINE__): called only when a constructor throws.
inline void __cdecl operator delete(void *p, char const *, int) { EngFree(p); }
inline void __cdecl operator delete[](void *p, char const *, int) { EngFree(p); }
#endif

#endif // KERNEL_ENGOPERATORS_H
