// EngOperators.h - the inline global operator new/delete of engine clients (Kernel.dll
// exports no operator new/delete for them).  Normally included by Kernel.h.
//
// A client that must see its classes *before* these definitions defines
// KERNEL_DEFER_OPERATORS and includes this header itself, after its class
// definitions.  This matters for the placement of compiler-generated functions:
// cl 13.10 compiles a dllexport class's scalar/vector deleting destructors (??_G/??_E)
// at the class definition only if operator delete is already defined; otherwise they
// are emitted at the end of the translation unit.  DrawLib.dll is built that way
// (re/docs/drawlib.md).
#ifndef KERNEL_ENGOPERATORS_H
#define KERNEL_ENGOPERATORS_H

#ifndef KERNEL_EXPORTS
// sh3.exe imports no operator new/delete at all: every `new` in it is an inline
// call EngAlloc(size, 0, 0) (or EngAlloc(size, __FILE__, __LINE__) for the
// placement form, e.g. IMessageNet.h line 285) and every `delete` is EngFree().
// No placement operator delete exists (no EH cleanup after new(__FILE__,__LINE__)).
inline void *__cdecl operator new(unsigned int size) { return EngAlloc(size, 0, 0); }
inline void *__cdecl operator new[](unsigned int size) { return EngAlloc(size, 0, 0); }
// Kernel.dll exports operator new(size, file, line); clients only ever inline it, so it is a
// dllimport inline (no local COMDAT, Kernel IAT order as in BezierWaypoint.act).  2026-10-28:
// header_guard no regression (MissionEngine.dll 137 -> 136), check_imports 477/477
// (ENGINE_HEADERS.md).  KERNEL_DEFER_OPERATORS clients choose their own form.
KERNEL_API inline void *__cdecl operator new(unsigned int size, char const *file, int line) { return EngAlloc(size, file, line); }
inline void *__cdecl operator new[](unsigned int size, char const *file, int line) { return EngAlloc(size, file, line); }
inline void __cdecl operator delete(void *p) { EngFree(p); }
inline void __cdecl operator delete[](void *p) { EngFree(p); }
#endif

#endif // KERNEL_ENGOPERATORS_H
