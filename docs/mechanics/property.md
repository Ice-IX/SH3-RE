# Runtime property descriptions (property.dll)

`property.dll` lets an engine class describe its data members, so that the editor can show
them and the engine can save and load them by name. A plugin defines one `CRuntimeProps`
object per class (an `sRuntimeClass` of Kernel.dll). Its constructor calls
`ExportClass(name, comment, category, props)` with a tree of `CProperty` nodes, one per member.

Many SH3 plugins use it, among them BezierWaypoint, movietex, anim, Particles, EventCamera and
the sound modules; the other docs here list each class's properties. sh3.exe itself does not
import it.

Source: `src/silenthunter_root/silenthunter3/src/property/property.h` and `property.cpp`.
Notes: `re/archive/docs/property.md`.

## Node types

| class | describes | value in the saved data |
|---|---|---|
| CGroupProp | a struct; `ExportClass` makes the root a group of type "class" | the children's named records |
| CArrayProp | a fixed array of n elements | one `[size][value]` per element |
| CAllocListProp / CListProp | a heap array: pointer member plus count member; reallocated on load when the count differs (allocator callback or EngAlloc, zeroed) | one `[size][value]` per element |
| CCopyProp | a block of n bytes (int, float, struct, enum...) | the bytes |
| CAllocCopyProp | a heap block with a size member | the bytes |
| CStrProp | a char array | NUL-terminated string, truncated to the array |
| CAllocStrProp | a heap string | NUL-terminated string |
| CInstanceProp | a pointer to another runtime instance | its 8-byte object ID (+ nested data) |
| CRuntimeProp, CPropertyProp | nested levels of a reference: a sub-instance by ID; a named property of it | ID; `[uint32 id][name\0]` |

Each node has:

* a name and a type text: the C-like type the editor shows, e.g. `float`,
  `enum{A, B}`, `struct {float x; ...}`;
* a comment;
* the member's offset, written in the sources as `&((T *)0)->member`.

## Data format

* `GetData(instance)` returns `[uint32 n][records]`.
* A named node stores the record `[uint32 size][name\0][value]`, where `size` counts the name
  and the value.
* `Load(instance, data)` matches records **by name**. Missing or unknown records are skipped,
  so members can be added or reordered without breaking old data.
* `CRuntimeProps::GetInfo` (cached) produces the class description for the editor:
  `[total][len][declaration text][GetData of a freshly created default instance]`. The
  declaration text has the form `class\r\n{\r\n <type> <name>; /*comment*/ ... }`, with array
  sizes written as `?{n}` placeholders.
* `FindProperty(instance, "a->b->c")` finds a node and member address by path.

## References

A `CInstanceProp` is saved as the target's object ID. On load:

* a non-zero ID is handed to Kernel's late binding (`sRuntimeInstance::Bind`). The pointer is
  filled in when the target exists, possibly later in loading. A resolve callback, if any, is
  then called.
* Nested `CRuntimeProp` / `CPropertyProp` levels then resolve a sub-instance of the bound
  object by a further ID, or store a property name of it.
* Saving an unresolved reference writes the ID of the pending bind.

## Open points

The `sBind` record of Kernel.dll is only known in the members used here.
