# DrawLib.dll: whole-file rebuild from source

`DrawLib.dll` (16,896 bytes, 81 exports; `E:\SH3\GWX\DrawLib.dll`) is rebuilt **byte for byte**
from source, using the same recipe as [missionengine.md](missionengine.md).

* **Source:** `src/silenthunter_root/silenthunter3/src/DrawLib/`:
  * `DrawingBase.cpp`, `DrawingLayer.cpp`, `DrawingObjects.cpp`. These are the original names, from
    their `__FILE__` strings.
  * Headers `DrawingBase.h`, `DrawingObjects.h`, and the umbrella `DrawLib.h` used by sh3.exe.
  * `Placeholder.cpp` and `build.json` (`"image": "drawlib"`).
* **Function check:** sh3match reports 12/12, 33/33 and 36/36 MATCH. Annotations are
  `// FUNCTION: DRAWLIB 0x...`. The compiler-generated and header-inline members are annotated
  at the end of the TU that emits them.
* **Rebuild:** `python re/tools/relink.py re/layouts/drawlib.py` prints `0 differing bytes`.
* **Test:** `re/tests/test_relink_drawlib.py` asserts byte identity.
* **Ghidra export:** `re/analysis/DrawLib/`.
* **Imports check:** `check_imports.py` still verifies sh3.exe's 32 DrawLib imports.

## Link

* **Objects, in order:** `DrawingBase.obj DrawingLayer.obj DrawingObjects.obj Placeholder.obj`.
* **Libraries, in order:** `Kernel.lib` (build/implib), `kernel32.lib`, then `msvcrt.lib` and
  `oldnames.lib` from VC7.1.
* **Flags:** `/DLL /OPT:REF /BASE:0x10000000`. ICF is on by default with /OPT:REF; it folds
  `CDrawingLines::SetMaterial` into `CDrawingPrimitive::SetMaterial`.
* **No DllMain of its own:** the CRT's default DllMain (msvcrt.lib `dllmain.obj`) supplies the
  `DisableThreadLibraryCalls` import.
* **Post-link:** only the two link timestamps are set, to 0x42AE9A03.
* **No precompiled header.** The implicit and header-inline members of the exported classes are
  emitted at the class definitions, in the first object that sees them:
  * CDrawing and CDrawingLayer in DrawingBase.obj;
  * the object classes in DrawingLayer.obj.

  This is why the classes are split over two headers: DrawingBase.cpp must not see the object
  classes.
* **Placeholder.cpp:** the Rich header counts 5 C++ objects: 3 TUs, 1 CRT object and 1 more. As
  in MissionEngine.dll, an empty TU stands for the extra one.

## What had to be found

| Original feature | Cause / recipe |
|---|---|
| The objects' vector deleting dtors (`??_E`, 0x1870-0x1a40) sit at the end of DrawingLayer.obj, and `~CDrawingLayer` (0x1ab0) is the first function of DrawingObjects.obj | cl 13.10 compiles a dllexport class's `??_G`/`??_E` at its definition only if `operator delete` is already defined; otherwise they go to the end of the object. The original defined the inline engine operators after the class headers. `KERNEL_DEFER_OPERATORS` (new in Kernel.h) skips Kernel.h's inline operators, and the TU defines them itself (`Kernel/EngOperators.h`, or explicitly) after its headers. |
| DrawingObjects.obj ends with the dtors, derived ctors, `CDrawingPrimitive::Render`/`SetPoints` and `CDrawingLines::Render` | DrawingObjects.cpp defines `operator delete`/`delete[]` only at its end. A function that calls a not-yet-defined inline function is deferred to the end of the object. |
| Which operators each TU defines | It must be exactly the ones the original defined. The unused but emitted operator COMDATs (e.g. plain `operator new`, `operator new[](size, file, line)`) are discarded by /OPT:REF. They still change two things: their relocations count toward link's `.reloc` VirtualSize, and they shift which copy ICF keeps for the SetMaterial pair. The matching set: DrawingBase.cpp has only `new(size, file, line)` and `delete`; DrawingObjects.cpp has `new(size, file, line)` (no `new[]`: `new(f, l) T[n]` uses it) plus `delete`/`delete[]` at the end; DrawingLayer.cpp includes EngOperators.h. |
| Order of `CDrawingPrimitive`'s inline members (SetMaterial, SetScale(c, s), GetPoints) | In-class inline members are emitted in declaration order. |
| Member string copies (`mov [edx+ecx],al`, with the member stored before the loop) | `char *p = (char *)EngAlloc(...); strcpy(m_pName = p, src);` |
| EllipseArc's stack temporaries | Each loop uses its own `float a` instead of stepping the `a0` parameter. |

## Header notes

* `DrawLib.h`/`DrawingBase.h`/`DrawingObjects.h` make the small members inline only under
  `DRAWLIB_EXPORTS` (`DRAWLIB_INLINE`). For sh3.exe they stay plain dllimport declarations, as its
  imports require.
* Layouts are complete:
  * CDrawingObject `m_fRect[4]`;
  * CDrawingBitmap crop, material and `Quat` color;
  * CDrawingPrimitive points, draw list, rotation/scale centres;
  * CDrawingText;
  * CDrawingLines with the local `CLinePoint` list.
* `DrawingObjects.h` defines `struct sPoint` (0x3c bytes, 15 floats), guarded by
  `KERNEL_SPOINT_DEFINED`. Kernel.h only forward-declares it, so the definition could move there.
