# Codegen recipes for cl 13.10.3077 (sh3.exe)

Findings from minimal experiments under `re/experiments/codegen/`. Each recipe was checked
byte-for-byte against `E:\SH3\vanilla\sh3.exe.vanilla` with `experiments/codegen/cmpfn.py`.

Experiment helpers (all in `re/experiments/codegen/`):
* `cl.py file.cpp [--extra "/Dx /Oy-"] [--func substr]` compiles with the Mission flags and prints
  the `/FAsc` listing. **In Git Bash, set `MSYS_NO_PATHCONV=1`**: otherwise a single-token
  argument like `--extra "/Ob0"` is silently rewritten to `C:/Program Files/Git/Ob0` and the flag
  never reaches cl. Several earlier "flag X has no effect" conclusions may have hit this.
* `cmpfn.py obj symbol-substring va` compares one compiled function with the original, masking
  relocated fields.
* `match_copy.py tree/.../X.cpp` runs sh3match on a *copy* of the source tree in
  `experiments/codegen/tree` (progress output goes to `tree/_progress`). Use it to try
  shared-header changes without touching the real tree. Refresh the copy before reusing it.
* `variant.py file tu addrs old new ...` applies a text replacement to a file in the copy,
  runs the match, then restores the file.
* `scan_impreg.py`, `scan_impsym.py` give per-DLL and per-symbol statistics of `mov reg,[IAT]` /
  `call reg` (cached) versus `call [IAT]` (direct) in the original image.

---------------------------------------------------------------------------------------------

## 1. Import address caching (`mov edi,[__imp_X]` ... `call edi`)  -- SOLVED

**Rule.** cl 13.10 register-caches the IAT slot of an ordinary out-of-line `dllimport` function
whenever the register allocator finds it profitable (typically 3 or more calls). It **never** caches:

* an imported function whose return value is `float`/`double` (x87 return); this is automatic
  and needs no source change, e.g. `fastsin`, `fastcos`, `CIniFile::GetPrivateProfileFloat`, `atof`;
* **an inline member function of a `dllimport` class that is not inlined**. The call is then
  emitted as `call [__imp_X]` at every site, never cached. This is what the SH3 engine headers
  do for `SIDNet` (ctor, `operator=`) and for some Kernel members.

Natural example of the same rule: `std::string::operator=` from msvcp71 under `/MD`. Its body
is inline in `<xstring>` but too large to inline, so it compiles to direct `call [__imp_??4?$basic_string...]`
three times in a row (`experiments/codegen/imp8.cpp`). The original shows the same thing
(0x48bdf0: 14 uncached calls).

No compiler option changes this. Tested `/Os /O1 /Ox /G5 /G6 /G7 /GB /Oy- /Ob0 /Ob1 /Ob2 /Op
/Oa /Ow /Zi /EHsc /GS /Gy- /GF-` (with MSYS_NO_PATHCONV set): an out-of-line dllimport is
cached under all of them. Declaration form makes no difference either: dllimport on the class
or on the member, an extra imported copy ctor, or an inline wrapper all still cache (`imp2.cpp`).

Evidence from the whole original image (`scan_impsym.py`). These symbols are *never*
register-cached, although many functions call them 3 to 13 times:

| symbol | cached in | functions with >=3 uncached calls |
|---|---|---|
| `MsgNet::SIDNet::SIDNet()` | 0 | 4 (0x4c78e0: 13 calls) |
| `MsgNet::SIDNet::operator=` | 0 | 4 (0x4c78e0: 13 calls) |
| `sAutoPointer::Get()` | 0 | 7 (13 with >=2) |
| `sAutoList::Link` | 0 | 4 with >=2 |
| `sVirtual::sVirtual()`, `~sVirtual()`, `~sAutoPointer()` | 0 | 0x4c3eb0 (6), 0x4c4050 (6), 0x4c2260 |

Other imports of the same DLLs are cached normally, e.g. `sAutoPointer::sAutoPointer()` (6
functions), `sAutoPointer::Assign` (4), `GetDefaultIDManager` (9), `EngFree` (67).

**Recipe.** In the engine header, give these members an in-class body and mark them
`__declspec(noinline)`. The body is never emitted into the object: no local COMDAT, only the
`__imp_` reference. Decorated names do not change.

Before (cached, wrong):
```cpp
struct __declspec(dllimport) SIDNet {
    unsigned short id; unsigned char mac; unsigned char world;
    SIDNet();
    SIDNet& operator=(const SIDNet& o);
};
void CCreateRndGrpInstMsg::Init(SIDNet to, SNetEntity* g, SNetEntity* i, int n)
{ m_id = to; m_group = g->m_netID; m_inst = i->m_netID; m_count = n; }
//  push esi / push edi / mov edi,[__imp_??4SIDNet...] / ... call edi x3
```
After (matches 0x4c4ab0 and 0x4c4b80 byte-for-byte; `experiments/codegen/imp5.cpp /DRECIPE`):
```cpp
struct __declspec(dllimport) SIDNet {
    unsigned short id; unsigned char mac; unsigned char world;
    __declspec(noinline) SIDNet() { id = 0xFFFF; mac = 0xFF; }
    __declspec(noinline) SIDNet& operator=(const SIDNet& o)
        { id = o.id; mac = o.mac; world = o.world; return *this; }
};
//  push esi / mov esi,ecx / ... call [__imp_??4SIDNet...] x3
```
A plain in-class inline body (without `noinline`) is simply inlined under `/Ob1` and `/Ob2`, so
that is not the original form. A body the inliner refuses for another reason (e.g. one containing
`__asm`) behaves the same as `noinline`. The original's exact spelling is unknown, but
`noinline` reproduces it. Bodies need only be plausible; they are never emitted into sh3.exe.

**Required project-wide change** (owned by the headers effort and the Mission
`_pending_engine_decls.h` owner; not applied by me):
* `MessageNet/IMessageNet.h` and `Mission/_pending_engine_decls.h`: `SIDNet::SIDNet()` and
  `SIDNet::operator=` become `__declspec(noinline)` in-class bodies, as above. Do the same for
  the other never-cached SIDNet members if they turn up (`IsNil`, `SetNil`, `operator==`,
  `SIDNet(ushort, uchar)`): check with `scan_impsym.py 2`.
* `Kernel/Kernel.h` and `Mission/_pending_engine_decls.h`:
  ```cpp
  struct __declspec(dllimport) sVirtual {
      __declspec(noinline) sVirtual() {}
      __declspec(noinline) virtual ~sVirtual() {}
      ...
  struct __declspec(dllimport) sAutoPointer : public sVirtual {
      sAutoPointer();                                   // stays out-of-line: it IS cached
      __declspec(noinline) virtual ~sAutoPointer() {}
      __declspec(noinline) sRefTarget* Get() { return 0; }
      void Assign(...);                                 // stays out-of-line: it IS cached
  ```
  `sAutoList::Link` is probably the same (never cached), but I have not verified it against a
  function.

Measured effect (Mission TUs compiled in the patched copy versus the unpatched copy):
MisNet 215 -> 247/255, MisFight 56 -> 57/64. No TU regressed (Logging, MisContacts,
MisEvTrigObj, MisSelection, MisUnitsConfig, MissionGenerator, PlatformsInfo unchanged).
After the change these compile byte-identical to the original even where the sh3match binder
still pairs annotations wrongly: all six MisNet `Init`s 0x4c4ab0-0x4c4bd0, MisFight 0x4c0460
`FindSelectedWeapon`, 0x4c2260 `CGunCrewTask` scalar deleting dtor and 0x4c4050 `~CCrewAI`. The
remaining MisFight diffs (0x4c1700 `Start`, 0x4c2200 ctor) are store ordering (item 2).
SubCmd InstantSave (0x510d70, `sh3commands/InOutCmd/SubCmd.cpp`, `operator=` cached in ebp
across a loop) **MATCHES** once `SIDNet()`/`operator=` in `sh3commands/InOutCmd/SubCmd_decls.h`
get `__declspec(noinline)` bodies. SubCmd goes from 40 to 41/45 in the copy. Every private copy
of the SIDNet declaration (Mission `_pending_engine_decls.h`, sh3commands `*_decls.h`, the
real `MessageNet/IMessageNet.h`) needs the change, or better, they should all include one
corrected header.

---------------------------------------------------------------------------------------------

## 3. Scalar deleting destructor with the dtor body inlined  -- SOLVED

Context: sh3.exe objects are built without `/EHsc`. Mission and sh3commands use `/O2`; SH3 uses `/O2 /Ob1`.

* **0x40d5b0** (implicit dtor of a `CMessage, ISaveLoad` message): matches as written in
  `src/tests/headers/test_vtables.cpp` once it is compiled **without `/EHsc`**. With `/EHsc`
  (cc.py's default flags) cl does not inline `~ISaveLoad`/`~CMessage` into `??_G`. The headers
  test should compile with `/nologo /c /O2 /Ob1 /MD /W3` (no `/GS /EHsc`).
* **0x482e30** (`TstMsgA`, in-class `virtual ~TstMsgA() { if (!m_ObjID.IsNil()) GetDefaultIDManager()->ReleaseID(m_ObjID); }`):
  **cl inlines a non-trivial inline dtor into `??_G` only if something else in the TU also
  references the dtor.** When `??_G` is the only user, it emits `call ??1X` instead. A body
  with one call and no branch is inlined regardless; a body with an `if` or two calls is not.
  `/Ob1` versus `/Ob2` makes no difference for an in-class dtor. (An out-of-line non-inline dtor
  is inlined at `/Ob2` but not at `/Ob1`.)

`experiments/codegen/deldtor4.cpp`, same class and body, `/O2`:
```cpp
struct X1 : CMessage { SIDNet m_ObjID; X1(); virtual ~X1() BODY };   // only ??_G uses ~X1
X1::X1() : CMessage(false) {}
//  ??_GX1: call ??1X1 ...                                -> 20 diffs vs 0x482e30

struct X2 : CMessage { SIDNet m_ObjID; X2(); virtual ~X2() BODY };
X2::X2() : CMessage(false) {}
void q2(X2* a) { a->X2::~X2(); }                        // any other use of ~X2
//  ??_GX2: vptr stores, IsNil, GetDefaultIDManager, ... -> MATCH 0x482e30

struct X4 : CMessage { SIDNet m_ObjID; X4(); virtual ~X4() BODY };
X4::X4() : CMessage(false) {}
struct X4D : X4 { int k; X4D(); };  X4D::X4D() { k = 0; }   // derived class -> MATCH
```
The use can come before or after the ctor. Typical real sources of such a use are a derived
class, a local or member instance, or an explicit `X::~X()` call.

**Recipe:** if the original `??_G` contains the dtor body and yours calls `??1`, the original TU
has another use of that dtor. Find and reproduce it (a derived class in the same TU is most
likely). Fallback that also matches: `virtual __forceinline ~X() {...}` (`deldtor.cpp V=1`,
matches 0x482e30 under `/Ob1` and `/Ob2`). `__forceinline` also forces inlining at every other
call site, so prefer the real use.

`~CCrewAI` (0x4c4050) was not a deleting-dtor problem: it matches once item 1's Kernel header
change is applied.

---------------------------------------------------------------------------------------------

## 2. Prologue store ordering (vptr store vs `xor reg,reg`)  -- NOT SOLVED

Cases: sh3commands ctor 0x50fa50 and dtor 0x50f6d0 (original: `mov [edi],vftable` then
`xor ebx,ebx`; ours has the reverse). MisFight `CGunCrewTask::CGunCrewTask` 0x4c2200 and
`Start` 0x4c1700: the original keeps the vptr store and member stores near source order, while
ours groups stores by the register holding the constant and sinks the vptr store.

Ruled out, each with the full TU in the copied tree, both functions still DIFF:
`/G3 /G4 /G5 /G6 /G7 /GB`, `/Ob0 /Ob1 /Ob2`, `/Os /O1`, `/Oy- /Oi- /Ow /Oa /Op`, `/Zi /Z7 /Zd`,
`/EHsc /GX /GS /GR /Gy-`; also cl 13.10.3052. Source changes: `NULL` versus `0`, qualified
statics, `int i` hoisted, dtor moved to the top or bottom of the TU, base ctor written with
an init-list. A small standalone copy of the dtor (`vptr1.cpp`) does put the vptr store first,
so the tie-break depends on something else in the full function (register pressure or temp
numbering). These are scheduling ties between independent instructions, and I found no lever.
(2026-11-10: in SH3Sound's constructors an array zeroed by a `for` loop and the statement order were the lever: item 40.)

---------------------------------------------------------------------------------------------

## 4. Loop rotation / operand order  -- partially investigated

### 0x4b29f0 `CContactsManager::SelectContact` (unrotated search loop)
The original is top-tested (`test eax,eax / je` at the top, `jmp` back, no alignment padding).
cl 13.10 rotates every form I tried (`experiments/codegen/loop1.cpp`): while+break, `for` with
return inside, `while` with return inside, `if (unit) {...}` wrapper, continue-style, `for(;;)`,
**goto loops**, the loop in a `static inline` helper, `/Os /O1`, and every
`#pragma optimize` letter (g/t/y/p/a/w/s, on and off). The 3052 compiler gives the same
result. Rotation happens in the backend, not in the front end (goto loops are rotated too).
Unexplained.

### 0x4b9c20 `CMisUnitsConfig::DistanceToPlayer` (inline distance evaluated twice)
Two separate differences:
* **Compare form.** The original uses `fld d / fcompp / test ah,5 / jnp skip`, which is
  NaN-aware and means "update unless `d < dist`". `if (d >= dist)` compiles to `test ah,1 / jne`.
  Write the test as `!(d < UnitDistance(unit, p))` (or the equivalent `!(UnitDistance(..) > d)`).
* **No CSE in the original.** Ours keeps the three differences of the first evaluation in stack
  spills (`and esp,-8` frame) and reuses them; the original recomputes everything from memory
  and has no frame. Not fixed by: `?:`/`__min` forms, `!(…)` forms, `UnitDistance` as
  inline/static/plain/`__forceinline`, separate dx/dy/dz locals, `/Op`, `/fp:precise`.
  Unexplained.

### 0x4b5320 `CPlatformsInfo::CPlatformsInfo` (sum order, `this` register)
cl canonicalizes the four-term sum. Every operand order, every parenthesization and accumulation
into a local all give identical code (6c,5c,4c then 7c; `this` in ebp). The original has 7c+6c+5c+4c
with `this` in ebx and `shl eax,2` after storing m_nInfo. This is a global register-allocation
difference, not an expression-order issue. Unexplained.

### Not investigated (out of time)
0x4b68b0 (rotated + strength-reduced index loop), 0x4b5af0/0x4b5820 (jump threading of the
`side == 1` re-test), 0x4b8920/0x4b8b10 (fld/fadd operand commutation).

---------------------------------------------------------------------------------------------

## Flag data points (Mission, all 9 TUs, total matching functions in the copied tree)

| flags | total |
|---|---|
| `/O2` (current build.json) | **474** |
| `/O2 /G5`, `/O2 /GR`, `/O2 /Zi` | 474 (no codegen change) |
| `/O2 /Ob1` | 462 |
| `/O2 /Op` | 456 |
| `/O2 /Ow` | 442 |
| `/O2 /Oa` | 429 |
| `/O2 /G7` | 310 |

Mission (and sh3commands: the non-inline `SH3Commands::Stop` is inlined into the dtor
0x50f6d0) is built with **plain `/O2`**, whose default inlining level in 13.10 auto-inlines
functions not marked inline in the same TU. `/Ob1` is right only for the SH3 project. /Ob1
versus /Ob2 has no effect on import caching (item 1) or on the in-class dtor rule (item 3).

---------------------------------------------------------------------------------------------

Items 5-9 come from FileManager.dll (`/O2 /MD`, Steam original), checked with `re/tools/fm_variant.py`
(`sym:addr` mode) and `fm_vshow.py`; minimal loop experiment in `experiments/codegen/fm_loop/rot.cpp`.

## 5. A member the original re-reads after a check that cl would CSE  -- SOLVED

0x10005760 `CIniFile::FindSection`: `s = m_pLastSection; if (s && ...strcmp...) return s;
m_pLastEntry = 0; if (m_pLastSection) { s = m_pLastSection->next; ...`. cl keeps the first read
in a register and tests it again (`test edi,edi`); the original reloads `[esi+0x108]`. Statement
order, `this->`, splitting the condition, `NULL`/`0`, storing the other member through a pointer
or `memset` do not help (the last two also move the store above the reload). What works: make
the **first** read go through a reference or pointer to the member, keep the later reads plain:
```cpp
strSection *&last = m_pLastSection;      // or: strSection **pp = &m_pLastSection; s = *pp;
strSection *s = last;
if (s && s->hash == h && s->name && !strcmp(s->name, buf)) return s;
m_pLastEntry = 0;
if (m_pLastSection) { s = m_pLastSection->next; ... }   // reloaded, load before the store
```
cl does not value-number `*(&member)` and `this->member` as the same expression. (The
original's spelling is unknown; any indirection on the first read reproduces it.)

## 6. Unrotated (top-tested) loop: `goto` to a label in front of the `while`  -- SOLVED

Item 4 found no way to stop cl from rotating a loop. A `goto` from inside the body to a label
placed directly before the `while` (instead of `continue`) does it: the test stays at the top
and every back edge is a `jmp` to it, no alignment padding.
```cpp
int f_while(char *b) { int i = 0;                 //  rotated: test at the bottom (jl)
    while (i < 100) { int c = get(); if (c == 1) { b[i++] = 'x'; continue; } b[i++] = (char)c; }
    return i; }
int f_goto(char *b) { int i = 0;                  //  top-tested: cmp/jge at the top, jmp back
top:
    while (i < 100) { int c = get(); if (c == 1) { b[i++] = 'x'; goto top; } b[i++] = (char)c; }
    return i; }
```
One `goto` among several `continue`s is enough to keep the top test. 0x10005dc0
`CIniFile::CreateIniData` goes from 735 to 710 bytes (= original size, same block layout) with
this; what remains there is register assignment. Worth trying on the item-4 cases (0x4b29f0).

## 7. Class object returned by a call: `T x; x = f();` versus `T x = f();`  -- SOLVED

For an iterator (struct returned through a hidden pointer, e.g. `std::map::find`),
`T it = map->find(k);` constructs in place and the code then re-reads the local
(`mov eax,[esp+N]`); `T it; it = map->find(k);` uses the returned pointer (`mov eax,[eax]`) and
stores the copy. 0x10005760/0x10005a80 (FileManager) need the assignment form. Also: the
original's out-of-line `_Tree` member called there is `find`, not `lower_bound` (it re-checks
the key: `_Lbound` + `if (where == end() || key < where->key) return end()`); `lower_bound`
gets inlined, `find` does not.

## 8. Local copy of a field changes load scheduling / register choice  -- SOLVED (cases)

* 0x10006980 `CArchiveProto::FileRead`: `int n = f->nSize;` then using `n` (instead of
  `f->nSize` four times) moves the load above `push edi` as in the original.
* 0x10002390 `CBigFileManager::OpenBigFile`: `unsigned int size = attr.nFileSizeLow;` after the
  `!attr.nFileSizeLow` test keeps the size in a register (302 -> 68 differing bytes; the
  remaining diffs are an esi/edi swap).
* 0x100073d0 `CStdFile::Write`: statement order of independent updates
  (`buf += a; size -= a; m_nPos += a; written += a;`) picks the scratch register (edx vs esi).

## 9. Data placement: a function-local static gets its own .bss section  -- SOLVED

`static char buf[0x1000];` inside a function is emitted in a separate `.bss` section of the
object, after the TU's main `.bss` (which holds the file-scope uninitialised, `= 0` and
dynamically initialised variables, see cl-data-order.md). FileManager BigFile: the original has
`ms_pIBFManager` 0x1000d0c8, `s_BigFileManagerInit` 0x1000d0cc, the copy buffer 0x1000d0d0; a
file-scope buffer comes first in the main `.bss` (sh3match then reports 3 reloc errors on
`BigFileAddDir`, whose bytes are identical: it places each object data section at one base by
majority vote, and the other two variables outvote the buffer), the function-local static
reproduces the original order.  General hint: when a static buffer used by one function sits
*after* the TU's dynamically initialised objects, it was a function-local static.

## 10. Operand registers of `base + size` and a scheduling tie in a return tail  -- SOLVED

StateMachine.dll 0x10001060 `CMemInStream::ReadString` (`re/docs/statemachine.md`). Two
same-size differences, both fixed by the *shape* of the code, not by expression spelling:
* **`for` instead of `do ... while`.** The original loads `m_nSize` into the destination register
  of `add` and `m_pBase` into the other (`mov ebx,[ecx+0xc]; mov ebp,[ecx+4]; add ebx,ebp`). A
  `do { if (end || !*cur) break; ...; n++; } while (n <= max);` loop gives the opposite registers
  for every spelling of `m_pBase + m_nSize` (operand order, `&p[n]`, integer casts, `int`/`size_t`
  types: 104 variants, all identical). `for (n = 0; n <= max; n++) { ... }` reproduces it. (So
  does reading `m_nSize` through a reference local, see item 5.)
* **One exit through a result local.** With `dst[n] = 0; m_pCur++; return n + 1;` cl schedules
  `inc edx` (m_pCur) before `inc eax` (the result) in the epilogue; the original has them the
  other way round. Every reordering of those three statements, `++n`/`n++` forms, a separate
  `r = n + 1` before the store, etc. gives the same code. What works is a single return of a
  local assigned in each branch:
  ```cpp
  unsigned int r;
  if (n > max || m_pCur == m_pBase + m_nSize) { dst[n - 1] = 0; r = n; }
  else if (*m_pCur) r = n;
  else { dst[n] = 0; r = n + 1; m_pCur++; }
  return r;
  ```
  (`r = n + 1` must come before `m_pCur++`; after it, the old order comes back.)
Harness: a small TU with only the class and the function, compiled with the DLL's flags and
compared with the original bytes (the function has no relocations).

## 11. Ties decided by symbol creation ordinals (mod 64): "unrelated" header edits flip a match  -- SOLVED (pin)

Symptom: a function matches or not depending on edits far away (a header gains a declaration,
another agent edits Kernel.h), and a match "flips from run to run" while headers are being
edited concurrently. cl itself is deterministic: on a frozen copy of the tree the same source
gives the same bytes regardless of `/Fo` path, TEMP, environment size or parallel runs.

**Mechanism (measured, `re/experiments/gamelib/tie/`).** c1xx numbers every symbol it creates
(declarations, typedefs, struct tags, parameters, locals; *not* macros, comments, blank lines;
identifier length and spelling do not matter, nor how many declarations share a line). Some c2
register/scheduling ties are broken by these ordinals **mod 64**: sweeping n unused declarations
in front of the code gives an exactly 64-periodic MATCH/DIFF string (e.g. Env 0x50b2b0
`MMMDMDMMDMMMDDDDDDMMMMMMMMMMDDDDDDDDDDDDDDDMMDMMMMMDMMDMMMMMMMMM`, 37/64). Only the ordinals of
particular symbols the function uses matter, and they get their ordinal at a specific place:
* **a string literal** (incl. `__FILE__`) where the TU first mentions it (the first function
  that uses it, not the header that declares nothing about it);
* **in-class inline member bodies** (and their parameters) at the closing brace of the class;
* plus a fixed reference (compiler built-ins) that nothing in the source can move.
Locals of the function itself and header declarations it references did not matter in the two
cases studied. Find the relevant symbols by bisection: insert ~40 typedefs at file-scope points
(after `#line` lines of the `/P` output, which is compilable as a .cpp) and bisect for where the
effect stops (`bisi.py`, `bis.py`); then confirm with `robust.py` (64-residue sweep at an anchor)
and `posgrid.py` (sweep at evenly spaced header positions).

**Recipe: pin the ordinals before the first `#include`.** Mention the literals in an unused
inline function at the top of the .cpp, then set the residue with a list of typedef names
(nothing is emitted; function order, data and the other matches are unchanged):
```cpp
inline void EnvLiteralPin(const char **p) { p[0] = "Data/Terrain/Terrain.cfg"; p[1] = "Terrain"; ... }
typedef int EnvPin0, EnvPin1, ...;   // number of names chosen by a 0..63 sweep
#include <stdio.h>
```
* Env.cpp, CTerrainTypes ctor 0x50b2b0 (reload order after EngFree in the inlined
  TVector::push_back): its 17 literals pinned above a 12-name typedef (8..17 names match). With the
  pin, 63/63 at every position between the pin and the function (all headers, the TU, inside the
  ctor). The TVector.h `__FILE__` literal does not need pinning. **Fully independent of headers.**
* gameinfo.cpp, QueueMessage 0x4ef9e0 (edx/edi of the final `Insert` call): depends on the
  `__FILE__` literal (first used by the CGameInfo ctor, line 417) *and* on the end of
  `struct CMsgRecord` in gameinfo.h (its inline ctor is inlined). Unpinned it flipped with
  anything between those two, e.g. gameinfo.h edits after CMsgRecord or gameinfo.cpp's first 400
  lines. `inline const char *GameInfoFilePin() { return __FILE__; }` before the includes leaves
  only the distance pin -> CMsgRecord, which matches for 43 of 64 values; 17 typedef names put
  it in the middle, so engine-header / gameinfo_decls.h edits of up to +-21 declarations (net)
  keep it. Fully robust would need the pin next to CMsgRecord in gameinfo.h (shared header).
  `__LINE__` layout: `game_gameinfo_layout.py` absorbs the extra lines.
* scene.cpp CreateUnitObject 0x4db4e0 is **not** ordinal-sensitive: 63/63 at 16 positions over
  the whole preprocessed TU (and the cast-free and whole-expression-cast forms both match). The
  "flip" noted in TU_MAP pass 5 was a real semantic change of the headers, not a tie.
* PageVideosettings Message 0x471cd0 (retuned 4 times as a bare typedef pin): the string was the same at every
  insertion point from line 1 to directly in front of the function, so the critical ordinals are created inside
  the function (its 9 literals). A typedef pin after the includes cannot help such a case; the literal pin
  before the includes (all 9 needed) makes it 64/64 at every later position.
* PageCareerMain Message 0x44fe50: critical = the `extern CMenuStrings g_MenuStrings;` declaration in
  menubase.h plus the function's 2 literals. A **redeclaration** before the includes
  (`class CMenuStrings; extern CMenuStrings g_MenuStrings;`) takes the declaration's ordinal there; with it
  and the literal pin, 64/64 at every later position. Header declarations can thus be critical too.
  Tools (`re/experiments/gamelib/tie/`): `hxp.py` (`--pp` writes a TU's `/E` output; compiles a .i with the
  SH3 flags and compares one function), `sw_i.py` (64-residue sweep / grid / bisection on a .i, `bisectx`
  also tries declaration lines), `ordsweep_at.py` (sh3_ordsweep variant: typedefs on a given line, prefix or
  `--suffix`, same backup/fsync/finally discipline).
How to tell: if 0..63 extra `typedef int x;` at the top of the TU (on one line, so `__LINE__` stays)
give a mixed string, it is this effect; choose a pin rather than a source variant (source
variants only move the window: 4 spellings of QueueMessage's Insert call gave the same string).
Never pad with `int x;` (that defines .bss data); typedef names emit nothing.

## 12. Large inline callee (TVector::resize in push_back) inlined only after a `for` statement  -- SOLVED (rule)

SimData.dll, CDefaultSideList::Load 0x10005130 (Sides.obj was -0xc0): the original inlines
`TVector<long>::resize` into both `m_dates.push_back`s but calls the `TVector<void *>` one
(`m_entries.push_back`, first loop). cl 13.10 (/O2) never did that for our source, whatever the
flags (/Ob2, /G5-7, pragmas), PCH placement (no PCH, TVector.h in or out of StdAfx.h) or the
`template class __declspec(dllexport) TVector<void *>` -- none of these matter.
Probes (`E:\SH3\build\probes\tvector\`, p1..p9 and the `var.py` driver over the real TU):

**Rule (measured):** a push_back call site gets resize inlined only if it is parsed **after the
end of a `for` statement that has both a condition and an increment clause** (`for (init; cond;
incr)`), anywhere earlier in the same function. Sites before such a `for`, or inside the first one
(its end not yet reached), call resize. What does *not* count: `while` and `do-while` loops,
`for` without a condition (`for (;; incr)`) or without the increment (`for (init; cond;)`), loops
inside an inlined callee (SideChangedDate's loop, inlined, does not count), straight-line code of
any size. An empty dead `for (int k = 0; k < 0; k++);` at the top makes *every* site inline
(also the exported void * one). Caller size, number of sites and the dllexport instantiation are
irrelevant (8 straight-line push_backs: none inlined; 2 sites after a tiny `for`: both inlined).
Second condition seen: the site itself was inside a loop body in every inlined case (a dead `for`
followed by two straight-line push_backs, p10.cpp: neither inlined) -- so "in a loop, after a
completed full `for`". The mechanism inside cl is not known; the rule is what the probes show.
Reading the original: a function that inlines resize at some sites and calls it at earlier
ones has a completed `for` statement between them in the source.

Applied: Load's date checks are written out as `for (j...; j < m_dates.size(); j++)` loops
(SideChangedDate's body, the source the original was compiled from) instead of calling
SideChangedDate; the first loop stays the `if (...) { int n = 1; do ... while }` form (the
`mov edi, 1` after the `je`). The pushed value needs an rvalue temporary
(`push_back((int)e->m_nEndDate)`; `+ 0` gives the same): the original reads it before the
capacity check (`mov edx,[edi+0x14]; mov [esp+0x14],edx`), a reference to the field is read after
the inlined resize. Result 679 bytes, 0 non-reloc differences.

CPlatform::Load 0x1000efb0 (Platforms.cpp): three `if { int i = 1; do ... while }` loops, resize
called for m_loadouts, inlined for m_equipment/m_sensors -- no `for` in the known source between
them, so an **inline pin** `for (int k = 0; k < 0; k++) ;` (no code emitted) sits after the
loadouts loop. Use the same pin wherever the original inlines resize after a point that has no
visible `for`; prefer a real `for` from the function's logic when one fits (Sides). CRandomUnitGroup::Load
(RandomUnits.cpp) has the same shape and the same pin. cl removes any side-effect-free loop
(`for (k = 0; k < v.size(); k++) ;`), so the original statement may be any such loop (e.g. a debug
check compiled out in release). The `lea reg,[this+off]` / `mov [esp+x],1` order in the preheader of
these `if { int i = 1; do ... while }` loops comes from a pointer local declared first in the `if`
block: `TVector<void *> *v = &m_loadouts; int i = 1; do { ... v->push_back((void *&)l); ...` (simdata.md,
sixth pass).

---------------------------------------------------------------------------------------------

## 13. Record pointer idiom: `imul t / lea r,[t+sym]` versus `imul r / add r,sym`  -- SOLVED (rule, 2026-11-10)

**Solution (worker RP13, 2026-11-10): the original indexes a *local alias of the global array*.**
Write `SCrewRec* crew = g_Crew;` and access the record in index form through it: `crew[i].field`,
`&crew[i]` as a call argument, `crew[b] = *CrewPtr(a)`, or a named element pointer defined *after* an
index-form access (`if (crew[i].kind == 0) { SCrewRec* r = &crew[i]; ...}`). This gives the original's
`mov eax,i / imul eax,eax,0xe4 / lea r,[eax+sym]` followed by `[r+off]` field accesses. Probes:
`re/experiments/recptr/q1..q4.cpp` (`python run.py qN.cpp [name...]`; compiles with the SH3 flags through
cc.py/cltmp and prints the listed functions).

Why: it is item 27 rule 3 again. While cl decides whether to fold the address into each access or to
materialize it, `crew` is still a register, so `crew + i*0xe4` is a two-register address. cl computes the
offset `t` into a scratch register (eax), forms the address once with `lea r,[t+crew]`, and sends every
use through r. Constant propagation replaces `crew` by the symbol only after that, so the result is
`lea r,[eax+sym]`. With the global itself (`g_Crew[i].f`) every access is a one-register `[t+sym+off]`,
and cl folds it into each use: no lea. A named pointer `SCrewRec* r = &g_Crew[i]` (or `= &crew[i]`, `=
crew + i`, with no earlier index-form access) is an ordinary assignment, computed in place as `imul r /
add r,sym`.

| probe | form | result |
|---|---|---|
| q1 A-J | `R* r = &g_Crew[i]` / `g_Crew + i` / `R&` / accessor / unsigned / char* cast / copy of i / two pointers | `imul edx / add edx,sym` (or everything folded) |
| q1 C, E, F | index form on the global `g_Crew[i].f` (also after a pointer definition) | folded `[edx+sym+off]` at every use |
| q2 I, J; q3 C, G, J | `R* base = g_Crew;` then `(base + i)->f`, `(&base[i])->f` or `base[i].f` | **`mov eax,esi / imul eax / lea edx,[eax+sym]`**, the original's 0x41da30 exactly |
| q2 H; q3 A, B, D, F, H | `R* base = g_Crew; R* r = &base[i]` / `base + i` / `r = g_Crew; r += i` / inline `CrewBase()` | in place (`add edx,sym`) |
| q3 E, I | `CrewBase() + i`, `g_Crew + i` | in place |
| q4 A, B | index-form access first, then a named pointer (base local or global) | folded first access, then `lea eax,[eax+sym]` (old rule 2) |
| q4 C, D | base local with an unsigned index; 256-byte records | lea (with `shl eax,8` for the power of two) |
| q4 E | base local, a single field access | folded (nothing to share) |
| q4 F, H | base local, two field stores; a store plus `&crew[i]` passed to a call | lea, then `[eax+off]` |
| q4 G | `R* crew = m_own` (a `this` member array) | `lea edx,[eax+ecx+off]`, a register base anyway |

When it applies: the original has the lea and the following accesses go through the lea'd register
(`[r+0x38]`, `[r+0xa0]`). That is the case whenever a function uses the same record more than once.
Wherever the original folds `[t+sym+off]` into every access, keep the index form on the global
(ShowPoolList 0x4178e0) or a named pointer for in-place `add` (the 0x41e830 case 2 loop). For a pool
pointer, which is already a register base, `p->e[k].f` in index form twice with no named element pointer
gives `lea r,[t+p]` with the `e[]` offset 0xc kept in the displacements (`[r+0x54]`). That is ShowPoolEntry
0x4182a0; a named `SCrewRec* e = &p->e[k]` puts the 0xc into the lea.

Applied in PageBarracks.cpp (`SCrewRec* crew = g_Crew;`, 148 -> 165/216, see its TU map, section
"Record-pointer idiom solved"): RefreshCrewIfDue 0x41da30, CrewSkill 0x41bff0,
UpdateRestMark 0x41bea0, HasTarget 0x41bce0, RefreshCrew 0x41d950, UpdateCategoryIcon 0x41e2e0
(`crew[cat + 2].f`), ResetCrewStats 0x41add0 (the grade is re-read in each table index), TrainCrew 0x418640
(`Train(&crew[i], ..)`), AddFatigue 0x418800 (a named pointer after the `crew[i].kind` test), AddFatigue2
0x4188a0, ResetCrewIcons 0x41b1c0, TickRecovery 0x427af0, ShowPoolEntry 0x4182a0, AssignOfficer 0x428370
(`SCrewRec* dst = &crew[b]; crew[b] = *CrewPtr(a);`: the address is lea'd and spilled as the original
does), ShowCrewIcons 0x427a30, TickCategory 0x42cdc0 and TargetBonuses 0x41be00. ResetCrewState 0x435300 went
from 272 bytes to 0 bytes plus 1 reloc. Not solved by it: SwapCrew 0x419420 (every
form either keeps b's pointer in place or folds its id load; b is in esi where the original has ebx),
MoveCrew 0x419000 / MoveToOfficer 0x428290 (their lea is the rule 4 flag-preserving kind) and
CountOfficers 0x427770 (60 -> 56 bytes, the tail cross-jump).

The older measurements follow. Rule 1 and the "unexplained" list below were written before the base-local
form was known. Read rule 1 as: a named pointer *defined from the address* is in place.

Symptom (PageBarracks, `SCrewRec g_crew[]`, 0xe4-byte records inside `g_CrewData`): the original
forms a record address as `mov eax,i; imul eax,eax,0xe4; lea esi,[eax+sym]`, sometimes with a field
load `[eax+sym+off]` before the lea; our `SCrewRec* r = &g_Crew[i];` gives `mov esi,i; imul esi; add
esi,sym`. Probes: `re/experiments/recordptr/p1..p20.cpp` (`sh cc.sh pN.cpp`, `python fn.py pN.asm
name`; `sweep.py` is a 0..63 typedef-ordinal sweep for probes).

**Measured rule.**
1. A *named* pointer (or reference) local whose definition is the address expression and which stays
   live is always computed in place: `imul r / add r,sym`. Nothing about the spelling changes this:
   `&a[i]`, `a + i`, `&i[a]`, `(R*)((char*)a + i*sizeof)`, `R* const`, `R&`, an inline accessor
   returning a pointer or a reference (with or without a named local inside), a static member accessor,
   casts through `void*`/a raw struct/a derived class, a standalone array vs. a member of a bigger struct
   (nonzero offset), extern vs. defined vs. static, signed vs. unsigned index, assignment vs. initialisation,
   declared at the top vs. at first use. Flags `/O2`, `/O2 /Ob1`, `/Ob0`, `/Ob2`, `/Ox`, `/G5`, `/GX` are all
   identical (`/O1` differs everywhere, irrelevant).
2. The lea form appears only when the address is a **compiler temp**: the offset `t = i*0xe4` is a
   CSE and the address `t+sym` is formed from it. Ways to get there:
   * a field access in index form comes first (`g_Crew[i].id`, or `int id = g_Crew[i].id;`), and a pointer
     `r = &g_Crew[i]` is defined/used after it: `imul eax / cmp [eax+sym+0x38],-1 / lea esi,[eax+sym]`
     (p20 forms D-G; this is the shape of 0x41e830 cases 0/1);
   * the same whole address is evaluated twice: two named pointers with the same init, a pointer
     reassigned with the same value, an inlined member call on the element (`g_Crew[i].Reset()`, `this`)
     or an inlined/out-of-line call taking `&g_Crew[i]`, or a struct copy operand `*CrewPtr(a)` (p3, p4,
     p5, p6);
   * a pointer local that is dead after its first use (copy-propagated away).
3. Whether a temp address is then **materialized** (lea into a register, uses `[esi+off]`) or
   **folded** into every use (`[t+sym+off]`) is a cost decision: folded when the uses are a few field
   accesses (p12, p13, p14), materialized when it is passed as a whole address (strstr argument, rep
   movs operand) or has many uses across calls (p3/p5 RefreshCrew replica). When a materialized temp has
   to survive a call, cl spills the *offset* and re-folds (`mov ecx,[esp+x]; mov [ecx+sym+0x38],eax`),
   never the address (p9 C/F/G, p11 S).
4. `lea r,[r+sym]` with the *same* register on both sides (0x419000, 0x41bce0) is a different thing: it is
   a flag-preserving `add` because the scheduler hoisted a `cmp` above it. Look for why the compare moved
   (frame/arg-slot layout in 0x419000), not at the address form.

**Recipe.** Original `imul t / lea r,[t+sym]`: write the first access to the record in index form
(`g_Crew[i].field`) and define the pointer after it, or make the address a temp of an inlined
call / struct copy. Original in-place `add`: one named pointer. Original `[t+sym+off]` everywhere:
index form or a pointer with few field uses. InitFigure 0x41e760 (`f[i].x` with a parameter base
`f`) is rule 2 with a register base: `lea esi,[eax+edx]`.

**Negative results / still unexplained.**
* 0x41d950 RefreshCrew: two pointers / reassignment produce the lea, but then cl puts the -1.0f store
  before `mov eax,2` (original: `mov eax,2` right after the lea): 9 -> 12 bytes. Store-order permutations,
  an inline helper with the 2 as an argument, a `two` local: no change; not ordinal-sensitive (flat sweep).
* 0x428370 AssignOfficer: every temp form gives `lea edi,[ecx+sym]` like the original, but the original
  spills the *address* (`mov [esp+1c],edi`, later `[ecx+0x38]`), and cl spills the offset in all of them
  (4 -> 30 bytes). A spilled named pointer is the only way to get `[ecx+0x38]`, and that is computed in place.
* 0x41e2e0 / 0x41da30 / 0x41bce0: the original materializes a temp with only 3-10 field uses (first use
  folded, the rest via the lea'd register); every form tried folds all of them (index form, two pointers,
  `CrewPtr(i)->`, inline `Busy(r)`, member helpers, `const` base pointer, reference base, casts).
* 0x41e830: forms E/G reproduce cases 0/1's folded id test + lea, but give `cmp [mem],-1` instead of
  `mov eax,[mem] / cmp eax,-1`, and loop alignment padding before case 1; case 2 (written as a pointer)
  is in place where the original has lea + `cmp [esi+0x38],-1`. All three loops are probably the same
  source; the register/cost decision differs per case in the original.
So the idiom is the CSE/temp mechanism above; what still decides "materialize vs. fold" for a temp with
only field uses was not found.

## 14. LTCG custom convention: which parameter gets ecx (Kernel.dll)  -- SOLVED (rule)

When link /LTCG gives a function a custom register convention, the parameter that arrives in
ecx is decided by the callee's own register allocation. It is not decided by declaration order,
by first use, or by use count.
* **The rule:** the parameter the allocator keeps in edi is passed in ecx (`mov edi, ecx` at
  entry).
* **What did not change it** (ActivateLight 0x10006c80): reordering the parameters, and changing
  which parameter is used first or most often.
* **What did:** fixing two unrelated codegen differences in the body.
  * A `* k * 2` that cl constant-folded; the original multiplies, then doubles with
    `fadd st,st`, written `2 * (x * k)`.
  * An x87 store of a float local where the original copies the member as an integer move,
    written `Range = l->range`.
  * With those fixed, the light pointer won edi and arrived in ecx, as in the original, and the
    caller LowRender went 80% -> 97%.
* **Lesson:** a wrong register parameter usually means the callee body differs. Match the callee
  first.
* **Probing caveat:** tiny /GL test pairs can't show this, because small callees get nearly every
  parameter in registers.

## 15. Float term order of a sum of products: explicit parentheses (Kernel.dll)  -- SOLVED (rule)

cl 13.10 gives every permutation of `a*a + b*b + c*c` the same evaluation order. Writing the
sum with explicit grouping, `(a*a + b*b) + c*c`, gives a different and controllable order. This
reproduced the original's compare in Affect@sConicLight (0x10006820):
`fabs(y)*y >= ((z*z + x*x) + y*y) * (fabs(k)*k)`.

Use parentheses only where a row differs. Adding them to a row that already matched broke a
later operand order.


## 16. .rdata order inside one LTCG object (Kernel.dll OTLENG_dx)  -- SOLVED (rule)

Measured with the quick relink and a content probe (see kernel.md, Session 2026-11-03
(TEXMGR/OTLENG data)).
* **List order.** An object's .rdata list is in reverse order of creation, newest first. It
  holds:
  * string literals, created at their first textual use;
  * function-local `static const` tables, created at their declaration. Within one function the
    last one declared comes first.
* **File-scope `static const` / `extern const` tables** form one block in definition order. The
  whole block sits at the list position of the *last* such definition. All the tables defined at
  the top of the file put the block at the end of the list; one table defined in the middle
  pulls the whole block there.
* **.data works the same way.** Function-local initialised statics go after the main .data, in
  reverse order of creation (FillModeMap .. FogModeMap, VSErrorText).
* **Applying the rule.** A table that sits among the strings in the original is a
  function-local static. A string that comes "too early" belongs to a later definition, e.g. a
  function-local `static char *msg = "..."`.
* **Open.** A second object's file-scope tables (TEXMGR's FormatColorBits..) land right after
  the first object's block when the first object references them. Moving their definitions
  changes nothing.


## 17. Zero fields stored from a register (`xor r,r` / `mov [m],r`): inline memset  -- SOLVED (rule)

**Symptom** (Menu NavMap: MakeMapQuad 0x4a31d0, DrawShape 0x4a61a0, UpdateLayers 0x4a9190). The original
fills `sPoint` vertices (Kernel.h, 15 floats) with runs of `xor eax,eax` (or ecx/edx), then six
`mov [esp+x],eax` stores, one run per vertex, covering exactly `su, sv, _unk_0x2c[0..3]` (+0x24..+0x38).
Each run has its own `xor`, and the register rotates eax/ecx/edx as the allocator frees them. cl turns every
spelling of `p.su = 0.0f` into an immediate store (`mov dword ptr [m],0`). In DrawShape and UpdateLayers
the `z`/`u`/`v` zeros of the *later* vertices are register stores too, while those of the first vertex are
immediates. Probes: `re/experiments/zerostore/` (`sh cc.sh pN.cpp` writes pN.asm with the Menu flags
`/O2 /Ob2`; `mq_*.cpp` are MakeMapQuad copies with the variants).

**Rule.**
1. `memset(ptr, 0, n)` with a constant n of 32 bytes or less is expanded inline as `xor r,r` followed by
   n/4 register stores. Each memset gets its own zero temp, so each one starts with a fresh `xor`
   (in a busy block the allocator gives consecutive memsets eax, ecx, edx, ...). From 44 bytes upwards it
   becomes `rep stosd` (p1 fI, p2 m48/m60).
2. Once such a zero register is live, a later float `= 0` store in the same block may be emitted from it
   (`mov [m],ecx`). Float zeros scheduled before the first memset remain immediates (p2 a2: p[0].z/u
   immediates, p[1].z/u from ecx). So "zero from a register" on fields that are *not* in a memset run
   is a side effect of a nearby memset, not a different source spelling.
3. Recipe: write the 24-byte tail of each vertex as `memset(&p.su, 0, 24);`, one per vertex, where the
   original's run is. Keep the other fields as float stores (`p.z = 0;` etc.).

**Related (MakeMapQuad).** With the zeros fixed, the remaining difference was that cl delayed `push esi /
push edi` to the join block holding the `out = q` struct copy (rep movsd), whereas the original pushes in
the prologue. The original source does the copy at the end of **each** branch (`out = q;` twice); cl
tail-merges the two copies, and since the uses of esi/edi are no longer below a join, the pushes go to the
entry. The same shape probably applies to SH3/Pages/MenuMovie.cpp MakeQuad 0x449330.

**Negative results** (all immediate stores, or not the original's shape):
* `p.x = 0.0f`, `= 0`, `int z = 0; p.x = z;` (constant-propagated): immediates.
* `*(int*)&p.x = 0` (and other int aliases): register stores, but cl CSEs a single zero for the whole
  function (one `xor`, or the zero kept in esi across the function in UpdateLayers), not one run per vertex.
* `p = P3()` (value-initialised POD temporary): the zero is built in registers and copied, with extra moves.
* struct copy from a `static const` zero object: loads from .rdata.
* `P3i(int, int, int)` inline ctor: immediate stores into a stack temp, then copied.
* `P3 v[4] = { 0 };`: `rep stosd` over the whole array.
* `memset(&p, 0, sizeof(sPoint))` (60 bytes): `rep stosd`.

## 18. One load for two stores, and a kept dead return value (Kernel.dll OTLENG_dx)  -- SOLVED (rule)

* **A chained assignment loads once.** `b->primCount = b->totalPrims = numVertices;` reads the
  member once and stores it twice, the leftmost target last. Two separate statements reload it.
  This matched sPointSpriteGeometry::CreateDrawList (0x10017250).
* **An inlined callee's unused return value can stay in eax.** In the original's StopCounter,
  Poll's value is still computed into eax (`mov eax,[n]`; `mov eax,edx` after a setne), although
  it is dropped. This happens when the callee merges its result in a local before the member
  store: `r = ...; else r = ...; return result = r;`. With `return result = x;` on each path,
  cl drops the value and picks other registers (sOcclusionQuery::StopCounter 0x10017160).
* **The declaration order of split index locals picks the lea form.**
  `int vtx = code & 3, face = code >> 2;` gives `lea ecx,[ecx+eax*2]; lea edx,[eax+ecx]` for
  `face*3 + vtx`. `face` first, or inline subexpressions, give other forms
  (sGeometry::UpdateDrawList 0x10016970).

## 19. Switch case order, byte sign tests, inline memcpy (Kernel.dll D3D TUs)  -- SOLVED (rules)

* **Case blocks are emitted in source order.** The jump table's targets, sorted by address,
  give the original's case order. WriteSurface 0x1001b6f0: map each table index back to its
  D3DFMT, then reorder the cases. sTexture::Load's `case 1` came before `case 0` the same way.
* **Sign bit of a byte.** `(x & 0x80)` on an unsigned char member compiles to
  `mov al,[m]; test al,al; jns`. `(signed char)x < 0` gives `jge` instead.
* **Signed vs unsigned loop bound.** A loop bound read from an `unsigned` field compares with
  `jbe`/`jb`. When the original has `jle`/`jl`, the field is `int` (sDrawList::stride).
* **Inline `memcpy(p, c, 3)`** gives a word copy plus a byte copy through a free register
  (bp in sTexture::Load). After the copy, cl reloads a pointer it had spilled. A reload of a
  pointer that has not changed, right after a byte store, points to an inline memcpy in the
  source.
* **Integer products are canonicalized.** No source order or parentheses changed the operand
  order of `a * b * c` with int/UINT operands (unlike float sums, item 15).

## 20. Which value gets esi / edi / ebx / ebp (callee-saved register choice)  -- PARTLY SOLVED (model)

Probes: `E:\SH3\build\ra\` (`cc.py FILE.cpp FUNC` prints the /Fa listing of one function;
`pv.py BASE.cpp FUNC SPEC.py` runs a table of source edits and prints a register signature;
`syn.py`..`syn4.py` synthetic straight-line/loop probes; `sv2.cpp` minimal StoreValue,
`me1r.cpp` minimal GetInGameTime, `pp.py` preprocesses a project TU with its build.json).
Ordinal sweeps (item 11) and compiler flags (/G5../G7, /GB, /GX, /Zi, /Ob1, /J, /GR, /Ow, /Ot, /Ox)
have no effect on these cases.

**Model (cl 13.10 /O2, measured on synthetic probes).**
1. **Rank -> register.** The values that need a callee-saved register (live across a call) are
   ranked; rank 1 gets **esi**, rank 2 **edi**, rank 3 **ebx**, rank 4 **ebp**; the rest stay in
   memory (a parameter in its argument slot, a local/temp in a stack slot) and are reloaded into
   eax/ecx/edx where used. Values whose live ranges do not overlap can get the same register (a
   value dead before another is born reuses its register). `this` normally has rank 1 (esi).
2. **Priority = static reference count** in the function body (each use and each definition),
   **without loop-depth weighting**: one use inside a loop does not beat one use outside it (with
   four values used twice before a loop and a fifth used once inside it, the fifth and even the loop
   counter stay in memory); two static uses inside the loop beat two outside.
3. **Ties: first appearance in program order.** A parameter ranks by its first use, a local by its
   definition (statement order), not by the declaration order of parameters or locals and not by
   symbol ordinals. Dummy statements that create and drop temporaries change nothing.
4. **What counts as "the same value" is the compiler's IL variable, not the source name:**
   * a value parameter of an *inlined* function is a separate copy temp: references in the inlined
     body go to the copy, not to the caller's variable (passing `time` by value to the
     `__forceinline InPeriod` takes references away from `time`; by `const long &` they stay with it);
   * a variable assigned in two branches and used once after the join (`n = ...; else n = ...;
     p += n + 4;`) gives the join's user (`p`) one definition, while updating `p` in each branch
     (`p += n + 4` per branch, tail-merged by cl into the same `lea`) gives it two, plus the uses.

**Applied.**
* property.dll `CArrayProp::StoreValue` 0x10001e30 (MATCH, property.dll 98 -> 1 byte): the
  original keeps `p` in edi and spills the loop index; ours kept the index in ebx. Fix: no shared
  `n`; `if (out) { unsigned int n = ...(p + 4); *(unsigned int *)p = n; p += n + 4; } else p +=
  ...(NULL) + 4;` (same line count). The output is the original byte for byte, including the
  `p + 4` push before the inner call's arguments.
* FileManager.dll `CLocalProto::FileRead` 0x10006dd0 (MATCH, FileManager 617 -> 595): the
  original has the handle `h` in esi and `size` in edi, ours the reverse. Calibration on a
  preprocessed copy (`pv.py`): one extra use of `h` (or one use of `size` fewer) flips them, so
  `size` was ahead by one reference (or tied and ahead on first appearance). Equivalent source with
  one more `h`: the ReadFile-failure path gets its own `CloseHandle(h); return -1;`, which cl
  tail-merges with the function's final `CloseHandle(h); return -1;`. The code is identical, but
  the merge happens after register allocation, so the IL had one more reference to `h`.
  **Duplicated tails that cl merges are a free +1 reference.**

* Kernel.dll `ConnectFaces` 0x1000d900 (LTCG, no calls in the body; symdiff 315 -> 237): the
  original keeps `g` in esi and LTCG passes it in eax. Calibration with dummy reads of distinct
  `g->` fields: +1/+2 change nothing, +4 gives `mov esi,eax` and the eax convention. The
  equivalent source reads the UV sets and `texCoords` through `g` at every use instead of via
  `uv`/`tc` locals. **Extension of item 14: the parameter kept in esi for the whole function
  arrives in eax** (edi -> ecx). A parameter whose register is split (reloaded from its home)
  stays on the stack.
* Kernel.dll `ComputeMeshNormals` 0x1000c050 (937 -> 873): an `unsigned short *fc = f[face]`
  local takes references away from `f`, which leaves ebx; `malloc` is then register-cached.
* SH3 PeriscopeView `SaveScrollOrigin` 0x4b0ca0 (MATCH, worker BK): **a CSE'd constant competes for
  the callee-saved registers like a variable.** Ours cached 0 in ebp (`push ebp` for every 0 argument);
  dropping any one zero reference freed ebp. Equivalent form with one zero reference fewer:
  `m_barY = m_bar ? m_bar->m_y : 0;` instead of an if/else. Look for this wherever the original pushes
  `push 0` immediates and ours pushes a register (or the reverse).

* LipsSync.act `FindMorphCtl` 0x10001000 (MATCH, /O1, residue 13,264 -> 10,665): ours kept the record
  pointer `p` in edi and spilled it at the `strchr` import load, with the `<` pointer in ebx; the
  original keeps `p` in ebx and spills `<`. A named length `unsigned int len = strlen(p) + 1; if (p +
  len > end)` (the original's separate `inc eax; add eax, ebx` is the evidence) gives it exactly.
  **Probe caveat:** preprocess with `/MD` as well as the defines (`build/ra/pp.py` passes only the
  defines): without `_DLL` the CRT functions are not dllimport, their IAT slots are never cached and
  every register changes.
* EventCamera.act `CEventCamera::GetEventSetup` 0x100018a0 (MATCH, residue 12,559 -> 12,289): the
  original hoists the address `&identity` (a function-local static) into esi before the 5/10/default
  dispatch; ours loads it per copy (5 bytes shorter). Case 10 gets its own `*tgtTr = identity; *camTr =
  *tgtTr; return true;`, which cl merges with the common tail after the switch: one more IL reference
  to the address constant, and it is hoisted. Same lever as FileRead, applied to a constant.

* SH3 CareerUtils `CountCrewGrades` 0x440180 (MATCH, worker W20): **the base of a strength-reduced record pointer
  follows the reference counts too.** The loop over `g_crew[k]` reads id, grade and kind once each; ours based the
  pointer on grade (+0x48), the original on kind (+0x58), and it also kept the constant 6 in edx. One dummy read of
  `kind` gave both. Equivalent form: the switch on kind written in both arms of
  `if (mode != 0 && mode != 3) {..} else if (k != 10) {..}`; cl merges the two switches, so only the IL has the extra
  reference (the FileRead lever, applied to a field address).

**Partial: MissionEngine `GetInGameTime` 0x10001320 (not applied).** The original's ranks are
this > time > endDate > startDate (esi, edi, ebx, ebp); ours this > startDate > endDate > time.
Making `InPeriod`'s `time` parameter a `const long &` (or all six) gives exactly the original's
prologue and first compare block, but then the second call no longer copies `m_nPrevTime` to a
stack temp (the original does). The original's tails (millisecond term converted first) are
produced by `long m = MinutesBetweenDates(...); long ms = sec * 1000 + msec; flag = true;
return ms * 0.001 + m * 60;` (minimal probe: identical tail), but in the real TU that form also
spills `now` and moves startTime into ebx. No single form with all four properties was found.

**Counterexample to a naive tally (StoreValue).** Counting source references by hand ranks the
loop index above `p` and `inst` in both forms, yet ours puts `inst` above the index and the
vtable temp above `p`. So the counts are IL counts after inlining, CSE and copy propagation (the
vtable pointer of `m_pChild` is a CSE temp with its own count), not source counts. Use the
probe harness (`pv.py`) on a minimal copy rather than a hand count.

**Calibration method (what made FileRead work).** Preprocess the TU (`pp.py`), reproduce our
assignment with `cc.py`, then add one dummy reference (`FlushFileBuffers(h);`, or a store to an
extern global, which adds no call) to the value that should rank higher, and remove one from the
other. If +-1 flips the pair, look for an equivalent source form that adds or removes exactly one
IL reference: a duplicated tail that cl merges, a copy in an inline helper, a merged or per-branch
definition. If +-1 does not flip it, the gap is bigger or other values interfere (OpenBigFile:
+1..4 uses of `size` change other registers first; GetInGameTime: extra uses push `now` or endDate
out). Watch the whole signature, not just the pair.

**Counterexamples (one list: cases where the reference count does not decide; add new ones here).**
* **More references can lose the register (OpenBigFile).** Ours: `index` esi
  (its register is reused for `f` after `fopen`; later uses reload the parameter slot), `size` edi;
  the original has them the other way round. Giving `size` one more use with identical intent
  (`if (!GetFileAttributesEx(...)) return; unsigned int size = attr.nFileSizeLow; if (!size) return;`)
  does not promote it: `size` is then *spilled* and `buf` takes edi. Count alone does not decide when a
  value's live range is split (a parameter reloaded from its home slot, a register reused after the
  last use). Treat item 20 as a calibration tool, not a predictor, for functions with split ranges.
* **SH3 ListModelCtl `Action` 0x4af420: a store to global memory inside the loop, not a count.** `this`
  in ebp / `prev` in ebx where the original has the reverse. A dummy store of `prev`, `len`, `this` *or
  a constant* (`g_dummy = 0;`) anywhere inside the first loop gives the original allocation exactly; the
  same store after the loop does not. Equivalent forms that add a real reference move `len` instead
  (Menu/TU_MAP.md, "Worker BK").
* **SH3 NavMap `DrawContacts` 0x4a6c20: a flag kept in bl from the entry.** The original keeps
  `anySource` in bl (split range with a stack home, loop entered by a jmp into the body); ours keeps it
  in memory. +1/+2 dummy references and declaration order do not give it a register.
  **Explained (worker BM): the source form, not the count.** `anySource = anySource || source;` (was
  `if (anySource || source) anySource = true;`) gives the original's split range: `xor bl,bl` at entry, a
  jmp into the loop body, `mov bl,[esp+0x12]` on the back edge, `mov [esp+0x12],bl` on the false path
  (and ebp freed in the prologue). DrawContacts 1075 -> 927 differing bytes. Rule: **a bool OR-assigned
  in a loop with the assignment form (`f = f || x;`) gets a register range plus a stack home; the
  conditional-store form keeps it in memory.** Try this before a reference-count calibration when the
  original holds a loop flag in a byte register. (DrawContacts now matches: the remaining eax/ecx/edx
  rotation came from the own position, which the original reads through the inlined `GetCursorX/Y`.)
* **SH3 NavMap `CMapView` ctor 0x4a81b0: an argument stays in its argument slot.** `width` (2
  references) takes ebx in ours; the original leaves it in its slot although ebx is free. A dummy
  reference, inline helpers, `*&width` and a pointer change nothing; only removing a reference frees ebx
  (and then the push reads the member instead of the argument).
  **Not a register case (worker BN): a source error.** The original's load is the viewport height `h` (the
  `id` slot reused for it, read with two call arguments still pushed), so the store is `m_width = h;` and
  `width` has one reference. MATCH. Check slot offsets against pending pushes before calibrating.
* **SH3 Menu `Init` 0x4ad510: one added store makes cl cache 0 in ebx.** Adding the original's missing
  `val = 0` store makes the constant 0 a register candidate (ebx), and sprintf loses ebx; dropping a zero
  reference elsewhere or an inline `memset` does not undo it.

* **+1 flips the pair, but no code-neutral +1 exists (SH3 PageUboat `LoadGunPicture` 0x459410, worker W20).** The
  slot index `i` (edi in the original) loses to the cached sprintf and the zero/k value; one dummy reference to `i`
  anywhere gives the original allocation exactly, and moving i's first use ahead of the first sprintf does not (so it is
  not a tie). `i = i;`, `i += 0;`, `if (0) g = i;`, a copy-and-back, operand swaps and a duplicated call tail (not merged
  by cl) all leave it unchanged. Same with LoadCareer `UpdateInfo` 0x468c40: +1 on `sRenown` gives the original's
  ebx/edi (42.9% -> 80.5% aligned), but sharing the variable between the two branches (C-style declaration at the
  top) does not count as +1.
* **Several values move at once (SH3 PageUboat `PickBoatName` 0x45c7f0, `FillGunLists` 0x45ccc0; LoadCareer `FillList`
  0x4693e0, `Message` 0x46a400).** Taking a reference away from the cached 0 frees its register, but the other values
  then still sit in different registers (this/list/g_startDay; this/zero with this spilled); an import (sprintf) cached
  in one loop region in ours and never in the original does not react to the zero count at the top of the function. Per-case
  allocations in big Message switches (career with 20+ uses in one case) cannot be flipped by +-1 either.
* **CSE scope, not rank (SH3 CareerUtils `InitCrewRanges` 0x440020, MATCH; `UpdateCareerStatus` 0x4412d0).** When the
  original re-derives an index after a branch (`mode * 0x60` recomputed from a reloaded `g_CampaignMode`; `cur * 0xba`
  for two double stores next to the `cur * 0x5d0` CSE), the register difference comes from how far cl extends the CSE.
  For InitCrewRanges an `int mode = g_CampaignMode;` read once for the branch and the later rows fixed it (item 21 applied
  to a global); for UpdateCareerStatus no form found (`((double*)rec)[cur * 0xba + k]` compiles to the same CSE).

* **SH3 PageBarracks `SetItemColor` 0x41e480: a parameter that never competes.** The original loads `t`
  into edx before the pushes and pops esi/ebx before the last `t` tests, so `t` is never a callee-saved
  candidate; ours keeps it in esi and the g_pGame CSE in edx. +1/+2 dummy references of g_pGame (and a
  `CGame*` local) change nothing. Same family as OpenBigFile (the range shape decides, not the count).
* **SH3 PageBarracks `BuildCrewPage` 0x413890: a cached import does not climb.** The original has
  `sprintf` in ebx and `this` in ebp; ours the reverse. +1, +2, +4, +8 and +16 dummy reads of `&sprintf`
  leave it below `this`.
* **SH3 PageBarracks `UpdateOfficer` 0x41d7c0 / `UpdateSlider` 0x417210: values not live across a call.**
  A pair swapped between ebx and edx (or a sum written into the dying operand's register) does not follow
  the rank: +1 dummy references move a third value instead (UpdateOfficer) or change nothing
  (UpdateSlider). Item 20 is for values that need a callee-saved register; short temps are decided elsewhere.
* Confirmed in the same pass (no equivalent form found, so not applied): FormatHours 0x41dbe0 (+1 reference
  of `m` gives the original's m esi / s edi), ShowPoolRange 0x41d4a0 (+1 reference of the pool pointer gives
  it edi), ShowCourseIcons 0x41b260 (+1 zero reference caches 0 in ecx, as the original, in a function
  without calls). SH3/Pages/TU_MAP_41fe00-43d800.md, "Item 20 pass after BJ".

* **Region allocation (LipsSync/anim/SH3Sound, 2026-11-03).** cl allocates a loop as its own region:
  the original's FacialExpression::Action keeps 0 in ebp outside the morph loop and `i*4` in ebp inside
  it, obj in edi before the loop and ctl in edi inside (reloading obj at the loop head);
  anim `AnimationControl::Play` caches EngAlloc in edi only before the record loop (calls inside it go
  through `[__imp_]`). Dummy references (distinct globals: repeated stores to one global are merged
  and count once) do not converge on these: geom needs about +6 before it beats the cached 0. In
  LipsSync::Action only removing the `i == 0` compare of the first-set block gives the original
  (an ebp frame disappears and `i*4` becomes a CSE in ebp); removing any other reference of `i`
  does not, so it is not the count either. SonarCtl::Action: ours keeps `dir` in edx across the
  call to the same-TU `RotateVector` (cl knows the callee leaves edx alone, even when it is defined
  later); declaring RotateVector `inline` (still not inlined) gives the original's edi, but the
  zero constant (original: ebx before the loop) and the loop registers stay different.

**More applications (sh3.exe game/, pass 12).**
* gameinfo `LoadMission` 0x4e3fb0: the mission pointer (edi) and the date (esi) were swapped. A local copy
  `CMission *m = mission;` used for every call fixes it. A probe shows that the copy itself is not
  what matters: **any extra local with an initializer** (`int unused = 0;`, 1..7 of them) flips the
  tie the same way, while an extra *uninitialized* local does not. So an equal-weight tie between a
  parameter and a local can be steered by an extra definition early in the function. The same lever
  did nothing for SetDatesForCareer, OnEvent, EvolveCrewExperience and UpdateMonitoring, which are
  not pure ties.
* GameInfoSensor `CGameInfoMonitoringSensors::Clone` 0x501170 (scratch registers, not callee-saved):
  a byte copied through a `bool sub = o.m_isSub;` local got al and the later zero got ecx; the
  original loads the byte into cl right after the previous member copy and the zero goes to edx.
  `m_isSub = o.m_isSub;` straight after `m_sim = o.m_sim;` (or the two in the ctor's initializer
  list) gives exactly that.

**How to use it.** (a) Find the rank order in the original (which value is in esi, edi, ebx,
ebp) and in ours. (b) For the value that must move up, add IL references or remove copies:
per-branch updates instead of one update after a join, reference parameters instead of value
parameters for inline helpers, a member used directly instead of a local copy. For one that
must move down, do the opposite. (c) Ties are decided by first appearance, so reordering the first
uses (or definitions) is the cheap lever when two values have the same count.

## 21. An `int` local for a computed call argument (SH3 CareerUtils)  -- SOLVED (rule)

Source: worker BG, SH3/Pages/TU_MAP_43deb0-44aeef.md ("Idiom (worker BG)").

* **Symptom.** A computed call argument (`x + const`, an array element, a field of an indexed
  record) is in a different register in the original than in ours, and the whole g_pGame /
  pointer chain after the call rotates registers (ebx/edi swapped, a push through eax instead of
  ecx, ...). Most of the function is aligned; sh3_regdiff shows only register naming.
* **Recipe.** Compute the argument into an `int` local first, on the same line as the call:
  `int id = expr; f(g(id));`. The local changes the order in which cl assigns the value's
  register, and the later chain falls into place.
* **Examples (all five became MATCH, CareerUtils.cpp):**
  * StartNewPatrol 0x4434a0: `{ int n = GIC()->m_nPatrols + 25; tmp[a] = EngAlloc(n * sizeof(SPatrol), 0, 0); }`
    in all four alloc loops (only two loops: 22 bytes; only the first: 31). FITTED.
  * LoadPlayerSubmarine 0x444e80 and UpdateCareerRank 0x440f10:
    `int id = GIC()->m_flotillas[flot].m_bases[b];` before
    `FindUnitByName(g_MenuStrings.GetString(id), NULL)`. Fixed the base-loop registers, the
    heading push and every later g_pGame rotation.
  * GetFileWriteTime 0x4415e0: `int m = local.wMonth + 0x2b2; char* month = g_MenuStrings.GetString(m);`.
  * SaveCareer 0x4416c0: `int loc = PATS(patrol).m_startLocation; strcpy(RECS.m_portName, g_MenuStrings.GetString(loc));`
    (the earlier "strcpy load order" diff was a consequence of the register choice).
* **Negative result.** A `char*` local for the *result* of the inner call
  (`char* name = g_MenuStrings.GetString(..); FindUnitByName(name, NULL)`) does not do the same:
  16 / 9 bytes instead of 0. The local must hold the *argument*. The idiom also did not help
  PageBarracks ShowCategoryInfo 0x42e800 (`GetString(0x1c3 + ..)`, worse).

## 22. Dead loads before a `ret`: swapped `memset` arguments  -- SOLVED (case)

Symptom: the original has instructions with no effect on a path, such as `mov eax,[esi+8]; xor ecx,ecx`
before the return (Utils `CString::CString(int)` 0x10003a60 and its `??_F`). They come from
`memset(p, size, 0)`, a fill/count swap: the count is 0, so nothing is cleared, but cl still loads
the fill value (`m_nSize`) and zeroes the count register. `memset(p, 0, 0)` leaves `xor ecx,ecx;
xor eax,eax` instead. In general, a dead load of a member in the original points to a bug of this
kind in the original source; reproduce the bug, don't clean it up.


## 23. .data / .bss order across LTCG objects (Kernel.dll)  -- SOLVED (.data rule), .bss partly

(Asked for as "item 21"; 21 and 22 were already taken.) Measured with 2- and 3-TU /GL scratch
links (unique tag values in .data, map order for named globals) and checked on the Kernel relink.
Note for scratch scripts under Git Bash: a literal `/GL` argument is rewritten to a path by MSYS;
pass a token and add `/GL` inside the script, or every "/GL" experiment silently runs without it.

* **Without /GL** (cl-data-order.md) each object's .data/.bss stays one block, in object order.
* **With /GL the classes merge across all /GL objects.** .data, in this order:
  1. the *main* block: every object's file-scope initialised data (globals, file statics, class
     statics with an initialiser), definition order within the object, objects in link order;
  2. objects whose dynamic initialiser LTCG evaluated statically (constructor with a constant
     part: Runtime's `bindhash` 0x100686c4, `GlobalRepository`, TEXMGR `TextureStages`), object
     order;
  3. function-local initialised statics: per object, newest first (reverse creation; within one
     function the last declared comes first), objects in link order.
  The *first* object is special: its function-local statics form a list in reverse creation order
  in which the whole merged main block sits at the position of that object's *last* main
  definition (same "one block at the last definition" rule as .rdata, item 16). Locals of the first
  object created after its last main definition come before all main data.
  Evidence: `l4 MAIN(a,b,c) l3 l2 l1 | m* | n*` for a.cpp `d1 f1 d2 f2 d3 f3 f4`; main moves to the
  front / back when all definitions come after / before the functions; with b.cpp first, b's
  locals take that role.
* **.bss with /GL**: every object's uninitialised group (front-end hash walk, cl-data-order.md),
  objects in order, then every object's explicit-zero group (definition order), objects in order.
  Not measured yet: .bss function-local statics and dynamic objects across objects.
* **Kernel.dll applied (2026-11-03).** Original G_DATA = main [Lights, Load, Object, OTLENG
  0x10068150-0x100686b0, TEXMGR 0x100686b0-0x100686c4], dyn [Runtime 0x100686c4, TEXMGR
  TextureStages 0x100692e0], locals [Math 0x10069380 (nextCorner, nextAxis, matAxis, rotIdx),
  OTLENG 0x100693e8 (DefMatColor, VSErrorText, FillModeMap .. FogModeMap, TexGenTCI, TmpColor,
  TSSType .. EnvPresets), TEXMGR 0x10069538 (ScaleFormats, PixelFormatBytes, TexFormatTable)].
  So a table that sits after the dyn objects is a function-local static of its only user, and the
  main block is reproduced by definition order alone.
* **Codegen caution (item 11).** Moving a definition can flip a tie. `static DefMatColor` declared
  at the top of InitRenderStates changed its code (+524 symdiff bytes); declared right before
  its first use it did not. Check `kernel_symdiff.py` after every move.


## 24. COMDAT vftable order inside one /GL object (Kernel.dll G_RDATA 0x10055b34-)  -- SOLVED (rule), NOT A SOURCE PROPERTY

Measured 2026-11-03 with /GL scratch DLLs (scratch `v1/vt.py`: one TU, N dllexport classes, map
order of `??_7`) and with Kernel.cpp compiled alone and linked by `ltcgmatch.link` (`v1/kvt.py`;
gives the same Kernel.obj order as the full relink in 0.5 s).
* **Without /GL** the vftables follow the compile order of their first referencing function
  (cl-emission-order.md "Vftable order").
* **With /GL that order is gone.** The IL object holds a list of the vftable initialisers whose
  order LTCG emits **reversed**. Two IL objects that differ only in that order are byte-identical
  except for the list (4 bytes for 2 classes).
* **The list is pointer-ordered: c1xx heap addresses of the class tags.**
  * The key is fixed where the class *tag* is created: the first declaration, so a forward
    declaration (`struct sKeyController;` at Kernel.h:68) and not the definition. Typedef padding
    in front of a definition whose tag already exists changes nothing. Padding between out-of-line
    ctor/virtual definitions changes nothing either. The order of the function definitions never
    matters.
  * Padding in front of a tag moves it, and every later tag, through the order. The moves are not
    periodic: for 2 classes, the order flips at 28, 138, 260, 365, 389 and 498 leading typedefs.
    Small sets look like "first class, then reverse creation" (A E D C B for A..E), but larger
    sets interleave two or more descending runs, as a walk over address buckets would.
  * It is heap, not ordinals:
    * typedef names of 4 to 43 characters give the same flip points;
    * 88-character names move them;
    * the same files compiled from a source directory of another *length* (52 against 53
      characters, or the scratchpad) give a completely different order;
    * a sibling directory of the same length gives the same order.
    So the order also depends on the original build's paths and TMP length (cltmp.py,
    cl-emission-order.md "cl's TMP length moves pointer-ordered output").
* **Kernel.dll.** The original Kernel.obj order is PixelShader, Camera, HashTable, StdIDFinder,
  RGBA, VertexProgram, Quat, SectorAlignedBox, AutoPointer, RenderController, OcclusionQuery, Sector,
  RuntimeClass, Vector, KeyController, StdNameFinder, AutoList, Byte, Virtual, AssocTable, T3D,
  Float, FloatArray.
  * Ours has the 12 forward-declared tags (Kernel.h:55-77) in exact reverse declaration order
    (AutoPointer .. Camera .. RuntimeClass, AutoList, Virtual). The 11 classes created at their
    definitions are interleaved among them.
  * In the original, the forward-declared tags are shuffled. Its header volume and paths were
    different, so no reordering of declarations follows from it.
* **Fitting was tried and rejected.** A greedy fit put typedef pads in front of each tag in
  creation order, choosing the smallest pad that keeps the relative order of the tags placed so
  far.
  * It needed 125, 340, 11 and 203 pad names for KeyController, Sector, PixelShader and
    VertexProgram.
  * It then found no pad of 399 or fewer that places OcclusionQuery between RenderController and
    Sector.
  * Any later Kernel.h edit above a tag would reshuffle the result anyway. The same holds for
    Lights.obj, Load.obj and Object.obj, whose tags also live in Kernel.h.
* **Consequence for the relink.** G_RDATA 0x10055b34-0x10055f7c (Kernel.obj) and the vftables of
  Lights, Load and Object cannot be placed from source. Placing them is a layout job:
  * reorder the `??_7` COMDATs by name, e.g. an /ORDER-like post-pass or a layout carve;
  * or accept the residue.
* **Unrelated, seen on the way.** The original keeps the "Memory OK" literal (EngFree)
  at 0x10056190, in front of Object.obj's vftables. Solved in item 25: EngFree is Math's.

## 25. Which object's .rdata block gets a literal of a cross-object inlined function (Kernel.dll "Memory OK")  -- SOLVED (rule)

Measured 2026-11-05 with 3-TU /GL scratch DLLs (scratch `m1/rd.py`: compile /O2 /GL, link /LTCG, print
the .rdata map in address order with object names; a.cpp, b.cpp, c.cpp each with their own literals
and a function calling EngFree, which LTCG inlines everywhere).
* **The object that DEFINES the function owns the literal**, however many objects inline it and
  in whichever order:
  * EngFree defined in a.cpp (first): "Memory OK" is in a's block (e1).
  * EngFree defined in c.cpp (last), a and b inlining it: in c's block (e2).
  * Not "first referencing object" (e2), not "last referencing object" (e1), not "first
    non-inlined reference": a.cpp's out-of-line scalar `operator delete` (EngFree inlined) does
    not take it (e3).
* **Inside the owner's block** the literal follows item 16: created at its first textual use, the
  list newest first. EngFree defined at the end of c.cpp puts it at the head of c's literals
  (e3). An object's vftables always come before its literal list (e4), so a literal that sits in
  front of an object's vftables belongs to the previous object.
* **The code still lands in the first object.** The definer's out-of-line copy of EngFree is
  byte-identical to the first object's scalar `operator delete` (EngFree inlined), and ICF folds
  the two at the first object's address (e3: both at 0x10001000, a.obj's ??3 and c.obj's EngFree).
  So a function exported at a first-object address may well be defined in a later TU.
* **Kernel.dll applied.** The original's "Memory OK" (0x10056190) sits after Load's last literal and
  in front of Object's vftables, so its block is Math's (link position 5, no other .rdata). EngFree
  is now defined at the end of Math.cpp; Kernel.cpp keeps its line count. The literal lands at
  0x10056190 and the code is unchanged (symdiff code 16,838 both ways).

## 26. `imul r,r,-K / add` versus `imul r,K / sub` for `s -= m * K`  -- SOLVED (rule)

Probes: `re/experiments/cl_iv_imul/` (`sh cc.sh bN.cpp`, `python sig.py bN.asm` prints the imul/add/sub
signature per function; `var.py PP.cpp "PREFIX" VARIANT.txt ADDR [--show]` swaps one function of a
preprocessed TU (`pp.py`) and compares it with the original, bytes and instruction sequence).

**Symptom.** PageBarracks FormatHours 0x41dbe0: the original has `mov eax,esi / imul eax,eax,-0x3c /
add edi,eax`; every spelling of `s -= m*60` (`m*-60`, `-m*60`, `60*-m`, const/int/unsigned/char forms,
inline helpers, b2.cpp V01-V30) gives `imul eax,0x3c / sub`.

**Rule.**
1. The sign of the source constant does not matter. cl folds `x + y*(-K)` into `imul K / sub` whenever
   the product and the add sit in one straight-line expression tree (also through a single-use local:
   `int p = m*-60; s += p;` folds, b3 W01-W04, W22).
2. It keeps `imul -K / add` when the update reaches the optimizer as a **phi**: the updated variable
   is merged at a join, i.e. the statement is in a conditional arm, a loop body or a switch case and the
   variable is live after the join (b8 K01, K03, J04; b6 H03-H09; `x -= y*K` and `x += y*-K` give the same
   then). With no live merge (K04, K05, K11: the result is stored inside the arm) it is `sub` again.
   The branch may be folded away later by c2: `bool b = true; if (b) s -= m*60;`, `int u = 60; if (u)
   s -= m*u;`, `for (int i = 0; i < 1; i++) ...` and `switch (0) { case 0: ... }` all keep `imul -K / add`
   with no branch left (b9 L06, L09; b5 G07; b7 J01). Branches the front end folds do not: `if (1)`,
   `if (kConst)`, `do {} while (0)`, a label/goto, an inlined helper returning true (b6 H01, H10; b7 J02,
   J03, J10, J11; b9 L01, L02).
3. Also `imul -K` (no fold): a product local with two live uses (`int p = m*-60; g1 = s + p; g2 = p;`,
   then `lea`), a product reaching the add through a `?:` join (W14, F02), and a read-modify-write of
   memory through a reference (`s -= m*60` with `int& s`: `imul -60 / add [mem]`).
4. The `%` and `/` forms are different code (`s % 60` is idiv; `s/60` the magic multiply); not the
   original's.

**Applied (verified on a preprocessed PageBarracks copy, 127 bytes identical; not in the source yet).**
FormatHours: replace `s += m * -60;` by
`int u = 60; if (u) s -= m * u;` (or `bool b = true; if (b) s -= m * 60;`). This also gives the
original's m esi / s edi (the item 20 near miss: the phi changes the reference count).
The original's real form is unknown (perhaps a flag or unit that was constant in this build); the
recipe is FITTED in that sense.

## 27. Constant offset inside a strength-reduced index IV or in the displacement  -- PARTLY SOLVED (rule)

Probes: `re/experiments/cl_iv_imul/a1..a7.cpp`, real-TU variants `sq*.txt` (ShowQualIcons2), `sp*.txt`
(ShowPoolRange), `cn*.txt` (CountNewSkill), `ud*.txt` (UpdateCareerDate) through `var.py`.

**Symptom.** A record array access `rec[i].list[c + j]` (0xe4-byte records, so cl factors the whole address
into a dword index) is strength-reduced to an index IV `i*0x39` (+const?) and an address
`[base + (IV+j)*4 + disp]`. The original and ours put the constant (`0x1f` = (0x6c + 4*4)/4) on different sides.

**Rule (measured).** The choice is a cost decision made while the base is still what the source says:
1. **Symbol base** (a global array `g_Crew[i]`): the constant stays in the displacement (it is a disp32
   anyway): `[idx*4 + g_Crew+0x7c]`, IV from 0. Every index spelling, 2-D view, unsigned, trip count,
   number of accesses, named index locals: same (a2, a3, a5 T04/T08, NM6 list).
2. **Register base** (a pointer parameter/local, `this`, a loaded global pointer) **and an inner loop that
   stays a loop** (e.g. it has a `break`, so j is not turned into a pointer IV or folded): the constant goes
   into the IV (`mov ecx,0x1f` or `imul ecx,a,0x39 / add ecx,0x1e`) and the access has no displacement
   (a5 T02/T05/T07, a7 all). Without such an inner loop (cl folds `j == q`, or j becomes a pointer IV) the
   constant stays in the displacement (T06, T03).
3. **A pointer local initialised with the global** (`SCrewRec* crew = g_Crew;`) is a register base at
   decision time and is constant-propagated to the symbol afterwards: the result is the original's
   `mov [esp+x],0x1f ... [edx*4 + g_Crew]` (a6 U01). Inline accessors returning `g_Crew` or `&g_Crew[i]`
   do not do this (U02-U04: inlined before the decision).

**Applied (verified on preprocessed copies; not in the sources yet):**
* PageBarracks ShowQualIcons2 0x41ae10: add `SCrewRec* crew = g_Crew;` after `int i, j;` and write the
  three `j == q && g_Crew[i].list[4 + j]` tests as `j == q && crew[i].list[4 + j]` (sq2). 943 bytes
  identical, both loops (the IV swap at the latch goes away with it). Using `crew[` for every g_Crew access
  of the function (sq1) or for all list accesses (sq3) is identical too.
* CareerUtils CountNewSkill 0x440390: `SCrewRec* crew = g_crew;` at the top and `crew[slot]` for every
  `g_crew[slot]` (cn1): 146 bytes identical (the `slot*0x39` CSE in ebp, `[ecx*4+g_crew+0x7c]`).

**Not solved.**
* PageBarracks ShowPoolRange 0x41d4a0, the reverse case: the original has the register base p (pool
  pointer) and the inner j loop with a break, yet keeps `+0x78` in the displacement with IV `a*0x39`;
  ours puts +0x1e into the IV (rule 2). Tried (sp1-sp12): `g_CrewPools[g_CrewPoolSel].e[i].list[j]` (the
  pool index then joins the dword index: worse), `(&g_CrewPools[sel])->`, `list[j + 0]`,
  `((int*)p)[i*57 + 30 + j]`, `((SCrewRec*)((char*)p + 0xc))[i]`, `(p->e + i)->`, `(int*)((char*)p +
  0x78)` row forms, `e[a + k]`/`e[k + a]`, `CCrewPool* const p`. Synthetic register bases (loaded global
  pointer, `this` member, extra uses of p, extra accesses outside the j loop: a7) all fold too. What makes
  the original keep the displacement is unknown.
* CareerUtils UpdateCareerDate 0x442a80 (function at ratio 0.38, mostly other differences): the original
  holds the career pointer in a register through the n loop and uses IV `f*0x1e00 + 0x8de47` with
  `[eax+idx*4-0x28]` / `[eax+idx*4]`; ours reloads the `g_pGame->m_sim->m_career` chain per iteration and
  uses `[r+idx*4+0x2378f4]`. A `CCareer* c = GIC();` local before the n loop used in the end-date test (ud5)
  removes the reload (ratio 0.38 -> 0.45) but still keeps the disp32 and no constant in the IV, so with two
  different constants (0x2378f4 / 0x23791c) rule 2 does not fire. Named index locals and reordered sums
  (ud2-ud4): no change.


## 28. Runtime-class name string after the header path in .rdata (non-LTCG /O2 plugins)  -- SOLVED (rule)

* **Symptom.** In the original's .rdata the class-name literal of an `sRuntimeClass` subclass comes
  late in the object's block: after the header's `e:\ubi_projects\...` `__FILE__` string, which comes
  from the in-class `CreateInstance`. The class vftable is still at the front of the block.
* **Our first form,** `XClass() : sRuntimeClass("X", ...) {}` in the class with a plain global
  `XClass g_X;`, emits the name right after the class vftable and shifts the rest of the block.
* **Rule.** The original passes the name at the definition:
  * `XClass(char *name) : sRuntimeClass(name, ...) {}`;
  * `XClass g_X("X");`.

  The literal is then created with the dynamic initializer, at the end of the object.
* **Examples:**
  * anim.act: AnimationObject/AnimationControl, 3,727 -> 3,220;
  * CameraManager.act: CCameraManagerClass, 4,923 -> 4,513.
* **Check with** `shiftprof.py <orig> <relinked> --content`.
* **Moving the global definition alone changes nothing.**
* **It can change the ICF survivors**, since the COMDAT set changes. Re-audit with
  icf_want_from_image.py.
  * In StateMachineCtl (StateMachineClass), the string lands in the right place, but two more ICF
    groups go wrong (23,644 against 22,986). Applied anyway as a source fact (statemachinectl.md); ICF refit open.

## 29. Frame slot order of stack locals (address-taken, spilled, arrays)  -- SOLVED (rule for equal sizes)

Probes: `re/experiments/stackslot/` (`python cc.py pN.cpp [func]` compiles with the SH3 flags through
cltmp and prints each function's frame objects from the lowest address up; `gen3.py` writes the
36-permutation tie probe g3.cpp; `r1.cpp` + `regs.py` are the item-20 register counterpart).

* **Symptom.** The code is identical except for `[esp+N]` displacements: two locals (or a local and an
  array) sit in each other's slots. sh3match reports a few bytes (4 for one swapped pair of floats).
* **Rule (cl 13.10 /O2, measured).** Every object that lives in the frame takes part: address-taken
  scalars, scalars the register allocator spilled (p14), arrays and structs (p13, p16-p19). For objects
  of the **same size**:
  1. **More IL references -> lower address.** A reference is every load, store and address-of (`&x` passed
     to a call counts, p20 addr31) that is still there **after** dead-code elimination, constant folding,
     copy propagation and CSE. So none of these count: `(void)x;`, `x = x;`, `*&x`, `x + 0.0f`, `x * 1.0f`,
     `a | a`, `a - a`, an inline no-op taking `&x`, `x` or `const T&` (the inline parameter copies are
     propagated away, p3), a value passed through an inline `Id(x)`, a ternary or `if` whose condition c2
     folds (`bool t = true; t ? x : y`, `if (0)`, `if (f)` with `f = false`, `for (i = 0; i < 0; ...)`,
     `switch (0)`, p5), a dead store at the end, a store back of the loaded value (p12), a second load of
     the same value that CSE merges (p10 `gi = a; gj = a;` counts once). The item-26 folded join does
     not help here: the phi it creates disappears before the frame is laid out.
  2. **No loop weighting** (p7): one reference inside a loop (also nested) weighs the same as one
     outside it.
  3. **Ties: the object whose last reference comes earlier gets the lower address** (equivalently, a
     backward walk over the IL hands out slots from the top down). Declaration order, names, ordinals and
     the order the addresses are taken are irrelevant (g3: 36 permutations, only the order of the final
     uses matters). For the arguments of one call the order is the push order (right to left), so
     `Draw(x, y)` as the last use puts y below x; `DrawText(cam, x2, y2 - ..)` likewise.
  4. Spilled scalars follow the same tie rule (p14).
* **Different sizes: not fully modelled.** In the small probes a smaller object usually ends up lower
  (`char c[2]` below an `int` with more references, an `int` below `char c[12]` and below a `double`,
  p18/p20 mix), but a 16-byte `float pos[4]` with six references sits below a 12-byte `section[12]` with
  four, and one more `section` reference (or two fewer `pos` loads) swaps them (p19, the PageUboat
  ShowBoatType shape). A per-byte density (count / size) fits p19 but not p17 big_s. Treat cross-size pairs
  as calibration only.
* **Code-neutral +1 forms: none found.** Every form listed above leaves the order unchanged, and every
  form that does count also emits code. Duplicated tails are merged *before* the frame is laid out when cl
  merges them at all (p11, p15; the item-20 FileRead lever is a later cross-jump that did not happen in any
  probe). So a "+1 reference gives the original's slots" calibration is evidence of **different real
  references**, not of an invisible one.
* **Recipe.**
  1. Map every differing displacement to its object in both listings (subtract the push depth). If the
     differences are a clean permutation, it is the rule above: count the references of the pair (a
     dummy store `*(volatile T*)&g = x;` calibrates by +1; removing a use calibrates by -1).
  2. **Then look for a read of the wrong variable.** A +1 for one object is often a -1 for the other: the
     original never reads it at one place, and some other object's slot is read there instead. In the listing
     this is one displacement that does *not* fit the permutation (one `fsubr [esp+N]` pointing to a third
     variable's slot).
  3. Only the last-reference tie can be moved without changing the code: reorder the final statements or
     call arguments that reference the pair (when the scheduler restores the same machine order).
* **Applied: PageMissionOrder (2 new MATCH).** DrawObjectives 0x476ea0 and DrawObjectiveStates 0x477140
  (4 bytes each; NP's calibration: +1 reference to x2 gives the original's x2-below-y2) and DrawOrders
  0x476a80 (21 bytes; +1 y1). A `float p2[2]` array for the states position left 1 byte: `fsubr
  [esp+0x58]` against the original's `[esp+0x44]`, which is the objectives' **y1**. The original draws the
  states column at the objectives row's y: `DrawText(cam, x2, y1 - ...)`; y2 is fetched by GetAbsPos and
  never read. That is the -1 on y2 (count 1 against x2's 2), so x2 goes below y2. Both functions MATCH;
  DrawOrders 21 -> 2 bytes (both state rows read y1; only the first row's int->float temp slot is left: the
  original puts it in `done`'s slot, ours in the slot the later rows' temps share).
* **Register ties (item 20) checked with the same forms (r1.cpp):** `(void)y`, inline no-ops, `Id(y)` /
  `IdR(y)`, folded phis (`bool t = true; if (t) y = y + 0;`, `int u = 1; if (u) y *= u;`), a folded ternary,
  a dead `if (f)`, a copy `int z = y`, and a duplicated tail cl merges: none counts. On the real near misses
  (PageUboat LoadGunPicture 0x459410 +1 `i`: five folded-phi forms; PageGame DrawPlayerName 0x44c860 +1 cam:
  inline `PlayerOf(names, slot)` by value / by reference / with the slot lookup, a `Transform3D*` local, a
  `cam` copy at the top) nothing changed. Item 26's phi works in FormatHours because it changes the
  multiply itself, i.e. real IL, not because it adds a phantom reference.

**Item 28 follow-up, the in-class empty destructor sweep (2026-11-04).** EffectManagers'
`~CInteriorTimers() {}` emitted its vftable at the class's first compile, ahead of the original's
place; the implicit destructor fixed it (16,033 -> 14,772). The same removal elsewhere in the six
plugins is worse or neutral:

| class | before | after |
|---|---|---|
| sPtrList (CameraManager) | 4,513 | 4,803 |
| CCamUserData | 4,513 | 4,515 |
| CRuntimeCamUserData | 4,513 | 10,472 |
| EffectLauncher | 14,772 | 21,212 |
| StateMachineCtl | 23,644 | 26,679 |

IEventListener and IConsoleCmd are interface roots, so their virtual destructors stay. The
pattern is not common: it applies to a derived class whose destructor is not virtual-introducing
and whose vftable the original emits late.

## 30. Whole-vector copies: struct copies are neither hoisted nor merged (SH3Collisions)  -- SOLVED (rule)

**Symptom.** The original copies a 12- or 16-byte vector through a pointer (`lea r,[base+off]` then
`mov x,[s]; mov [r],x; mov x,[s+4]; mov [r+4],x ...`), or repeats the same copy in both arms of an `if`
(each arm with its own epilogue), where ours copies element by element at fixed displacements, or has
one copy that cl hoisted above the branch / merged after it (ours shorter by the size of the copy).
**Rule (cl 13.10 /O2, measured).** Element-wise copies (`d[0] = s[0]; d[1] = s[1]; d[2] = s[2];`) are
ordinary statements: identical ones in both arms are hoisted or tail-merged, and a class's implicit
`operator=` copies separate float members one by one.  A **struct copy** (`*(SColVec3 *)d = *(SColVec3 *)s`,
Kernel's `VectorCopy`, or a member/base of struct type copied by an implicit `operator=`) is emitted
through a pointer, is not merged with the other arm's, and keeps both copies.
**Applied (2026-11-09):** LinePlane 0x1000a6b0 (second arm, 168 -> 188 = original); CSphereZone's center
and radius as a 16-byte base `SSphereShape` (implicit `operator=` copies it as a block: RemoveSphere
0x10010210 = original size, AddSphere -26 -> -7); SplitSphere 0x1000e100 copying it into a local
(MATCH).  Copying through a derived-to-base *pointer* conversion adds a null check (multiple
inheritance); cast the member instead (`*(SSphereShape *)z.m_vCenter`).
**Not covered:** two identical *arithmetic* arms (CMoveConstraint::Constrain 0x100050b0,
`to = from - d * n` in both arms of `if (d >= 0)`): cl merges them in every form tried (shared or
per-arm local arrays, commuted products, an inline helper); open.

## 31. Re-read members at every use; separate statements in the original's order  -- HEURISTIC
Many short x87 functions (SH3Collisions ColisionableObject::Sink, DamageEffects::Sink,
CSinkingEffects::Action; EnvSim Float::Action) are short in ours because cl CSEs a member load or
merges expressions the original wrote separately. The original typically reads the member
(`obj->geometry`, `m_pWater`) afresh at each use and computes intermediate vectors in separate
statements, in its own order. Rewriting in that form brought Sink from -34 to -1 bytes.
Try this before item 20 calibration on x87-heavy size gaps (sh3collisions.md, 2026-11-09).

## 32. x87 "third operand": a scalar kept on the stack and popped is a `double`  -- SOLVED (rule)

**Symptom.** Three components are scaled by a scalar `s` that dies after the third use. Ours consumes `s` at
its last use with the float operand from memory; the original loads the operand, multiplies by `st(1)` and pops
`s` afterwards (+4 bytes per block):

```
ours:  fld v0 / fmul st(1) / fadd d0 / fstp d0 ... fmul dword v2 / fadd d2 / fstp d2
orig:  fld v0 / fmul st(1) / fadd d0 / fstp d0 ... fld v2 / fmul st(1) / fadd d2 / fstp d2 / fstp st(0)
```

For `d[k] *= s` with `d` in memory the same difference reads `fld st(0) / fmul [d]` (ours) against
`fld [d] / fmul st(1)` (original), followed by the original's `fstp st(0)`.

**Rule (cl 13.10 /O2, /Ob1 and /Ob2, measured).** The scalar is a **`double` variable** in the original
(`double s = fastsin(a);`, `double r = m_fRadius;`, `double s = 1.0f / (dt * 9.81f);`). Its float operands are
then widened by an explicit IL conversion, which cl materialises with `fld m32`; it never folds them into
`fmul m32`, so the scalar's register is not reused at its last use and is popped by `fstp st(0)` after the block.
The rule also holds for `long double`, for a `double` parameter of an inline helper (`inline void
AddScaledD(float *d, const float *v, double s)` called with a float), for any use count (1, 2 or 3 uses), for
`*=`, `+=`, `-=`, `/` and for `x = x + v*s` forms. The stores stay `fstp dword` (no visible double anywhere
else), so the declared type is the only trace in the binary.

**Probes** (`build/tmp_x87`, removed; one function per form, s from an imported `float fastsin(float)`):
* CONSUME (float scalar): a float local, parameter, member or global; `volatile` (it is reloaded at each use
  instead); operand order `s * v[k]`; `x = x + v*s`; comma expression; float temporaries or a temp array;
  struct instead of array target; reversed component order; `-fastsin()`; `1/s`; `float s = fastsin(a) * 1.0`;
  `v[k] * s * 1.0`; `(float)(v[k] * (double)s)` (cl drops the casts); `/Op` (the float is then stored and
  reloaded at every use); a `double` parameter in memory (`fmul qword [s]`).
* KEEP: `double s` and `long double s` locals; `double s = x * y`; a double-returning call; the double inline
  parameter; `(float)(dir[k] + v[k] * s)` with a double `s`.
* KEEP without a double: a float scalar whose third use is register-register because other values are live on
  the x87 stack (e.g. `v[]` held in registers, or another live value below `s`: InitParticle's `rr` block keeps
  `rr` in both builds because `r` sits under it). The pattern therefore points to a double only when the
  float operands come from memory.

**Applied (2026-11-10, x87 pass): all three MATCH.**
* CameraBehavior `CAxisRotation::Action` 0x10001c00 (973 -> 977 of 977 bytes): the step block's
  `ScaleVector(v, v, r)` (whose float parameter would narrow it again) became
  `double r = m_fRadius; v[0] = r * v[0]; v[1] = r * v[1]; v[2] = r * v[2];`.
* CameraBehavior `CMechPendulum::Action` 0x100050e0 (421 -> 433 of 433): `double s = 1.0f / (dt * 9.81f)` and
  `double inv = InvSqrt(l)` (both blocks; the reload of `d[2]` for the length followed by itself). The last
  byte was a compare written the wrong way round: `dt <= FLT_MIN` (`test ah,41h / jnp`) instead of
  `!(dt > FLT_MIN)` (`jne`), so the original does not return on NaN.
* Particles `InitParticle` 0x10003050 (881 -> 885 of 885): `double s = fastsin(a);` (the `c` block before it
  stays float: the original has `fld st(0) / fmul [dir]` there).

**rb pass (2026-11-10).**
* **Applied** in Particles UpdateBitmapParticle 0x10006cb0 and UpdateObjectParticle 0x100079a0 (both still DIFF:
  register-bound). `double sn = fastsin(a);` and `double r = Random(0, 1.0f);`: the original's `a = area1 * K * r`
  multiplies `r` from the stack and pops it after the push. Instruction diffs 411 -> 399 and 335 -> 331, residue
  42,056 -> 41,902.
* **A double scalar and a float product side by side.** `rr = r * area0` with the double `r` becomes `fld m32 /
  fmul st(1)` (the rule), but the original has `fld st(0) / fmul m32` there. `float rr = (float)r * area0;`
  (FITTED cast) gives it: an explicit narrowing of the double variable makes the product a float expression
  again.
* **Not item 32: a loop of 3.** CameraBehavior FreeMove::Action's extra `fstp st(0)` comes from
  `for (i < 3) m[i] = (x[i] - m[i]) * k + m[i];`, which cl unrolls. The unrolled copies keep `k` and pop it, and
  the members are reloaded afterwards instead of forwarded. `double k` with the statements written out changes
  nothing. So when the original pops a scalar *and* reloads values it has just stored, try a loop before a
  double (camerabehavior.md, "rb pass").
* **Not applicable:** SH3Controllers ClipPlane::BeforeRender and EffectChoices::Action keep no scalar on the
  stack (operand and term order only; every source form, `double` included, gives the same code).
  Sound SMicrophone::Action: `double k` gives the pop, but ours keeps `v[0]` in a register where the original
  stores and reloads it; not applied. PG BeforeRender's `VecScaleAdd` (two pops): a `double` parameter widens
  `One[k]` into qword temporaries instead; not applied.

**Candidates (same block, not applied before the rb pass):** ParticleGenerator.cpp UpdateObjectParticle 0x100079a0 and
UpdateBitmapParticle 0x10006cb0 have InitParticle's `sn` block; `double sn` gives the original's local shape
(including the `fstp st(0)` after the following `dec eax`), but these functions are dominated by register
choice and the line scores move by -2 / +4, so it waits for those functions. CameraBehavior FreeMove::Action
0x100072b0 has one more `fstp st(0)` in the original (an interpolation `m += (x - m) * k`), not tried.

## 33. A `static` function gets a register calling convention; drop `static` when the original pushes  -- SOLVED (rule, cps pass)

**Symptom.** A small helper and all its callers differ: ours reads its first argument from a register (or one stack slot
lower: `[esp+4]` where the original has `[esp+8]`), and the call sites push one argument fewer.  Sound `InitBufferDesc`
0x10004350 (88 of 92 bytes) and `SafeRelease` 0x10004a30 (19 of 25), and through them `SoundSystemInit` 0x10004a80.

**Rule (cl 13.10 /O2, not LTCG).** A `static` function whose address is never taken may get a custom register convention
(like item 14 under /GL).  The original's cdecl code (`mov eax,[esp+4]` ..., pushes at every call) means the function was
not `static` there (or its address was taken).  Removing `static` gave all three MATCH; the inlining decisions are
unchanged (SafeRelease stays out of line only in CreateBuffer, as in the original).  Callbacks (`OggRead`, a thread
procedure) are address-taken and keep the standard convention either way.  Particles' MatVec/Random/OverLife (`inline`
instead of `static`, particles.md) are the same rule.

## 34. /Ob2 inline budget: vector loops in helpers keep a callee out of line  -- SOLVED (case, cps pass)

CameraBehavior `CFreeMove::Action` 0x100072b0: the rb pass found that the interpolations are loops of 3 (item 32 "Not item
32").  Written as loops in the function, cl (/Ob2) then also inlines the static `FindInterface` (0x100071f0, called in the
original): its `sFindInterface` object grows the frame from 0x20 to 0x28 and adds a register.  With the same loops inside
small inline helpers (`FM_Scale`, `FM_Lerp`, `FM_Mul`, `FM_Copy`, `FM_Add`) the inlined helper bodies use up the caller's
budget, FindInterface is called, and the function has the original size (1,117) and frame.  All five had to be helpers;
any one written in the function brings the inlining back (`cb_try` sweep of the 32 combinations).  So when the original
calls a small same-TU function that ours inlines, the original's caller probably had more inlined callees (helpers).
Stores through a helper's pointer parameter also keep reloads the original has (FreeMove::Initialize: `FM_Copy`/`FM_Zero`
keep the `m_pRef` reloads and the load order; MATCH).

## 35. Which copy of identical tails cl keeps (cross-jumping / tail merging)  -- PARTLY MEASURED, OPEN for the PageTorpedo pattern

Probes: `re/experiments/crossjump/` (`cc2.py FILE.cpp [FUNC]` = build/ra/cc.py with labels and `// tag` source markers;
`gen5.py SPEC..` writes and compiles a chain of `else if ((h = Hit(n)) != -1) { BODY }` branches from a family string and
prints, per Hit(n) test, whether its body follows the test (K) or is reached by a jump (-), plus the instruction count of
each test's segment; `ABAB` = families A,B,A,B; `AB|AB` = two chains under `if (!sel) .. else ..`; env SHORT/ELSE/RANGE
change the body shape; `p2.cpp` is a stripped replica of PageTorpedo::Message drop case 1, `p4.cpp` the first matrix).

**Measured (cl 13.10 /O2 /Ob1).**
1. Bodies that end in a call and share a common tail between families (A and B differ in the first statement, then
   `...; G(h);`): **the family that owns the latest copy keeps its last copy and hosts the shared tail; every other family
   keeps its first copy** and its later copies jump back into it. ABAB, AABB, ABBA, BAAB, ABCABC, ABAC, ABA, `AB|AB`,
   `AB|BA`, `ABC|CBA`, `AB|ABA` all fit, also with an `else { Tail(); return; }` part (ELSE) and with per-copy range tests
   (ELSE+RANGE). One family alone (AAA, AxA with an unrelated x): the last copy.
2. Bodies without a call and a one-statement shared tail (SHORT, the PageTorpedo swap shape): **the first copy of every
   family** is kept (ABAB .. AAA). With per-copy range tests (SHORT+RANGE) mostly the first, some copies only partially
   merged; SHORT+ELSE+RANGE is mixed (ABAB keeps both A copies whole). So the shape of the body, not only the position,
   decides; a rule for the mixed case was not found.
3. A copy whose compare is merged at the `cmp` (two range tests ending in `cmp ecx,edx`) keeps the **register form**
   `mov edx,[m]; cmp ecx,edx` in the copy that jumps; without the partner it is `cmp ecx,[m]` (p2/p3). So PageTorpedo's
   `mov edx,[m_d0]; cmp ecx,edx` in br1 is a consequence of t2 jumping into br1, not a source spelling.
4. Real TU (PageTorpedo::Message 0x40e610, drop case 1; tool: per-branch instruction counts of the swap bodies): ours keeps
   the source-later (m_700 chain) copy of all four swap families (slot-slot S, tube-aft A, reserve R, tube T); the original
   keeps the m_700 == false copies of S and A but the later copies of R and T. Every form tried keeps "latest in source
   order" for S: the FITTED duplicated case tail (current), the natural tail after the if/else (keeps A in br2 like the
   original, but moves the case tail into the m_700 chain and swaps t5/t6), the tail + `break` in either chain or both,
   the m_700 branches reversed (layout follows source order, the later chain still wins), t2/t4 swapped (the later one
   wins), t2 or t4 removed (measurement only: S stays in the m_700 chain).

**Use.** When an original keeps the *first* of several identical copies and ours the last (or the reverse), check the body
shape first (call in the copied body or not, shared tail with another family) with gen5.py before trying source orders:
the copy choice follows from rule 1/2, not from the textual position alone. For PageTorpedo case 1 the original's mixed
pattern is still unexplained; the most likely lever left is the IL shape of the m_700 == false chain (e.g. a form in which
its S/A swap blocks are whole-branch identical to the m_700 ones), not the tail placement.

**Tails shared across cases need the per-branch statements (PageBarracks Message 0x42f3e0, pb5 pass).** The original's
medal/course check boxes of case 0xaaaa0007 (and that case's inner switch cases 0..2) end with a jump into the *later* copy of
the same handler (case 0xaaaa0005): `jmp 0x4340b2` (`or eax,-1` + three -1 stores + exit) after the `Show...` call, and
`jmp 0x43403f` (ResetCrewIcons + stores of esi) from the else paths. Ours had the three -1 stores once after the inner
switch (and after each if/else of the later copy), so cl hoisted `or esi,-1` above the test and no tail was identical.
Writing the stores in **each branch** (true and false path, and each of cases 0..2) gives the original's tails: the true
paths and cases 0..2 now jump into the later copy's `or eax,-1` tail exactly as in the original, and the case's `else
return MenuPage::Message(msg, a, b)` (its own push sequence, msg/a in ebx/ecx) becomes a plain `break` to the shared exit
(one exit sequence fewer). Still different: the else paths keep the first copy as host (the original: the later copy), see
rule 1/2 above.

## 36. A kept `fmul` by 1.0 (or `fadd` of 0.0): two source constants combined after the identity check  -- SOLVED (rule)

cl 13.10 /O2 removes `x * 1.0f` in every direct spelling (literal, `float one = 1.0f`, `const float`, an inline
`MulF(x, 1.0f)`, a double `1.0`, `(10.0f * 0.1f)` in parentheses). It keeps `fmul __real@3f800000` for
`x * 10.0f * 0.1f`: the left-associated product is reassociated and its constants combined into 1.0f after the identity
simplification has run. So an original `fmul` by a 1.0 literal means two scale constants in the source (NavMap
DrawAttackView 0x4a73fe: `side * 10.0f * 0.1f`, the 0.1 map scale). Probe: `re/experiments/crossjump/onefmul.cpp` (`python cc2.py onefmul.cpp f`; fe is the kept form).

## 37. Error-code ladders: nested positive tests, the error return after the block  -- SOLVED (rule, SH3Sim sim21 pass)

**Symptom.** A function that returns small error codes is 1-14 bytes off: the original pushes all callee-saved registers
at the entry and places the error tails *after* the success path (`ret 11` last), ours shrink-wraps a push and inlines
the early `return`s. **Rule:** the original tests in nested positive form, e.g. `if (i >= 0 && i < n) { ... return 0; }
return 1;`, `else if (k <= n) {..} else return 11;`, `if (!(flooded)) {..} return 9;`, and merges duplicated error tests
into one (`if (k < 0) for (..); if (k < 0 || !a[k]) return 8;`). A `return 0` inside a then-branch followed by another
`return 0` becomes `if (..) {..} else ..; return 0;`. Applied: wpn_SubTorpedoSys vf26/vf27/vf28/vf30/vf31/vf32 (all MATCH).
Related: two identical blocks over `p->a`/`p->b` that the original re-reads at each use are a loop of two
(`for (k < 2) (&p->a)[k]`), which cl unrolls (vf28's doors; item 32 "a loop of 3").

## 38. A null test the original keeps after a store or a call: test a copy, index a local array  -- SOLVED (rule, SH3Sim sim23 pass)

**Symptom.** The original re-tests a pointer that cl can prove non-null (or reloads it after a call and tests it), ours
drops the test: `*p = *p ? (*p)->Message(..) : 0;` right after `if (!*p) { *p = Find(..); if (!*p) continue; }` (obj_Turret::
Init, the original's `mov ecx,[ebx] / test ecx,ecx / jne / xor eax,eax / jmp`), or an inline helper's `if (obj)` on an
element of a local array of clones after a member call (wpn_Hedgehog::vf26, `mov edi,[ebp] / test edi,edi` after
SetRotation). **Rule (cl 13.10 /O2 and /GL, probes `build/sim23/probe/nt*.cpp`, `hh*.cpp`):**
* cl threads a test of the *lvalue itself* (`*p ? ..`, `!*p ? ..`, `*(R **)p ? ..`) through the stores and tests of the same
  lvalue before it. A test of a **copy** (a local `R *c = *p;`, of any type, or the parameter of an inline helper) is kept.
  Turret Init: `sRuntimeInstance *c = *p; *p = !c ? 0 : c->Message(..);` (the `!c ? 0 :` order puts the null arm first, as
  in the original); -4 bytes -> the original size.
* A local array walked through a **pointer** (`sObject **p = o; b = *p; ...; b = *p;`) is register-promoted: cl knows the call
  cannot change it, so it neither reloads `*p` after the call nor keeps the null test (a dereferenced local `b` counts as
  non-null), and a second pointer stepping with it (`*q++`) is rebased on `p` (`mov [ecx+ebp]` with `q - o` as an extra IV).
  The **index form** `o[n]->..` (n counting the iterations) gives the original's shape: `&o[n]` strength-reduced into ebp,
  `o[n]` reloaded after the call with the helper's null test, and `q` its own induction variable. vf26 +0x1b -> -4 (the
  rest is item 20: the loop counter `k` and `q` swap ebx and a stack slot; one dummy reference of `k` flips them, no
  code-neutral form found).

## 39. A value kept in a callee-saved register across a call the caller could see through: declare the callee `inline`  -- SOLVED (rule, SH3Sim sim24 pass)

**Symptom (LTCG).** Ours keeps a pointer in a scratch register (edx, ecx) across a call to a same-image function, because
LTCG compiled the callee first and knows it leaves that register alone; the original keeps the pointer in a callee-saved
register and copies it into the argument register before each call (`mov edx, esi / call`). Because the value now lives in
esi/edi/ebx, the caller's *own* LTCG register convention changes too: SimPosIn 0x10002b60 arrived as `out edx, obj esi, anc
edi` in ours and as `out esi, obj edi, anc ebx` in the original, and its three callers set up their arguments differently.

**Rule (cl 13.10 / link 7.10 /LTCG; probe `re/experiments/sim24/probe2.py`, a SimPosIn/SimXformPt copy).** A callee that is
**`inline` but not inlined** (a COMDAT) gives its callers no register-preservation knowledge: they assume eax/ecx/edx are
clobbered. Its body and its own LTCG register convention do not change (SimXformPt keeps `t eax, p ecx, out edx` and stays
out of line). `inline` on the prototype alone or on the definition alone both work (the probe: 169 -> 171 bytes, the
original's `mov edx, esi`). **No effect:** `__declspec(noinline)`, defining the callee before or after the caller, the
callee's position in the object. The knowledge is per callee, so the lever acts at every call site at once.

**Applied (sim24 pass).**
* `inline void SimXformPt(..)` (on the prototype before SimPosIn; SimXformPt's definition now follows SimPosIn, as in the image):
  SimPosIn and SimXformPt **MATCH** (with the loops' terms in the original's order, see sh3sim.md), and with it
  obj_Snorkel::Init MATCH.
* `inline bool SimApproach(..)` (definition in Ship.cpp; 13 callers in 7 TUs): obj_Extensible::Update **MATCH** (its
  "`this` in edx across calls" note of the twelfth pass), no other count changed. unit_Submarine::vf35 stays a DIFF
  (-0x12 -> -0xf; its other differences are not this one).
* **Counter-example:** `inline void SimMulM3(..)` (Hydro.cpp) loses SimMulM3's own MATCH (Hydro 10 -> 9) and changes no
  caller, so it is not this case; DCRack Init's eax/edx reload around it is still open.

**Not covered: memory (mod/ref) knowledge.** Our LTCG also knows that SimPosIn writes only through its `out` argument, a
caller local: obj_Extensible::Init keeps `m_fMaxHeight` (stored before the call) in a stack temp across the call, where the
original reloads the member after it. Neither `inline` on SimPosIn or SimXformPt, `__declspec(noinline)`, nor an extra caller
passing a non-local `out` (SimRefs) changes that (`re/experiments/sim24/probe3.py`: the temp stays in every variant); only an opaque call (a
function pointer) reloads. Open.

**Non-LTCG plugin cases (SH3Controllers rsw pass, 2026-11-10; cl /O2 /Ob1).** The same knowledge exists without /GL for a same-TU
callee compiled first: ours kept `this` (CSensorData::Sweep 0x1000f760, calls to `WrapAngle`) and `m_pRoot` (ShellCounter::Action
0x10010320, `IsHostileSide`) in ecx across the call, where the original keeps them in esi/ebx.  `inline` on the callee's definition
(not inlined at /Ob1 here: both still emitted at their addresses, MATCH) gives the original in both callers; `__declspec(noinline)`
alone does not, `__declspec(noinline) inline` does.  (Sweep went 103 -> 38 differing instructions with this alone.)

## 40. Constructor member stores (vptr first, constants, copies) follow the statement order and loop form: search it  -- SOLVED (cases, SH3Sound ss5 pass)

**Symptom.** A constructor or copy constructor of the right size whose only differences are the order of independent member
stores: the vptr store sunk below the member zeroing (item 2's shape), an immediate store (`mov [esi+74h], 5`) sunk to the end,
an `other.x` load next to its store instead of hoisted above a few zero stores, or `xor ecx,ecx` before byte stores instead of
`xor eax,eax` after them. **Rule (cl 13.10 /O2, measured on 6 ctors).** The scheduler keeps these stores close to the source
statement order, and two source shapes move whole groups:
* **An array zeroed by a `for` loop** (cl unrolls it) instead of separate statements: SdAirplane's
  `for (i < 3) m_pSound[i] = 0;` puts the vptr store right after the base ctor call (both ctors; item 2's lever in this case,
  with no other change for the ctor). SdSubCtl's 5-pointer union `m_pInteriorSnd[]` zeroed by a loop right after `m_n74 = 5`
  (the count) puts the `5` store in its source place.
* **Statement order**, found by a search: SdShipCtl ctor (float constants before the zero line), SdShipCtl copy ctor
  (`m_bLowDetail = other.m_bLowDetail` before the two zero stores), SdAmbientVol copy ctor (`m_ppSources = 0` first),
  SdSubCtl copy ctor (`m_nEngine = other.m_nEngine` first, `m_fMaxRpmElectric` after `m_fMaxRpm`, `m_nFrame = 0` last).

**How to search.** `re/tools/ss_try.py TU SYMBOL ADDR variants.py` with VARIANTS = the permutations of the statement list
(itertools.permutations for up to 5-6 statements, else every "move one statement to every position", applied greedily; the
SdSubCtl copy ctor took two greedy rounds of 16x15 moves and one 8-variant round). Keep the statements on the same lines so no
`__LINE__` moves. Not a lever for item 2's sh3commands/MisFight cases unless they have the same array or constant shapes
(not tried). The order found is FITTED unless it is the natural one; mark it in the source.

**Particles rsw pass (2026-11-10): a descending zero loop.** The three generator constructors (ParticleGeneratorBase
0x10007f70, ParticleGenerator 0x10008160, FastParticleGenerator 0x10003720) had every store but the vptr store (or the
`lea edx,&m_fDensity` / density store) sunk or hoisted; their float-array zeroing was written as chains
(`a[0] = a[1] = a[2] = 0;`, which store `[2], [1], [0]` as in the original).  No statement order helps (greedy move-one
search, 72-462 variants each), and an ascending `for (i < 3)` loop moves the vptr store into place but stores `[0], [1],
[2]`.  `for (int i = 2; i >= 0; i--) a[i] = 0;` for both arrays of each ctor gives all three byte for byte (FITTED loop form;
BezierWaypoint has the same loop).  So when the original's zero stores run in descending index order, try the descending
loop before a chain or explicit statements.  Not a lever for the two copy constructors (FPG 0x100037d0, PG 0x100081f0): their
only difference is the inlined `memcpy`'s saved count register (`mov eax, ecx` in the original, `mov edx, ecx` in ours) and the
scratch-register rotation after it; statement order, the memcpy/EngAlloc argument spellings, a pointer local, loops, a 0..63
typedef ordinal sweep and deferring the function to the end phase change nothing.

**SH3Controllers rsw pass (2026-11-10), more cases (all MATCH; sh3controllers.md "rsw pass"):**
* **Stores scheduled before a member object's constructor call are member initializers.** WatchMan's list ctor 0x100127d0 stores
  +0x44..+0x64 *before* the `Transform3D` member's (+0x68) constructor call; written in the body they can only follow it.  The same
  values in the mem-initializer list (`: sController(list), m_fRotSpeed(0.1f), ..., m_fRest(0)`) give the original exactly.
* **Adjacent member copies in a copy ctor as a loop, a 3-vector zeroed by a descending loop** (ShiftTexture's copy ctor, inlined
  into Clone 0x10010e50: `for (i < 3) (&m_fUSpeed)[i] = (&other.m_fUSpeed)[i]; for (j = 2; j >= 0; j--) (&m_fU)[j] = 0;`), and
  Lod's copy ctor 0x1000ab20: `for (i < 3) m_LastDir[i] = 100.0f;` after `m_bInit = false;` (the explicit stores sink the bool).
* The same greedy move-one search (`order_search.py`, a scratch copy of the ss_try loop) matched MoveCannon's two ctors in one round
  (`m_b7D = false` after the horizon flag / after the last copy) and SearchLightEffect's copy ctor in two (FITTED orders).
* **The Flag/SeaRef select:** `if (!sea || sea->GetClassID() != SEA) sea = 0; m_pSea = sea;` keeps `sea` in edi; the original's
  `mov eax, edi / jmp / xor eax, eax / mov [esi+..], eax` is `m_pSea = sea && sea->GetClassID() == SEA ? sea : 0;` (SearchLightEffect).

## 41. Constant stores into member arrays: the binary's order is a scheduler permutation; write the natural loop  -- SOLVED (case, PageBarracks pb5 pass)

**Symptom.** A run of immediate stores into two member float arrays has the original's instructions and constant registers
but in another order (CPageBarracks ctor 0x41fee0 at +0x128d: the slot positions m_754[]/m_7d4[] of the three compartment
rows; the original stores m_1348/m_134c right after the pool load, then `m_7d4[0..3]`, `m_754[2], [3], [1], [0]`, ...).

**Rule (cl 13.10 /O2, measured in the real TU).**
* Separate statements (`m_754[2] = 313.0f; ...`) are reordered by the scheduler with a fixed permutation, whatever their source
  order: a source written in the binary's order `[2], [3], [1], [0]` came out `[1], [0], [3], [2]`. So an explicit-store
  order copied from the original's listing is wrong by construction; apply the permutation backwards, which gives the natural
  order `[0], [1], [2], [3]`.
* The stores that cl is free to move were also moved across the earlier member stores (m_1348/m_134c sank below the arrays).
  A pointer local for the array (`float* px = m_754;`) or a loop keeps the groups in place; the `PB_AT` cast form does not.
* **A `for` loop that cl unrolls** keeps the iteration order and gives the original byte for byte here:
  `for (i = 0; i < 4; i++) { m_754[4r + i] = 165.0f + i * 74.0f; m_7d4[4r + i] = Y[r]; }` per row r (the x values fold to the
  immediates 165/239/313/387). The x-then-y body was the best of 16 per-row orders; a single nested 3x4 loop is not unrolled.
  ctor 9226 -> 9030 positional bytes, the block identical; only the n/row frame slot pair after it differs (item 29).
* Related: item 40 (loop-zeroed arrays move the vptr store); item 21 confirmed again in the same pass: ShowCategoryInfo 0x42e800
  MATCH with `n = strlen(m_2c44); int id = 0x1c3 + m_32d8[cat][i]; ... GetString(id)` at both string sites (the original copies
  strlen into ebp before forming the argument with `lea`).

**Use.** When only the order of constant stores differs, first rewrite the run in its natural order (index order, x before y),
then as the unrolled loop that produces those values; do not search permutations of the binary's order.
## 42. `test ch, k` / `test dh, k` is a test of bit k+8: a wrong flag constant hides as a register difference  -- SOLVED (case, Multiplayer twenty-seventh pass)

**Symptom.** A DIFF whose listing looks like a register-allocation puzzle: the original tests a flags parameter as
`test ch, 2` / `test ch, 1` and ours as `test dl, 2` / `test dl, 1`, and the callee-saved registers of the other values
differ too (Client.cpp `CClient::Receive` 0x10001eb0, 8%).

**Rule.** cl tests a single-byte mask through the byte register that holds it: `al/cl/dl/bl` for bits 0-7 and
`ah/ch/dh/bh` for bits 8-15. So `test ch, 2` is `flags & 0x200`, not `flags & 2`. A constant in the wrong byte changes
which register can hold the value (only eax/ebx/ecx/edx have a high byte), and that moves the rest of the allocation.
In Receive the flags were 0x200 (return a copy) and 0x100 (keep the message queued), where the source had 2 and 1. That is a
logic fix. With it and the `goto found` search loop the function MATCHES.

**Use.** Before calibrating references (item 20), read every `test r8h, k` in the original as `k << 8` and check the source's
constants.

## 43. Locals, split loops and folded steps the original did not have: re-read, fuse, initialise  -- SOLVED (cases, PageBarracks pb6 pass)

**Symptom.** A function whose instructions are all present but scheduled, based or allocated slightly differently: a record IV
biased at the wrong field, a career pointer CSE'd where the original reloads it, a `dec` sunk two stores late, a loop-counter
`push/xor` behind a run of unrolled stores, a shared IV pointer based at the other of two constant-index accesses. Ordinal
sweeps do not move these (they are not item-11 ties); the source carries a construct the original did not.

**Cases (cl 13.10 /O2, real TU; all MATCH or at the original size):**
* **A local copy of a member hides the field from the IV choice (item 31).** ShowQualPage 0x41b510: `int g = crew[i].grade;`
  made m_exp (5 uses) the most-referenced field, so the record IV was biased at +0x60; reading `crew[i].grade` at every use
  biases it at grade (+0x48) as in the original, and the function reaches the original size. ShowMedalSlots 0x41a670: no
  `SPatrol* p` local; `CareerB()->m_patrols[k][cur].f` at each use gives the original's career reload.
* **A step folded into the definition.** `int cur = x - 1;` instead of `int cur = x; ... cur--;` (ShowMedalSlots): the
  scheduler places the `dec` where the definition puts it; `if (--cur < 0)` does not.
* **Two loops that were one.** ClickCategory 0x42ef40: `for (i < 12) { a[i] = -1; b[i] = -1; } for (i < 12) c[i] = F(i);`
  becomes `for (i < 12) { a[i] = -1; b[i] = -1; c[i] = F(i); }`. cl still emits the unrolled stores and then the call loop,
  but the call loop's `push edi / xor edi,edi` is scheduled between the stores, as in the original. Look for this whenever the
  original interleaves the next loop's setup with unrolled constant stores (item 41 is the order *within* such a run).
* **An if/else instead of a ternary store adds an IL reference.** PlaceCrewSlots 0x4131e0: `if (c) m[1][j] -= 1; else
  m[1][j] = px;` (was `m[1][j] = c ? m[1][j] - 1 : px;`) makes `m[1][j]` the base of the IV pointer shared with `m[11][j]`
  (item 27 family; the generated code is otherwise identical, the stores still tail-merge).
* **Where the alias goes matters (item 13).** MoveCrew 0x419000 / MoveToOfficer 0x428290: `SCrewRec* crew = g_Crew;` as the
  first statement of the block after the index-form test, not on the function's brace line, gives the `cmp` hoisted above
  the flag-preserving `lea r,[r+sym]` pair (rule 4).
* **Parameter types show in the pushes.** An unused `bool` parameter declared `int` turns `push ebx` (the caller's bool in
  bl) into `movzx eax,bl / push eax` (HireCrewAsk 0x42c960 calling FindEmpty).

**Use.** Before calibrating registers (item 20), remove locals that only copy a member or a sub-expression, fold separate
`x--`/`x += k` steps into the definition, fuse adjacent loops over the same range, and write uniform index expressions in
every arm (ShowQualPage's `g_56f2f8[g + 1]` in the g == 2 / g == 5 arms, where the original indexes the table instead of
using the constant). Probe driver of this pass (scratch, removed): a variant runner that applies replacement lists to a
pinned copy of the TU and scores one or more functions (positional bytes, register-normalized and register-kept difflib
counts). Details: SH3/Pages/TU_MAP_41fe00-43d800.md, "Sixth pass".

## 44. A `$E` that only calls `atexit` with a `ret` thunk: a static class object whose inline constructor cl folded into `.data`  -- SOLVED (case, Multiplayer twenty-eighth pass)

**Symptom.** A `.CRT$XCU` initializer that is just `push offset $E2; call _atexit; pop ecx; ret`, with `$E2` a bare `ret`,
and no code anywhere references the object it stands for (Multiplayer.act slots 3/4, 0x1004d7e0/0x1004d7f0).  It reads as a
global with "no constructor and an empty destructor", so the object is not found by its references from `.text$yc`.

**Rule.** cl 7.1 at /O2 turns the dynamic initializer of a static object into static data when the constructor is inline
and consists of constant stores: the object goes to `.data` with the stored values (not `.bss`), and `$E` keeps only the
`atexit` registration of the destructor.  An empty user-declared destructor still makes the destructor non-trivial, so the
registration stays and the thunk is `ret`.  A POD with a brace initializer gives the same `.data` bytes but no XCU slot; an
aggregate cannot have the constructor.  So a non-zero `.data` object with no initializer code of its own, next to an XCU
slot whose `$E` only calls `atexit`, is a class object with an inline default constructor and an empty destructor.

**Use.** Look for `.data` objects of the TU whose bytes are what a constructor would store (the Multiplayer ping streams:
0x24 bytes of zeros with the error flag at +0x18 set, 0x100580dc and 0x10058100) and give the class the default
constructor and the empty destructor.  In XCU order the slots follow the objects' TUs in link order.  The form of the
constructor's stores is free (any constant stores give the same data).  Probe: a static `S s;` with `S() { ...; e = true; }
~S() {}` in a standalone TU (`/O2 /Ob1 /MD`) shows `_s DB ...` in `_DATA` and `_$E1` with only the atexit call.

## 45. Duplicated stores that cl tail-merges: extra IL references, and which tail copy is kept  -- SOLVED (cases, PageBarracks pb7 pass)

**Symptom.** A function that is the original's size, with a constant (-1, 2) or a pointer in the "wrong" callee-saved
register over a region, or with a shared tail kept in the other copy (one block jumps into the other block's
`je end / inc eax`). Most of the code is aligned.

**Cases (cl 13.10 /O2, real TU, all MATCH):**
* **Per-case copies of a shared block.** RefreshPage 0x438c10: the academy switch's ten `m_onBoard[..] = -1` stores were
  written once after the switch (`default: goto done`). Each case now stores them itself, and cl tail-merges the copies, so
  the layout does not change. The extra IL references of -1 keep it in ebp across the earlier loops, and the loop offset is
  spilled, as in the original (item 20's FileRead lever, applied to a constant). Same family: pb5's Message tails (item 35).
* **A nested if with its own store.** ShowQualPage 0x41b510: `else if (g == 5 && lim) { if (e) =13; else =0; } else =0;`
  became `else if (g == 5) { if (lim) { if (e) =13; else =0; } else =0; } else =0;`. The extra `= 0` store is merged
  with the other copies, but it is one more reference of the stored-through pointer, which then outranks the constant 2.
  Calibrate first with a volatile dummy store (+1 flips: look for such a form; no flip: it is not a count tie).
* **Which copy of a shared tail is kept.** CountOfficers 0x427770: `if (c != 2) { A; if (c == 11 && X) n++; } else { B1; B2;
  B3; }` kept the else block's last `je end / inc eax`, so the then block jumped into it. Moving the `c == 11` test after the
  if/else (same behaviour, since c == 2 makes it false) makes the then block the one that falls into the epilogue and
  keeps the tail, and the else block after the epilogue jumps back, as in the original. The if/else order, early
  returns, gotos and loops do not change this (pb6). The position of the last shared statement does.

**Use.** When the original has a register-cached constant or pointer where ours rematerializes it (`or ecx,-1` per store),
look for statements written once that the original could have written per branch. When a tail copy is kept the other way,
move the last statement of the shared tail across the join before you reorder the branches.

## 46. Statements the original wrote once where ours repeats them, and the frame as evidence of locals  -- SOLVED (cases, PageBarracks pb8 pass)

**Symptom.** A function that is far from the original's size or frame, or whose shared tails start at another instruction,
although every statement is present: GetSkill 0x41c310 was 140 bytes long, SetCampaignMode 0x4378a0 450 bytes short with a
0x40-byte smaller frame, Action 0x43a2d0 4 bytes short in the frame.

**Cases (cl 13.10 /O2, real TU):**
* **A conditional block that is a no-op on some paths is written once, after the branches.** GetSkill applies the officer
  bonus (`if (b[0] > 1) sum *= b[0]; else if ...`) in five branches; the original has one copy after the if/else chain. On the
  paths where TargetBonuses never ran, `bonus[]` still holds its 1.0f initializers, cl folds the tests and those paths skip the
  block, so the code looks per-branch; the paths that called TargetBonuses share one tail that starts at `mov ecx,edi; call`
  (GetSkill 1455 -> 0 with the two items below; MATCH).
* **Per-arm statements instead of a shared one (item 45 again).** `if (HasTarget(i, cat)) sum += v * t; else sum += v;`
  (was `if (..) v *= t; sum += v;`) gives the crew loop's arms their own `fadd`/`fstp` and the original's register for
  `xor edx,edx`; a second `*value = 0.0f; return 0.0f;` at the end of the block gives the jump into the middle of the
  final copy (the value pointer is still in edx there).
* **Re-read a table entry at every use instead of a local copy (item 31/43).** SetCampaignMode's slot loops used
  `c = order[1 + i]`; the original reloads `order[1 + i]` after each call (it rematerializes from the array instead of
  spilling a copy). Writing `order[1 + i]` at every use also gives `order[]` the references that put it below `slots[]` in
  the frame (item 29): 3663 -> 2234 positional bytes with the next two items.
* **Element-wise array copies are a loop per case, not a struct copy (item 30).** The per-language width tables were a
  44-byte struct copied by `widths = a;` (rep movsd, cases 0 and 2 merged); the original copies 11 floats through integer
  registers in each of the three cases: `for (k = 0; k < 11; k++) widths[k] = a[k];` per case.
* **A frame size that differs by one array row or a few bytes is a declaration size.** SetCampaignMode's frame was 0x40
  short: `int tmp[12][16]` (12 categories), of which the loop fills 11 rows. Action's counts[] sat 4 bytes low: the hull text
  buffer is `char buf[20]`, not 16. Map the frame first (a scratch script of the pass, removed: align ours/original with esp offsets normalized and
  histogram the displacement pairs): unreferenced arrays are dropped by cl, so a gap with no references is the tail of an
  array whose declared size is larger than its use.
* **A constant that is a folded table entry.** ShowCategorySlots 0x4133e0: the cat 10 loop bound the original forms as
  `(first + 4) + 2` is `first + cap[10] + 2`; the start `first + cap[10]` is the CSE that cl folds to `+ 4` only after the
  CSE was formed (`+ 4 + 2` written as literals folds to `+ 6`). MATCH.
* **A ternary condition joins two arms at one byte test.** Not enough for DropCrew 0x42d6e0: a +1 dummy reference of `slot`
  at the top gives the original's edi allocation (calibration only; the real reference was not found).

**Use.** Before calibrating registers, check whether the original's size and frame agree with ours. A size gap means a statement
is written more or fewer times than the original (look for blocks that fold away on some paths, and for duplicated tails);
a frame gap means a declaration size or a missing/extra array copy. Look for literals that could be entries of a local
`const` table in the same function.

## 47. Message handlers are switches; `||` arms have a body each; parameter copies live in argument slots  -- SOLVED (cases, 2026-11-10 sweep outside PageBarracks)

**Cases (cl 13.10 /O2, real TUs, all MATCH unless noted):**
* **A single-case `switch` places the fallback after the tests.** `if (msg != X || id != Y) return MenuGroup::Message(..);
  handler; return 0;` and `if (msg == X) {..} return MenuGroup::Message(..);` put the fallback block at the end of the function.
  The original's layout (msg test `jne` to the fallback right after the tests, the handler reached by `je`) is
  `switch (msg) { case X: switch (id) { case Y: handler; return 0; } } return MenuGroup::Message(..);` (GroupComStatus 0x48d2a0
  264 -> 0, PageNetMain 0x4809e0 236 -> 0 with the next item). Look for it in every Message whose fallback the original keeps first.
* **Argument evaluation order shows a local.** NetMain's error prompt fetched the title string (0xbc2) before the text: `char* t =
  GetString(0xbc2); ShowOK(t, GetString(0xcb7));` at both ShowOK sites (they are cross-jumped into one tail, so both must change).
* **An `||` of two arms with one body was two arms with a body each.** PageMuseum FillClasses 0x467900: `if (A || B) {body}` gave one
  merged body; the original has `if (A) {body} else if (B) {body}`, and cl cross-jumps only the common call tail (each copy keeps its
  own `if (numItems == 0) m_unit = i;`). The same split in SelectClass 0x467a70 (no calls, so nothing to merge) fixed the
  list/index register swap through the extra IL references (item 45).
* **Item 21 for allocation sizes.** `EngAlloc(sizeof(T*) * p->m_count, ..)` compiles to `shl edx, 2`; the original's
  `mov eax,[..]; lea edx,[eax*4]` needs `int n = p->m_count;` first (PageMuseum LoadSides, RecognitionManual LoadClasses, where it
  also fixed the sides/side registers; PageCampaign NewPatrol with the CareerUtils StartNewPatrol form).
* **A store that the original schedules after argument loads was written after them.** NewPatrol: `g_daysAtBase = 0;` came before
  the AddMinutesToDateAndTime arguments in ours; the original loads the patrol fields first. Computing the date and time into
  locals, then the store, then the call gives the original (and g_pGame stays in ebx through the block).
* **Helper hA, Mission/sh3commands (details: Mission/TU_MAP.md, sh3commands/TU_MAP.md, "2026-11-10 sweep (helper hA)"):**
  * a running value spilled into a parameter's slot is a local copy of the parameter (`float bestDist = maxDist;`, cl homes it in
    the dead argument slot; MisContacts FindNearest/FindNearestEx);
  * a member re-read at each test keeps a re-test that cl threads for a local copy (item 31; MisEvTrigObj UpdateTonnageObjective/
    Trigger, MissionGenerator IsGroupAcceptable), and index form `m_pTubes->m_pTubes[t].f` instead of an element-pointer local
    (SelectTube, SetTubeMask);
  * one result variable and one return (items 10/37): LockTDC, SubCmd ReportTimeToTurn;
  * reading the member just assigned instead of the parameter changes store scheduling (SPlatformInfo ctor).

* **Helper hB, game/menubase (details: game/TU_MAP.md, menubase/TU_MAP.md):**
  * a `double` local holding one factor is loaded first in a product cl would otherwise commute (item 32 family; Terrain
    CTerrainSector::Render `double z = proj->z;`, AddForestObjects split `double x = ..; x += ..;`);
  * item 37's "loop of two" also fixes adjacent member copies in copy constructors (MenuGroup copy ctor, SaveScrollOrigin);
  * the item 40 store-order search as a greedy "move one statement" script matched MenuButton's ctor in two rounds (FITTED);
  * `long date, time;` declared in the block that uses them (gameinfo ComputeCrewQualification: the spill slots are shared as in
    the original).

**Not this item (probe, 2026-11-10):** a rotated loop without alignment padding (NetSettings Broadcast 0x409a40, MapTools CMapRuler
OnClick 0x4aa800). cl 13.10 pads every loop it builds, including goto loops; the only unpadded loop found in probes is the one cl
makes from a self tail call (`void f(T* p) { if (!p) return; ..; f(p->next); }`). No such form fits Broadcast; open.

## 48. Memory-resident loop counters, per-block frame objects, and the je target of an inline helper  -- SOLVED (cases, PageBarracks pb9 pass)

**Method: map the frame against the original first.** A scratch frame mapper (pass scratch, removed) aligned our /FAsc listing with
the original instruction by instruction (registers, immediates and `[esp+N]` normalized), took the push depth from the listing's
`_x$[esp+N]` operand, and printed, per object and per source-line range, the original's frame offset. This finds what a histogram
of displacement pairs cannot: one of our objects whose accesses go to two or three different original objects.

**Cases (cl 13.10 /O2, real TU):**
* **A loop counter that cl keeps in memory (`mov eax,[esp+x] / inc eax / mov [esp+x],eax` in a loop without calls) is an
  address-taken variable.** In BuildCrewPage 0x413890 the two such counters sit exactly where FindCrewSlotForQual's two out
  parameters live: the original reuses the `&comp, &slot` pair as the counters of the first two loops (`for (i = 0; i < 3; i++)`,
  `for (k = 1; k < 7; k++)`, then `FindCrewSlotForQual(&i, &k, 3)`). Ours had separate counters, which cl kept in registers and
  strength-reduced (`m_2810[k]` as a pointer IV where the original reloads k and indexes). With this alone the normalized
  instruction difference falls from 78 to 47 and all pointer-IV temps are gone. BuildQualPage 0x414450 shows the same: one address-taken variable (the snorkel/sensor `slot`) is the memory
  counter of seven loops (not solved, see the TU map).
* **One of our arrays read by several blocks can be several objects in the original.** BuildCrewPage's top-level `pos`/`uv` mapped to
  three and two original objects: the emblem read (two floats), the CT Pos/Mat read, and one pair shared by the gun loop and both
  radar blocks. Declaring them that way (`float pos[4], uv[4], gpos[4], guv[4]; float x, y;`) gives the original's frame.
* **A gap in the frame is a declaration size, and can be a bug.** The same function's `section` buffer is 32 bytes in the original
  (a 12-byte gap before the next object); ours had 20, and `sprintf(section, "RadarWarningReceiver")` writes 21 bytes (logic fix:
  overflow by one).
* **`(v = call()) != expr` evaluates the call first.** `if (cfg->GetPrivateProfileInt(..) != CareerB()->m_equip[k])` loaded the
  career chain before the call and spilled it; the original calls first and compares `cmp eax, [mem]`. The assignment form (the
  spelling BuildQualPage already used) fixes all three sites; `CareerB()->x != call()` does not. BuildCrewPage 1693 -> 62.
* **The je target of an inlined test shows which statements are inside it.** Action 0x43a2d0's four crew messages: the original's
  `IsCrewSlotFilled(2)` jumps past the flag reset and QueueMessage, so both are inside the `if` with AddEntry (logic fix; ours queued
  the message and cleared the flag when the radio slot was empty). 3521 -> 3252.
* **Argument order of an inline helper decides when its by-value copies are loaded.** With the text as the helper's last argument
  (`BarracksCrewMessage(flag, msg, date, time, g_MenuStrings.GetString(id))`) the call is evaluated first and date/time are copied
  after it, as in the original; with the text first, or a `char* s = GetString(str)` in the body, the copies come before the call.
  The four blocks then match. 3252 -> 3150. (Item 47's "argument evaluation order shows a local" is the same family.)
* **An out parameter written through `&param` is a separate local in the original when the parameter's register range is not
  split.** DropCrew 0x42d6e0: the original keeps `slot` in edi from before the cat 9/10 tests to `cmp edi, -1`, stores either
  FindEmpty2's result or edi into slot's argument home and reads it back from there. That is `int dst; if (slot == -1) dst =
  FindEmpty2(cat, &count, &dst, idx); else dst = slot;` (cl packs dst into the dead argument home, as item 47 says for copies);
  `slot = FindEmpty2(.., &slot, ..)` makes slot address-taken, and cl splits its range. 867 -> 75.
* **A same-TU callee's register effects follow its codegen.** DropCrew keeps `this` in ecx across CancelDrag (no `mov ecx, ebx` before
  the next call); the original reloads it. CancelDrag matches, but it calls ShowCrew, which does not yet; declaring CancelDrag
  `inline` did not change it. Check the callees' status before calibrating such a difference.

**Negative (UpdateCrew 0x435b30):** the FITTED `long t = time; long d = date;` copies before IsCrewSlotFilled give the same code as an
inline helper with by-value date/time (measured), so they are an inline helper's copies; such a helper was not applied because it
moves the `new CLogText` lines into the helper. The three m_1c zone messages also copy date/time in the original (with the copies,
our frame top is the original's: z, maxZ, time, date), but every helper form tried (six parameter orders, `if (*f) return`, `this`
instead of the buffer) moves the loop's registers (2801-2844 against 1980).

## 49. Locals the original did not have, inline-body boundaries, and stores kept behind loads  -- SOLVED (cases, 2026-11-10 second sweep outside PageBarracks)

**Cases (cl 13.10, real TUs, all MATCH; details in the TU maps' "2026-11-10 second sweep" sections):**
* **A derived-pointer local takes a register of its own.** PageNavalAcademy Message 0x466d20: `MenuText* text = (MenuText*)((char*)item
  + 0x3c); text->SetText(..)` swapped id/course between ebx and edi; with the item pointer as the local and the cast at the call
  (`((MenuText*)((char*)it + 0x3c))->SetText(..)`) the function matches (item 43 family).
* **One return per handler, not one per case.** PageMuseum Message 0x4683c0: `case X: ...; return MenuGroup::Message(..);` in every
  case gave other tail merging and msg/p registers; `break` to the single final return matches (the item 47 switch shape).
* **A frame gap below a scalar is the head of an array whose constant elements were folded.** PageDeckgun Draw 0x478790: the frame was
  0xc short and `alpha` sat 12 bytes above its neighbour: `float color[4] = { 0.4f, 0.7f, 0.4f, 0.9f };` (only `color[3]` is ever
  stored; the others become push immediates) gives the original frame (item 46).
* **Inline helpers set statement boundaries (helper hA2, Mission).** CGunCrewTask ctor 0x4c2200 and Start 0x4c1700 (item 2's old
  cases): a member struct with an inline `Init()` called per instance, plus an inline `Zero3(float*)`, gives the original store/push
  schedule; the same stores written out give 54-62 bytes, a loop over `Init()` 49, two `Init()` calls alone 23. IsGroupAcceptable
  0x4bc6b0: an inline helper's pointer-parameter copy gives the leader load eax.
* **Item 40 for memset:** a `for` zero loop (still `rep stos`) puts the vptr store before `xor ebx,ebx` (SH3Commands ctor, 20 -> 4).
* **Float `a + b` of two memory operands is commuted freely; a `double` copy of the operand the original loads first fixes it**
  (MisSelection Update 0x4b8920, Selection_GetWorldPos 0x4b8b10; generalises item 47's Terrain case).
* **Item 5 also keeps a load after a store.** When the original loads `p->x` after storing `p->y` and cl hoists the load, read `p->x`
  through a reference or pointer: LinkMenuItemsH/V 0x4cce80/0x4ccee0 (`MenuControl*& f = first; .. = f->ID[0];`), CGameInfoMsg
  ctor 0x4e41f0 (`unsigned short* flags = &m_Flags; *flags |= 0x104;` after the owner store). MenuTexName ctor 0x4caf10: the
  store inside the call argument, `strcpy(fileName = p, name);`, schedules `fileName` after the `name` load (menubase.h).
* **Item 21 for EngAlloc size members** (MenuListBox ctor 0x4d5960, Grow 0x4d2900): `int n = m_itemLen;`, `int sz = m_maxItems + n;`.
  No effect on an inline `strlen(text) + 1` argument (SetItem/AddItem/InsertItem). Copy constructors: try the src copies before the
  constant stores (MenuScrollText copy ctor 0x4d4f30) before a full order search.

**Emission order (fullcheck), see cl-emission-order.md and the Pages TU map:**
* `??_GBase` of an inline-dtor base emitted at the TU end (GroupComStatus 0x48d590 after Action): define operator new/delete after the
  class headers (`KERNEL_DEFER_OPERATORS`, EngOperators.h included after them; FITTED), so `??_G` waits for `??3`.
* A `static inline` helper that cl compiled and then inlined everywhere stays in the object as an unreferenced static COMDAT;
  fullcheck counts it in the span (the linker drops it). Use a plain `inline` (FindGameObjectGS, PageDeckgun FtoU).
* PageCampaign, PageDeckgun, PageNavalAcademy as /Yu users: the functions after `??_G` need a PCH inline (MenuStr,
  FindGameObjectL), or a FITTED `(void)&MenuStr;`.

**sh3match caveat (hA2):** a vftable referenced only by the ctor and dtor is placed from the first referencing function; a misaligned
dtor gives a "contents" reloc error in an otherwise identical ctor (SH3Commands 0x50fa50/0x50f6d0).

## 50. Per-block frame objects are packed by liveness; memory "loop counters" can be spilled IVs; an inline helper's temp copy decides two scratch registers  -- SOLVED (cases, PageBarracks pb10 pass)

**Cases (cl 13.10 /O2, real TU):**
* **cl packs address-taken arrays by liveness, not by scope.** BuildQualPage 0x414450 used one function-level `pos[4]`/`uv[4]`; the
  original's accesses go to four 16-byte objects. Declaring `float pos[4]` / `float uv[4]` at the top of every block that reads
  them (the outer loop body for pos, each inner `Mat`/`Crop` loop body for uv, on the existing `{` line) gives exactly the
  original's partition: one object for the buf-blocks' uv and the CLK_ pos, one for the buf2-blocks' uv, the later blocks' pos and
  the `gun[4]` array, one for the early pos and `sub[5]`, one for `ids[3]`/`upg[5]`/the SUBS3 pos. Function-level arrays whose live
  ranges do not overlap (ids, gun, sub, upg) were already sharing slots, so the frame mapper (item 48) is the tool: a slot that
  several of our objects map to, or one object that maps to several slots, is a per-block declaration. Positional 6710 -> 5730, the
  frame is the original's 0x66c. The gaps then also give `key[16]` and `section[32]` (the next object starts there).
* **A `mov eax,[esp+x] / add eax,4 / mov [esp+x],eax` counter is a spilled IV, not an address-taken variable.** The original's
  bottom slot holds the snorkel/sensor `slot` *and* the spilled counters of seven loops; one of them (the gun loop) counts in
  bytes (`add eax, 4 / cmp eax, 0x10`), which an address-taken `int` cannot do. Using `slot` as the loop counter (pb9's lever) is
  therefore wrong (6710 -> 7461). The remaining difference is that cl packs ours above the arrays (open).
* **An inline helper's copy of a member moves two scratch registers.** ShowCrew 0x418b50: HasQual's `int k = m_3d4; if (k != -1
  && ..) { if (k >= 4) k += 2; ..quals[k] }` gave the record offset in eax and k in edx; the original has them swapped.
  `if (m_3d4 != -1 && ..) { int k = m_3d4 >= 4 ? m_3d4 + 2 : m_3d4; ..quals[k] }` (item 31, re-read the member) swaps them, and
  without the `b = m_2108[i]` local (the original reloads m_2108[i] after the first store) ShowCrew MATCHes. ClearSelection (the
  other HasQual caller) stays MATCH.
* **A table pointer local where the original indexes the table.** SetCampaignMode 0x4378a0: `CCrewQuota* quota = &g_CrewQuota[mode];`
  compiled to `[edi]`/`[edi+0x48]`; the original folds the table address into every access (`[edi+0x5fd6b4]`), i.e.
  `g_CrewQuota[mode].cat[n].count` at each use. With it the function has the original's size (4955 -> 4973); then
  `m_1d6c[g_CampaignMode * 13 + i]` written in the call (no `k = ..` copy) in the m_1d38 and m_138c calls and the slot-11 call. 1682 -> 674.
* **Negative.** The same pointer-to-index rewrite of `CCrewPool* p = &g_CrewPools[g_CrewPoolSel]` in UpdateSlider, ShowPoolRange,
  MoveToCareer, PoolPageUp and HireFromPool is worse everywhere (and loses 0x4180c0's MATCH): those pointers are real.

## 51. File statics do not alias `this`; header inlines that wait for later callees; redundant parentheses; float compare operand order  -- SOLVED (cases, 2026-11-10 third sweep outside PageBarracks)

**Cases (cl 13.10, real TUs, all MATCH unless noted; details in the TU maps' "2026-11-10 third sweep" sections):**
* **A `static` global that is never address-taken cannot alias `*this`, so its stores are scheduled freely against the vptr
  store (item 2's last open case).** SH3Commands ctor 0x50fa50 / dtor 0x50f6d0: the original stores the vptr before `xor ebx,ebx`
  and the `s_pSH3Commands = 0; s_bInputLocked = false;` stores. With `static bool s_bInputLocked;` cl knows the bool store is
  independent of `[edi]` and schedules the zero first; with external linkage (`bool s_bInputLocked;`) the store must follow the
  vptr store and both functions match (FITTED linkage; nothing else references the variable). Look for this whenever the
  original keeps a `this`-relative store before a global store that ours hoists past it.
* **An in-class inline that calls a function defined later in the .cpp defers every out-of-line caller to the end phase.**
  SH3Commands::IsContextActive 0x50f690 called the in-class `IsCurrentContext` (which calls FindContext, defined in the .cpp);
  a TU-local `inline` helper defined after FindContext with the same body compiles in place (FITTED; emission order only).
* **One return after the switch, not one per case (item 49 again).** PageInterior Message 0x4749a0: `case X: SetupScreen(..);
  break; ... default: ReleaseScreen(); } return 1;` gives the shared tail the original's `mov ecx, esi` before `push eax`.
* **/Yu "case (b)" can need several late inlines.** PageInterior (fullcheck): /Yu user, ReleaseScreen as an out-of-class
  `inline` at its address position, `IsDragging()` in OnDrag, and three FITTED late inlines (MapViewAt, IsPickable, GunActive)
  put every function after Message behind `??_G`, as in sh3.exe.
* **Redundant parentheses are not free (helper hB3).** `(a - b) + c` and `a - b + c` are the same expression, but cl evaluates
  the parenthesized form later (after or between the argument pushes). DrawBitmapThreeSlice 0x4cd620, DrawBitmapNineSlice
  0x4ccf50, MenuEditBox::Draw 0x4d1860 MATCH once hand-added parentheses are removed (item 15 is the converse: parentheses that
  change the association do change the order). A 2-element pointer array zeroed by `lea edx,[esi+off] / xor ecx,ecx` stores is
  `memset(arr, 0, sizeof arr)` (item 17; MenuItem ctor).
* **The operand order of a float compare is visible (helper hA3).** `lo >= hi` and `hi <= lo` test the same (NaN included), but
  cl loads the left operand first, which decides the fld/fcomp orientation and how a parameter copy is made (RandomizeAimError
  0x4c1d60). Read `test ah,1 / jne` + `test ah,41h / jp` against the source before calling a difference a NaN fix; MisFight
  Attack 0x4c2440 was one (`if (!(depth >= lo && depth <= hi)) return;`).
* **A value kept on the x87 stack across a same-TU call (helper hA3, MisEvTrigObj Solve 0x4b63d0):** cl keeps st(0) live across
  the call only when it has already compiled the callee; a header `inline` never inlined is emitted after its callers, so the
  call is assumed to clobber the stack. An ordinary member defined in the .cpp before the caller gives the original (non-LTCG
  counterpart of item 39).
* **Item 49 additions (hA3):** a pointer to two adjacent members (`double* d = &u->m_dX; d[0] = ..; d[1] = ..;`) moves the
  pointer load before the fld (PlaceNear 0x4bc9f0); `float& r = rate; r = -r; f(r);` keeps the store/reload and stops cl hoisting
  common loads above a two-call if/else (Turn 38 -> 10); re-reading `m_pPlayers[i]` instead of a pointer local keeps a second
  inline distance on the x87 stack (DistanceToPlayer 0x4b9c20); an argument read before a call in a later argument slot is a
  local (TargetWithDeckGun/AAGun).

* **SH3Controllers rsw pass (2026-11-10), the same reading rule, five MATCHes:** `fld [+0x5BC] / fcomp [+0x1BC] / test ah,41h / jne` is
  `in[0x5BC] > in[0x1BC]` (UnitMark::Action, was `in[0x1BC] < in[0x5BC]`); `p[1] > m_fMax` (GenHeightControl::Action); `test ah,1 /
  jne` after `fld a / fcomp min` is `a >= min` (CSensorData::InBearing, was `!(a < min)`; the same in Sweep's search); the success
  `return 1` placed first is the nested positive form (CRadarView::InRange, item 37); a bool stored as `mov al,1 / jmp / xor al,al`
  is `!(x < y) ? true : false` (GetSweep; the plain `!(x < y)` stores `mov eax,1` / `xor eax,eax`).

**Measurement caveat:** `build/tus` objects are only refreshed by `buildtus.py`; sh3match compiles in a per-process work dir
(kept in `build/show_obj` only with `--show`). Emission-order probes must read the object of the same run.

## 52. A reference read of an index changes the scratch registers after a call; a load above a store shows the statement order; a re-read through the pointer stops jump threading  -- SOLVED (cases, PageBarracks pb11 pass)

**Cases (cl 13.10 /O2, real TU, all MATCH):**
* **Scratch-register rotation after a call follows the IL of the index.** The same statement `career->m_30[x] = GetSkill(x,
  &career->m_74[x]);` compiles after the call to `mov ecx,[g_pGame] / mov edx,[ecx+0xd8] / mov ecx,[edx+0x83c] / mov eax,<x>` or to
  `mov eax,[g_pGame] / mov ecx,[eax+0xd8] / mov eax,[ecx+0x83c] / mov edx,<x>`. Ordinals, `CareerB()` spellings, float temps
  and pointer arithmetic do not choose between them; reading x through a reference does (`int& tk = targets[k];`, or an inline
  helper with a `const int&` parameter). BalanceGive 0x428b00: only the second of two identical arms takes the reference (the
  original's arms differ). DropCrew 0x42d6e0: `__forceinline BkUpdateSkill(pg, const int& cat)` for both updates; the same
  rotation also decided the register of the next `*srcCat` load and with it the `mov ecx, ebx` after CancelDrag (no
  callee-knowledge question). The reference helper also reproduces a reload of a local array element after a call (FillSecondOfficer
  0x42aea0: `lea esi,&slots[i]` / `mov eax,[esi]`), which before only `volatile` gave. These forms are FITTED.
* **A load scheduled above a store through which it could alias was written before it.** UpdateItem 0x42a3e0: the original loads
  `*item->m_a4` before `fstp [g_itemTrainTime + ..]`; cl does not move a pointer load above a store to a global, so the source
  stores `g_5fd860[..] = *item->m_a4;` first and updates g_itemTrainTime after (two different globals: their stores are
  reordered freely, which hides the order). Also there: a by-value parameter that the original never reassigns (`n += k - base`
  became `int idx = n + k - base;`, the sum then lands in the `k - base` register as in the original).
* **Jump threading of repeated float tests.** `if (*v < c && !a) {..return;} if (*v >= c && !b) {..return;} if (*v >= c) X;`: cl
  threads the second test's false edge past the third test (same value, no store between). The original jumps to the third test,
  which reads `*item->m_a4` (the pointer v was loaded from) instead of `*v`: the same load in the code, another IL expression.

**Use.** When the only difference after a call is which of eax/ecx/edx gets the reloaded chain and which the index, try a reference
to the index before calibrating counts. When the original hoists a load above a possibly aliasing store, reorder the two source
statements. When the original keeps a redundant test that ours threads away, spell the repeated operand differently.

## 53. A call result kept across the next call is an expression temp (spilled); which statement comes first decides a cached 0; PCH inlines and late operators place `??_G`  -- SOLVED (cases, 2026-11-10 fourth sweep outside PageBarracks)

**Cases (cl 13.10, real TUs, all MATCH unless noted; details in the TU maps' "2026-11-10 fourth sweep" sections):**
* **The title-bar ResetAlpha family (8 functions).** sh3.exe spills the first GetTextWidth result (`mov [esp+x],eax`) across the
  second call and keeps `t` in edi; ours had `int w1 = ...;` and gave w1 a callee-saved register (ebp), into which cl then also
  cached 0 for the earlier stores and pushes (224 bytes). The original is one expression, `float w = (float)(F(t)->GetTextWidth(
  t->m_text, 1.0f) - F(t)->GetTextWidth(t->m_text + 1, 1.0f));`: cl evaluates the right call first, and its result is an
  expression temp, which is spilled across the left call, not allocated. The font must be read at each call
  (`((MenuFontMetrics*)t->m_font)->`): with the inline accessor `FontOf(t)` both font loads are hoisted above the first call
  (the inline's by-value parameter copies, item 20 rule 4; 229). So: **a value that sh3.exe spills across a call while a free
  callee-saved register exists is often a temp of a larger expression, not a named local.**
* **Statement order decides whether a constant shares a register with a later value.** Where sh3.exe caches 0 in the register
  that `t` takes afterwards (SetPlayerName 0x453150 ebp, Videosettings 0x472190 ebx), the last zero store
  (`*(int*)(game + 0x10c) = 0;`) is written before `t = *gameTitle;`; read first, t's range overlaps the zero's and cl stops
  caching 0 (5 of the 8 functions are that way round).
* **/Yu for page TUs (cl-emission-order.md "??_G and late callees"), applied to six more pages.** The functions sh3.exe emits
  after `??_G` use a PCH inline: here FindGameObjectL (PagesL_ext.h) for the game-page lookup and `MenuStr(id)` (menuruntime.h)
  for one GetString per function (FITTED where nothing natural fits). A header with `<math.h>` after the PCH (PagesD_ext.h)
  compiles the PCH operators first and cancels the effect. An ordinal pin (item 11) must be re-tuned when its TU becomes a /Yu
  user (Videosettings Message: window 38..43 -> 54..59).
* **Late operators for a non-PCH TU (MisConsole, GroupComStatus precedent).** `KERNEL_DEFER_OPERATORS` plus EngOperators.h
  after the class header defers every `??_G` and every `new` user to the end phase. Inherited vftable-only virtuals (IInit::vf01)
  are emitted with the first compiled vftable user; in-class ctors/dtors are compiled at the header, so out-of-class `inline`
  definitions at sh3.exe's position move them (FITTED).
* **Item 51 again:** NavMap DrawCoarseGrid 0x4a4ef0 33 -> 27 with `(a + b - (l + r) * s) * 0.5f` for `((a + b) - (l + r) * s)
  * 0.5f` (STUB). A cast that looks redundant may not be: MisFight Turn's `(float)(d * 3.0f) * k` keeps the two constants apart
  (without the cast cl folds them).

**Not solved:** sh3commands MenuCmd/SoundCmd/VoiceCmd emission order (measurements in sh3commands/TU_MAP.md: a PCH and
out-of-line Cmd members reproduce most of SoundCmd's and VoiceCmd's order, but the real compile always emits CreateInstance after
the Cmd's `??_G`), MisSelection's ??_GSelTarget (Mission/TU_MAP.md).

## 54. Calls in an argument list evaluated before the first push: inline string getters; a global read before a call: a by-value helper argument  -- SOLVED (cases, PageBarracks pb12 pass)

**Cases (cl 13.10 /O2, real TU; details in SH3/Pages/TU_MAP_41fe00-43d800.md, "Twelfth pass"):**
* **All calls of an argument list before any push = the calls go through an inline function.** The original's Action 0x43a2d0
  `sprintf(buf, fmt, s52, n0, max0, s53, n1, max1, s54, n2, max2)` calls GetString(0x54), (0x53), (0x52) back to back (results
  kept in ebx/ebp/eax) and then pushes everything; `g_MenuStrings.GetString(id)` in the argument list interleaves the pushes with
  the calls. menuruntime.h's `inline char* MenuStr(int id)` gives the original (inline results become temporaries ahead of the
  argument evaluation). In PageBarracks it was neutral everywhere else, so the whole TU uses MenuStr now. Look for this whenever a
  call with several string arguments hoists the calls.
* **A global loaded before a call that could change it = the value was a by-value argument of an inline helper.** UpdateCrew
  0x435b30's damage messages load `g_566898[type]`, form `+ 0x27c` and only then call `GetString(0x279)`; written as
  `char* fmt = GetString(0x279); sprintf(buf, fmt, GetString(g_566898[type] + 0x27c));` cl must reload the global after the
  call. `__forceinline void BkFmt(char* buf, int fmt, int str) { char* f = MenuStr(fmt); sprintf(buf, f, MenuStr(str)); }` called
  with `g_566898[type] + 0x27c` reproduces it (FITTED). It also fixed what pb11 had measured as "the number of g_566898[type]
  reads": with the damage helper in place the zone helper's frame top and the child loop's allocation hold together (n 101 -> 36).
* **Float compare operand order shows above stores (item 51 + item 52).** `m_378 == g_pGame->m_sim->m_828` loads the chain first;
  the original loads `this->m_378` first and the scheduler lifts it above four `this` stores (same base, other offsets). Writing
  `g_pGame->m_sim->m_828 == m_378` gives both (Action, 40 bytes).
* **A table pointer local where the original indexes the table (item 50 again):** Action's `CCrewMode* cm =
  &g_CrewData.modes[mode]`; indexing at each use adds 32 bytes, toward the original's size.
* **A pointer computed before an if chain in every inlined copy is a local of the helper.** BarracksShowSel's `&g_Crew[idx]`
  (`imul ecx,0xe4 / lea edx,[ecx+g_crew]` before the m_748/m_74c tests, a folded `push &g_Crew[0]` in the idx = 0 copy):
  `SCrewRec* c = &g_Crew[idx];` next to the pool pointer gives the original's size (Action 7420 -> 7488 = the original).
* **NaN branch:** `fcom 0.0 / test ah,41h / jne` to the "<= 0" block is `!(x > 0.0f)`, not `x <= 0.0f` (logic fix in UpdateCrew;
  item 51's reading rule).

**Use.** When the original evaluates something earlier than the source allows (a global before a call, all calls before the
pushes), look for an inline function boundary there before reordering statements. Score both normalized counts and size: here
the positional byte count rose (UpdateCrew 1980 -> 2193) while the shape converged.

## 55. Member zeros stored through a `float *` local stay behind the vptr and the float updates; a kept `x87` result is `step -= m`  -- SOLVED (cases, CameraBehavior rsw pass)

**Cases (cl 13.10 /O2 /Ob2, CameraBehavior.act, all MATCH; camerabehavior.md "rsw pass"):**
* **Item 2's shape in constructors and Init functions.** The original stores the vptr, the constants and the float updates first and the
  zeroed member vectors last (`mov [esi],vftable` before the `mov [esi+0x7c],eax` run; Init's `fld/fmul/fstp` before the zeros); ours hoists
  the `xor eax,eax` zero run to the top.  Writing each vector through a pointer local, `float *v = m_vVel; v[0] = v[1] = v[2] = 0;` (or an
  existing helper taking `float *`, FreeMove's `FM_Zero`), keeps them in place: a store through a `float *` may alias the other float
  members, so cl does not move it above them.  Eight functions (CAxisRotation x2, CElasticPendulum ctor and Init, CMechPendulum x2 and,
  through the inlined ctor, its Clone/CreateInstance, CSphericalMove, CFreeMove).  Try it before a statement-order search (item 40) when
  only the zero run is out of place.  Not universal: in CSpring(list), inlined into two CreateInstance functions, it breaks the one that
  matched.
* **Store order by blocks.** When item 40's "move one statement" search finds nothing, permute whole groups of statements: CCameraParams'
  two ctors need the saved viewport before the saved projection (both ctors the same way, which supports it as the source order).
* **A value kept on the x87 stack across a compare is a compound assignment.** CCameraParams::Action: `step = -dt; m_fZoom -= dt; if
  (m_fZoom < 0) step -= m_fZoom;` keeps the new zoom on the stack (`fcom`, then `fsubp`); `step = -dt - m_fZoom` reloads it.
* **A second identical exit block is a second `return` in a nested block** (CSubFolow::Message: `if (Get()) { ...; return 0; } return 0;`
  inside the message test); cl does not merge it with the outer return.
* **SH3Controllers rsw pass (2026-11-10), more cases (MATCH):** ShiftTexture's list ctor (inlined into CreateInstance 0x10010eb0:
  `float *s = &m_fVSpeed; s[0] = 0; s[1] = 0; m_fUSpeed = 0.2f; float *v = &m_fU; v[2] = 0; v[1] = 0; v[0] = 0;`), Flag's list ctor
  0x100079d0 and copy ctor (Clone 0x10007dc0: `float *v = &m_f50; v[2] = 0; v[1] = 0; v[0] = 0;`), Caustics' list ctor 0x100044a0
  (`float *p = m_LastPos; p[0] = p[1] = p[2] = 0;`) and WaterReflection's list ctor 0x10013490 (`float *n = m_vNormal; n[0] = 0;
  n[1] = 1.0f; n[2] = 0;`).  The pointer local puts the vptr store first in every one; the zero order inside it follows the source.
  Not enough for BumpMap's list ctor 0x10003810 (every store through `BumpParams *p`: 67 -> 51 byte diffs, the vptr still late).

## 56. A redundant `(float)(a * b)` moves a scheduling slot; a folded constant pair hides a logic error; arrays the frame shows as scalars  -- SOLVED (cases, 2026-11-10 fifth sweep outside PageBarracks)

**Cases (cl 13.10, real TUs, all MATCH unless noted; details in the TU maps' "2026-11-10 fifth sweep" sections):**
* **`(float)(x * k)` around a float product is a separate IL node and moves neighbouring int / x87 instructions by one
  slot (helper hA5).** SubCmd FireTorpedo 0x511ba0 (10 -> 0): `float angle = (float)(tdc->m_fFireAngle * 0.017453292f);`
  puts the dead `add r,0Bh` of `m_fParams[stern ? 12 : 11]` before the `fcom`, as in sh3.exe. NavMap DrawCoarseGrid
  0x4a4ef0 (27 -> 0): the four `m_mapX * 8.333333e-06f` products cast that way move the int flags chain one slot later
  (all four needed; partial forms 13-29). Item 53's `(float)(d * 3.0f) * k` (constants kept apart) is the same node. Try it
  when an int op sits one slot off inside an fld/fmul/fcom chain. No effect on MisFight Turn. FITTED.
* **Two constants cl folds into one `fadd` = a lost term (logic fix, helper hB5).** MisCmd RoundedBits: `x + 0.499f +
  8388608.0f` compiled to one `fadd 8388608.0`, dropping the 0.499 bias; sh3.exe has both fadds, i.e.
  `(x + 0.499f) + 8388608.0f` (CheckSpeed 0x513fc0 now 415 of 437 bytes, still STUB). Count the constant loads of the
  original before trusting a left-associated float sum of literals.
* **Scalars, not arrays, when the original's slots are non-contiguous or reused (helper hB5).** TerUtils BezierPatch
  0x5070f0 (528 -> 0): `tan[4]`, `ret[4]`, `col[4]` are separate locals (sh3.exe puts tan3 below tan0 and reuses ret0..3's
  slots for later scalars); the rows are `c.z*t3 + c.y*t2 + c.x*t + c.w` with one FITTED regrouping (item 15), the inner
  loop reuses `s*s` (genuine rounding order), and `for (..; j++, k++)` gives `inc j` before `inc k`. PageLayout ctor
  0x47b710 (362 -> 0): `memset(m_148[i], 0, sizeof(m_148[i]))` per iteration (item 17: the `xor edi,edi` re-done each
  pass) and `m_178 = m_17c = -1;` (item 18: the leftmost target is stored last).
* **Emission order (cl-emission-order.md "InOutCmd and MisSelection"):** the first compiled user-written vftable user emits
  the vftable-only members and `??_G`; a waiting `??_G` is deferred at its class position and only moves behind later
  deferred functions by waiting for one compiled in end sweep 1 after it (sweep 2). Defining a function before the one it
  calls is the natural lever to put it into the end phase at a chosen rank (MenuCmd HandleCommand into its padding lines,
  MisSelection ~SelTarget/Set/SelectPart).

**Not solved:** MisFight Turn 0x4c2740 (10; sh3.exe's then-arm looks like a duplicated single-call tail cl does not
duplicate), PageFore Message 0x456790 (146; sh3.exe reloads m_title/m_scroll at the join, 9 bytes longer, no source form
kills the CSE), SoundSM `??_GCUboatStateAction` (Menu TU map).

## 57. Null-test structure places a push; early returns place blocks; an allocation through an inline `operator new` is an extra temp; a reused array shows in the frame  -- SOLVED (cases, plugin sw2 pass)

**Cases (cl 13.10 /O2, real TUs, all MATCH unless noted; details in camerabehavior.md, particles.md, sh3controllers.md "sw2 pass"):**
* **Where a callee-saved push lands follows the shape of the null tests.** CShocksCollision::OnCollision 0x10009ce0: the original pushes esi
  before the `!other` test, so every null exit pops esi; `if (!other || !other->target) return false; r = ..->FindByID(..); if (!r) return
  false;` pushes after it.  `r = 0; if (other && other->target) r = ..; if (!r) return false;` (or one condition with the call inside) gives
  the original.  Mech OnCollision 0x10009ef0: `if (!target) return false; if (x > FLT_MIN) {` puts `push edi` after the first `je`.
* **An early `return` decides block placement.** Mech OnCollision: with `if (s != 0) {force}` the force code followed the unclamped path;
  `if (s == 0) return false; force` lays it after the clamped `s = 7` path and the macro's re-evaluation at the end, as the original (54 ->
  12 instructions), and then item 32's `double t = s * inv;` matched.
* **A clamp whose value stays on the x87 stack across the compare is a ternary with the expression in both arms** (a MIN macro's expansion):
  `7.0f < x * k ? 7.0f : x * k` (cl CSEs the product, `fld 7 / fcomp st(1)`, stores it only on the unclamped path); `float s = x * k; if (7 <
  s) s = 7;` stores it first (OnExplosion 0x1000a030, 11 -> 6 instructions).
* **A frame one array smaller than ours, with both uses in the same slots, is one array reused** (OnCollision: the force vector reuses `v`;
  frame 0x20 -> the original's 0x14).  Check the frame (item 46) before calibrating x87 scheduling.
* **The memcpy count register after an allocation (`mov edi, eax / mov eax, ecx` vs ours `mov edx, ecx`) comes from the allocation, not
  the memcpy.**  Every memcpy spelling compiles the same; `p = new(__FILE__, __LINE__) T[n];` through an inline `operator new(size, file,
  line)` (still one `EngAlloc(n * sizeof(T), file, line)`) makes the inline's return value an extra temp and gives the original's registers
  (Particles copy ctors 0x100037d0 / 0x100081f0 MATCH; probe `re/experiments/sw2_particles/memcpy_new.cpp`).  The same temp fixed a whole
  block's rotation after an allocation in FPG Action.  An imported static read in both arms of an if/else whose import pointer the original
  loads once before the test is a reference local initialised before the `if` (`float &mx = sPointSpriteGeometry::fMaxPointSize;`).
  Still open with this lever untried: SH3Controllers' Focusable3DObj, SensorData and RadarView copy ctors.
* **Constructor store order (SH3Controllers):** scalars the original stores first (with a constant such as `mov ecx,1` loaded at the very
  start) are mem-initializers, the zeroes it stores last are body statements: search the list/body split (CSensorData list ctor 0x1000fea0,
  64 splits).  A copy ctor whose memcpy count is read from the source object takes `other.m_n` (`[ebx+0xa0]`) as its count.
* **Float member stores split between `fld/fstp` and integer moves are the arguments of an inlined `(float *v, float x, float y, float z)`
  setter** (Lod::Action, 202 -> 15 bytes); direct assignments are all integer moves.
* **A record pointer based at the record's last element** (`lea edi,[base+last]`, accesses `[edi-0x18]..[edi]`): a pointer to the last
  element with negative indices, `s = rec + 6; s[-6]..s[0]; s += 7` (GenSpeedControl::Action, 80 -> 4 bytes; FITTED).
* **Tooling:** a compiled function directly followed by link's import-thunk run (no int3 padding) is reported as a prefix match (DIFF, 0 byte
  diffs): record the run's start in `tools/data/extra_starts/<image>.json` (CameraBehavior 0x1000b1fa).  `ss_try.compare` masks only values
  below image base + 0x10000, so confirm functions that touch `.data`/`.bss` with sh3match.
## 58. An implicit destructor stores no vptr; chained zero stores run right to left; `test ah,41h / jp` bounds are `<=`  -- SOLVED (cases, plugin psw3 pass, stopped early)

**Cases (cl 13.10 /O2, real TUs, all MATCH; details in sound.md and sh3collisions.md "psw3 pass"):**
* **An empty user-written virtual destructor stores the vptr; the implicit one does not.** Sound `~SSourceData` 0x10001570 is
  a bare `jmp [__imp_??1sAutoList]` (6 bytes). `virtual ~SSourceData() {}` gives `mov [ecx],vftable` first (12 bytes); with no
  declared destructor (the base's is virtual, so the implicit one is too) cl drops the store. A destructor that is only a jump to
  the base destructor therefore means no user-declared destructor. sh3match bound the annotation to `??3` by similarity, so look
  at reloc_errors on a 0-byte DIFF.
* **A chained assignment stores its rightmost target first** (item 18, applied): `a[0] = a[1] = a[2] = 0;` stores [2], [1], [0]
  (SH3Collisions CMoveConstraint ctor 0x10005060 and Reset 0x10005210: the original stores +0xc, +8, +4).
* **NaN reading rule, `<=` form (item 51/54):** `fcom c / test ah,41h / jp skip` runs the body for `x <= c` (and skips NaN);
  `test ah,5 / jp skip` is `x < c`. SH3Collisions TerrainLocate 0x1000aa00 wraps at `pz <= -10800000.0`: a logic fix (exactly
  -10,800,000 wrapped in the original, not in ours).
* **Candidate (one observation, EnvSim InitStarBrightness 0x10006de0, not probed):** a pointer loop over a global array
  (`for (T *s = g; s < g + N; s++)`) became a down-counter (`dec ecx / jne`); the index form `g[i].f` gives the original's
  strength-reduced pointer with `cmp eax, imm-address / jl`. The float literal in `1.0f - (double)x` still compiles to a qword
  constant where the original has `fsubr dword [1.0f]` (open).

## 59. Values written in loop conditions get their own loads; bound locals of a two-sided test; nested positive switch exits; `test ah,5 / jp` reading  -- SOLVED (cases, 2026-11-10 sixth sweep outside PageBarracks)

**Cases (cl 13.10, real TUs, all MATCH unless noted; details in the TU maps' "2026-11-10 sixth sweep" sections):**
* **A "second load" of a pointer chain before a loop is a value written in the loop condition, not a local (helper hB6).**
  cl's rotated-loop guard copy and every loop-invariant expression it hoists load the chain (`g_pGame->m_sim->m_career`)
  again; they are not merged with an earlier load of the same block. PageCareerMain UpdateBase 0x44fce0 (319 -> 0, no
  `SFlotilla* f` local: `CareerC()->m_flotillas[flot].m_nbDate` in the loop condition), UpdateSubType 0x44ed30 (248 -> 0,
  `int year = career->m_yearIdx + 1939;` before the loop), UpdateFlotillas 0x44f700 (1289 -> 0).
* **Both bounds of a two-sided test as locals.** `int s = ..; int e = ..; if (s <= x && x <= e)` inside a loop: cl still
  evaluates e lazily, but its base pointer comes from the preheader's hoisted value as in sh3.exe; the end bound written
  inside the `&&` re-reads the chain each iteration (UpdateFlotillas, UpdateBase; FITTED).
* **`f(a[n++])` and `f(a[n]); n++;` differ:** with a plain local n cl sinks the increment past the call, and the scratch
  registers around the call follow the statement form (UpdateFlotillas `PlaceFlotilla(career->m_flotList[n++], ..)`).
* **A search loop left by `break` + `if (i == n) return false;` is unrolled when call-free; left by `goto` it is not**
  (MisFight EvaluateTarget 0x4c07a0's elevation arcs). The `i == n` form is also wrong for a negative count, where sh3.exe
  has `jle` to the false exit (logic fix there).
* **Read `test ah,5 / jp skip` after `fcomp m` as the false branch of `x < m`** (item 51's reading rule): EvaluateTarget's
  cover clamp is `if (cover < m_fMinCover) cover = m_fMinCover;` (from below; the old source clamped from above), and
  `test ah,5 / jnp false_exit` is `if (x < drop) return false;` (logic fixes, 0x4c0900, 0x4c0c27, 0x4c0e77).
* **Early returns in a big command switch (helper hA6).** SubCmd ExecuteCmd 0x512570 (654 -> 45): with `if (!cmd) return -1;
  UpdateSub(); if (!m_sub) return -1;` cl put a -1 exit right after the tests *and* did not cross-jump the four gun-activation
  case tails into one copy; the nested positive form `if (cmd) { UpdateSub(); if (m_sub) { switch ..; return 0; } } return -1;`
  (item 37) gives both. So item 37 also decides tail merging across switch cases.
* **`c ? A | F : B | F` folds the flag into each constant** (`add edx, 0x2008c`); `(c ? A : B) | F` gives `add` then `or`.
* **A float constant passed as bits** (`float h = 20.0f; f(*(unsigned *)&h)`) is stored and reloaded; sh3.exe's `push
  0x41a00000` is a literal in the source.
* **A shared reciprocal:** cl turns repeated divisions by one local into a multiply by its reciprocal where sh3.exe keeps both
  `fdiv`s (EvaluateTarget's `arc`; open).
* **Item 56 measured where it does not apply:** the redundant `(float)(a * b)` gives identical code in Env GetType 0x50b020
  (an int load one slot off in the x87 chain, 18 bytes) and PageLoading AddSegment 0x4935b0 (the fild of t, 8 bytes), every
  placement tried. It acts only where the cast separates a product cl would otherwise fold or reassociate.

**Not solved:** ExecuteCmd's three late `fstp [p1]` sites (sh3.exe stores a float call result as bits only after the next
push or after later integer loads; every local/reference/union/helper form gives the same 45 bytes).

## 60. A loop over the original's index range keeps its own byte IV; a three-arm if that names the loop index constant-folds it; declaration order of initialised arrays schedules their stores  -- SOLVED (cases, PageBarracks pb13 pass)

**Cases (cl 13.10 /O2 /Ob1, CPageBarracks ctor 0x41fee0, 9030 -> 593 positional, now the original's size 24401):**
* **`for (i = 8; i < 11; i++)` with `a[i]`, not `for (i = 0; i < 3; i++)` with `a[8 + i]`.** The original keeps i at a stack home
  (`fild` of it, `0x27a50001 + i` folded to `0x27a50009 + (i - 8)`), a separate byte-offset IV (`[esp + ecx + 0x44]`) and a count-down
  counter (`mov [esp+x], 3 / dec`); the `8 + i` form indexes with `i*4` and has neither. When the original has a second IV that counts in
  bytes next to a spilled index that starts at 0, try the loop over the absolute index range with `(i - base)` for the 0-based uses.
* **`if (i == 6) {u = (float)i * k; ...} else if (i < 7) {u = (float)i * k; ...} else ...` folds `(float)6 * k` to a constant** in the first
  arm; the original loads i there (`fild` in both arms, one shared `fmul`). Two separate tests, `if (i == 6) w = a; else w = b;
  if (i < 7) u = (float)i * k; else u = (float)(i + 1) * k;`, give the original (cl threads the `i < 7` test after `i == 6` without
  propagating the constant into the expression).
* **Declaration order of initialised local arrays moves the scheduling of their init stores** (not their frame slots: a frame map of the
  arrays found from their init constants shows the same offsets for every declaration order). A `char files[3][50] = {...}` declared
  after the last float array of its block puts the string copies' tail after that array's stores, as in the original (1332 -> 593).
  Search declaration positions when only the interleaving of init stores and `rep movsd` copies differs.

**Not solved:** the frame order of same-size arrays in one packing region (each pair swapped against the original, and a spilled
scalar of an earlier loop placed at the bottom of the region in the original, at the top in ours); declaration order and scalar
declaration order do not move it (item 29).

## 61. Class-instantiation order of templates, a Row `operator delete` as a sweep delay, an out-of-line ctor for a creator's call, per-branch statements  -- SOLVED (cases, netpg2 pass, network pages)

**Cases (cl 13.10 /O2 /Ob1, real TUs; details in SH3/Pages/TU_MAP.md "Network pages, netpg2 pass"):**
* **Member functions of class templates follow the order in which their classes were instantiated (cl-emission-order.md),
  and an early `sizeof` instantiates a class.** PageNetClassament: `typedef char vsz[sizeof(std::vector<CClassEntry>) ...]` before
  the model class moves every `vector<CClassEntry>` member ahead of the `vector<Row>` ones (one of the two inversions went away).
  This was a measurement only; the second lever below fixed both.
* **A destroy chain one end sweep late = `??_GRow` waits for a later-IL member.** sh3.exe's NetClassament has
  `vector<Row>::_Destroy` after `_Insert_n<CClassEntry>` and `_Tidy` after `_Sort`: the destroy path only (`std::_Destroy<Row>`
  -> `??_GRow`) is one sweep later, while `_Median`/`swap` (which use `~Row` directly) are not. A Row-specific
  `static void operator delete(void* p) { ::operator delete(p); }` (inlined into `??_GRow`, no code) gives exactly that.
  `~Row` with a late dependency delays `_Median` too (wrong). ListModel.h; FITTED. NetResults, NetLobby and ComLobby are unchanged.
* **A creator that calls the ctor while the page inlines it.** NetSession's `TObjectCreator::CreateObject` 0x483280 calls
  `CGameSettingsMessage(bool)` 0x482ec0, and SendSettings/ResetAlpha inline the same body. A plain out-of-line `(bool)` ctor,
  plus a `__forceinline` default ctor used by the two page sites, gives all three (FITTED second ctor). Plain `inline` is not
  enough: at /Ob1, ResetAlpha (1 KB) then calls it.
* **Item 45 again, a statement in each branch.** NetSettings StartNetGame 0x40a480 (`session`/`state` esi/edi swap):
  `if (!state->Command(..)) { state->SetDesc(desc); return state->GetError(); } state->SetDesc(desc);` (was one SetDesc before
  the test) gives sh3.exe's duplicated tails and registers. MATCH.
* **Calibration without a form (NetSession SaveScrollOrigin 0x485160):** one dummy reference of `players` *after the last
  allocation* (chat block or link block) gives sh3.exe's allocation (players ebp, EngAlloc through the IAT). The same reference
  earlier gives players a register above the cached 0. No code-neutral form was found (else-arms, casts, copies,
  per-branch duplication).
* **Two implicit bases defer a ctor.** NetSession's page ctor is compiled in place only when both CNetPageObject and
  INetEventSink have user-declared inline ctors (measured; not applied, because NetSettings.h is shared and the TU's order is
  not solved yet).

## 62. Loops of two over adjacent members, template IL in declaration order, a repeated divisor, members through a pointer to the first, bool returns  -- SOLVED (cases, 2026-11-10 seventh sweep outside PageBarracks)

**Cases (cl 13.10, real TUs, all MATCH unless noted; details in the TU maps' "2026-11-10 seventh sweep" sections):**
* **Two identical tests on two adjacent pointer members are a loop of two (item 37 extended to `this` members).** PageAcademy
  Action 0x46deb0 (23 -> 0): `for (int i = 0; i < 2; i++) if ((&m_mission)[i]->m_checked == true) (&m_mission)[i]->m_focusable = 3;`
  (m_mission +0x348, m_video +0x34c). Written out, the constant 1 and the scratch registers were permuted (`1 == m_state`,
  locals, swapped stores, early return: no change). Look for it whenever a "register permutation only" DIFF repeats one
  statement on neighbouring members.
* **Template members get their IL in in-class declaration order.** Every TObjectCreator in sh3.exe and EnvSim.act is emitted
  GetCreator, GetName; ours (GetCreator declared last) GetName, ..., GetCreator. No direct caller exists (only the vftable slots
  reference them), and `Register(GetCreator())` in the ctor does not move it. Declaring GetCreator before GetName (it stays
  vftable slot 5: a new virtual of the derived template) gives the original pair order: IMessageNet.h opt-in
  `MSGNET_CREATOR_GETCREATOR_FIRST` (ENGINE_HEADERS.md); SaveMsgs 11 -> 8 order breaks, MisNet 60 -> 47, MisContacts 12 -> 11.
* **A repeated division by a named float local becomes one reciprocal (helper hA7).** `float arc = slope * 2.0f; .. / arc ..
  / arc` compiles to `1/arc` and two multiplies; sh3.exe's two `fdiv [esp+x]` come from `/ (slope * 2.0f)` written at each use
  (the product is still stored once). MisFight EvaluateTarget 0x4c07a0 1149 -> 808 (item 59's open "shared reciprocal").
* **A copy local of an outer-loop value drops it from the x87 stack (hA7).** IsNearShallows 0x4bcbb0 150 -> 24: no `zRow`
  local, `double z = i + baseZ;` in the inner loop (cl hoists the sum itself and keeps z on the stack for the wrap tests).
* **The last member stores of a swap decide an integer copy (hA7).** AddPlayerSubs 0x4bd4c0 84 -> 7: the double members
  stored before the float heading make the float a 4-byte integer copy through a spill slot, as in sh3.exe.
* **A member block addressed `[reg]`, `[reg+4]`, `[reg+8]` with reg = &first member is read through a pointer to it (hB7).**
  menubase SetAnimation 0x4cc810 (a TU-local `inline AddVec3(float* v, const float* a)` called with `&m_x`) and MoveTo 0x4cb480
  (`float* p = &m_x; m_from[k] = p[k];`): MATCH (FITTED helper/pointer).
* **Item 17 for pointer pairs (hB7):** two separate `= 0` stores to a 2-pointer array made cl cache 0 in ebp for the whole
  function (every null test `cmp r,ebp`); `memset(m_anim, 0, sizeof(m_anim))` gives the MenuItem copy ctor 0x4ccab0 (370 -> 0).
* **A callee that returns `mov eax,1` / `xor eax,eax` and a caller that tests `al` = a `bool` function (hB7).** gameinfo
  IsPeriscopeDepth: `bool`, `return depth > -1.2f;` (an `int` return makes the caller test eax); CheckContactsInRange 0x4efd50
  MATCH with it. `(a && b) || (!a && c && d)` (a redundant `!a`) reproduces a jump-threaded `||` there (FITTED).
* **Zero stores written in each branch cache 0 like the original (item 45, partial):** PageCareer UpdateButtons 0x44dc50
  96 -> 69 (`if (m_row == 0) { if (..) {1,1,1} else {0,0,0} } else {0,0,0}`: `xor edx,edx` and `cmp eax,edx` as in sh3.exe).
* **A vftable slot that points into another TU is an override whose body ICF folded (vftable_check.py).** Twelve page classes (PageGuiReplay's Action and Draw
  among them) get their missing `Refresh`/`Draw`/`Action` overrides with the folded copy's body (declaration on the dtor line, definition
  at the end of the .cpp, no line moves), MenuHorizListBox an empty `Refresh() {}` (0x4c4d80). All 0 mismatched slots.
* **Finding unwritten functions:** Ghidra's function list misses some starts. A scan of 16-aligned addresses after int3 padding
  that no annotation (and no report) claims, outside every annotated function's extent, found PageGame Action 0x44c460
  (1011 bytes, now MATCH, written from the listing) and the empty `ret` 0x4c4d80; everything else was inside functions or in
  the import-thunk/library gaps.
* **Emission order, SoundSM:** an in-class ctor whose only user is deferred, defined out of class `inline` *after* that user,
  moves the class's `??_G` into the end phase (2 -> 1 breaks; FITTED). It also changes the object's import reference order
  (StateMachine imports): check the relink when using it.

**Not solved:** ExecuteCmd's late `fstp` (hA7 found only six such sites in sh3.exe: ExecuteCmd x3, scene CGameSim::Message
0x4da0d1, BezierPatch 0x5072b0 (MATCH), AddPlayerSubs 0x4bd724); MisCmd CheckSpeed (a real `&speed` escape gives 155, not 0:
address-taking alone is not the reason); MapGrid DrawSubGrid 0x49b860 (cntY kept in edi from the entry, y in cntY's slot).

## 63. Identical arms that cl merges after register allocation are a code-neutral IL reference; a per-file `/Ob2` shows in out-of-class template members  -- SOLVED (cases, netpg3 pass, network pages)

**Cases (cl 13.10 /O2, real TUs; details in SH3/Pages/TU_MAP.md "Network pages, netpg3 pass"):**
* **A +1 reference with no code: `if (c) f(x, ..); else f(x, ..);` with a condition on values that are already in registers.**
  NetSession SaveScrollOrigin 0x485160 needed one more `players` reference after the last allocation (netpg2's calibration).
  `if (players == m_118) LinkMenuItemsV(2, true, players, m_118); else LinkMenuItemsV(2, true, players, m_118);` gives sh3.exe's
  allocation byte for byte: players in ebp, EngAlloc through the IAT, no spill slot, MATCH. Register allocation sees both
  calls, and the later tail merge removes the second copy together with the compare.
  * A condition on the variable itself (`if (players)`) fails: cl propagates the known value into the else arm, and a select
    (`cmp/je/push ebx`) is left.
  * A condition on a member (`m_open`) leaves a dead load.
  * Use it only where a +1 dummy reference is the only difference (item 20 calibration first). The form is FITTED.
  * Item 20's LoadGunPicture note ("a duplicated call tail, not merged by cl") was a tail without a dead-able condition.
* **`/Ob2` for one TU, read from template code.** At /Ob1, cl never inlines an out-of-class member of a class template that is
  not declared `inline` (atlcoll.h's CAtlArray ctor/dtor/SetCount/CallConstructors). sh3.exe's PageComMain inlines them into the
  atlrx.h functions, so that TU was /Ob2. The other sh3.exe TUs are /Ob1 (item "Flag data points"). build.json `"tu_options"`
  (sh3match.tu_flags) now carries per-TU flags. Look for this wherever a header's out-of-class template members are inlined in
  one TU only.
* **A /Yu PCH also drops the TU's unused header inlines, and with them their import references.** PageComMain with ATL in a
  private PCH orders better, but the object no longer references `_resetstkoflw`/`wcscpy`, the phantoms the IAT places there.
  Count imports (`__imp_` UNDEF symbols) before and after every PCH experiment.
* **(netpg3, helper hN) The written value as a copy keeps a variable in memory.** NetSettings CNetText::Serialize 0x4093c0: sh3.exe
  keeps `len` only in its stack slot. A variable that a call reads through `&len` *and* that is passed by value is a register
  candidate in every spelling. `n = ..., len = n; if (writing) WriteInt(n); else ReadInt(&len); SerializeBytes(.., len)` makes
  `len` address-taken and defined only, as in sh3.exe (MATCH).
* **(netpg3, helper hN) An unpadded rotated loop = a redundant test at the top of its body that cl threads into the loop test.**
  This answers item 47's "Not this item" for NetSettings Broadcast 0x409a40. An inline helper with `if (!item) return;`, called
  on the loop variable, gives the unpadded loop (MATCH). sh3.exe shows the same in `while (m_head) delete m_head;` (delete's own
  null test). Candidate: MapTools CMapRuler OnClick 0x4aa800.

## 64. A variable whose accesses go to several original frame slots is several variables: `for (int i = ..)` under VC7.1's for-scope rule  -- SOLVED (cases, PageBarracks pb14 pass)

**Symptom.** Frame-slot order (item 29) that no declaration order, block scope or reference calibration moves: arrays of one packing
region in each other's slots, a spilled scalar at the other end of the region, scalars of the 0x10..0x20 slots permuted. The code is
otherwise the original's instruction for instruction.

**Rule (cl 13.10, measured in the real TU).** cl gives a variable one frame home for the whole function, and the frame packer shares a
home only between objects whose ranges do not overlap. A function-wide `int i, j;` used by every loop therefore interferes with every
object of the function, and the packing of the whole frame follows from that. In the original, some loops declare their own counter:
VC7.1 compiles with for-scope off, and `for (int i = ..)` in a scope that already has an `i` is a new variable for the loop (warning
C4288 when the name is used after the loop, where the outer declaration is used). A block-level `int n = ..` or `int cnt = ..`
at the assignment is the same.

**How to see it: map our frame objects to the original's offsets, per access: `re/tools/frame_map.py`.** (The pb14 pass used a
scratch version of it; the pb15 pass made it a tool, test `re/tests/test_frame_map.py`.) It compiles the TU with its build.json
flags plus /FAsc, reads every `_name$N[esp+K]` / `tvN[esp+K]` / `$TN[esp+K]` operand of the function's listing with its source
line, aligns our code with the original (registers, relocated fields, branch targets and esp offsets normalized; difflib), and
prints, for each of our objects, the original offsets of its aligned accesses with their source lines. One object with two or
three original offsets, each for a contiguous line range, is that many variables in the original (CPageBarracks ctor: `i` at
0x18 / 0x14 / 0x10, `j` at 0x10 / 0x14; BuildQualPage: `i`, `n` three homes each, `cnt` two).
```
python re/tools/frame_map.py <TU.cpp> <symbol-substring> <orig-addr> [--by-orig] [--lines A-B] [--var S] [--loose] [--verbose]
0x10   i      -> =0x10 x13 [605-606, 626, 635, 645-646, 808-810]; 0x38 x4 [792-793, 805]  SPLIT
0x98   slot   -> 0x10 x4 [903-904, 926-927]
```
* Offsets are esp-relative after the prologue (the frame bottom: with four saved registers the lowest local is 0x10). The push
  depth of an access is our K minus our post-prologue depth; an element offset folded into K cancels, so array accesses give the
  array's base. Argument symbols (`_k$ = 8`) have a K one dword short in cl's listing; the tool corrects it (probe-measured).
* `=` marks the slot equal to ours; `SPLIT` = two or more original slots with two or more accesses each; `split?` = a stray single
  access (usually an array's init stores, which the scheduler permutes, paired across elements). `--by-orig` prints the reverse
  map; `SHARED` = several of our objects in one original slot (packed by liveness, item 50, or one variable there).
* Only aligned instructions are mapped (`--loose` also pairs equal-length replace blocks). Caveat: a callee-saved push that one
  function shrink-wraps and the other does not shifts the depth by 4 in that region.
* API for scripts: `compile_listing`, `parse_listing`, `map_frame(func, ours, our_relocs, orig, orig_relocs)` (the original
  can be another object's function, as in the test).
* `--pairs` prints every access with our and the original's instruction (offsets in the function); the report's first lines give
  "N of M aligned accesses at the original offset", a frame score for variant searches (item 67).

**Cases (PageBarracks pb14 pass, TU map "Fourteenth pass"):**
* ctor 0x41fee0 **MATCH** (593 -> 0): `for (int j = ..)` for the m_13c0 loop (593 -> 138: every 44-byte array slot and the spilled
  `right` in place), `for (int i = ..)` for the m_138c loop (-> 3) and the m_2714[11 + i] loop (-> 0). Each declaration alone is
  measurable, and declarations on loops whose counter never has a home change nothing (or the code), so a per-loop search finds them.
* BuildQualPage 0x414450: 5730 -> 2749 with two `for (int i` loops, the gun loop's `int n` and two `int cnt` (one found by search).
* Side observation from the ctor: the shared slots of one region are ordered by their summed reference density (references / slot
  size): a 4-byte slot with 5 references (the original's `right` + `v`) sits below a 44-byte slot with 53. That is how a 4-byte
  scalar ends up below or above a row of arrays.

**Use.** Before calibrating references for a frame-order difference, run the per-access frame map. Split homes mean separate
variables: give the loop (or block) its own declaration, one candidate at a time, and keep what moves the frame toward the original.
Declaration placement is FITTED when several forms give the same code.

## 65. Re-read a value in each test and in a hoisted `MenuStr` argument; same-TU escape knowledge; locals overlaying an object's fields; when cl delays an `fstp` after a call  -- SOLVED (cases) / MEASURED (2026-11-10 eighth sweep outside PageBarracks)

**Cases (cl 13.10, real TUs; details in the TU maps' "2026-11-10 eighth sweep" sections):**
* **A value read again in every test and in the argument of a hoisted inline string getter (helper hA8, MATCH).** PagePatrolHist
  ShowPatrol 0x462500 (4204 bytes): sh3.exe reads `m_medals[k]` into a scratch register, forms `+ 0x6c6` *after* the inline strlen
  and spills it before the first of the hoisted `MenuStr` calls (0x462e1a-0x462e3f). The source re-reads `PH_REC(index).m_medals[k]`
  in each test and in `MenuStr(PH_REC(index).m_medals[k] + 0x6c6)`; with an `int m` local cl forms the id early (`lea` before the
  branch) or delays it past the first call (m moved to ebx). A global argument (`MenuStr(g_PlayerRank + 0xa0)`) is the same shape.
  Item 54's MenuStr rule plus item 31/43's "no copy local".
* **cl knows that a TU-defined callee does not keep a local's address (helper hA8, measured).** A local whose address went only to a
  function *defined in the TU* (before or after the caller, `noinline` or not) is not reloaded after later unknown calls; with the
  callee only declared, it is reloaded after every call (probes build/sw8/hA/probe p1-p4). Reading: when sh3.exe reloads a local
  after a call and ours does not, the address-taking callee may have been outside the TU (PageUboat Message case 0xe/2, open).
* **A frame whose scalars sit inside a local object's slots = the object's members were reused (IsNearShallows 0x4bcbb0,
  measured).** sh3.exe reads baseX/baseZ from the copy `c`'s m_dX/m_dZ slots; `c.m_dX = ..; c.m_dZ = ..;` gives its frame exactly,
  but an address-taken object stops cl's loop-invariant hoisting, so the rest of the function has to follow from explicit row
  values (open at 127 bytes). Map every frame object (item 48) before calibrating slot ties (item 29): an overlap means reuse.
* **A wrong-variable read hides from the structural audits (helper hB8, Sensors Detect 0x518700).** sh3_audit and regdiff --nostack
  align a read of the wrong stack local: ours passed `*(float*)&age` to UpdateContact where sh3.exe passes the target speed (logic
  fix). Only mapping each local to its original frame slot (push depth from the listing's `[esp+K]`) shows it; a use that ours
  constant-folds (`range = 0`, `fmul __real@0`) while sh3.exe reads a slot means a missing non-constant definition.
* **A search loop left by `goto` past a `continue` (hB8):** `for (..) if (test) goto ok; continue; ok:` gives sh3.exe's loop exit
  with no re-test of the index; `if (test) break; .. if (k >= n) continue;` adds a post-loop `cmp/jge` (Detect: the original size).
* **`x >= Call()` spills x before the call and compares `fcomp [x]`;** `Call() <= x` computes x after the call (`fcompp`) (hB8).
* **A fully matching page TU out of order: make it a /Yu user (PagePatrolHist, fullcheck OK).** `??_G` after Refresh and every later
  function in the end phase: `#include "StdAfx.h"` on line 1, PagesE_ext.h instead of PagesD_ext.h (its `<math.h>` after the PCH
  compiles the PCH operators first), the three date globals declared on a former blank line, and FillPatrolList's format string
  through `MenuStr(0x5f)` (FITTED: the PCH inline that defers it). Item 53's recipe, applied as is.
* **An `.text` gap that no TU claims may be static library code:** sh3.exe 0x5175e0-0x518100 is msvcrt.lib's static objects and
  atls.lib (`libsyms.locate` + the thunk runs leave 216 bytes, all CRT shapes). A compiler-generated copy ctor (out_of_range,
  Locations 0x50c090) binds once annotated with its own name, because sh3match ranks the byte-identical twin that another TU owns
  last.
* **When cl delays the `fstp` of a call result (late-fstp family, measured, not solved).** In probes cl puts the next independent
  integer load before `fstp [slot]` only when an x87 store to ordinary memory (a global, `p[0]`, a spilled float) is the last x87
  instruction before the call in the same block; an outgoing-argument `fstp [esp]`, an intervening call or a branch give the
  immediate store. The six sh3.exe sites (ExecuteCmd x3, scene Message, BezierPatch, AddPlayerSubs) all reload the slot as an
  integer, but none has such a store before its call, so a further trigger exists.

## 66. A record-array index `idx*0x174` in sh3.exe is a source loop over the array; per-block constant resets; counters that share a slot  -- SOLVED (cases, gameinfo gibig pass)

**Cases (cl 13.10 /O2 /Ob1, gameinfo.cpp; details in game/TU_MAP.md "2026-11-11 gibig pass"):**
* **Dword-scaled index = an unrolled loop.** sh3.exe addresses some fields of a 0x5d0-byte `SCareer` record as
  `[base + idx*0x174*4 + off]` (`imul ecx, ecx, 0x174` once, then `[ebp+ecx*4+0x3cc]`, ...) and others as
  `[base + idx*0x5d0 + off]`. The scaled form comes from `rec[idx].arr[i]` with a loop variable i that cl unrolls
  (the whole address is factored into a dword index); explicit `arr[3] = -1` statements give the byte form.
  ResetCareerRecord 0x4eece0 (1028 -> 0, **MATCH**): m_3cc[0..18] as three loops of 7/10/2 (Z01..S03, the 10 upgrades,
  ALB/TAR: the same split as SaveCareerSection's key tables; one loop of 19 is not unrolled, 7+12 neither), and
  `for (i < 10) { m_420[i] = -1; g_PlayerMedals[i] = -1; }`. The size gap (12 bytes short) was the evidence.
* **Count the stores of a reset before trusting it.** PlayerAwardMedals 0x4e86a0 resets only m_420[0..6] in its first
  loop; m_420[7], [8], [9] are set to -1 at the head of their own blocks (byte form), and the seven renown medals are a
  loop `if (renown >= m_medalRenown[i]) m_420[i] = 4 + i;` (scaled form). Same behaviour as one 10-entry reset, other code.
* **`> 2` and `>= 3` are different code:** cl keeps the literal (`cmp edx,3 / jl` against `mov eax,2 / cmp / jle` with the
  2 shared with a later store); `>= 2` shares `mov eax,2` with the `= 2` store as in sh3.exe.
* **A redundant re-test that sh3.exe keeps (`test cl,cl` on a byte it tested at the loop head) is a flat `if (a && b)
  ..; if (a && c) ..;`**, not `if (a) { if (b) ..; if (a && c) ..; }` (cl threads the inner re-test away).
* Two counters of different blocks in one frame slot (block 7's memory counter and block 8's nIntact) were one variable
  (FITTED reuse; 44 -> 9 bytes). Left: two same-size slots swapped (item 29; a flat 0..63 ordinal sweep).

**Measured, not solved (this pass):** CGameInfo::Init 0x4f0c60's `sec`/`key` buffers map to three and four different
sh3.exe frame slots (item 64: several variables; careers block sec at +68 (100 bytes), patrols block sec at +168 (64
bytes), the s-loop part key at +84 (<= 32 bytes)); per-loop declarations reproduce the split but not cl's packing order.

## 67. Function-scope address-taken scalars keep their own home; block-scope ones are packed by liveness; slot order follows reference density only approximately  -- SOLVED (cases, PageBarracks pb15 pass)

**Rule (cl 13.10 /O2, measured in the real TU with `re/tools/frame_map.py`).** The frame packer shares a slot between objects
with disjoint live ranges, but an address-taken scalar declared at **function scope** is not packed: it gets a home of its own
(BuildQualPage's `slot`, passed as `&slot` to FindCrewSlotForQual, sat alone at 0x98; Message's `float x, y` (`GetAbsPos(&x,
&y)`) alone at 0x2c/0x30). Declared in a **block** (`{ int slot; ... }`, a loop body, an `if` arm), the same variable is packed
with the other 4-byte objects of the frame (the sensor loop's own `slot` went straight to the original's bottom slot 0x10, shared
with the spilled loop counters). A function-scope scalar that is not address-taken is packed by liveness either way, but its range
then runs from its first to its last use in the whole function: BuildQualPage's function-wide `n`, reused by the sensor loop at
line 930, interfered with every temp of lines 860-930 and could not join the original's 0x24 group.
* **Reading the frame map:** an object of ours alone in a slot (`--by-orig` shows no SHARED partner) that the original shares
  with others is a block variable in the original; an object the original keeps alone (BuildQualPage's snorkel `comp` at 0xa0)
  is function scope there. Keep the declarations that make the frame size equal.
* **Applied, BuildQualPage 0x414450 (2749 -> 2237):** `int n = ..` in the SUBS3 else-arm (666) and in the sensor loop (930),
  the snorkel's `slot` in its own block (`int comp; { int slot; FindCrewSlotForQual(&comp, &slot, ..); if (..) {..} }`, the
  braces on existing lines) and the sensor loop's own `slot` (`{ int comp, slot;`). With them every 4-byte slot group
  (0x10, 0x24, 0x38, 0x80) holds the original's objects; a greedy add/remove search over 33 such declarations found this set
  (pb14's `for (int i` at 759/924, its gun-loop `n` and 817/845 `cnt` stay; its 653-style function-level `cnt` declarations do
  not help once the groups are right). FITTED placement.
* **Slot order vs density (the pb14 observation, tested):** in BuildQualPage's frame (ours, listing access counts) the slots
  below the big buffers are in strictly decreasing order of accesses / slot size (11.0, 9.5, 8.5, 6.4, 6.25, 5.9, 3.1, 2.5, 2.0,
  1.25, then ties of 0.5); the original's aligned-access counts show one near-tie inversion (key 6.44 below a 4-byte group at
  6.50). Message's frame (ours) inverts several near-equal pairs (3.5/3.75, 2.25/2.38/2.48). So the order is density-like but the
  weight is cl's IL reference count, not the machine access count; use it to explain an order, not to predict a near tie
  (item 29 stays the rule for equal sizes).
* **Message 0x42f3e0 (measured, not applied):** the frame map shows x/y packed in the original (x with poolB and the drop
  `hit`, y with car/d/r), i.e. block variables of the 0x407 hover arms, and the promotion-drop block (`if (a == 0x67000640)`)
  with its own `idx` (0x1c; the medal block's at 0x10). Block-scope x/y packs them, but into other groups (frame 4 bytes small
  instead of 4 large), and the frame agreement (`frame_map` "N of M aligned accesses at the original offset") does not improve:
  base 41/424, own idx 35, x/y per arm + idx 39, x/y in the 0x407 block 29. Message's frame needs the other split homes first
  (its 48-byte arrays map to several slots).
* **frame_map caveat:** two adjacent loads that the two schedules order differently are paired crosswise by the register-normalized
  alignment (Message's `MenuPage::Message(msg, a, b)` tails "read a's slot for b"); check such a single-line SPLIT with `--pairs`
  against the original's listing before treating it as a source difference.

## 68. Scalars in adjacent ascending frame slots are an array; a subexpression written at each use; a loop whose guard and bottom test load their operands in opposite orders  -- SOLVED (cases, 2026-11-11 ninth sweep outside PageBarracks)

**Cases (cl 13.10 /O2 /Ob1, real TUs, both MATCH; SH3/Pages/TU_MAP.md "2026-11-11 ninth sweep"):**
* **Three of our scalars that the original keeps in three adjacent slots, in declaration order, are one array.** MenuUtils
  DrawDial 0x4473e0: `float r, g, b;` (the tint scaled by `scale`, read in four vertex initializers) were spread over the frame
  by their reference counts (item 29); `frame_map.py --by-orig` showed sh3.exe's r, g, b at 0xc/0x10/0x14 in a row. `float
  rgb[3]` gives them one 12-byte object and moves every other spilled scalar to its original slot (49 -> 11 bytes). Item 56
  is the converse (non-contiguous or reused slots = scalars). Look for runs of 4-byte objects at consecutive original offsets
  whose order is the declaration order.
* **A named local for a subexpression the original wrote at each use.** The same function's `hdu = du * 0.5f;` local
  (stored before the vertex array) made cl compute it ahead of the first vertex; sh3.exe computes `y - m_h` first and only
  then `du * 0.5f` (CSE'd over the four uses, spilled once). `u - du * 0.5f` / `du * 0.5f + u` in the initializers: MATCH.
* **A loop whose rotated guard and bottom test differ in operand order is a guarded do/while.** cl rotates `while (a < b)` /
  `for (..; a >= b; ..)` with the same operand order in the guard and at the bottom (item 51: the left operand is loaded first).
  PageRecognitionManual DrawScale 0x479bc0 has the guard `x + 2 < right` (the sum kept on the x87 stack with `fst`, then
  `fcomp [right]`, `test ah,5 / jp`) and the bottom `px > x + 2` (the decremented px kept with `fst`, `fcomp [tmp]`,
  `test ah,41h / je`); the label loop likewise (`lim <= right` / `p >= lim`). No for/while spelling (operand swaps, a
  `lim` local or not, `x -= 2`) gives both; `if (x + 2.0f < px) do {..} while (px > x + 2.0f);` and `float p = right; if
  (lim <= p) do {..} while ((p -= seg) >= lim);` do (426 -> 0; the label loop's own `p` also takes y's dead argument slot,
  item 64). FITTED: same predicates, NaN included. Integer loops are normalised: the same rewrite of an int search loop
  (CareerUtils CountRatingGrades) gives identical code, so only float tests show it.

**Measured, no effect:** ordinal sweeps (0..63 typedef names at line 1 and inside the function) on the reassociation order of
an unrolled float sum (PageUboatAces FillList 0x465130); `int& j` / `const int&` copies for a spilled loop counter's
reload register (PageShell Action 0x4119a0). **Probe:** a virtual call through a non-primary base (`m_c04->SetText(GetString(
..))`, MenuText at +0x3c) loads the vptr before the argument call and re-reads the member for `this` after it in isolation
(real headers, build/sw9 probe, removed); where ours spills the adjusted pointer instead (PageUboat Message 0x4602e0) it is a
register-pressure decision of the function, not the call's spelling.
* **Helper cases of the same sweep (details in the Menu, menubase and Mission TU maps, "ninth sweep"):** NavMap DrawScale
  0x4a4480 `float u[2]` for u0/u1 (the array rule above, MATCH); PeriscopeView UpdateDisplay 0x4b1000 MATCH: sh3.exe's
  generic strcpy byte loop with the literal's address as an immediate is `const char* dash = "-"; strcpy(x, dash);` (cl folds
  `strcpy(x, "-")` into a word store; a `static const char[]` moves .rdata); menucontrols ListBox/HorizListBox Draw: a call
  with a ternary argument is `if (f) g(a, 4, false); else g(b, 4, false);` where sh3.exe pushes the shared arguments before
  the test; `HasEvent(n)` for a `shr eax,n / test al,1` test (MenuStatBmpArray::Action MATCH); Mission CampaignRadioMessages
  Load: search loops left by `goto` (item 65) are not unrolled by cl (1125 -> 890); MisContacts GetContact: one result
  variable and one return (a `return GetContact(0, 0)` in a case became a loop back to the switch; sh3.exe jumps to the entry).

## 69. A function far short of the original: a reference local where sh3.exe re-indexes the member array at every store; buffers designed from the frame packer's rules  -- SOLVED (case, gameinfo gi2 pass)

**Cases (cl 13.10 /O2 /Ob1, CGameInfo::Init 0x4f0c60; details in game/TU_MAP.md "2026-11-11 gi2 pass"):**
* **`T &rec = m_arr[a][n]; rec.f = Call(..);` is shorter than the original when sh3.exe reloads `m_arr[a]` before each store**
  (`mov ecx,[this+a*4+off]` after every call). The call may change the member pointer, so `m_arr[a][n].f = Call(..)` written at
  each use reloads it; the reference is computed once. Init was 1,808 bytes short from this alone (careers, patrols, EQUIP,
  SPECIAL, SUBMARINE_AMMO loops; 30,584 -> 32,312). Check region sizes block by block with anchor strings first: a whole loop
  short by a few bytes per statement is this item.
* **Other code the original wrote longer:** 14 explicit copies where sh3.exe has unrolled register pairs; `rec.m_e0[i]` (an
  `i*0x100` IV) instead of `i == 0 ? a : b`; a reset `[0] = -1` plus a 10-entry loop that cl unrolls (ours: a merged
  `rep stosd`); `if (c) x = f(); else x = 0;` (an immediate store per arm) instead of `x = c ? f() : 0` (a shared `xor`).
* **Frame packer, measured in probes (cl 13.10 /O2):** an array passed to a call is live over its whole declaring scope
  (function scope: the whole function); objects of disjoint scopes share one base (a slot) if the sizes are within 2x; objects
  are processed in ascending size (ties: more references first); an object joins the compatible slot with the largest size not
  above its own, else the smallest larger one; slots are then laid out by summed reference density. With it, the original's
  slot memberships give the declarations: an object alone in its slot is function scope (Init's guns[7][4], sides, medal
  section), two roles sharing a base can be one variable (Init's flotilla key = late section name), and a slot's upper bound is
  the next slot's base. A near tie in density is moved by one byte of declared size (late key 31 vs 32). Init: frame 0x1588 ->
  0x15d0 (the original's), every buffer at its sh3.exe slot, size exactly the original's.
* **Score variants on exact instructions (registers and esp displacements compared), not on positional bytes:** sh3match's
  positional byte diffs rise when a real fix shortens one block and the error it cancelled is still there (the careers else-arm:
  13,382 only after the next fixes). EXACT 2,694 -> 6,756 of 7,763 instructions over the pass.

## 70. A caller testing `al` is calling a `bool` function; a copy whose source is a parameter stores one vptr; `(float)n` written at each use; one variable reused by every edge loop; a local static with a destructor defers its function  -- SOLVED (cases, 2026-11-11 tenth sweep outside PageBarracks)

**Cases (cl 13.10, real TUs; details in the SH3, Pages, Mission, menubase and Menu TU maps, "tenth sweep"):**
* **A callee that returns 0/1 in eax (`mov eax,1` / `xor eax,eax`) and callers that test `al` = a `bool` function (item 62,
  applied across TUs).** Game IsPageActive 0x402b00 was `BOOL` and CareerUtils IsCampaignOver 0x43deb0 `int`; every sh3.exe
  caller tests `al` (0x40471c, 0x4045f1). Declared `bool` with one return expression (`return a && b && c;`, `return x > c;`)
  both callees still MATCH and the callers' `test eax,eax` becomes `test al,al`. A scan of every annotated int-returning
  function against its callers (`call rel32` followed by an `al` test) found no other case with an effect. Change the
  definition and every declaration together (the decorated name changes).
* **A call with a ternary argument is a call per arm (ninth sweep, applied):** Game HandleEscape 0x404480 MATCH with
  `if (IsPageActive(id)) ShowGamePage(id, false, 0.0f); else ShowGamePage(id, true, 0.0f);` (sh3.exe pushes 0.0f before the test).
* **Adjacent double members copied by a qword-scaled index are a loop of two (item 66 for doubles).** CareerUtils
  UpdateCareerStatus 0x4412d0: sh3.exe's `imul eax, cur, 0xba` / `fstp [edx+eax*8+0x170]` (0x5d0 / 8) is `for (k < 2)
  (&rec.m_170)[k] = (&src.m_1d9e50)[k];` (563 -> 162). A scan for `imul r, K` followed by an `r*4` / `r*8` operand finds
  the candidates.
* **The dead base vptr store of an inlined copy ctor is dropped only when the source cannot alias the local (helper
  hA10).** cl stores only the most-derived vptr, after the source loads, when the source is a parameter or `this` (or their
  members) of the function that owns the local, inlined helpers' parameters included. A source through a loaded pointer
  (`m_pOwner->m_pos`, a global pointer, an accessor) keeps both vptr stores whatever the copy ctor's form. MisFight
  SelectTargetInSights 0x4c2ab0 MATCH (and SelectAttackTarget 497 -> 23) with the body after the player test in a `static
  __forceinline` helper taking the owner as a parameter (FITTED). Side finding: `float a[2]` can make cl 8-align the frame
  (`and esp,-8`) where two scalars do not.
* **An inline's by-value parameter rotates the scratch registers (item 20 rule 4, hA10):** CSpeedTask::Execute 0x4c3c40 MATCH
  by reading the unit directly instead of `CrewUnit(m_pOwner)`.
* **A float local copied once from an int and used many times can be `(float)n` written at each use (helper hB10).** cl CSEs it
  into a compiler temp that takes the int's dead argument slot and is loaded first in commutative sums (`fld [tmp] / fadd
  [p]`). MenuItem::DrawFrame 0x4cba40 MATCH (800 -> 0, 1366 bytes) with that and **one function-level `x, y` pair walking all
  four edges** (the fixed coordinate of each edge and the loop variable are the same variable: the converse of item 64;
  frame_map's score 130 -> 177 of 177 was the guide). MenuListBox::Draw 121 -> 56: redundant parentheses (item 51).
* **A function with a function-local static that has a destructor is deferred to the end phase** (it references its `$E`
  atexit thunk, compiled after the sweeps), for every class/dtor/helper/flag form probed; only /Og- changes it. sh3.exe
  compiles PeriscopeView DrawScale 0x4b1c20 (and SH3Collisions DamageEffects::Explode) in place: open.

**Measured, no lever (tenth sweep):** TVector size/capacity ranks (hA10: `resize` `__declspec(noinline)` gives AddEscorts
1449 -> 819, but sh3.exe inlines resize there; sh3.exe does keep some vector fields in registers, so it is a rank order, not
"always reload"); ArrangeCrewForSide's quota block (an unrolled loop with a constant table gives sh3.exe's first block exactly,
but the completed `for` then makes cl inline and unroll the swap loop, item 12); CMenuInput::Update's out-of-line ClearKeys
(the inline budget: a TU-local wrapper is not inlined, `__forceinline` inlines everything).

## 71. A loop invariant the original computes after the loop guard was written in the loop; a select on a flag local is a test at each store; a "split" array whose stores are permuted is not split  -- SOLVED (cases, PageBarracks pb16 pass)

**Cases (cl 13.10 /O2 /Ob1, PageBarracks.cpp; details in SH3/Pages/TU_MAP_41fe00-43d800.md "Sixteenth pass"):**
* **Guard first, then the invariant = the invariant is a hoisted expression of the loop body.** ShowCrewPage 0x41ed70: sh3.exe
  tests `cmp nA, 1; jl` before `fild nA; fst [x]; fmul 0.05; fstp [y]`; our `float fn = (float)nA; float lim = fn * 0.05f;`
  before the `for` put the computation ahead of the guard. Writing `(float)nA * 0.05f` / `(float)nA * 0.25f + 1.0f` in the
  tests gives the original's preheader (cl hoists the always-executed test's product, CSEs the `(float)nA` of the conditional
  one). The fifteenth pass's "lim has two homes" were the two lists' hoisted temporaries. (780 bytes, was 784.)
* **`bool m = <cond>; x = m ? -1 : 9;` vs the condition at each store.** Message 0x42f3e0's balance switch: sh3.exe re-reads
  `g_CampaignMode` at every select (`test; je; cmp eax,3; mov [x],9; jne; mov [x],ebx`). The flag local made the function 280
  bytes short; `cats[k] = g_CampaignMode == 0 || g_CampaignMode == 3 ? -1 : 9;` at each store gives the original's size
  (24340 of 24352; normalized diff 1197 -> 834). A function far short whose missing code is repeated loads of one global is
  this item (or item 69's reference local).
* **Item 43 again: the -1 init loop and the CountUsed loop are one loop** in all seven Message balance blocks (the counter's
  `xor esi,esi` scheduled before the -1 stores, -1 cached in ebx for the later stores; case 0 instruction for instruction).
* **A frame gap inside a buffer is a second buffer.** BuildCrewPage 0x413890: the RWR block's buffer at +0x344, inside our
  `file[356]`: `char file[100]` and a separate 256-byte buffer for that block (62 -> 58).
* **frame_map caveat for arrays initialised by unrolled constant stores:** stores of the same constant to two arrays are paired
  crosswise (Message's cats/targets showed "SPLIT" into three slots each). Take the memberships from the call arguments
  (`lea reg,[esp+K]` pushes) instead: there the arrays were in the original's slots already.
* **Item 67 applied:** Message's function-scope `float x, y` (address-taken, own homes) declared in each hover arm before its
  GetAbsPos call: x packs with poolB/hit and y with d/car/r as in sh3.exe (frame agreement 41 -> 133 of ~480 with the
  promotion drop's own `idx`). Score such searches on identical instructions (registers and esp kept, item 69), not on
  positional bytes, once the function's size changes.

## 72. A void `?:` statement orders duplicated tails differently from `if`; `lea r,[a+b]` operand order is a c2 tie keyed by the live expressions before the site  -- SOLVED (case) / MEASURED (gameinfo gi3 pass)

**Cases (cl 13.10 /O2 /Ob1, gameinfo.cpp; details in game/TU_MAP.md "2026-11-11 gi3 pass"):**
* **Which tail copy each exit reaches (CheckDepthReports 0x4fb150, MATCH).** A function ending in `if (a && a != b) Call(..);
  b = a;` gets three copies of the tail `b = a` + epilogue. With the `if`, cl sends the `a == b` exit to the first copy and
  the `!a` exit to the second; sh3.exe has the reverse. `a && a != b ? Call(..) : (void)0;` as a statement (or the same tests
  as `do { if (!a) break; if (a == b) break; Call(..); } while (0);`, or as gotos) gives sh3.exe's order byte for byte; nested
  ifs, `!a || a == b` with an empty arm, swapped compares and per-path stores do not. FITTED form (perhaps a macro in the
  original); same predicate. Try it when two exits of one condition reach swapped copies of a duplicated tail (item 35's
  tail choice is the related case for merged tails).
* **Commutative operand order: `lea ecx,[ebx+edx]` against `[edx+ebx]`, `lea ebp,[eax+edx+0x2898]` against `[edx+eax+..]`
  (PlayerAwardMedals, SetDatesForCareer, SaveCareerSection's `lea r,[edi+iv]` vs `add iv,edi`).** No spelling moves it:
  `i[p]`/`*(p + i)`/`*(i + p)`, sum orders, literal types, `!= 0`, index signedness/width, 2-D arrays, nested structs, loop
  forms and declaration order all compile identically, and it is neither an ordinal tie (item 11: 0..63 typedef names before
  the includes, before the function and in its body are flat) nor a TMP-length effect (30..100). What moves it is the number
  of **live** expressions earlier in the function: `g[k] = var + k;` statements at the top flip a site every 4 statements,
  with a phase per site and per variable (`career + k` at n = 2, 6, 10; `last + k` at n = 3, 7, 11), while plain references
  (`g[k] = var;`), memory copies and dead locals (`int d = var + k;` unused) never do. So two textually identical blocks of
  one function can get different orders (sh3.exe's PAM: block 8's first unrolled copy and block 9's remainder loop flipped,
  the other copies not), and the original's IL before the site differs from ours in a way that leaves the code identical.
  No code-neutral lever was found (identical `if (c) S; else S;` arms leave a compare there; item 63). Read a lone `lea`
  operand swap in an otherwise identical function as this tie, not as a spelling to search for; it can be left for last.
* **Probe method:** a probe TU with the real TU's globals block (its lines up to the first function) plus one function,
  compiled with the project flags, reproduces that function's bytes when the function uses no other TU-local inline; check
  this first (here PlayerAwardMedals, SaveCareerSection, ReadCareerFile, CheckDepthReports, SetDatesForCareer,
  UpdateRenownInPatrol, ResetPatrolState, EvolvePlayerRank all did). frame_map.py runs on such a probe when its directory has
  a build.json with the project flags and absolute includes.
* **Calibration (ReadCareerFile 0x4eb490):** when one of our variables is two in sh3.exe and the split copy still packs with
  the wrong partner, remove one reference of each candidate (calibration only) and watch frame_map's agreement: one reference
  fewer on the flotilla loop's own counter (first or last use alike, so a count, not a range) lets its IV temp take the later
  counter's slot as in sh3.exe (779 -> 793 of 814). The natural form with one reference fewer is still open.

## 73. Function-scope buffers beside block objects, a dead middle element, a negated local for `fchs`, `cmp r,r` as a self-compare, a block-local member pointer, loops counted 0..N  -- SOLVED (cases, 2026-11-11 eleventh sweep outside PageBarracks)

**Cases (cl 13.10, real TUs; details in the Menu, menubase, Mission, game and Pages TU maps, "eleventh sweep"):**
* **A buffer in its own slot next to a block object is function scope (helper hB11, MATCH).** NavMap DrawShape 0x4a61a0 (1331
  bytes) and DrawSymbol 0x4a3eb0 (186 -> 6): sh3.exe keeps the else-branch `buf` and the CThickLine in separate, adjacent slots, so
  `buf` is not packed with the block object: `char buf[128]` at function scope, the size given by the gap to the next slot (item
  69's rule: an array passed to a call is live over its whole declaring scope).
* **Two scalars with a dead dword between them are a 3-element array with an unused middle** (item 68 extended): DrawShape's
  dx/dz at 0x30/0x38 are `float d[3]` (d[1] unused); 710 -> 3 bytes and the original frame size.
* **`fchs` then `fadd` in sh3.exe is a negated local.** NavMap AddBitmap 0x4a5a10 (497 -> 24, now the original size): `float du =
  -((x - m_scrLeft) / (r - x)); crop[2][2] = du + u0;`. Inline, cl folds the negation into `fsubr`.
* **`cmp eax,eax / jne` is a source compare of a member with a copy of itself.** MenuListBox::SetType 0x4d3920 MATCH: `int t =
  m_type; if (t != type || (t == 1 && itemLen > m_itemLen && m_type == t))`. The clause is true on its path, so behaviour is
  unchanged. `m_type == m_type` is folded away.
* **Item 57's inline `operator new[]` covers EngAlloc + strcpy pairs.** SetItem 0x4d2400 and InsertItem 0x4d2620 MATCH with
  `new(__FILE__, __LINE__) char[strlen(text) + 1]`, which gives sh3.exe's strcpy registers.
* **A member pointer that sh3.exe keeps in a callee-saved register across a call is a block local (helper hA11, MATCH).** MisFight
  AAGunFire 0x4c3880 (795 bytes): m_n0c is read once into `SGunTargetContact* tc`, declared before `v = CrewUnit(..)` in the order
  of the original's loads (declared after it: 8 bytes left). A float that sh3.exe stores with `fstp [esp]` straight into an argument
  slot is written in the call, not as a named local. Also check FastSqrt-style bit tricks: sh3.exe shifts with `shr`, i.e. the
  bits are `unsigned` (a genuine fix; the same value for the non-negative inputs).
* **A function hundreds of bytes short can have no missing logic.** MisFight ComputeDeckGunAim 0x4c1990 (227 bytes short): REA's
  listing shows the same logic as the source; cl tail-merges the duplicated target arms, which sh3.exe keeps whole. A FITTED
  `static __forceinline` helper per arm brings each copy to the original's instructions (456 -> 195 bytes), but no spelling found
  stops the merge. Verify the logic with the binary before searching for "missing" code.
* **Loops whose counters are 0x40 down-counters beside memory IVs were written 0..N-1 (caller, Sea).** CSeaWaves::Update 0x504b30:
  `for (z = -32; z < 32; z++)` compares against 32. `for (int iz = 0; iz < 64; iz++) { z = iz - 32;` (and the same for x) gives
  sh3.exe's `mov [esp+k],0x40` counters, the strength-reduced row pointers and the original size (787 -> 547 bytes, relocation
  errors 84 -> 35).
* **Calibration with a volatile sink (measurement only, never kept; helper hB11):** a sink placed before or after a variable's last
  use tells "needs +N IL references" apart from "needs a later last reference" (item 29's tie rule). For MenuListBox::Draw
  0x4d2ae0, itemH needs +2 references (+1 if its last reference comes before the arrow DrawBitmaps), and itemW needs +1 with a last
  reference after the DrawText. The source form is still open.
* **Measured, no lever this sweep:** the `(float)n`-at-each-use lever (item 70) has no further candidates. Sensors Detect's `age`
  gives identical code, HorizListBox Action is worse (357 vs 4), MenuAnimScroll is 3 bytes over the original size, and SeaWaves,
  ReadRaw and GetHeight are identical. Ghidra's bogus start 0x441439 cuts frame_map's view of UpdateCareerStatus; a wrapper that
  drops it from `sh3match.known_function_starts` before calling `frame_map.main` works without editing either tool (Pages TU map).

## 74. A pointer local for an address the original writes in the call; two out values in one array are two scalars; a reassigned local is an expression in its test; a slot tie of equal buffers goes to the denser one  -- SOLVED (cases, PageBarracks pb17 pass)

**Cases (cl 13.10 /O2 /Ob1, PageBarracks.cpp; details in SH3/Pages/TU_MAP_41fe00-43d800.md "Seventeenth pass"; "exact" = identical
instructions with registers and esp offsets kept, "frame" = frame_map agreement):**
* **A `T* p = &expr;` local passed to a forceinline helper costs a register the original spends elsewhere.** UpdateCrew 0x435b30's
  zone blocks: `bool* f = &PB_AT(bool, 0x32b4 + g_566898[type]); BkZoneMsg(f, ..)` let cl fold the flag test into `mov al,[ecx+esi+
  0x32b4]` and keep one of the helper's by-value date/time copies in ebx; `BkZoneMsg(&PB_AT(bool, 0x32b4 + g_566898[type]), ..)`
  gives sh3.exe's `lea edi,[..]; cmp byte ptr [edi],0`, buf in ebx, type kept in ebp and **both copies in memory** ([esp+0x38] /
  [esp+0x3c] reloads). 5097 -> 5127 of 5129 bytes, exact 1249 -> 1371 of 1391, frame 132/138 -> 147/147. Item 43's "locals the
  original did not have", for a pointer: when sh3.exe spills a value ours keeps in a register, look for a local of ours that
  occupies a register in that block.
* **An 8-byte array whose elements sit in two different 4-byte slot groups is two scalars.** Message 0x42f3e0: `int fe[2]` (FindEmpty's
  two out values) mapped to sh3.exe's 0x90 group (pool0, used, sp, cat) while poolA's group is at 0x94, so an 8-byte object cannot
  be there. As an array it chained item 69's packing (4 -> 8 -> 12 bytes within 2x: pool0's group grew into a 12-byte slot with the
  count arrays, one slot fewer below 0x30 was the visible symptom). `int fe0, fe1;`: frame 0x1dc -> 0x1e0 (the original), every
  slot from 0x90 up in place, exact 4347 -> 4422 of 6084, frame 133/478 -> 215/490.
* **A local reassigned with the same expression is the expression written in the test.** ShowCrewPage 0x41ed70's officer loop:
  `m = full ? n - 1 : n; if ((float)m * 0.1f + 1.0f > fk)` -> `if ((float)(full ? n - 1 : n) * 0.1f + 1.0f > fk)` (the first `int
  m` kept): n and m join sh3.exe's slot groups (n with j/fj, m with fa); 780 -> 758 bytes, exact 1034 -> 1061, frame 244 -> 270/277.
  Writing both uses inline is worse (exact 1058).
* **Two equal-size buffers with equal reference counts in each other's slots: one byte less of declared size on the one the original
  puts on top.** BuildQualPage 0x414450's file/file2 (100 bytes, 2 references each; declaration order has no effect): `char file2[99]`
  (frame unchanged, the slot is padded to 100) puts both at sh3.exe's offsets without disturbing the 4-byte ties (`char file[2][100]`
  rotates n/tv/comp at 0x98..0xa0); 2237 -> 2229, exact 2211 -> 2215, frame 769 -> 773. FITTED size (item 69's near-tie rule).

**Measured, no lever:** a packer model (flow liveness of the frame objects from the /FAsc listing, objects in order of listing
references, ties by first access, each joins the most recently created compatible slot) reproduces BuildQualPage's 4-byte groups (59
of 62 pairs, and a variant's regrouping) but not ShowCrewPage (16/40, even with loop-depth weights) or Message (88/174), so it
explains a grouping but does not predict one. Declaration order of block scalars changes nothing in Message (eight swaps: identical
code), nor does the order, `const` or the switch's cast for msg/poolA's ebx/edi (the 0 constant then follows msg's register: 334
of 1239 differing instruction pairs are this one swap).

## 75. The /Ob1 inline cut of a repeated helper: read the call list first; a bool wrapper and callee locals move it in quanta  -- MEASURED (case, gameinfo gi4 pass)

**Cases (cl 13.10 /O2 /Ob1, gameinfo.cpp CGameInfo::Serialize 0x4fb440; details in game/TU_MAP.md "2026-11-11 gi4 pass"):**
* **Read the original's call list before tuning helper bodies.** A capstone pass over the function (calls to the
  out-of-line ReadInt 0x409430 / WriteInt 0x429230 / WriteString / ReadBytes) gives the inline pattern site by site:
  sh3.exe `RRR S B RRRRR (WR)x20`, ours `RRR S B R x12 (WR)x13`. Only the WriteInt cut was wrong; the wrappers, the byte
  helpers and ReadString are inlined at every site in both.
* **A wrapper's return type is IL the budget sees.** `__forceinline bool SerializeByte(void *v) { if (writing) return
  WriteByte(..); return ReadByte(v); }` (the NetStream.h form) instead of a void wrapper moves the WriteInt cut 4 sites
  earlier and aligns the earlier code (exact instructions 2082 -> 2657 of 3614); plain `inline bool` is refused at two
  sites (calls to SerializeByte appear). A bool SerializeInt moves both cuts.
* **Callee locals are the quantum.** One extra named local in WriteInt (any of `unsigned int n = pos + 4;`, a `buffer` copy,
  `k = 4`, a bool result local) moves the WriteInt cut by 2 sites and leaves the ReadInt cut; two locals move the ReadInt
  cut too. Rewrites that leave the callee's locals alone (`pos = pos + 4`, `&&` chains, extra locals in ReadString after
  the ReadInt cut) change nothing. The out-of-line copies stay byte-identical either way, so the binary cannot pin the
  locals: such a fit is unverifiable and was not kept.
* **Sites, not bytes.** Fewer IL call sites before the cut (one loop of 11 instead of 8 statements and a loop of 3) move the
  cut much later even though cl unrolls the loop afterwards: the inliner runs per IL site before unrolling. Count sites in
  the original's source shape (loops sh3.exe keeps rolled, explicit statements it shows as separate blocks) before fitting.

**Use.** Compare the call pattern site by site; try the evidence-based wrapper forms of the shared helper class (another
TU's MATCH) first; treat callee-local padding as calibration only.

## 76. A cached call result that sh3.exe reloads after its test; a size match that cancelled an error; a header inline calling a later TU function defers its users; in-class virtuals in declaration order  -- SOLVED (cases, PageBarracks pb18 pass)

**Cases (cl 13.10 /O2 /Ob1, PageBarracks.cpp; details in SH3/Pages/TU_MAP_41fe00-43d800.md "Eighteenth pass"):**
* **`if (F()) { T* u = F(); use(u, u); }` where sh3.exe reloads after the test: write `F()` at each use.** Action 0x43a2d0's
  SwapWatch test: sh3.exe tests CareerUnitB() and then reloads the chain from m_sim for the two uses; with a `char* u` local
  cl reused the tested value. With `CareerUnitB()` written at both uses cl still CSEs the two uses into one reload, but not with
  the test: the block is instruction for instruction (item 74 is the same lever for an address passed to a helper).
* **A function at the original size is not evidence that its blocks are right.** After the fix above Action grew from 7488 (the
  original's size) to 7504: scanning the offset delta (ours minus original) of each difflib block showed delta 0 up to the
  officer BarracksShowSel copies, so the twelfth pass's size match was the 16-byte-short SwapWatch block cancelling 16 extra bytes
  in those copies. Score on exact instructions and read the delta per block before trusting a size (item 69).
* **A header inline (or `__forceinline`) that calls a function defined later in the TU is deferred to the end phase, and so is
  every function that inlines it.** Serialize 0x42b060 inlined NetStream.h's `SerializeInt`, which calls WriteInt 0x429230
  (defined in this TU, after the header): Serialize was in the end phase, sh3.exe compiles it in place. A TU-local copy of the
  inline defined after WriteInt (FITTED) keeps it in place with identical code. A shared header's inline must not change; give
  the TU its own copy.
* **In-class vftable-only virtuals come in declaration order** (cl-emission-order.md). When they all override base virtuals the
  slots are fixed by the bases, so the declarations can be ordered to match the original (CPageNetObject: OnReceive first).
* **An inline constructor defined out of class compiles its class's vftable at its definition**, and the class's vftable-only
  in-class virtuals follow it there: CPageNetObject's ctor defined after BuildNamePool gives sh3.exe's 0x412890-0x412dc0 order. The
  implicit base destructor is then generated after its new first user, which can defer an in-class derived destructor that
  waits for it (~CPageBarracks).
* **Emission-order probes on a scratch copy:** compile a copy of the TU outside the tree with the TU's build.json flags and `/I`
  of the TU's directory (a header copy beside the copy overrides the tree's); compare the object's function order with the
  original addresses and every function's code with a base object (relocations masked). For PageBarracks six function moves put
  every source function in address order without changing any code; the order only blocks fullcheck.

**Measured, no lever:** UpdateCrew's first BkLog site (`mov ecx,eax; push ecx`, a join-block register tie: 33 spellings give
identical code); FillSecondOfficer's slot value (a pointer to a non-escaping array is seen through); Message's msg/poolA
ebx/edi (pool initializer order, copies, signedness: identical; the swap does not depend on Message's compile order).
## 77. Tail merging compares frame slots and IL; a callee defined in the TU is known to c2; Ghidra's bogus starts cut frame_map  -- SOLVED (cases) / MEASURED (2026-11-11 twelfth sweep outside PageBarracks)

**Cases (cl 13.10, real TUs; details in the Mission, Menu and game TU maps, "twelfth sweep"):**
* **Two arms that cl tail-merges but sh3.exe keeps whole differ in the original, often only in a frame slot (helper hA12).**
  MisFight ComputeDeckGunAim 0x4c1990 (195 -> 38 bytes, now the original's 907): sh3.exe spills case 2's `e` to 0x10 and the
  default arm's to 0x14, so those RandomFloat tails cannot merge; without a named `e` in the default arm ours stops merging them.
  Case 1 / case 3 stay apart with a second FITTED helper whose IL differs (a redundant `(float)`). Compare the arms' frame offsets
  in sh3.exe before searching spellings (item 35/45).
* **A completed `for` around three constant stores (UpdateAirStrikes 0x4bf4d0, hA12) changes which TVector push_back site cl
  inlines (item 12).** sh3.exe's mix of inlined and called `resize` in AddEscorts/PickTargetGroup is item 12's budget pattern,
  already reproduced site for site; their diffs are register ranks, not TVector.h (left unchanged).
* **c2 keeps knowledge of a callee defined anywhere in the TU (helper hB12, NavMap DrawAttackView 0x4a7190).** noinline, a definition
  after the caller, `static` or an address-taken callee all keep it; only a callee not defined in the TU makes cl store the argument
  before the call, keep two calls in source order and spill the value across them, as sh3.exe does for WrapAngle/AngleDiff
  (declared-only stand-ins, measurement: +16 exact instructions). Item 65's escape rule, for scheduling. Open: why the original did
  not see those definitions.
* **Pointer helpers that re-read a stored element (hB12):** sh3.exe re-reads each `pts[i][k]` right after storing it; inline
  `Scale3`/`Add3` helpers on pointers give that and the original frame (0x3e8, frame_map 35 -> 186 of 245).
* **Ghidra's bogus function starts also cut UpdateAirStrikes (0x4bfe4b, 0x4bfeef: the real extent is 0x4bf4d0-0x4c008c) and
  RadioReports AddContact**; sh3match compares over our length, frame_map/regdiff need item 73's wrapper.

**Measured, no lever:** Game LoadMenus 0x4047b0 (this in ebx and &m_menuIni in edi across the group loop): fontIndex types,
delete-compare forms (`&m_menuIni`, reversed, reset), group-head orders (ini first, member call, cast): all code-identical.
SaveMsgs creators-first: explicit specialisations of GetCreator/GetName and out-of-class non-inline template members keep the
template-end IL; eleven cl flags (/Zi, /Gm, /GX, /Za, /GR, /Ox, /O1, ...) do not move template IL in a probe. PageMissionOrder
DrawOrders (2), PageEffects OnEvent (17): declaration/lookup forms identical.

## 78. Adjustor thunks come after the last in-place function; a record pointer the original computes before its tests decides the callee-saved registers  -- MEASURED (cases, PageBarracks pb19 pass)

**Cases (cl 13.10 /O2 /Ob1, PageBarracks.cpp; details in SH3/Pages/TU_MAP_41fe00-43d800.md "Nineteenth pass"):**
* **Where `??_EX@@W..` adjustor thunks go (non-PCH TU, non-exported class).** Synthetic probes (D : M, N with an in-class
  virtual dtor; ctor first, last, deferred; a `delete`, a `new`, a local D, an out-of-line override of the second base in the
  middle; a /Yu PCH holding the classes) all emit the thunks after the last function compiled in place, before the deferred
  functions (`... q4 ??_ED ctor D loc` when the ctor and `loc` are deferred). When `??_G` is compiled later the thunk
  follows it. No form put them earlier. So an original with the thunks in the middle of a TU (sh3.exe PageBarracks: right
  after Draw 0x41e670, with 0x41e700-0x43c010 after them) means that every function after them was compiled in the end
  phase, or the object ended there. In PageBarracks no header inline explains such a split: 78 of the functions after Draw
  call no TU inline at all (an /Ob0 call list), so it is left open.
* **Moving whole functions for emission order** (no `__LINE__` reaches the TU): the probe that compiles a copy with blank
  lines added at three places must give an identical object first (non-debug sections, relocations by name). Then move each
  function together with its leading comment and annotation and check that the (address, kind, annotation line, defined name)
  multiset is unchanged and that every unnamed annotation is still on the line directly above its definition. PageBarracks'
  six moves left every function's code and data identical and put every source function in address order.
* **A record pointer computed before the tests in the original, after them in ours** (Action's officer BarracksShowSel
  copies): sh3.exe computes `c = &g_Crew[idx]` (`imul edi,0xe4; add edi,g_Crew`) and the pool pointer right after the
  ResetCrewView call, before `m_744 != -1`. cl forward-substitutes our single-use `c` and `p` into the one branch that uses
  each. Every form that makes cl compute c before the test (both uses joined in a `?:`, or a second test after a call) also
  moves the whole function's callee-saved assignment to the original's (-1 in ebx, c in edi; exact instructions 1802 -> 1831
  and 1838 of 1933) but adds 24-52 bytes; `if (m_744 == -1) {..} else ..` gives the original size and the last copy's tail
  merge (exact 1808) with the first copy's block order reversed. None kept: the original's source for the eager pointer is
  not found.

**Measured, no lever:** UpdateSlider's `idx = k + m_1330[0]` (sh3.exe `add ebx,eax` into k's register, ours `add eax,ebx`):
operand order, `idx = k; idx += ..`, unsigned, a pointer local, no idx: identical or worse.
## 79. A TU-static stored last lets cl sink an epilogue pop; a struct-copy source and a later reference argument share one address CSE; a `break` in an arm keeps that copy of a shared tail; a named `n - 1` local becomes `dec`  -- SOLVED (cases, 2026-11-11 thirteenth sweep outside PageBarracks)

**Cases (cl 13.10 /O2 /Ob1, SH3 Pages TUs, all MATCH; details in SH3/Pages/TU_MAP.md "2026-11-11 thirteenth sweep"):**
* **Item 51 for an epilogue.** PageSingleMission ResetAlpha 0x454c60 (6 -> 0): the function ends `m_desc[0] = 0; s_bFirst = false;
  s_bLoaded = false;` and sh3.exe pops edi after the member store; with `static bool` cl knew the bool stores cannot alias `this` and
  scheduled `pop edi` above the member store. External linkage (FITTED, no other reference) gives the original.
* **A copy local of a global pointer shares the member address with an earlier struct copy.** PageRecognitionManual Draw 0x47a6e0
  (162 -> 0): `*(Quat*)saved = *(Quat*)focus->m_tint; ColorToQuat(.., *(Quat*)focus->m_tint, true);` CSEs `&focus->m_tint`; sh3.exe
  forms the lea again for the push. Reading the argument through the global (`g_MenuFocus_p3->m_tint`, the restore's spelling) keeps
  the load CSE'd with `focus` but makes the address a new expression.
* **Which copy of a duplicated tail cl keeps follows the arm's exit (item 35/45).** PageSaveInGame Message 0x470310 (276 -> 0): case 3's
  first if-arm ends `m_12c->m_state = 0;` and falls to the case's `break`; sh3.exe keeps that copy and the other arms jump into it.
  `m_12c->m_state = 0; break;` inside the arm gives exactly that.
* **`int last = m_108 - 1;` compiles to `dec eax` on the loaded member; sh3.exe's `lea ecx,[eax-1]` is `m_108 - 1` written at each use**
  (item 68; PageAcademy Message 0x46e650, after the logic fix below).
* **Check the push immediates of imported calls:** the same Message passed SW_SHOWMAXIMIZED (3) to ShellExecuteA where sh3.exe pushes 0xa
  (SW_SHOWDEFAULT, 0x46eab0): a logic fix hidden in a 487-byte register DIFF.
* **`if (id - X == 0)` for a single-case switch** (WORKER_RULES idiom) where sh3.exe has `lea r,[id-X] / test r,r`: PageAudioSettings
  Message 463 -> 416.
* **Calibration, no form (PageCaptainLog ResetAlpha 0x475ff0):** one more zero store in the tail block makes cl cache 0 in edi as sh3.exe
  (257 -> 109 bytes, exact up to +0x175); item 63's `if (c) S; else S;` on a store does not merge (the arms get different registers).

## 80. A short constant loop sh3.exe keeps rolled: the function contains an inlined callee whose test of a constant narrow argument was folded  -- SOLVED (rule, probes re/experiments/unroll)

**Rule (cl 13.10 /O2, /Ob1 and /Ob2 alike; probes u1..u11):** cl's loop unroller (c2's "LUR"; `/d2NoLUR` switches it off
per TU) is skipped for the **whole function** when that function contains an inlined callee whose branch on an argument
became constant and was folded. The position does not matter (before or after the loop, inside a dead `if`, after a
`return`, in a nested inline): all constant-count loops of the function then stay rolled, as with `/d2NoLUR` (byte-identical).
* **Triggers (u3/u5/u6/u9/u10/u11):** a constant passed to a `bool`, `char`, `unsigned char`, `short` or `float` parameter that
  the callee tests (`if (b)`, `if (!b)`, `b && x`, if/else); a defaulted `bool log = false` parameter; a `const bool` local
  passed in; the address of a local or parameter passed to a callee that tests the pointer (`if (p) *p = v;`), also `if (this)`
  in a member of a local object; an inline returning `true` tested by the caller (`if (RetTrue())`).
* **Not triggers:** an `int`/enum parameter (`if (k)`, `k == 3`, `switch (k)`: the constant is substituted while inlining),
  pointer literal 0, a non-constant bool, `bool t = true; F(t)`, `?:` in the callee, a callee that is called rather than
  inlined, and every source-level constant branch (`if (0)`, `if (1)`, `bool b = true; if (b)`, dead code after `return`,
  `goto` over code, `__assume`): these never suppress unrolling.
* **The unroller itself (t_trip/t_body/t_size probes):** loops containing a call are never unrolled; a call-free body is fully
  unrolled up to 10 iterations, larger counts are unrolled by a divisor (44 -> x4, 12, 15, 20, 24, 33, 40, 48), primes above 10
  (11, 13, 17, 19) stay rolled; a body above a size limit stays rolled (a 3-iteration loop: 4 statements unrolled, 6 rolled);
  dead or redundant code in the body is removed before the decision (u7). Function size, block count and the number of other
  loops do not matter (up to 4000 blocks measured).
* **Diagnosis:** compile the one-function probe (item 72) with `/d2NoLUR`. If that gives sh3.exe's loops and nothing else
  moves, the original function contained such a folded inline. The fold leaves no code, so the binary cannot show which one.
  Look for an inline helper of the TU family with a `bool` parameter (gameinfo's `CrewReport(.., bool stopCompr)` is one) or an
  out-pointer test, and give the FITTED helper that parameter. `/d2NoLUR` is diagnosis only, never a build flag: other
  functions of the same TU need the unroller.

**Measured on one-function probes:**
* **gameinfo CheckDamageStatus 0x4f91d0:** the FITTED `WatchReport` with an extra `bool stopCompr` parameter (`if (stopCompr)
  GetTimeComprManager()->SetTimeCompr(1, 1.0f);`, CrewReport's own tail), called with `false` at both sites, keeps the 44-entry
  count loop rolled with sh3.exe's exact loop (`lea ecx,[ebp+0x1da38c]` pointer IV, `mov bl,[eax+ebp+0x1da452]`, count in
  edx): 1567 -> 1519 bytes (sh3.exe 1506), mnemonic-sequence agreement 342 -> 350 of 467. The rest is register allocation and
  the known 4-byte frame difference.
* **gameinfo Serialize 0x4fb440:** sh3.exe has 20 loops, ours 19; the only unrolled one is `for (i = 8; i < 11; i++)` over
  g_gaugeRecord. Any folded pin (here `static __forceinline void FoldPin(bool b) { if (b) g_lastHull = 0.0f; }` + `FoldPin(false);`)
  gives sh3.exe's rolled loop (`mov ecx,g_gaugeRecord+0x22 .. cmp ecx,g_gaugeRecord+0x2e / jl`), 3749 -> 3666 instructions
  (sh3.exe 3614). The inline cut (16 vs 20 WriteInt calls) is unchanged by the pin. The g_gaugeRecord2 loop already compares a
  pointer IV against 0x5fd912 (TU map note outdated).

**Apply to:** gameinfo CheckDamageStatus 0x4f91d0 and Serialize 0x4fb440 (game/TU_MAP.md gi4); PageTorpedo Action 0x40de40
(room-config lookup rolled while 0x40c4b0 unrolls x6: check the UpdateGroupSlot-family inlines for a narrow constant
argument; TU_MAP_409430-41fe00.md); ArrangeCrewForSide 0x4448b0 (sh3.exe keeps the 12-iteration swap loop rolled while
inlining MapRankIndexI. A folded pin rolls every loop of the function, so the nine `.last` statements must then be written out
and item 12's completed `for` supplied separately); PageBarracks' PbSel (BuildCrewPage, Message, Action's helper) is this rule,
already applied. This replaces the "unroll suppression" notes in ltcg.md (2026-11-02) and Pages TU maps with the type
condition: an `int` constant argument never suppresses.

## 81. /Ob1 and /Ob2 inlining per site: a size limit scaled by the site's estimated frequency, then a whole-function budget in source order  -- SOLVED (rule, probes re/experiments/inline)

**Rule (cl 13.10 /O2, explicit `inline` and /Ob2 auto-inline candidates alike):**
1. **Per-site size limit by block frequency (inlfreq.py):** a callee is inlined at a site only if its size is under a limit
   that falls with the site's estimated execution frequency. In units of one `s->b[j] = v + j;` store: straight-line 13, under
   one condition 12 (an `else` arm and code after `if (..) return;` too), two `&&` terms or two nested ifs 10, three terms 7,
   four 5; `a || b` 13; loop body 18, nested loop 19, `if` in a loop 17. Float compares count like int tests (`f == 1.0f && !a
   && !b` = 7). Every condition term counts, **including a redundant one** (`!m_lButton && !m_rButton && !m_lButton`): c2 removes
   it afterwards, so it lowers the site's frequency without code.
2. **Callees with a loop** follow item 12 first: before a completed `for (init; cond; incr)` of the caller they are not
   inlined at all (ck.cpp / ck2.cpp).
3. **Whole-function budget (inlcost.py, inlcaller.py, t_inl probes):** sites are then expanded in source order while the
   caller's total size stays within a fixed budget. The total counts **the whole caller, code after the sites included**, and
   dead code too (`if (0) ext(k);` costs about 1/10 of a WriteInt). A WriteInt-sized helper fits about 238 times into an
   otherwise empty caller with 300 sites (212 with 600 sites). Every further site of that callee is called. Smaller callees
   keep fitting afterwards, so each callee gets its own cut point, and the two cut points are a fixed number of sites apart.
   Callee locals count, **dead ones too** (`int unused = 0;` in the callee: 238 -> 231 sites, i.e. about 3% of its cost per
   local; a second local -> 225); an extra statement costs more. A large callee (WriteInt with `s->buf[s->pos + k]` re-indexing
   or a single-return form) is never inlined.
4. `/d2inlS<n>` / `/d2inlT<n>` (c2's knobs, diagnosis only) raise the limits: `/d2inlS78` inlines a 78-unit callee at every
   site, `/d2inlT120` lifts the budget; lower values change nothing.

**Case, CMenuInput::Update 0x4cac30 (menumanagers.cpp, /O2 = /Ob2; mivar.py on a probe copy of the TU):** sh3.exe calls ClearKeys
and StartLeftClick in the LCLICK block and ClearKeys in the RCLICK block, and inlines the other four ClearKeys. Those two sites
have one condition term more in the original's estimate. One redundant term per click condition, `if (keys[1] == 1.0f &&
!m_lButton && !m_rButton && !m_lButton)` and `if (keys[2] == 1.0f && !m_rButton && !m_lButton && !m_rButton)` (or the first term
twice), gives sh3.exe's call list `LoadCursors, UpdateMouse, ClearKeys, StartLeftClick, ClearKeys`. The redundant compare is
not emitted, and the LCLICK calls have no `mov ecx,esi`, as in sh3.exe. 817 -> 706 bytes (sh3.exe 643; the rest is the earlier
registers/loop). FITTED (same predicate). Dead ClearKeys locals, int index, duplicate stores: no effect at /Ob2.

**Serialize 0x4fb440 (item 75 explained):** the WriteInt/ReadInt cuts are rule 3. The two cuts move together with the caller's
total size, and their gap moves with the callees' sizes (locals). To move both cuts *later* the caller must get smaller (fewer IL
sites, e.g. loops the original kept rolled, item 80). To move them earlier, add size anywhere in the function, also after the
sites (dead code counts). To change the gap, change one callee's size (a local in WriteInt: +2 sites). Measure on the
one-function probe, counting `call WriteInt/ReadInt`.

**Apply to:** Serialize (gameinfo), CMenuInput::Update (menubase), and any function where sh3.exe calls a small helper at some
sites and inlines it at others: count the condition terms over each site first (rule 1), then the source-order budget.

## 82. The `lea r,[a+b]` operand-order tie moves with zero-trip loops: `for (int z = 0; z < 0; z++) ;` is a code-free lever  -- SOLVED (case) / MEASURED (probes re/experiments/leatie)

**Finding (item 72 continued, one-function probes):** the tie follows a counter of IL objects created before c2's final
optimisation, not the emitted code. Dead expressions, `x = x + 0`, `x += k; x -= k;`, `(void)(x + k)`, self-compares, int-folded
inline calls and dead locals are removed early and never move it. A **zero-trip loop**, which c2 deletes later, does move it
with no code and no size change. Empty (`for (int z = 0; z < 0; z++) ;`) or with a body, it moves it with a period of 2 to 4
copies and a phase per site; the body changes the phase (`g[z] = career + 7` vs `g[z] = 0`).
* **SetDatesForCareer 0x4ff730: MATCH on the probe.** One `for (int z = 0; z < 0; z++) ;` after the opening brace gives 0
  differing bytes (2784 of 2784; the 1-byte `lea` at 0x50003a). FITTED, code-free. It is also item 12's inline pin: check the
  TVector push_back sites of the function (none differ here).
* **PlayerAwardMedals 0x4e86a0: 2 -> 1 byte, not matched.** Pins at the top flip all three sites (0x4e8a3e, 0x4e8b4b, 0x4e8d3c)
  together. Pins before block 8 or block 9 do not separate them, nor do pin bodies over career/last/m_curPatrol, two pin
  types, or grids 0..6 x 0..6 x 0..6. Best: 2 or 3 pins at the top, which leave only the block 8 remainder site (0x4e8b4b). Not kept.
* **SaveCareerSection 0x4e4940:** pins move other registers but not the `add iv,edi` / `lea` choice (as item 72).
* **What decides it:** not identified inside c2. The candidates the probes exclude are named in item 72 (spellings, ordinals,
  TMP length). The working lever is the count of objects that survive until loop optimisation.

**Apply to:** SetDatesForCareer (apply and verify in the TU); UpdateRenownInPatrol's second bonus block and any lone `lea`
operand swap or x87 `fxch` swap of item 72's family: try 1..4 zero-trip pins at the function top on the one-function probe
(leatie/sdcpin.py is the template) before leaving it.

## 83. Identical x87 tails: a redundant `(float)` or parentheses around the float result keeps the arms apart; integer tails merge only with equal registers; EvolvePlayerRank's threading  -- SOLVED (rule) / MEASURED (probes re/experiments/tailmerge)

**Rule (tm1..tm4):** two switch arms ending in the same float expression are tail-merged back to the first differing
instruction (the callback push, as in ComputeDeckGunAim). Wrapping the arm's float result in parentheses or a redundant cast,
`v = (t->f3c - t->spread * r * 10.0f);` or `v = (float)(..);`, also `float r = (float)(RandomFloat(..) + 0.7f);`, keeps both
copies whole. The emitted code of each copy is identical to the merged one. Parentheses inside the expression (`(r)`, `(x) - ..`)
and casts on call arguments do not. `+ 0.0f` and int casts are folded. Integer arms are compared after register allocation
(item 63): two copies whose registers differ (ecx/eax) are never merged, and no IL spelling (parentheses, casts, a temp,
`__noop`, `__assume(1)`, `*&`, a pointer local, zero-trip loops, self-assignment) changes that. So an integer merge is a
register question (item 77's frame slots, item 63's references).
* ComputeDeckGunAim 0x4c1990 already uses this (item 77's `(float)` helper copy): the rule is general, not a helper trick.
* **EvolvePlayerRank 0x4e3290 (measured, open):** the current form keeps both `inCareer` tests but hoists `patrol = 0`
  (252 of 254 bytes). Every form with `patrol = 0` in an else arm makes cl thread the `?:` select into the second test (246):
  if/else, goto, a forceinline select or then-helper, `ZeroPatrol(int&)`, a folded bool pin, a zero-trip loop in the else arm
  (250, still threaded), a copied bool, `(int)` casts, extra parentheses, declaring patrol first, `inCareer && career >= 0`. No
  form keeps sh3.exe's out-of-line `xor esi,esi / jmp` with a plain `je`.

**Apply to:** float arms that sh3.exe keeps whole (MisFight ComputeDeckGunAim's case 1/3, PageTorpedo-type cross-jump cases of
item 35 when the tails are x87). EvolvePlayerRank stays open (do not repeat the forms above).

## 84. Read the original's stack depths for wrong-variable reads; separate arms of an if/else-if chain place a shared block after the first test; a named row index keeps one IV over unrolled tests; NaN-exact compares and item 81 applied  -- SOLVED (cases, 2026-11-11 thirteenth sweep outside PageBarracks, game/Mission/Menu/menubase)

**Cases (cl 13.10, real TUs; details in the Mission, Menu, menubase and game TU maps, "thirteenth sweep"):**
* **Map each `[esp+K]` of the original to an argument or local by push depth before trusting a register DIFF (helper hA13).**
  MisContacts CSubTargeting::Init 0x4b4200 had two wrong-variable reads that structural audits align silently: the view loop walks
  `player->subObjects` (0x4b4269 reads `[esp+0x1c]` at depth 0x18 = player; ours walked `scene`), and the entry loop tests
  `e->m_pObject != sub` (0x4b4340 reads the spilled FindSubObjectByID result; ours compared with player). Logic fixes (item 65's
  wrong-variable family).
* **A dead `test reg,reg` just before an epilogue or destructor call is a source test with an empty effect (hA13).** Logging
  CLogbook::Load 0x4b7a80 MATCH: `if (!n) return;` after the loop (FITTED; sh3.exe 0x4b7c84) keeps n in edi with a stack home;
  `int n = 0;` after the `CIniFile ini(file, false)` ctor gives sh3.exe's `push 0` / `xor edi,edi` order, and an inline helper that
  returns the constant `0` for a null list (instead of the known-null pointer) gives that path its own push sequence.
* **`if (!a || !b) return X;` that cl moves to the function end returns in place as two `if (..) return X;` (hA13,
  FindContactInSector 0x4c9c60 379 -> 169); a result sh3.exe keeps in a dead argument slot can be the parameter reused.**
* **A shared block right after the first test, with later tests jumping back to it, is `if (c1) A; else if (c2) A; ...`
  (helper hB13, MapGrid GetName 0x49f980 MATCH):** cl merges the second copy into the first (item 63's code-neutral duplicate);
  a `goto` or one `||` condition puts the block after the last test.
* **One strength-reduced offset serving a run of unrolled table tests is a loop with a named row-index local (hB13, MapGrid
  AppendSub_49cd30 MATCH, AppendSub_49ca80 451 -> 160):** sh3.exe's `shl edx,7 / fcomp [edx+tbl+0x10] / add edx,0x10` comes from
  `int r = square - 0x4b; for (i = 1; i < N; i++) if (y > tbl[r][i].top && !found) {..}`. The index written inline recomputes the
  address per test; a row or element pointer drops the table symbol out of the displacements.
* **A parameter sh3.exe keeps in a callee-saved register from the entry while another variable is homed in its argument slot is
  a local copy of the parameter (hB13, DrawSubGrid 0x49b860 `int cy = cntY;`, 211 -> 133).** Extends items 47/64.
* **A literal that a .data initializer of the same TU also points at is copied by a dword load** (`strcpy(d, "CF ")` ->
  `mov edx,[literal]`), measured on a probe (hB13): such a load in sh3.exe means the TU defines a pointer table naming it
  (MapGrid's g_gridNames, not defined in the tree yet).
* **NaN-exact compares (item 51's reading rule) found as logic fixes in game\font.cpp CFontBase::Render 0x50e530:** the line
  stop `fcomp / test ah,1 / jne` is `if (!(cy - .. >= y - h)) break;` and the glyph clip `fcomp st(1) / test ah,41h / jp` is
  `!(.. + cx <= x + w)`; both also take the NaN path in sh3.exe.
* **Item 81 applied:** menumanagers CMenuInput::Update 0x4cac30 with one redundant term per click condition (FITTED) gives
  sh3.exe's call list: 643 -> 315 positional bytes, 817 -> 706 bytes, MATCH set unchanged, test_menuinput passes.
* **Item 82 measured, no effect:** 1..4 zero-trip pins at the top of Gauss 0x504800 (pop/fxch), CTerrainMaps ctor 0x506b60,
  SetupShaders 0x5022c0, Env GetType 0x50b020 and UpdateNormals 0x508920 change nothing (SeaFoam Update 0x505240: 7 -> 12/24 with
  1-3 pins, 7 with 4). **Pin name caveat:** VC7.1's for-scope rule makes `for (int z = ..)` redeclare a parameter `z` for the
  rest of the function; use a name no parameter or local has.
* **Tooling:** under Git Bash, `grep -c $'\r$'` reports CRLF lines unreliably; count `\r\n` with Python. An env var written
  `E:\SH3\..` in a bash command is not a Windows path: sh3match created a relative directory from it; pass forward slashes.

## 85. Items 80-83 in the real gameinfo TU: a bool parameter for the unroller, a zero-trip pin for a MATCH and for a cancelled size, an `||` chain where a `?:` predicate built a value  -- SOLVED (cases, gameinfo gi5 pass)

**Cases (cl 13.10 /O2 /Ob1, gameinfo.cpp; details in game/TU_MAP.md "2026-11-11 gi5 pass"):**
* **Item 80 transfers from the one-function probe to the TU unchanged.** CheckDamageStatus 0x4f91d0: the inlined WatchReport
  with CrewReport's `bool stopCompr` tail, passed `false` at both sites, keeps the 44-entry loop rolled exactly as in sh3.exe
  (1567 -> 1515 bytes, the probe's 1519 +- the TU context; byte diffs 1056 -> 953). An inlined helper leaves no pushes, so the
  binary cannot confirm such a parameter; what it can show is the absence of the `true` arm's call (no SetTimeCompr here) and
  the helper family (the `new` line 4639 shared with CrewReport). Serialize 0x4fb440: a FITTED `FoldPin(false)` rolls the
  g_gaugeRecord[8..10] loop (20 loops as sh3.exe; 10197 -> 9964) and leaves the /Ob1 cuts where they were.
* **Item 81 in Serialize: no single callee-size device fits the cut pattern.** With the pin, one dead local in either WriteInt
  or ReadInt moves the WriteInt cut 2 sites earlier, one in each also moves the ReadInt cut one site, a bool SerializeInt moves
  ReadInt by 2 and WriteInt by 5; `if (0) {..}` caller code is removed before the budget. Target (ReadInt cut kept, WriteInt
  4 sites earlier) not reached; calibration only.
* **Item 82: one zero-trip pin at the top makes SetDatesForCareer 0x4ff730 MATCH in the TU** (1, 3 pins: 0 bytes; 2, 4: not).
  Writing it on the opening-brace line keeps every line number. In Init 0x4f0c60 one top pin moved a 16-byte-short block to
  the original's length (0x4f4e12..0x4f4f2e) and the function grew by 16: the exact original size had been an error
  cancellation. **Read per-call offset deltas (ours minus original at each call, calls in order) before trusting a size
  match**; they locate both halves of a cancellation.
* **`a ? b : (c || d)` as an `if` condition builds the value (`sete al / test eax,eax`) and lets cl thread the other arm out of
  line; sh3.exe's `test / jne / cmp / je / jmp / cmp / je / cmp / jne` is the `||` chain `(e == 0 && i == 2) || e == 2 || e ==
  4`** (same predicate when c/d imply !a). Init's EQUIP Name test: 16 bytes fewer, the original size with the pin above, byte
  diffs 13382 -> 4012.
* **Measured, no lever:** zero-trip pins (top, before the second bonus block, with float bodies) and item 83's float forms in
  UpdateRenownInPatrol's second bonus block (fxch/fadd st(1)); top pins in EvolvePlayerRank, ResetPatrolState, LoadCrewHeads,
  ReadCareerFile, SaveCareerSection; PlayerAwardMedals as on the probe (1 byte with 3 or 7 pins, not kept).

**Use.** Apply probe-verified pins on the brace line or a blank line so no line moves; recheck the whole TU (a pin is per
function, but it changes nothing else in gameinfo); prefer a parameter of an existing inline family over a free-standing pin.

## 86. A literal pointed to by a .data table is not folded in code (strcpy dword loads, byte reads); folded static objects go after the plain .data; a `??_G` pair heading the end phase in mid-range means a second object  -- SOLVED (cases) / MEASURED (2026-11-11 fourteenth sweep, Mission/Menu/Pages)

**Cases (cl 13.10, real TUs; details in the Mission and Menu TU maps, "fourteenth sweep"):**
* **A string literal whose address a TU's `.data` initializer stores is treated as writable in every later function of the
  TU** (probe build/sw14 lit.py, Menu flags): `strcpy(d, "CF ")` becomes `mov ecx,[literal] / mov [d],ecx` instead of an
  immediate store, and `char* p = ""; m[0] = p[0];` loads byte 0 instead of storing the constant (`const char*` and `const
  char* const` tables taint the same way; a table defined *after* the function, or one without that literal, does not).
  MapGrid: defining `g_gridNames[154]` (0x53cd40, sh3.exe bytes) on its extern line made AppendSub_49ca80 0x49ca80 MATCH
  (the "CF "/"CG " loads, 0x49cc36) and reproduced sh3.exe's .rdata order of the 97 literals (newest first inside the
  initializer, before BmpLineTo's strings). It also tainted Draw 0x4a0e60's `""` (sh3.exe stores 0 and loads only `""[1]`):
  `m_prefix[0] = 0;` written for `prefix[0]` (FITTED, same value) keeps Draw MATCH. Why the original's Draw was not
  tainted is open.
* **Defining a table means defining the TU's whole `.data` run:** sh3match places one object `.data` section at one base, so a
  lone table plus the existing folded `g_MapGrid` put g_MapGrid 0x40 bytes low (reloc errors in 45 functions). MapGrid now
  defines 0x53cd28-0x53d017 in order (scales, pen pointers, the table, `g_pMapGrid = &g_MapGrid`, seven unreferenced doubles
  0x53cfb0 with a FITTED name, g_MapGrid).
* **An object whose inline constructor cl folded into `.data` (item 44) goes after all plain initialised `.data` of the TU, in
  definition order with the other folded objects** (probe d1/d2: a POD `double a[] = {..}` defined after it still lands before
  it; a `struct D { double v; D(float x) : v(x) {} }` array lands after it). So sh3.exe's g_gridRowTop (0x53d018, after
  g_MapGrid; its doubles are not float-exact) was a folded dynamic initializer of unknown form: left extern.
* **An uninitialised buffer behind a TU's dynamically initialised object is a function-local static (item 9 applied):**
  MenuUtils' g_PositionText 0x547268 (128 bytes, only FormatPosition uses it) as `static char ..[0x80]` in FormatPosition and
  `char g_MenuHotKeys[3];` defined: the .bss is 0x5471b8 keys, 0x5471c0 g_MarkerMaterial, 0x547268 the static; a global
  `char g_PositionText[0x80];` goes into the first .bss group before the material. MenuUtils 33/33, fullcheck OK.
* **Logging (emission order):** sh3.exe 0x4b7940-0x4b7eef is GetClassID, GetListTail, LogStrDup, the CLogText ctor, IsKindOf,
  Clear, Load, Save, AddEntry, GetEntry, then ??_GCLogEntry, ??_GCLogText, ~CLogText. That is reproduced byte-identically by:
  GetListTail defined first (moved into the line padding above LogStrDup; every `__LINE__` value unchanged), IsKindOf and
  `~CLogText` (`__declspec(noinline)`, emitted on demand after `??_GCLogText`) in-class, the ctor and Clear before Load
  (Load waited for the ctor), and KERNEL_DEFER_OPERATORS + EngOperators.h after Logging.h (FITTED; both `??_G` wait for `??3`
  and head the end phase). A `??_G` that heads the end phase means every later function of the object is deferred
  (cl-emission-order.md); the unit helpers at 0x4b7ef0-0x4b851f (SetTdcSpreadAngle..GetUnitPosition, in place in any
  plausible source) therefore belong to a **second object**. The one remaining break (0x4b7e60) needs that member split
  (link level, not done); GetObjectHeading/GetGridName were moved to their address positions inside the helper part.

**Measured, no lever:** UpsampleHeights 0x507670: the 4-iteration ctrl copy stays rolled because of the unroller's size limit,
not item 80 (`/d2NoLUR` changes the function, a one-statement copy loop unrolls, two statements x4 do not); a `float* p = r0 +
c` per column gives the unrolled 16 copies (1055 bytes, sh3.exe 1035) but 986 positional diffs and loses LoadTile's MATCH (an
ordinal effect); a nested c/r loop 867; row pointers as x-loop IVs stay rolled. CMineItem::Place: `double y` 70 -> 68 bytes,
the unreferenced 8-byte slot at frame -0x14 not reproduced (not kept). Answer's CSceneSector ctor (helper hB14): the per-site
size limit of item 81 (`/d2inlS24` inlines it, `/d2inlT` does not); a probe inlines it in a switch of up to 3 cases only, so the
original ctor was cheaper or `__forceinline` (scene.h, shared: not changed).

## 87. Callee-saved register choice: priority = references weighted by block density (2^depth x R/L), first fit esi, edi, ebx, ebp  -- SOLVED (model, probes re/experiments/regalloc)

Replaces item 20's "priority = static reference count" (item 20's rank order, ties and IL-variable notes stay valid).
Measured on synthetic one-function probes (`rc.py` compiles a probe with the sh3.exe flags /O2 /Ob1 /MD and reads which
register each `S_x(x)` sink pushes; `p1.py`..`p23.py`; threshold tables from `p5`-`p8`, `p13`-`p15`).

**Model (cl 13.10):**
1. **Candidates**: IL values that need a register: locals, `this`, parameters used as register operands (one only pushed or
   compared from its slot is none), CSE temps, constants used at least twice as register operands (0, 1, -1; `push imm` and a
   single `g = 5` create none) and IAT addresses called at least twice.
2. **Priority = sum over the candidate's references of w(B)**, B the basic block of the reference; each def and each use counts
   (a local's initialisation is one; a parameter has no def, so it needs one use more than a local to tie: p17).
   **w(B) = F(B) * R(B) / L(B)**:
   * F = 2^loop depth: 2, 4, 8 for loop bodies (slopes 2.0 / 4.0 measured with every live value referenced in the body; `for`,
     `while`, `do`, trip count irrelevant). Top-level if/else arms and code after `if (..) return;` 1.0; a switch case 0.8; an if
     inside a loop about 0.75 of the loop's F.
   * R(B) = number of **distinct** candidates referenced in B (a second reference of one value adds nothing); L(B) = number of
     candidates live in B.
   * So b's uses in an if-arm that four other live values only cross count 0.20-0.25 each (p8: 24 arm uses = 5 straight-line);
     one of the four also referenced in the arm: 0.42; all four: 1.0 (p13/p14); ten values live across the arm: 0.08 (p14). A store
     of 0, a temp defined and used there, a pointer-parameter deref, a second call through a cached import raise R; a global load,
     `g = 5`, `Z(5)`, a bare call, a parameter pushed from its slot do not (p15). Calls do not end a block; every condition does; a
     nested `if` is a separate block.
3. **Assignment**: decreasing priority; each candidate takes the first of **esi, edi, ebx, ebp** not held by an already assigned
   candidate whose range overlaps (non-overlapping values share: p2). None free: memory (frame / argument slot), reloaded into
   eax/ecx/edx at each use.
4. **Ties: first appearance** (a local's definition, a parameter's first use). Live-range length, declaration order, symbol
   ordinals do not enter (p1, p3).
5. **Imports and constants**: an IAT address with k straight-line calls counts about k - 1 (caches against rivals of up to k - 2,
   p9); a constant stored 4 bytes wide k times about k/2 - 1 (p10); their references are weighted by w(B) like any other.
6. Not covered: values live across no call (block-local allocator; UpdateSlider, UpdateOfficer, UpdateCrew's BkLog push).

**Predictions verified (p18):** with three fillers holding esi/edi/ebx, x (def + 3 uses in a sparse arm, 4 references) loses ebp to
y (def + 1 straight-line use, 2 references), as the model says (1.6 < 2) and counts do not; one more candidate referenced in the arm
(`S_a(a)`, or a temp `q`) gives x the register (1 + 3 * 2/5 = 2.2); 5 or 6 arm uses also win. 5 of 6 predictions exact; x already wins
with 4 arm uses (predicted 1.8 < 2), so the arm weight is nearer 1/4 than 1/5 there.

**What it explains from item 20's counterexamples:** "+1 flips, no code-neutral +1", "more references can lose" (a reference in a
sparse block adds little but raises R there, which boosts every other value referenced in that block: removing five of msg's sparse
`return MenuPage::Message(msg, a, b)` uses moved msg from ebx to esi, `spec_pbmsg4.py`), ListModelCtl's "a constant store anywhere
in the loop" (R(loop) + 1 lifts all loop references), FileRead's merged tail (one reference more in a dense block).

**Measured negative:** references inside a zero-trip loop or `if (0)` do not count (p23; they are deleted before allocation, so item
82's pins are only tie movers). Identical arms that start with an argument-less call are hoisted before allocation (cl hoists the
common leading call, AddEscorts' `Random32()` arms), so item 63's duplicated-tail lever adds no reference there. An x87 memory
operand (`fimul [slot]`) is no reference of the value. A `volatile` read behaves as a candidate reference.

**How to use it.** (a) Find each register's value in sh3.exe and ours (`realprobe.py`, SHOW side by side). (b) Calibrate: a dummy
`extern int g_rpD; g_rpD = x;` in a chosen block (or a removed reference); the number of dummies needed and the blocks where one works
locate the gap (a dummy in a dense block moves more than one in a sparse block). (c) Look for a code-neutral form that adds weight
there: a reference moved into a denser block, another candidate referenced in the block (only neutral when cl merges it away later:
item 63 arms, merged tails), a live range shortened or lengthened across a sparse block (L), first appearance for ties.

**Tools (re/experiments/regalloc):** `rc.py`, `p1..p23.py` (the measurements); `realprobe.py TU.cpp SYM VA SIZE SPEC.py` copies a
real TU to E:\SH3\build\regalloc_probe\tu, applies SPEC.py's `VARIANTS = [(name, [(old, new), ...])]`, compiles with the TU's
build.json flags (no PCH users) and prints size, exact (identical instructions, registers and esp offsets kept), n (register-masked
differing), prologue and register counts; env HEAD=a:b, GREP=regex, SHOW=name. Caveat: its normalisation masks relocated fields only
when they print with 5-8 hex digits, so our relocated `push 0` / `[0]` count as differences in exact and n (a constant floor;
variants stay comparable). `hg_*`/`hm_*` are the case runs of item 88.

## 88. Item 87 on the open register cases: what moves each one, and the code-neutral levers tried  -- MEASURED (cases, regalloc pass)

Calibrated in the real TUs with `realprobe.py` (spec files `spec_*`, `hg_spec_*`, `hm_*` in re/experiments/regalloc). Only AttachSlotModel
got a code-neutral improvement; for the others the needed weight change is located, the source form is open.
* **PageBarracks Message 0x42f3e0 (msg/poolA ebx/edi, 334 pairs).** The entry is a priority order: sh3.exe pool0 > msg > poolA > poolB,
  ours pool0 > poolA > poolB > msg (`this` ebp in both). **Two** dummy msg references in the entry block (`g_rpD0 = msg; g_rpD1 = msg;`
  before the switch) give sh3.exe's entry exactly (`mov ebx,[poolA]`, pool0 esi, poolB eax, `mov edi,[esp+0x1e4]`) and the cached 0 in
  edi: exact 4132 -> 4328 of 6084 (`spec_pbmsg2.py`); one is not enough (`spec_pbmsg1.py`); +1 poolA moves poolA above pool0. Not
  neutral: extra `case X: return MenuPage::Message(msg, a, b);` labels (cl does not merge them: size changes, 8 of them flip it), a
  `default:` copy (+2.6 KB), `switch (int m = msg)`, `int m = msg;`, zero-trip pins with msg in the body (do not count). Lever wanted:
  msg about 1-1.5 dense references heavier, or poolA and poolB both lighter.
* **UpdateSlider 0x417210 (`add ebx,eax`):** block-local allocation (idx dies at once); 1-4 zero-trip pins at the top or before the idx
  statement: no change (`spec_slider1.py`). Outside the model.
* **UpdateOfficer 0x41d7c0** (3 instructions; b/v+1 in ebx/edx swapped, nothing crosses a call): +1 b moves b, not v+1; ~20 spellings
  identical. Outside the model (hm).
* **UpdateCrew first BkLog site:** scratch-register tie, outside the model (pb18's 33 variants stand).
* **Game AttachSlotModel 0x406530: neutral lever, MEASURED.** One extra `index` reference flips the entry to sh3.exe's (this esi, mode
  ebx, 1 not cached): it works in the entry block, the IsInRange-true block, the dummy-test block and around RequestSlot, not in the
  IsInRange-call or Assign blocks (block weights). Code-neutral: the mode==1 block's Assign written as
  `{ if (index < 0) slots[index].dummy.Assign(NULL, NULL, NULL, 0); else slots[index].dummy.Assign(NULL, NULL, NULL, 0); }` (cl merges the
  arms after allocation and drops the test; `index < mode` the same): exact 135 -> 189 of 333, n 100 -> 78 (size 1116 -> 1143; sh3.exe
  1162 code bytes). Left: index loaded in the IsInRange block, `special = 1` stored from ebx (mode, known 1) instead of an immediate,
  one `push 0` slip. Further calibrations: removing any one `mode` reference after RequestSlot flips the def to ebx (exact 214-216); +1
  `special` after SetupSlot gives sh3.exe's tail (special ebp, `cmp [esp+0x2c],1`); removing RequestSlot's `slots` argument gives
  `mov edx,slots / lea ebp,[ecx+edx]` exactly. The size gap is sh3.exe reloading the spilled `this` at every m_sim access, not code.
* **Game LoadMenus 0x4047b0: against the model.** sh3.exe keeps this in ebx and &m_menuIni in edi across the group loop; ours sprintf edi,
  ini/menuIni merged in esi, this spilled although ebx is free at loop level. +1..+8 dummy references of this or menuIni (group head,
  latch, exit), fewer sprintf calls, every menuIni spelling (cl substitutes this+0x670): no change. Open: looks like a continuity rule
  for a split value (this held edi before the loop) rather than a priority.
* **PageLoadCareer Message 0x46a400** (SetPrivateProfileInt cached in ebx at sites 2-4 of the delete-patrol arm in sh3.exe): +1 `cur`
  reference after its definition gives the 3-site caching but swaps this/sprintf ebx/ebp for the whole function (exact 823 -> 379); a
  5th call caches only the last sites. A near-tie at function level; no neutral form (identical arms on `cur < 0` are not merged here).
* **PageLoadCareer FillList 0x4693e0 (correction):** sh3.exe caches sprintf for the first two loop-body calls only (`mov ebx,[0x51d70c]`
  at 0x46949a), then ebx holds sReal (live across 7 GetPrivateProfileInt calls), the new CCareerEntry, then 0; GetPrivateProfileInt is
  in esi in both. **+2 sReal references** (after its definition or before the large sprintf; +1 does nothing) give that whole pattern:
  exact 403 -> 473, n 343 -> 293. No neutral form (identical arms on sReal are not merged; split declaration, pins: identical).
* **MissionGenerator AddEscorts 0x4bcd60:** our merchants.m_size web (ctor through loop 1, the switches and the deletion loop) beats the
  Random32 import; **one more Random32 reference anywhere** between the ctors and the deletion loops (even `g_rpP = (void*)&Random32;`)
  or one fewer m_size reference in the merchants deletion test gives sh3.exe's whole allocation (size 1888 = sh3.exe, exact 365 -> 449-451,
  n 147 -> 95). An import reference in loop 1 / the fill loops does not. Neutral forms tried (RandomIndex/Scaled/Range helpers, commuted
  products, do/for(;;) loops, function-pointer locals, `?:` selects, forceinline TrimUnits, pins, declaration order, item-63 arms):
  identical or worse; the arms' leading Random32 call is hoisted before allocation (item 87).
* **MissionGenerator PickTargetGroup 0x4bdc30:** an airBases.m_size web outranks the loop counter k. One candidate reference in loop 2's
  inner latch (after the if/push_back: `g_rpD = 0;`, `= 1`, `= enemy`, `= time`, a volatile read) gives sh3.exe's inner loop exactly
  (xor ebx,ebx, k ebx, date esi, u edi; exact 758); `= 7` (no candidate) and the same store in the body block, the outer loop or loop 1 do
  nothing: R(latch) + 1 as item 87 predicts. With a date reference in loop 1's latch as well: exact 776. No neutral form (const& params,
  forceinline, continue forms, pins).

**Next levers to try** (from the calibrations): Message, a second dense msg reference; FillList, two sReal references (a by-reference
inline helper reading it twice, item 20 rule 4); AddEscorts, a Random32 call that is not the leading statement of identical arms (so it is
not hoisted) in a block cl merges; PickTargetGroup, any merged second copy of the inner latch statement. LoadMenus needs its own probe series.

## 89. A reference or pointer local into a record array where sh3.exe re-indexes at each use moves IV bases and the whole function's registers; per-call offsets find layout errors  -- SOLVED (cases, gameinfo gi6 pass)

**Cases (cl 13.10 /O2 /Ob1, gameinfo.cpp; details in game/TU_MAP.md "2026-11-11 gi6 pass"):**
* **Item 69's re-indexing rule also holds for loops whose calls cannot change the array pointer** (globals, member arrays): a
  `T &r = arr[i];` or `T *p = &arr[0][0] + s * 15;` local gives cl another IV base. sh3.exe's Init 0x4f0c60 strength-reduces
  `g_submarineCfg[s]` from &m_nrMaxOff (0x5fd334) and `m_comps[s][k]` from &m_count (kept in [esp+0x34]); ours, through
  `SSubmarineCfg &sub` / `SCompartmentCfg *comps` / `&c`, from other fields, and the extra pointer took a register for the whole
  function. Writing `g_submarineCfg[s].x` / `m_comps[s][k].x` at every use: Init 4012 -> 1180 bytes, and a reload in an
  unrelated loop 0x4f1a36 earlier in the function disappeared with them (global allocation). Two more such references
  (`SFlotillaCfg &f`, `SConingType &ct`): 1180 -> 491, after which a FITTED zero-trip pin from item 82 had to be removed (it now
  cost 16 bytes): pins fitted on top of an invented local are suspect once the local goes.
* **Signature:** sh3.exe's first store of a record goes to `[iv-K]` with K a field offset that is not the first field, or it
  keeps an address `base + field` in a stack slot across the loop. Check every `&`/`*` local of a record loop before register
  work.
* **A child pointer re-read after its test is the expression written at each use, not a re-assigned local** (CheckDamageStatus
  0x4f91d0, 0x4f9489): `if (z->m_zone->m_children[i] && g[z->m_zone->m_children[i]->..] != -1) Call(z->m_zone->m_children[i]->..)`
  reloads the chain (953 -> 572); `c = z->..[i];` again, nested ifs or a second local `c2` are CSE'd.
* **Per-call offsets show layout errors as small, local deltas, and the store displacements name them:** Init's Flotilla.cfg
  block stores NbStartingDate%d at +0xc and NbDate%d at +8 and the date loop counts +8 (0x4f5266/0x4f528f/0x4f5501): the struct
  had the names swapped (logic fix; the loop counts NbDate). The SUBMARINE version loop's name IV starts at +0x34 (0x4f66e2), so
  `m_version` is [6] and `m_name` starts at 0x34 (our [5] + pad wrote the names 4 bytes low; logic fix). Both were one or a few
  instructions inside otherwise aligned code: read the `[reg+disp]` of each differing store before calling it a register tie.
* **A value computed before a branch in sh3.exe is a statement before the test** (`int y = m_date[m] - 1939;` before
  `if (m_starting[m])`, 0x4f55de; cl does not hoist the load above the `je`).
* **Items 87/88 checked on the remaining cases:** LoadCrewHeads 0x4e3a30 is an item-87 priority case (sh3.exe: chdir's IAT
  address in ebx from the entry, `officer` in its slot; ours officer in ebx): `chdir(officer ? A : B)` gives sh3.exe's
  allocation but not its per-arm pushes, so the original's weights differ elsewhere (calibrate with realprobe next). Init's
  remainder is spill-slot packing (outside item 87); SaveCareerSection's lea/add and CheckDamageStatus' tail are scratch-register
  choices (item 87 rule 6).

## 90. `sub r,imm / je / dec r / jne` is a `switch`, not an if/else-if chain; item 88's calibrations measured as source devices  -- SOLVED (cases) / MEASURED (fifteenth sweep, regalloc follow-up)

**Switch chains.** cl 13.10 emits a small dense `switch` as `sub r,first / je / dec r / je / dec r / jne` (the `sub r,0` of a
zero first case is `sub r,<zero reg>`); an `if (x == A) .. else if (x == A + 1) ..` chain on the same value stays
`cmp r,A / jne / cmp r,A+1`. A one-off scan (`dec` right after a `je`, sh3.exe vs ours, every sh3.exe DIFF function) found two:
* PageBarracks Message 0x42f3e0, case 0xaaaa0003 (0x4351c1): `switch (a) { case 0x67000004: Up; resets; break; case 0x67000005: Down;
  resets; }`; the three `m_7xx = -1` resets written in each case are one merged tail in sh3.exe (Up's `jmp` into Down's resets), and the
  default leaves the inner switch to the outer `break`. 18382 -> 18321 byte diffs (n 1103 -> 1049). An inner `default: return
  MenuPage::Message(msg, a, b);` instead keeps its own copy of the return (+100 bytes).
* PageTorpedo Action 0x40de40 (0x40e3a2): `switch (m_708) { case 0: .. break; case 1: .. break; case 2: .. }`: 950 -> 936.
Both are written on the lines of the old chain (line counts unchanged).

**Item 88 as source devices (helpers hA15/hB15, caller):**
* **Identical-arm conditions on a switched value are not neutral.** Arms `if (msg ..) pool = X; else pool = X;` at the entry of PageBarracks
  Message (conditions `msg < 0`, `msg & 1`, `msg == a`, `msg * 3 == 7`, ranges): cl keeps the test or threads the switch through the
  arms (size -60..-190 bytes). A condition the switch cannot use (`(unsigned)msg < 0xaaaa0000 || ..`) is merged but moves nothing. The two
  dummy msg references still give sh3.exe's entry and now its exact size (24352, exact 4329). `break` for the case-level
  `if (IsTimeStopped()) return MenuPage::Message(msg, a, b);` (same semantics: the post-switch statement is that return): no change at
  the entry.
* **FillList 0x4693e0 (correction to item 88):** the ebx value across the seven GetPrivateProfileInt calls is **realMonth**, not sReal
  (0x46952d `mov ebx,eax` after the RealMonth GetString, 0x4695cf `push ebx`; sReal is pushed from `[esp+0x1c]`). Kept (FITTED):
  `sPatrol`'s GetString in identical arms on `(int)realMonth < 0 || (int)realMonth > 0x7fff` (+2 realMonth references, test dropped):
  2917 -> 2754 byte diffs.
* **LoadCareer Message 0x46a400:** one cur reference at any of the 31 statement positions of the delete-patrol arm gives the same
  function-wide swap, so it is a function-level priority order (this / id / sprintf / career), not a density inside the arm.
* **AddEscorts 0x4bcd60:** removing only the merchants deletion loop's latch m_size reference gives sh3.exe's allocation (exact 448,
  1888 bytes). The Random32 device that works (`if (mission) r = Random32(); else r = Random32();` in case 4, exact 451) leaves the
  condition's load `mov eax,[esp+0x44]`, which sh3.exe does not have: rejected. A register condition lets cl hoist the call (no effect).
* **PickTargetGroup 0x4bdc30:** the base already beats item 88's calibration (exact 762); recalibrate from it.
* **AttachSlotModel 0x406530:** item 88's identical Assign arms (exact 135 -> 189) raise positional byte diffs 840 -> 962 (the size moves
  1116 -> 1143 of 1162 and shifts every later block): not kept. `special = 1` stays stored from ebx in every spelling (`1 == mode`,
  `mode != 1` else-arm, `special++`, `true`, split `mode == 1 &&` tests: the front end gives identical IL).
* **LoadMenus 0x4047b0:** sh3.exe holds two webs, `this` (ebx) and the CSE `this + 0x670` (edi, entry to exit; the loop's `ini` is a
  copy `mov esi,edi`); ours folds menuIni into `this + 0x670` and rematerialises it, so `this` itself takes edi before the loop and
  is spilled in the loop where sprintf wants edi. The lever is whatever keeps the `this + 0x670` temp alive as its own web (not found).
* **OnUnitDestroyed 0x4bb740 (bd 10):** sh3.exe has cause in ebx and tonnage in ebp (ours swapped); one dummy cause reference in any
  block (dense or the sparse `!sid.IsNil()` arm) overshoots: cause rises above unit as well (cause edi, unit ebx). It needs less than one
  reference of weight: open.
* Not register cases (measured, no lever): Activate 0x409330 (scratch rotation eax/ecx/edx, 12 bytes; pins, locals, branch forms),
  CTimer ctor 0x4024c0 (`fst` scheduled after `mov ecx,0x40`), Gauss 0x504800 (`pop esi` scheduling).

## 91. Spill slots belong to symbols: loops that share one original slot with a high-count variable share one counter; `lea [a+b]` ties read the number of IL locals; an inline helper's arguments come before its body  -- SOLVED (cases, gameinfo gi7 pass)

**Cases (cl 13.10 /O2 /Ob1, gameinfo.cpp; details in game/TU_MAP.md "2026-11-11 gi7 pass"):**
* **Read the frame by original slot first** (`frame_map.py --by-orig`). When one original 4-byte slot holds a high-count
  variable plus the counters of many sequential loops, and ours puts those counters into several other slots while
  compiler temps take the shared one, the loops counted with **one** variable in the original: a frame slot is per symbol,
  the packer takes symbols in decreasing reference count, so one counter used by N loops sums their references and joins
  the high-count slot before the IV temps do. Init 0x4f0c60: one function-scope `cnt` for 18 sequential loops (none nested
  in another) gave career's slot exactly (frame agreement 2019 -> 2410/2436). Dummy references of one loop counter
  (+1, +2) move nothing; merging two loops already does.
* **`lea r,[a+b]` / `[a+b+K]` operand-order ties (items 72, 82) read the count of IL locals.** Merging 17 for-scoped
  locals flipped two ties far before the merged loops (a store site in the careers block, one in the patrols block);
  declaration position, names, typedefs and unused declarations change nothing, zero-trip `for (int z ..)` loops (each
  with its own local) at the function's end compensate in a window (13..19 here, not 1..11, not 31). The natural form that
  restored the count: the other loops of the function (`for (i = 0; i < 111; ..)` etc., counters in registers, so
  code-neutral alone) declare their own `for (int i`. Init then MATCHes (32,392 bytes). So a function-scope `int i, j, k`
  used by many register-allocated loops may be per-loop declarations in the original: try it when a tie moves with
  merges or splits elsewhere. The same lever, searched over subsets of a function's `for (i = ..)` loops: PlayerAwardMedals
  0x4e86a0 MATCH (two lea sites; three or four own `for (int i` of six, one or two move one site only), and
  SetDatesForCareer 0x4ff730 keeps its MATCH with the first loop's own `for (int i` instead of item 82's zero-trip pin
  (a for-declared local is what the pin contributed). A pin found by item 82 is a hint to look for such a declaration.
* **An inline helper's arguments are evaluated before its body:** when sh3.exe computes call arguments (array addresses)
  before an earlier call in the same arm, and each arm of an if/else ends with its own copy of a following statement's
  argument setup with only the call shared, the arms are calls of a helper that takes those arguments and contains the
  following statement. LoadCrewHeads 0x4e3a30: `HelmetFiles(in, path, out, dat, tga, nation)` (chdir, FindHeadFiles,
  chdir, chdir(nation)) per arm: MATCH, and item 87's chdir-vs-officer choice (calibrated: one dense chdir reference
  short) resolved with it. A local pointer before the call orders the loads too but tail-merges one call too many.
* **Measured, no lever:** a member-pointer helper parameter (`T C::*pm`, address formed after the calls) compiles to the
  same IL as `&member` (CSE'd with the caller's compare); a loop pointer kept in memory on both edges (CheckDamageStatus'
  loop-head reload) did not move with while/do/declaration forms; a two-candidate tie at equal reference counts
  (ReadCareerFile's flotilla counter vs its IV temp, 8 each) and SaveCareerSection's lea/add do not move with IL-local
  counts.

## 92. The IL-local count lever measured to the end: thresholds and windows of zero-trip loops, what counts as a local, a slot map from own-scoped counters plus the count restored  -- SOLVED (cases, gameinfo gi8 pass)

**Cases (cl 13.10 /O2 /Ob1, gameinfo.cpp; details in game/TU_MAP.md "2026-11-11 gi8 pass"):**
* **Sweep the count far enough.** Item 91's `lea [a+b]` / `lea r,[edi+iv]` vs `add iv,edi` ties are a function of the number
  of IL locals, but not a small window: SaveCareerSection 0x4e4940 matches with every count of 23..80 extra zero-trip loops
  placed before its last statement (0..13: the original diff, 14..22: another wrong state), ReadCareerFile 0x4eb490 with
  77..129. At the opening brace only every fourth count matches (24, 28, ..; 49, 53, ..). Sweep end-placed pins to ~120 before
  calling a lea/add or operand-order tie immovable (gi7 stopped at 16). cl stops at 128 consecutive `for (..) ;` statements
  (C1061, nesting limit).
* **What counts:** only locals that live until loop optimisation: one zero-trip loop per counter. N loops on one shared counter,
  one loop declaring N counters, dead or `if (0)` locals, unused arrays, single-use value copies, inline-call parameters and
  callee locals change nothing. Merging a function's 14 loop counters into one moved SaveCareerSection's threshold by 4, not 13,
  so the count is not a plain tally of source locals; measure, do not compute.
* **Slots first, count second.** ReadCareerFile's slot map (flotilla k alone in [esp+18h]; the flotilla IV temp and the medal
  and tube counters in [esp+10h]) is item 91's per-symbol rule: those eight loops count with their own `for (int k`. That flips
  the count-keyed ties, and the pins restore them (35 -> 0). Subset and local searches over the counter scopings alone reach 8
  bytes; the slot map and the tie are independent levers.
* **Kept form (FITTED):** a `#define GI_xxx_PINS for (int zq0 = 0; zq0 < 0; zq0++) ; ..` on a blank line above the function and the
  macro before its last statement: no code, no line moves. No natural source form with that many extra locals is known; the
  original may have had code that c2 removes after loop optimisation.
* **Not a count case (measured to 121 pins, top and end):** ResetPatrolState 0x4e10e0, EvolvePlayerRank 0x4e3290, CheckDamageStatus
  0x4f91d0, UpdateRenownInPatrol 0x4e25f0's fxch block. Serialize 0x4fb440: pins act as caller cost for item 81's budget
  (position-independent: 16-18 pins move the WriteInt cut 2 sites, 19+ move the ReadInt cut too).

## 93. Loop-counter scoping as a search (`counter_scope_search.py`): own `for (int i` finds sizes and frames that a shared counter misses; F groups and size-only wins are not evidence; plain-.rdata objects come after a TU's .data literals  -- SOLVED (cases, tool) / MEASURED (sixteenth sweep, counter scoping)

**Tool: `re/tools/counter_scope_search.py`** (test `re/tests/test_counter_scope.py`). For one function (by its annotation address) it
lists the `for` loops and, for each loop whose counter is provably dead after the loop (every path from the loop exit, enclosing
back edges and `goto`s included, writes the counter before reading it; never address-taken), varies the counter's symbol: O = own
`for (int i` (VC7.1 for-scope off: a new variable), S = shared (an enclosing or added function-scope declaration of the same name),
F = one added function-scope counter shared by every F loop (item 91; F groups are seeded from pairs, since one F loop equals O).
Pointer counters (`for (T* p = ..`) take O/S. Variants are compiled from copies (same cwd, flags, PCH, `#line` for `__FILE__`/
`__LINE__`; a fidelity check against the in-place compile runs first) and scored by identical instructions (registers and esp
offsets kept), frame_map agreement and positional byte diffs; greedy rounds or exhaustive for small sets. `--drop-pins` removes
item 82's zero-trip pins from the base. Edits never add a line and skip strings/comments; `apply` writes a variant only over the
pinned copy it started from.
```
python re/tools/counter_scope_search.py loops  TU.cpp 427bc0
python re/tools/counter_scope_search.py search TU.cpp 427bc0 [--sym S] [--states OSF] [--fpairs 2] [--rounds 3] [--drop-pins]
python re/tools/counter_scope_search.py apply  TU.cpp best.cpp pinned.cpp
```

**Cases (sh3.exe, all TUs but gameinfo; 121 functions with variable loops searched, results in the Pages TU map "sixteenth sweep"):**
* **PageBarracks RecoverCrew 0x427bc0: 708 -> 141 byte diffs, the original size (1249 -> 1259).** The first loop (`i` over
  g_CrewRanges[cat]) counts with its own `for (int i`; the function's `int i` serves the later loops. Every single-loop change is
  logged, so the per-loop form is not FITTED where O and F tie (one loop: same symbol count).
* **PoolPageUp 0x426e20: 1190 -> 1092** (the 32-slot loop's own `for (int i`), **Action 0x43a2d0: 1072 -> 1068** (the 12-loop
  at 9858). Both still differ elsewhere.
* **Size-only wins are rejected:** Message 0x42f3e0's two scroll loops (`k`) on a separate function-scope counter give the original
  size (24336 -> 24352; positional 18337 -> 18038) with identical instructions unchanged at 4132: the 16 bytes are a tail copy
  (`mov byte ptr [edi+esi+0xd2],1 / jmp`) with no counterpart in sh3.exe (no 0xd2 store there). Score on identical instructions
  first (item 69); a size match that does not add identical instructions is an error cancellation.
* **F groups (item 91's shape) measured small outside gameinfo:** NavMap DrawAttackView 0x4a7190 (+5 identical, -3 bytes),
  PageLoadCareer Message 0x46a400 (+6, -1) and FillList 0x4693e0 (+7, -1), Sea CSeaWaves::Update 0x504b30 (+8, 0), PageTransfer
  FillFlotillas (+1, +1): not kept (a renamed FITTED counter for a few instructions of a register/tie change).
* **No change at all** (every O/S/F single change and F pair identical or worse): BuildQualPage 0x414450 (96 variants), UpdateCrew,
  PageUboat Message, Game LoadMenus, Sensors Detect, PickTargetGroup, AddEscorts, scene Answer (pointer loop), and ~90 others.
* **The one zero-trip pin outside gameinfo (MisFight UpdateAirStrikes 0x4bf4d0, item 12's inline pin) is not a missing
  for-declaration:** without it no counter scoping restores the inlined push_back (identical instructions 477 with the pin, 463
  without, no variant above 463). It stays FITTED. Item 92's large pin counts (23..120) were not combined with the scope search.

**Plain .rdata vs .data literals (link agent's tasks, probes `build/cs_work/rprobe*.py`):** cl 13.10 emits a TU's `.data`
initializers and the string literals they point at first, then its plain `.rdata` objects (`static const` scalars/arrays,
`extern const`, all in one section in definition order), then code and the COMDAT constants c2 creates; link keeps an object's
sections in that order. A constant that the binary has in the TU's own `.rdata` although an equal `__real@` COMDAT exists earlier
(PageDeckgun 2.0f 0x5247e8, GunSight 5.0f 0x529974, PeriscopeView's head "-"/5.0f 0x529be4) is a plain `.rdata` object; one no
code reads (PeriscopeView 0x529be8) needs external linkage (`extern const float x = 5.0f;`) to be emitted. A plain object that
precedes another TU-`.data` table's strings means the table is in another object (GunSight's g_szShellNames is
GunSightNames.cpp). A function-local static table is a COMDAT that /OPT:REF drops with an uncalled function.

## 94. The IL-local count lever outside gameinfo: screen every DIFF function with pins (count x position), then search the positions inside loop bodies; a bool `?:` return for `test/setne`  -- SOLVED (cases, tool) / MEASURED (pin pass)

**Tool: `counter_scope_search.py pinsweep`** (test `re/tests/test_counter_scope.py`) adds item 92's dimension to item 93's search: every
(counter label) x (position) x (count) of zero-trip pins `for (int zpN = 0; zpN < 0; zpN++) ;` (each its own local), compiled from copies
as `search` does. Several functions of one TU are measured in the same compile (each gets the same pins; round r of `--label-file`
applies each function's r-th label), which item 92's per-function count allows (rechecked: kept pins changed no other function of their
TUs). Positions: `top` (after the opening brace), `end` (before the last top-level statement), `brace`, `stmtK`, `lineN`, and `lines`
(one slot per statement-start line, unbraced bodies excluded). `pinform` writes the kept form (a `#define` on the blank line above the
annotation or its comment block, the macro at the position); `apply` as before. Scoring runs in worker processes (difflib holds the GIL).
```
python re/tools/counter_scope_search.py pinsweep TU.cpp 41d7c0,41cdc0 [--pos top,end,brace|lines] [--counts 0-40,44-120:4] [--label-file F]
python re/tools/counter_scope_search.py pinform  TU.cpp 41d7c0 top 19 PB_UO_PINS out.cpp --comment "FITTED: .."
```
Calibration: SaveCareerSection without GI_SCS_PINS reproduces item 92 (end: 0..22 no, 23/24 MATCH; top 24 MATCH).

**Screen first (pin pass: 87 DIFF functions in 41 TUs, the register / operand-order / lea-add tie class by a register- and lea/add-masked
diff plus the named large ones; top/end/brace x 0..40, 44..120 step 4):** about 40 react to the count at top or end at all; the rest give
one outcome for every count (their differences are not count-keyed: scheduling, block-local allocation, or real code).
**New MATCHes, all register / operand-order / scheduling ties:**
* PageBarracks UpdateOfficer 0x41d7c0 (3 bytes, item 88's "outside the model"): top or end, counts 15, 19, 23, .. (period 4). Kept 19.
* PageBarracks ShowCrewDetails 0x41cdc0 (14 bytes: eax/ecx, ebx/ebp and the clearing loop's 0/-1 ties): top 19..40+. Kept 28.
* MapGrid DrawLabels_49c270 (16 bytes: where `lea ecx,buf` is scheduled, not an ordinal tie): 4..6, 15..22, 25..40 at any position. Kept 30.
* PageUboatAces FillList 0x465130 (48 bytes): top 59..104 except counts = 2 mod 4. Kept 64.
* TerUtils AddPolarIce 0x5074b0 (154 bytes, operand order m_data + m_sizeX * y and the ecx/edx tie): every count not divisible by 4. Kept
  one pin on the brace line (ordinary FITTED, item 82); counter scoping (20 labels) does not move it.
* PageAcademy StartExam 0x46df70 (592 bytes): top 24..27 aligned the whole function (16 bytes left); the tail was `return f() != 0;` where
  sh3.exe has `test al,al / setne al` (0x46e62c): `return f() ? true : false;` (FITTED, same value; `!= 0`, `!!`, casts, locals give
  `neg/sbb/neg`, plain `return f();` none) leaves one `[ebx+edx]` operand order, which no top/end/brace/stmt count moves; **27 pins at the
  head of the equipment loop body** (lines 183..191, only 27) match. So a count window can exist only at a position inside a loop: when a
  top sweep gets close, run `--pos lines` with the counts around the close ones.
Kept as `#define` macros on the blank line above each function (no line moves); the large ones are listed in
`re/tools/data/pinned_matches/sh3exe.json`.

**Measured, no MATCH:** gameinfo ResetPatrolState, UpdateRenownInPatrol, EvolvePlayerRank, CheckDamageStatus (every count 0..120 at
top/end/brace; then every O/S scoping and F pair of their loops, 10 / 2 / 17 labels, x 0..16, 20..120 step 6 x top/end/brace: one outcome
per function, UpdateRenownInPatrol only worse), Serialize (pins move only its inline cuts, item 92). PageBarracks Message
(+6 identical instructions at top 60+, size unchanged; with the two scroll loops on one counter: see the Pages TU map), Action (positional
1088 -> 778 at top 84 but 16 bytes over the original size: not kept), UpdateCrew, BuildQualPage, PoolPageUp, SetCampaignMode, ShowCrewPage
(only worse), LoadMenus, Detect (+1), DrawAttackView (+2), PickTargetGroup, UpdateAirStrikes, AddEscorts, PageUboat Message (+13 of
2041) / SetupBoat (+6), LoadCareer Message (+12), CSeaWaves::Update (+8, positional unchanged). Lines mode (each statement line x the
screen's near counts) on the sensitive small ones: SeaFoam Update, Gauss, CreateMenuButtonRow, ..: no MATCH.

## 95. A fully matching page whose original has `??_G` after in-place functions is a /Yu user: send the late functions through a PCH inline already in the header; a `static inline` helper breaks the object span  -- SOLVED (cases, pq1 pass)

**Cases (SH3 pages, details in SH3/Pages/TU_MAP.md "2026-11-11 pq1 pass"):** cl-emission-order.md's "??_G and late callees" recipe
on two TUs that had become fully MATCH but failed fullcheck.
* **PageUboatAces** (`??_G` 0x4650f0 between TakeBest and FillList): made a "pch" user (SH3/build.json; `#include "StdAfx.h"`
  prefixed to line 1); PagesD_ext.h replaced by PagesE_ext.h (D's `<math.h>` after the PCH puts the PCH operators first) with the
  four globals declared on a blank line; FillList's `g_MenuStrings.GetString(id)` written `MenuStr(id)` (menuruntime.h's inline, in
  the PCH): FillList and its caller ResetAlpha go to the end phase. FITTED, code identical.
* **PageAcademy** (`??_G` 0x46df30 before StartExam): StartExam's TU inline `ListItemK(l, l->m_sel)` written as the PCH's identical
  `((CListBoxH*)l)->ItemAt(l->m_sel)` (`SelText()` is not the same code there). Then the object was 0x13 bytes long: a `static
  inline` header helper (FindGameObjectK) is emitted as an unreferenced *local* COMDAT in every object that includes it, and
  fullcheck counts it in the span; the call written with the PCH's non-static FindGameObjectL removes it.
* Rules: test the move on a compiled copy and compare every function's section bytes with the current object before writing the
  source; a PCH inline already in Pages/StdAfx.h's set (MenuStr, FindGameObjectL, CListBoxH::ItemAt/SelText, MenuListBox::GetItem)
  is preferred to adding one; FITTED pin macros (item 94) keep their counts under /Yu (UA_FL_PINS, PA_SE_PINS still needed).
* Measured for PA_SE_PINS: the switch's `m_equip[k] = -1` runs written as constant loops unroll to the same bytes (363/365 identical
  instructions, vs 351 without pins) but no pin count 0..40 at top, loop head or end then matches: not a natural replacement.

## 96. Scratch registers of values live across no call: a round-robin pointer eax -> ecx -> edx over the function in layout order; precoloured temps do not move it; an operation on a variable is a temp, one on the call result is not  -- SOLVED (rule) / MEASURED (cases, probes re/experiments/tieclass)

**Rule (cl 13.10 /O2 /Ob1, synthetic probes `sc.py` + `r1.py`..`r10.py`; `sc.py PROBE.py [--list]` prints the eax/ecx/edx destinations of every `t*` function):**
1. **Round robin, not first-free.** Every block-local temp that is not precoloured takes the first free register at or after a
   pointer p in the order eax, ecx, edx, and p moves to the register after the one taken (r1: `F(a); F(b); F(c); F(d); F(e)` gives
   `lea eax/ecx/edx/eax/ecx`; r5: `g2 = g1; g4 = g3; g6 = g5;` eax/ecx/edx, so not "first free"). A register holding a live value
   is skipped: the `lea` of a ctor argument after `new` (eax busy until `mov ecx,eax`) takes ecx when p is eax (r9 new_sw*).
2. **p runs over the whole function in block layout order** (the order the blocks are emitted, not source order: r9's switch arms
   are allocated default, case 3, case 1 as laid out), across calls, block boundaries and loop back edges; it starts at eax at the
   function entry and is never reset (r3, r6).
3. **Precoloured temps neither take part nor move p:** call results (eax), `this` for a thiscall (`mov ecx,..`), and the operand
   loaded only for a branch test (`mov eax,g; test eax,eax`, also a loop guard's reload: always eax, r6 A_if/C_join/K, r3).
4. **What counts as a temp is expression-shaped, not code-shaped (r8, r10):** an operation on the call-result temp reuses it
   (`H(G() * 4)`: `shl eax,2`, p unchanged), the same operation on a variable or a stored global is a new temp that may coincide
   with its source register (`g = G(); H(g * 4)`: the same `shl eax,2`, p advanced). A temp whose register equals its source
   leaves no `mov`, so two functions with identical code before a site can differ in p there. An inline parameter or a named
   local for the value can absorb the advance (r8 `AllocB(g_n * 4)`, `int sz = g_n * 4;`, `new T*[n]` through the inline
   `operator new[]`), but it is also a new item-87 candidate.
5. **Not levers:** source operand order of `+` (canonicalised: `k + m[0]` = `m[0] + k`, also at earlier CSE-equal sites),
   casts, parentheses, splitting `x = a; x += b;`, identical arms (both copies are allocated with different registers, so cl
   cannot merge them: item 83's "integer tails merge only with equal registers" is this rule), dead copies, `if (0)` code and
   zero-trip loops (deleted before allocation).

**Reading a case.** List both functions' scratch destinations in layout order and mark the precoloured ones; a constant offset of
p from some point on means one temp more or less before it (look for an operation on a variable that leaves no code, rule 4);
offsets that change from block to block are busy-register skips (rule 1), not a phase.

**Cases (real TUs, `tp.py TU.cpp ADDR SPEC.py`; specs `s_*.py`):**
* **NavMap CreateMapViews 0x4a8e40 (6 bytes): the rotation phase.** Ours: loop top `lea ecx/edx` (key), case 0x25 `lea ecx`,
  case 0x23 `lea edx`, latch `mov ecx,g_mapViews`; sh3.exe eax/ecx, edx, edx, ecx. The analog (r8) reproduces ours and locates the
  phase: `EngAlloc(g_nMapViews * 4, 0, 0)` on the stored global is an invisible temp (`shl eax,2` in place). `g_mapViews = new
  CMapView*[g_nMapViews];` (the inline `operator new[]` of EngOperators.h, the form of the function's other allocations) or a named
  size local gives sh3.exe's loop top and case 0x25 exactly, but case 0x23 and the latch go one off the other way (ecx/edx) and the
  inline parameter swaps the three import pointers (EngAlloc ebp -> edi, item 87): exact 111 -> 101 of 117 (s_cmv.py). Case order,
  `default` first, id/string locals, while/do forms, `4 *`, `<< 2`, `sizeof`, `!= 0`/`> 0`, `nv` locals, casts and locals on the
  `new` results: identical. Not kept; the original has one more temp between case 0x25 and case 0x23 than any form tried.
* **PageBarracks UpdateCrew 0x435b30, first BkLog site (2 bytes): the same phase class.** sh3.exe's chain `mov edx,g_pGame / mov
  eax,[edx+0xd8] / mov ecx,[eax+0x83c]` starts at edx where ours starts at ecx (p one further), and the d8 temp then takes eax,
  which still holds the slot value, so cl copies it (`mov ecx,eax; push ecx`). The slot test's load is precoloured (rule 3), so
  the offset comes from an invisible temp earlier in the function's layout. Measured on top of pb18's 33 forms: slot as `long`,
  `unsigned` (identical), `short`/`char` (worse), a `(long)` argument cast, a `CGameInfo* ci` local, `slot >= 0`, nested ifs,
  `if (slot == -1) return;` (identical) (s_bklog.py). Open: needs the upstream temp.
* **PageBarracks UpdateSlider 0x417210 (3 bytes): not a rotation case.** `idx = k + m_1330[0]` where k's register is a split copy
  (ebx also holds the inner counter i and k is reloaded from [esp+0x14] after the inner loop): sh3.exe gives idx k's dying ebx
  (`add ebx,eax`), ours the load temp (`add eax,ebx`). Every synthetic form (r7, r11) gives `mov eax,load / add eax,reg`; the
  split was not reproduced. Ruled out: operand order of idx and of the two earlier CSE-equal sums (s_slider2.py), casts,
  parentheses, `idx = k; idx += ..` both ways, a block for idx, `unsigned`, a state local, a pointer local, `?:` (identical), the
  index written at each use, `(bool)`, `n > idx`, `volatile` (worse), +1/+2 dummy references of idx or k (item 87 calibration: idx
  never moves to ebx), pins (items 88, 94). None found.

**Apply to:** any scratch-only register DIFF (eax/ecx/edx, nothing live across a call): first count the temps in layout order
(rule 2-4) to see whether it is a phase (one offset from a point on) or a skip; for a phase, look upstream for an operation on a
stored variable or an allocation that the original wrote through an inline (`new T[n]`, an inline helper with the value as a
parameter); a match must leave every item-87 choice unchanged.

## 97. One-slot scheduling ties: a late `fstp` follows the IL of the argument stored before the call; a `(float)` on the int*float product; an inline tail merged with an early-return copy; a store order that moves with a register swap is a register tie  -- SOLVED (cases) / MEASURED (probes re/experiments/tieclass/sched)

**Rules (cl 13.10 /O2 /Ob1; synthetic matrices `gen_*.py` with `syn.py`, real-TU specs `f*.py` with `tp.py`):**
1. **Delayed `fstp` of a float call result (items 62, 65 refined, gen_aps.py, gen_ec5/9.py):** whether cl stores the x87 result
   right after the call or schedules the next push / loads first depends on the IL of the arguments stored before that call in the
   same block, not on IL counts (0-8 extra statements, zero-trip loops, casts elsewhere and statements after the site never flip
   it, gen_ec6.py). An explicit `(float)` narrowing of a computed double gives the immediate store; implicit narrowing to the
   parameter type, a float-valued expression, or `(float)` of a double *variable* give the delayed one. An `int` parameter fed
   from a byte member (`movzx`) also delays it; a `bool`/`char` one (`xor r,r / mov rl,[m]`) does not.
2. **A cast on the int-by-float product moves an `fstp` before `mov ecx,..` (item 56 confirmed, f3b.py/f3far.py):** only the
   cast of `i * w` works; casts on the other summand, the whole sum, other arguments or the return do nothing.
3. **A join block whose order differs from every spelling of its statements is a merged copy (f6b.py):** cl cross-jumps two
   copies of an inlined tail and the kept copy takes its order from the other copy's scheduling context. Look for an early return
   that calls the same inline (sh3.exe's DistributeSailors 0x42d510 has the same merged `mov ecx,esi; push eax; call`).
4. **A store order that differs only together with a scratch-register swap is decided by the registers** (the scheduler hoists
   the next load to just after the store that frees its register): treat it as item 96, not as scheduling.
5. **No target-model key:** `/G3../G7 /GB /Ox /Op /Ow /Oa /Gs /GX` do not move Gauss's `pop esi` (f5*.py).

**Cases:**
* **MenuCtlFactory CreateMenuButtonRow 0x496f30: MATCH on the probe** (5 -> 0 bytes, 117/117): `items[i]->MoveTo((float)(i * w)
  + (x - dx), y - dy, w, 40.0f, 0.0f);` (also with the summands commuted or a double cast).
* **menucontrols MenuHorizListBox::Draw 0x4d3eb0: MATCH on the probe** (3 -> 0, 339/339, size 1089): `if (m_148 == 0) {` written
  `if (m_148 != 0) { MenuControl::Draw(cam); return; } {`: the two inlined MenuControl::Draw tails are merged and the kept one has
  sh3.exe's `mov ecx,esi` before `push edi`. Other early-return placements change the size; `camera`/`cam`, `this->`, casts of
  `this`, the body inlined by hand: unchanged (f6.py, f6del.py).
* **MissionGenerator AddPlayerSubs 0x4bd4c0 (item 62's sixth late-fstp site): MATCH on the probe** (7 -> 0, 553/553):
  `float b = AddAngles(Rand01() * 90.0, -45.0f);` (implicit narrowing; `90.0f` too) for `(float)(Rand01() * 90.0)` (f7.py).
* **PageShell Action 0x4119a0 (15 bytes): rule 4.** j and m_130[slot] in eax/edx swapped, so the m_04 / m_type stores swap. Not
  moved by the six orders of the slot stores, m_current/m_state order, `kind[i]*4 + j` spellings, temp, pointer and copy locals,
  item 52's reference helpers on j, kind[i], slot, m_130[slot] (f1*.py). None found.
* **SubCmd ExecuteCmd 0x512570 (45 bytes): rule 1, open.** sh3.exe has the byte argument code of a `bool` parameter *and* the late
  store, a pair no probe produced; every GetOrderSpeed parameter type, an extern callee, `(float)`, F2U/F2I helpers,
  reinterpret_cast, split declarations (14 forms) and three-case reduced copies keep the immediate store (f2*.py, ec_*.py).
* **PageUboat PickBoatName 0x45c7f0 (12 bytes): open.** sh3.exe reloads i (`mov eax,[esp+0x14]`) before `mov [ebp],ecx`, so the
  skip path enters with i in eax. Both arms swapped keep the merge but swap the registers (exact 144); one arm swapped breaks the
  merge (+32 bytes); increments, `+= 1`, comma forms, temps, the identical-arm conditions, `continue` forms, all 24 declaration
  orders of campaign/version/year/month and a block for them: unchanged (f4*.py).
* **Sea CSeaWaves::Gauss 0x504800 (3 bytes, `pop esi` vs `fxch st(1)`): open.** logf/sqrtf, double arguments, casts, inlined
  temporaries, return spellings, fastcos argument forms and the flags of rule 5: unchanged (f5*.py).

**Scan (scan_mecx.py):** sh3.exe sets `ecx` before the last push at 64 sites (5148 the other way; 47 in MATCH functions); the
inspected ones are a pushed value computed just before the call, ecx still in use, or a merged tail (rule 3). The 17 DIFF sites
(TryPromote, HireFromPoolAsk/Serialize, FillSailors, PageBarracks Message/Action, PageTorpedo Message, ExecuteCmd
0x512d5e/0x512d74, CheckDamageStatus, CRadioMessageList::Update, FindContactInSector) are candidates for rule 3.

**Apply to:** the three probe MATCHes (FITTED forms, same values; apply in the TUs with sh3recheck); every late-`fstp` DIFF:
read how each argument stored before the call is narrowed (rule 1) before trying statement orders.

## 98. Frame slots of temps and spilled scalars: counted memory references, decreasing count with ties to the earlier last reference, each object joins the newest compatible slot; a named local for a call result opens its own slot  -- SOLVED (rule, case) / MEASURED (probes re/experiments/tieclass/slots)

**Rule (cl 13.10 /O2; synthetic probes `q1.py`..`q15.py` with `sl.py`, real functions with `lst.py`/`tp.py`; refines items 50, 67, 91):**
1. **Weight = memory references to the object's home after register allocation**, for named locals, `tvN` conversion temps and
   x87 spills alike. Register-only uses do not count (q13: up to 4 st0 uses of a float change nothing, each extra memory use
   does; q10/q10b: 0-6 uses of a register-held int, nothing). No block weighting: references in an if-arm or a loop count 1
   (q14). The count is taken on canonical IL (`v+v`, `v*2.0f`, `2.0f*v`: same code, same slots, s_ds4.py's 81 variants).
2. **Order: decreasing weight; a tie goes to the object whose last reference comes first.** Declaration order and first
   appearance do not enter (q4).
3. **Placement: each object joins the most recently created compatible slot** (no live-range overlap; a last use and a def in
   the same statement are compatible), else opens a new one. q12 (random straight-line cases, 3-6 spilled floats, seeds 1/7/11):
   180/180; ties by first def 44-49, LRU slot 57, lightest slot 53-56, first fit 13-39.
4. Address-taken block locals and temps pack under the same rule; a temp in the same block as a later-declared address-taken
   local conflicts with it (q6 "sameblk"), one before the block or in a sibling arm can share (q6, q7).
5. **Open: which slot lies lower.** Synthetic straight-line cases put slots in creation order, lowest first (q12 60/60);
   DrawSymbol and DrawOrders fit "larger summed weight lower", MenuHorizListBox Action creation order. Use the rule for which
   objects share a slot.
6. **Prediction checked on a real function:** DrawSymbol's model says sh +1 and sw +1 memory references give sh3.exe's pairing;
   a measurement build with volatile sinks (s_ds3.py "sh+1sw+1") gives exactly {hw,sw} -412, {hh,sh} -408, {alpha,lx} -404.

**Cases:**
* **PageMissionOrder DrawOrders 0x476a80: MATCH on the probe** (2 -> 0 bytes, 313/313, size 1045; s_mo2.py "st_inline_both"):
  `MenuStr(done + 0x107c)` written as the DrawText argument in both state rows, without the two `s = MenuStr(done + 0x107c);`
  statements. The spilled `s` (4 memory references) opened a slot after done (8), and the row-1 conversion temp (2) joined that
  newest slot ([esp+0x3c]); as call-result temps they leave done's slot as the newest, sh3.exe's [esp+0x40]. A done copy, done
  first or in its own block, bool/unsigned done, s2 declarations: unchanged.
* **menucontrols MenuHorizListBox::Action 0x4d3a30 (4 bytes): open.** Weights arrowW 5, arrowH 5, x 4, top 3, bottom 3, the
  arrow-width `?:` temp 2, y 2 (replica q5 reproduces ours): top goes before the temp, so the temp joins top's slot [esp+0x18];
  sh3.exe has it in x's [esp+0x14], which needs the temp's weight at least top's. +1 top reference (q10) moves the temp but puts
  top below x. Scopes of x/y/top/bottom, a named int width (`?:`, if/else, `!= 0`, `!m_164 ?`), chained or split top/bottom
  assignments: unchanged; per-arm conversions and hit-test operand orders change the size (s_hlb*.py).
* **NavMap CMapView::DrawSymbol 0x4a3eb0 (6 bytes): open, the weights located.** Ours {hw,sw}, {hh,alpha}, {sh,lx}; sh3.exe {hw,sw},
  {hh,sh}, {alpha,lx}: hw 5, hh 5, sw 4, sh 3, alpha 3, lx 2, and alpha (earlier last reference) wins the tie with sh. sh3.exe had
  sh +1 and sw +1 (rule 6) or alpha one fewer. alpha inline, if/else, default-then-override, in a block or earlier; lx, sw, sh in
  blocks; `y + sh`, `-sw + x`; every `v*2` spelling: unchanged (s_ds*.py).
* **Locations CMineItem::Place 0x50b740 (frame 0x64 vs 0x5c): an x87 keep-or-reload decision first.** sh3.exe stores minDepth
  (`fstp qword`) and reloads it (`fsub qword [..]`); ours keeps it on the x87 stack (`fst`, `fsub st(1)`), which drops its memory
  references from 3 to 2 and cascades the slot order (rule 1). `float depthRange` gives sh3.exe's store and reload at the same
  slot (exact 120 -> 135 of 174, raw 70 -> 51) but a dword store where sh3.exe stores a qword and a 0x54 frame: not the original;
  `volatile double minDepth` 122; `double y` 68 raw. Step variable, statement orders, minDepth first, const, casts, a maxDepth
  local, split `-=`, y spellings, a split sqrt, `pow`: no improvement (s_mine.py). The unreferenced 8 bytes between depthRange and
  x are unexplained (a home removed after packing, unverified). sh3.exe also stores the `[esi+0x68]` flag after the t[] stores.
* **TerrainMaps CTerrainMap::ReadRaw 0x506080: item 87, not a slot case.** Ours makes 0 an ebp candidate at entry (about 8 uses,
  item 87 rules 1/5); sh3.exe stores immediate zeros and pushes ebp only after the `h > 0` test, for w. `*outX = 0; *outY = 0;` in
  both orders, `*outY = *outX = 0`, `m_fp == 0`, a FILE* local, loop-declared j/ay/ax, later ay or out stores: same or worse
  (s_rr.py). Next: calibrate the 0 constant's weight with item 87's dummies.
* **Sea CSeaWaves::Update 0x504b30: not a slot case.** The first block's induction variables differ (sh3.exe keeps z in memory,
  `fild [esp+0x3c]`, and steps pointer IVs in ebp/esi; ours keeps item 73's index IVs and a tv temp at the bottom slot where
  sh3.exe has `this`): find the IV form first (items 69, 89).

**Apply to:** a slot DIFF with identical code: count each frame object's memory references in the binary, order by rule 2,
place by rule 3, and look for a named local that is spilled where sh3.exe has only call-result temps (DrawOrders) before
trying declaration orders, which never matter.

## 99. The tie rules applied: the four probe forms and three more MATCHes in the real TUs; a per-case store equalises a switch's scratch registers; a merged tail in a 778-byte function; a dead call of a PCH inline puts its pooled literals in the object  -- SOLVED (cases) / MEASURED (tc2 pass)

**MATCHes (real TUs, sh3recheck 0 losses):**
* Items 97 and 98's four probe forms, applied as written: CreateMenuButtonRow 0x496f30 (`(float)(i * w) + (x - dx)`), MenuHorizListBox::Draw
  0x4d3eb0 (`if (m_148 != 0) { MenuControl::Draw(cam); return; } {`, FITTED: the bare block keeps the lines), AddPlayerSubs 0x4bd4c0
  (`AddAngles(Rand01() * 90.0, -45.0f)`), DrawOrders 0x476a80 (`MenuStr(done + 0x107c)` as the DrawText argument; the call keeps its line
  count with the argument on its own line).
* CLoadingPage::AddSegment 0x4935b0 (rule 97.1 family): `1.0f / len * i * dx` written inline in the x row, `r` kept for the y row: sh3.exe
  loads `i` (fild) before the reciprocal. The dead `float t = (float)i;` goes.
* CSeaFoam::Update 0x505240: `(float)(...)` on all four differences d0..d3 (FITTED); one to three casts fix the schedule but swap the d0/d1
  slots. CAttackTask::Turn 0x4c2740: `r = (float)(-r);` and `SetRudder(0, (float)r, 0)` (FITTED; each alone does nothing). Rule: a
  `(float)` on an already-float expression is not a no-op for the scheduler; it moves one x87 store/reload by one slot, and sibling
  expressions may need it together.

**Leads (not kept):**
* NavMap CreateMapViews 0x4a8e40: `g_mapViews[i] = new ...; break;` in each case (instead of `v = new ..; break; } g_mapViews[i] = v;`)
  gives both case leas the same register, as in sh3.exe: the original's two stores were cross-jumped after allocation (item 97.3), and
  each copy's `mov ecx,[g_mapViews]` temp is a step of the item-96 pointer. What remains is one temp too many before the loop top (the
  `shl` of the stored global, rule 96.4); new[] or a size local remove it but raise EngAlloc's import pointer above sprintf's and
  GetPrivateProfileStringPtr's (item 87: the new candidate raises R of the if-block). Exact 111 -> 107 (st) / 105 (st + new[]), only the
  callee-saved choice left in the latter. Casts, `4u`, `sizeof`, loop forms, `n` locals: no change.
* CRadioMessageList::Update 0x4c8e10: sh3.exe's tail is two copies of `ShowRadioMessage(..); SetTimeCompr(1, 1.0f);` merged after the
  pushes (the `m_n04 == 1` arm jumps into the second copy's call); writing that copy in the arm (+ `continue`) reproduces the shape
  (exact 194 -> 210, 223 with the random value as a `double` local) but the function grows to 808 (778): the IsBefore inline's setl/test,
  the `fcomp [m_fRange]` compare and the 0x40 frame are still different.
* SelectAttackTarget 0x4c4490: `bearing = (float)(bearing * 0.017453292f);` fixes the second site (raw 23 -> 14); the first (the pos
  copy's vptr store sunk below two pushes) is open.
* Open with the measured forms in the tc2 scratch specs: MenuHorizListBox Action (default-then-override width forms change the size),
  MenuEditBox copy ctor 0x4d5880 (one temp more in sh3.exe between `len` and the m_100 copy), SetupShaders (the m_foam->m_14 temp),
  CGameSim::Message, CGame::Activate (item 96 phase), CSubTypeList::Fill, OnEvent, DrawPlayerName, LoadSalvos, IsNearShallows (a
  `double di` row local shares the i/j fild slot: 101 -> 108/125), CTerrainMaps/CTimer ctors (one store one slot off the inline rep stos),
  UpdateContact, ReportContact (slot map recorded), GetType, Gauss, CMineItem::Place (`(double)depthRange` 70 -> 63 raw), FindContactInSector
  (tail forms identical).

**scan_mecx after the pass:** 15 DIFF sites (TryPromote x2, CPageNetObject::Serialize, FillSailors, PageBarracks Message x3 / Action,
PageTorpedo Message x2, ExecuteCmd x2, CheckDamageStatus, CRadioMessageList::Update, FindContactInSector); Draw's and AddPlayerSubs' sites
are MATCH now. Only Update's is a merged tail (above); the others sit in functions with structural differences elsewhere.

**Literal COMDATs of code cl deletes (link task, PageAcademy):** cl emits an inline function's COMDAT, and its string literals, when a call
to it survives only in dead code (`if (0) f();`); a function never named, code after `return`, `if (0)` with a direct literal, an unused
`const char*` local emit nothing. Within one function the literal COMDATs are emitted in reverse order of first use in code (a call's
arguments are used right to left; `char sec[16]; sprintf(sec, "Mission")` uses "Mission" first). An inline defined in the TU is emitted at
its definition; one defined in the /Yu PCH joins the end-phase inlines (after `??1CLogbook`/`??_7CLogbook`, before `??_G`). Academy's
original `.rdata` "Month", "Year", "Mission" after `??_7CLogbook` (0x5237ac..) is reproduced by a PCH inline ReadMissionDate (PagesL_ext.h)
called under `if (0)` in ResetAlpha (FITTED); /OPT:REF drops its code, and fullcheck's span is unchanged (Academy still OK).

## 100. A DIFF's progress size is ours, not the original's: measure against the original extent first; named locals decide the remaining ties; a redundant test that cl keeps; an implicit-narrowing argument  -- SOLVED (cases) / MEASURED (tc3 pass)

**Measurement first (tool `re/experiments/tieclass/osize.py`, `tp.py` env `TP_SIZE`).** For a DIFF function, re/progress's `size`
is the size of *our* compiled function (sh3match binds by it), so tp.py's original window is our size: when the real sizes differ
the original listing is cut or padded, `raw` is meaningless and the scan ranks the function wrongly. `osize.py` prints, for every
non-MATCH function, the original extent (next annotated address minus int3/nop padding) where it differs from progress (117 of 172
after the tc2 pass); pass it as `TP_SIZE=n`. With the real window, CMenuInput::UpdateMouse (orig 204, progress 192) went from
"116 bytes" to 1 byte, MenuItem ctor (334/333) showed a missing memset, PageBarracks FindFreeSlot (174/176) was a block-order case.

**MATCHes (tc3 pass, sh3recheck 0 losses):**
* PageBarracks FindFreeSlot 0x419320: three plain tests inside `if (g_Crew[i].id == -1)` (`cat != 9 && cat != 10`, `cat == 9 && ..`,
  `cat == 10 && ..`, each `return i;`) instead of the nested if/else: sh3.exe places the cat == 9 block after the loop.
* MisContacts CContactsManager::UpdateContact 0x4b3710: no `old` local (`c->m_prevFlags` read at each use): one scratch temp fewer
  (item 96 phase from 0x4b3896).
* MisUnitsConfig OnUnitDestroyed 0x4bb740: no `platform` call-result local (tonnage read from the FindPlatform result directly): the
  named local raised tonnage above `cause` (item 87 via item 98's "a named local for a call result opens its own slot").
* MisCmd ReportContact 0x513ab0: `float hundreds = (int)(dist * 0.01f);`: a float local holding a converted int leaves only
  call-result temps, sh3.exe's slot packing.

**Closer (kept, still STUB):** UpdateMouse 0x4ca120 116 -> 1 (`dragging > 0 || .. || dragging`, FITTED: an equality first test lets
cl fold the trailing `|| dragging`, which sh3.exe keeps in bl (0x4ca198); 24 spellings of either test and goto/switch/helper forms
all fold; sh3.exe's `jne` with a kept second test has no form yet; the else arm stores m_dragging before m_dragY), MenuItem ctor
0x4cc920 113 -> 39 (the original size: `memset(m_anim, 0, sizeof(m_anim))` is sh3.exe's `lea edx / xor ecx / [edx], [edx+4]`; the
tint stores as a loop give sh3.exe's ID[1] placement), GetContactLabels 0x4a51f0 148 -> 114 (`GetSpeedClass(fabs(..), ..)`: the
implicit narrowing of an argument goes through sh3.exe's stack temp, item 97.1), PageCareerMenu Action 0x451a00 (MenuStr inline,
item 96.4), IsNearShallows 0x4bcbb0 (`double di = i;` row local, 101 -> 108/125), SelectAttackTarget 0x4c4490 (FITTED split bearing,
23 -> 14), CTerrainTypes::GetType 0x50b020 (`float kx` local, raw 18 -> 5), CRadioMessageList::Update 0x4c8e10 (798 of 799 bytes:
item 99's merged tail copy + `continue`, a float `r` compared with `<=` for `fcomp [esi+0x30]`, IsBefore's last test as
`if (..) return true; return false;` for `jl`; left: k in a stack slot, frame 0x40).

**Measured, open:** CreateMapViews (store-in-case + new[] gives the scratch registers but EngAlloc's import pointer above
sprintf/GPPSP; size locals, op new, nv locals: the same), CTimer ctor (fst/rep-stos order: casts, locals, memset spellings, loops,
helpers: identical), MenuEditBox copy ctor (`*m_text = 0` after the m_100 copy gives sh3.exe's registers but not its store
placement; 60 orders/forms), OnClick 0x4aa800 (every loop form rotates; `goto top` unrotated but aligned and threaded), Ease (sh3.exe
spills u2 into the tangent area: tan sizes, types, helpers, groupings: no spill), Center (sh3.exe consumes cx/cz on the x87 stack;
operand orders canonical), UpdateScroll (sh3.exe merges case 0's `mode = 1` into case 3's, ours the `pos = 0` pair), MenuCheckBox
ctor (last unrolled iteration's two stores sink: 120 statement orders), CMenuInput::Update (sh3.exe keeps 0.25f in edi and reloads
g_MenuInputLocked), and the helpers' lists in STATUS (DrawPlayerName needs ~1 more cam reference, Activate, OnEvent, UpdateButtons,
LoadSalvos, Attack, SetupShaders, Gauss, CTerrainMaps ctor, CGameSim::Message, SetBearing's extra fxch, FindContactInSector's
`found++` as load/inc/store).

**Apply to:** run `osize.py` before ranking DIFFs; for a ±0..4 byte case compare with `TP_SIZE`; then look for a named local that
sh3.exe does not have (or lacks) before trying orders.

## 101. A callee c2 already compiled is known to it: sh3.exe keeping a value in a callee-saved register across a call to a same-TU function means the callee was not in that object; .bss order is the names' hash order; the re-rank against the original extents  -- SOLVED (case) / MEASURED (tc4 pass)

**Unknown-callee lever (item 77 inverse; tools `re/experiments/tieclass/localcalls.py`: each DIFF's direct calls to same-object functions; `hidecallee.py TU.cpp ADDR ORIGSIZE`: each callee's definition removed in a copy, scored at the original size).** When a
function calls a function defined earlier in the same TU, c2 knows the callee's register use and keeps values in eax/ecx/edx across the
call. PageNavigationMap Draw 0x4739b0 keeps `m_overlay` in ecx across `call IsPeriscopeRaised` and caches the constant 1 in ebx;
sh3.exe holds the overlay in ebx (`mov ebx,[edi+0x114]` 0x473a57) and stores immediates. With IsPeriscopeRaised's definition removed
from a copy (the call goes to an external), Draw is **byte-identical** (229/229, 68/68 instructions). Address-taken, `__declspec(noinline)`,
`static` forms do not hide it. Since IsPeriscopeRaised (0x473850, uses eax only) is emitted before Draw, it cannot have been compiled in
the same object before Draw in the original: **0x473850 belongs to another object** (PageHelp.obj's tail, 0x473540-0x47384f, or its own
TU), a TU-boundary (link-level) finding, not applied. A scan of every DIFF function's direct calls to same-object functions, each callee
hidden in turn (64 + 28 functions): no other clean hit (HitCrew/GetSpecialType, FillGunLists/GetStartInfo and the gameinfo streams
change size because the hidden callee was also inlined at other sites).

**.bss order is the hash order of the names (sh3_bssorder.py), so a rename moves data.** The link agent's `g_pDeckGunTarget` for
MisSelection's 0x5547f4 ranks before g_pHighlighted and moved the five contact pointers by 4 bytes (8 MisSelection functions lost MATCH on
data relocations). `g_pDeckTarget` ranks between g_pAimedContact and g_pAAGunTarget: the shared declaration (Mission/GunTargets.h) uses it.

**Plain .rdata head + dead inline for literal order (recipe 99 applied, MenuCtlFactory):** `static const float s_btnStep = 1.2f; static
const char s_editCharset[] = "...";` make one plain `.rdata` section (1.2f, 4 bytes of alignment, the 117-byte charset: byte-identical to
0x526eb0..0x526f2c); an inline SetListBoxArrows defined before CreateMenuEditBox and called under `if (0)` there emits ar_rt/ar_lf before
Back_1. Every function's bytes unchanged.

**Re-rank (re/progress/sh3exe_diff_rank.md, `python re\experiments\tieclass\rank.py`):** 168 DIFFs measured at the original extent:
55 the same size, 113 a different size; raw positional byte diffs 122,994 -> 122,791 over the pass. 25 functions are within 24 bytes,
14 of them same-size register/scheduling ties (n 0-2). Cheapest: UpdateMouse 1, UpdateSlider 3, Gauss 3, MenuHorizListBox Action 4,
GetType 5, DrawSymbol/CreateMapViews/SetupShaders 6, CTerrainMaps ctor 7, CTimer ctor 8.

**Cases (helpers hA/hB and caller, measured):**
* NavMap GetContactLabels 0x4a51f0 114 -> 14 raw, the original size (583 -> 581; 208/214): the fourth SetMapLabel site written out (the
  invented forceinline helper's by-value `label` parameter, reassigned inside, did not coalesce with the caller's variable: a `mov ebp,esi`
  after FormatMapTime). Check invented inline helpers before item-96 searches.
* MapGrid DrawSubGrid 0x49b860 133 -> 30: sh3.exe stores the count into nx's argument slot (`mov [esp+0x20],ebp`): the source reuses the
  parameter (`nx = nx - 1 + padL + padR;`); then the best of 60 prologue statement orders. A permutation sweep of short prologues is cheap.
* SetBearing 0x4b6510: `double adj` gives the original 136 bytes and shape (raw 3) but qword constants where sh3.exe loads dwords: not kept.
* GetHeight 0x507f70: sh3.exe keeps h2/h3 on the x87 stack past their last use (item 32), frame 0x10; `double h2` + `(float)(..)*0.005f`
  reaches 315 = original size but 59/103 exact.
* PageTDC LoadSalvos 0x47fce0: without the FITTED `name` local the registers are sh3.exe's (186/193) but the name load and the key/list
  stores are scheduled differently (raw 47 vs 24): base kept.
* GetSelection 0x4181d0: sh3.exe caches the constant 3 in edx (two table stores + the loop bound), which pushes idx into esi; loop forms,
  `<= 2`, sizeof bounds: no caching.
* UpdateMouse (~55 more forms), DrawPlayerName (one cam dummy in the geom/names block flips esi/edi: still no neutral reference),
  Activate, GetType (~35 forms), SwapCrew (a pa pointer: 44 -> 47/54; b in ebx open), UpdateButtons (a switch caches 1 in eax but drops the
  0 compare), OnEvent, Attack (pure item-96 phase), FindContactInSector, PopOrder, CreateAirStrike, ReportContacts (the IsInTimeWindow
  inline of MisUnitsConfig.h), OnClick (an invented `Ends()` inline gives the unrotated loop, 89 bytes), MenuItem ctor (`int& st = m_state`
  25 bytes, FITTED, not kept): open, notes in this pass's STATUS entry.

**Apply to:** a DIFF whose sh3.exe code keeps a value in a callee-saved register across a call to a same-TU function where ours uses a
scratch register: hide the callee in a probe copy first; if that matches, the callee was in another object (report it to the link agent).

## 102. A function far shorter than its original whose sh3.exe code repeats a lookup per switch arm: the body is written in each arm and cl cross-jumps only the tails; scans for duplicated original code and for unknown callees  -- SOLVED (case) / MEASURED (tc5 pass)

**MATCH (PageMuseum LoadDescription 0x4676c0, 466 -> 566 = the original size, 170/170 instructions, sh3recheck 0 losses):** the
original's switch on m_category has, in every arm, its own copy of `ListItem(m_classes, m_classes->m_sel)` and of the two item
loads before one shared `GetDisplayName` / `strcmpi` / language switch / `CreateIniData` tail. Ours wrote the arms as tests that
set `cls` and `break` to one shared compare, so cl had one copy of everything (100 bytes short). Writing the whole body (compare,
language switch, ini load) in each of the four arms, exactly as the already matching FillClasses / SelectClass of the same TU do
it, lets cl compile four copies and cross-jump them down to the shared tail, leaving sh3.exe's per-arm heads (case 2 jumps into
case 0's second copy). Same behaviour; the per-arm bodies are compacted onto the old line count (no annotation or line moves).

**Rule.** When sh3.exe is clearly longer than ours and its extra code is a run of identical instructions ending in a jump to a
common block (a per-arm reload of the same item, a `ListItem` inline per case), the source repeated the statement block in each
arm; a shared tail written once is cross-jumped differently and never reaches the original size. Look at a matching sibling
function of the same TU first: it usually shows the author's form.

**Scan (`re/experiments/tieclass/dupscan.py [--tu SUBSTR]`):** for every DIFF at its original extent, the instructions covered by
repeated register-masked 6-grams in sh3.exe and in ours; functions where the original has more are leads. Top after the pass:
CNets::Load (orig +69 covered), AttachSlotModel (+42), BuildQualPage, PageLoadCareer FillList, DrawMuseum, PoolPageUp,
LoadTorpedo, ReadData (+30 each), AddContact, CSubTargeting::Init, FitCrewBar, ComputeLines (sh3.exe 20, ours 0). Checked by
hand, not yet a form: CNets::Load (the `(int)m_z` / `(int)m_x` conversions back to back in sh3.exe; reordering them is
canonicalised), FitCrewBar (register choice only), MenuProgressBar::Draw (moving the horizontal grey quad into each m_dir arm
overshoots: 1760 / 1710 of 1675).

**Unknown-callee scan extended (`re/experiments/tieclass/hidescan.py`, item 101's lever over every DIFF):** PCH users included
(the PCH is built from the project into the probe directory), every reference to a same-object function counts (call, tail jump,
address), each callee hidden in turn and every DIFF of the TU scored at its original extent. Only PageNavigationMap Draw /
IsPeriscopeRaised is byte-identical (item 101). PageUboat Message with MatchUboatName hidden reaches the original size (8288) and
raw 2776 -> 2071, but identical instructions drop 1762 -> 1743: positional only, not evidence. HitCrew / GetSpecialType,
FillGunLists / GetStartInfo and the gameinfo streams move because the hidden callee was also inlined elsewhere (as in item 101).

**Measured, open (forms in E:\SH3\build\tc5 specs, removed):**
* SetBearing 0x4b6510: sh3.exe's `fxch / fadd st(1) / ... / fstp st(0)` keeps adj (a branch-assigned phi) on the stack and
  overwrites aob, which only a `double adj` assigned in the arms reproduces (136 bytes, 41/44); every way of getting dword
  constants into it folds to qword literals (`(float)` casts, `(float)360.0`, comma, an inline returning float, a `?:` with
  float arms, which then pops adj with `faddp`), and double-parameter helpers, casts on the sum and a `double aob` give 132-134.
* GetHeight 0x507f70: sh3.exe also packs lat into z's dead argument slot; `double h2/h3` widen the arithmetic (309, 43/99);
  if/else, `?:`, a result local and an early h3 load do not keep h2/h3 on the stack.
* GetSelection 0x4181d0: the cached 3 (edx) is not a source constant form: `n` locals, `const`, initialisers through `n`,
  `officers[1]` / `crew[2]` as the bound (cl forwards the stored constant and still uses an immediate), own counters: unchanged.
* LoadSalvos 0x47fce0: two attractors only, base (scheduling right, name in eax) and no-name (registers right, the key zero
  stores before the pushes); 14 declaration orders and combined declarations land on one of the two.
* UpdateMouse 0x4ca120: any first test that cl reads as `!= 0` folds the trailing `|| dragging` (latches, nested ifs, member
  re-reads, `!!`, casts); `== true` keeps it but emits `cmp bl,1`.
* CTimer ctor 0x4024c0, Gauss 0x504800: Reset() inline/forceinline, frequency casts and store forms, all identical.
* ReportContacts / UpdateRadioReports: IsInTimeWindow header variants measured with a modified copy of MisUnitsConfig.h beside
  the probe (quoted includes look in the probe directory first; E:\SH3\build\tc5\hdrprobe.py): no-local, first/last order,
  merged tests, a copy pointer: none better than the current inline.
* MenuGroup::UpdateScroll 0x4d48f0: case 3 written `if (inside) { .. } else s->mode = 1;` gives the original size (380) and raw 58
  (exact 109/126; 96 case orders x arm forms searched) but places the `mode = 1` copy after the body where sh3.exe has it first;
  not kept (lead).
* SwapCrew 0x419420: pa/pb pointers and reusing the parameter b for the id (sh3.exe's ebx web) give 173 bytes, b still in esi.

**Emission order (link-level lead, not changed):** PageMuseum is 24/24 now, but ~CPageMuseum (0x468360) is deferred to the end
phase because the `delete m_scene` in it generates `??_GCMuseumScene` with IL right after the destructor (clemit explain:
"dtor CPageMuseum deferred (waits for ??_GCMuseumScene)"). sh3.exe has the destructor in place, so in the original the scalar
deleting destructor of CMuseumScene was generated before it. An `if (0) delete m_scene;` in the constructor puts the destructor in
place but defers the constructor; a `static inline` delete helper defined after the includes generates `??_GCMuseumScene` early but
waits for it itself, and the destructor waits for the helper (neither kept). fullcheck also counts the 31-byte `??_GCMuseumScene`
COMDAT in the object span (end 0x46868f vs 0x468670).

**Apply to:** a DIFF more than ~30 bytes shorter than its original: read the original for repeated heads before a shared block
and write the block per arm; run dupscan.py for leads.

## 103. Item 102 over the dupscan leads: most extra original code is register / reload shape, not per-arm bodies; a tail copy that cl duplicates only for a store order; emission order of two complete pages through no-code devices  -- SOLVED (cases) / MEASURED (tc6 pass)

**Applied (caller + helpers hA/hB, measured at the original extents, rank.py):** the item-102 shape (one body where sh3.exe has a
copy per arm) explained few of dupscan's leads; their repeated runs are mostly reloads (`mov edx,[esp+0x10]; mov edx,[edx+0xd8];
mov edx,[edx+0x83c]` per arm in AttachSlotModel: `this` spilled, item 88) or per-arm ftol/strcat copies that already exist in ours.
What moved them:
* **A local's scope and the TU's own inline wrapper** (PageUboat LoadTorpedo 0x45b2c0, exact 164 -> 253/305): `int old = -1` inside
  its `if` (sh3.exe keeps it in ebx; at function scope cl cached `&m_items` there instead) and the three sprintfs through the TU's
  `MenuString` inline as the matching sibling 0x45c9b0 does.
* **Per-arm format loads** (RadioReports SendContactReport 0x492a30, 963 -> 979 = the original size, exact 158 -> 287/304): each
  class arm `{ fmt = GetString(..); sprintf(line, fmt, ..); }` (sh3.exe's two sprintf heads joined at `call ebp`), the mission name
  re-read at its use as the sibling report does, and a small FITTED by-value inline `IsEnemySideI` (sh3.exe loads `c->m_side` into
  ecx before the first compare).
* **Grid stores through references** (Locations, the TU's own `CMineFields::Load` idiom `int &gy`): **CLocations::Load 0x50d420
  MATCH** (752 -> 759, `int &gx = loc->m_gridX; gx = ..; int &gy = ..`, FITTED: sh3.exe converts lat before long and reloads gridX
  for the key); CNets::Load 0x50c6c0 983 -> 1016 of 1015 (exact 146 -> 236), CMineFields::AddLine 794 -> 800 of 802.
* scene Answer 0x4da190 2476 -> 2508 of 2536 (case 2's error block once with one `return ret`; case 10 re-reads `Chunk()` after each
  call as sh3.exe does), CTerrain::Update 939 -> 968 (`CTerrainSector **s = m_sectors` in ebp), SunHalo Update 834 -> 836.

**A return tail that cl copies only for one store order (PageLayout Update47c670 0x47c670, 1083 -> 1113 = the original size, n 142
-> 2, raw 89):** sh3.exe gives the 0x403 branch of the inlined `ShowLayoutItem(m_174, ..)` its own copy of the caller's
`m_174 = 0; m_170 = g_MenuFocus_p3; return` (load of the focus first, then the two stores, epilogue, `ret`). Ours jumped to one
shared tail. Written `m_170 = (int)g_MenuFocus_p3; m_174 = 0;` (same behaviour: independent stores) cl duplicates the tail and the
whole function falls into place; left is a pure ebx/ebp swap of the loop counter and the cached zero (i/idx merged, an early
`int idx`: unchanged). When a DIFF is short by exactly one epilogue-ending tail, swap the order of the tail's statements.

**Emission order of complete pages (fullcheck 74 -> 76):**
* **PageMuseum** (24/24): (1) `delete m_scene` makes c1xx generate `??_GCMuseumScene` with IL right after the destructor, which
  then waits for it (end phase). An explicit `p->~CMuseumScene()` is no way out: cl compiles it through `??_G` too. The *qualified*
  call `if (CMuseumScene* p = m_scene) p->CMuseumScene::~CMuseumScene(), operator delete(p);` (FITTED) generates no `??_G` and is
  byte-identical (with `m_scene->CMuseumScene::~..` and `operator delete(m_scene)` cl reloads the member: +2 bytes; the local is
  needed). (2) The object span was 32 bytes long not because of `??_GCMuseumScene` (an external COMDAT fullcheck skips) but because
  of PagesI_ext.h's **`static inline` FindGameObjectI**, a local COMDAT (item 95): ResetAlpha now calls a TU-local non-static
  inline `FindGameObjectMU` (FITTED, on IsOrdMU's line). Code of all 24 functions unchanged.
* **PageMissionOrder** (13/13): sh3.exe has `??_G` after Action and AddOrdersLogEntry..Draw after it. The in-class `virtual
  ~CPageMissionOrder() {}` put `??_G` at the class; declared in the class and defined `inline` after Action, `??_G` waits for its IL
  (end phase); then AddOrdersLogEntry, DrawOrders, DrawObjectives, DrawObjectiveStates each call an empty inline `MO_Late()`
  declared at the top and defined on the TU's last line (FITTED, no code): they wait for its IL and follow `??_G` in order (DrawPage
  and Draw follow). Fewer calls (AddOrdersLogEntry alone, + DrawOrders, + DrawObjectiveStates, + DrawPage) leave `??_G` last.
  This is item 95's /Yu pattern without the PCH.

**Measured, open:**
* MenuGroup::UpdateScroll 0x4d48f0: the two attractors are robust. cl merges a tail only into the **fall-through predecessor** of
  the join: with case 3 `if (!inside) mode = 1; else {..}` the body's `pos = 0; mode = 0` tail falls through and case 0's `pos = 0`
  is merged (cl reorders the tail to `mode; pos`), with `if (inside) {..} else mode = 1;` the `mode = 1` copy is the fall-through
  block and case 0's `mode = 1` merges into it (380 bytes, raw 58). sh3.exe has case 0's `je` into case 3's `mode = 1` placed
  *before* the body, which neither layout gives: 36 case-0/2/3 form x tail-order combinations, 10 condition spellings (`!= false`,
  `== true`, `!!`, `(int)`, `== 0`..), 3 loop shapes (increments in the body, do/while, if-wrap) and 9 inner-if/break forms.
* PageBarracks PlaceSpecialists 0x429490 (807 of 837): sh3.exe places every "found" move block (crew[2..7], the three specialist
  moves) after the `ret` and does not cache -1 in the second part; a break + `if (i < 8)` test lowers n 78 -> 44 at the same size,
  inverted `slot != -1` tests 797 (worse).
* AttachSlotModel 0x406530: not item 102 (see above); hB/hA: FillGunLists, PageTransfer Message/FillFlotillas (writing start/end in
  the `if` as Message case 0004 does reproduces sh3.exe's test order: 957, a lead), CountCrewQualifications, ArrangeCrewForSide,
  MarkPromotions, CSubTargeting::Init, UpdateRadioReports, CRadioMessageList::Load, CheckSpeed, UpsampleHeights (integer moves for
  the ctrl copy), ComputeLines (register choice keeps the `cx +=` blocks apart), ReadData/ReadRaw, CTerrainSector ctor, DrawMuseum.
* **Header lead (not applied, shared scene.h):** CSceneSector's in-class ctor is called out of line in Answer; sh3.exe inlines it
  (`__forceinline` in a probe copy: 2476 -> 2472, exact 576 -> 581).

**Apply to:** a fully matching TU whose only fullcheck break is `??_G` before the late functions: define the destructor out of the
class body after the last in-place function, and give each late function a call of an empty inline defined at the end of the TU.

## 104. A function with a local static that has a destructor is always end phase: send everything sh3.exe emits after it there too, with a second sweep for a `??_G` between them; in-class virtuals of a vftable another object emits explain "callee after caller"  -- SOLVED (cases) / MEASURED (tc7 pass)

**A local static with a destructor defers its function.** `static sMaterial s_mat(..);` registers an atexit thunk (`_$E<n>`), which
c2 compiles after the end phase; the function that references it is deferred and comes out in end sweep 1 at its IL position.
Synthetic probes (`/O2 /Ob1 /MD`): deferred with dllimport, plain or virtual dtors, in a nested block, behind an inline accessor that
owns the static, with `/GX`, even with `/Og-`; a static whose class has no destructor stays in place. So when sh3.exe has such a
function in the middle of a TU (PeriscopeView DrawScale 0x4b1c20, PageRecognitionManual DrawScale 0x479bc0), every function the
original emits after it was an end-phase function as well.
* **PeriscopeView (fullcheck OK):** the seven functions between DrawScale and DrawZoom call an empty inline `PV_Late()` declared on a
  blank line above them and defined on the TU's last line (FITTED, no code): they defer and follow DrawScale in source order.
* **PageRecognitionManual (fullcheck OK): `??_G` between end-phase functions needs end sweep 2.** sh3.exe: DrawScale, ShowClass, the
  four unit walkers, `??_G`, Draw, StepClass, ShowContact, Message. (1) The dtor is declared in the class and defined `__forceinline`
  out of class after the walkers (plain `inline` is not inlined into `??_G`: 31 bytes plus a `??1`), calling `RM_Late()`, so `??_G`
  waits; (2) the walkers call `RM_Late()` (sweep 1, after DrawScale); (3) the last four call `RM_Late2()`, an empty inline that is
  itself deferred (`inline void RM_Late2() { RM_Late3(); } inline void RM_Late3() {}` on the last line): they wait for a function
  compiled at the end of sweep 1 and come out in sweep 2 behind `??_G`, which heads it. Without (3) `??_G` is last; without the dtor's
  call it is first.

**In-class virtuals and their callees on demand (NetSettings, link-level, not applied).** sh3.exe's 0x4093c0-0x40975f is CNetText::
Serialize, ReadInt, SerializeBytes, WriteByte, ReadByte, CNetSettings::Serialize, WriteString, ReadString: each noinline in-class
CNetStream helper right after its first caller, which no form of NetSettings.cpp gives. Written in-class in NetSettings.h, the two
Serialize virtuals are vftable-only inlines of Game.cpp (which emits both vftables through the inlined CNetSettings ctor), and
Game.obj emits them with their callees in exactly that order (only ReadString/WriteString swapped), every function byte-identical to
sh3.exe with `__forceinline` WriteByteI (WriteString 137/137, a STUB today). Game.cpp ends at 0x4093b1: the block is Game.obj's tail and
NetSettings.obj starts at 0x409760 (it then passes fullcheck with a non-static `NetCfg()`). Rule: a run in sh3.exe where each callee
follows its first caller is the on-demand emission of vftable-only in-class virtuals; look for the object that emits the vftables.

**Measured, open:** SoundSM (`??_G` after the register ctor needs the standalone CUboatStateAction ctor compiled before the register
ctor but `??_G` after it; five late-inline layouts), KeyCmd (Execute out of line after g_KeyCmdClass puts it after the class members;
SetName then needs the end phase, but KeyCmd's vftable must be emitted before LoadConfig while CreateInstance comes after Update),
PageLayout Update47c670 (a `char`/`short` counter gives sh3.exe's ebx/ebp but adds a down-counting memory IV).

**Apply to:** a TU whose only fullcheck break is a local-static function in place in sh3.exe (send the functions after it to the end
phase, with a deferred late inline for a second sweep), and any "callee after caller" run (find the vftable owner).

**Also (helper hA):** PageBarracks PlaceSpecialists 0x429490 **MATCH** (807 -> 837, 244/244): every move written as the matching
sibling MoveToOfficer 0x428290 does (`SCrewRec* crew = g_Crew; crew[i].id = -1; crew[slot] = crew[i]; crew[slot].id = K;`); the
src/dst pointer locals gave `add r,imm` where sh3.exe has `lea r,[r+g_Crew]`. PageTransfer FillFlotillas 0x466080 923 -> 960 of 951
(exact 70 -> 113/238): the end period index as `last`, start/end in the `if` as Message case 0004, the name loop's `!= -1` arm first.
scene.h's CSceneSector ctor `__forceinline` (FITTED; only scene.cpp uses it): Answer 2508 -> 2520 of 2536.

## 105. A frame-slot tie in a /Yu page reads the PCH's heap layout; a deferred operator delete moves every `??_G` into a later end sweep  -- SOLVED (cases) / MEASURED (tc8 pass)

**PCH-sensitive slot ties (NetSettings boundary, measured).** Item 104's in-class CNetText::Serialize in NetSettings.h gives
Game.obj the original 0x4093c0-0x40975f block, but PageNavalAcademy Message 0x466d20 and PageVideosettings Message 0x471cd0 (both
/Yu users) then lose MATCH: `float x, y; GetAbsPos(&x, &y)` swap slots (x at [esp+0x18] instead of 0x14; same weights, item 98
rule 5 "which slot lies lower"). Any PCH change flips them: an unused `inline void NS_Dummy() {}` in NetSettings.h alone flips
NavalAcademy, a body-less CNetText or an empty body still flips both, a typedef/declaration added on top does not restore them,
declaration order `float y, x` changes nothing. So the lower slot of two equal-weight objects follows c1xx's heap layout (pointer
order, as SimData's TMP-length thunk order, sh3match.make_workdir), and the PCH content (FITTED anyway, StdAfx.h) is part of it.
Kept form: both Serialize bodies defined `inline` out of class in **Game.cpp** (the vftable owner) after Activate, not in the
header: the PCH is unchanged, Game.obj emits the same eight functions (byte-identical, callee after caller, now after `??1CGame`),
and PageNetSession's direct calls bind to Game.obj's COMDATs (FITTED placement). Rule: before changing a header that a /Yu PCH
includes, recheck every PCH user; a flip of equal-weight slots there is heap luck, not a code lever.

**Deferred operator delete (SoundSM, fullcheck OK).** sh3.exe: `??4CEarthCoords`, register ctor, `??_GCUboatStateAction`, IsBaseFar,
Execute; ours had `??_G` first (end sweep 1 at its early list position). `??_G` calls `??3`, so a `??3` that waits for a function
compiled at the end of sweep 1 sends every `??_G` to sweep 2: `#define KERNEL_DEFER_OPERATORS` on line 1, the client operators of
EngOperators.h written after the class header, `operator delete(void *p) { EngFree(p); SS_Late2(); }` with `SS_Late2() {
SS_Late3(); }` deferred on the last line (FITTED, no code: `??3` stays the 6-byte EngFree jump, three unreferenced 1-byte COMDATs).
IsBaseFar/Execute need no late call; the operators defined at the TU end are worse (`??_G` after Execute); the in-class
CUboatStateAction ctor is worse (`??4` after the register ctor).

**Also:** GameInfoSensor's two `static inline` helpers (FindNetObject, TargetRange) made non-static (FITTED, item 95): span
0x501736 -> 0x5016e6 (inside 0x5016f0); its order still breaks on the TObjectCreator members at the head (cl-emission-order.md
"Template members", open). PageLayout (helper hA) put in address order with item 104's pattern (PL_Late / forceinline dtor under
`??_G` / PL_Late2): 7 -> 0 order breaks, every function byte-identical (still 3 DIFFs).

**Apply to:** a TU whose only order break is a `??_G` that must follow a deferred function it does not call: defer `??3`.

## 106. The creator members at the head of a MessageNet TU are not an early creator vftable: explicit specialisations reach the .text order but invert the .rdata order; KeyCmd's IsKindOf needs a compiled-but-unemitted vftable user  -- MEASURED (tc9 pass)

**Probes** (new `re/experiments/tieclass/ordprobe.py`: copies of the real TU, PCH users too, object COMDAT order mapped to the
original addresses). GameInfoSensor (6 order breaks), SaveMsgs (8 in the probe, 9 in place), KeyCmd (4).
* **Template members never move by themselves:** `template class TObjectCreator<..>;` before or after the s_creator
  definition, explicit instantiation of GetCreator/GetName, an explicit specialisation of the creator ctor (plain or `inline`)
  alone, or of GetCreator/GetName alone (plain or `inline`): GetCreator/GetName stay after all TU text. The specialised ctor
  itself is compiled at its definition (a standalone COMDAT, like a runtime class ctor used by a dynamic initializer), but the
  vftable-only members follow the vftable emission only when they are non-template functions.
* **Ctor + GetCreator + GetName specialised** (before the s_creator definition) gives sh3.exe's head exactly: GameInfoSensor
  `GetClassID, GetClassID, GetCreator, GetName, Init`; SaveMsgs the three pairs at 0x495200-0x495250. With the rest of the
  device set (GameInfoSensor: the client operators defined after the header, item 104 late calls in ctorL..Attach, `GIS_Late2`
  for Serialize: 6 -> 2 breaks, left ??_G TObjectCreator before the adjustor thunks and ??_GCGameInfoMonitoringSensors after
  AttachToTarget; SaveMsgs: the default ctors defined after the bool ctors, Serialize on a three-level late chain for end sweep 3,
  `SM_Late2` in TSaveMsg's and the creators' operator delete: 9 -> 1 break, every function byte-identical, 55/55) the .text order
  is almost sh3.exe's. **Not kept: it is the wrong mechanism.** The .rdata of sh3.exe has the creator vftables late: SaveMsgs
  `??_7TObjectCreator<..>` at 0x526b68/80/98, after the TSaveMsg vftables; GameInfoSensor's at 0x52ff70 after CGameInfoTorpedo
  0x52ff00 and CGameInfoMonitoringSensors 0x52ff38 (s_creator's vptr in .data 0x541c70). The specialised ctor emits them first
  (vftable order = first compiled user). So in the original GetCreator/GetName were compiled at the head **without** the creator
  vftable being emitted there, and no direct reference to them exists (their only dword references are the vftable slots).
  The hypothesis "an in-class creator ctor (or a specialisation) emitted at its header position" is refuted by the data order.
* SaveMsgs' last break (in place: TSaveMsg thunks C, E, D; sh3.exe E, D, C; the probe copy gives D, C, E) did not move with 31
  in-place perturbations (pads, structs, renamed late inlines, member order, top-of-file declarations): it depends on the
  compile path, not on TU text near it. Synthetic probes (scratch, removed): plain template instances emit each
  thunk right after its ctor; the grouped thunks are specific to the CMessage chain.

**KeyCmd (measured, not kept).** sh3.exe: GetClassID/IsKindOf (KeyCmdClass), Execute, SetName, IsKindOf, LoadConfig, Update,
CreateInstance, ~KeyCmd, `??_G`; .rdata: `??_7KeyCmdClass` 0x5329e8, KeyCmd.h's __FILE__ 0x532a10, `??_7KeyCmd` 0x532a68,
LoadConfig's literals, then the "KeyCmd" name literal 0x532b14 (referenced only by the dynamic initializer). Non-PCH forms:
Execute out of line after g_KeyCmdClass + Matches after Update + the client operators written after the header
(KERNEL_DEFER_OPERATORS) gives SetName, LoadConfig, Update in sh3.exe's places (2 breaks); `operator new(size, file, line)`
calling a two-level late inline moves CreateInstance after Update (only CreateInstance uses the scalar placement new) but then
CreateInstance is the first KeyCmd vftable user: IsKindOf follows it and `??_7KeyCmd` moves after LoadConfig's literals. No
form compiles another vftable user between SetName and LoadConfig: the ctor out of class `inline` (with or without a late call),
`__forceinline`, an in-class late call: none gives a standalone `??0KeyCmd`. The deferred global `??3` (item 105) cannot be used:
SetName, ~KeyCommand and LoadConfig's `delete[]` share it. ~KeyCmd as a plain function at the TU end fixes the `??_G`/~KeyCmd
pair but becomes the vftable user (LoadConfig then after `??_G`). Lead: sh3.exe's name literal after LoadConfig's says the
runtime class ctor was not compiled standalone at the head (ours is, `??0KeyCmdClass`, for the dynamic initializer): its
vftable came from the implicit `~KeyCmdClass` of the atexit thunk. The same holds for the creators: whatever compiles the
vftable-only members at their class position without a vftable user is the missing rule (both cases, open).

**Apply to:** nothing yet; before using an emission-order device that changes which function first references a vftable,
compare the .rdata order with sh3.exe's (the object's section-table order vs. the vptr stores of the original ctors).

## 107. Members compiled at their class while the vftable comes later are directly referenced, not vftable-only: c2 compiles an inline at its IL position only when a function or initializer references it; template members need an explicit specialisation for that position; a runtime-class name passed by the global moves its literal to the dynamic initializer  -- SOLVED (rule) / MEASURED (vftorder pass, real TUs in probe copies)

**Rule (probes re/experiments/vftorder, cl-emission-order.md "Direct references, not the vftable").** An inline function (in-class
member, out-of-class `inline`, explicit specialisation) is compiled at its IL position only if some function or initializer of the
TU references it directly: any function, earlier or later, a dynamic initializer, a dead or inlined call, a call through a named
object (`g_obj.f()`, devirtualised). Referenced only by vftable slots it is compiled on demand right after the first compiled user
of the vftable, also in the end phase when that user is deferred, so vftable-only members and their .rdata vftable always move
together. Template members have their IL at the TU end whatever references them (explicit instantiation, sizeof, `new`, locals,
pragmas, dllimport/dllexport: no effect); an explicit specialisation has its IL at its definition and needs the direct reference too
(a specialisation alone, `inline` or not, follows the vftable). Ruled out: late or out-of-line ctors/dtors, implicit members, a late
static object, a deferred vftable user, `__declspec(novtable)`, a pure-virtual base.

**The creators (FITTED device, measured, not applied).** Before (or where sh3.exe has the pair) the s_creator definitions:
`namespace MsgNet { template <> inline IObjectCreator *TObjectCreator<C, ID>::GetCreator() { return &C::s_creator; }
template <> inline char const *TObjectCreator<C, ID>::GetName() { return "C"; } }` and one direct reference, e.g. a dead
`C::s_creator.GetCreator(); C::s_creator.GetName();` in an existing function (SaveMsgs' SaveMessages: all 102 functions
byte-identical) or in an unreferenced function (an extra COMDAT that /OPT:REF drops). The creator vftables stay where their template
ctor puts them (late, as in sh3.exe). GetName should return the literal itself: a GetName that calls `C::GetStaticName()` makes that
static inline directly referenced, compiled at its own class, and its literal comes before every vftable.
* SaveMsgs: 8 -> 5 breaks (head pairs 0x495200-0x495250), names first in .rdata (sh3.exe 0x52699c..). Left: Serialize x3 and the
  `??_G`/ctor ranks (tc9's late devices), and the .rdata order of the template vftables (sh3.exe TSaveMsg x3, creators x3,
  TSaveNetMsg x3; ours per message, the in-class `static TObjectCreator<..> s_creator` instantiates each creator right after its
  base). The TSaveMsg thunks are E, D, C (= sh3.exe) in both probe copies; in place not re-measured (heap tie, item 106).
* GameInfoSensor: head `GetClassID, GetClassID, GetCreator, GetName, Init` (= sh3.exe); breaks stay 6 (CreateObject, `??_G
  TObjectCreator` and the four item 105 ones); .rdata with the runtime-class change below = sh3.exe's up to the creator vftable vs the
  header `__FILE__` (follows the `??_G TObjectCreator` break).
* MisNet: 46 -> 33 breaks, all 15 pairs at 0x4c48d0-0x4c4aa0, names before the TMisNetMsg vftables (sh3.exe 0x52abxx; its 0x6f
  vftables at 0x52a0d8 are another object's COMDAT copies).
* NetSession: the specialisations right before GetInterface (after CListBinder's ctor): 9 -> 7, `CListBinder ctor, GetClassID,
  IsKindOf, GetCreator, GetName, GetInterface` = sh3.exe 0x482460-0x482560, .rdata CListBinder then the name (= sh3.exe 0x5252c8,
  0x525300). NetSync: after Clear: 9 -> 8, `Refresh..Clear, GetCreator, GetName` = sh3.exe 0x485420-0x485620; GetID/GetInterface/
  GetObjectType/CreateObject still elsewhere (moving the CPNSTextMessage class after Clear moves only its own members).

**Runtime-class names (KeyCmd, GameInfoSensor; natural).** sh3.exe has the runtime class's vftable first and its name literal after
every TU literal (KeyCmd "KeyCmd" 0x532b14 after LoadConfig's; GameInfoSensor "GameInfoTorpedo" 0x52ffd4 after the header `__FILE__`).
An in-class `XClass() : sRuntimeClass("XName", ..)` emits both together at the head (standalone ctor). A ctor that takes the name,
`XClass(char *name) : sRuntimeClass(name, ..)` with `XClass g_XClass("XName");`, keeps the vftable at the head and moves the literal
to the dynamic initializer: KeyCmd's and GameInfoSensor's .rdata then match (rprobe spec_keycmd.py, spec_gameinfosensor.py; code
identical but `__LINE__` of the shifted copy). Not applied: DECLARE_INOUTCMD_CLASS is shared by every sh3commands handler (check
each TU's .rdata before changing it); KeyCmd's 4 .text breaks are item 104's open case.

**Apply to:** a TU whose sh3.exe order has vftable-only-looking members ahead of their vftable or literal: find the direct reference
(and for template members an explicit specialisation at that position); a runtime-class name literal after the TU's literals: pass
the name from the global's definition.

## 108. Late inlines sort the end phase into sweeps by chain depth; a class `operator delete` with a late call sends its `??_G` behind every other end-phase function; specialising a template's `operator delete` / `CreateObject` moves their `??_G` / slot out of the template-at-TU-end block  -- SOLVED (GameInfoSensor, fullcheck OK) / MEASURED (KeyCmd 4 -> 1, SaveMsgs in place 1 heap tie; ord10 pass)

**GameInfoSensor (applied, 36/36, fullcheck OK; every function byte-identical, .rdata = sh3.exe's).** sh3.exe: the two runtime-class
GetClassIDs, GetCreator, GetName, Init .. MS Action, then `??_G TObjectCreator`, the two adjustor thunks, Clone T, Clone MS,
CreateInstance MS, then ctor(list) .. AttachToTarget, `??_G MS`, CreateObject, CreateInstance T, `??_G T`, Serialize. Devices (all
FITTED, no code; game/GameInfoSensor.cpp lines 1-7 and the header's former blank lines 34-40 behind the opt-in `GIS_EMIT_ORDER`):
* Item 107's head: GetCreator/GetName explicit specialisations before the s_creator definition (GetName returns the literal) and a
  dead `s_creator.GetCreator/**/(); s_creator.GetName/**/();` in Init. The runtime-class names as a **default argument**
  (`CGameInfoTorpedoClass(char *name = "GameInfoTorpedo")`): evaluated in the dynamic initializer, so both literals follow the TU's
  literals as in sh3.exe (natural; no header opt-in needed, no other TU constructs these classes).
* `KERNEL_DEFER_OPERATORS` with EngOperators.h included right after GameInfoSensor.h (the placement new declared dllimport first).
* `template <> TObjectCreator<..>::operator delete` specialised (body as IMessageNet.h): `??_G TObjectCreator` leaves the
  template-member block at the TU end and heads the block after MS Action. `template <> ..::CreateObject` specialised with the
  header's literal file/line (`new("../MessageNet/IMessageNet.h", 285)`, same COMDAT literal): CreateObject then sorts after `??_G MS`.
* Late calls (item 104) by depth: `GIS_Late()` in ctor(list), ctor(bool), the dtor, Insert, Action, AttachToTarget, Clone MS and
  CreateInstance MS (end sweep 1); `GIS_Late2()` (two levels) in `~CGameInfoMonitoringSensors` (sweep 2: `??_G MS` heads it);
  `GIS_M2()` (three levels) in CreateInstance T, in a class `operator delete` of CGameInfoTorpedo (`static void operator
  delete(void *p) { EngFree(p); GIS_M2(); }`, inlined into `??_G T` as the global one was) and in Serialize (sweep 3, in that order).
  The late inlines are defined on the line after Serialize.
* sh3match binds a function by the first source line with `Name(` (function_lines): the specialisations at the top would steal the
  annotations of GetCreator/GetName/CreateObject at the end of the file (0x500c20 bound to GetRuntimeClass MS). Writing
  `GetCreator/**/(` keeps the annotated binding.

**Rules measured (probe copies, rprobe.py).** (1) An end-phase function with a k-level late chain comes out in end sweep k; within a
sweep the order is fixed by the list (CreateObject and CreateInstance T precede `??_G MS` in any sweep they share: no dead
reference, no direct reference from a later function, no out-of-class or `__forceinline` dtor at lines 185/281 moved it), so
the lever is to give the functions sh3.exe emits later a deeper chain. (2) A class `operator delete` with a late call defers the
class's `??_G` by the chain depth (also KeyCmd); a late call in the destructor body does the same for an inlined dtor. (3) The
position of the global `operator delete` definition does not matter (cl does not wait for it). (4) An explicit specialisation of
a template's `operator delete` moves `??_G` of that instance out of the TU-end block (GameInfoSensor; in SaveMsgs it moves the three
creator `??_G`s before the TSaveMsg thunks, wherever the specialisation stands).

**KeyCmd (probe, not applied: 4 -> 1).** On tc9's non-PCH form (Execute out of line after g_KeyCmdClass, Matches after Update, the
client operators after the header) and item 107's name-taking runtime-class ctor: IsKindOf and the ctor defined out of class
`inline` after `~KeyCmd` in KeyCmd.h, each calling an empty `KC_Late()` defined at the TU end, plus a dead `if (0) {
KeyCmd::IsKindOf(0); new KeyCmd(0); }` in LoadConfig's loop put SetName, IsKindOf, LoadConfig, Update in sh3.exe's places and
`??_7KeyCmd` between KeyCmd.h's `__FILE__` and LoadConfig's literals (= sh3.exe .rdata; the unreferenced standalone `??0KeyCmd` is
the compiled-but-dropped vftable user of item 106). A 2-level late call in the scalar placement `new` (CreateInstance) and a
4-level one in a class `operator delete` of KeyCmd give `CreateInstance, ??_G`; left: `~KeyCmd` is compiled on demand right
after `??_G` (sh3.exe: before it). A plain `~KeyCmd` at the TU end comes before CreateInstance and defers LoadConfig to the end
(cause unknown); a dead `~KeyCmd` reference in the late chain does nothing. Generators: re/experiments/vftorder/mk_kc.py,
spec_kc_m.py (env KCV).

**SaveMsgs (in place, not applied).** Item 107's specialisations + Serialize on a 3-level chain + the default ctors defined after
the bool ctors + the creators' `operator delete` specialised: 55/55, order breaks 2 in place (0x495630, 0x495610): the TSaveMsg
thunks come C, E, D (sh3.exe E, D, C; probe copies D, C, E: heap tie, item 106) and the three creator `??_G` precede the thunks
(sh3.exe: after `??_G TSaveMsg<0x1eb4>`; a 1-level late call interleaves them per message, 2 levels sends them after
CreateObject). Generator: re/experiments/vftorder/mk_sm.py.

**Apply to:** a TU whose end phase must follow sh3.exe's order: assign each late function a chain depth by its sh3.exe rank
(item 104), defer `??_G`s through a class `operator delete`, and specialise a template's `operator delete`/members when their
`??_G`/slot sit in the template block at the TU end.

## 109. KeyCmd and SaveMsgs pass fullcheck: a dead direct reference in an unreferenced function compiles an inline at its IL position without deferring a caller; a caller waits for a deferred callee it references; the default ctors' thunks follow the late chain; sh3match binds byte-identical thunks in annotation-line order; a pointer-ordered thunk tie fitted by unused declarations  -- SOLVED (KeyCmd, SaveMsgs: fullcheck OK) / MEASURED (NetSync; ord11 pass)

**KeyCmd (applied; 12/12, order 4 -> 0 in place, .rdata = sh3.exe's).** Item 108's form left `~KeyCmd` compiled on demand right after
`??_G` (sh3.exe: before it). Measured (rprobe copies, re/experiments/vftorder/mk_kc.py + a spec of extra edits):
* A dead direct reference `((KeyCmd *)0)->KeyCmd::~KeyCmd()` in LoadConfig makes `~KeyCmd` a directly referenced inline (compiled at
  its IL position; with a k-level late call it is deferred to end sweep k) but **LoadConfig then waits behind it** (a caller is
  compiled after a deferred callee it references): break at LoadConfig (probably also why item 108's plain `~KeyCmd` at the TU
  end deferred LoadConfig; not verified).
* The same reference in an **unreferenced plain function** at the TU end (`void KC_Ref() { if (0) ((KeyCmd *)0)->KeyCmd::~KeyCmd/**/(); }`,
  an extra COMDAT /OPT:REF drops) has no caller to defer: with `~KeyCmd` on a 3-level chain, CreateInstance's scalar placement new on
  a 1-level one and the class `operator delete` on a 2-level one the order is sh3.exe's (0 breaks; grid of the three depths: new 1
  with dtor 3-4 and delete 2-4, or new 2 with dtor 4, pass; dtor depth 1-2 never does). A user-declared `~KeyCmdClass()` holding the
  reference also orders it but changes `_$E2` and `~KeyCmdClass` (rejected); a dynamic initializer holding it adds `_$E4` (rejected).
* Applied in place (sh3commands/InOutCmd/KeyCmd.cpp/.h, re/experiments/vftorder/mk_kc_apply.py: whole-line replacements, line counts
  and the `__LINE__` lines 36/42/50 unchanged): the runtime-class name passed by `g_KeyCmdClass("KeyCmd")` through the new
  SH3Commands.h opt-in `INOUTCMD_CLASS_NAME_ARG` (the DECLARE_INOUTCMD_CLASS ctor via `INOUTCMD_CLASS_CTOR(Cmd)`; the six directive
  lines replace the header's blank line 49 and comment lines 50-54), KERNEL_DEFER_OPERATORS with the client operators after
  KeyCmd.h, Execute out of class after the global, Matches defined at the end, IsKindOf and the ctor out of class `inline` after
  `~KeyCmd`, the dead `if (0) { KeyCmd::IsKindOf/**/(0); new KeyCmd(0); }`, the late chains and KC_Ref. All FITTED, no code (objcmp:
  every function byte-identical; full sh3recheck 0 losses).

**SaveMsgs (applied; 55/55, order 8 -> 0 in place).** re/experiments/vftorder/mk_sm2.py on mk_sm.py (item 107's specialisations + dead
references, the creators' `operator delete` specialised): a depth ladder found by grid (336 variants, rprobe): TSaveMsg's `operator
delete` 2 levels (the TSaveNetMsg/TSaveMsg `??_G` pairs), the creators' specialised `operator delete` 3 (their `??_G` right after
`??_G TSaveMsg<0x1eb4>`), the three bool ctors 4 and the **two inline default ctors 4 too** (with only the bool ctors late, the default
ctors, compiled earlier, emit the CSave vftables and their `??_E` thunks land before the creators' `??_G`), Serialize 5. Then only the
TSaveMsg adjustor-thunk tie is left (item 106):
* **sh3match cannot tell the three thunks apart** (each jumps to its class's unbound `??_E`): it binds them to the annotations in
  annotation-line order, so the annotation order must equal the emission order (sh3.exe: 0x495610 jmp 0x4958c0 = TSaveMsg<0x1eb4>,
  0x495620 = <0x1eb3>, 0x495630 = <0x1eb2>, emitted E, D, C). The old lines 293-298 listed 630, 610, 620 = the old in-place emission
  C, E, D; they now list 610, 620, 630 (same six lines, contents permuted; every other annotation line unchanged).
* **The in-place tie is pointer order**: chain-name lengths, a long macro body and up to ~160 extra unused declarations leave it at E, C,
  D (or flip it among C,E,D / D,E,C); probe copies at another path give other orders. sh3.exe's E, D, C appears in place only in narrow
  windows of extra unused declarations: 177-184 literal ones, or 16-17 invocations of a 10-declaration macro + 8..5 literal ones
  (168-175, contiguous). Applied: `#define SM_HEAP_PAD(n)` (10 unused `inline void n##k();`) on the former blank line 81, 17
  invocations on the "message layers" comment line, 2 literal `Lpad_` declarations (172, the window's centre). The tie is the same
  for sh3match's work-dir object path and other `/Fo` paths (TMP is cltmp's fixed length). FITTED, no code; fragile by nature: any
  change to the TU or its headers can move the window (fullcheck will show it; rescan with mk_sm2.py's `mpad`/`pad` in place).

**NetSync (measured, not applied; 9 -> 7 breaks in copies).** sh3.exe: Refresh..Clear, GetCreator, GetName, GetID, GetInterface,
GetObjectType (CPNSTextMessage), CreateObject, `??_E` CPNS, WriteBytes, `??_G` CPNS, ctor, `??_E` page, dtor .. IsOutOfRangeB, then
`??_G` creator, Serialize(SIDNet), `??_G` page, Message, Action, RemoveLine, HandleMessage, ReadStr, Serialize CPNS; .rdata INetTextSink,
CPNS x2, creator, page x5.
* The creator's ctor specialised with GetCreator/GetName (class + s_creator after Clear) gives sh3.exe's .rdata (here the creator
  vftable does precede the page's, unlike SaveMsgs/GameInfoSensor).
* A user-declared `INetTextSink() {}` (PageNetSync.h) compiles the page ctor in place after CreateObject (the implicit interface ctor
  deferred it, item "InOutCmd and MisSelection").
* Left: the CNetStream helpers Serialize(SIDNet)/ReadStr/WriteBytes (directly referenced in-class members of the shared NetStream.h:
  IL at the header, so compiled first; sh3.exe has them mid-TU/late), GetID/GetInterface (in-class in the shared PageNetSync.h, IL
  before Refresh once referenced), and both adjustor thunks (ours in the TU-end block; sh3.exe right after the vftable's first user).
  Leads: an opt-in body macro in NetStream.h (`NETSTREAM_OOL({...})`, bodies as macro arguments: no top-level commas) so the TU defines
  the three helpers out of class at sh3.exe's positions; the thunk rule (synthetic: plain template instances emit each thunk right
  after its ctor; the non-template classes here do not). Probe helpers for header chains: hchain-style copies with absolute includes
  (scratch, see the sh3commands/Menu/Pages TU maps).

**Apply to:** a TU whose order needs an inline compiled at its IL position without moving its callers: put the dead direct reference in
an unreferenced plain function; a ladder of late depths for template-block `??_G`s, ctors and their thunks; for byte-identical generated
functions (thunks) order their annotations as the emission order; pointer ties: scan unused declarations in place (last resort, FITTED).

## 110. PageNetSync and PageNetSession pass fullcheck: a TU-specific PCH makes the header inlines end-phase so the adjustor thunks follow their users; header opt-ins that only declare a member let the TU define it at sh3.exe's position; a later definition point (not a deeper chain) orders a callee among `??_G`s; sh3.exe's ICF folds name which twin was emitted  -- SOLVED (PageNetSync, PageNetSession: order 0 in place) / MEASURED (MisNet; ord12 pass)

**PageNetSync (applied; 35/35, order 9 -> 0 in place, .rdata = sh3.exe's order).** Generator re/experiments/vftorder/mk_nsy_apply.py on
mk_nsy.py (probe nsy_probe.py = rprobe.py with the TU's PCH; spec_nsy.py), headers mk_nsy_hdr.py:
* **The TU's own PCH** (build.json `tu_options` `"Pages/PageNetSync.cpp": {"pch": {"header": "PageNetSync_ext.h", "source":
  "Pages/PageNetSync_pch.cpp"}}`; the new PCH source holds `<math.h>` + PageNetSync_ext.h, the TU's own first includes; the TU text is
  unchanged up to that include). The header inlines get their IL at the TU end: their users are end-phase and both adjustor thunks come
  right after their vftables' first users (CreateObject -> 0x4856a0, the page ctor -> 0x4857e0), as in sh3.exe. Every function
  byte-identical to the non-PCH compile; the object only loses unreferenced STL COMDATs (and their import references: none of them is a
  phantom of this member). A PCH source is a TU of its own for buildtus/sh3recheck (0 functions, like Pages/StdAfx.cpp).
* **Shared-header opt-ins that only declare.** `NETSTREAM_OOL(body)` (NetStream.h: Serialize(SIDNet*) and ReadStr) and
  `PAGENETSYNC_OOL(body)` (PageNetSync.h: GetInterface, GetID) default to `body`; the PCH source defines both as `;`, so for this TU the
  in-class bodies become declarations and the TU defines them `inline` with the same bodies where sh3.exe has them: GetID/GetInterface on
  line 79 after the GetCreator/GetName specialisations (dead references in the unreferenced NSY_Ref), Serialize(SIDNet*) on line 90 (before
  the page ctor) with a 2-level late call, ReadStr on line 374 with a 2-level call. Comment lines were merged so that `#ifndef/#define/
  #endif` fit without changing either header's line count; every other includer preprocesses to the same tokens (full sh3recheck: 0
  changes outside the TU, SaveMsgs' heap tie included).
* **A definition point orders a sweep, not only the depth**: with Serialize(SIDNet*) on a 1-level chain it comes before `??_G` creator
  (end of sweep 1), with 2 levels after `??_G` page if defined at line 233; defined on line 90 (before the page ctor, the page vftable's
  first user) with 2 levels it lands between `??_G` creator and `??_G` page (lines 102-229 with 2 levels: after `??_G` page). So inside
  an end sweep the order follows the IL position, and the `??_G`s seem to sort near their vftable's first user (not verified further).
* CPNSTextMessage::GetObjectType declared in class and defined on line 79 with a dead direct reference: compiled at that IL position after
  GetInterface (sh3.exe 0x485650); the in-class ctor still compiles standalone at the class and emits the CPNS vftables first, so .rdata
  is INetTextSink, CPNS x2, "CPNSTextMessage", creator, page x5 = sh3.exe. (The ctor out of class instead puts the literal before the CPNS
  vftables.) Without a direct reference an out-of-class vftable-only inline defined after its vftable is never compiled (undefined).
* Late depths: ResetAlpha, IsOutOfRangeA/B 1; Message, Action, RemoveLine, HandleMessage 2 (behind `??_G` page); Serialize CPNS none.
* sh3match binds the byte-identical GetCreator/GetName (`mov eax, imm32; ret`, no line of their own) in annotation-line order: lines
  80/81 swapped to the emission order (GetCreator first).

**PageNetSession (applied; 61/61, order 2 -> 0 in place).** mk_ns2_apply.py: the `PAGENETSESSION_EMIT_ORDER` opt-in (ord11's inactive
definitions + PageNetSession.h's CNetPageObject part) fixes 0x482460. The 0x482d70 "tie" was a binding: sh3.exe's CGameSettingsMessage
and TNetSessSend vftables share one last slot 0x482f00 (`sub ecx,4; jmp 0x4832b0`), i.e. the two classes' `??_G` and thunks are ICF
twins. Ours emits TNetSessSend's thunk after its standalone ctor (before ~TNetSessSend, where sh3.exe has no room for it) and
CGameSettingsMessage's right after CGameSettingsMessage(bool) (= 0x482f00's position). (1) The user-declared `virtual
~CGameSettingsMessage() {}` stored CGameSettingsMessage's vptrs in its `??_G`, so the two `??_G`s could not fold as sh3.exe's did: the
destructor is implicit now (only that unbound `??_G` changes, to TNetSessSend's bytes; every other function identical up to local labels;
199 undefined symbols, 85 imports as before). (2) A comment hint `??_ECGameSettingsMessage(` on SendSettings' line gives the
CGameSettingsMessage thunk a function_lines line below the 0x482f00 annotation, so sh3match binds that twin. Non-PCH kept.

**Apply to:** a /Yu-looking TU whose PCH clashes with the project's: give it its own PCH through tu_options; members of a shared
header needed at another position: an opt-in macro that turns the body into a declaration for that TU only; byte-identical twins that
sh3.exe ICF-folded: the survivor's position says which twin to bind (and the source must make the twins identical).

**MisNet (helper hM, applied; 260/260; report breaks 18 -> 17, fullcheck range 13 -> 11; still fails).** Measured in place against the
new NetStream.h (that header change reordered MisNet's pointer-ordered TMisNetMsg thunks: the old thunk annotation table then bound the
wrong byte-identical thunks while still reporting MATCH). Applied (re/experiments/vftorder/mn2_gen.py `twins,thunkann=7c+70+76+78+7d+77+
73+7a+75+7b+79+6f+71+72+74`): `MN_L1()` in the four ICF twins of CCreate3DInstMsg::Serialize and `MN_L2()` in CWPReachedMsg::Serialize
(the twins sh3match binds were compiled in place ahead of the `??_G TMisNetMsg` block: 0x4c4d90 fixed), and the 15 thunk annotation lines
126-140 permuted to the in-place emission order (each names its jmp target; sh3.exe's order by id 77,71,70,7c,72,7b,78,7d,76,79,75,74,7a,73,
read by mn2_thunks.py). Left: the 14-thunk pointer-ordered batch (pads after the includes never move it; pads before them give a random
order per count, best 4 breaks in 60 values: no scan window like SaveMsgs'), the creators' `??_G` block (depth 0 interleaves, depth 1 sends
it behind the thunks; `TMisNetMsg<ID>::operator delete` cannot be specialised: C2908, a MisNet.h opt-in is the lever), the CUpdateLogicMsg
ctor (MisNet.h's in-class default ctors: header opt-in), GetInterface (would need its body below the Inits), GetPhysicalDest (sh3match
cannot tell TNetMessage instances apart: a binder rule is the lever).

## 111. A page whose ??_E thunks follow a mid-TU function: the destructor out of class and in place is the vftable's first user, everything after it end-phase, and a class operator delete with a late call puts `??_G` after the deferred ctor; the sibling idiom (`crew = g_Crew`, bounds re-read in loop headers, per-arm stores) matched ten PageBarracks DIFFs; TNetMessage pre-instantiation orders MisNet's template ??_G blocks  -- SOLVED (PageBarracks order, 10 MATCHes) / MEASURED (MisNet; pb20 pass)

**PageBarracks emission order (in-range breaks 2 -> 0, every function byte-identical).** sh3.exe: InstantSave, ~CPageBarracks
0x412e00, .., Draw 0x41e670, the three `??_E` thunks, ResetFigure .. ctor 0x41fee0, `??_G` 0x425e40, Reset .. SaveScrollOrigin.
(1) Every function from ResetFigure on calls an empty late inline on its brace line (ResetFigure..ctor depth 1, Reset.. depth 2;
items 103/104). (2) The user-declared virtual destructor declared in the class through a header opt-in and defined
non-inline in the TU after InstantSave: it is compiled in place, and as the vftable's first user it makes the thunks come after
the last in-place function (item 78). (3) A class `static void operator delete(void* p) { ::operator delete(p); Late2(); }`
(declared with the dtor; its body is the global operator's, so `??_G` is byte-identical) sends `??_G` to the head of end sweep
2, right after the ctor that closes sweep 1. Measured: late calls alone put the thunks after the deferred ctor; a plain
out-of-class dtor makes `??_G` follow the dtor at once; `inline`/`__forceinline` dtors stay behind `??_G`; the operator delete
with a 1-level call sorts `??_G` first in sweep 1, defined out of class after the ctor it adds one level. The page's vftables
also move to sh3.exe's .rdata place (right after the second base's).

**Ten MATCHes from the TU's own idioms (helper hP, probe copies at the original extents, applied with sh3recheck):** SwapCrew,
MoveToCategory, HireFromPool, RecoverCrew (record moves through `SCrewRec* crew = g_Crew; crew[i] = ..` as the matching
MoveToOfficer/PlaceSpecialists, item 104), HitCrew (range bounds read in both loop headers, no first/last locals), Rebalance
(`cats[n]` at each use, the inner loop `for (j = saved; ..)`), GetSelection (the parameter as the running remainder),
SetItemColor (the copy in each arm, item 102), BuildNamePool (a call per mode arm and a CareerB() per arm, so cl hoists the
shared call prefix as sh3.exe), PickCrewName (`cnt = t.nLast[*first]` after `*first = f`: cl stores cnt into a dead argument
slot). Also TryPromote 38 -> 81/124 (the loop start in each for-init, one `||` as if / else if). Rule: in a TU with many
matching siblings, an unmatched function's pointer locals, cached bounds and shared tails are usually ours; rewrite it in the
siblings' idiom before any tie search.

**MisNet (helper hM2; 260/260, report breaks 17 -> 15, fullcheck range 11 -> 8, still fails).** A MisNet.h opt-in
`MISNET_ORDER(x)` (empty by default) holds 15 `typedef char MN_TNetXX[sizeof(TNetMessage<TMisNetMsg<ID>, DEST>)];` before the
message classes: pre-instantiating TNetMessage orders the TMisNetMsg `??_G` block, the creators' block, then the thunks (sh3.exe
0x4c4d90-0x4c5680) and the .rdata vftables (all TMisNetMsg, all creators, TNetMessage; item 107's open point). The in-class
default ctors get a 4-level late call (their standalone COMDATs no longer emit the vftables early); `CreateObject` is specialised
with a 5-level call (InstantSave/HandleMessage/CreateObject order); FindSimObject made non-static (item 95, span). The thunk
annotation lines were re-permuted to the in-place emission order (the committed table bound two swapped thunks: vftable_check
found it; sh3match still said MATCH). Left: the 14-thunk pointer-ordered batch (6 breaks), GetInterface (moving it below the
Inits moves the break to Serialize(UpdateLogic): WriteDouble/ReadDouble sit inside sh3.exe's TNetMessage block), GetPhysicalDest
(binder), and the span 0x10 short (lead: bind the creator vf03 of 0x6f to the empty-function ICF survivor 0x4c4d80).

**Apply to:** a page with `??_E` thunks after a mid-TU function and `??_G` after its ctor (the dtor + class operator delete
pattern above); any DIFF in a TU with matching siblings (their idiom first); template `??_G` blocks out of order (pre-instantiate
the outer template before the classes); after any thunk-order change run vftable_check on a fresh object.

## 112. An index adjusted in place (`idx += 13`) where sh3.exe adds the offset at each use: a loop counter started from it is then its own copy; reassigned parameters are ours; an aligned label after a constant-argument inline marks a dead inlined loop; one data object for reloads after record stores  -- SOLVED (cases) / MEASURED (pb21 pass)

**MATCHes (caller + helpers hC/hD, probe copies at the original extents, sh3recheck 0 losses):**
* **PageBarracks GetCategoryUsed 0x417f60** (349 -> 350 = the original, 108/108): sh3.exe forms `idx + 13` once (`add edx,0xd`) and
  copies it into each inner loop counter (`mov eax,edx`), i.e. the source wrote `idx + 13 <= end` and `for (int j = idx + 13; ..)`;
  ours had `idx += 13;` at the top, so cl coalesced j with idx and dropped the copy (one byte short, every register rotated). With
  crew[] declared before officers[] as the matching sibling GetSelection does (the table-store order). Same behaviour.
* **CareerUtils CountCrewQualifications 0x440430** (hC): ours was byte-identical but for alignment padding; sh3.exe pads join labels
  (`lea ecx,[ecx]` / `lea esp,[esp]` at 0x44051d, 0x4405e9, 0x4406b9 ..) right after each unqualified check. They are the labels
  of CountNewSkill's loop, dead in inlined copies called with `false`: CountNewSkill declared `inline` and each check written as
  `CountNewSkill(j, i, qi, false)` (cl keeps the `true` calls out of line and still aligns the dead loop's label).
* **CareerUtils MarkPromotions 0x43ea60, CountRatingGrades 0x440290** (hC): per-arm copies of the experience test and flag store
  (sh3.exe's merged `jmp` tail, constant 1 cached in bl), the officer test in the two arms of the matching CountCrewGrades. Both
  rely on CareerUtils' new `CCrewData g_CrewData` view (the PageBarracks_ext.h type: sh3.exe reloads the mode and the counters
  after stores to crew records, so they are one object for cl's alias analysis), while g_CrewRanges stays a separate object
  (PrepareCareerStart 0x440a7d keeps its trip count across the counter stores). MarkPromotions also has a one-line FITTED
  `SCrewRec* crew = g_crew;` alias mix.

**Closer, kept (natural forms, same behaviour):**
* PageBarracks ShowCourseIcons 0x41b260 (296 -> 291 = the original, exact 55 -> 85/98, n 17 -> 5): the officer test nested
  (`if (m_40 != 0) { if (count < 3) {loop} else = 0; } else = 0;`, the else store written in each arm as ShowQualIcons2 does) and
  the grade re-read at each use (no `int g`): cl then caches 0 in ecx across the loop as sh3.exe. Left: j/count in esi/edx swapped
  and m_1358[i] loaded before the list test (a pointer local, `?:`, j at function scope, g_Crew vs crew: no change or worse).
* PageBarracks MoveToCareer 0x426010 (762 -> 747 = the original, exact 135 -> 165/212): the copy source `r[13]` (hP's lead).
  Left: sh3.exe keeps `r` as a pointer in a stack slot, high in bl and the shift counter in ebx, idx only in its argument slot (r
  first, `r[13].grade`, own counters, int high, k at the top: same or worse).
* menucontrols DrawBitmapRotated 0x4cda70 (hD; 959 -> 934 = the original, exact 24 -> 147/190): new locals (hh, cx, cy, wc,
  `xl = cx - wc`, hs) instead of reassigned parameters (`h *= 0.5f; x = hw + x; ..`), `hh * c` and `hw * s` written at each use:
  sh3.exe's frame is 16 bytes larger with the centre in its own slots. Left: list-scheduler order of the integer stores.

**Measured, open:** FillSailors 0x42cfe0 (hP's form raw 85: sh3.exe pushes ebx at the end of the table-store block, after the
`n = 0` store, where ours pushes ebx with esi at its start; touched[] loops, zero-trip loops, while/do/`!= 4` loops, src/n
declaration forms: none move the push); PoolPageUp 0x426e20 (case 1's index is `base + i + m_1330[1]` in sh3.exe too; every
spelling is canonicalised and named locals do not remove our spilled SetTextID pointer; the `32 +` constant form reaches the
original size but is not sh3.exe's code); TryPromote 0x42ad00 (sh3.exe keeps done in ebp in both loops and spills
&ranges[cat].last into the `all` slot; else-if in the second loop is 412 of 410). Leads from hC/hD in the pass's STATUS entry.

**Apply to:** a DIFF that is short by one register copy where sh3.exe adds a constant to a parameter once and copies it into a
loop counter: write the offset at each use instead of adjusting the parameter; a DIFF whose only differences are label alignment
pads: look for an inlined callee with a dead loop; a reassigned parameter in any DIFF is a candidate for a new local.

## 113. A reused local where sh3.exe shares a frame slot; loop-invariant date arithmetic inside the loop; counters incremented before their next use for sh3.exe's induction variables; a data-object view moved out of the PCH  -- SOLVED (cases) / MEASURED (pb22 pass)

**MATCHes (caller + helpers hC2/hT, probe copies at the original extents, sh3recheck 0 losses):**
* **NavMap DrawSymbol 0x4a3eb0** (980): sh3.exe keeps the selection sprite's height in the slot of the bitmap's `hh`: the
  source reused `hw`/`hh` (`hw = g_pMapBackground[5]->..`) instead of declaring sw/sh. One symbol is one slot, so a slot that
  sh3.exe shares between two values of the same type whose lifetimes do not overlap is a reused variable, not a tie. The
  FITTED function-scope `buf[128]` became unnecessary (back in the else block).
* **CareerUtils UpdateCareerAfterDays 0x442760, UpdateAvailableFlotillas 0x442980** (hC2): `int last = n - 1; int end =
  (..[last]..) * 100 + 31;` before the test (sh3.exe's explicit `dec` and no `lea` record pointer); the -1 fill with its own
  counter (item 112). **UpdateFlotillaBase 0x443060 / 0x443250**: year/month locals loaded before the loop and the date
  `(year * 100 + month) * 100 + 1` written inside it: sh3.exe computes it after the zero-trip guard into a frame slot, which
  is cl's invariant hoisting of an in-loop expression, not a pre-loop local. **UpdateCareerStatus 0x4412d0**: a named `crt`
  local for the port string id moves the scratch-register phase (item 96).
* **TerrainMaps ReadRaw 0x506080** (hT, 516): `buf[j * w + i]` instead of `buf += w`, `i++; col = i * zoom / m_scale + x0;`
  instead of accumulators: cl's strength reduction yields sh3.exe's induction variables (started after the loop guards) and
  pushes ebp only around the loops.

**Header (measured):** a struct block added to GameShared.h (in the Pages PCH) flips PageNavalAcademy 0x466d20 and
PageVideosettings 0x471cd0 (item 105); an `#ifdef` opt-in inside GameShared.h cannot work for TUs that include it before the
opting-in header (`#pragma once`). A shared data view used by a few non-PCH TUs goes in its own header (SH3/CrewData.h).

**Measured, open:** LoadTorpedo 0x45b2c0 (sh3.exe re-reads m_torpPage in every case arm: switch value / slot / decl-order
forms identical), MenuCheckBox::Draw 0x4d04d0 (the height re-read of m_mats[bmp]: any form without the `mat` local is 930+
bytes), scene Message 0x4d9eb0 (the fstp after `pop edi`: six spellings identical), MenuHorizListBox::Action 0x4d3a30 (the int
temp joins x's slot in sh3.exe, top's in ours: declaration orders/scopes identical), UpdateSlider 0x417210 (`add ebx,eax`
into k's register: index spellings identical), CAttackTask::Attack 0x4c2440 (one scratch-rotation step), UpdateMouse
0x4ca120, MenuListBox::Draw 0x4d2ae0 (slot order).

**Apply to:** a DIFF whose only differences are esp offsets of two same-typed locals with disjoint lifetimes: try reusing
the earlier variable; a loop-invariant value sh3.exe computes after the zero-trip guard: write it inside the loop; pointer
bumps / accumulators where sh3.exe's IVs start after the guards: index from the counter.

## 114. Item 113's reuse lever as a scan: reused locals restore whole frames, but most shared slots are packing order; x87 add order follows definition order; a TU-static that sh3.exe reloads was not static  -- SOLVED (cases) / MEASURED (pb23 pass)

**Tools (re/experiments/tieclass):** `reusescan.py [--tu S] [--addr A] [--all] [--out F]` compiles every DIFF TU once with /FAsc,
maps each DIFF's frame at the annotated extent (frame_map.map_frame, not frame_map.py's Ghidra-start extent: CreateAirStrike maps
482 instead of 132 instructions) and lists, per sh3.exe slot SHARED by two of our named locals, the pairs of one kind (x87/int) and
size with disjoint line ranges that ours keeps in two slots (`CANDIDATE`; both with 2+ aligned accesses there). Env
`REUSE_TEMPS=1` includes tvN/$TN, `REUSE_DETAIL=1` prints frame_map's --by-orig report; functions sorted by frame agreement.
`pinrun.py pin|check|run|unpin` is the in-place variant runner (refuses unless the source equals its pinned sha256, restores and
hash-checks after every run, retries writes 60 s; env SHOW=name side-by-side diff, FRAME=name|* frame agreement per variant).

**Scan result (142 DIFFs):** 93 candidate pairs in 18 functions; most sit in functions whose code still differs (frame agreement
below 50%) or are slot-order rotations (MenuListBox::Draw: n = 0, its slot groups permuted, nothing shared differently).
* **MisFight CreateAirStrike 0x4bee70 (frame 81 -> 89 of 89, raw 123 -> 115):** sh3.exe keeps the second random pair in r's and
  a's slots: `r = RandomUnit(10000.0); a = ..;` instead of r2/a2. Left: the x87 stack of `k = 1 / sqrt(..)` (sh3.exe keeps copies
  of offX, offZ and dy and stores offZ with `fst` before the sum; inline helpers, dy/k types, sum orders, a len local: identical).
* **MissionGenerator IsNearShallows 0x4bcbb0 (item 65, measured again):** code identical; c, offX/offZ, baseX/baseZ in block or
  function scope, declaration orders: the frame does not move (scopes never changed a slot there). `c.m_dX = ..` gives the frame
  but stops cl's hoist of `i + baseZ`; `double zi = i + c.m_dZ;` gives the hoist with the first z test read from memory (436 bytes).
* **PageBarracks ShowCrewPage 0x41ed70:** the second list's own `float fi` puts both floats in sh3.exe's slots but swaps n and i
  between two 4-byte groups (equal weights, same last line); only a code change (GenerateCrew reading the pool count) fixes it.
* EvaluateTarget (`full` between from and to in sh3.exe): declaration orders identical; MoveToCareer's count/cat in a block:
  identical.

**Helper results (natural forms, sh3recheck 0 losses):**
* **MapTools CMapRuler::Draw 0x4ab710 MATCH (hT2):** `float px = sx0; float py = sy0;` after the step/tick computation: the x87
  operand order of `px += stepX` follows first-definition order (the later-defined variable is the `fld`), and the late
  definitions move the scratch rotation (tick in ecx, the missing `add ecx,imm32`). Declaration order is irrelevant.
* **TerrainMaps CTerrainMaps ctor 0x506b60 MATCH (hT2):** `s_pTiles` is not static: sh3.exe reloads `[0x62fc94]` after a byte
  store in ReadData, which cl does only for an object whose address may escape; with external linkage the ctor's m_buffer store
  also lands before memset's `xor eax,eax`. ReadData closer (exact 96 -> 194/299, n 80 -> 54): FloorDiv returning one value, the
  row/column loops as guarded `while (r < sizeY - 1 && y < h)` over counters, results checked equal on 20,000 random calls.
* CMapWaypoint::Draw closer (raw 32 -> 18): implicit float narrowing (item 97.1). CareerUtils (hC3): UpdateCareerDate closer
  (`int endf` beside lastf: GIC() kept in eax across the n loop as sh3.exe), PrepareCareerStart `grade >= 6` (sh3.exe `cmp 6/jl`).

**Measured, open:** ArrangeCrewForSide (cl hoists a constant local-array initialisation out of every loop form probed unless its
address escapes to a call; sh3.exe's loop has none), PrepareCareerStart's two pointer IVs (the counters as separate data objects:
no change; no header lead), ReadData's double `top / 200` and `imul 120000 / sub`, IsNearShallows' packer, CreateAirStrike's
x87 block.

**Apply to:** a DIFF whose frame_map shows one of our objects in another's sh3.exe slot: run reusescan first; a reused variable
is a candidate only when the frame agreement reaches 100% with it (CreateAirStrike) and the earlier value is dead; an x87
`a += b` operand order: move the definitions, not the declarations; a TU-static that sh3.exe reloads after unrelated stores:
drop `static`.

## 115. A local object's fields where sh3.exe's frame puts later scalars inside it; an `inline` callee c2 compiled keeps the object non-escaping; sibling in-place member updates and per-arm nested stores; a partial table initializer stays in the loop; linkage and operand-order scans  -- SOLVED (cases) / MEASURED (pb24 pass)

**MATCHes (caller, sh3recheck 0 losses):**
* **MissionGenerator IsNearShallows 0x4bcbb0** (426, item 65's open case): frame_map put sh3.exe's baseX/baseZ at c+8 / c+0x10, the
  offsets of CEarthCoords' m_dX/m_dZ: the source stored the map-square base into **c's own fields** (`c.m_dX = (lonSq * 600 + subX) *
  200;`), not into new locals. Alone that loses cl's hoist of `i + c.m_dZ` out of the inner loop (c's address went to
  NormalizeCoords, so the virtual GetHeight call might change it). The hoist comes back when c2 has **compiled the callee**: the TU now
  defines `inline void CEarthCoords::NormalizeCoords()` (MapTools' 0x4ab1e0 body) before its users; cl still calls it out of line
  (COMDAT), but knows it keeps `this` local, so c does not escape. sh3.exe's TU saw that inline definition. The same knowledge let
  **PlaceNear 0x4bc9f0 drop a FITTED pointer form** (plain `unit->m_dX = p.m_dX;` matches). In MisFight the same definition costs a byte
  (CreateAirStrike raw 115 -> 116): that TU did not see it.
* **MisEvTrigObj CTDC::SetBearing 0x4b6510** (136; the TU now all-MATCH): sh3.exe's `fxch st(1)` before the final add is the member
  adjusted in place as the sibling ApplyObservation 0x4b6c50 writes it (`m_fAoB = v - m_fBearing + m_fAoB; .. m_fAoB += adj;`, the
  unrelated `m_fBearing = v` after it), not an `aob` local; definition/declaration orders, ternaries, result locals: identical.

* **PageBarracks ShowCourseIcons 0x41b260** (291, helper hP4): `if (list[j] == course || course == 3) .. = 0; else .. = 6;`
  written as the function's own outer tests, nested with the store in each arm (`if (list[j] != course) { if (course != 3) .. = 6;
  else .. = 0; } else .. = 0;`): j/count in esi/edx as sh3.exe and the m_1358[i] load hoisted above the branch. A `||` test choosing
  between two constant stores: try the nested per-arm form. Same values.

**Tools (re/experiments/tieclass, read-only):**
* `linkscan.py [--tu S] [--addr A] [--all] [--out F]`: per DIFF function, every data object it references with its linkage
  (`static`, `local-static`, `anon`, `extern`; `undef` with --all), the sh3.exe address (positional from the TU's MATCH functions,
  else aligned instructions, else the definition's address comment) and the instruction counts referencing it in ours / in sh3.exe at
  the original extent; flags `EXTERN?` (a static sh3.exe references more often: reloads) and `STATIC?` (a defined external that sh3.exe
  references less often). Result over the 140 DIFFs (55 TUs): 6 statics and 1 local static are referenced by DIFF functions, all with
  equal or lower sh3.exe counts (no `EXTERN?`); the 4 `STATIC?` rows are arrays indexed in loops (g_seaTwiddle_p0 in SeaFFT/SeaFFTInv,
  g_cellTriangles in the CTerrainSector ctor: an IV-form difference, not a reload) and g_pSim (used by other TUs). No linkage changed.
* `opswap.py [--tu S] [--addr A] [--out F]`: per DIFF, `LOAD a; OP b` pairs that sh3.exe has as `LOAD b; OP a` (commutative ops, or
  fsub/fsubr, fdiv/fdivr) and the first differing instruction with its source line (`OPSTMT` when that line is `a op= b` / `a = a op
  b`). 4 swap pairs (SeaFFT/SeaFFTInv butterflies, DrawAttackView, ComputeHorizon: inside inlined helpers, functions far from MATCH),
  2 OPSTMT first differences (SetBearing, solved above; Sea Update's is a frame slot).

* **CareerUtils ArrangeCrewForSide 0x4448b0** (hC4, raw 709 -> 336, 991/995): pb23's hoisted constant table is the initializer's
  length: `int map[14] = { 0, 1, 2, 2, 2, 3, 4, 5, 6, 7, 8, 11, 11, 0 }` (14 explicit values) is initialised once outside the loop and
  the loop unrolled; 13 values with the trailing 0 implicit keep the 14 stores inside the loop as sh3.exe (cl 13.10.3077 standalone
  probe and the real TU; MapRankIndex 0x43def0 still MATCH). Kept with `int s12 = side * 12;` for the quota index, `[8].last` after the
  `.first` stores (InitCrewRanges' order), the message + return at each FindFreeCrewSlot failure, own `for (int j`. The rest is a TU
  boundary (item 101): sh3.exe reloads both range bounds after `call 0x4408a0` (FindFreeCrewSlot); with that callee undefined in the
  probe the kept source is byte-identical (995/995, 236/236). ArrangeCrewForSide was compiled in an object without FindFreeCrewSlot.
* PageBarracks FillSailors 0x42cfe0 closer (hP4, raw 306 -> 85): `SCrewRec* crew = g_Crew;` (TickCategory's form), `int last =
  g_CrewRanges[0].last - 1;` as the scan bound; left the late `push ebx` after the `n = 0` store.

**Measured, open:** CreateAirStrike's 1/sqrt block (sh3.exe: offX duplicated with `fld st(0)`, dy kept through the squares, offZ
stored with `fst`, the root stored by `fstp st(3)` into the copy's slot: one factor of `offX * offX` is the copy; inline InvLen/Len
helpers, a copy local, `k = offX` reassigned: all one byte worse), SeaFFT (`+=`, operand orders, an `im`-first or `r0` local),
ReadData (`top - top / 200 * 200` gives sh3.exe's magic-multiply remainder but moves the FloorDiv schedule: size 898, n 54 -> 48, exact
194 -> 156; `left -= tLeft * TM_DEG` spellings all `imul -120000 / add`), UpdateButtons 0x44dc50 (sh3.exe stores m_column's eax for
the first `= 1`), UpdateMouse (every form folding the repeated `dragging` test), PickBoatName (store-order swaps), MapTools Fill.

**Apply to:** a DIFF whose frame_map shows sh3.exe scalars inside a local object's extent at its fields' offsets: assign those fields;
if cl then stops hoisting or keeps reloading, look for an out-of-line callee that takes the object's address and that sh3.exe's TU may
have seen as an `inline` definition (another TU's annotated `inline` copy of the function is the hint); the order of an x87 add that
no definition order moves: compare with the TU's sibling functions' in-place member updates.

## 116. A callee's body anywhere in the TU is known to c2, not only an earlier one: a TU boundary read from which callers know which callees (CareerUtils / CampaignUtils); an inline helper both objects saw; a greedy late-chain ladder for a whole TU's order; GetMapSquare's body in TerUtils  -- SOLVED (CareerUtils split, MisEvTrigObj order) / MEASURED (pb25 pass)

**Knowledge is TU-wide (correction to item 101's reasoning).** With FindFreeCrewSlot's definition moved after ArrangeCrewForSide
(probe copy) ArrangeCrewForSide still does not reload the range bounds: c2 compiles a callee whose IL comes later before its caller
(our StartNewPatrol was emitted after the three counters defined at the TU end), so every function of the object is known to every
caller. A caller that sh3.exe compiled without knowledge of a same-TU callee (reloads, values kept in callee-saved registers, escaping
addresses) had the callee outside its object altogether.

**Mapping a boundary (`re/experiments/tieclass/knowscan.py TU.cpp REPORT.json`, env TU_END):** each same-TU callee hidden in turn,
every caller compared. A MATCH caller that breaks when its callee is hidden proves the callee's body was in its object. CareerUtils:
StartNewPatrol 0x4434a0 knows CountCrewQualifications 0x440430 (frame 0x1f8 vs 0x204); CheckEquipmentCrewSlot, LoadPlayerSubmarine
and SetCampaignDate know FindCrewSlotForQual 0x43df60 (address-taken comp/slot packed into dead locals' slots only when the address
cannot escape: frames 8 bytes smaller); ArrangeCrewForSide 0x4448b0 does not know FindFreeCrewSlot 0x4408a0. So the second object
starts in (0x4434a0, 0x4448b0]; inside that window no function calls a TU function, the TU defines no data, every function is a
16-aligned COMDAT (int3 runs carry no boundary) and the literals are /GF COMDATs pooled by the first object of the link order, so
the start (ResetCampaignState 0x4445d0) is chosen by caller grouping. **A contiguous split also separates 0x43df60 from its knowing
callers after the boundary: FindCrewSlotForQual was an `inline` both objects saw** (cl keeps calling it out of line; the linker
keeps the first COMDAT). PageBarracks' and gameinfo's callers lose MATCH with an inline copy (BuildCrewPage raw 58 -> 1069,
LoadCareer 0 -> 1595): they saw a declaration, so the inline was not in the shared CareerUtils.h. Both .cpp define it `inline`
(FITTED; byte-identical in CareerUtils, an ANY COMDAT is needed for the fold at link). Result: CareerUtils 32/34 + the new
CampaignUtils.cpp 8/8 (ArrangeCrewForSide MATCH with its pb24 source), both in address order, CampaignUtils fullcheck OK.

**MisEvTrigObj's order (9 report breaks -> 0, fullcheck OK).** The EngAlloc `__LINE__` pushes (58 in 0x4b5970, 124 in 0x4b54d0) show
that the original source order is ours and sh3.exe's order came from cl, so only late devices can reproduce it. Greedy ladder
(re/experiments/vftorder/mt_gen.py): walk the functions in address order and open a new end sweep whenever the source line goes
down; each function of sweep k calls a k-level empty inline chain (` MT_Lk();` after its opening brace; `MT_L7() { MT_L6(); } ..
MT_L1() {}` on the last line). Eight sweeps (depths 0-7) gave 0 breaks at the first probe; functions already deferred by cl (callers
of later inlines / TVector members) need no extra rule. No line moved (the TU has `__LINE__` users), every function byte-identical.

**An external callee's body (item 115's lever, scanned: `re/experiments/tieclass/framescan.py`).** Per DIFF, the frame size ours vs
sh3.exe and the external callees receiving frame addresses. TerUtils GetHeight 0x507f70 (frame 0x14 vs 0x10, GetMapSquare
0x4bc480 gets six local addresses): with GetMapSquare's body in the TU (MissionGenerator's definition as a one-line `inline` copy;
a dummy noinline body that only writes its out-parameters gives the same) the frame is sh3.exe's: raw 80 -> 59, exact 58 -> 82/99;
MissionGenerator's definition made `inline` too (no code change). Left: h2 / h3 stay on the x87 stack past their last use (`fld
st(1)` / `fadd st(1)` then `fxch; fstp st(0)` in both returns, 8 bytes): `double h2`, `double h3`, a join variable and `double h1`
do not give it. Other framescan rows: UpdateAirStrikes (TVector push_back, a header template, known anyway), UpdateCareerDate
(ShowOK passes the text on to Run: no knowledge gain), AttachSlotModel / LoadCursors (no address argument).

**Unknown-callee scan over every DIFF again (hidescan.py, 136 DIFFs):** no IDENTICAL result; the largest moves are PageBarracks
Message / PageUboat Message (positional, item 102) and callees also inlined elsewhere: no further split has task-1 strength.
`||` constant-store forms (item 115's per-arm nesting) found only in PageBarracks Message/Action (far from MATCH) and MenuGroup
UpdateScroll's `inside` (if/else, nested, plain: identical or worse). FillSailors' late `push ebx` (sh3.exe saves esi at the
table-store block's start and ebx at its end, before the loop): touched[] initialisers, crew-pointer positions, cats before
touched, `n = 0;` split off: identical (cats first: n 1 -> 6).

**Apply to:** a DIFF that is byte-identical with a same-TU callee hidden: map which callers know which callees with knowscan and
split at a boundary all of them allow (knowing callers on the far side of the boundary point to an inline both objects saw); a
fully matching TU whose order is not its source order: the greedy depth ladder; a frame larger than sh3.exe's where locals'
addresses go to an external callee: give the TU the callee's body (framescan).

## 117. One plain .rdata section per object, ahead of its COMDATs: an unreferenced header const after another object's COMDATs starts a new object (MisTDC, MisTargeting, ContactSettings, CrewAI); knowledge sweeps and inline/call counts found no further boundary  -- SOLVED (four splits) / MEASURED (pb26 pass)

**Rule (standalone probes, cl 13.10.3077 /O2 /MD).** Every namespace-scope `const float` / `const` array (internal or external
linkage, used or not) goes into ONE plain (non-COMDAT) `.rdata` section, in definition order, which is the object's first
`.rdata` section; float literals (`__real@`), `/GF` strings, vftables and function-local `static const` arrays are COMDATs after
it. The linker keeps one object's sections together in link order, and a COMDAT lives in the first object that defines it. So
an unreferenced constant in sh3.exe's `.rdata` (a header const nobody reads: it cannot be a COMDAT, /OPT:REF would drop it) that
sits after COMDATs first defined by code of the same TU range is the head of another object. -1000.0f has 17 copies in sh3.exe;
only 0x52d770 is referenced (the `__real@c47a0000` COMDAT); the 16 others are per-object plain consts.

**Splits (whole-line moves, every function byte-identical, sh3recheck 0 losses over 150 TUs):**
* MisEvTrigObj 0x4b54d0-0x4b604f + **MisTDC** 0x4b6050-0x4b793f (pb25's open lead): plain -1000.0f 0x529e68 heads MisEvTrigObj,
  the run 500, 3, 30, -1000, 10, 300, 1000, -15, 15, 45, 100 at 0x529e8c follows its __FILE__/86400/91 COMDATs; the two halves'
  .rdata references do not interleave. Both fully MATCH, 0 order breaks (the pb25 ladder still needed in each).
* MisContacts 0x4b26b0-0x4b3f7f (48/48) + **MisTargeting** 0x4b3f80-0x4b51ff: plain -1000.0f 0x529e40 after MisContacts' last
  COMDATs, then FLT_MAX read only by RayBoxDistance; g_pSubWeapon/g_bRealismRecognition (.bss right after MisContacts') move along.
* MisFight 0x4bed20-0x4c008f + **ContactSettings** 0x4c0090-0x4c03ef (5/5, in order) + **CrewAI** 0x4c03f0-0x4c48cf: plain
  -1000.0f 0x52a758 before the Contacts.cfg strings, plain -1000, 3, 30, -1000 0x52a948 before the crew-task vftables. Where an
  object has no own `.rdata` (CWeaponStations), its side of the boundary is FITTED by caller grouping.
* The TU with `__LINE__` users keeps every line (moved lines become `//`); the new TU gets the rest by deletion
  (re/experiments/tieclass/splittu3.py: annotation blocks by brace count, `pad`/`drop` per output; then anncheck.py;
re/experiments/tieclass/plainscan.py lists unreferenced repeated .rdata constants with their TU and neighbours).

**Scans with no further boundary:** knowscan over all 54 multi-function DIFF TUs (knowscan.py per TU): 16 knowledge edges (MATCH
callers that change with a same-TU callee hidden), all inside one candidate object; the BETTER rows are positional (PageUboat
Message with MatchUboatName hidden reaches the original size 8288 but exact 1762 -> 1743; PageBarracks Message CancelDrag/CountUsed
raw -480 at equal exact), inlining effects (gameinfo stream helpers) or DrawAttackView (WrapAngle+AngleDiff hidden: exact 565 ->
578, n 211 -> 192, not identical; NavMap's .rdata contradicts a split there: WrapAngle's -3.1415925f COMDAT lies after NavMap's
plain colour table). framescan: the four SMALLER frames (UpdateAirStrikes TVector, AttachSlotModel, UpdateCareerDate's
ShowRadioMessage/ShowOK texts, LoadCursors) offer no non-escaping external callee.

**Apply to:** a TU whose `.rdata` range shows an unreferenced constant after COMDATs referenced from that TU's code: map each
function's `.rdata` references (they must not interleave across the boundary), split there, keep the `__LINE__` TU's lines.

## 118. Item 117 over all of sh3.exe: one more hidden object (MisUnitsConfig / MisUnits); a split-off TU with no `__LINE__` user takes sh3.exe's address order as its source order; MisContacts passes the order check with item 105/107/108 devices; cl saves a callee-saved register at the entry of the region holding all its uses; the layout walk finds an unannotated function  -- SOLVED (MisUnits split, MisContacts order 7 -> 0 and RemoveContact MATCH) / MEASURED (pb27 pass)

**Scan (plainscan over the whole image, plus a one-copy variant and a filter: nice float values, before/after neighbours in
the same TU, double high halves dropped).** The 17 -1000.0f copies: 13 are object heads already on a TU boundary (MisContacts,
MisTargeting, MisEvTrigObj, MisTDC, ContactSettings, CrewAI, MissionGenerator, and the heads of MisSelection 0x529fb8, MisUnitsConfig
0x52a034, MisNet 0x52ab7c, SM_Mission 0x52c6c4, gameinfo 0x52dea4, Sensors 0x532ec0: TU-map .rdata starts 4 bytes early, link-level,
not changed); **0x52a0c8 lies inside MisUnitsConfig's range** after its __FILE__ and GetUnitTexture's strings: a second object.
CampaignRadioMessages' 0x52c5a0/0x52c5a4 pair stays as pb26 said (its double 100.0 0x52c598 is read only by the tail functions
0x4c8e10/0x4c9550, so the COMDAT is the tail's and precedes the plain consts; 0x52c5a0 then heads an object with no own .text
or .rdata COMDATs). Other unreferenced runs are table interiors (MapGrid, TerUtils/Terrain's duplicated header arrays, struct
tables) or high halves of doubles (2.0625 = 2.5, -2.96875 = -30.0 ...); Sea's lone 0.25 0x530a00 sits between 0x5309fc/0x530a04,
both read by 0x505240 (an array or struct, no boundary).

**MisUnitsConfig -> MisUnitsConfig.cpp 0x4b8d60-0x4b9a4f (7/8) + MisUnits.cpp 0x4b9a50-0x4bc2df (51/51, name FITTED).**
.rdata: plain -1000.0f 0x52a034, __FILE__ ".\MisUnitsConfig.cpp" 0x52a038 (SetupPlayerUnit's EngAlloc), PlayerSettings.cfg,
GetUnitTexture's "%s_T%02d.tga".."FLG" (to 0x52a0c4), then plain -1000.0f 0x52a0c8, ".trace" (scene's pooled literal: the
second object defined it first, in a function /OPT:REF dropped), the CUpdateLogicMsg/TMisNetMsg<0x6f> vftables 0x52a0d8..,
CMisNetObject 0x52a158, CMisUnitsConfig 0x52a278/0x52a284, Init's strings, 36000.0/34000.0 0x52a330. knowscan: ReleaseDistantUnits
0x4bb1e0 and UpdateUnits 0x4bb850 know DistanceToPlayer 0x4b9c20 (raw 0 -> 376 / 471 hidden), so the boundary lies in
(0x4b9260, 0x4b9c20]; no function there has own .rdata or knowledge edges: start at OnEngineUnitRemoved 0x4b9a50 by caller
grouping (its address is taken by the ctor, Reset is called by the dtor; RegisterUsedNames/RegisterNationNames go with the
player-name functions). .bss splits cleanly: g_UnitSkin 0x554808-0x554a87 (GetUnitTexture) | g_pSim 0x554a88, g_StartDate
0x554a8c (the hash order of the two-symbol object is the same). Every function byte-identical (splitcmp: __FILE__ path only).

**A new TU without `__LINE__` users: address order is the natural source order.** MisUnits.cpp's inherited order had 9 breaks;
its definitions sorted into sh3.exe's address order (helpers/declarations in front, whole blocks) give 2 breaks, the rest is
cl's end phase: every function that calls `TVector::operator[]` (a template member, IL at the TU end) is deferred, so in sh3.exe
everything after the in-place head was end phase too. Late calls MU_L1 (ShowUnitObject .. ReleaseUnit, including ~CMisNetObject
so that `??_GCMisNetObject` follows ShowUnitObject), MU_L2 (Init .. DetachFromGroup: the ctor block is a sweep deeper by itself)
and MU_L3 (OnUnitDestroyed .. CGunTargeting::Update: `??_GCMisUnitsConfig` heads sweep 3 behind DetachFromGroup): report breaks
0; ending the in-place phase at GetObjectType 0x4b9e30 puts the TMisNetMsg<0x6f> template block (`??_G` 0x4b9e40) right after it.
fullcheck still fails on `??_E TMisNetMsg<0x6f>` 0x4b9f50, which sh3.exe has after `??_GCMisNetObject` (ours: right behind its
`??_G`; the operator delete specialisation does not compile, a `~TMisNetMsg<0x6f>` specialisation only moves `??1`; open).

**MisContacts (48/48) in sh3.exe's order (7 report breaks -> 0; .rdata vftables in sh3.exe's order too):** (1) GetCreator/GetName
specialisations declared on blank line 212 (before s_creator) and defined on the comment lines after their annotations
0x4b2710/0x4b2720, a dead direct reference in Init (item 107; in GetEmptyContactName, which precedes the definitions, the
reference defers that function); (2) GetPlayerContactPlatform's block moved above ~CContactsManager (whole-line swap after the
`__LINE__` users; a noinline free function); (3) `KERNEL_DEFER_OPERATORS` with the client operators on line 206, `operator
delete` calling MC_L2 (item 105: `??_GCContactsManager` heads sweep 2 behind the ctor); (4) TObjectCreator<sUnitContact>'s
`operator delete` specialised (`??_G TObjectCreator` into the block after GetInterface 0x4b2c30) and CreateObject specialised on
the comment line after its annotation with MC_L3 (item 108); (5) MisContacts.h opt-ins `MISCONTACTS_ORDER` (a class `operator
delete` of sUnitContact calling MC_L4: its `??_G` heads sweep 4 behind sUnitContact(list)) and `MISCONTACTS_OOL` (GetObjectType
declared in class, defined `inline` out of class on the line after its annotation 0x4b2c70 and referenced dead from
sUnitContact(bool): compiled at that point, ahead of `??_G TObjectCreator`); (6) late depths 1 (~sUnitContact, DistanceTo, CCM
ctor), 2 (UpdateClosest, FindNearest, FindNearestEx), 3 (sUnitContact(list)), 5 (UpdatePlayerContact, ReadBytes), 6 (UpdateContact,
Serialize). Line count and `__LINE__` lines 312/415 kept; every function byte-identical, six unreferenced MC_Lk COMDATs.
**The span check then showed the rest:** an unannotated function 0x4b3120-0x4b3187 between UpdateClosest and FindNearest (called
from MisUnits 0x4ba322/0x4ba3c1/0x4bb017): `CContactsManager::RemoveContact(void*)` (LookupContact inlined, m_bRemoved = true,
m_pUnit = 0, the selection cleared, Selection_OnContactRemoved 0x4b8650, m_pSubObj = 0), written after UpdateClosest on its sweep
(MC_L2) with 15 `//` pad lines dropped at the TU end: **MATCH** (+1, 100 bytes). And cl emits unreferenced out-of-line copies of the
`static inline` helpers LookupContact/InfoName (/OPT:REF drops them; fullcheck counts them as the member's code): `inline`
without `static` (FITTED, item 95) makes them external COMDATs with no address. Every function then sits at its sh3.exe address
in the simulated layout (end 0x4b3f7c).

**Late callee-saved saves (probes, re/build only):** cl 13.10 shrink-wraps: a register whose every use lies inside a guarded
single-entry region (a loop behind its zero-trip test) is pushed at that region's entry and popped at its exit (`a3`: edi for a
loop-only pointer IV after the guard); when no callee-saved register is needed before a join block, all pushes move to the join
(`b1`); once any register is pushed at entry, a register first used after a join is pushed at entry too (`b2`). So sh3.exe's
FillSailors (esi at the table-store block, ebx before the loop) means ebx carries only loop values there and nothing before
the block needs a saved register: find what our compile keeps in ebx before the loop (lever for the next pass, not measured).

**Apply to:** a split TU without `__LINE__` users: sort its definitions into address order first, then ladder the rest; a TU
whose `??_G`s must sit in different sweeps: one through the global `??3` (item 105), others through class operator deletes;
a late push in sh3.exe: the register's uses lie only in the region after that point.

## 119. The layout walk as a scan (gapwalk.py): no unannotated sh3.exe function is left; a split TU without `__LINE__` users sorted into address order (MisTargeting) and a header inline defined as a plain member after its sh3.exe predecessor (MisUnitsConfig) are in order; a template class's `??_E` adjustor thunk is emitted right after the first compiled user of its vftable; a callee-saved push follows block starts, not live ranges  -- SOLVED (MisTargeting order 4 -> 0, MisUnitsConfig 2 -> 0) / MEASURED (pb28 pass)

**Scan (re/experiments/tieclass/gapwalk.py).** Per TU-map row, every image annotation (any TU) covers the code reached by
recursive descent from its address (jcc/jmp targets, `jmp [r*4+T]` tables read while the entries point into the function,
byte index tables), bounded by the next annotation; a `jmp` to another Ghidra/annotated entry is a tail call, not the
function's code. Residue that is only int3, alignment filler (nops, `lea r,[r]`, a short jmp over them) or a Ghidra `Catch@`
funclet is dropped. `--ignore ADDR` re-finds pb27's RemoveContact 0x4b3120 (100 bytes, callers 4ba2b0/4ba340/4baf60); `--strict`
also ends a descent at an aligned Ghidra entry (lists Ghidra's mid-function splits: 0x41dfc0, 0x4a5210, 0x4bac20, 0x4cf450,
0x512730, all inside MATCH/DIFF functions of the right size); `--between` walks the holes between TU-map rows.
**Result over all 151 sh3.exe TUs: no unannotated function.** The only uncovered byte inside a row is the shared empty `ret`
0x4c4d80 in MisNet's range (ICF representative of every empty function: ~CSeaEnv, MenuGroup::OnClose, ~SSaveDate, the
TMisNetMsg vftables' empty slot ..; deliberately unannotated, see game/Env.cpp); between rows only import-thunk runs
(0x4d6640-0x4d68eb, 0x50ecb4-0x50ed49, 0x517590..), the CRT (0x5175e0-0x5180ff) and row ends written one byte into the next
function (0x401650, 0x4023d9, 0x50fba0, ..: rows' inclusive/exclusive spelling, link-level, not changed).

**MisTargeting (22/23, order 4 -> 0).** No `__LINE__` user: the 26 definition blocks sorted into sh3.exe's address order
(item 118's rule; the picking structs moved with FindContactInView, the NetStream include and InfoName before RayBoxDistance),
InfoName `inline` instead of `static inline` (item 95; unreferenced here). Every function byte-identical, line count 861 kept,
anncheck 0.

**MisUnitsConfig (7/8, order 2 -> 0), natural forms.** (1) sh3.exe has GetPlayerSettings 0x4b8da0 between GetPlayerSlot and
SetupPlayerUnit; ours compiled the in-class header body first. Only MisUnitsConfig.cpp uses it, so the header now declares it and
the TU defines it as a plain member on the three blank lines after GetPlayerSlot's banner (annotation, signature, body; the old
floating annotation line became a comment): in place at sh3.exe's position. (2) RegisterUsedNames is end-phase (TVector
template members), RegisterNationNames was in place before it: reading `nation->m_lists[k][j]` through `TVector::operator[]`
(the TU's other TVector reads use it) defers RegisterNationNames behind it. Line count 1308 and `__LINE__` 52 kept; the header
lost 5 lines (no `__LINE__` there); full sh3recheck 0 losses.

**MisUnits' `??_E TMisNetMsg<0x6f>` (measured, open).** Probes (rprobe copies): the adjustor thunk is emitted right after the
first compiled user of the TMisNetMsg<0x6f> vftable and its vftable-only members, before `??_G` when `??_G` is later (an
explicit `~TMisNetMsg<0x6f>` specialisation with a 2-level late call puts `??1, GetObjectType, GetID, ??_E, ??_G` into sweep 2;
with a 1-level call it stays in place because MU_L1 precedes the template IL; defined plain after ~CMisNetObject, `??1` is in
place after GetObjectType and `??_G<0x6f>` moves behind `??_GCMisNetObject`, the thunk stays at the in-place end). A user-declared
`CMisNetObject()` with MU_L1 defined after ~CMisNetObject gives sh3.exe's .rdata order (TMisNetMsg<0x6f> vftables before
CMisNetObject's, as 0x52a0d8 < 0x52a158) but not the thunk. sh3.exe needs `??_G<0x6f>` in place and the thunk after
`??_GCMisNetObject`; no form tried separates them (moving the CMisUnitsConfig ctor/dtor definitions there: no change).

**FillSailors (late push ebx): not a value, a block start.** Our code differs from sh3.exe only in where `push ebx` sits
(ours: with `push esi` at the start of the table-store block; sh3.exe: after the stores and `n = 0`, before the loop); no
pre-loop value is in ebx in either (ebx = src in the loop, the MoveTo down-counter after it). The push goes to the start of
the block where cl places the save; with the table stores written before the 13..28 check loop the save moves to the block
after the check (sh3.exe-like position) but the stores move with them. So sh3.exe has a block boundary between the stores and the
loop that ours lacks. No change from: loop forms (`for (int n`, do/while, while, `!= 4`, `<= 3`, a count local), own loop
counters (first/MoveTo/ApplySkill loops), src/dst/j declaration points, an aggregate `touched` initializer, store order.
**PrepareCareerStart**: ours keeps g_CampaignMode in ebx (live into the officer loop) where sh3.exe keeps it in edx (scratch: no
calls); pb26's form without the quota pointer gets edx (exact 34 -> 48, n 73 -> 74); a stepping `int* q = &...cat[0].count`
(`q += 2`) gives sh3.exe's two pointer IVs and its late `push ebx` (n 73 -> 65, exact 39) but takes edi for the mode. Not applied.

**Apply to:** after any split or reorder, run gapwalk.py on the TU (and `--ignore` a known function to test the walk); a
header inline used by one TU that sh3.exe emits mid-TU: declare it in the class and define it in the TU at its position; a
late callee-saved push: look for a block boundary (a separate preheader), not for a live value.

## 120. The remaining DIFFs by tie class (classify.py): instruction moves are the largest class; loads from a call-returned pointer cannot pass stores into an escaped local, loads from a parameter can; callee-saved pushes are scheduled instructions whose order inside one save point is canonical, so only the last one sinks; FillSailors' ours-form reproduced synthetically  -- SOLVED (classification, alias rule) / MEASURED (pb29 pass)

**Scan (re/experiments/tieclass/classify.py).** Compiles every TU with DIFFs once (rank.py's rule, original extent) and aligns
ours with sh3.exe. `--ladder` finds per function the smallest mask set under which the two are identical: S (esp offsets and
the frame size), R (eax/ecx/edx), C (ebx/esi/edi/ebp), P (callee-saved push/pop dropped); for the rest it splits the residual
under all four masks into MOVE (the same instruction deleted at one place and inserted within 10 positions: a scheduling move),
COPY (a lone `mov R, R`: coalescing), FOLD (`op R, [m]` vs `mov R, [m]; op R, R`), X87 and OTHER. `CLS_CACHE=file.pkl` reuses
the compiled rows, `CLS_HUNKS=N` prints the residual hunks of functions with at most N residual instructions, `--detail` the
per-hunk classes of the unmasked alignment.

**Counts over the 136 DIFFs (2026-11-13):**
* mask-only ties (no instruction differs once registers / offsets / saves are masked): **11** -- scratch rotation R:
  CreateMapViews, CAttackTask::Attack, SetupShaders, (SR) MenuListBox::Draw; callee-saved C/RC/SRC: DrawPlayerName,
  UpdateSlider, CSubTypeList::Fill; save placement P/SP: PageEffects OnEvent, CSeaWaves::Gauss, FillSailors; slot S:
  MenuHorizListBox::Action.
* **pure MOVE: 20** (CTimer ctor, CGame::Activate, PickBoatName, DrawSubGrid, GetContactLabels, MenuEditBox copy ctor,
  CGameSim::Message, CTerrainTypes::GetType, CPageShell::Action, Update47c670, CMapWaypoint::Draw, SelectAttackTarget,
  MenuItem ctor, MenuCheckBox ctor, LoadSalvos, AddBitmap, ComputeDeckGunAim, CPageEventCamera::Draw, ExecuteCmd,
  UpdateNormals); MOVE+COPY 2, MOVE+X87 4, MOVE+FOLD 1; MOVE occurs in 107 of the 136.
* FOLD only 3 (both LoadLayout copies, CPageCareerMenu::Action), X87 only 1 (UpdateRenownInPatrol), OTHER only 8.
* residual under all masks: <=2 instructions 23 functions, <=5 39, <=10 57, <=20 79.
* First-hunk classes of the unmasked alignment: structure 62, callee-saved register 31, slot 19, save 9, scratch 8, x87 7.
So the three largest tie classes are scheduling moves (20 pure), callee-saved choice/placement (6 pure + the C/P part of 31
first hunks) and scratch rotation (4 pure; item 96).

**Rule 1 (scheduling, probes re/experiments/saveplace/q1.py, `sp.py q1.py --list`):** a copy `p[0] = a[0]; p[1] = a[1];
p[2] = a[2];` into a local array whose address escapes (passed to a call) is emitted load/store interleaved when `a` is a
call result (virtual, member or free function; `float*`, `const float*`, a struct pointer or a reference: all the same), but
all three loads first when `a` is a parameter of the function, also after the parameter itself escaped (`U(a)` first). So cl's
alias analysis knows a parameter cannot point into the frame and lets those loads pass the stores; a pointer returned by a call
may point at an escaped local. A non-escaping local is kept in registers (no stores at all). An inline helper's parameter does
not count as a parameter (the inlined copy behaves as the caller's local: ComputeDeckGunAim `VC3_(p, ap)` identical).
Case: **CrewAI ComputeDeckGunAim 0x4c1990 (pure MOVE, 4 instructions):** sh3.exe loads ap[0..2] then stores (0x4c1a59 and the
second copy); ours interleaves because ap is GetAimPoint's result. Struct copy, memcpy, aggregate initializer, reversed order,
inline copy helpers, value locals, pointer increments: identical or worse (s_deckgun.py). Open: what made sh3.exe's ap
non-aliasing (lead: the copy source was a parameter in the original, e.g. a non-inlined or differently shaped helper -- but the
call layout is sh3.exe's, so it must stay inlined; test a reference parameter of the outer function next).

**Rule 2 (callee-saved saves are scheduled; probes p1-p3.py).** cl inserts the pushes of one save point at the start of the
block (or, for a register used only inside a loop that is left to later code, at the end of the block before the loop,
`p3 A_B_post`: esi pushed after every table store, popped at the loop exit) and then list-schedules them with the block:
within one save point the pushes form a chain in the canonical order **ebx, ebp, esi, edi**; a push can sink past
register-only instructions until its register's first definition or the next push of the chain, and the last push of the chain
can sink past the frame stores to the end of the block (p2 minus1_reg / no_stm: `push edi` after `mov n$, 0`). Pops are the
reverse of the emitted pushes. So a late `push ebx` after `push esi` (sh3.exe FillSailors) cannot come from one save point:
ebx must have its own later save point, i.e. a register whose uses the compiler saw as a separate region.
**FillSailors 0x42cfe0 replica (p2.py):** the synthetic copy with the real post-loop code (`fullpost`: GetSkill line, the
`sel` else arm, the six -1 stores) reproduces ours exactly (this in ebp, -1 in edi pushed before the 13..28 check, then `push
ebx; push esi` at the store block start, ebx = src and the MoveTo down-counter). Removing the -1 stores (no_stm) or the else arm
changes the register assignment (-1 no longer in a register / this in ebx), and then the loop register is edi, last in the
chain, and sinks behind the stores -- sh3.exe's shape with other registers. Not a lever: loop/region wrappers (`do {} while
(0)` around the loop or loop + post, a block, `if (cats[0])`), the post MoveTo loop removed or moved last, an extra src use,
`n = 0` first, a non-constant bound (that one adds a zero-trip guard and the loop register is pushed behind it, item 118).
Next: the replica compiles in seconds; search it for a form that gives ebx its own save point with this in ebp and -1 in edi,
then apply to the real TU.

**Rule 3 (scratch phase drives moves, item 97 rule 4 confirmed).** In MenuEditBox's copy ctor 0x4d5880 the three moved
instructions follow a scratch phase one step further in sh3.exe after the EngAlloc call (sh3.exe ecx, dl, eax; ours eax, cl,
edx): the scheduler hoists the next load to the store that frees its register. `len` removed (member or src read: worse),
a size local, a `char*` result local, `(len + 1) * sizeof(char)`: identical (s_editbox.py). Treat a MOVE whose hunk also swaps
scratch registers as item 96 first.

**Apply to:** run `classify.py --ladder` after each pass (CLS_CACHE for repeated views); a load/store order tie where sh3.exe
loads first: check whether the source pointer is a parameter there and a call result here; a late push: count the save points
(pushes in non-canonical order = two save points) before trying statement orders; check a save-placement hypothesis in a
synthetic replica first (p2.py builds one from the real source in a few lines).

## 121. Item 120's smallest classes worked: a copy into an inline helper's own local from a pointer parameter loads first (ComputeDeckGunAim MATCH); a third store per iteration of a fully unrolled 4-trip loop moves its last iteration; frame-slot ties read as one IL reference more or less; FillSailors' push survives every replica edit  -- SOLVED (ComputeDeckGunAim) / MEASURED (pb30 pass)

**Rule 1 refined (probes build/pbhB q_dg*, sp.py):** loads-first happens when the copy *destination* is the local array of
an inline helper and the source arrives as that helper's parameter, even if the argument is a virtual-call result or a named
local copied from one (`Xi(o->Aim(), m)`, by-value or const-reference struct parameters too). The destination being the
caller's array passed into the inline (`Xj(p, a, m)`, `C3(p, a)`) stays interleaved. Without an inline only pointers derived
from a parameter (`param + k`, `&param->arr`) load first; pointers loaded from memory, function-pointer results, const
members, retyping, loops, struct temporaries stay interleaved. cl 13.10 has no `__declspec(noalias/restrict)`.
**Case: CrewAI ComputeDeckGunAim 0x4c1990 MATCH** (exact 261 -> 265/265): `static __forceinline void
DeckGunAimVector(float* aim, const float* ap, sRefTarget* t, CGunCrewTask* task)` holds p/rp and the copy/transform/sub/scale,
both AimDeckGunAtTarget copies call it with `GetAimPoint()` (FITTED small helper, no pinned entry; on the helper's line, line
count kept). SelectAttackTarget's `CEarthCoords pos(own->m_pos)` stores (vptr, m_fY) not sinking past the `[m_pHandler+0x84]`
load is the same alias class: lead = pos as the local of an inline that takes the handler/unit pointer as a parameter.

**Unrolled loops (MenuCheckBox ctor 0x4d5250):** cl 13.10 fully unrolls `for (int i = 0; i < 4; i++)` with constant bounds
(`!= 4` and do/while forms stay loops, 193 bytes). sh3.exe schedules the i = 3 stores (m_frameA/B[3]) after the m_sounds stores;
a third store in the body (`m_sounds[i] = i < 2 ? 0xff : -1`) puts them exactly there (raw 42 -> 39) but hoists sounds[0..1]:
the unrolled body's composition, not statement order, decides it (all 105 orders of the sounds/checked/focusable/m_104/m_108
stores: none better than base).

**Frame-slot ties as reference counts (item 98):** MenuListBox::Draw: sh3.exe's slot order (left, itemW, a, arrowW, .., itemH
before arrowH) is ours if itemW and itemH each have one IL reference more (or a/arrowW/arrowH one fewer); CSE'd duplicate
expressions (`x + m_w` twice, no `right` local in MenuHorizListBox::Action) do not count, so the counts are post-CSE.
MenuHorizListBox::Action: the int->float temp of `(float)(m_164 ? m_164 : tex->width)` shares top's slot (ours) vs x's
(sh3.exe): same count 4, tie order; local/ternary/if forms identical or change code.

**Callee-saved choice / placement, measured:** FillSailors (p2 replica: 14 single edits (declaration points of src/dst/last/n/j,
crew pointer, own counters, sel, branch shapes) plus loop-bound forms (local/const count, `!= cnt`, down-counting, while):
`+bx +si` always one save point; `for (n = 4; n; n--)` adds a guard label). PageEffects OnEvent: sh3.exe saves esi with
ebx/ebp at the `if (o)` block (the m_44 null exit pops esi; ours jumps one pop later); ternary/if-else/init/do-while(0)/early
return/reused-local forms of `e`: identical. DrawPlayerName (names/cam esi/edi swap) and CSeaWaves::Gauss (pop esi vs fxch
order, 9 log/sqrt spellings): identical. Helper hA (Terrain UpdateNormals: `d` before `r`, `fabs(dx0) + fabs(dx1)`, exact
337 -> 345/358; MapGrid DrawSubGrid: `ny` reused like `nx`, 90 -> 91/109) kept two closer forms; UpdateRenownInPatrol:
`m_41c += bonus` before `renown += bonus` gives sh3.exe's direct store and dead lea (1547 -> 1552 of 1554) but moves the renown add.

**Apply to:** a loads-first copy into an escaped local: wrap the copy's destination in an inline helper that takes the source as a
parameter; a late store of an unrolled loop's last iteration: look at the loop body's stores, not the statements after it.

## 122. Item 121's alias form as a scan (aliasscan.py) and combined-edit grids: a load passes the stores into an inline's own local only through a by-value parameter of that inline, whose argument load then moves to the call site; save points and x87 add chains are canonical under every probed 2-3 edit combination  -- MEASURED (pb31 pass)

**Scan (re/experiments/tieclass/aliasscan.py, CLS_CACHE as classify.py).** Aligns every DIFF on the fully masked form,
clusters differing hunks (gaps of at most N equal instructions, `--win`, default 6), keeps the pure reorders that hold loads
and stores, and types them on the unmasked form (L load from non-frame memory, S frame store; `--any` any store). Over the 135
DIFFs: 28 windows in 11 functions (orig-LF 11, ours-LF 17); with `--any` 31 in 13. Same-size cases: SelectAttackTarget
(orig-LF), SubCmd ExecuteCmd (two orig-LF windows: `this->m_sub` + vptr loaded before the `fstp`/reload of a float passed as
its bits), CMapWaypoint::Draw and scene SetupSky (ours-LF); the rest sit in functions of other size (PageLoadCareer, gameinfo
Serialize, SunHalo, Sensors, TerrainMaps, RadioReports, PageTorpedo).

**SelectAttackTarget 0x4c4490 (probes build/pb31 sat1-5.py, 21 forms).** sh3.exe loads `[handler+0x84]` and pushes the
GetUnitHeading arguments before pos's vptr/m_fY stores. With the handler as a *by-value* parameter of the inline that owns pos
(`SelectAttack(.., CCrewMsgHandler* h)`, also as a two-level inline whose inner one takes pos by reference) the two stores do
sink past `push esi; push eax` as sh3.exe -- but the argument `own->m_pHandler` is then loaded at the call site, ahead of the
pos copy (n 4 -> 20, size 601 -> 600). The unit pointer as the parameter, a reference / pointer-to-pointer parameter, an inline
heading helper (`HeadingOf(h|o|p)`), handler/unit locals, the heading first, `pos = own->m_pos`: identical or worse. So the
original load passes the stores without being an argument: open.

**ExecuteCmd 0x512570 (sc1-4.py, 18 forms):** the periscope-height bits (`*(unsigned*)&h`, `(unsigned&)h`, a union, an inline
FloatBits(float | const float&), an inline SendHeight(Submarine*, int, float)) and GetOrderSpeed's `*(int*)&speed` (same
spellings): all identical; a `Submarine* s = m_sub` local changes the registers.

**FillSailors replica grid (re/experiments/saveplace/p4.py: 21 atoms, all singles, pairs and triples, 1350 compiles).** The
only form with sh3.exe's save shape (`+di .. +si S* +bx`) is `dst > last` for `dst == last + 1`, in every combination it
appears in (118 HITs) -- not a lever: it changes the exit test (sh3.exe's `inc edx; cmp eax, edx; je` after the loop is the
equality) and removes the inc/cmp block. Every code-neutral pair/triple (declaration points of n/src/dst/last/sel/crew/j, own
counters, `do {} while (0)`, down-counting, the touched init as a loop, cats first, crew direct, extra braces, swapped/negated
tests, a split test, a while search, `< last + 1`) keeps `+bx +si` as one save point. The exit block after the search loop is
what decides ebx's save point.

**PageEffects OnEvent 0x46c160 (pe1-3.py, 9 atoms: inline FindEmitter helpers (return / result / guard forms), `e = 0` then
an if, level hoisted out with the `level != 0` block after the condition, ev at the top / before cam, a while search for o,
e at function scope, an `m_44` local; all singles, pairs and triples without exclusive pairs, 62 compiles):** identical
(camlate is worse). sh3.exe's three failing tests jump to one `pop esi` exit (0x46c2df); jump threading merges them before
save placement in every form.

**Other item-121 targets (probes, not applied):** MenuListBox::Draw (itemW/itemH/left definition orders, hover-test
spellings, `-10.0f + itemW`: identical or worse); MenuCheckBox ctor (frameB first, `m_sounds[i] = -1` in the body then the
0xff pair, an if/else body store, a second loop over sounds, chained stores, a `&m_frameA[i]` pointer: none moves the i = 3
stores without moving others); UpdateRenownInPatrol (24 + 4 spellings of the three bonus blocks: `m_41c = m_41c + bonus`,
`bonus + m_41c`, `renown = bonus + renown`, a `float&` / `float*` to m_41c, no bonus local, a temp sum: the x87 code is
byte-identical in all -- the add chain is canonical, only the statement order moves it).

**Apply to:** run `aliasscan.py` with classify's cache after each pass; for an orig-LF window, check whether the load that
passes is through a by-value inline parameter in sh3.exe and whether its own load would then sit at the call site; for a save
point, change the block structure (exit tests), not the declarations.

## 123. A search whose "not found" is folded into a result variable (`iOff = i == last + 1 ? -1 : i`, the TU's FindEmptyInl) gives a register its own later save point: FillSailors MATCH; OnEvent, SelectAttackTarget, CMapWaypoint::Draw, SetupSky, Gauss canonical under every probed form  -- SOLVED (FillSailors) / MEASURED (pb32 pass)

**Rule (probes re/experiments/saveplace/p5.py, build/pb32 fs1-2.py).** sh3.exe's search exit `inc edx; cmp eax, edx; je
err; cmp eax, edi; je err` is the same code for `if (dst == last + 1 || dst == -1)` and for a result variable that maps the
fall-off-the-end index to -1 and is then tested once (`int iOff = dst == last + 1 ? -1 : dst; if (iOff == -1)`, the
if / if-else / reassigned-`dst` spellings, or an inline helper returning -1). Jump threading gives both the same blocks, but
only the result-variable forms move the loop register's push to its own save point at the loop entry (`push esi ... table
stores ... push ebx`), sh3.exe's shape. Found flags, goto exits (to the error block or past it), `else` tails, nested ifs and
an out-parameter helper keep the single save point. So the save point reads the CFG as built from the source, before
threading. The WriteMessage text ("iOff = -1") named the variable.
**Case: PageBarracks FillSailors 0x42cfe0 MATCH** (exact 239 -> 256/256, raw 85 -> 0): `int iOff = FindEmptyInl(0);`
(the TU's existing inline, which its siblings already call before the same "iOff = -1" message) in place of the
hand-written search. Natural form, no device, no pinned entry; PageBarracks has no `__LINE__` user (11277 -> 11273 lines,
anncheck 0).

**Measured, canonical (same code and save shape in every form):**
* PageEffects OnEvent 0x46c160 (pe1-5, 29 forms). sh3.exe pushes ebx, ebp, esi as one save point at the `if (o)` body.
  Tried: nested ifs, goto fail (and `||`), a return variable, parent and `m_44` locals, `e = NULL` then an if (also
  nested), a ternary `e`, a parent ternary / if, a copied `void*` result, else-if and `!(.. || ..)` shapes, `level`
  hoisted out of the emitter block with a 0.0f default (also combined with a merged `e`), `!o` early return, a while
  search, ev at the top, cam after ev. Early returns change the code. The result-variable lever has no analogue here.
* SelectAttackTarget 0x4c4490 (sat1, 6 forms): a two-level inline, the outer one owning `pos` and passing
  `own->m_pHandler` / the unit / `own` / `&own->m_pHandler` into the inner one. The handler forms are worse (n 6, exact
  144); the unit form keeps the first hunk and shifts later scratch registers. `own` and `void**` are identical.
* CMapWaypoint::Draw 0x4ad050 (wp1-2, 13 forms): MapX/MapY inline helpers (with and without a `(float)`, initial, loop
  and final DrawLine), `dist` first or at the top, a coordinates local, `*(scale + 1)`, `0.0f`, a separate sy
  assignment: identical, or the final helpers worse. Loads through an inline's pointer parameter still pass the
  `dist = 0` frame store.
* scene SetupSky 0x4d6dd0: both windows are scheduling ties, not alias cases. One is the ColorToQuat IAT pointer load
  two stores later in sh3.exe. The other is the default-fog block's 1.0f `mov eax` and SetDefaults' `lea ecx`, which are
  late in sh3.exe and hoisted to the block top in ours. Not probed further.
* CSeaWaves::Gauss 0x504800 (ga1, 8 forms): `c * r`, one expression, `-2.0f * l`, an angle local, logf/sqrtf, a
  result temp. `pop esi` stays after the fyl2x `fxch` (sh3.exe: before it) or the code changes.

**Apply to:** a DIFF whose only hunk is a callee-saved push or pop at the wrong save point, near a search loop: check
whether the TU has a search inline returning -1 (FindEmptyInl-style) or whether a message names a result variable, and
fold the "not found" test into that variable before trying declarations or statement orders.

## 124. Item 123 as a scan (searchscan.py): no other DIFF has a pure save-placement hunk at a search exit; OnEvent's `if (o)` body is canonical over 420 block shapes; an inline vector setter fixes SetupSky's default block (the TU's own helper idiom); the MOVE singles stay canonical  -- MEASURED (pb33 pass) / closer: scene SetupSky

**Scan (re/experiments/saveplace/searchscan.py, reads classify.py's CLS_CACHE).** Per DIFF: aligned hunks (registers and
esp offsets masked) holding a save or restore (a push of a callee-saved register not written earlier in layout order, a pop
followed only by pops and ret/jmp), the binary context of each in sh3.exe (LOOP / POSTLOOP within N instructions of a back
edge / EXIT near a conditional jump to a pop/ret block) and the source context of the body (SEARCH: a loop with `break`,
M1TEST: `== -1` / `== x + 1` tests, MSG: a string naming `x = -1` / "not found", H: a called TU inline that returns -1,
TUM1: such an inline exists but is not called). `--show ADDR` prints one alignment with the saves marked. Over the 134
DIFFs: 30 functions with save hunks, 14 candidates. Only PageEffects OnEvent has nothing but save hunks (FillSailors is
solved); the others carry 7-869 more differing instructions, and their save hunks follow a register choice (FillSecondOfficer:
this/-1 in ebx/edi vs edi/ebx; PopOrder: sh3.exe keeps 0 in esi from the entry), a reloaded parameter (CSubTargeting::Init),
a duplicated early-return epilogue (CRadioMessageList::Load) or a frame shape. The search-exit form has no analogue there.
Result-variable forms tried anyway: FillSecondOfficer (4 forms: the search split from the assignment, iOff in the loop,
`i == 10 ? -1 : i`, `i = -1`: worse), DrawPlayerName (6 forms: NULL-then-if, nested, inline helpers returning NULL, geom
first, test order: worse or identical), UpdateSlider (`int cur = count ? list[0] : -1` with `cur == -1`: worse, the
member store is re-read in sh3.exe), CSubTypeList::Fill (no search; its hunks are the loop-end store order).

**PageEffects OnEvent 0x46c160 (re/experiments/saveplace/p6.py: the whole `if (o)` body rebuilt from atoms in a copy of
the real TU, 420 compiles).** 24 condition shapes (`&&` with and without `!= NULL`, nested ifs, `if (A && B) { e = C; if
(e) }`, a C++ condition declaration `if (CEffectEmitterK* e = ...)`, `do { .. break; } while (0)`, an else arm, `while ..
break`, a ternary, `e = NULL` then an if, if/else, m_44 and parent locals, goto, `switch (0)`, three inline helpers, and the
loop variable `o` / one local / `e` itself reused to walk m_44 -> parent -> emitter) x braces x 3 level tails x 3
declaration points: every form without an early return gives the same code and ours' save shape (`push esi` 7 instructions
after the m_44 load; sh3.exe 2). A `return false` inside the body (`if (level == 0.0f) return false;`) moves every save to
the entry (n 19). So the shape of the conditions is normalised before save placement; what puts esi into the `if (o)`
save point is not in the condition structure, the variable reuse or the declaration scope. Open.

**SetupSky 0x4d6dd0: the default-fog window was a helper (applied, exact 235 -> 237/239, raw 101 -> 11).** sh3.exe stores
m_fogAbove.start before it loads the shared 1.0f into eax and sets `lea ecx, m_water` just before the last store. Writing
the two water colours through `SetVector(v, x, y, z)` (Terrain.cpp's inline, added as a one-line inline beside scene.cpp's
VecCopy / VecDiff) gives sh3.exe's block exactly; the fog stores through a `SetFogInl` helper (raw 70) or both (32) are
worse, an aggregate-initialised SFogParams local adds code. 15 upstream forms (no ctl/sea locals, `__max` as a ternary,
no cam local, env at the top, a fog-distance local, Quat references, a sun search without break, an inline copy of the sea
parameters, const env, a Quat* local) leave the other window (the ColorToQuat IAT load two stores later in sh3.exe). Like
the inline-helper cases of items 97 and 121: the helper's parameters change the IL of the stores, not the values.

**Measured, canonical:** CSeaWaves::Gauss (14 upstream forms: u1/c through unsigned temps or split adds, an angle local,
log/sqrt casts and double arguments; 63 downstream log x sqrt x return combinations: `pop esi` stays after the fxch; only a
`float g = r * c; return g;` temp moves `add esp, 4` past fldln2, not the pop); CTimer ctor (an inline reset helper,
ZeroMemory, `&m_total[0]`, frequency / 1/f locals, the operand order of the frequency sum: identical); CGame::Activate (a
sound / id / hWnd local, else form, `!= 0`, casts: identical; `if (!active)` first changes the layout. sh3.exe's KillTimer
hWnd takes eax after `push eax`, one rotation step behind ours from there on: one temp fewer upstream than any form tried);
PickBoatName (pre-increments, `= x + 1`, comma and ternary arms inside the FITTED identical-arm device: identical; a
reference to m_count worse).

**Link-driven source items (pb33).** One class per vtable/function set is code-neutral when the inline ctor/dtor keep their
store order (CMisDestroyedList -> CDestroyedUnits, SShowSweep -> CMessageFinder with a second ctor for the `m_enabled = 0`
form; a class moved out of the Pages PCH header into its own header costs no Pages MATCH). A header inline that other objects
call out of line is not removable for them: MisEvTrigObj and MisContacts compiled with IsSubmarineType/IsSurfaceType/IsAirType
as declarations lose three MATCHes (item 116: c2 uses the callee body for registers), and PageMuseum's out-of-line copies as
`inline` are no longer emitted (two losses). The LNK2005 needs Museum's copies as emitted ANY COMDATs.

**Apply to:** run `searchscan.py` with classify's cache after each pass; a store block of constants where sh3.exe keeps the
register loads late: try the TU's (or a sibling TU's) inline setter for the array members before statement orders.

## 125. A callee whose body c2 knew but that sh3.exe calls out of line in another object is an inline under another name, folded by /OPT:ICF into that object's copy: the unit-type helpers are declarations for sh3.exe, MisEvTrigObj / MisContacts call if-form `IsSubmarineClass` / `IsWarshipType` .. inlines; MisUnits' last break is the `??_E TMisNetMsg<0x6f>` thunk  -- SOLVED (type-helper link blocker) / MEASURED (MisUnits order; pb34 pass)

**The evidence.** PageMuseum.cpp defines IsSubmarineType .. IsOrdnanceType out of line (0x4672e0..0x467360, `mov al,1` if-form, no
caller in Museum), so its copies are /Gy NODUPLICATES COMDATs; any other object defining the same names (SimExternalData.h's inlines,
selection ANY) is LNK2005 at link 7.10 (sh3exe-link.md). With the header's helpers as declarations, MisEvTrigObj
UpdateTonnageObjective 0x4b5820 / UpdateTonnageTrigger 0x4b5af0 and MisContacts UpdateContact 0x4b3710 lose MATCH: sh3.exe keeps
`obj->m_nArg2` in ebx across the three calls (`mov ebx,[edi+0x2c]; cmp ebx,2 .. cmp ebx,1`), ours reloads it after each call
(`cmp dword ptr [edi+0x2c],1`). c2 caches a field of a pointer parameter across a call only when it knows the callee does not write
memory, i.e. from the callee's body (item 116). So the original object had the bodies and still called 0x4672e0: the bodies were
inlines that cl did not inline (cl's budget declines them here, as with the header's same-named inlines) under **other names**, whose
COMDATs (selection ANY) are byte-identical to Museum's and folded into them by /OPT:ICF (the survivor was Museum's). Every other
caller of the helpers (CrewAI, RadioReports, NavMap, SM_Mission, MisUnitsConfig, MisTargeting, MisFight, ContactSettings,
RecognitionManual) matches with a declaration: those objects did not know the bodies.

**Applied (no logic change, all MATCHes kept).**
* SimData/SimExternalData.h: the five helpers stay inline under `#ifdef SIMDATA_EXPORTS` (SimData.dll's view; its preprocessed tokens
  are unchanged) and are plain declarations otherwise; 8 of the blank lines before StrDup absorb the new lines (143 lines, StrDup's
  `__LINE__` stays 112). LF kept.
* Mission/MisEvTrigObj.h: the three declarations (lines 186-188) become one-line if-form inlines `IsSubmarineClass` / `IsWarshipClass` /
  `IsMerchantClass` (same line count, CRLF), used by IsExcludedBySide and by MisEvTrigObj.cpp's two tonnage filters (4 call lines).
* Mission/MisContacts.cpp: `IsWarshipType` / `IsMerchantType` if-form inlines on two of the blank lines before UpdateContact (lines
  300-302; 1440 lines, `__LINE__` 312/415 unchanged), used by UpdateContact.
* The new COMDATs are byte-identical to sh3.exe's 0x4672e0 / 0x467300 / 0x467320 (checked on the compiled objects: 20/19/24 bytes, no
  relocations). sh3match infers their address from the call relocations but does not compare code it infers: compare the bytes
  directly whenever a MATCH calls an unannotated same-object COMDAT.
* After the change no sh3.exe object defines `?Is{Submarine,Surface,Air,Land,Ordnance}Type@@YA_NH@Z` except PageMuseum (dumpbin
  /symbols over the 191 buildtus objects; before: NavMap, RadioReports, CrewAI, MisContacts, MisEvTrigObj, MisTargeting,
  MisUnitsConfig, SM_Mission as well). IsOrdnanceType (Museum 0x467360) had the same conflict (CrewAI, RadioReports, MisTargeting,
  MisContacts) and is included.
* Real link (run_members, SH3_FIT_DROP_SHADOWED off) of the default members + PageMuseum + MisEvTrigObj: **links, no LNK2005**, original
  size (it flips six of the tracked groups, as the other unsearched sets do). In that link the new `IsSubmarineClass` group keeps
  MisEvTrigObj's copy (placed in its range) where the original kept Museum's: a new ICF fold group for the link model (qsort race).
  Adding MisContacts gives LNK2001 `??0CMuseumUnitScene` (the CContactsManager ctor 0x4b2e80 under PageMuseum's / Game.cpp's alias
  names; alias-decisions.md: needs `class CPlatformsInfo` in Game.h), not a type-helper error.
* Side effect: RadioReports AddContact 0x491f70 (DIFF) without the bodies: raw 753 -> 828, exact 490 -> 475, n 59 -> 54 (mixed; both
  body forms give the old numbers). Left as a declaration like the TU's matching callers.

**MisUnits (fullcheck's only break, measured, open).** The object's order differs from sh3.exe's in one function: `??_E TMisNetMsg<0x6f>`
(0x4b9f50, 8 bytes) is emitted right after `??_G TMisNetMsg<0x6f>` (0x4b9e40, the template block that follows GetObjectType); sh3.exe
has it after `??_GCMisNetObject` 0x4b9f00 (ShowUnitObject and the CMisNetObject dtor between). Grids (rprobe copies): ShowUnitObject /
~CMisNetObject with and without their late calls, a TMisNetMsg<0x6f> `operator delete` specialisation (C2908: already instantiated by
MisNet.h's classes), an inline dtor specialisation with and without a late call before ShowUnitObject (moves the thunk ahead of `??_G`
and pulls the TNetMessage block forward: new breaks), dead references to the dtor / delete / GetID in an unreferenced function at
two places: `??_G` and the thunk never separate except under the dtor specialisation. The TMisNetMsg<0x6f> / CMisNetObject template
copies are this object's: their vftables 0x52a0d8 / 0x52a144 / 0x52a158 lie in MisUnits' .rdata range and hold `??_G` 0x4b9e40 /
0x4b9f00 and the thunk 0x4b9f50, so the original object emitted every inline slot function too; the slots 0x4c4d60 (MisNet),
0x4e4270 (gameinfo) and 0x482590 (NetSession) are ICF survivors elsewhere, i.e. MisUnits' original copies lost the qsort race. No
other TU should emit them; the +0x90 at link is the same race as SaveMsgs / NetSession.

**Apply to:** a MATCH that breaks when a same-name inline becomes a declaration while the call stays out of line in sh3.exe: give the
TU an if-form (or whatever form matches the survivor's bytes) inline under another name and check its bytes against the survivor; a
header helper that one object defines out of line must be a declaration for every other sh3.exe object.

**Item 120's list, rank order (helpers, pb34).** menubase MenuItem ctor 0x4cc920 **MATCH** (raw 39 -> 0): the six m_from / m_to zero
stores through a TU-local `ClearVec3(v) { v[2] = 0; v[1] = 0; v[0] = 0; }` (FITTED, items 97/121/124: an inline helper's own stores
move `pop edi` behind them; menubase.h's SetVec3 order leaves 4 bytes) and `strcpy(this->name = p, name)` (FITTED, item 49; the name
store after the source load). MapTools CMapWaypoint::Draw 0x4ad050 **MATCH** (raw 18 -> 0): the five map-coordinate expressions as
`(float)(scale[k] * m_dX) + off[k]` (item 56's code-neutral cast on the product, FITTED). MapGrid DrawSubGrid 0x49b860 closer (raw
29 -> 19): `float x = x0; int cy = cntY;` before `float y = y0;` (the home slots); left: ny/nx in ebx/ebp swapped. Measured, canonical:
UpdateMouse (`ja` vs `jne`, ~40 spellings of the first test), MenuHorizListBox::Action, MenuEditBox copy ctor, MenuCheckBox ctor,
Ease, MenuListBox::Draw, DrawBitmapRotated, CTerrainTypes::GetType (21 forms), CWaterObject::SetupShaders, CSubTypeList::Fill,
CMapRuler::OnClick (~20 loop forms: rotated 91 or unrotated-aligned 89 bytes, the original 86 unrotated unaligned),
CTerrainSector::UpdateNormals (a FITTED `(float)(dx0 - dx1)` gives raw 48, not applied). Note: build/sh3recheck.py does not glob
src/menubase (pass a menubase-aware copy for those TUs).

## 126. Full links need one decorated name per address: a sweep of every object's undefined externals against the names other objects define at the same sh3.exe address finds the alias views that a blob hides (CContactsManager ctor, g_StartDate, 18 more); a recheck must delete stale reports; MisUnits passes fullcheck (template ??_G in place through explicit dtor / operator delete specialisations); DrawSubGrid / GetContactLabels / LoadSalvos canonical  -- SOLVED (Museum + MisEvTrigObj + MisContacts link, MisUnits order) / MEASURED (pb35 pass)

**Why a blob hides an alias.** A blob member defines the names the MATCH reports bind to its addresses, so a full member's
reference to `??0CMuseumUnitScene` (PageMuseum's view of the CContactsManager ctor 0x4b2e80) resolves as long as MisContacts is
a blob; once MisContacts is full its object defines only `??0CContactsManager@@QAE@PAPAUsRuntimeInstance@@PAUSOwner@@PAVCPlatformsInfo@@@Z`
and the link stops with LNK2001 (also from the G.SH3_Game blob, which named the address after the same view). The scan
(pb35 scratch undefscan.py): every buildtus object's undefined externals that no object defines, with the report addresses of
the name and the names other objects define there. 77 such (name, address) rows before, 53 after: 24 resolved by 20 renames to the
definer's name and parameter types with casts at the call sites (alias-decisions.md "pb35"), the rest are signature conflicts, ICF folds or shared-header
cases listed there.

**Decoration details that decide the fix.** The class key of a pointer parameter is part of the name (`PAVCPlatformsInfo`:
Mission's `class`; Game.h's member said `struct`, so Game.h's `m_platforms` became `class CPlatformsInfo*`), a data global's
type is part of its name (`?g_StartDate@@3U_SYSTEMTIME@@A`: the users' `SGameTime g_MissionStartTime` became `extern struct
_SYSTEMTIME g_StartDate`, the definer since the pb27 MisUnits split, its .bss hash order kept), and MSVC keeps the first-seen
key of a type in a TU (a Pages-PCH forward declaration fixes it for every page). A view that a shared header already defines
cannot be renamed in one TU (Game.cpp sees PagesG_ext.h's `struct CSubTargeting`, so its CGameE0 view of the CSubTargeting
ctor/dtor stays). None of the 20 changed any code (full sh3recheck 156 TUs, 0 losses; the decorated names were checked on the
compiled objects).

**Check pitfall.** build/sh3recheck.py reads the TU's report after sh3match; when the compile fails the previous report is
still there and the TU passes. The pb35 copy deletes the report first: a C2011 redefinition in Game.cpp had passed two full
rechecks that way.

**MisUnits passes fullcheck (helper, applied; 51/51, every function byte-identical, 92/92 sections).** A template's `??_G`
waits for the template members it inlines (`~TMisNetMsg`, the class `operator delete`), whose IL is at the TU end, so
`??_G TMisNetMsg<0x6f>` sat in the end-phase template block with its adjustor thunk right behind it. Explicit specialisations
of both, defined `inline` on the blank line before GetObjectType (MisNet.h's bodies), compile `??_G` in place (sh3.exe
0x4b9e40). When a template vftable's first user is compiled in place, its thunk is queued to the end of the in-place phase,
after the sweep-0 helpers; so ShowUnitObject and ~CMisNetObject lose their MU_L1 calls and are in place too, and the thunk
follows `??_GCMisNetObject` (0x4b9f50). `operator delete<0x6f>` and `~TNetMessage<TMisNetMsg<0x6f>, 7>` are C2908 in the
TU (CUpdateLogicMsg already instantiated them), so MisNet.h gets a declare-only opt-in `MISUNITS_ORDER` (empty by default,
placed before CUpdateLogicMsg; three comment lines merged, 317 lines kept; other includers' tokens identical) and
MisUnits.cpp defines `~TNetMessage<..0x6f..>` with a late MU_L1 after ReleaseGroup (without it the TNetMessage block moves
into sweep 0 and takes the thunk). All FITTED, no code; no pinned entry (order only). Tried before: an own PCH (3-4 breaks),
the dtor specialisation alone at depths 0-2 (1-4 breaks), header-declared GetObjectType/GetID specialisations, a qualified-dtor
vftable user: no. Note: the header opt-in reorders MisNet.cpp's pointer-tied 14-thunk batch in fresh compiles (MATCH 260/260
and its 8 fullcheck breaks unchanged); compare MisNet's thunk bindings before its next refresh.

**Measured, canonical (pinrun, in place):** MapGrid DrawSubGrid 0x49b860 (35 forms: the ny/nx count statement order, 14
spellings of the ny count, `cnt` locals, while/down-counting loops, `(float)` divisors, the cy copy's position, dy first:
ny stays in ebp and the nx count in ebx, or worse); GetContactLabels 0x4a51f0 (heading/time/speed locals, int casts:
identical or worse; the FormatMapTime argument loads are an item 96 phase); LoadSalvos 0x47fce0 (the name local's
position, `{0}` initialisers, key first, no name local: the key zeroing keeps its own `xor`, raw 24 at best).

**Apply to:** before promoting full members, run the undefined-externals sweep over fresh objects and rename the views at
every remaining alias address whose definer is (or will be) full; rechecks must not trust a report a failed compile left.

## 127. The pb35 alias leftovers resolved by declarations in the shared views (a view's size must equal the definer's when callers `new` it); a header inline cl declines to inline is a plain call under its own name; a pointer-tied thunk batch needs its annotation table re-permuted after any header change; ATL template members and the MOVE singles stay canonical  -- SOLVED (7 alias sets, MisNet bindings) / MEASURED (pb36 pass)

**Aliases (alias-decisions.md "pb36"; no code changed, full sh3recheck 0 losses).** CGameE0 = CSubTargeting: PagesG_ext.h's view
(seen by Game.cpp through MenuPages.h) declares the MisTargeting ctor/dtor and is padded to 0x28 bytes, because Game.cpp's `new`
takes `sizeof` from the view; the Pages PCH headers that changed (Game.h, _pending_game_decls.h) flipped no slot tie (item 105).
IGamePanel(int) = the SH3Commands ctor, declared with the 0x6dc size in _pending_game_decls.h. CCampaignRadio = CRadioMessageList,
a view guarded by the real header's include guard (`#ifndef CAMPAIGNRADIOMESSAGES_H`) so the definer's TU, which includes both
headers, sees one class. UpdateContact / LockTDC / Selection_GetWorldPos(CEarthCoords*) take the definers' types with casts at the
calls (pointer conversions at offset 0 or between unrelated classes: no code).

**SimStrDup = StrDup (measured, natural).** SimExternalData.h's inline StrDup called directly in MisUnitsConfig.cpp is not
inlined by cl (/Ob1; SetupPlayerUnit and ApplyPlayerNames stay byte-identical, 749 / 397 bytes): the object calls and emits its own
ANY COMDAT `?StrDup@@YAPADPBD@Z`, which the link drops for Game.obj's 0x403e00. So an out-of-line call to a header inline in
sh3.exe is the inline's own name whenever cl's budget declines it; test before inventing another name (pb35 assumed the opposite).

**MisNet's thunk table.** The 14 + 1 TMisNetMsg adjustor thunks are byte-identical up to their jmp target, emitted in a
pointer-tied order and bound by sh3match in annotation-line order (item 109). After pb35's MisNet.h opt-in a fresh compile emitted
them as 70,73,6f,7d,76,7a,79,72,7c,71,74,75,78,77,7b, so the committed table bound 11 thunks to other classes' addresses with MATCH
260/260 still reported (the stale progress report hid it). The 15 lines are permuted to that order (re/experiments/vftorder/mn_thunkperm.py:
each line keeps its address and jmp text); vftable_check on the fresh object is 0. Rule: after any change to a header MisNet.cpp
includes (MisNet.h, MisUnitsConfig.h, NetStream.h ..), rerun sh3match and compare the `??_E` bindings with mn2_thunks.py's table
(fresh report vs progress: re/experiments/... cmp of symbol per address) before refreshing progress. MisNet's fullcheck breaks stay
10 in place (8 in the thunk batch, GetInterface, GetPhysicalDest; span 0x1a short).

**PageComMain (measured, open).** Three inversions in the ATL template block: `CAtlREMatchContext::Initialize` 0x4892a0 compiled
right after FixupMatchContext (sh3.exe: second sweep, after ~CSimpleStringT 0x489280), the two GrowBuffers swapped, and
~CAtlREMatchContext before ~CSimpleStringT. An explicit `inline` specialisation of Initialize (the ATL body) before Validate,
with 0, 1 or 2 levels of late calls: Initialize does not move and three more breaks appear (6 total). A specialisation is not
the lever for an in-class template member here.

**Rank-order singles measured canonical (pinrun, in place):** PageShell Action 0x4119a0 (the m_170[slot] record stores and
the scratch phase one step off; `kind[i] * 4 + j`, a kind local, `<< 2`, a MenuStatBmpArray* or record pointer, store orders: identical
or worse); NavMap AddBitmap 0x4a5a10 (crop[0][3]'s fadd/fstp among the integer stores: operand order, early/late statement,
`+=`, a local, a `(float)` cast or redundant parentheses (both change code, item 51): identical or worse). RadioReports
SendContactReport 0x492a30 is a frame-slot + callee-saved + epilogue mix (not a single tie).

**Apply to:** an alias whose caller `new`s the view: give the shared view the definer's size and declare the ctor there; a
guarded view when the definer's TU includes both headers; a header inline under another name: first measure whether cl inlines
it at all; after header changes that reach a TU with byte-identical twins: recheck the bindings, not only the MATCH count.

## 128. Bindings re-derived from independent keys (re/tools/bindcheck.py, run by build/sh3recheck.py): no mis-binding left in any sh3.exe TU, every twin swap detected; MisNet's thunk batch order is a c2 heap order moved by IL-borne header-path lengths, not by c1 declarations; PageComMain's three ATL inversions share one late callee (`CAutoVectorPtr<void*>::Free`)  -- SOLVED (binding check, PageComMain order 3 -> 0) / MEASURED (MisNet thunk batch, scene CGameSim::Message; pb37 pass)

**Binding check (re/tools/bindcheck.py, tests/test_bindcheck.py).** sh3match binds byte-identical twins by reloc consistency
and then by annotation-line order (item 109); when the twins' relocations name symbols nothing binds (a thunk's `jmp ??_E<X>`),
a wrong order still reports MATCH (pb36's MisNet thunks). bindcheck re-derives each MATCH of a fresh report from keys the
binding step did not use: every relocation of the bound function names a symbol at the address the original bytes encode; a
symbol bound anywhere (this report incl. DIFF bindings, another TU's report for external names, the import table) must be
bound there; an unbound function of the object must match the original bytes there and its relocations are followed
recursively (thunk -> `??_E` body -> its vftable store -> ...); an unbound data item (vftable, RTTI, literal) must match the
original bytes and its slots are followed the same way (a slot naming a bound function must hold its bound address); and two
MATCHes may not encode different addresses for one unbound symbol. A contradiction blames every binding it involves (the root,
the contradicted binding, the one bound at the encoded address; twins first). Twins = MATCHes whose compiled bytes with
relocation fields masked are equal within the object. sh3match now keeps the object when `SH3MATCH_OBJ_DIR` is set (default
off); build/sh3recheck.py sets it, runs bindcheck on every fresh report and counts `MISBIND` lines as a loss; it also prints
`REBIND` when the fresh report binds another symbol at an address than re/progress does (pb36's stale-report case).
* Result over the 156 TUs: 524 MATCH twins, **0 contradicted bindings** (so no TU besides pb36's MisNet had a silent
  mis-binding). Coverage (pb37 scratch coverage.py): each of the 419 adjacent twin pairs swapped in a copy of its report is
  reported (419/419); the rotated MisNet thunk table (pb36's failure mode) is reported (15 thunks + the `??_G`s whose vftable
  slots contradict them). The first version also followed DIFF bindings' bytes and reported 148 false contradictions: a DIFF
  binding is a key (its annotation's address), not a byte claim, and an unbound copy that differs from the original is no key
  either way.

**MisNet's thunk batch (measured, mechanism; open).** In-place probes (pb37 scratch thunkprobe.py, MisNet.cpp restored and
hash-checked after each compile): 0-400 extra unused declarations, identifier lengths 1-300 and 0-40 inserted lines leave the
15-thunk order unchanged (70,73,6f,7d,76,7a,79,72,7c,71,74,75,78,77,7b): the order is not set by c1's symbol tables or line
numbers. The spelling of one include changes it: `"MisNet.h"`, `"./MisNet.h"`, `".\MisNet.h"`, `"MISNET.H"`, `"././MisNet.h"`
keep it; `"../Mission/MisNet.h"` and `"../../src/Mission/MisNet.h"` give one other order, `"../" + "Mission/../" * k +
"Mission/MisNet.h"` gives a new order every second k (k = 2/3, 4/5, 6/7 pairwise equal), `"./" * 4 + "MisNet.h"` the
`../Mission` order; copies at other directories (absolute header paths through /I) give a third order, the same for three
directory-name lengths. So the batch is a set keyed by c2 heap addresses, and the heap layout follows the length (bucketed) of
strings that reach the IL (the header path as cl names it), plus the IL itself (pb35's header opt-in reordered it). Our IL
differs from the original's (late chains, dead references, specialisations), so no include spelling is evidence for sh3.exe's
order (77,71,70,7c,72,7b,78,7d,76,79,75,74,7a,73; none of the 7 orders seen); fitting it is a heap-layout pad search, not done.
MisNet's other fullcheck items (GetInterface/ConfigObject on MN_L1 after the batch, sh3.exe 0x4c4c00 before
GetObjectType<0x71>; GetRole/GetPhysicalDest<0x6f>; span 0x1a short, 0x10 of it the shared empty `ret` 0x4c4d80 that the TU
leaves unannotated) cannot make the member pass while the batch is pointer-ordered.

**PageComMain (applied; order 3 -> 0, 55/55, every function byte-identical).** clemit explain: FixupMatchContext, Initialize and
both GrowBuffers in end sweep 1, ~CAtlREMatchContext / ~CStringT / PrepareWrite2 in sweep 2. sh3.exe has Initialize in sweep 2
(after ~CStringT) and ~CAtlREMatchContext in sweep 3 (after PrepareWrite2): one sweep later each. Their common dependency is
atlbase.h's `CAutoVectorPtr<void*>::Free` (Initialize calls it, ~CAtlREMatchContext through ~CAutoVectorPtr<void*>), in place
in ours (operator delete[] has its IL at line 538, before the template instances). Probes (ordprobe copies): Free<void*> as an
explicit specialisation (atlbase.h's body) calling an empty template static: 1 level 3 breaks (Gauss-Seidel: Free is earlier
in sweep 1 than Initialize), **2 levels 1 break**, 3 levels 3; Free<MatchGroup> or naming `CAtlREMatchContext<>` early
instantiates the class early (6 breaks). The last break, `GrowBuffer<void*>` before `GrowBuffer<INSTRUCTION>`, follows the
members' instantiation order; an explicit instantiation `template bool CAtlArray<SH3_RxAcc::I>::GrowBuffer(size_t);`
(INSTRUCTION through a derived struct's typedef) gives it its IL first: 0 breaks. Applied on line 85 (`using namespace ATL;`,
line count 538 kept, LF), FITTED, order only (no pinned entry). objcmp old/new: every function's bytes and relocation targets
equal (only internal `$L`/`$T` label numbers differ), same imports and data COMDATs in the same order, two new unreferenced empty
COMDATs (`CMLate2/3<void*>::f`, dropped by /OPT:REF). A natural reading of the evidence: in the original, operator delete[]
was a /Yu PCH inline (IL at the TU end) reached through another late inline, which defers Free twice; not reproducible
without the PCH (item 110 notes why PageComMain is not a PCH user).

**Measured, canonical (pinrun, in place):** scene CGameSim::Message 0x4d9eb0 (case 11's float bits through p1's slot: sh3.exe
stores after `pop edi`; a float/union/reference/pointer local, `return *(int *)&p1`, `(int)p1`, p2's slot, assignment
expression, double temporary: identical; local-class bit helpers are not inlined: worse).

**Apply to:** run build/sh3recheck.py (now with the binding check) after any change near byte-identical twins; for a thunk or
template batch whose order survives c1-side probes, treat it as c2 heap order (only IL changes move it); for end-phase
inversions, find the callee whose sweep differs (clemit explain) and delay that one callee (a template-static late chain for
a template member: a plain late inline has its IL before the template instances and defers nothing).

## 129. A frame that is 8 bytes too large under `and esp,-8`: the top buffer's size is read from the original's frame top (`char file[256]`, not MAX_PATH); frame-size scan over the game/Menu/menubase/Sensors DIFFs; the tracer on six open cases  -- SOLVED (LoadCursors frame) / MEASURED (parB pass)

**Frame-size scan (parB scratch framescan.py: prologue `sub esp,N` of each DIFF, our object vs sh3.exe).** Over the 56 DIFFs of
game/, Menu/, menubase/ and Sensors/ only six frames differ: LoadCursors 0x4caa00 (ours +8), CMineItem::Place 0x50b740 (-8),
DrawMuseum 0x4d90f0 (-0x10), CSunHalo::Update 0x503ce0 (-4), UpsampleHeights 0x507670 (-4), CLoadingPage::LoadPath 0x493a10 (-8).
A frame difference is direct evidence of a declaration (an array size, a missing or merged local), so check it first.
* **LoadCursors (applied):** the function aligns its frame (`and esp,0xfffffff8`) and its highest object is `file`
  (`lea [esp+0x2a4]` after one push = 0x2a0 above the saved registers, frame top 0x3a0): `file` spans exactly 0x100 bytes.
  `char file[260]` rounds to 264 and gives `sub esp,0x398`; `char file[256]` gives sh3.exe's 0x390 (raw 91 -> 90, exact
  142 -> 143/177). Still DIFF: `this` and `c` swap slots (0x18/0x1c) and sh3.exe keeps `c` in eax from the loop-bottom compare
  (`mov eax,[c] / cmp eax,[count] / jl` -> `inc eax` at the top) where ours compares `cmp [c],edx` and reloads `c` at the top
  (a live-range split, not mapped). `while (c++ < count)`, `for (c = 0; c++ < count;)`, `c <= count` from 1, `++c <= count`
  and a 15-minute guided permuter run (2,591 candidates): no change.
* **Place:** sh3.exe pops `minDepth` (`fstp qword [esp+0x30]`) and subtracts it from memory; ours keeps it on the x87 stack
  (`fsub st(1)` / `fstp st(0)`), and sh3.exe gives `y` its own slot (0x68). Statement orders of minDepth/spacing/depthRange,
  `m_owner->m_minDepth` twice, a block `y`: worse or equal; a float `minDepth` gives sh3.exe's frame shape in part (exact
  120 -> 124 but n 25 -> 29): not applied.
* **UpsampleHeights:** sh3.exe fully unrolls the 4x4 ctrl copy (16 integer moves through four row pointers) where ours keeps
  the `for (c < 4)` loop rolled (body above the LUR size limit, item 80); dim/k/out/stride live in edi/ebp/esi/ebx and the
  loop bound is `n + 4` kept in memory and compared with 3 (`y < n + 4 - 3` is folded to `n + 1` in ours). The 16 statements
  written out unroll but copy through `fld/fstp` (1044 bytes, n 135 -> 106); a nested row loop, a row-pointer form, index
  locals yk/xk, an `m = n + 4` local and the `y + 3 < n + 4` family: worse or unchanged. Open (the copy form decides it).

**Tracer cases (c2trace / c2col / c2il, no source change):**
* **NavMap CreateMapViews 0x4a8e40:** the per-case store (`g_mapViews[i] = new ..`) plus `new CMapView*[g_nMapViews]` gives
  every scratch register of sh3.exe (the `shl` of the size is the lea preference temp of the inline's parameter, no rotation
  step); what is left is the order of the three IAT pointers in the colourer: base #101 sprintf -20 edi, #102
  GetPrivateProfileStringPtr -20 ebx, #100 EngAlloc -21 ebp (sh3.exe's order); with new[] #102 -23, #100 -24, #101 -24 (edi, ebx,
  ebp to the wrong ones: the inline's size parameter #12 is a new candidate in the if-block). A size local (`n`), an assignment
  in the `if`, `(unsigned)`, `(int)sizeof`, `n_top` forms: the same three outcomes (exact 105/107/111).
* **MenuEditBox copy ctor 0x4d5880:** `len` is a colourer variable (eax) and `lea t131,[len+1]` takes eax by the lea base
  preference without moving the cursor; sh3.exe is one rotation step further at the m_100 load (ecx, dl, eax against ours
  eax, cl, edx). `new(__FILE__, __LINE__) char[len + 1]`, a `char *t` result local, `EngAlloc((m_maxLen = src.m_maxLen) + 1, ..)`
  (the assignment value becomes an optimizer variable too, and the m_104/m_114 stores move), `int len = m_maxLen = ..`: no.
* **Ease 0x4cc270 (menubase):** the x87 difference is sh3.exe spilling u2 (`fst [esp+0x10]`) and keeping u3 on the stack; the
  integer colourer does not see x87 values (c2col prints only the int class). `double` for each of u/u2/u3 and all
  combinations, a double partial sum, a float/double result local, `u * u * u` CSE forms, Quat before tan: identical or worse
  (most forms give byte-identical code: c2 folds the single-use doubles). Guided permuter 728 s, 4,242 candidates: 19.42 -> 17.38
  only (casts and temps, not applied). LoadPath 0x493a10 has the same t2 spill: one source form likely explains both.

**Apply to:** run the frame-size scan before working a DIFF; under `and esp,-8` an over-sized frame of 8 points to the top
buffer's declared size (round the original's top extent down to the array size); for a lea of a dying register, remember that
the base preference does not move the rotation cursor.

## 130. An automated source permuter (re/tools/permute.py): random behaviour-preserving rewrites of one function, scored against sh3.exe, found 7 natural MATCHes among the 132 DIFFs (three of them measured canonical before); each reduces to one natural rewrite; a same-size scorer must also try the unpatched original  -- SOLVED (7 MATCHes, 3 DIFF improvements) / MEASURED (pb38 pass)

**Tool.** `permute.py TU.cpp ADDR [--minutes M] [--jobs N] [--guide] [--devices]` (the matching-decomp community's
decomp-permuter, adapted to cl 13.10.3077). permute_ast.py parses the body into statements and expressions; a construct
it cannot read becomes an opaque statement that keeps its place. permute_mut.py applies 1-4 random rewrites per
candidate. permute.py compiles copies of the whole TU in a scratch dir (real build.json flags, cwd and includes, cltmp
TMP, at most 4 cl). It scores the function over the original extent: the register-exact instruction diff (difflib) plus
0.01 x the positional raw byte diffs, plus 100 per changed MATCH function, 3 per changed DIFF function, 10 per function
that appears or disappears, and 15 for a changed COMDAT order. A score of 0 means identical instructions and jump
targets. The search is a hill climb: equal scores are accepted with p 0.25, it restarts after 150 candidates without
progress, and it stops at 0, at the time box, or after 8 minutes without a new best.

* **Line numbers.** Every token keeps its source line in the copy (`#line` where a token moves), so `__LINE__` and the
  other functions do not move.
* **`--check`.** It proves that the printed body compiles to the original code. All 132 passed; the PageBarracks and
  gameinfo copies differ only in the pointer-ordered thunk batch order (envtest/results.md).
* **Type probes.** Temporaries and conversions get their types from compiler probes: `(E).__pmtN;` gives C2228
  "type is 'T'" or C2039 (90 per compile).

**Rewrites:**
* statement moves under a locals/memory/call dependence test
* temporary introduction (also over the following statements' equal subexpressions) and elimination (all uses, or a
  re-read at some uses); declaration split and merge; local reuse; own `for (int j` counters
* commuted operands and mirrored compares; `x = x op y` <-> `x op= y` <-> `x++`
* condition forms (`p` / `!= 0` / `!= NULL`, `!` pushed in, De Morgan); cast spellings and a redundant `(float)`;
  `p[i]` <-> `*(p + i)`; integer re-association; comma forms
* control flow: if/else swap with natural negation; `if (a && b)` split and merge; if/else <-> `?:` (assignments,
  returns); early return <-> nested tail; for <-> while; `while` -> `if` + `do`
* the TU's expression helpers (`R H(..) { return E; }`) expanded with their conversions kept, or an expression written
  as the helper call
* `--devices` adds zero-trip loops and redundant parentheses (a result that needs them is FITTED)

**`--guide`.** One /FAsc compile maps the differing instructions to source lines: rewrites on those lines get weight x6,
neighbours x3. The hunk class (register-only, moved, other) weights the rewrite families. c2probe's c2il and c2col write
guide.txt: the colourer order (#sym prio -> reg) and, at each differing instruction, the IL values there (vN colourer
candidates with their priority, tN tree temps). It skips PCH users.

**Helpers.** permute_run.py runs the rank order with time boxes and a PAUSE file. permute_review.py shows the rewrite
chain and the diff. permute_min.py minimises a long chain by hunk-level delta debugging; it is only useful while the
hunks stay local.

**Results (all 132; 20 min, 35 min for >= 2000 bytes; stall stop 8 min).** Eight functions reached score 0. Seven were
reviewed and applied; ablating each chain with real-source variants left one natural rewrite:

| function | rewrite that matches |
|---|---|
| menucontrols MenuHorizListBox::Action 0x4d3a30 | `bottom = y - (m_h - arrowH) * 0.5f - arrowH`, not `top - arrowH` (an int temp's frame slot) |
| Timer CTimer::CTimer 0x4024c0 | `float low = (float)freq.LowPart;` before the frequency sum |
| NavMap GetContactLabels 0x4a51f0 (pb35: canonical) | `minute` and `hour` locals before `FormatMapTime(hour, minute)` (the item-96 phase) |
| PageTDC LoadSalvos 0x47fce0 (pb35: canonical) | `if (plat) { .. }` instead of `if (!plat) return;` (CIniFile in an inner scope); the FITTED name local goes |
| RadioReports SendContactReport 0x492a30 | `if (!contacts.size()) return;` instead of an enclosing `if` |
| PageCareer UpdateButtons 0x44dc50 | the `m_row != 0` (zero) branch first |
| PageShell InitGuns 0x411190 | the halved id-10 ammo as `?:` in both gun arms (either one alone scores worse) |

Three DIFFs improved and were applied (natural):
* PageLayout Update47c670: 87 -> 11 bytes. The career read is written out in the slot loop instead of the
  CareerLayout() inline.
* PageTorpedo Action: 948 -> 6 bytes. The slot pointer is re-read in the UpdateGroupSlot arguments.
* CrewAI CAttackTask::Attack: 50 -> 30 bytes. `case 0` has its own block with a `handler` local.

The remaining improvements need chains of tens to thousands of rewrites (pointer-alias temporaries, reused parameters).
They are not source forms and are reported only. AttachSlotModel's chain does point at the CreateCrewModel call written
in each branch (item 102).

**Scorer pitfall (fixed during the run).** For an equal size the original was decoded with our relocation sentinel at
our relocated offsets. Wherever the two streams are not aligned, that corrupts the original's decode: BuildQualPage's
baseline scored 2246 instead of 453, and the search drifted towards size changes. The scorer now takes the better of the
patched and the plain decode, and pass 2 re-ran the affected same-size DIFFs. Every applied result was verified by
sh3match byte diffs, not by the score.

**Apply to:** rerun permute_run.py over the DIFFs after a batch of source changes. Ablate every score-0 chain with
real-source variants until one minimal natural rewrite is left, and distrust long chains. Records stay small (pass 1's
full-chain records filled the disk).

## 131. SH3/ DIFFs read with the colourer and the IL dump: where each tie sits (Serialize, UpdateSlider, LoadTorpedo, Update47c670, CareerMenu Action, PageFore Message, ProgressBar Draw, DrawPlayerName)  -- MEASURED (parA pass, 2026-11-14) / applied: Game.cpp alias names

**Method:** re/experiments/tieclass/tp.py variants on a copy of the real TU, and the c2probe tracers on the same copies
(a small wrapper, `parA scratch ilv.py TU SPEC VARIANT FUNC [--col [--blocks]]`, applies a tp.py-format variant and calls
`c2trace.tu_cmd(cpp, text=...)` with c2il/c2col; c2trace.tu_cmd already takes `text`, so no file in the tree is needed).
Every result below is identical or worse unless stated; only the Game.cpp renames were applied.
* **PageBarracks CPageNetObject::Serialize 0x42b060 (6315 vs 5895 bytes).** sh3.exe keeps the loop counter in edi
  (`mov edi,2 / dec edi`), the constant 1 in bl (`mov [esi+0x18],bl` for every `error = true`), 4 in ebp, pos in edx
  (`lea ecx,[edx+4] / cmp ecx,[esi+8]`), and the written value only in its stack slot: bytes 3 and 2 by reload + shift,
  bytes 1 and 0 by a third reload as dh/dl. PageTorpedo's MATCHing Serialize (same inline bodies) reloads bytes 3/2 too
  but takes 1/0 from the register that loaded the value (ch/cl), so the third reload is a spill of that value (no register
  left), not a different byte form. Ours: the value is a colourer node (k4, prio 52) that takes edx, pos then takes edi,
  the counter is never a register (IV node #2316: live in every loop block, prio -235, skipped) and 1 is not hoisted
  (k13 nodes, benefit <= 0). The header's `volatile unsigned int x` (PageBarracks_ext.h, an older device) only adds the
  re-copy. Forms measured (whole function): PageTorpedo's `WriteIntRef(const unsigned int&)` + `x = v` copy (6067),
  by-value v (6067), byte reads straight from the const-ref parameter with an int or unsigned argument (5934: one slot
  per call, frame 0x38), shifts `v >> 24 ..` (6013 / 5563), a `unsigned char* b = (unsigned char*)&v` alias (5934), a
  union (6067), `buffer[pos + k]` stores (6387), the value copied in the caller and passed by reference (5934), the
  loops as nested 2x6 / flat 12 loops (4296 / 4443: cl does not unroll them, so the source is unrolled), `for (int i ..)`
  per loop (identical). Open: what makes sh3.exe's counter and constant 1 colourer winners; the 30+ blocks each of them
  crosses cost R each in the priority formula, so the original's loop blocks must have had smaller R (fewer candidate
  values per block) -- the inline parameters (k4 nodes #13, #14, #20, ...) are the obvious suspects.
* **PageBarracks UpdateSlider 0x417210 (3 bytes).** idx (#13 k4, prio 240) is picked with `avail eax,ecx,edx`: ebx is not
  available although k dies at the add (`v13 <- v2250 + ebx*`), so a node coloured ebx interferes with idx's def (k's
  web #7 or one of the three i webs #6). Writing idx as the inner loop's `i` (`i = k + m_1330[0]`, both operand orders):
  identical.
* **PageUboat LoadTorpedo 0x45b2c0.** The first switch: the TORP() CSE web (#616, n35) and the switch value (#1014, n51)
  both have priority 50 and n35 is popped first and takes eax; sh3.exe has the switch value in eax and re-reads m_torpPage in
  every arm (the CSE spilled, rematerialised from memory). A `group` local, the slot read in each arm, a `CTorpPage* t`
  local, an if/else chain: identical (cl CSEs them all back).
* **PageLayout Update47c670 0x47c670 (11 bytes).** The first m_174 walk: sh3.exe has the copy `it = focus` in the m_174
  test block (`cmp edx,ebp / mov eax,ecx / je`). `MenuItem* it = focus;` before `if (m_174)` puts the copy there, but the
  m_174 load (#818 web n42) then takes ecx (focus is dead, ecx first in the class list) instead of sh3.exe's edx (387/392,
  worse); declaring it inside the if, before `int idx`, inside `if (idx != -1)` or comparing `it` against m_16c: identical
  or worse. The last walk tests the loaded global and copies after (`cmp ecx,ebp / mov eax,ecx`): pre-loop copy, while,
  do-while, `focus` as the walker: identical or worse.
* **PageCareerMenu Action 0x451a00 (2 bytes).** The IL compares m_month with the g_startMonth memory operand; sh3.exe's
  `mov edx,[g_startMonth] / cmp ecx,edx` is a post-allocation memory-operand split (the same pass splits our g_startDay
  compare one block earlier, and PageBarracks' `cmp ecx,[esi+8]` into `mov ebx,[esi+8]`). Operand orders and `!(a && b
  && c)`: identical. The split pass is not mapped.
* **PageFore Message 0x456790 (+9).** Item 53's title-bar rule applies: with `FontOf(t)` both font loads are hoisted above
  the first GetTextWidth call; `((MenuFontMetrics*)t->m_font)->` at each call gives sh3.exe's reload after the call (the
  second half then matches). Left: sh3.exe also re-reads m_title and m_scroll for the first call (`mov edi,[esi+0x108]`,
  `add ecx,[esi+0x10c]`) and keeps the first-part t in ecx; with t reused or m_title written out the other half breaks
  (374/371/372 bytes, exact 79/72/68 of 113 against 91). Not applied (worse by the metric); the font spelling is the lead.
* **MenuMovie CMenuProgressBar::Draw 0x44a2b0 (+54).** sh3.exe computes d0, d1 (x87) and cur[2] (stored) first, then
  f into a memory temp, then the three products (d0*f stored to cur[0] and reloaded, d1*f and cur[2]*f kept), then the
  three adds from `&m_rgb[m_dir != 0]` (edx). Ours sinks d0/d1 after f and keeps f on the x87 stack. 16 forms (double/float
  for d0/d1 and f, scale and add as separate statements, a `src` pointer): 1610-1635 bytes, all worse than the base.
* **PageGame DrawPlayerName 0x44c860:** permute.py --guide, 1536 candidates (cast, comma, commute, cond_form, early return,
  temps, swaps, ternary, ...): no candidate better than the base (32.18).
* **PageUboat/Game sweeps (tp.py --show):** AttachSlotModel 0x406530 and FitCrewBar 0x47b1c0 differ from the first block
  on (frame size, ebp use); FitCrewBar's sh3.exe keeps g_pGame in ecx across the back edge and n separate from the sum
  (TU_MAP "measured, not kept").

* **Frame-size scan (item 129's lever) over the 49 SH3/ DIFFs:** three frames differ. AttachSlotModel 0x406530 ours 0xc /
  sh3.exe 8: our extra slot is `&slots[index]` (sh3.exe keeps it in ebp; mode in ebx, index in edi), because our colourer
  gives a constant-1 CSE (#519, prio 85) esi and the first callee-saved choices go to other webs; sh3.exe loads 1 into edx
  only locally (`mov edx,1 / cmp ecx,edx / cmp [special],edx`). PageEventCamera Draw 0x44d8d0 ours 0x15c / 0x164: `text`
  is the top object in both (0x100 bytes to the frame top), so the 8 bytes are below it: sh3.exe interleaves the debug
  block's value/name/objs (0x10/0x30/0x64) with the outer block's locals; four declaration orders of value/name/objs:
  identical. UpdateCareerDate 0x442a80 ours 0xe4 / 0xe0: not examined.
* **PageTDC (fullcheck order, open):** all 14 MATCH since pb38's LoadSalvos form, so fullcheck checks it now for the first
  time (it was never fullcheck-clean: before pb38 the TU was not all-MATCH). The break is `??_GCPageTDC`: ours emits it in
  place after the ctor's vftable-only inline virtuals (IL#2), sh3.exe after LoadSalvos 0x47fce0, followed by ResetAlpha ..
  Message: the cl-emission-order.md "??_G and late callees" case (b): /Yu, with every function after ??_G using a PCH
  inline. Measured: PageTDC as a /Yu user (`#include "StdAfx.h"` on line 1 + SH3/build.json users) keeps 14/14 and moves
  SaveScrollOrigin into place, but ResetAlpha .. Message stay in place (no PCH inline used), so ??_G is the one inversion
  (0x47ff50) at the object end; reverted (hash-checked). Needed: a PCH inline in ResetAlpha, OnOpen, UpdateMode and
  OnTubeCheck (Action and Message follow); their common CTDC reads (`tdc ? tdc->GetTubeCount() : 0`, m_bManualSpeed,
  m_bLocked) are the candidates for inline accessors in the original, but none is in the PCH today.
* **Game.cpp aliases (applied; the same for 0x40abb0 -> CPageTorpedo::ResetDrag, 0x41baa0 -> CPageBarracks::Notify, 0x40ab90 -> CPageTorpedo::Notify):** `GetObj01000000_411190` 0x402ad0 called `CGameObj01000000::Method411190`, which is
  CPageShell::InitGuns (0x411190, now MATCH in PageShell.cpp): the wrapper calls `((CPageShell*)FindGameObject(0x01000000))
  ->InitGuns()` (the class comes from MenuPages.h) and returns void like InitGuns (the tail jump is byte-identical; its
  decorated name changes YAHXZ -> YAXXZ, which no other object references: PageGame/PageMuseum bind 0x402ad0 through
  CGameI). 339/343 kept, order list unchanged, bindcheck clean, line count 2467 kept. The CGameObj01000000 view in
  _pending_game_decls.h is now unused (left in place: a header many TUs include).
**Apply to:** read a constant-in-register DIFF (0 in edi, 1 in bl) together with the loop counter: both are colourer nodes
whose priority falls by R in every block they cross, so they win only where the blocks carry few candidate values; look
for inline parameters/locals that are candidates in ours (k4 nodes with refs 3-7 per call site) before searching spellings.

## 132. A loop-invariant divisor written as a division (`j / len`): c2 hoists the reciprocal itself and keeps the divisor in memory; `t * t * t` (CSE with `t2 = t * t`) spills t2; the Kernel-style scalar tangent locals (`float in0, out0`) let temps share their slots  -- SOLVED (LoadPath 286 -> 46 raw, MenuCheckBox Draw 43 -> 21 score) / MEASURED (parB2 pass)

**CLoadingPage::LoadPath 0x493a10 (PageLoading.cpp, frame 0x4c vs 0x54).** frame_map showed sh3.exe's `len` in the dead
`str` parameter slot, copied there as an int (`mov eax,[|dx|]; mov [len],eax` in one arm of the max) and reloaded for
`fdiv [len]`, and t2 spilled (`fst [esp+0x3c]`). Three natural edits, each measured (vtry.py, parB2 scratch):
* `float t = j / len;` instead of `j * (1.0f / len)`: c2 itself rewrites a division by a loop-invariant value into
  `fld 1.0 / fdiv [len] / fstp inv` before the loop and `fmul [inv]` in it, and `len` becomes a memory variable
  (its x87 value is not kept across the block boundary). The explicit reciprocal leaves `len` on the x87 stack
  (`fdiv st(1)`): score 129.86 -> 107.18, raw 286 -> 218, frame 0x4c -> 0x50.
* `float t3 = t * t * t;` with `float t2 = t * t;`: the shared `t * t` CSE is the spilled value sh3.exe stores with
  `fst [t2]` and reloads for both `q.y * t2` products; `t2 * t`, `t * t2`, double t/t2/t3, scope and declaration
  order are byte-identical to the base (c2 ignores scope and declaration order here; an array `float tt[3]` is
  scalarised to the same code). Raw 218 -> 63, size 688 = sh3.exe's.
* `float in0, in1, out0, out1` instead of `float in[2], out[2]` (Kernel's ComputeValue form `float m0; float m1 =
  GetDefBezierTangents(.., &m0)`): sh3.exe puts the |dx| temp and `lim` in out0's slot and the hoisted reciprocal in
  out1's, which needs out0/out1 to be scalar frame objects (an 8-byte array is one object): score 102.63 -> 68.46,
  exact 158 -> 175/209, raw 63 -> 46. Splitting prev[]/cur[]/q[] as well is worse (cur/prev stay arrays).
Left: the frame is 0x48 against 0x54. sh3.exe has two unreferenced 4-byte slots at 0x38 and 0x40 on both sides of
t2 (0x3c) and gives j's conversion slot (0x24) and t2 their own slots, where ours packs j, t2 and the |dx| temp into
one. Item 98's "unreferenced bytes" in CMineItem::Place (8 bytes between depthRange and x) is the same shape: homes
that took slots during packing and lost every reference later. Not reproduced (lim forms, `int j` outside the
loop, a 2-trip `for (k < 2)` for the coefficient/tangent/copy statements: frame 0x50-0x54 only with all loops rolled,
far worse code).

**The same spellings elsewhere (measured, not applied):** menubase Ease 0x4cc270 has the same `fst [u2]` spill, but
`u * u * u` there is worse (19.42 -> 24.41): sh3.exe keeps u3 and u on the x87 stack past their last use and pops both
after the sum (`fstp st(2) / fstp st(0)`), the shape of named x87 variables (LoadPath's t/t3, GetHeight's h2/h3),
where ours consumes the single-use u3 in place; `res` local, double u/u2/u3, the return order, `u - k`, the scalar
`float tan` (frame 0x1c, worse): no. TerUtils BezierPatch 0x5070f0 (MATCH with a FITTED p[1] grouping) is not helped
by `t * t * t` (0 -> 45). No other `x * (1.0f / v)` with a non-constant v in these directories.

**MenuCheckBox::Draw 0x4d04d0 (menucontrols.cpp): the FontOf inline expanded at the three DrawText calls**
(`((MenuFontMetrics*)m_font)->DrawText`, as item 130's PageFore lead): score 43.27 -> 21.26, exact 273 -> 285/294.
Expanding every other FontOf/`left->m_font` use of the TU changes no function. Left: sh3.exe re-reads
`m_mats[bmp]->textures[0]` for the height after the null test (ours CSEs it) and copies m_uv into ebx; the if-form
`bh *= m_uv[bmp][3]`, `mat->` in the height, the test through `m_mats[bmp]`: worse (73-191).

**NavMap CreateMapViews 0x4a8e40: the colourer delta computed.** Base form: the IAT pointers pop in sh3.exe's order
(sprintf -20 edi, GetPrivateProfileStringPtr -20 ebx, EngAlloc -21 ebp) but the loop's three scratch leas are one
rotation step ahead: the `shl eax,2` of `g_nMapViews * 4` is a lea temp without preference (op 0x12, no base) that
takes eax by rotation (c2trace t234), sh3.exe's cursor is still at eax at `lea eax,[key]`. `<< 2`, `4 *`, `sizeof`,
`(unsigned)` are canonicalised to the same IL. With `new CMapView*[g_nMapViews]` + per-case stores the scratch
registers are right, and the per-block priorities (c2c.py --blocks) say why the IAT order breaks: the per-case store
adds one W=2, R=2 block that every IAT pointer crosses (-4 each), and operator new[]'s size parameter raises R of the
EngAlloc-referencing if-block 3 -> 4 (+2 for EngAlloc only); result EngAlloc -23 > sprintf/GPPS -24. A match needs
EngAlloc one point lower (or both others one higher; ties go to EngAlloc's partners). `int n` for the size, default
arm, casts, `!= 0`, `for (i = 0;`, `operator new[]` spelled out: unchanged.

**Frame-size levers measured:** CSunHalo::Update 0x503ce0 (-4): sh3.exe spills x0 and keeps h in ebp, x1 and w go to
the dead cam parameter slot: a colourer priority difference (items 87/88), not a declaration. UpsampleHeights 0x507670:
similarity 0.07, the frame map is meaningless until the ctrl copy and loop IVs agree. CMineItem::Place: see above
(unreferenced 8 bytes, minDepth kept on the x87 stack). DrawMuseum 0x4d90f0 (2.8 KB, similarity 0.30): not mapped.

**font CFontBase::Render 0x50e530 (permuter, 20 min, --guide --jobs 2):** 116.67 -> 76.94 over 4,626 candidates;
permute_min keeps 7 of 18 hunks (77.92), all of them loop rotations written out (`if (i <= end) do { .. } while`),
copy chains and temporaries: not a source form. The one natural piece found by ablation is `i = start;` before the
FONT_CENTER/FONT_RIGHT block with `for (; i <= m_lineEnds[line]; i++)` for the drawing loop (116.67 -> 107.12, exact
447 -> 452/501, but raw 767 -> 812): not applied. The `(m_maxHeight + m_lineHeight)` operand order, a `?:` bottom
alignment, a while form of the seek loop and split glyph tests are byte-identical to the base.

**Apply to:** where sh3.exe multiplies by a reciprocal stored before a loop, write the division (c2 makes the
reciprocal); where it spills t2 of a cubic, write `t3 = t * t * t`; where temps reuse the slots of a tangent/return
array, declare the elements as scalars. Expand a TU's one-line accessor inline (`FontOf`) at call sites where sh3.exe
reloads the member after a call.

## 133. The frame-size scan over the Mission/sh3commands DIFFs: a frame 8 bytes short is a spilled argument of a logic bug, a frame 4 bytes short is a message-sized key struct; the source-index temp of a shift loop moves PopOrder's constant-0 web  -- SOLVED (CSubTargeting::Init, CRadioMessageList::Update) / MEASURED (parC pass)

**Frame-size scan (parC scratch framescan.py, prologue `sub esp,N`, our object vs sh3.exe)** over the 20 DIFFs of Mission/ and
sh3commands/: four frames differ. CSubTargeting::Init 0x4b4200 (ours 0, sh3.exe 8), CRadioMessageList::Update 0x4c8e10 (0x3c / 0x40),
CRadioMessageList::Load 0x4c8940 (0x48 / 0x4c), UpdateAirStrikes 0x4bf4d0 (0xb0 / 0xa8).
* **Init (applied, logic fix, MATCH):** sh3.exe tests and searches the *second* argument: after `sub esp,8 / push ebp`,
  `mov ecx,[esp+0x14]` is arg 2, `test ecx,ecx / je`, and the FindSubObjectByID call has that ecx as `this`. Ours tested and
  searched arg 1, so `this` and `sub` did not need the 8-byte spill frame. `if (!scene) return; sub = scene->FindSubObjectByID(..)`
  gives 553/553 bytes. The STUB note (FindByID cached in ebp "therefore" spills) was a consequence, not the cause.
* **Update (applied, MATCH):** the slots below 0x4c agree, the extra 4 bytes are above the `key` struct (0x30 bytes, top 0x4c):
  the key is message-sized (0x34, CCampaignRadioMsg's layout with m_fRange at +30). With `float m_fRange` added: exact
  233 -> 250/274. The rest was IsBefore's scheduling: sh3.exe loads m's month before the year branch (a pair read up front,
  the TU's own Seek idiom, line 97): `int y = m->m_nYear, mo = m->m_nMonth;` and `int d = m->m_nDay, h = m->m_nHour;` gives 799/799.
* **Load (open):** sh3.exe keeps `end` in memory (0x1c/0x20 slots) and the constant 0 in edi from the entry (`cmp eax,edi` for
  `n == 0`, `cmp ecx,edi` for `!text`, `mov [fromEnd],edi`); ours keeps `end` in edi. NotBefore read with both pairs of the second
  half in locals (`int d = e->m_nDay, h = e->m_nHour, md = m->m_nDay, mh = m->m_nHour;`, first pair `int y = e->.., mo = e->..`)
  moves the insert loop toward sh3.exe (size 1167 -> 1215 of 1232, exact 226 -> 263/391): not applied (header inline, no match).
* **UpdateAirStrikes:** too far apart for a slot map (3114 vs 3005).

**PopOrder 0x516c90 (applied, natural, still DIFF: raw 104 -> 26):** the c2col trace shows ours colouring the constant 0 (k13 #0,
prio 13) into esi only from the found block and `member` (#2, prio 9) into esi too (no overlap); sh3.exe has 0 in esi from the
entry and member in edi. The pb38 permuter chain (22 rewrites) reduces to one: `int k = j + 1;` for the three s_params reads of the
shift loop (k used for orders too is worse: 561 bytes). Left: the found path's p3 temp (edx vs eax) and the s_params copy is
addressed from element j+1 where sh3.exe walks element j. A second 11-minute guided run from the new base: 25.26 -> 25.23 only.

**Measured, no change (tp.py variants):** CrewAI Attack (`int state = m_n14`, an m_n08 local, a switch on m_n08, case 2 in a
block, `this` alias; guided permuter 490 s, 1,198 candidates: 84.30 unchanged); SubCmd ExecuteCmd's three fstp/load schedule hunks
(`(int&)speed`, unions, a pointer: identical); ReportContacts / UpdateRadioReports group loops (sh3.exe copies the leader for the
first field load of IsInTimeWindow: no local, nested ifs, `continue` forms, a second inline with last-before-first loads:
identical); CPlatformsInfo ctor (`this` prio 48 against the 4th loop's `i` web 50; all 24 orders of the count sum and a TVector
view of the four lists: canonical); CreateAirStrike's 1/sqrt block (inline length helpers by value/reference, double dy, a dist
local: identical or worse); CheckSpeed (`const float&`, an address-taken speed: identical); Generate, EvaluateTarget, PeekOrder
argument and copy forms: identical.

**Apply to:** a frame 8 bytes larger in sh3.exe with spilled `this` can be an argument the reconstruction swapped; check which
argument slot each early test reads before blaming register pressure. A key struct whose fields sit at the original offsets but
whose frame is short is probably the full record type.

## 134. A cubic's powers as one array (`float t[3]; t[0] = ..; t[1] = t[0] * t[0]; t[2] = ..`): the x87 allocator keeps t[0]/t[2] on the stack and spills t[1] into the 12-byte frame object, which explains sh3.exe's "unreferenced slots beside t2" and Ease's u2 spill; frame slots sort by size, then by memory-reference weight  -- SOLVED (LoadPath 0x493a10, Ease 0x4cc270 MATCH; BezierPatch FITTED grouping replaced) / MEASURED (parB3 pass)

**Mechanisms (c2-internals.md "x87 allocator", "Frame slots", "Live-range splitting"; tools c2col.py --x87,
c2frame.py):**
* Single-use float locals are forward-substituted and never become x87 candidates; array elements always are.
  Float candidates are ordered by definitions (2*W, double 4*W; uses count 0) minus crossed blocks, ties to the
  later last reference; a candidate live where an accepted one dies is either fitted by keeping the accepted one
  on the stack longer or rejected to memory (`fst [home]`).
* The frame packing list holds the symbols that still have memory references after both allocators, sorted by
  size ascending and then by weight (references x W) descending; groups get offsets bottom-up in that order (the
  last, largest group at the frame top); a symbol joins the first non-interfering group of at least its size. An
  array is one object of its full size even when only one element is in memory.

**Applied (natural, no FITTED devices):**
* **PageLoading CLoadingPage::LoadPath 0x493a10: MATCH 688/688.** `float t[3]` for t, t^2, t^3 (t[2] written
  `t[0] * t[0] * t[0]`, item 132's CSE: `t[1] * t[0]` is worse) gives sh3.exe's frame (t[] = 0x38..0x44 between
  cur and q, t[1] at 0x3c) and code; the last instruction (`lea ebp,[esi+0x2830]` after the first strtok call)
  is `char *tok = strtok(str, sep); float *pts = m_pathPts; for (; tok && ..; tok = strtok(0, sep))`. Lines kept.
* **menubase Ease 0x4cc270: MATCH 171/171.** `float u[3]` (u, u^2, u^3; u[1] is sh3.exe's spilled u2, u[0]/u[2]
  stay on the stack and are popped after the sum) and a scalar `float tan` passed as `&tan` (one 4-byte group
  that the dead u[] array shares; `float tan[4]` puts c below tan). Every float/double/CSE form of items 129/132
  left u2 in a register: only the array makes u2 a memory value.
* **TerUtils BezierPatch 0x5070f0 (MATCH before and after):** `float t[3]` with `t[2] = t[1] * t[0]` replaces the
  FITTED `((c1.y * t2 + c1.z * t3) + c1.x * t) + c1.w` grouping of p[1]; all four rows are written naturally now.

**Measured, no change:** GetHeight 0x507f70 (h2/h3 kept past their last use in sh3.exe): h[4] and every 2- and
3-element grouping of h/h1/h2/h3 identical or worse, /Op /Og- /Oy- /G5 /G6 /QIfist worse or identical, `res`/else/
compound forms canonical. CMineItem::Place 0x50b740: double rx/rz, minDepth first, a maxDepth local: worse or
identical (its 8 unreferenced bytes are an 8-byte group of a value that lost its memory references; not found).
Sea Gauss 0x504800: a scheduler difference (`pop esi` vs `fxch`). LoadCursors 0x4caa00: `c`'s reload placement is
a region boundary of the split pass 0x1078b2aa/0x1078b93a (ours at the loop top, sh3.exe at the latch compare).

**Apply to:** a polynomial in t (Bezier, ease curves) whose sh3.exe code stores exactly one power with `fst` and
keeps the others on the x87 stack: write the powers as an array. A frame with unreferenced 4-byte slots next to
one referenced float: an array of x87 values. When two objects of one size are swapped in the frame, count their
memory references (the heavier one is lower); an object of another size between two of one size is an aggregate.
Read the packing list with c2frame.py before trying declaration orders (declaration order does not enter).

## 135. What each DIFF reads, compared with sh3.exe (re/tools/opread.py): no wrong-argument or wrong-member read is left in Mission/ or sh3commands/; operator new[]'s size parameter puts CPlatformsInfo's `this` in ebx (267 -> 2 raw)  -- SOLVED (operand-read sweep tool, CPlatformsInfo ctor registers) / MEASURED (parC2 pass)

**Tool.** `opread.py TU.cpp ADDR [-v] [--trace]` or `opread.py --all [--dirs D1,D2] [--status DIFF|MATCH] [--min S]
[--obj-dir DIR]` (any sh3.exe TU; `--obj-dir` takes sh3recheck's SH3MATCH_OBJ_DIR layout, else it compiles below
SH3MATCH_TMP). Both bodies are walked linearly with a symbolic state:
* the esp depth below the entry esp, so `[esp+K]` becomes an entry-relative slot (argN, or a local). Callee cleanup
  comes from the decorated name (thiscall/stdcall pop, `__imp_` slots named from our relocations), vtable calls pop,
  otherwise an `add esp,N` before the next branch (cl defers the cleanup of consecutive cdecl calls). `mov eax,N /
  call __chkstk` frames, `mov ebp,esp` frames and `and esp,-8` frames (esp operands are locals only) are handled.
* a descriptor per register and stack slot: `this`, `argN`, `D->+off`, `G:addr` (ours resolved through every report's
  bindings, the MATCH rows' inferred data symbols and this object's MATCH relocations), `C:hex` (an x87 constant by
  value: `__real@` on our side, the .rdata bytes on the original's), `ret(f)`, spills keep their value. A slot written
  anywhere earlier is no longer an argument read (c2 reuses dead argument slots as locals).
* Reported: argument slots read on one side only (ARGS, x10), compares/calls aligned by (kind, target) whose operands
  differ with no `?` in them (`!`, x3), member/global reads present on one side only (x3) or with other counts (x1).
Calibration: score 0 on all 258 MATCH functions of Mission/ and sh3commands/; 6 non-zero among the MATCHes of
SH3/, game/, Menu/, menubase/, Sensors/ (MapGrid AppendSub_49cd30/49ca80, PageCareer UpdateTabs, the two RemapText,
PageLayout SetStatus: index-register and rotated-pointer noise). The parC Init bug shape (1st vs 2nd argument tested
after `sub esp,8 / push ebp`) is flagged (re/tests/test_opread.py, synthetic).

**Sweep over the 19 Mission/sh3commands DIFFs:** no ARGS row and no strong compare/call mismatch left. The remaining
rows are count differences of the same members (CSE vs reload: PickTargetGroup's mission->m_groups fields, Load's
m_msgs fields, UpdateAirStrikes' `this->+0x14`) and an orig-only `G:554a88->+0x7e4->+0x27a0` read in UpdateAirStrikes
(the frame/size gap is too large to place it; candidate for the next pass). No logic fix this pass.

**Sweep over A's and B's DIFFs (report only):** no ARGS row after the chkstk fix (RadioReports AddContact and
PageLoadCareer Message were chkstk frames). Highest scores: Sensors CSensorsCtl::Detect 0x518700 (100: sh3.exe reads
arg2's +0x8/+0x10 doubles, +0x74 and +0x74->+0x2c and twelve fields of ret(0x519ce0) that ours does not, and at the
aligned compare @0x677 ours tests `arg1, 0` where sh3.exe compares `arg1->+0x100` with 0x3f: worth a source read),
PageUboat LoadTorpedo (58), PageBarracks BuildQualPage (54), scene DrawMuseum (54) and CSceneLoader::Answer (42),
MapTools CSubTypeList::Fill (39), gameinfo Serialize (32), CTerrainSector ctor (30). Full lists:
`opread.py --all --dirs SH3,game,Menu,menubase,Sensors`.

**CPlatformsInfo ctor 0x4b5320 (applied, natural, raw 267 -> 2):** the colourer trace (c2col --blocks) had `this`
at priority 48 against the 4th loop's `i` web at 50 (n15 took ebx, `this` ebp). `m_ppInfo = new(__FILE__, __LINE__)
SPlatformInfo*[m_nInfo]` instead of the explicit `EngAlloc(m_nInfo * sizeof(..))` (EngOperators.h's operator new[]
calls the same EngAlloc with the same arguments) gives sh3.exe's registers throughout (`this` ebx, n edi, i ebp; the
m_nInfo store before the `shl`): exact 59 -> 114/130; `m_ppInfo[n++] = ..` in each loop body (instead of `i++, n++`)
gives sh3.exe's `inc edi / inc ebp` order: 118/130, size 328 = sh3.exe's. Left: the first two count loads (sh3.exe
`[esi+0x7c]` then `[esi+0x6c]`); all 24 sum orders, three groupings, `+=` chains, a `total` local and TVector
`size()` views give 6c first or worse.

**Measured, no change:** PopOrder (struct copy `s_params[j] = s_params[j + 1]`: rep movsd, worse; loop on `i`, `j`
from i+1, a found-block pointer, a p3 local: identical); Load's NotBefore pair locals (m's day first: exact
226 -> 266/391 and size 1215 of 1232, but byte diffs 890 -> 917: not applied); Attack (`m_n14`'s switch load is a
colourer node in ours; in sh3.exe it advances the rotation, which puts [esi+0x10] in ecx: not mapped further);
ReportContacts (sh3.exe copies the leader into eax for IsInTimeWindow's first two loads, as round 1 found);
CreateAirStrike (sh3.exe spills offX with `fst` and keeps the three differences on the x87 stack past the sqrt: the
named-x87-variable shape of item 134's x87 allocator). FindContactInSector (permute.py --guide, 557 s, 2,043
candidates): 35.78 -> 33.27 only, a 10-rewrite chain of temporaries, casts and if split/merge: not a source form.

**Apply to:** run `opread.py --all --dirs <yours>` over the DIFFs (and `--status MATCH` once to calibrate) before
spending time on register ties: an ARGS row or a strong compare mismatch is a source bug first. Where a TU allocates
a pointer array with explicit EngAlloc and sh3.exe's registers are one priority step off, try `new(__FILE__,
__LINE__) T*[n]` (the inline's size parameter is an extra value in the allocating block).

## 136. A distance whose differences sh3.exe keeps on the x87 stack past the sqrt is recomputed from the coordinates (the TU's dx/dz/dy idiom) and divides both offsets (c2 makes the reciprocal; the two-use `dist` is an x87 variable); a sum of four counts read into named locals takes sh3.exe's operand order  -- SOLVED (CreateAirStrike 0x4bee70, CPlatformsInfo ctor 0x4b5320 MATCH) / MEASURED (parC3 pass)

**CMisUnitsConfig::CreateAirStrike 0x4bee70 (MisFight.cpp): MATCH 1619/1619.** sh3.exe computes `from.X - to.X` once and
duplicates it (`fld st(0)`), stores `from.Z - to.Z` with `fst [esp+0x3c]` and keeps the value on the stack, keeps dy, Z
and both X copies past the sqrt and pops them (`fstp st(3) / fstp st(0) / fstp st(0)`) before `fdivr [1.0]`, then
multiplies the remaining X copy and the spilled Z by the reciprocal. Read with item 134's x87 allocator: there are two
variables per axis (offX accepted and kept on the stack, offZ rejected to memory; dx/dz the sum's operands, CSEs of the
same differences) and the sqrt result is a variable of its own. Source (lines kept):
```
double offX = from.m_dX - to.m_dX;
double offZ = from.m_dZ - to.m_dZ;
double dx = from.m_dX - to.m_dX, dz = from.m_dZ - to.m_dZ; float dy = from.m_fY - to.m_fY;
double dist = sqrt(dy * dy + dz * dz + dx * dx);
offX = offX / dist * 41000.0;
offZ = offZ / dist * 41000.0;
```
i.e. UpdateAirStrikes' own dx/dz/dy/dist lines (183-186) followed by two divisions. Ablation: the recomputed dx/dz alone
give sh3.exe's prologue up to the sqrt (`k = 1.0 / sqrt(..)` then pops after the fdivr and consumes X in place); `dist`
with two divisions alone (no dx/dz) is byte-identical to the old base (115 bytes); dx alone (dz = offZ) is worse
(1059). `41000.0 * offX / dist`, `offX * 41000.0 / dist` and `offX * (1.0 / dist) * 41000.0` match too (c2 rewrites the
divisions by the same divisor into one reciprocal; the operand order of the products is canonical). A single `k = 1.0 /
dist` (dist used once, forward-substituted) or `k * offX` forms keep the 498-byte variant. Behaviour unchanged (the
binary multiplies by 1/dist in both forms).

**CPlatformsInfo ctor 0x4b5320 (PlatformsInfo.cpp): MATCH 328/328.** The last two bytes were the operand order of
`m_nInfo = ships + subs + aircraft + land`: c2's chain for the one expression is `[6c] + [7c] + [5c] + [4c]` in every
written order and grouping (24 orders, `(a+b)+(c+d)`, casts, `- -x`, an `int*` view: identical); with the counts read into
named locals first (`int nShips = library->m_nShips, nSubs = .., nAircraft = .., nLand = ..;  m_nInfo = nShips + nSubs +
nAircraft + nLand;`, one line) the IL chain is `[7c] + [6c] + [5c] + [4c]` (c2il), sh3.exe's. Any one local is enough
(`int d = library->m_nLand;`, `int c = ..`, `int a, b` for the first two all match): splitting the statement changes the
reassociated order, not the locals' declaration order. A `+=` chain is worse (276). Unit test src/tests/Mission passes.

**UpdateAirStrikes' orig-only `G:554a88->+0x7e4->+0x27a0` read (item 135): not a logic gap.** Both loops over
`m_pMission->m_groups` read `[g_pSim+0x7e4]+0x27a0` (the group array) at their loop head on every iteration; ours enters
its loop with `jmp 0x2b0` over the alignment padding, so opread's linear walk merges a `?` into eax at the head and loses
the descriptor (sh3.exe's head follows its preheader directly). Same for GetUnitTexture's `G:51fd84` (the "NULL"
literal: ours reads its own `??_C@` copy, not bound to the address) and the `ret(0x4d67c0)->+8` reads (unbound callee
names): opread noise, not missing reads.

**Measured, no change:** CrewAI Attack: the rotation is one step ahead in sh3.exe at 0x64 and again between 0x82 and 0xb5;
the m_n08 tests (`||` chains) are colourer nodes in ours, and a 2-case `switch (m_n08)` form, unsigned/reversed compares
leave every register identical (the advance is not the m_n08 load; the m_n14 switch value `v422` is a node too).
SelectAttackTarget (heading before the copy, a reference, an SUnitSim* local: worse or identical). SubCmd ExecuteCmd's
three fstp sites: a file-level `FloatBits(float)` / `(const float&)` inline at the Message/ExecuteCmd argument: identical
(45 bytes; h and p1 share [esp+0x2c] in both). PopOrder: sh3.exe's shift loop (two loads before the stores, IV at element
j) is exactly the `s_params[j + 1]` form (jp1), whose entry keeps member in esi; `k` for one field only, `k` for the order
copy, a pointer/reference to the destination: 22-398 bytes, none both. FindContactInSector (+9 bytes in sh3.exe): the
land loop's `inc dword [found]` is sh3.exe's load/inc/store (the split pass's region web, as in the surface loop) plus a
near `jne`: `hi = b; found++`, `found = found + 1`, a `continue` form, a separate IsLandType test: identical. Generate:
sh3.exe's frame has date at 0x10 and minute at 0x28, ours startTime at 0x10 and startDate at 0x28 (c2frame: all 4-byte,
weight 2 ties in first-reference order): not tried further. Fullcheck: PlatformsInfo is all-MATCH now and passes (order ok, span inside its range).

**Apply to:** where sh3.exe duplicates a coordinate difference with `fld st(0)`, spills another with `fst` and pops the
dead values right after a sqrt, write the distance from freshly computed differences (copy the TU's distance idiom) and
divide by it instead of multiplying by a named reciprocal. Where a sum of loads is in the right registers but its first two
loads are swapped, read the operands into locals first.

## 137. A split value's reload goes to the first use after a block that kills it (region pass data flow, c2-internals.md): a counter incremented at the loop top where sh3.exe reloads it at the latch compare is `for (..; c++)` with `c + 1` at the use; a page's helper defined after its caller sends the caller behind `??_G`; menubase's order needs a stack of devices and SetBitmap's frame is heap-tied when deferred  -- SOLVED (LoadCursors 0x4caa00 MATCH, PageLoading fullcheck OK) / MEASURED (menubase order, Fill, Detect, Place; parB4 pass)

**Mechanism (c2-internals.md "Region pass decompiled"; c2col.py --splits prints the per-block sets):** the region
pass gives every uncoloured symbol a bit, solves out = in & ~kill | gen forward and an anticipation pass backward over
the blocks where it is live, and the rewrite then opens a new web (a reload) at the first use in a block whose entry
set lacks the symbol. Blocks with calls kill every symbol of the round, so the reload follows the block that holds
the last definition or use before the use.

**Applied (natural, no FITTED devices):**
* **menubase/menumanagers CMenuInput::LoadCursors 0x4caa00: MATCH 556/556.** `for (int c = 0; c < count;) { c++;
  sprintf(section, "Cursor %d", c);` -> `for (int c = 0; c < count; c++) { sprintf(section, "Cursor %d", c + 1);`.
  The increment moves from the loop top into the latch, so c's region web reaches the latch compare and sh3.exe's
  `xor eax,eax / inc eax / push eax / mov [c],eax` with the reload before the bottom compare follows (count then takes
  ecx). `while`, `do`, `++c` in the argument and `c = 1; c <= count` forms are 90-155 raw. Line count kept (the freed
  line is a comment), annotation STUB -> FUNCTION.
* **Menu/PageLoading: fullcheck OK** (all 15 MATCH before and after). sh3.exe has LoadPath 0x493a10, ??_GCPageLoadMenu
  0x493cc0, Start 0x493ce0; ours had `??_G` last. LoadPath is now defined after Start (whole-block move, no `__LINE__`
  user, anncheck 0 mismatches): Start waits for LoadPath and is compiled in the end phase, behind `??_G`. A helper
  `ReadBriefing` defined late does the same but /Ob2 declines to inline it into Start (a call).

**Measured, not applied:**
* **menubase order (fullcheck: 0x4cafb0, 0x4cb090, 0x4cba10):** sh3.exe's tail is end-phase sweeps: S1 `??_GMenuTexName`,
  Ease; S2 SetBitmap, Free, Action; S3 SetAnimation; S4 `??_GMenuMoveController`, the MenuItem ctors and dtor; S5
  `??_GMenuItem`. A FITTED stack reproduces it exactly (class `operator delete`s with dead references to a late inline
  in menubase.h behind a menubase.cpp-only macro, `if (0) X();` on the brace lines of Ease / SetBitmap / Free /
  SetAnimation / the MenuItem ctors and dtor, each referencing a function of the previous sweep), but SetBitmap 0x4cc320
  then loses its MATCH: compiled in the end phase its frame swaps `mats` and a spill temp (4 bytes), and in place the
  same tie breaks as soon as 3 or more extra inline declarations are in the header (0-2: MATCH). A heap/symbol-count
  tie, path dependent (scratch-path copies keep sh3.exe's frame). Not applied (it would pin SetBitmap behind a pad).
* **Sensors CSensorsCtl::Detect 0x518700 (opread.py score 100):** not a logic error. The unread fields of the
  GetSensorParams result and of the target are read by ours too (source reads every SSensorParams field with sh3.exe's
  counts; ours keeps `target` in ebp from the entry, so opread's descriptor is lost at the merges: `fld [ebp+8] / fsub
  [eax+8]` = sh3.exe's `fld [ecx+8]` with ecx = arg 2 reloaded). The flagged compare is a one-slot alignment shift of
  the same `contact` / `contact->m_flags & 0x3f` pair.
* **MapTools CSubTypeList::Fill 0x4a9d50:** the three reloads after the `new` block come in on region webs (no web
  opened there), so their order is set by the later spill insertion, not by the rewrite.
* **CMineItem::Place 0x50b740:** sh3.exe's frame (bottom-up) j, i, n, [rx + ddz share 0x18], key, int temp, spacing,
  minDepth 0x30, [dz + ddx share 0x38], dx, depthRange, an unreferenced 8-byte group at 0x50, x, z, y (float, 0x68).
  minDepth is memory-only there (`fstp [0x30]`, `fsub [0x30]`, `fadd [0x30]` in the loop) while ours keeps its first
  web on the x87 stack (`fst` + `fsub st(1)`, a split of the rejected x87 node); y above the 8-byte groups and rx in an
  8-byte group mean those are 8-byte packing symbols in the original (x87 spill temps, not named floats). Not solved.

**Apply to:** a loop counter that sh3.exe reloads at the bottom compare while ours reloads it at the top: move the
increment into the `for` header and write `c + 1` at its uses. A function sh3.exe emits after a `??_G` that ours
emits before it: define one of its TU callees after it (no `__LINE__` user) before reaching for devices.

## 138. A page TU with its own PCH and inline accessors in the PCH header orders `??_G` like sh3.exe (PageTDC fullcheck); the career read written out or through a pointer local fixes the rotated register chain of PageFinal ResetAlpha (843 -> 11 raw) and gives PageLoadCareer UpdateInfo its size; a bool local for a twice-tested field  -- SOLVED (PageTDC order 1 -> 0, four DIFF improvements) / MEASURED (parA2 pass)

**PageTDC fullcheck (applied, order only):** the TU now has its own precompiled header, as PageNetSync (item 110): SH3/build.json
`tu_options` "Pages/PageTDC.cpp" `pch` = PagesG_ext.h, created by the new Pages/PageTDC_pch.cpp (its first include). The CTDC /
CSubTargeting views of PagesG_ext.h get three inline accessors, `CTDC::IsManualSpeed()`, `CTDC::IsLocked()` and
`CSubTargeting::GetTubeCount()` (`m_pTDC ? m_pTDC->GetTubeCount() : 0`, the idiom PeriscopeView.cpp spells out too), and
ResetAlpha, OnOpen, UpdateMode and OnTubeCheck use them. Under /Yu these PCH inlines (and operator delete) get their IL at the TU
end, so `??_GCPageTDC` and the four users are end-phase functions, and Action / Message follow because they call deferred
callees: emission order 1 break -> 0, 14/14 MATCH kept, every function's bytes unchanged. The shared Pages StdAfx.h does not hold
CTDC, which is why the previous round's /Yu trial left ResetAlpha .. Message in place. Item 137's callee-below-caller lever does not reach it: ResetAlpha, OnOpen, UpdateMode and OnTubeCheck call no TU function defined after them (OnOpen's LoadSalvos must stay before `??_G`), and `??_G` itself must wait for a late callee. FITTED (order; build.json comment).

**PageFinal ResetAlpha 0x455f60 (applied, natural):** the "eax/ecx/edx shifted by one" chain started at the `titles[s - 0x4e]` load
of each branch: with `int s = career->m_1fea58` the field value is a colourer variable whose register the following load reuses one
step later. Writing `CCareer* career = g_pGame->m_sim->m_career;` and reading `career->m_1fea58` in the test and again in the
index (both branches) gives 1659 -> 1674 bytes (the original size), exact 299 -> 415 of 426, n 71 -> 0, raw 843 -> 11. Forms that
do not: re-reading the field in the test while `s` stays the index (299), the `CareerF()` inline (297), the branch order swapped
(cl canonicalises it), `?:` for titles[7], the RefreshAll condition nested or without its local. The permuter's 151 -> 33 chain
(149 rewrites) reduced to this one form, which beats it; a second 8-minute run from the new base found nothing better than 22.11.
Left: the 0x98 strcpy temps (edx/cl for ecx/dl) and the A-branch career pointer register.

**Expanding a TU inline helper (applied, PageLoadCareer):** `CareerI()` (PagesI_ext.h: `*(CCareer**)((char*)g_pGame->m_sim +
0x83c)`) written out as `g_pGame->m_sim->m_career` in UpdateInfo 0x468c40: 1962 -> 1940 bytes (the original size), exact 227 ->
335 of 496 (permuter exact 440). The helper call in the big sprintf's argument list made c2 load `CareerI()->m_subName` early and
spill it; written out it is evaluated in argument order as in sh3.exe. The same expansion in FillList 0x4693e0 (exact 446 -> 544 of
971, 3882 -> 3870 of 3854 bytes) and Message 0x46a400 (823 -> 830). PatrolStatus() expanded: +2/+0 (not applied).

**MenuMovie CMenuAnimScroll::Draw 0x44aba0 (applied, natural):** the colour written `(color & 0xffffff00) + *(unsigned char*)&b`
in the Render call, no `rgb` local: exact 82 -> 125 of 152 (516 -> 519 bytes). Left: sh3.exe gives the zero constant and the loop
counter one register (edi), so the loop-entry test after `if (m_lineHeight > 0)` is threaded away, and f stays on the x87 stack
(`fld alpha / fmul st(1)` .. `fstp st(0)`). Without the `if` the size drops to 512.

**Game.cpp AttachSlotModel 0x406530 (applied, natural):** the model-0 not-special arm reads the dressed flag once into a `bool
dressed` local and `extra` between hands and body: 1116 -> 1145 of 1162 bytes, exact 135 -> 258 of 327 (permuter baseline 332
-> 80). `dressed` local without the move (165), the move without the local (131), if/else arms (138), an `e` temp for extra (273
exact but n 135, 1156 bytes), a `CCareer*` local in either CreateCrewModel call, body before hands in the special arm: no or worse.

**Measured, no change:** PageTorpedo Action (the case-1 `m_704/m_708` store order: 6 -> 8 bytes, worse); UpdateCareerDate frame
(c2frame.py: ours has seven 4-byte groups below `text`, sh3.exe six; the extra group is the k3 temp #730, weight 7: GIC() kept
across the scan's back edge, item 131); opread.py (item 135) over the SH3/ DIFFs: no wrong-argument row; the flagged rows checked
by hand (CGame::Activate's SetTimer ecx, PrepareCareerStart's return eax, PageBarracks Message's GetString 0x69/0x6c and m_100 2/3
stores, LoadTorpedo's this->+0x690.. reads in sh3.exe's unrolled slot copies) are alignment or register noise, not logic.
Game.cpp's `CGame100::Method42ef40` (task 3): 0x403c30 is a tail jump `jmp 0x42ef40` with the stack untouched, so ManStation's
second parameter is `bool` in the original (an `int` -> `bool` conversion would emit code); the rename to
`CPageBarracks::ClickCategory(int, bool)` needs `CGame::ManStation(int, bool)`, whose decorated name sh3commands' MenuCmd_decls.h
(agent C) declares as `(int, int)`: not applied, a coordinated change.

**Apply to:** a register chain rotated by one from a table/array index onward: try the struct pointer read twice instead of an int
local holding the field; a call-shaped inline helper (`CareerI()`, `CareerLayout()`) inside a long argument list: write it out.

## 139. A float function whose sh3.exe returns keep their operands on the x87 stack past the final add (`fadd st(1)` / `fxch` / `fstp st(0)` before `ret`) narrows the result first: `return h = expr;` (or a float local, or a `(float)` cast) puts c2's float narrowing (IL op 269) after the add; `new T[n]` for the plain EngAlloc buffers of the CTerrainSector ctor  -- SOLVED (TerUtils GetHeight 0x507f70 MATCH) / MEASURED (parB5 pass)

**TerUtils CTerrainTiles::GetHeight 0x507f70: MATCH 307/307.** sh3.exe ends the two interpolation returns with
`fmul [0.005] / fadd [h] / fxch st(1) / fstp st(0)` (h2 still on the stack, first path: `fld st(1)` copies it for
`h2 - h`) and `fmul [0.005] / fadd st(1) / fxch st(1) / fstp st(0)` (h3 kept, second path); ours consumed h2 with
`fxch` and h3 with `faddp`. Item 134's x87 allocator is not the lever here: the candidate list, priorities and tests
(c2col.py --x87) are the same before and after (h3, h1, h2 on ST, h rejected to memory; only h3's last reference moves
101 -> 103). The IL (c2il.py) differs by one instruction per return: with the result assigned to a float, the final
add is followed by op 269 (the float narrowing that `(float)fabs(..)` also produces), and a plain `return expr` of a
float function has none, so the add is the last x87 operation and pops its operand. Every narrowing form matches:
`return h = ..;` (applied, lines kept), `float r = ..; return r;`, `return (float)(..);`, `h = ..; return h;`; a single
exit (`h = ..` in if/else, one `return h`) stays at 51 bytes. Behaviour unchanged (the value was already a float).
Scan: the only other non-MATCH float-returning function in sh3.exe is Sea Gauss 0x504800 (`return r = r * c` and
three more narrowing forms: 3 -> 8 bytes; its `pop esi` / `fxch` order stays a scheduler tie).

**DIFF improvements (natural, item 135's lever on plain buffers):**
* **Terrain CTerrainSector ctor 0x509230: 602 -> 590 raw.** `geometry->vertices = new float[n][3]` (normals, faceIndices
  `int[n][3]`, faceFlags `unsigned char[n]`, materials `sMaterial*[n]`, texCoords `float[n][2]`, the 16-bit face indices
  `short[n][3]`) instead of `EngAlloc(n * size, 0, 0)` casts: the same `EngAlloc(size, 0, 0)` call through EngOperators.h's
  `operator new[]`, but sh3.exe's order (`lea / shl` of the size, then `push 0 / push 0`) because the inline's size
  parameter is computed first. Left: the zero constant takes ebx (priority 282) and the EngAlloc import pointer ebp (134,
  one register left); sh3.exe has them swapped, and the face loop.
* **Terrain CTerrain::Update 0x50a9c0: 457 -> 454.** `new CTerrainSector*[m_numSectors]` for the `unused` array.

**Measured, no change:**
* **menumanagers UpdateMouse 0x4ca120 (1 byte, `ja` vs `jne` on `test bl, bl`):** 14 forms of the drag test (a second
  `dragging` local, `m_dragging` reread, `== true`, `!= 0`, `(int)`, a negated `&&` chain, a split `bool d2`, the
  assignment forms `if (!dragging) dragging = ..`): `dragging == true` keeps both tests but is 205 bytes (102 raw);
  every other form folds the trailing test (192 bytes).
* **Env CTerrainTypes::GetType 0x50b020 (5 bytes):** the first `fmul [0.001]` before the `m_dimX` load is a scheduler
  tie: five source forms and permute.py --guide (1,608 candidates, no improver) leave it.
* **WaterObject SetupShaders 0x5022c0 (6 bytes):** the RegForTemp cursor (c2trace.py): sh3.exe's `m_foam->m_14` copy
  takes edx and the reloaded `m_program` eax, one rotation step ahead of ours; between the `movzx edx, dl` and the copy
  sh3.exe allocates one more tree temp, i.e. its `m_foam` load (eax) is a tree temp, where ours is the global CSE temp
  v498 (c2il.py: 5 references, colourer eax). A `CSeaFoam *foam` local, a `sVertexProgram *` local, reading `m_14` into a
  float first, and four store orders: identical or worse.
* **scene CGameSim::Message 0x4d9eb0 case 11 (the fstp after `pop edi`):** a float local, a union, `p2`/`msg` as the
  carrier: identical (c2 puts the value in the dead argument slot in every form).
* **WaterObject CWaterObject::Render 0x503400:** sh3.exe keeps `dist2` on the x87 stack (`fcom`, `fld st(1)` into each
  inline's union); ours rejects it (c2col.py --x87: dist2 #21 prio 8, tested after the `fabs` temp #533, prio 8 with
  the later last reference, which is accepted with two kill-point fits). `fabs`/`fabsf`/cast forms of `h`, `h < 1.0f`,
  a ternary clamp, a reciprocal local: identical or worse.
* **Locations CMineItem::Place 0x50b740:** a two-element array for minDepth gives sh3.exe's frame size (0x64: the
  unreferenced 8-byte group) but keeps the `fst` web; a maxDepth local, depthRange before the sqrt, a `-=` form: no
  change. permute.py --guide (15 min): 75.70 -> 50.09 (1,483 candidates) through `ddx` recomputed from x's expression (not a source form).
* **CMenuInput::Update 0x4cac30:** opread's `+0xacc/+0xacd/+0xae0` rows are the linear walk losing `this` after
  the inlined ClearKeys loops; the code is the same up to the register pair (keys/1.0f in edi/ebp vs ebp/edi).
* **MenuEditBox copy ctor 0x4d5880:** `new(__FILE__, __LINE__) char[len + 1]`, `m_text[0]`, a `char *t` local:
  identical (a RegForTemp rotation step at the tail).

**Not reached / skipped:** the spill-insertion pass behind CSubTypeList::Fill's region-web reloads (task 2: not quick,
not located); menubase emission order (no natural mechanism appeared).

**Apply to:** a function returning float whose sh3.exe code finishes with a non-popping `fadd st(1)` (or a `fld st(n)`
copy) and pops the kept operand with `fxch / fstp st(0)` before `ret`, where ours pops in the arithmetic: assign the
returned expression to a float (`return h = ..`) or cast it to float. A plain buffer EngAlloc whose `push 0 / push 0`
sh3.exe issues after the size computation: write it as `new T[n]`.

## 140. frame_map's shifted and crosswise slots as a scan over a directory's DIFFs: an object whose aligned accesses all land 4 bytes off is an element index or a buffer size (CPageEventCamera::Draw prints targets [1] and [2] of a 3-pointer array, UpdateInfo's `section` is 36 bytes); a STUB hides a wrong string literal; two stores of one loop body that map crosswise were written in the other order  -- SOLVED (PageEventCamera Draw 0x44d8d0 MATCH + fullcheck order, UpdateInfo frame) / MEASURED (parA3 pass)

**Method (parA3 scratch fmscan.sh):** `frame_map.py TU SYM ADDR --loose` over every SH3/ DIFF (48 functions, one cl), then the
named objects whose accesses are not at the original offset (`->` without `=`). Three shapes were levers:
* **A local array read at element k+1** (PageEventCamera Draw 0x44d8d0, the 8-byte-short frame of the item 131 scan): `objs`
  mapped to `-0x100` for the address passed to `Message(-0x5f, (int)objs, 0)` and to `-0xfc` for the two reads. sh3.exe passes
  the array at `[esp+0x64]` and reads `[esp+0x68]` / `[esp+0x6c]`: the camera fills three target pointers and the debug text
  prints elements 1 and 2, not 0 and 1 (**logic fix**, binary evidence above). `sRefTarget* objs[3]` alone gives the original size
  (740) and exact 211/223; with the [1]/[2] reads 213. The rest was the load order of the saved camera parameters, which the
  scheduler permutes pairwise from the declaration order: `float x0 = params[0], x1 = params[2], y0 = params[1], y1 = params[3];
  float zNear = view->zNear, e4 = view->_unk_0xe4, zFar = view->zFar;` (every slot was already right): raw 0. The report then
  showed a `.rdata contents` relocation error that the STUB had hidden: sh3.exe's `: ""` fallback is the literal "0" at 0x52149c
  (right after the format string; **logic fix**, the debug text prints "0" for an unnamed target). MATCH 740/740, the TU 7/7.
* **A buffer 4 bytes larger** (PageLoadCareer UpdateInfo 0x468c40, frame 0x464 vs 0x468): every 4-byte slot at the original
  offset, `path` at 0x78 instead of 0x74 above `section` at 0x54: `char section[36]` (PageCareerNew's size for the same "PATROL
  %03d" sections). Frame and slots now sh3.exe's (exact 335 -> 341 of 496; 1943 against 1940 bytes: the sprintf argument
  schedule is left). FillList's frame says the same (`section` at 0x3c, `date` at 0x60), but with [36] ours has one 4-byte group
  more than sh3.exe below it (exact 544 -> 528): not applied until that group is found.
* **Two stores of one loop body mapped crosswise** (PageBarracks Message 0x42f3e0, `cats$` -> the original's `targets` slot and
  back, 60 accesses in the five `case` init loops): `targets[j] = -1; cats[j] = -1;` (exact 4132 -> 4240 of 6084); the
  m_261c-move block's `targets[0] = m_261c` is read before its init loop in sh3.exe (`mov ebx,[ebp+0x261c]` ahead of the
  unrolled stores, kept across the CountUsed calls): `int j, dst = m_261c;` (4240 -> 4266). Its own init loop's crosswise pair is
  a scheduling pair (swapping it is worse, 4120).
Other shifted objects of the scan are packing ties (LoadMenus' `this`/fontIndex, MoveToCareer's cat/count/last: declaration
orders canonical) or alignment noise. A literal scan (parA3 litscan.py: the `??_C@` literals each DIFF references against the
strings its original code points to) found no other wrong literal in SH3/.

**Emission order (PageEventCamera, now all-MATCH):** sh3.exe has `??_GCPageEventCamera` last (0x44dc10, after Message); ours
emitted it after the ctor's vftable-only virtuals. A class `operator delete` declared in the class (through a macro that is
empty for the other includers of PageEventCamera.h) and defined `inline` after the class in the .cpp (`{ ::operator delete(p); }`)
makes `??_G` wait (cl-emission-order.md "??_G and late callees"), so it heads the end phase behind Message: emission order 1 -> 0,
7/7 kept, no code change. FITTED (order only; no pinned entry: the MATCHes do not depend on it).

**Natural DIFF improvements (applied):** MenuMovie CMenuAnimScroll::Draw 0x44aba0: `(float)(color & 0xff)` written in the
product (no `alpha` local) gives the original size (519 -> 516); `m_lines[line + i]` for the text (no `text` pointer, no
`text++`): its strength-reduced pointer is initialised after the hoisted invariants, as sh3.exe's `lea eax,[esi+eax*4+0xc8]`
after `and edx,0xffffff00`: exact 125 -> 148 of 152, raw 30 (left: the `b` store and one push one step later; an rgb local, `|`,
operand order, a byte local: no). Game.cpp `CGame::ManStation(int, bool)` now calls `((CPageBarracks*)m_100)->ClickCategory`
(MenuCmd_decls.h's `(int, bool)` landed): the last Game.cpp alias is gone, 0x403c30 MATCH under its new name.

**Measured, no change:** Update47c670 (do/while/while forms of both m_174 walks, `id`/`cur` locals, `focus` as the last walker,
an `if (g_MenuFocus_p3)` guard: identical or worse); PageTorpedo Action (`(p + i)->`, `i[p]` for the tube rows: canonical);
PageFinal ResetAlpha (career written out in either branch, a `CGameSim* sim` local, a `msg` local for the 0x98 strcpy:
identical or worse); PageTransfer FillFlotillas (every CareerI() written out, the `last`/`date` copies: identical or worse);
PageLoadCareer `LC_SAVE` and UpdateInfo's first CareerI() written out (identical / worse); UpdateCareerDate (named counts for
m_nbDate / m_nFlotillas, the lastf/endf pair hoisted: worse); PrepareCareerStart (sh3.exe keeps two pointer IVs for the
ranges and the quota counts and so has no register left for g_nSeamen; quota/mode locals, the quota expression written out:
no); CGame::Activate (else form, an HWND local: canonical); PageShell Action (m_type/m_04 store order and operand forms:
worse); PageCaptainLog ResetAlpha (sh3.exe has one zero reference more, so 0 is cached in edi: `int count = 0`, `!= NULL`, a
path initializer: no).

**Apply to:** run frame_map over a directory's DIFFs and read the named objects whose accesses are all off by one slot: an array
whose address goes to a callee while its reads are one element higher is a larger array read at k+1; a buffer below the frame
top that is 4 bytes short shifts only the objects above it. After a STUB becomes byte-identical, read its reloc_errors: a
`.rdata contents` error is a wrong literal. Two stores that frame_map pairs crosswise in a loop body are written in the other
order; a member read that sh3.exe hoists above a loop of calls is a local.

## 141. The instruction scheduler read from the inside (c2sched.py): priority = 1024 x (height + successors) + 32768 for a memory read, ties to the IL ordinal, an in-order unit model with a per-unit backlog; split reloads at an edge come out in ascending colourer-node index  -- MAPPED (c2-internals.md "Instruction scheduler", "Split reloads at an edge") / MEASURED (parB6 pass)

**Mechanism (cl 13.10.3077 c2.dll, /O2; REA on a copy, hardware watch on an instruction's `next` field):** after both
register allocators, 0x1078734c schedules each region as a DAG: height = longest latency path to the region end,
**priority = 1024 x (height + successor count) + 32768 when the instruction reads memory (+ 2^23 on a call-argument chain)**,
the ready list is sorted by priority with **ties to the smaller IL ordinal**, and each cycle issues up to three nodes, one per
unit (integer, x87, multiplier), each once its earliest cycle <= cycle + that unit's backlog. Emission order = issue order.
A callee-saved `push` is a node of its own, issued when nothing of higher priority is eligible. The x87 narrowing op 269
emits nothing but takes the integer unit for a cycle. **Split reloads at a region edge** are op 0x26a pseudo instructions
emitted by the edge walk 0x1077c1df in ascending bit order (bit = colourer-node index for int values, symbol number for
x87 values) and turned into `mov` by the operand rewrite; their equal priorities keep that order.

**Reading the targets:**
* **Env GetType 0x50b020:** a cycle question, not a tie: `mov edi, [esi+4]` is eligible a cycle before the first
  `fmul [0.001]` because the integer unit carries a 2-cycle backlog from the `/180` imul; sh3.exe's order needs that backlog
  one cycle shorter at that point (or one more integer node before `push edi`). No source form found.
* **Sea Gauss 0x504800:** `pop esi` loses the integer unit in cycle 11 to the 269 narrowing of fastcos's result (priority
  3072 vs 2048) and follows the `fxch`; 13 forms of c / l / r / the product / the fastcos return type keep the node.
* **MapTools CSubTypeList::Fill 0x4a9d50:** the three reloads after the `new` block are tv572 (node n5), this (n19), k (n27):
  ascending node index. sh3.exe's this, k, tv572 needs tv572's region web to take a fresh index (above n27) instead of the
  freed n5: one more split value, or one node fewer freed, upstream. `name` locals and `&names[j][..]` forms: no.
* **SubCmd ExecuteCmd 0x512570 (agent C):** the GetOrderSpeed result's `fstp` has a latency-0 edge from the call and issues
  in the call's cycle (right after it); sh3.exe's late store needs an x87 node between the call and the store. `(double)`
  casts, a double local, split declarations fold to the same IL (measured on a copy; nothing edited).

**frame_map scan (item 140's method) over the 53 DIFFs of game/, Menu/, menubase/, Sensors/ (parB6 fmscan.py):** no
array-index or buffer-size shape. The shifted objects are the known frame-size cases (CSunHalo::Update, UpsampleHeights,
DrawMuseum, CMenuInput::Update, and two push-count differences: CWaterObject ctor, DrawScrambledText, whose locals and
parameters map 1:1 once the extra save is accounted for) or packing permutations (CheckDamageStatus nWorse/nDamaged, MenuListBox::Draw,
CWaterObject::Render tileX/tileZ, RadioReports AddContact, Sensors Detect); ReadData's `row` in outY's dead parameter slot
is unchanged by moving `int sy = *outY` before row's definition. No string-literal reloc error in a STUB.

**Apply to:** a DIFF whose only hunks reorder independent instructions: run c2sched.py and read the cycle of each node.
Equal priorities in one cycle are an IL-order tie (source order of the statements), unequal ones are height or memory-read
terms (change what depends on the value), and an instruction one cycle late is a unit/backlog question (a different
instruction mix before it, usually not a source lever). A reload order at a loop or join entry is a node-index order:
c2col.py's `NEW nN` lines show it.

## 142. A complete `for (init; cond; incr)` makes a template push_back first used inside it inlinable at later sites: sh3.exe's first loop of UpdateAirStrikes has its increment in the latch and no `continue`, which keeps loop 2's `targets.push_back` a call and retires item 12's zero-trip pin; side locals that sh3.exe re-reads from the units are its missing 8 frame bytes; frame_map and literal scans over the Mission/sh3commands DIFFs  -- MEASURED (UpdateAirStrikes 3114 -> 3004 of 3005 bytes, exact 477 -> 612/828, frame and `this` register now sh3.exe's) / MEASURED (FindContactInSector, Attack, CheckSpeed, Generate, GetUnitTexture, PeekOrder; parC4 pass)

**UpdateAirStrikes 0x4bf4d0 (MisFight.cpp; natural forms, still DIFF, lines kept):**
* **Frame 0xb0 -> 0xa8 (sh3.exe's):** sh3.exe reads `base->m_nSide` / `target->m_nSide` at every use (the side test, the
  playerSide arms, `nearestSub[target->m_nSide]` reloaded after each call, `sideShare[base->m_nSide]` via `[ebx+0x5c]`);
  ours had `int bs = .., ts = ..;`, two frame slots. The side test is written on the members as `b == 2 && t == 1 ||
  b == 1 && t == 2` (the `?:` form materialises a `sete`; sh3.exe's shared `jne` arm is not reproduced by any form).
* **InMissionWindow (MisFight.h):** sh3.exe loads `s->m_nDate`, `s->m_nTime` and `u->m_nExitDate` before the first branch
  (`mov edi,[ebx+0x18]; mov edx,[esi+0xac]` above the `jl`): `int date = .., time = .., exitDate = ..;` (the pair-read
  idiom of item 133).
* **nearestSub's minimum:** sh3.exe loads the index before the DistanceToPlayer call and reloads it for the kept value:
  `nearestSub[s] = nearestSub[s] < DistanceToPlayer(u) ? nearestSub[s] : DistanceToPlayer(u);` (our `D() > nearestSub[s]`
  made an address CSE, `lea edi,[..]`). `power += (float)sq->m_nPlanes * crew * 1e8f / (r * r)` (no `p` local: sh3.exe
  consumes the product with `fdivp`); `int half = 1; if (target->m_pGroup) half = ..size(); half /= 2;` (sh3.exe's
  `mov eax,1` before the `je`).
* **The inline lever (item 12 refined):** ours inlined loop 2's `targets.push_back(u)` (TVector<CEarthCoords*>, first used in
  loop 1 and called out of line there); sh3.exe calls it at both sites. Loop 1 was a complete `for (init; cond; incr)`
  before the site. sh3.exe's loop 1 increments in the latch (`inc ebp` right before the bottom compare): `for (i = 0; i < n;)
  { CUnit* u = ..[i]; if (InMissionWindow(s, u)) { ..nested ifs instead of continue.. } i++; }` (a `while` gives the same
  code). With it, loop 1's `bases.push_back` is inlined without the FITTED zero-trip `for (zpin ..)` (removed: the pin was
  item 12's device for that site). Probes: the pin removed alone 2990 bytes; a for without increment that keeps `[i++]` and
  the `continue`s puts the increment at the loop top (exact 610); the latch form 612/828 and 3004 bytes, `this` in ebx from
  the entry as in sh3.exe. Behaviour unchanged.
* **Left:** frame packing (bases 0x28 / 0x24, playerSide 0x68 / 0x38; playerSide's 4-byte displacement moves the loop-2 head 3
  bytes later, where c2 pads it with a `jmp` over 11 bytes while sh3.exe's head, 14 bytes short of 16, is not padded: c2
  pads a loop head only up to about 11 bytes; UpdateRadioReports' third loop shows the same threshold the other way round),
  the side test's shared `jne`, the odds product order (`power * odds * reach * share` is reassociated the same way in every
  written order). Two guided permuter runs of 14 minutes: 474 -> 268 and 315 -> 256, but the minimised chain (11 of 20
  hunks) is temporaries, casts and copies of `g`, and one rewrite renamed the inner counter while the index kept the stale
  `j` (a behaviour change the scorer cannot see): read permuter chains for counter renames.

**Scans over the 16 Mission/sh3commands DIFFs (item 140's method):** `frame_map.py --loose`: no object whose aligned accesses
all land 4 bytes off as an array index or a buffer size (EvaluateTarget's `to`/`dir` +4 are the byte `full` packed between
`from` and `to` in sh3.exe; CRadioMessageList::Load's +4 is `end` kept in memory, item 133; the others are packing ties). A
literal scan (every `??_C@` literal of the DIFFs looked up in sh3.exe's .rdata): all present, the mismatching inferred
addresses come from misaligned DIFF code. No logic fix.

**Measured, no change:**
* FindContactInSector 0x4c9c60: the land loop's `inc [found]` is a later read-modify-write fold that happens because that
  loop's temps are rotated one step (found and `b` both in eax, nothing to interleave). RegForTemp order (c2trace): sh3.exe's
  surface loop consumes a multiple of 3 rotation picks and the land loop one more (both loops start at edx, the tail at
  eax); ours takes 7 and 7, so one surface-loop pick is not a rotation in sh3.exe. Swapped if/else, `hi = b` first, `++found`,
  `+= 1`, `continue` forms, a split condition, `enemy != c->m_side`: identical.
* CAttackTask::Attack 0x4c2440: the extra rotation step precedes 0x64; the m_n14 switch value (v422) and the m_n08 CSE (v363,
  one symbol reloaded after the calls) are colourer variables in ours, so one of them is a tree temp in sh3.exe. Separate
  `if`s, `(int)` casts, `0xa8 == m_n08`: identical.
* MisCmd::CheckSpeed 0x513fc0 (22 bytes short): sh3.exe keeps `speed` memory-only (`fstp`, then `mov edx,[speed]; mov eax,edx`
  integer copies: a chained `m_refSpeed = m_lastSpeed = speed`); ours accepts its first x87 web (prio 1). Chained forms,
  casts, an early return, `double`, an address-taken alias: identical.
* Generate 0x4be820: the 12 RandomScaled `fild` temps join startTime's group in ours and date's in sh3.exe (date at the frame
  bottom, minute on top); declaration orders, `minute + hour * 100`, locals for the time and tz: identical.
* GetUnitTexture (cross-jumping keeps FLS's sprintf tail in ours, FLG's in sh3.exe; per-arm returns identical), PeekOrder
  (sh3.exe loads p1, p3, p2 of `s_params[i]` from `lea eax,[esi+esi*2]; shl eax,2`; reference, pointer and field-local forms
  worse), UpdateRadioReports (the third loop's missing alignment follows the 2-byte leader copy of the second loop).

**Apply to:** a template member (push_back) that sh3.exe calls out of line at a later site while ours inlines it: look for a
complete `for (init; cond; incr)` between its first use and the site; if sh3.exe's loop increments in its latch, write the
increment at the end of the body (no `continue`). Review a permuter chain for renamed counters before applying it.

## 143. A loaded value is a colourer candidate exactly when it keeps two uses: value numbering makes an optimizer temp per value, the localize pass turns every single-use one into a tree temp; casts, references, accessors, inline helpers, locals and `?:`/`!`/`|` spellings of a compare pair do not change the count  -- MAPPED (c2-internals.md "Where temps come from") / MEASURED (Attack, FindContactInSector; SetupShaders and Activate for agents B/A; parC5 pass)

**Mechanism (cl 13.10.3077 c2.dll; REA on a copy, hardware watches on symbol records with the new `c2symwatch.py`):**
symbols come from 0x1075a0c5 (temps through 0x1075c327). Inside the global optimizer the value-numbering pass 0x107637f3
gives each expression value a temp (kind-15 pool, +0x14 == 0); the unused ones are freed at the optimizer's exit. The
localize pass 0x1075fd04 then replaces every optimizer temp with **one definition and exactly one use** (use not a
call/branch-kind instruction, definition's sources not modified before the use) by a new tree temp (+0x14 = the
definition): those go to RegForTemp's round robin. What is left with two or more uses stays a colourer candidate (no
cursor move). Lowering operand temps (push arguments, vtable/call addresses, bases, a float copied through an integer
register) are tree temps from 0x1075f00f; the switch value is always a candidate (switch lowering 0x1072b9cc). New tool
`re/experiments/c2probe/c2origin.py` prints per temp the creating pass and whether the colourer took it (test
`re/tests/test_c2origin.py`).

**Probe results (c2il.py):** `a == 1 || a == 2` and `G2(a, a)`: one candidate; `GF(f, f)` on a float member: no CSE, two
lowering temps (the second load becomes `mov ecx,eax` after allocation); `G(a); if (a == 3)`: the call kills the value,
the compare reads memory; a local `x = a` compared twice: a kind-4 candidate.

**Targets:**
* **CAttackTask::Attack 0x4c2440:** sh3.exe is one rotation pick ahead at each arm of case 2 (0x64 and 0xb5), then two
  ahead for the rest (ForwardMessage, Reset, case 0): both webs of the `m_n08 == 0xa8 || m_n08 == 0xa9` pairs are
  rotation temps in sh3.exe and one candidate (v363) in ours. A pair needs two uses, which localize does not turn into a
  tree temp; 22 forms on a probe (local, `const int&`, accessor by value / reference, `this[0]`, `*&`, `T* s = this`,
  inline helpers, nested ifs, switch (jump table), reversed / unsigned compares, `!(.. && ..)`, `?:`, bool locals,
  `!= 0`, `|`, volatile (memory compares)) keep the candidate. No source form; no change.
* **FindContactInSector 0x4c9c60:** its m_kind pairs (v245 / v283) are the same candidate shape in both loops; the 7/7
  pick counts are lowering temps. No change.
* **SetupShaders 0x5022c0 (agent B, measured on a copy):** `c[12][3] = m_foam->m_14` is a single-use float copy through
  an integer register, a lowering temp; sh3.exe's edx with the cursor unmoved needs a candidate, i.e. a second use of that
  value or a store between its read and its use. A `float *c12` for the four stores and the m_14 store first: identical
  or worse; float locals read early become x87 values (48-358 byte diffs).
* **CGame::Activate 0x409330 (agent A):** the vtable / KillTimer hWnd loads are single-use in every spelling measured, so
  tree temps; a candidate needs a second read of the same value with no call between.

**Apply to:** a scratch-register DIFF whose rotation is one step off: list the temps with `c2origin.py --func`; a value
that is CAND in ours and a rotation pick in sh3.exe has one use fewer in the original (or vice versa). Change the use
count (a duplicate read without a call or store between, or removing one), not the spelling.

## 144. Above 0x80 bytes the frame's groups are laid out by reference density (weight / size, densest at esp+0): a 12-byte key below a 4-byte counter is a 10-byte key in sh3.exe; a SPLIT loop counter in frame_map is a second variable (FillList's last save loop runs on `cur`); two members read into locals right after a call give sh3.exe's element-address form  -- SOLVED (BuildCrewPage 0x413890, UpdateTips 0x473cf0 MATCH; PageNavigationMap fullcheck order) / MEASURED (parA4 pass)

**Frame groups above 0x80 bytes (c2frame.py, measured):** the packer's group list is size-ascending (c2-internals.md "Frame
slots"), but every frame here is larger than 0x80, and the final offsets (c2frame's `final` lines) follow the summed weight
of each group divided by its size, densest first (BuildCrewPage: k 14/4, key 37/12, guv 36/16, i 7/4, gpos 24/16, n 6/4,
section 26/32 .. ini 47/300, buf2 2/256, bottom-up exactly in that order). Near ties are not always broken by the exact
quotient (PageLoadCareer Message keeps dirA 4/260 below date 4/256; sh3.exe has date first), so treat it as
density-ordered, not as a formula. Declaration order does not enter (five orders of `int i, k` in BuildCrewPage: identical).
* **PageBarracks BuildCrewPage 0x413890: MATCH 3004/3004.** sh3.exe has key at 0x10 and k (address-taken: FindCrewSlotForQual
  writes it) at 0x1c; ours had k at 0x10 below a 12-byte key. With `char key[10]` (37/10 > 14/4; "PozEmblem" + NUL is its
  longest string) the frame is sh3.exe's (raw 58 -> 7); `[11]` keeps the old order. The last 7 bytes were the inline compare's
  setup order (`mov edi,"NULL" / mov esi,eax / mov ecx,5` in sh3.exe): `strcmp(CareerB()->m_e0[0], "NULL")` instead of
  `memcmp(.., "NULL", 5)` compiles to the same `repe cmpsb` over 5 bytes in sh3.exe's order (four other memcmp spellings:
  identical). Behaviour unchanged (equal iff the string is "NULL"). Line count kept.
* **PageUboat SetupBoat 0x45e6a0 (applied):** the same shape (sh3.exe key at 0x18 below `this` and uv): `char key[10]` gives
  sh3.exe's frame, 243 -> 198 raw, exact 675 -> 721 of 767. Left: the `type == -1` gun test and two block placements.

**frame_map SPLIT objects as a scan (parA4 splitscan.py, `frame_map --loose` over the 48 SH3/ DIFFs):** one of our objects
whose accesses go to two original slots for contiguous line ranges is two variables in sh3.exe.
* **PageLoadCareer FillList 0x4693e0 (applied):** `i` went to sh3.exe's 0x20 in the patrol loop and to 0x24 (shared with a
  first-loop temp) in the SectionExists block's save loop. That loop indexed by `cur` (the block's `m_curPatrol` copy, equal to
  the loop's exit value of i there) puts it exactly in sh3.exe's 0x24 group: exact 544 -> 572 of 971, frame 0x960 = sh3.exe's
  (with section[32]; `section[36]`, which frame_map also suggests, leaves 12 four-byte groups for sh3.exe's 11: c2frame shows
  the extra group opened by #2138 / h / sStatus interference, not found). Behaviour unchanged.
* **BuildQualPage 0x414450:** the flooding loop (lines 792-805) has its own counter in sh3.exe, in the slot of the compartment
  loop's `int i` (0x38); a separate `for (int f ..)` lands there but repacks the frame (exact 2030 -> 1881): not applied.
* Others flagged: ShowCrewPage `fj`, Serialize `this` (a spill), Message's cats/targets pair (item 140's scheduling pair),
  PageFinal `titles` (alignment noise).

**PageNavigationMap UpdateTips 0x473cf0: MATCH 292/292.** sh3.exe forms `&m_tips[i]` (`lea ecx,[esi+edx]`) after GetAbsPos and
loads the item once for both size reads, then copies it for the ID read. `float w = m_tips[i]->m_w, h = m_tips[i]->m_h;` right
after the call, compared in the test, gives exactly that (a `MenuItem* t` local, a reference, `(*(m_tips + i))`, nested ifs, an
inline rect helper: 244-285 bytes). The TU is then all MATCH; its order break (`??_G` emitted after the ctor's vftable inlines,
sh3.exe has it last) goes with the destructor declared in the class and defined `inline` after Action (`??_G` waits for its
late callee, cl-emission-order.md): emission order 1 -> 0. FITTED (order only; no pinned entry). No `__LINE__` users;
anncheck 0 mismatches.

**PageAudioSettings Message 0x454050 (applied, natural, still a STUB):** FOCUS_RECEIVED as `if (id - 0x6d00001c == 0) .. else
if (id - 0x6d000020 == 0)` (sh3.exe's `lea/test` pair and the 0 store taken from the difference register) and the ini write
passing `g_Music` (sh3.exe stores al to g_Music and pushes eax with no reload of m_musicOn): exact 179 -> 190 of 251, 888 of 896
bytes. Left: sh3.exe lays the back case out right after the BUTTON_RELEASED dispatch and the apply case behind it (jumping
back), which also gives its apply loop head 16-byte padding; goto / fall-through / post-switch / if-chain forms and the apply
body as a (force)inline helper all keep ours (apply chained into back).

**Measured, no change:** PageCareerMenu Action (permute.py --guide, 3,228 candidates: no improver over 5.29); OnEvent (an
emitter initialised to NULL, three shapes: identical); PageCaptainLog ResetAlpha (eight spellings for the missing zero
reference: `== true`, `(int)` casts, nested tests, `count = 0`, a chained state store, `!count`: identical or worse);
UpdateSlider (`idx = k; idx += ..` and operand orders: identical); TryPromote / FillSecondOfficer / PickBoatName read, not
changed (item 131's notes stand). PageBarracks Message: c2frame lists its 1-byte group (empty, moved: weight 8) below every
4-byte group, sh3.exe has it above three of them (0x1b): the group densities are the lever there, not declaration order.

**Apply to:** a DIFF whose only differences are frame offsets and whose frame is above 0x80 bytes: read c2frame's weights and
sizes, and where a buffer's density is just below its neighbour's, check whether a smaller declared size (the longest string
it holds) gives sh3.exe's order. In frame_map, read SPLIT objects as two variables before trying register ties.

## 145. A float masked through `*(int*)&f` is two frame symbols (the float and its int view, weight 2 each) where an `int* p = (int*)&f` pointer merges them into one of weight 4; a loop's buffer declared in the loop body packs with the counters around it; a clamped bound reduced in place (`w -= x0`) is one slot  -- MEASURED (DrawTerrain 0x4a66e0 frame groups = sh3.exe's, CSunHalo::Update 0x503ce0 frame = sh3.exe's) / MEASURED (parB7 pass)

**Frame scans over the game/Menu/menubase/Sensors DIFFs (parB7 scratch framescan.py / classify.py):** prologue frame
sizes (ours vs sh3.exe) and sh3_regdiff hunks with and without `--nostack`. The functions whose hunks are mostly frame
offsets: CMapView::DrawTerrain (66 -> 20 hunks without stack offsets), CMineItem::Place (26 -> 6), MenuListBox::Draw
(46 -> 18, and 6 with registers normalised as well), CRadioReports::AddContact (86 -> 56), DrawBitmapRotated (38 -> 21:
the four vertex initialisers' store order, not slots), CAttackMapView::DrawAttackView (120 -> 100).
* **Menu/NavMap CMapView::DrawTerrain 0x4a66e0 (applied, natural; frame_map 13 -> 83 of 89 aligned accesses at
  sh3.exe's offset, sh3_regdiff hunks 66 -> 24, byte diffs 142 -> 128, frame 0x12c = sh3.exe's):** sh3.exe packs
  lonStep with sx/dLon, latStep with u/iEnd and fLonStep/fLatStep with sy. c2frame: the masks written as
  `int* pLon = (int*)&lonStep; *pLon &= 0x7fffff;` make lonStep one symbol of weight 4 (key 4000, which collects
  latStep, fLonStep, fLatStep and sy); `*(int*)&lonStep &= 0x7fffff;` gives two symbols (the float, weight 2, and a k3
  int temp read by the fild, weight 2) that fall behind sx/dLon in the packing list and join their group exactly as in
  sh3.exe (`(int&)lonStep` and `int bits = *(int*)&lonStep & mask` compile identically). That leaves one 4-byte group
  more (i0/j0 alone) and the first loop's buf in its own 8-byte group: declared inside the `for` body (as the second
  loop's buf already was) it no longer overlaps j0 and packs into sh3.exe's 8-byte [i0, buf, j0] group (key 875),
  and the frame is 0x12c again. The FITTED i0/j0 copies are then not needed (the counters start from ceil directly,
  128 vs 133 bytes). Left: c2 sinks the mask behind the two ceil calls where sh3.exe keeps it before them (the masked
  value has one use, the fild, so it is a tree temp emitted at its use, item 143; the pointer form keeps it in place
  but merges the symbols), the j-loop bound's register and the x/y `+= step` operand order (`x = step + x`:
  identical). Behaviour unchanged.
* **game/SunHalo CSunHalo::Update 0x503ce0 (applied, natural; frame 0x14 -> 0x18 = sh3.exe's, hunks 35 -> 30, byte
  diffs 618 -> 580):** sh3.exe stores x1 = sx + 16 to a slot, overwrites it with the clamp and subtracts x0 from the
  same slot to get w (0x503d6a / 0x503d8c); `int w = sx + 16; if (w >= vw) w = vw; .. w -= x0;` is exactly that. The
  same form for h moves the frame to 0x1c (sh3.exe keeps y1/h in ebp): not applied.
* **WaterObject SetupShaders 0x5022c0 (agent C's idea):** sh3.exe stores the m_14 register once (0x502557); a chained
  second store adds 7 bytes; `*(int*)&` copies, memcpy and a row pointer are identical. Not solved.

**Measured, not applied (frame groups):**
* **gameinfo CheckDamageStatus 0x4f91d0:** sh3.exe bottom-up hullDamaged, nDamaged, nWorse, [this, #733], nIntact,
  nTubes, n, time, date, hullIntact. Replaying c2's sort (c2frame.kr_sort) with every one- and two-group weight change
  of +-1/+-2 does not give that order: the group membership differs (#733 packs with the `this` spill in sh3.exe,
  which ours keeps live in esi through the report tail), so the frame follows that code difference.
* **NavMap DrawAttackView 0x4a7190:** sh3.exe packs turn with tubes/s/a and course with len; ours turn with len and
  course with tubes/s/a: in sh3.exe len interferes with turn (it opens its own group before course), i.e. len is live
  in the torpedo branch there. Not located.
* **menucontrols MenuListBox::Draw 0x4d2ae0:** with stack offsets and registers normalised the code is identical
  (441 instructions); sh3.exe orders the 4-byte list left, itemW, a, arrowW, [border, i], [rows, itemH], .. where ours
  has itemW and itemH two places later (weights 6 and 4 vs a/arrowW 7). Declaring itemW/itemH at the function or
  block top, the Action twin's spellings of itemH and the rowY step, statement swaps: identical or worse;
  permute.py --guide (1,236 candidates, 490 s stall stop): no improver over 112.56.
* **RadioReports AddContact 0x491f70, Sensors Detect 0x518700, TerrainMaps ReadData 0x506330, scene DrawMuseum
  0x4d90f0:** the group differences come with code differences (AddContact: sh3.exe's four small groups below v vs our
  three; DrawMuseum: 11 groups vs our 8, top separate from f/clearFlags); ReadData's `row` in outY's dead parameter
  slot does not follow from reading `*outY` before row (`sy` first, `int sy = *outY = ..`: identical).
* **gameinfo EvolvePlayerRank 0x4e3290:** `else patrol = 0`, `if (!inCareer) .. else`, a ternary: 246-byte forms
  (worse than ours, 252 of 252).

**memcmp/strcmp scan (task item 144's second lever):** no DIFF of these directories compares against a literal with an
inline memcmp/strcmp (the gameinfo `"."`/`".."` loops and Locations/Terrain strcmps are in MATCH functions; SetupSky's
strcmpi is an import call).

**Apply to:** a float whose bits are masked in place: write the mask through `*(int*)&f` (two frame symbols) before
reaching for pointer locals; a loop's scratch buffer belongs in the loop body when sh3.exe packs it with the
counters; a value clamped and then reduced that sh3.exe keeps in one slot is one variable (`w = ..; if (..) w = ..;
w -= x0`).

## 146. The frame-group sort above 0x80 bytes is K&R's quicksort on `weight * 1000 / size` (integer division, unstable for equal keys): item 144's "near ties" are exact ties of the truncated key, decided by the partition and so by every other group; an element pointer read before a `x[i]->m_state = i < n` store puts the index sum in the dying counter's register  -- MAPPED (c2-internals.md "The group sort above 0x80 bytes") / SOLVED (UpdateSlider 0x417210 MATCH) / MEASURED (parA5 pass)

**The sort (0x107ae0c4, disassembly of a copy of c2.dll):** called by the packer when the frame is above 0x80 bytes, over the
non-parameter groups; K&R's `qsort` (middle element as pivot, `swap(++last, i)` partition, recursion on the left part and a
tail loop on the right) with the comparator 0x107ae9c2: a flag bit first (none set in any SH3 frame), then
`key = weight * 1000 / size` (`imul 0x3e8 / cdq / idiv`), denser first, **equal keys compare 0 and are not kept in order**.
The sorted index order is the bottom-up frame order (offsets are handed out from the last group). c2frame.py now prints the
list before and after the sort with each key, replays the sort (`sort simulation agrees` on all 44 sorted frames of
PageLoadCareer, PageBarracks, CareerUtils and PageUboat) and lists each sorted group's members and offset (`GROUP` lines);
`kr_sort` / `sortkey` replay "what if" edits (test: re/tests/test_c2frame.py).
* **Reading item 144's cases:** BuildCrewPage's key 37/10 = 3700 > k's 14/4 = 3500 (a real density order); PageLoadCareer
  Message's date 4/256 and dirA 4/260 are both key 15, dirB 2/260 and sav 8/1024 both 7: exact ties, and both come out
  reversed against sh3.exe. Replaying the list, one edit elsewhere flips both at once (the 4-byte group {time2, date1, x}
  weight 6 -> 3, or one more 4-byte group of weight 3 at that list position): the buffers' order follows the small groups,
  whose packing differs from sh3.exe's (`this` and `args` share an 8-byte group in ours; sh3.exe has them apart), so the
  buffer ties are a symptom, not a lever. A density change that keeps the key equal does nothing.
* **PageBarracks Message:** sh3.exe's 1-byte group (empty/moved, key 8000 in ours) sits above three 4-byte groups (0x1b), so
  those three have keys above 8000 (weight >= 33) in sh3.exe; ours peaks at 30 with another member mix: the joins
  (interference) differ, not the sort.
* **FillList / PoolPageUp / UpdateCareerDate:** the extra group is a packing (join) difference, not a sort one (PoolPageUp's
  frame is below 0x80: its extra slot is `tv1916`, the adjusted `this` of the case-1 `m_5ec[i]->SetTextID` spilled across the
  index sum; sh3.exe forms the sum first, `lea ecx,[eax+0x3c]` after it). Index operand orders (`i + base + m_1330[1]`, ..)
  and a `MenuItem*` local compile identically (c1 canonicalises the sum); permute.py --guide 255 candidates: none better.
* **Equal-key scan (parA5 ties.py over the traced frames):** UpdateCareerDate n/f, StartNewPatrol q0-q2, BuildQualPage
  file/file2 (key 20, the item-69 FITTED 99-byte size), RebalanceAll/Special/Career targets/cats, ShowCrewPage i/frame and
  last/fk, Action over/time/date, SetupBoat this/uv. Where such a pair is in sh3.exe's order it is held by the partition, so
  any edit that changes a group count or weight can swap it: recheck the frame after edits in these functions.

**PageBarracks UpdateSlider 0x417210: MATCH 1739/1739 (3 raw bytes before).** sh3.exe adds `m_1330[0]` into k's register
(`add ebx,eax`, k is reloaded from its slot afterwards) for the list-0 state store; ours had `int idx = k + m_1330[0];`
(a two-use value, a colourer candidate of its own, item 143) and added into eax. Reading the element first,
`MenuStatBmpArray* it = m_614[m_1330[0] + k]; it->m_state = m_1330[0] + k < n;`, matches (the same with `k + m_1330[0]`;
no local: 538 raw; `idx += ..` / a copy / a compare temp: unchanged). Behaviour unchanged. Lines kept.

**PageTorpedo Action 0x40de40 (6 -> 4 bytes):** the m_2c4 case written `m_704 = -1; m_708 = -1;` (as the m_2f4 case) gives
sh3.exe's `0x708, 0x704` store order in the block the cases share (c2sched: the two stores are equal-priority nodes, tied
by IL ordinal). Left: the tube loop's `[ebx+eax]` address operand order in the test and the else arm (`i[p]`, `*(i + p)`
spellings identical; permute.py --guide 1,698 candidates: none better).

**Measured, no change:** SetupBoat's `type == -1` gun test: sh3.exe ends the -1 arm with `je use / jmp continue`, ours
shares the else arm's `jne` (cross-jump); 15 forms (arms swapped, `!(a || b)`, empty then, gotos, nested ifs, a skip/ok
flag, hoisted `cur`, reread, `?:`): identical or worse (a `bool skip` halves the raw bytes but materialises setne/test).
PickBoatName (the n/m_count stores: equal priority, IL order m_count first; n first in either FITTED arm breaks the arms'
identity, 479 bytes), Update47c670 (the walk copies `it = focus` before / after the m_174 test: identical or worse),
PageLoadCareer Message `type` re-read as `e->m_10` (worse). Serialize 0x42b060: without the header's `volatile` copy
exact 1242 -> 634 of 2130 (size 6315 -> 6067; sh3.exe 5895); kept and now marked FITTED (DIFF only, no MATCH depends on it).

**Apply to:** in a sorted frame, compare integer keys, not quotients; an equal-key pair is decided by the whole list, so fix
the small groups (packing) first and treat buffer-order swaps as a consequence. For a `p[i]->f = i < n` style store whose
sum sh3.exe computes in a loop counter's register, try reading the element pointer into a local first.

## 147. Equal tails are merged after RegForTemp: a statement sh3.exe wrote twice (`Reset(); return;` per arm, a store per `case`) costs rotation picks in every copy before c2 folds the copies; `new T*[n]`'s size is a variable, not a rotation temp; the block where a counter is initialised moves the colourer's priorities  -- MATCH x2 (CAttackTask::Attack, CreateMapViews)

**Symptom.** A DIFF of the original size whose instructions agree up to eax/ecx/edx: from some point on every scratch
register is one or two rotation steps off, and the IL oracle (`ilbatch.py`, `il-oracle.md`) says "MATCH with k forced
decisions `adv:T`" -- k invisible RegForTemp picks that emit nothing. No temp in our IL can be made to rotate there
(item 143: single-use loads are already tree temps, two-use values are candidates).

**Cause.** RegForTemp walks the blocks before c2's tail merging (cross-jumping) runs. Two blocks with identical code are
still two blocks when the scratch registers are picked, and each copy's picks advance the round-robin cursor; afterwards
the copies become one and the picks of the dropped copy are invisible. sh3.exe's source had the statement written out
per arm where ours had one shared copy (a `goto`, an `||` of two arms, a store after the `switch`).

**Reading the oracle output.** List sh3.exe's scratch registers in layout order as a strict eax -> ecx -> edx rotation
(a `mov ecx, this` of a thiscall makes ecx interfere: the vtable load before it skips ecx, i.e. advances by 2). Every
place where the sequence jumps is one invisible pick, or a whole dropped block whose picks sum to that step. Then look
for a statement sequence in the source that reaches the same code from two places.

**CAttackTask::Attack 0x4c2440 (Mission/CrewAI.cpp, 30 bytes -> MATCH, 760 bytes).** Oracle: `adv:409 adv:406 adv:398
col:3:edx`. sh3.exe's picks: arm 1 `ecx edx eax ecx edx`, arm 2 `ecx edx eax ecx edx`, then `eax, edx, eax` for
ForwardMessage / ForwardMessage / Reset, case 0 `edx eax ecx edx eax`. Ours started both arms at eax. Source that gives
it: the time-out is `if (m_n18 > 450.0f) { Reset(); return; }` (one pick before the switch: +1), and case 2 is two
`if`s, each ending in its own `ForwardMessage(0x400a1..); ForwardMessage(0x40093..); Reset(); return;` (three picks that
advance the cursor by 4, since both vtable loads after the first skip ecx: +1 between the arms). The three `Reset()`
calls and the two bodies compile to the same bytes and c2 folds them into the one copy sh3.exe has (the time-out `je`
lands inside the merged body, 0x4c255a). Case 0 reads `m_pOwner->m_pHandler` inline (three tree temps; the `handler`
local was a colourer variable). With only one of the two changes the function is 50 or 23 bytes off, which is why the
permuter kept the local. Behaviour unchanged.

**CreateMapViews 0x4a8e40 (Menu/NavMap.cpp, 6 bytes -> MATCH, 352 bytes).** Oracle: `adv:226:2 adv:214:2` (one pick
fewer before the loop, one extra between the two `case`s). Three source facts:
* `g_mapViews[i] = new CNavMapView(..)` in each case (not `v = new ..` with one store after the switch): the
  `mov reg, [g_mapViews]` of the first copy is the pick between the cases; the two store tails are merged.
* `g_mapViews = new CMapView*[g_nMapViews];`: the inline `operator new[](unsigned size)` receives `n * 4` in its
  parameter (a variable, coloured), where `EngAlloc(g_nMapViews * 4, 0, 0)` computes it in a lowering temp (`lea t,
  [n*4]`, a rotation pick that happened to land on eax). One pick fewer before the loop. An `int size = n * 4;` local
  does the same.
* That variable adds one to R (distinct register values) of its block, which raises the priority of the hoisted
  EngAlloc pointer (referenced there) from -25 to -23, above the two loop-only pointers (-24): EngAlloc then takes edi
  instead of ebp. `int i = 0;` declared after the count is read (before the `if`) takes the counter's reference out of
  the first block (R 4 -> 3 where EngAlloc is referenced) and brings the priority back to -25. Measured with
  `c2col.py --blocks` on the variants: the per-block `prio += W * R * savings` / `prio -= W * R` sums of
  c2-internals.md reproduce -25 / -23 / -21 exactly. The zero register is set at the function top in either form (c2
  hoists it), so the code does not move.

**Not this:** a tail that sh3.exe keeps twice (size differs), and rotation steps whose temp is made by the x87 phase
(WaterObject SetupShaders: the float copied through an integer register takes edx with eax free in ours; `adv:549`).

**Apply to:** any tie DIFF with `adv:` oracle verdicts. Candidates seen: functions with `goto label` to a shared call,
`a || b` conditions whose arms end in calls, `switch` arms assigning one variable that is stored after the switch,
shared `return`-with-call exits. Write the statement out per arm and let c2 merge it. For a callee-saved register swap
between hoisted values of near-equal priority, move a counter's initialisation (`int i = 0;`) to the statement before
its loop, or to the top, and re-read the `POP` order with `c2col.py --blocks`. Corpus (`re/progress/c2_corpus.md`,
`re/tools/c2corpus.py like TU ADDR tN`) lists matched functions whose pick has the same IL shape with the other outcome.

## 148. c2 sorts the operands of add/mul by a hash key built from temp numbers: a base/index or association swap (item 72's "live expressions" tie, item 94's period-4 pins) is decided by how many temps the function creates before the site; an inlined predicate renumbers by one, a zero-trip loop by about five  -- MAPPED (c2-internals.md "Commutative operand sort") / SOLVED (PageTorpedo Action 0x40de40; PageTorpedo / PageShell LoadLayout 0x40bba0 / 0x4109f0, pinned; fable1 pass)

**Mechanism (cl 13.10.3077 c2.dll; debugger watchpoints on the IL operand lists, static disassembly of a copy):** late in the
global optimizer every instruction is turned into a tree and back (0x1075cfd0, pass 0x1075da90). On the way 0x1075cc68 and its
twin 0x1075d908 give each source operand a key at operand+0x10 and, for the commutative opcodes (table 0x1075cd24: 0x278 add,
0x27a mul, 0x27d-0x27f, 0x289, 0x28a; not 0x279 sub), merge-sort the source list (0x1076a2f3, comparator 0x1076a394) by that
key, **unsigned, descending, stable**. The address-mode pass that follows (0x10773108 -> 0x1077302c) takes the first operand of
an add as base and the second as index, so the sorted order is the `[base+index]` order of the emitted `lea` / memory operand
and the association of a three-term sum.

Key (0x1075d388, hash 0x1075d54e):
* immediate: high word 0 (always last);
* variable or temp without a defining instruction: `0x10000 | h`, `h = (number << 6) & 0xffff` for an optimizer temp
  (symbol kind 3: CSE values, induction temps), `number * 32` (16-bit rotate by 5) for other symbols;
* memory operand: `0x10000 | ((fold16(disp) + opnd.w4 - 0x24a + (h(base) << 8)) & 0xffff)`: of the base only
  `(number & 3) << 14` (kind 3) or `(number & 7) << 13` survives; the index does not enter;
* a nested expression, or a memory operand whose base is a single-use tree temp: the defining node's key, >= 0x01010000, so it
  goes before every leaf.

Checked at the comparator (keywatch.py): PageTorpedo Action's `m_848->m_tubes[i]` is `[#922] + #1440`: memory key 0x18008
(`(922 & 3) << 14`, + 8), induction temp key 0x16800 (`1440 << 6`), so memory first = `[eax+ebx]`; sh3.exe has `[ebx+eax]`.
Swapping the two operands of the three adds at the `pre` stop of the oracle (0x1075fa6e, new) gives MATCH, and swapping them
at the optimizer's entry does nothing (they are re-sorted).

**What it means for source:** the order never depends on spelling (`i[p]`, operand order, casts, `!= 0`, ternaries,
declaration order: 26 forms identical) and always on **how many temps exist before the two operands were numbered**. That is
item 72's "flips every 4 live expressions with a phase per site" ((number & 3) of the base) and item 94's pin periods. What
renumbers without changing code: each inlined call of a small function (+1 on later optimizer temps, +4..8 on induction
temps), a zero-trip `for` loop (about +5). What does not: any respelling c1 folds, an inline defined but not called. The step per device differs (a folded
`forceinline` pin about 2, an identity inline about 1), so sweep counts instead of computing them.

**Cases:**
* **PageTorpedo `CPageTorpedo::Action` 0x40de40 (1607 bytes, 4 raw -> MATCH).** The two guards of the function written as
  inline predicates (`TorpInGame()` for `g_pGame->m_pageGame && ..->IsActive()`, `TorpNetMode()` for the four-mode test): base
  temp #922 -> #924, key 0x18008 -> 0x10008, below the induction temp (#1449, 0x16a40), all three tube sites flip. One predicate alone gives
  #923 (0x1c008, no change). The page-active test is spelled out at 60+ sites of the pages and is a likely original inline,
  but the pair is chosen by the key, so both are marked FITTED (small device, not pinned).
* **PageTorpedo / PageShell `LoadLayout` 0x40bba0 / 0x4109f0 (1593 bytes each, size 1591 -> MATCH).** `career->m_guns[k]` is
  `[career] + #963 + #996` (two induction temps: keys 0x1f0c0 / 0x1f900); sh3.exe has them the other way round, which needs
  #996 to wrap past 1024 while #963 does not: 28..60 more temps. 7 zero-trip loops on the brace line (window 6..8; 16..24
  folded pins and 28..32 nested identity inlines give the same): `TORP_LL_PINS` / `SHELL_LL_PINS`, FITTED, pinned
  (re/tools/data/pinned_matches/sh3exe.json). sh3.exe's function had about 30-45 more IL temps than ours: unknown inlines.

**Apply to:** a DIFF hunk that is `[a+b]` against `[b+a]`, `(a+b)+c` against `(a+c)+b`, or an `add r,[mem]` against
`mov r2,[mem]; add r,r3`. Run `keywatch.py TU ADDR` (scratch of this pass, see diff_classes.md) to read the two keys, compute
the temp shift that flips them, then look for the inline helper the original plausibly had (predicates, accessors, min/max
as functions); if none is believable, a pin sweep on the brace line (`pinsweep.py`) and the pinned list. Sweep result over
the SH3/ DIFFs (1..16, 18..40 loops on the brace line of 25 functions): no further MATCH; the earlier pin passes (item 94) had
found the others. New tools: re/experiments/c2probe/c2keys.py, ilpatch2.py; re/experiments/tieclass/pinsweep.py.

## 149. A statement behind an if/else is copied into each arm by c2 (one IL statement, one pick, the arm's own loads shared with it): written once per arm instead, a float stays on the x87 stack and every arm picks its own register; a 12-byte record read field by field loads at absolute addresses, and a float-typed copy of a field is stored and reloaded where an int copy forwards the register  -- MATCH x2 (MisCmd::CheckSpeed 0x513fc0, OrdersQueue::PeekOrder 0x516ee0; fableC2 pass)

**Problem.** Two sh3commands DIFFs whose STUB notes read "sh3.exe keeps the value in memory". CheckSpeed 0x513fc0 (415 bytes
for 437): sh3.exe stores `speed` once (`fabs; fstp [speed]`) and reloads it at every use, copying it to the two members
through eax/edx; ours kept it on the x87 stack. PeekOrder 0x516ee0 (579 for 591): sh3.exe loads the queued parameters p1,
p3, p2 with absolute displacements, stores p3 into its frame slot and reloads it for the `*p3` store; ours copied the record
through a pointer and forwarded p3 from its register.

**CheckSpeed: the inverse of item 147.** Item 147: a statement the source has once per arm is picked once per copy before
c2 merges the copies. Here it is the other way round: sh3.exe's three exits each end in `m_lastSpeed = speed`, but with
ONE register for the two copies in the `speed > m_lastSpeed` arm (after the loop and on the fail path, both eax) and the else
arm's copy sharing its load with that arm's `m_refSpeed = speed` (`mov edx,[speed]; mov eax,edx; mov [ref],edx;
mov [last],eax`): one IL statement behind the inner if/else, copied into each predecessor by c2 after RegForTemp (the copy
on the fail path sits after the else arm, where the tail was). Source:

```cpp
if (m_quietFrames > 0) { m_lastSpeed = speed; m_refSpeed = speed; }
else {
    if (speed > m_lastSpeed) { if (.. && ..) { /* the announcement loop */ } }
    else m_refSpeed = speed;
    m_lastSpeed = speed;          // once, behind the if/else
}
```

With the store written in each arm (`.. m_lastSpeed = speed; } else { m_refSpeed = speed; m_lastSpeed = speed; }`) the x87
allocator accepts `speed`'s first web (c2col --x87: `n15 prio 1 => ST`) and the function is 22 bytes short; with the single
statement the value is live across one more block boundary, the web is rejected and `speed` lives in its frame slot.
Measured on the way: an int-typed copy `*(int *)&m_lastSpeed = *(int *)&speed` in any one arm also forces the slot (437 bytes,
31 bytes off: the rotation is one pick behind from the store after the loop on, and the else arm lies before the fail copy);
`#pragma optimize("p", on)` gives 430 bytes (not sh3.exe's shape); reference-taking inline helpers and `*&speed` fold away.
How to read it: an else arm whose two stores read one load through two registers (`mov edx,[x]; mov eax,edx`) while the
other arms use a single register for the same store is that store written once behind the arms.

**PeekOrder: field loads and a float-typed copy.** `Params p = s_params[i];` is a 12-byte record copy: c2 takes the
element address into a register (`lea edx,[ecx*4+s_params]`) and loads `[edx]`, `[edx+4]`, `[edx+8]`. sh3.exe loads
`[eax+s_params]`, `[eax+s_params+8]`, `[eax+s_params+4]` (eax = i*12): three separate field reads,
`p.p1 = s_params[i].p1; p.p2 = ..; p.p3 = ..;` (the order p1, p3, p2 is the scheduler's: p3's chain is one store longer).
The stored-and-reloaded p3 is a float-typed copy, `*(float *)p3 = *(float *)&p.p3;`: a float copied from memory to memory
goes through an integer register but reads the frame slot (no forwarding from the register that still holds the value),
exactly as the function's `float value = *(float *)&p.p1` does for p1. An int copy `*p3 = p.p3` forwards edx and drops
the store. The spelling is marked FITTED in the source: every caller passes 0 for p1..p3, so the real pointer types are
not known; the binary only says that p1 / p2 are written as ints and p3 as a float.

**Not reached with the same reading (measured, fableC2):** PopOrder 0x516c90 (the shifting loop through an element pointer
`Params *d = &s_params[j]; d->p1 = d[1].p1; ..` gives sh3.exe's load / load / store order, 26 -> 22 bytes; left: sh3.exe
recomputes `i*12` for the loop where ours reuses the search loop's, so the p3 load can take the dying eax there; 40 forms),
SubCmd ExecuteCmd 0x512570 (MATCH later the same day with item 155's comma form; before that: the three late `fstp`: BezierPatch 0x5072b0, a MATCH function, has the same late store because
an x87 pop issues in the call's cycle and holds the x87 unit; in ExecuteCmd the code before the calls is byte-identical, so
the store's earliest cycle is call + 2 for another reason; a `float` third parameter for the periscope order, double-returning
callees, union / inline / memcpy spellings of the bit copy: identical code), FindContactInSector 0x4c9c60 (7 of the 9 missing
bytes are `found++` as load / inc / store in the land loop only), GetUnitTexture 0x4b9260 (sh3.exe has the
`if (sensor)` test once per predecessor with the pushes hoisted into it and both lookups merged; writing the dispatch out per
path gives 895..946 bytes for 910: the copies do not merge), CTargetTask::SelectAttackTarget 0x4c4490 (c2sched: ours issues
the copy's vptr / m_fY stores while the `[edx+0x84]` load waits; they carry an ordering edge to that load, priority 13312
against `push esi` 11264; sh3.exe's order needs them below 9216, i.e. without that edge; the handler read hoisted into a
local before the copy: worse).

**Apply to:** DIFFs whose note says a float "stays in memory" / "rides the x87 stack", an arm with a doubled register for
one loaded value, a record copy whose loads have absolute displacements, and a value that is stored to its slot and read
back although its register is still live.

## 150. Source statement order is c2's pick order, not the layout: a condition tested again in a later statement or in both operands of an `||` is threaded into a jump while the scratch registers are still picked in statement order; a chain written out per arm leaves the merged layout; a run of indexed stores is an unrolled loop whose temps the function needs; promoted globals are loaded in first-reference order  -- MATCH x2 (CGame::Activate 0x409330, CPageUboat::SetupBoat 0x45e6a0), 2 pinned devices replaced (PageTorpedo / PageShell LoadLayout) (fableA2 pass)

**Symptom.** A tie DIFF whose blocks are sh3.exe's but (a) every scratch register after some point is one rotation step
off and the oracle wants a cursor move that no temp can supply (`cur:T:eax`, il-oracle.md Activate), (b) a conditional jump
goes to another copy of the same epilogue, or sh3.exe has `je X / je X / jmp Y` where ours has a tail-merged `jne Y`, (c) an
arm of an if/else sits out of line between two arms of the statement that follows it, (d) the operand order of one `[base +
index]` address differs and only a pin sweep (item 94 / 148) fixes it, (e) two loop-invariant global loads before a loop come
in the other order.

**1. Pick order = statement order (Activate, 12 bytes -> MATCH, 130 bytes).** RegForTemp walks the blocks in the order the
statements were written; block placement and the threading of a repeated test come later. sh3.exe's three hWnd loads are
eax (KillTimer), ecx, edx (the two SetTimer calls of the inlined StartTimer) with the KillTimer block laid out *before*
StartTimer: the picks of StartTimer happened first. Source:
```
if (active && m_sound) m_sound->Message(3, 0, 0);
if (!active) StartTimer();
else if (m_66c) { KillTimer(m_hWnd, m_66c); m_66c = 0; }
```
Three statements that each test `active`. c2 threads the second test (one `test al, al` remains), lays the active path out
as sound / KillTimer and puts StartTimer at the end, but the cursor went sound (eax) -> StartTimer (ecx, edx) -> KillTimer
(eax). The `je` of `if (m_66c)` also lands on the epilogue copy behind the KillTimer block, sh3.exe's "independent byte".
Every single-block form (`if (active) { .. return; } StartTimer();`, else forms, 40+ spellings, all pins) keeps the
layout order as pick order. **Reading:** list sh3.exe's rotation picks per block; if they are a strict eax/ecx/edx
rotation in an order other than the layout, that order is the statement order.

**2. A test repeated in both operands of `||` (SetupBoat, first of four facts).** sh3.exe: `cmp type, -1 / jne A / load
cur / cmp gun, cur / je OK / cmp cur, -1 / je OK / jmp NEXT / A: cmp gun, [..] / jne NEXT / OK:`. The unconditional `jmp NEXT`
is a threaded test: `if ((type == -1 && (gun == E || E == -1)) || (type != -1 && gun == E))` with `E` written out. When the
first operand fails with `type == -1`, the second operand's `type != -1` is known false and c2 jumps straight out. The
nested form (`if (type == -1) { if (gun != cur && cur != -1) continue; } else if (gun != E) continue;`) ends both arms in
the same `jne NEXT`, which c2 cross-jumps (`cmp cur, -1 / jmp L / L: jne NEXT`): same size, 198 raw bytes -> 74.

**3. A chain written out in each arm (SetupBoat, second fact; item 147's merge read from the layout).** sh3.exe's `!keep`
slot loop: `je EQ / jne EQ / load defaults / CHAIN: cmp g, 0 / .. >= 0 arm .. / .. -1 arm .. / EQ: load m_equip / jmp CHAIN /
last else arm`. The m_equip load sits between two arms of the chain that both paths share. Source: `if (boat != x && patrol
== 0) { if (defaults >= 0) {..} else if (defaults == -1) {..} else ..; } else { if (m_equip[i] >= 0) {..} else if (..) {..}
else ..; }`: c2 merges the second copy's arms into the first copy from the end, keeps the last block (the final else) of
the second copy and leaves the second arm's load in front of it. With one chain after an if/else that only picks the value
the load is laid out inline (74 raw bytes -> 4). **Reading:** an arm placed out of line *inside* the statement that follows
the if/else means that statement was written in both arms.

**4. A run of stores with consecutive indices is a loop (PageTorpedo / PageShell LoadLayout, pinned devices removed).**
`for (int s = 1; s < 7; s++) m_8f4[s]->m_state = 0;` is unrolled by c2 into the six `mov ecx, [esi + N] / mov [ecx + 0x8c],
0` pairs of sh3.exe, and its induction temps renumber the later ones: item 148's operand sort of the gun loop's `m_guns[k]`
address comes out as sh3.exe's without `TORP_LL_PINS` / `SHELL_LL_PINS` (7 zero-trip loops each). With the six stores
written out the function is also 2 bytes short. Same for CPageAcademy::StartExam's four `case` arms (`m_equip[1..6] = -1`):
as loops and without `PA_SE_PINS` the function has sh3.exe's size and 1-6 raw bytes left (two operand-sort sites; the pins
stay there). Scan: DIFF or pinned functions with >= 3 consecutive lines that are equal up to one number.

**5. Temp count through spelling (SetupBoat, third fact; item 148 from the source side).** After 2. and 3. one address
`[career + (0x1d9800 - this) + &m_equip[i]]` was associated the other way: its two induction temps #3019 / #3080 straddled
3072 (`(n << 6) & 0xffff` wraps every 1024 temps); sh3.exe needs both on one side, i.e. >= 53 temps more or >= 9 fewer.
A value tested twice through a local (`int g = GIU()->m_equip[i]; if (g >= 0) .. else if (g == -1)`) costs about 30-40
optimizer temps less than the expression written at each test (`if (GIU()->m_equip[i] >= 0) .. else if (GIU()->m_equip[i]
== -1)`), same code. With the six chains of the function written without locals (the style of fact 2's condition) the
address is sh3.exe's. Measured with `c2keys.py` (pairs of kind-3 temps per variant; the deltas of two edits do not add
up, sweep the combinations: 96 forms, 51 with the site right).

**6. Promoted globals are loaded in first-reference order (SetupBoat, last 2 bytes).** The search loop `g_subAmmoCfg[rc].
m_type == g_CampaignMode && ..m_version == g_subVersion` keeps both globals in registers; their loads in front of the loop
have equal scheduler priority and come out in IL order = c1's symbol order = the order in which the function first names
them. sh3.exe loads g_subVersion first although it is compared second. Any earlier mention flips it (`(void)g_subVersion;`,
or `int rc, ver = g_subVersion, mode = g_CampaignMode;` and the locals in the condition: kept, FITTED order). The spelling
of the condition itself cannot: the compare order follows it (type first in sh3.exe). The same should hold for locals
(declaration order) wherever c2sched shows two equal-priority reloads at one edge (item 141).

**What did not move with these levers (measured):** DrawPlayerName 0x44c860 (a second `WriteText` copy on the `m_max <= 5`
path raises cam's priority exactly as the colourer model says, 18 -> 5 raw bytes, but the merged tail has `mov ecx, esi`
before `push eax`: c2 relinks a merged tail's tie pair, so sh3.exe had one copy), PageFinal ResetAlpha (the mode test
order and a `m_lines[i]` loop: identical), OnEvent (result-variable forms of `e`: identical), PickBoatName (`n++` first:
stores right, registers swapped), CPageBarracks::UpdateOfficer (inline predicates, no `b` local: the 3 bytes stay; pins
kept).

**Apply to:** rotation ties with an `adv:` / `cur:` verdict in a function that tests one flag in consecutive statements;
`je / je / jmp` in sh3.exe against a `jmp` to a shared `jcc` in ours; an arm out of line; pinned functions that initialise
several array elements one by one; two hoisted loads in the other order.

## 151. A pointer copied to a register and used for two loads while the original register serves the later ones (`mov eax,ebp; mov edx,[eax+0xac]; mov eax,[eax+0xa4]`) is the member re-read at each use: an inline that takes the owner and reads `group->m_pLeader->..` per access, not a `leader` local  -- MATCH x2 (CMisUnitsConfig::ReportContacts 0x4c9330, UpdateRadioReports 0x4c9550; fableC2 pass)

**Problem.** Both functions' group loops test the leader's time window. Ours loaded the leader into a local and called
`IsInTimeWindow(leader)`: the leader sat in eax, the dates in edx / esi, the time in ebp (536 bytes for 537, 987 for 1003).
sh3.exe has the leader in ebp, copies it to eax for the two date loads (the copy dies in the second load) and compares the
two times through ebp.

**Reading.** The second register is a second read of the same memory. `group->m_pLeader` is read for the null test (ebp); the
window test reads it again for `first` / `last` (value numbering knows the value is in ebp, so the re-read becomes the copy
`mov eax, ebp`, a tree temp with two uses in one statement) and again for each time compare (single uses, folded into
`[ebp+0xa8]` / `[ebp+0xb0]`). A local `leader` passed to the inline is one value with one register; pointer copies and
accessor inlines inside the inline fold to the same code. Source (MisUnitsConfig.h):

```cpp
inline bool CMisUnitsConfig::IsInTimeWindow(CUnitGroup* group)
{
    long date = m_nDate, time = m_nTime;
    long last = group->m_pLeader->m_nExitDate, first = group->m_pLeader->m_nEntryDate;   // last first: sh3.exe's load order
    if (date < first || date > last) return false;
    if (date == first && time < group->m_pLeader->m_nEntryTime) return false;
    if (date == last && time > group->m_pLeader->m_nExitTime) return false;
    return true;
}
..  if (group->m_pLeader && IsInTimeWindow(group)) { .. group->m_pLeader->m_dReportTimer .. }
```

UpdateRadioReports already re-read `group->m_pLeader->m_nReportInterval` in its body (written that way to match), which is
the same habit of the original code. MisUnits' two callers keep `IsInTimeWindow(leader)` (they match with it).

**Apply to:** a DIFF where sh3.exe holds one pointer in two registers, or keeps it in a callee-saved register for a short
range without a call in it (it interferes with the four values of the test), and ours has a named local for it.

## 152. A walk whose start is copied before the guard, or whose first test reads the start and not the copy, went through an inline helper's by-value parameter  -- MATCH (CPageLayout::Update47c670 0x47c670, 1113 bytes; fableA2 pass)

**Symptom.** A tie DIFF of the "pure move" class (item 120) at a search loop `for (it = start; it; it = it->parent) if
(it->id == ref->id) ..` that is guarded by `if (ref)`. sh3.exe at the first site: `mov edx, [m_174] / cmp edx, ebp / mov eax,
ecx / je` (the copy `it = start` sits in the guard's block, in front of the `je`); ours `cmp / je / .. / mov eax, ecx` (the
copy inside the guarded block). At the second site, where the caller has already tested `ref`: sh3.exe `cmp ecx, ebp / mov
eax, ecx / je` (tests the start), ours `mov eax, ecx / cmp eax, ebp / je` (tests the copy). 11 raw bytes, no rotation or
colour decision in the oracle moves more than one of them.

**Cause.** The walk is an inline function and its start is a by-value parameter:
```
inline bool IsUnderItemL(MenuItem* it, MenuItem* ref)
{
    if (ref) {
        for (; it; it = it->m_parent)
            if (it->ID[0] == ref->ID[0])
                return true;
    }
    return false;
}
```
The argument copy is made when the inline is entered, i.e. before the helper's own `if (ref)`; the scheduler then puts
the copy between the compare and the jump. Where the caller's `if (m_174)` encloses the call, the helper's guard folds
away but the parameter copy still precedes the loop's first test, and that test is done on the source of the copy.
Written in place (`if (m_174) { for (MenuItem* it = focus; ..`) the loop variable is initialised inside the guard and
tested itself. Both sites need the helper; the helper without its own guard (the guard at the call) is 6 bytes shorter.
This is items 121 / 122's by-value parameter rule (an argument load moves to the call site) seen on a pointer copy.

**Not this (measured):** PageEffects OnEvent 0x46c160 (the emitter lookup as an inline taking `ev->m_44` or `ev`, four
return shapes: identical, the esi save stays one block late); PickBoatName (a list Add helper: 431 bytes for 447).

**Apply to:** MOVE-class ties at guarded pointer walks and searches (`mov reg, reg` on the other side of a `jcc`, or a
`cmp` on the copy against sh3.exe's `cmp` on the original).

## 153. The cached zero is a colourer candidate with a benefit threshold: stores through pointers count one each, compares and `this`-member stores nothing, a call argument costs; two arms that each end in the same stores count them twice before c2 merges the tails  -- MATCH (CPageCaptainLog::ResetAlpha 0x475ff0, 473 bytes; fableA2 pass)

**Symptom.** A size-diff DIFF a few bytes *larger* than sh3.exe, same blocks: sh3.exe has `xor edi, edi` at the first test
and uses the register for every zero of the function (`cmp ecx, edi`, `push edi`, `cmp [mem], edi`, `mov [p + 0x8c], edi` x3);
ours has `test`, `push 0` and three `mov [p + 0x8c], 0`. STUB notes of the form "the original caches 0 in edi (one more zero
reference somewhere)".

**Mechanism (c2col.py, c2-internals.md "Global colourer").** The `#0 k13` nodes of the colourer trace are *constants*
(0, 1, ..), one node per value, live from the first to the last use. For the zero of ResetAlpha: `POP n3(#0 k13) prio 3
benefit 2 refs 6`, `PICK .. => edi`, and yet no register in the code: a constant that is picked with benefit < 3 is
dropped again (callee-saved register, save cost). Per block (`--blocks`) the zero gets savings only for the three stores
through loaded pointers (3), 0 for the two compares, and the `push 0` argument of a call nets -1 (the call-site cost of
item c2-internals "Op 0x26b"): 2. Measured: one to three more `this->m = 0` stores in the same block leave the benefit at 2
(490, 496, 508 bytes: every store is another imm32); a fourth one, `m_text = 0`, which also makes the m_text argument of the
following call the constant, gives 3 and the zero is cached. So "one more zero
reference" is true only for references that count.

**Source form.** The two arms of the if/else each end in the same statements, and c2 counts them per arm before it merges
the tails (item 147):
```
if (in game) { ..; m_text = ..; m_shownPage = MissionLogCL()->m_nCount; m_editGroup->m_state = 0; m_128->m_state = 0; }
else         { ..; m_text = ..; m_shownPage = ..m_log.m_nCount;         m_editGroup->m_state = 0; m_128->m_state = 0; }
m_148->m_state = 0;
InitLogText(.., m_shownPage, ..);
```
(no `count` local). The zero's benefit is 4, it takes edi, the two tails `mov [esi + 0x140], eax / mov [ecx + 0x8c], edi /
mov [edx + 0x8c], edi` merge into sh3.exe's join block, and m_shownPage is read back from memory for the call (the two
pointer stores in between may alias it), also as in sh3.exe. The split is fixed by the rotation picks: each arm's copy has
exactly the two pointer loads after the count is stored (ecx, edx), so the else arm starts at eax as in sh3.exe. Measured
around it (same statements, other splits): all three stores per arm and the count stored behind them 468 bytes (the count
is live in eax over the copy: four cursor steps); count + three stores per arm 523 (the arms' counts land in different
registers, no merge); one store per arm 474; two stores per arm with the count behind the if/else 473 bytes / 14 raw;
count + one store 474; everything behind the if/else (the old form) 484.

**Apply to:** DIFFs larger than sh3.exe whose only structural difference is a zero (or 1 / -1) register that sh3.exe has
and ours lacks, or that sits in another register: read the constant's `POP .. benefit` line; if it is 2 short of being
kept, look for an if/else whose arms could each have ended in the stores that follow it. Candidates noted in STUB lines:
PageUboat FillGunLists (zero / j in ebx), PageLoadCareer FillList (zero in ebx), PageBarracks Action (1 / -1 in ebx / ebp
reversed), MenuMovie CMenuProgressBar::Draw (0 / 0.3f in ebx / ebp), game/Terrain CTerrainSector ctor (the zero register).

## 154. c2's ambiguous stores: a store through an inline helper's pointer parameter (or through a variable index) kills the loads around it and keeps order edges to every later store; the reload behind it is a rotation pick whose `mov` a late pass deletes when the register still holds the value (an `adv:` verdict on straight-line code), and the scheduler orders such stores by edges instead of ordinals  -- MATCH x3 (WaterObject SetupShaders 0x5022c0, scene SetupSky 0x4d6dd0, menucontrols MenuCheckBox ctor 0x4d5250; fableB2 pass)

**Symptoms.** (a) A tie DIFF on straight-line code whose scratch registers are one rotation step off from some instruction on, oracle
verdict `adv:T` (item 147), but no statement is reached from two places. (b) A store-order DIFF that the oracle calls NONE: a
hoisted load (`mov ebx, [__imp_X]`) or a group of stores sits a few instructions earlier or later than in sh3.exe.

**Mechanism (c2sched.py nodes, ilpatch.py --dump at `local`).** c2 gives every memory operand an alias class. A store whose
address is `this + constant` (or a named local / a constant array element) is exact. A store whose address comes from a pointer
*variable* that c1 hands to c2 as a variable -- the pointer parameter of an inlined helper, an element indexed by a variable
(including the copies of a loop that c2 unrolls later and a statement after the loop that uses the loop variable) -- is
ambiguous, even though the final instruction is the same `mov [esi+N], reg`. Two consequences:
* **Value numbering:** loads made before the store are not reused after it. In SetupShaders `m_foam` is read again after
  `SetVector(c[12], ..)` (`t672 <- [esi+350]` at the `local` stop, a single-use tree temp = a RegForTemp rotation pick that takes
  eax). A late pass then finds eax still holding `[esi+350]` and deletes the `mov`; the pick's cursor step stays. That is the
  "invisible pick" of `adv:549`: with the cursor one step on, `m_foam->m_14` goes through edx and the reloaded `m_program` through
  eax, as in sh3.exe. (Item 147's merged tails are the other source of invisible picks.)
* **Scheduler DAG:** an ambiguous store has an ordering edge to every later store and load of the region; exact stores have
  edges only to the loads that may read them. More successors = higher priority (item 141: `1024 x (height + successors)`), and
  an edge is a hard order. SetupSky: the three stores of `VecCopy(&sea.m_heightScale, &env->waveHeight)` gain 7 / 6 / 5 successors,
  which puts store 2 above the `mov ebx, [__imp_ColorToQuat]` load (priority 56 units) and leaves store 3 below it: the load
  moves two instructions down, exactly sh3.exe. MenuCheckBox ctor: the eight stores of the unrolled `for (i < 4)` loop all had
  edges to the m_sounds stores and came first; sh3.exe has m_frameA/B[3] behind the colour stores, which is `for (i = 0; i < 3;
  i++)` + the fourth state written after them through `i` (ambiguous: keeps its edges to the stores after it, so it stays
  ahead of `m_checked`); with `[3]` written as a constant the two stores are exact, lose every edge and sink to the m_104 stores.

**Source forms.**
* SetupShaders: `SetVector(c[12], m_foam->m_18 / (m_sea.m_heightScale * 3.0f), m_foam->m_18 / (m_sea.m_18 * 3.0f),
  m_foam->m_scroll); c[12][3] = m_foam->m_14;` -- the library's own `inline void SetVector(float *v, float x, float y, float z)`
  (Terrain.cpp, scene.cpp). The right-to-left argument evaluation is also where sh3.exe's x87 order scroll, tz, tx came from (the
  three locals of the earlier form only imitated it). 22+ forms without the helper had failed.
* SetupSky: `VecCopy(&sea.m_heightScale, &env->waveHeight);` for the first three sea fields (the grid scale x / height / z);
  a second VecCopy for the next three is neutral, VecCopy for the second triple alone does nothing.
* MenuCheckBox ctor: three states in the loop, `m_frameA[i] = 0; m_frameB[i] = 0;` after the colours (marked FITTED: the split
  is measured, the reason for it in the original is not known; an inline `SetFrames(this, 3, 0, 0)`, a pointer `p = &m_frameA[3]`
  and `if (i == 3)` inside a 4-trip loop give the same bytes).
* A pointer *local* initialised with `&member` is folded by c1 and stays exact (`CSeaWaves *ps = &m_water.m_sea`: no change);
  so is a reference. Only parameters of inlined functions and variable indices were seen to be ambiguous.

**Apply to:** `adv:` verdicts without a merged tail (look for a load of a member that is used on both sides of a group of
three or four float stores: the group is a vector helper); store-order ties where a later load or call-pointer load is off by
one or two stores (compute the successor counts with `c2sched.py --nodes`: each ambiguous store adds one successor per later
store). Not solved by it: MapTools CSubTypeList::Fill (reload order = colourer node indices), SubCmd ExecuteCmd / CrewAI
SelectAttackTarget (other scope: candidates, see item 155 for the float stores behind calls).

## 155. The x87 copy node (IL op 269) is an integer-unit instruction that emits nothing: a float local that takes an int conversion, a call as the right operand of a comma and a `double` local each add one, which makes the scheduler's "one cycle off" DIFFs computable; a two-operand test keeps a second test of the same flag alive  -- MATCH x4 (Env CTerrainTypes::GetType 0x50b020, scene CGameSim::Message 0x4d9eb0, gameinfo UpdateRenownInPatrol 0x4e25f0, menumanagers CMenuInput::UpdateMouse 0x4ca120; fableB2 pass)

**What op 269 is.** c2 emits `269 vB <- vA` when an x87 value is copied into another x87 symbol: a float/double local or a
compiler temp that receives the result of an x87 operation (`float ky = m_dimY / 180;` -> `fild; 269`), the value of a comma
expression, a call result assigned to a variable that stays on the stack across other x87 code (Gauss's `c`), a narrowing
`(float)` of a computed value. It produces no bytes, but the scheduler (item 141) issues it on the integer unit: it takes
one integer slot of a cycle, has the priority of its height, and is eligible like any integer node (with the integer backlog
after an `imul`, two cycles before its operand is ready). A plain float load copied into a local is folded and gives no node,
and so does a call result that is stored at once (`float t = f(); *p = t;` is `call; fstp`).

**Reading a DIFF with it (c2sched.py on the real TU; on a textual variant through `c2sched.run(None, fn, nodes=True,
cmdspec=c2trace.tu_cmd(tu, text=variant, scr=..))`).** Write down the cycles of the region and ask which integer slot must be
taken by a node without bytes, or freed:
* **GetType (5 bytes; Env.cpp is 11/11 with it).** Ours issued `push edi` in cycle 23 and `mov edi, [esi+4]` in 24 before the
  `fmul [0.001]` (earliest 25). sh3.exe's order needs one integer node in cycle 23, ready right behind the `fild`: the int
  quotient converted into a float local first. `float fz = 10800000 - z, ky = m_dimY / 180; int row = (int)((float)(ky * 0.001)
  * fz * (-1.0 / 120.0));` (and the same for kx) is MATCH; so is `ky *= 0.001;`. Predicted from the cycle table before compiling.
* **CGameSim::Message case 11 (11 bytes).** sh3.exe stores GetTimeCompr's result after `add esp, 4` / `pop edi`; ours stored in
  the call's cycle. One 269 between the call and the `fstp` (priority 5120, below `add esp` 10240 and `pop edi` 7168) gives
  exactly that order. Among 30 spellings (float / double locals, casts, inline setters and getters, unions, `- 0.0f`, `/ 1.0f`)
  only a comma expression makes the node: `*(float *)&p1 = ((void)0, GetTimeCompr(..));` (also `(0, ..)`, `(p2, ..)`). That is
  what a release-build assert-style macro leaves; marked FITTED (the macro is not known). **The same DIFF class in the other
  scope:** SubCmd ExecuteCmd 0x512570 (the float-bit arguments stored after the next push), MisCmd CheckSpeed.
* **UpdateRenownInPatrol (size 1547 -> 1554, MATCH).** The second of three identical bonus blocks is `fxch / fadd st(1) / fxch`
  and stores `m_41c` through the full address in sh3.exe (the other two: `fld st(0) / faddp st(2)`, store through the lea'd
  register). `double bonus = realism * m_renown..; renown += bonus; m_careers[..].m_41c += (float)bonus;` gives it: the sum
  is narrowed into `renown` in place and the m_41c add is a float op again. `renown = (float)(renown + bonus)` alone moves only
  the store half; a double bonus without the cast only the fxch half.
* **Not solved with it:** Sea Gauss (3 bytes: needs the 269 of `float c = fastcos(..)` *absent*; a call result used directly
  has none, but then c1 evaluates the sqrt operand first; 40 forms), Terrain UpdateNormals' first `fstp` (needs a no-byte
  integer node right behind `fld dx0`; a float load makes none), NavMap AddBitmap (the int stream two cycles ahead of the
  x87 one; casts and commas move it the wrong way).

**UpdateMouse (1 byte).** sh3.exe tests the dragging flag twice (`test bl, bl` at 0x4ca17c and 0x4ca198). cl folds a trailing
`|| dragging` behind any plain first test of the same value (12 spellings: casts, `!= 0`, `!!`, inline predicates, ternaries,
`if`-chains); it keeps it behind a test c2 cannot identify with the value: `dragging > 0` (the old form, `ja`), `dragging & 1`
(`test bl, 1`), and a two-operand test whose operands are the member and its copy: `(m_dragging && dragging) || abs(dx) > 4 ||
abs(dy) > 3 || dragging` -> `test bl, bl / jne` + the kept second test = sh3.exe. FITTED (replaces the `> 0` device).

**Scoring note.** ilpatch.py / ilsearch.py take the original's extent from the report's `size`, which is *our* size: for a
size-diff function set `TP_SIZE=<original size>` (diff_classes.md has it), otherwise a variant that reaches the original size
is scored against a truncated original and looks like a DIFF (UpdateRenownInPatrol was found only after this).

## 156. A list append written in place makes the `&m_head` argument an optimizer temp, through an inline member (`list.Add(e)`) it is a rotation temp; case labels sharing one arm and the same arm written out per case merge to the same code but count a cached constant once or per arm  -- MATCH (CPageUboat::UpdateGun 0x458ec0, 1352 bytes); LoadTorpedo 0x45b2c0 921 -> 8 bytes, PageLoadCareer FillList 2513 -> 1643 (fableA3 pass)

**Symptom 1 (rotation one step off after every append).** A function that appends to a counted sAutoList list in several
arms (`new T(..)`, GetListTail 0x4b7950, sAutoList::Link, `inc [count]`). sh3.exe's arms after the first load their scratch
values one rotation step later than the first (FillGunLists 0x45ccc0: g_pGame / m_d8 / m_83c in eax, ecx, edx in the case-0
arm, ecx, edx, eax in the three others), an arm that is textually equal to the previous one is merged into it only from the
middle (`jmp` to `add eax, 0x4b0`), where ours starts every arm at eax and merges the equal arm from its first test; or
everything behind one append is shifted by one register (LoadTorpedo 0x45b2c0).

**Cause.** Written in place,
```
e->Link(GetListTail((sAutoList**)&m_678[0].m_head));
m_678[0].m_count++;
```
the address `this + 0x67c` is an optimizer temp (`&this->m` base, shared with the count's address): the colourer gives it
eax and RegForTemp's cursor does not move (c2trace shows no pick for the `lea`). Through an inline member of the list,
```
void Add(T* e) { e->Link(GetListTail((sAutoList**)&m_head)); m_count++; }      // TNodeList<T>, PageUboat.h
```
the inline's `this` (`&m_678[0]`) and `e` are parameter symbols and the `&m_head` argument is a tree temp: one rotation
pick per append. The arms of FillGunLists then come out as sh3.exe's, register for register (checked with n forced into
memory: the function is sh3.exe's except for n's accesses), LoadTorpedo goes from 921 raw bytes to 8 at sh3.exe's size, and
PageLoadCareer FillList's five `CReplayList::Add` calls (PageReplay.h; the list is TNodeList in the original) give sh3.exe's
loop registers (2513 -> 1643 raw). Nine other shapes of the helper (a `Tail()` helper inside, `T** pp`, `m_count += 1`, a
returned count or element, `this->`) are the same code; a `tail` local inside it is not (the call result is then a named value).
Functions that already MATCH with the in-place form (FillEquipLists, PageReplay, PageLoadInMission) stay as they are: the
original used both spellings, or their rotation does not show the pick.

**Symptom 2 (a cached constant and a variable swapped in the arms of a switch).** UpdateGun 0x458ec0: in every arm of the
third switch sh3.exe has `a` in ecx and the constant -100 in eax (`mov eax, 0xffffff9c / cmp edi, eax / .. / mov [..], eax`),
ours the reverse (and 8 bytes more: 1360 for 1352); 235 raw bytes, 82 % aligned, nothing else differs.

**Cause.** One colourer order: the constant (`#0 k13`, one node for all arms) had priority 30, the `a` webs of the arms 32
and 33, so `a` took eax first. The source had `case 3: case 5:` and `case 2: case 6:` sharing an arm. Written out per case,
```
case 1: ..  case 2: ..  case 3: ..  case 4: ..  case 5: (the text of 3)  case 6: (the text of 2)
```
as the `gun == -1` switch of the same function is (which needs it: its arms differ), c2 merges the equal arms again (the
jump table has the same four targets), but the colourer has seen six arms: the constant has 16 references instead of 10, is
coloured before `a` and takes eax. MATCH. Splitting only 2 / 6 is enough; only 3 / 5 leaves 5 bytes. This is item 153's
"two arms that each end in the same stores count twice" for a switch: **a jump table with repeated targets does not tell
whether the labels shared an arm or the arm was written per case; the colourer's counts do.** The reverse (written-out arms
in ours, shared labels in the original) lowers the constant.

**What the same reading did not solve (measured).** FillGunLists: cases 2..5 and 6..10 written out per case move `this` from
-80 to -74 / -72, n stays at -44 (sh3.exe needs `this` >= n); 40 spellings of the counter loop give one IL. c2 knows which
pointer parameters of a same-TU callee escape (`GetStartInfo(&campaign, &version, ..)`: the locals stay enregisterable; an
external or storing callee makes them memory, per parameter), so a reused out-parameter is not a way to keep a counter in
memory. LoadTorpedo's last 8 bytes need the four single-use `this->m_torpPage` loads as optimizer temps (oracle: exact with
four `cand:` edits); accessors, locals and helpers all fold.

**Apply to:** DIFFs with `GetListTail` / `Link` appends (grep the STUB functions); switch arms where a constant and a
variable are swapped and the jump table has repeated targets, or where ours has written-out equal arms; read the constant's
POP line against the variable's (c2col.py) before and after.

## 157. Three constructor readings: a destination pointer taken before the float it receives splits the cached zero; the order of `a + b + c` between two locals is their first-use order; an index array whose stride belongs to another counter's induction family moves its increment (and an induction temp's parity is the last tie)  -- MATCH x2 (Terrain CTerrainSector ctor 0x509230, 1082 bytes; WaterObject CWaterObject ctor 0x501870, 1511 bytes; fableB3 pass)

**Terrain ctor (was +10 bytes, 323/361).** Four independent readings, each visible in the listing:
* **`xor ebp, ebp` re-made inside the unrolled vertex loop, `lea ebp, [edi+1]` for the (j + 1) conversion.** sh3.exe loads
  `geometry->vertices` (edx) before it converts j: with eax, ecx and edx busy the int temp takes ebp and the colourer splits
  the zero web around it. Source: `float *p = geometry->vertices[n]; float u = j * 0.04f; SetVector(p, (u - 0.5f) * 500.0f,
  0.0f, z);` (the pointer first). With `u` first c2 converts j through edx and keeps one zero web (ours, 543 raw -> 286).
* **`mov ebp, [i]; add ebx, edi; add ebx, ebp` against ours `add ebx, [i]; add ebx, edi`.** The three operands of
  `g_cellTriangles[t] + i + n` are sorted by item 148's keys; for two user variables the key is `number * 32` and the number
  is the order of first appearance in the function, not the declaration order (five declaration orders identical). sh3.exe
  has the cell counter after `i`, i.e. a variable first used after the vertex loop: the face loop has its own counter
  (`int c = 0;`), the vertex loop keeps `n`. The memory operand folds only into the last add, so the order also decides
  `add r, [mem]` against a separate load (+6 bytes, and the loop's `jl` becomes a near jump: +4).
* **The order of the latch increments (`add edx, 6` before `add eax, 0xc`).** c2 emits the derived induction updates of one
  basic counter in descending temp number, and creates them walking the uses backwards (last reference first; measured: a
  body ending in a faceIndices store flips the two). sh3.exe has `add ecx, 0xc` (the triangle table, t's family), `add edx, 6`
  (the 16-bit indices), `add eax, 0xc` (the faces, f's family): the short indices are indexed through `t`, a flat array at
  `s + t`, `s = f * 3` before the loop (`int f = c * 2; int s = f * 3;`), not `shorts[f][k]`.
* **Parity.** With all of that one sum of three still had its memory operand last: its base is an induction temp whose
  number was 0 mod 4 (key 0x10008, below the locals' keys). One more local (`for (int j ..` in the face loop instead of the
  function's `j`) moves it: FITTED, small, marked in the source. `m_gridY = m_gridX = 10000;` is the store order.

**WaterObject ctor (was -26 bytes, 277/451).** The same family plus:
* **Frame slots = variable identity.** sh3.exe's face loops use the vertex loops' slots ([esp+0x28] row, [esp+0x2c] column):
  the loops reuse `x` and `z` declared at function level (`int i = 0, x, z;`), not fresh `r` / `c`.
* **A store placed behind the loop guard** (`cmp edx, eax / jle / imul edi, 0x41 / add edi, -0x40 / mov [v], eax`): the row
  base is not a variable initialised before the `for` but a strength-reduced product, `v = z * (step * (SEA_N + 1) - SEA_N)`
  in the innermost init; c2 puts the derived counter's zero into the preheader behind the guard.
* **`jl` with an end address** (`cmp edx, offset g_waterQuad+0x18 / jl`): a signed compare is an int index over the table
  (`for (k = 0; k < 6; k += 3)`, `g_waterQuad[k + n]`); a pointer loop compares unsigned (`jb`).
* **A global's load scheduled above stores through pointers** (`mov ebx, [g_waterVSProjected]` before `mov [ecx+0x54], eax`):
  c2sched shows an order edge from every pointer store to the load of an external global; a file `static` whose address is
  never taken has none. `static char *g_waterVSProjected`, `static char *g_waterVS` (used only in this TU) + `char *vs =
  g_waterVSProjected; if (!sTexture::bProjectedBumpEnv) vs = g_waterVS;` (the default first, loaded once).
* **A `__LINE__` value as layout evidence:** `push 0xcc` for the CSeaFoam allocation against our line 203: the two statements
  before it are on separate lines in the original (one blank line less after the function keeps every later line).
* **Parity:** the `m_lodStart[l] + f * 2 + t` sum needs `[m_lodStart]` last (`lea edi, [ebp+eax*2] / add edi, [ecx]`): two
  temps more in front of it. `float *bs = m_bumpScroll; bs[2] = 0.0f; bs[1] = 0.0f; bs[0] = 0.0f;` supplies them and gives
  sh3.exe's store order 0x34c, 0x348, 0x344 (`SetVector(m_bumpScroll, 0, 0, 0)` has the parity but stores ascending; the
  chained assignment has the order but not the parity). FITTED, small.

**Apply to:** "zero / pointer in ebx instead of ebp" notes on constructors and fill loops (look for a re-made `xor` inside a
loop: an operand was evaluated in another order); `add r, [local]` against `mov r2, [local] / add r, r2`; two latch
increments in the other order; a slot permutation between two loop nests of one function; a load of a string / table
pointer that sits earlier than ours (try `static`).

## 158. Measured in the fableB3 pass, not solved: a base-class pointer conversion makes the re-read of item 151; the constant-0 web against an IAT pointer; SeaFFT's operand orders as a system of residues  -- MEASURED (MenuCheckBox::Draw 0x4d04d0, CMapRuler::OnClick 0x4aa800, CMenu::Init 0x4ad510, SeaFFT / SeaFFTInv, ResetPatrolState 0x4e10e0)

* **MenuCheckBox::Draw (the height re-read of `m_mats[bmp]`, the `mov ebx, edi` copy of m_uv).** A free inline taking the
  base class (`float H(MenuMaterials *m, int i)`, called with `this`) is not transparent: c1 converts `this` with a null
  check (`p = this ? this + 0x28 : 0`), c2 folds the check but keeps `p` a variable, and loads through `p` are not CSEd with
  loads through `this`; when the register still holds the value the re-read becomes a copy (item 151's shape), else a full
  reload. Inline *members* of the base class are transparent (same code as written in place). With `float h = H(this, bmp);
  bh = m_uv ? h * U(this, bmp) : h;` the listing has sh3.exe's instructions with `mat` and m_uv in each other's registers
  (949 bytes for 916): the two colourer nodes tie at priority 67 and the later one wins a tie (c2col: equal priorities pop
  in descending first-appearance ordinal, not ascending as c2-internals says); `mat` needs one more reference or m_uv's
  block one register value less (R = 4: m_uv, bmp, zero, this). About 90 forms (helper per value / per pair, by-value m_uv,
  bool parameter, members, locals) and a permuter run from that base: no form. Four x87 scheduling sites remain besides.
* **CMapRuler::OnClick (unrotated loop).** Padding measured on OnMove / OnClick variants of the `goto top` form: gaps of 1, 4
  and 7 bytes are filled with nops, 8 and 15 are left (ResetPatrolState's counted loops fill 9 and 10 with `jmp` + filler, so
  the limit depends on the loop). sh3.exe's head at +0x19 (gap 7) is unpadded and its
  three exits are not threaded, although the `goto top` form (item 6) that matches OnMove pads and threads here: the back
  jump was not a loop when c2 aligned and threaded. `#pragma optimize("s")` gives another shape (`and [m], 0`, bottom test);
  16 further loop spellings and two-variable forms all canonicalise to the rotated loop. Open.
* **CMenu::Init.** With the second `val = 0` store the constant-0 web (13 references) has priority -22 and the sprintf
  pointer -26; both can only take ebx. sh3.exe's listing (zero in eax for exactly the two stores, immediates elsewhere) is
  what the colourer does when the pointer pops first and the zero web finds no register and is split. Zero compares count
  as references of the zero web (no crossing penalty in their block); needed: 5 points. Removing the third `val = 0` does it
  but sh3.exe has that store. Permuter from the two-store base: nothing.
* **SeaFFT / SeaFFTInv.** At the last operand sort every memory operand of the four unrolled copies has its own address temp
  and the key is `0x10008 | (number & 3) << 14`; ties keep the incoming order (copies A, B: d[j] first; C, D: d[i] first).
  sh3.exe's eight adds need, in residues relative to the j-side temps: the i induction temp +2, the i-side temps of the
  second batch +0 or +3, the two late i-side temps +1 (6 solutions of 1024). A zero-trip loop renumbers the batches
  unevenly, but 400 random devices (loops with bodies over d[] / the twiddle table, in front of and behind the loop) stay at
  197 of 206 instructions; spellings (`d[n + i]`, `+=`, references, `i != n`, tail forms) fall into six classes, the current
  one the best; inline complex helpers by reference give 665 bytes with another x87 shape, operators returning structs 886+.
* **ResetPatrolState.** One cause for the three differences: c2sched has `xor eax, eax` (the memset's zero) at priority 31
  units (height 23 + 8 successors: the first store, six later definitions of eax in the store chain, the `xor ecx, ecx` of
  the m_reported fill) against `push ebx` at 28; sh3.exe's order needs it at 28 or less (then `push ebx`, `xor ebx`, the three
  member stores and the g_lastHull store go first, exactly its listing). sh3.exe's m_reported fill uses the same eax, which
  removes one successor; two more are missing. An inline holding the memsets, `do { } while (0)`, a one-trip loop: the same
  region. A real `memset(m_reported, 0, 6)` takes the address (`lea`), float loops store through the zero web (ebx).

## 159. Emission order of an all-MATCH TU read as end-phase sweeps: a `??_G` in the middle heads the end phase; adjustor thunks behind a constructor mean the constructor is an end-phase function; a second sweep is "the deferred list's head waits for a deferred function"  -- SOLVED (MisCmd, SubCmd: fullcheck OK; fableC3 pass)

Both TUs were 19/19 and 45/45 MATCH with the functions in another order than sh3.exe's. Read with docs/cl-emission-order.md
(in-place pass, then end sweeps in deferral = IL order), probes on a scratch copy of the project (`_c3sc`, removed).

**MisCmd (sh3.exe: Class::GetClassID, Class::IsKindOf, Reset, CheckClosestContacts, `??_GMisCmdClass`, MisCmd::IsKindOf,
ReportContact, FindNearestContact, AnnounceWeather, CheckSpeed, SendContactReport, SendPatrolReport, CreateInstance, ExecuteCmd,
CheckWeather, Update, Execute).**
* `??_GMisCmdClass` (implicit dtor) is never compiled in place: it is deferred at its class position and heads the end phase
  (cl-emission-order "??_G and late callees"). An in-class `~MisCmdClass() {}` puts it behind Class::IsKindOf, an out-of-line or
  out-of-class inline dtor behind CheckClosestContacts leaves it at the end. **So a runtime class's `??_G` in the middle of the
  code means that every function behind it is an end-phase function**: here six plain members (ReportContact .. SendPatrolReport)
  that call nothing later in the file. What they share is the TU's inline helpers (CmdInterface, ShowGameMessage, ContactDistance;
  CheckClosestContacts and Reset use none): the helpers' IL comes after their users.
* Applied: the three helpers declared at the top and **defined at the end of the file** (FITTED, emission order; a precompiled
  header holding them would do the same, but a per-TU PCH of MisCmd.h also moves the runtime class's members to the TU end, and
  the shared InOutCmd StdAfx.h only defers the `fabs` users); `MisCmd::Reset` out of line before CheckClosestContacts; **the
  constructor out of line behind CheckClosestContacts** (it is the first user of the implicit `~InOutCmd`, so it is deferred:
  the vftable members, IsKindOf among them, follow it at the head of sweep 1, and CreateInstance, which now calls a constructor
  compiled after its own list position, falls into sweep 2); CheckWeather defined before AnnounceWeather (sweep 2, behind
  ExecuteCmd, which is the file's first function and waits for the Report functions). Sweep 1: `??_G`, ctor (dead COMDAT),
  IsKindOf, the six; sweep 2: CreateInstance, ExecuteCmd, CheckWeather, Update; then Execute.
* Lines: MisCmd.cpp's only `__LINE__` user stays on line 65 (lines 31-49 rewritten at the same count: the helper declarations and
  Reset take the place of the two helper bodies), MisCmd.h keeps DECLARE_INOUTCMD_CLASS on line 40 (CreateInstance's `__LINE__`).
  anncheck: one intended change (0x5139e0 Reset now binds its out-of-line definition).

**SubCmd (sh3.exe: .. GetCrewMask, ctor 0x510e90, IsKindOf, GetObjectType, three `??_E` adjustor thunks, `??_GSubCmd`, `~SubCmd`,
Reset .. CheckCrewChanges, CreateInstance 0x511b10, Update, FireTorpedo, NextGunCamera, ExecuteCmd, Execute).**
* Ours had the constructor block in the end phase (the ctor is the first user of the implicit `~InOutCmd`) behind Update. Probes
  that put the ctor in place: a user-declared `~InOutCmd` (changes `~SubCmd`), an unreferenced **`static`** function with a
  qualified `p->InOutCmd::~InOutCmd()` in front of it (c1 generates the implicit destructor there and the static function leaves
  no COMDAT), plus a second one with `p->SubCmd::~SubCmd()` for `??_GSubCmd` / `~SubCmd` in place. With the ctor in place the
  three adjustor thunks go to the TU-text end (cl-emission-order: thunks follow their vftable's first user only when that user
  is an end-phase function). **sh3.exe has the thunks right behind the constructor's vftable members, so its constructor was an
  end-phase function and Reset .. CheckCrewChanges behind it were too**; the probes are not the original's form.
* The second sweep (CreateInstance before Update, FireTorpedo, NextGunCamera, ExecuteCmd): CreateInstance has the first list
  position (header) and waits for the ctor. FireTorpedo, NextGunCamera and ExecuteCmd call the in-class `UpdateSub()`, whose list
  position is the class (before CreateInstance) and which calls GetCrewMask: **when GetCrewMask is an end-phase function too,
  UpdateSub misses sweep 1 and its three users with it**; Update waits for CheckCrewChanges when it is defined before it.
* Applied: an empty inline `SC_Late()` declared at the top and defined on the last line (the PeriscopeView `PV_Late` device of
  item 104, FITTED, no code) called first in GetCrewMask, Reset, the four ShowMessage functions, SelectGunCompartment and
  GetRouteInfo (the others behind the ctor call one of these); Update moved in front of CheckCrewChanges (no `__LINE__` user in
  the file). Every function byte-identical. Which inline the original's eight functions shared is not known (a /Yu compile of
  the TU with SubCmd_decls.h as PCH does not give it: the PCH inlines are pumped in between by IL volume).
* fullcheck also counts a COMDAT without an external symbol as placed code: the six `static inline` helpers of SubCmd.cpp put the
  object 0xc7 bytes over its range. They are plain `inline` now (same code; /OPT:REF drops them either way).

**Also measured.** cl 13.10 accepts `X::~X() {}` for a class that does not declare a destructor and compiles it as the implicit
one (no vptr stores, byte-identical to the implicit `~SubCmd`); not used.

## 160. An assertion that is `__assume` in the release build keeps a single-use value out of the scratch rotation: `__assume(v)` on a local or on an inline's by-value parameter leaves an IL marker (op 0x2bf) between v's assignment and its use, v is not substituted forward and stays a colourer variable; the same expressions consume temp numbers (the "missing temps" of the pinned devices)  -- MATCH x2 (CPageUboat::LoadTorpedo 0x45b2c0, 1211 bytes; CPageFinal::ResetAlpha 0x455f60, 1674 bytes; fableA4 pass)

**Symptom.** A pointer that is read from a member and used once (`this->m_torpPage` -> `[page + slot*4 + off]`) sits in the
same register at every site (eax in all three arms of a switch) while the temps behind it rotate (ecx, edx, eax); ours
rotates both (edx,eax / ecx,edx / eax,ecx). The IL oracle answers `cand:N` for each of those loads ("exact with the four
single-use loads as optimizer temps") and no accessor, local, reassigned pointer, helper, dead second read or label order
changes our IL (item 143: a value with one use is a tree temp whatever the spelling).

**Cause.** `__assume(v)` where v is a local or an inline function's by-value parameter. c1 emits the pseudo instruction op
0x2bf (kind 0x15, no operands) behind the assignment:
```
#6   op 263  p12 <- [t67]          ; the inline's parameter
#7   k15 op 2bf                    ; __assume(p12)
#8   op 278  t69 <- p12, $708
```
The optimizer does not substitute p12 into its use across the marker, so p12 stays a kind-4 variable, i.e. a colourer
candidate that does not go through RegForTemp (ilpatch `--stop lower --dump`: `p13 / p14 / p15 <- [t614!]` in the arms where
the plain form has the tree temps t1070 / t1072 / t1074). This is the source form of a `cand:` verdict on a single-use load.
```
static inline CTorpPage* CheckedTorp(MenuPage* page) { __assume(page); return (CTorpPage*)page; }   // FITTED (small)
if (CheckedTorp(m_torpPage)->m_group != -1 && sel != -1) { ..
    case 0: old = CheckedTorp(m_torpPage)->m_tubeBmp[slot]->m_current; break;      // and cases 1, 2
```
gives LoadTorpedo byte for byte (8 raw -> MATCH). Equivalent: `{ CTorpPage* p = TORP(); __assume(p); old = p->..; }` per
site, `__assume(page != NULL)`, the assume behind a second local. The device stands for an `ASSERT(p)` that the release
build maps to `__assume` (the documented MSVC idiom); the assertion's text is not recoverable, hence FITTED.

**Second shape: a value read into a local behind an assertion (PageFinal ResetAlpha 0x455f60, 11 raw -> MATCH).** Two
independent facts of that function are one idiom written in both branches:
```
int st = g_pGame->m_sim->m_career->m_1fea58;
if (st == 0x4d) { .. } else {
    int id = titles[st - 0x4e]; __assume(id);                 // ASSERT(id) in the original; FITTED text
    m_subtitle->MenuText::SetText(g_MenuStrings.GetString(id));
```
(1) A branch: with `titles[..]` written inside the call the load is a tree temp and one rotation pick (everything behind
it one register late: the "int local gives the block but one step more for the rest" of fable1); as the variable `id` it
is coloured (eax, where `st` dies) and RegForTemp's cursor stays. (2) B branch (`st > 0x4d`): the 0x98 `strcpy` there has
its byte in dl and the destination copy in ecx where the function's other strcpy loops have cl / edx. The colourer's
priority of a web is the sum over its blocks of savings x R x W (R = distinct register values referenced in the block);
the destination copy is defined in the block in front of the loop (2 x R) and has 4 x 4 x 2 in the loop, the byte 6 x 4 x 2:
with R = 8 both are 48 and the tie goes to the byte (ecx first), with `id` as one more register value in that block R = 9
and the destination copy is coloured first. The oracle's `col:683:edx` was this count. Either branch alone leaves 5 or 61
raw bytes; the same idiom in both is byte-identical, which is the evidence that the original had it.

**What does not do it (measured on LoadTorpedo).** `__assume(m_torpPage != 0)` on the member itself, `__assume(1)`,
`__assume(g_pGame)` (another variable), `__noop(page)`, `(void)page`, `if (!page) __assume(0)`, `do { } while (0)`, `if (1)`,
`switch (0)`, an inner block; member accessors of the page view with an index assertion (`__assume(i >= 0 && i < 12)`: the
assume names i, not `this`).

**Site selection matters.** The helper at the four single-use sites (the `m_group != -1` test and the three `old =` arms)
or at those plus the first `switch (..->m_group)`: MATCH. Also at `int slot = ..->m_sel`: 1195 bytes (the page variable is
then shared across the switch and the arms do not reload it); at the second switch's stores: 1195 / 1214 / 1227; at every
site: 1179. So sh3.exe's function has the assertion on exactly the reads that have one use, which is where an assertion
shows; at a multi-use site the same assertion changes the code and would have been visible.

**Side effects to know before sweeping.**
* `__assume(p)` is a fact: later `if (p)` / `p != NULL` tests of the same variable are deleted (PickBoatName `country`,
  DrawPlayerName `session` / `names` / `font`, SetupSlot `active`: smaller code). Only assertions that are true are usable.
* In PageCareerMenu Action any `__assume` behind the first return block makes c2 cross-jump the first `sprintf` block into the
  tail (624 -> 518 bytes); the DIFF there (g_startMonth as a register operand of the first compare) is not this lever.
* **`__assume` expressions consume temp numbers** (c1 builds the expression, then drops it). UboatAces FillList 0x465130
  without its 64 zero-trip loops: 1..12 copies of a two-compare `__assume` at the opening brace leave the 48 bytes, 16..100
  give 38, **130 and 400 give MATCH**. So release-dropped assertions are a plausible origin of the temp counts that the
  pinned devices (items 92, 94) and item 148's operand-sort sites stand for (PageUboat Message's six sites flip one by one
  when a single `Chk()` is added anywhere above them); the number and text of the assertions are not recoverable, so this
  does not replace a pinned device by natural source.

**Sweeps (scratch tools, fableA4).** `asweep`: `__assume(local);` in front of every statement that uses the local, per
local; `csweep`: every pointer base `X->` of the function wrapped in `template<class T> T* Chk(T* p) { __assume(p); return p; }`,
singles, then greedy over the improving ones. `csweep --args`: every call argument, index and assignment right side wrapped in a by-value `Chk`. Results over the SH3/ DIFFs: diff_classes.md, fableA4 section.

**Apply to:** `cand:` verdicts of the IL oracle; a single-use pointer or value in a fixed register where ours rotates;
read the site list from sh3.exe (which loads keep their register), wrap exactly those, and check the multi-use sites stay
plain.

## 161. "Register allocation differs" in a loop nest read as inline members with by-value parameters, an invariant computed inside the inner loop and a local vector; an aggregate initializer read from its zero stores; the scheduler's 81-node regions  -- MATCH x2 (Terrain CTerrain::Update 0x50a9c0, 983 bytes; SunHalo CSunHalo::Render 0x503940, 918 bytes; fableB4 pass)

Both functions carried "logic complete, register allocation / x87 scheduling differs" notes through many passes. Neither was a
tie: each difference below is a source fact that the listing shows directly.

**CTerrain::Update (41 hunks, 15 bytes short -> MATCH). Five readings, all natural.**
* **A search loop whose exit is not re-tested is an inline that returns from inside the loop.** sh3.exe: `mov ebp, [esi]` /
  `mov edi, ebp` / loop over `[edi]` with `add edi, 4`, the count re-read from `[esi+4]` in the latch, on a hit
  `cmp [ebp+eax*4], 0 / jne continue`, on exhaustion a plain `jmp` to the build code. Ours (`for (k..) if (..) break;
  if (k < n && s[k]) continue;`) kept the count in a register and tested `k < n` again. Source: the class's inline
  `CTerrainSector *GetSector(int x, int y) { for (i..) if (m_sectors[i]->m_gridX == x && ..) return m_sectors[i]; return 0; }`
  and `if (GetSector(x, y)) continue;` (CTerrain already had `GetForest` of this shape). c2 threads the `return 0` path past
  the caller's test, which no hand-written loop + flag does.
* **A member load that sits above the first branch of a computation it belongs to later is an inline's by-value
  parameter.** `mov ebp, [ebx+0xc4]` (sector->m_gridX) is issued in the block of the first `idiv`, before `a`'s sign fix;
  written in place the load is in the second `idiv`'s block. Arguments are evaluated at the call, the body's branches come
  after: `int DistX(int a, int b) { a %= m_gridW; if (a < 0) a += m_gridW; b %= m_gridW; .. }`, `DistX(gx, sector->m_gridX)`.
  This alone moved the sector pointer to ebx and `gz` out of its register for the loop (the "sector register" of the old
  note) and gave the original size.
* **`dx = __min(dx, w - dx); return dx;` against `return __min(dx, w - dx);`** : the last 8 bytes (three registers of the
  following max/min rotated). The returned expression is a new temp whose copies give the result variable preferences for
  two registers (c2col: `pref [ecx x2; eax x2]`), which costs the next value its register; the in-place form has none.
* **An invariant computed inside the inner loop is hoisted behind the inner loop's init.** `xor eax, eax / mov [col], eax /
  lea ebx, [ebx+ecx-3]` (ours: the `lea` first, both counters reloaded at the loop tops, a second zero register): `int y =
  gz - 3 + i;` is a declaration in the column loop's body, not in the row loop. With it the row counter is carried in a
  register over the back edge and one zero serves `used` and the row.
* **Two float values both computed before either is stored (`fild / fmul / fild / fmul / fxch / fstp / fstp`) went through
  a local vector.** c2sched shows ours as one chain: both products use x87 register t31, so the second `fild` has an order
  edge behind the first `fstp`. Float locals, casts, `SetVector(sector->local.t, ..)`, reference parameters: unchanged (a
  single-use value is forwarded into its store). `float pos[3]; SetVector(pos, x * 0.1f, 0.0f, z * 0.1f); VecCopy(sector->
  local.t, pos);` keeps both values live (the array is promoted, its elements are variables with a store and a load each),
  and the stores through VecCopy's pointer parameter are ambiguous (item 154), which also gives `cmp edx, [esi+4]` in the
  latch. Statement order `m_curX = gx; m_curZ = gz;` is the store order.
* Slots: `i` is re-used for the row loop (function-level `int i;`), which is what puts the row counter in `i`'s slot and
  the column counter in a slot of its own. Note that c2 also packs slots by lifetime (px / gz / x and pz / unused / z share
  slots in both builds), so a shared slot alone does not prove one variable; a slot permutation between two loop nests does.

**CSunHalo::Render (99 of 218 instructions, +13 bytes -> MATCH).**
* **Four integer moves per vertex for a colour that was just computed on the x87 stack = a struct member copied as a
  struct.** sh3.exe scales `color` in place (`fstp [color.x]`), reloads the three dwords into eax / ecx / edx (and the 1.0f
  of color.w into edi through its slot) and stores them into the four vertices; ours kept the products on the x87 stack
  and stored them with `fld st(4) / fstp` per vertex. The vertex has a `Quat color` member and the initializer names
  `color`. (Kernel.h's sPoint spells it r, g, b, a; SunHalo.cpp uses a layout-identical `sColorPoint`, marked WORKAROUND.)
* **A factor that stays on the x87 stack over its last product and is popped separately (`fld c / fmul st(1) / fstp c` three
  times, then `fstp st(0)`) is a `double` parameter.** With a float parameter the last product consumes it (`fmul [c.z]`).
  `inline void ScaleColor(Quat &q, double s)`. A local `float k = m_intensity` is copied through the integer registers.
* **`cosf` / `sinf`, not `(float)cos(x)`**: the C++ `float cos(float)` overload is an inline whose result takes one more
  copy; with the C names the corner code has sh3.exe's instructions (179 -> 209 of 218).
* **The initializer list read from the zero stores (c2-internals.md "zero fill of an aggregate initializer").** Members
  without an initializer are filled by a chain of zero stores; explicit zeros are plain stores. sh3.exe fills exactly
  `_unk_0x2c[4]` of the last vertex with its own `xor eax, eax` + 4 stores (ours: 6, so the last vertex names two more
  members), and the order of the colour stores against the fill of vertex 1 needs four implicit stores there as well:
  every vertex is `{ x, y, 0.0f, color, u, v, 0.0f, 0.0f }`.
* **The scheduler cuts a block every 81 nodes (new, c2-internals.md).** The whole quad is one basic block of about 190
  nodes. With everything above in place the only difference was two integer stores (pts[1].z, pts[1].color.x) issued in
  the first region instead of the second: sh3.exe has two more nodes in front of them, and the only nodes without bytes
  are the op-269 copies (item 155). One float local split off the angle (`float t = p[0] / width; t = (t - 0.5f) * k;
  float ang = t - c;`) or off the radius (`half *= 0.466308f;`) adds exactly two; six such spellings give the identical
  function, one adds a single node and flips the operand order of the `sin * aspect * r` products instead (item 148's
  parity). Which statement the original split is not recoverable: FITTED, small, marked in the source.

**CSunHalo::Update (196 -> 244 of 248 instructions, original size).** `int w = __min(sx + 16, cam->viewportRight -
cam->viewportLeft - 1); int x0 = __max(sx - 16, 0); w -= x0;` and the same for h: with the `if (w >= vw) w = vw;` form
the colourer gave `w` the callee-saved register that sh3.exe gives `h` (w and x0 live in memory there, h in ebp, y0 in
ebx). Left: sh3.exe evaluates the material chain behind the unsigned-to-float conversion (IL op 0x26d, one instruction
until it is expanded into `test / fild / jge / fadd`), so its four loads rotate eax / edx; ours evaluates the chain in
front (c2 orders the operands of the product itself) and has only edx. 40 spellings (locals, helpers with by-value
parameters, `Lerp`, operand orders): unchanged.
Item 160's marker does what no spelling did: `float n = (float)pixels; __assume(n);` keeps the conversion in front of
the chain (247 of 248, the loads rotate eax / edx as in sh3.exe). Left: sh3.exe issues the four loads before `fmul
[1/3072]`, ours the `fmul` first, because the marker starts a new scheduling piece; sh3.exe's order is what the
scheduler does when the conversion node (one node until it is expanded) and the product are in one region (the x87
latency holds the product back while the integer unit issues the loads). So the original had no marker there and the
conversion was evaluated first for another reason. Not applied (a FITTED device without a MATCH).

**CWaterObject::ComputeHorizon (applied, still DIFF).** `found = 0;` as the first statement gives the prologue; the tile
offset is kept in `pos[0]` / `pos[2]` (sh3.exe's slots 0x48 / 0x50 of the inner loop are pos's; the frame is then 8 bytes
short, which is exactly the three induction variables below). Open: sh3.exe keeps `j - cz`, `j - cz - 64` and `j - cz + 64`
as three induction variables (start values `-2 - cz`, `-66 - cz`, `62 - cz`), tests the third against 64 and 128 and
shifts by 6 behind the merge; every spelling tried (symmetric `qz += 64`, three expressions, helpers by value / by
reference, the face index inside the inner loops, `<<`, unsigned variants; permuter 8 min) lets c2 strength-reduce
`qz * 64` into one induction variable with `add eax, 0x1000` in the arms. `unsigned z` with `int qz` is the only form
that made three induction variables (of the products).

**CMineFields::AddLine / CNets::Load (not solved, the reading).** sh3.exe re-reads m_gridX from the item and copies
m_gridY from the register that still holds it (`mov eax, [esi+0x20] / mov edx, ecx / shl edx, 16 / or edx, eax`). Both are
reloads (item 154); the second one is the copy a late pass makes of a reload whose value is still in a register (item
151). Ours (both grid stores through references, as in the matching CMineFields::Load) has two loads because the GridX
result is in ecx and the GridY result in eax, i.e. RegForTemp's cursor is one step ahead when GridX's temps are picked.
Plain stores, a by-value `GridKey(x, y)`, free inline setters taking the item: c2 forwards the stored value and keeps
gridX in edi, which sh3.exe gives to `owner`.

**Apply to:** a loop + flag whose exit test is missing in sh3.exe (an inline returning from the loop); a load that is
"too early" (a by-value argument); the same statement in a different block (an invariant written in the inner loop);
`fxch` between two stores (a local vector / struct, then a copy); integer moves of a value that was just computed in
float (a struct copy); `fstp st(0)` behind the last use of a factor (a double); two zero registers in one aggregate
(count the stores of the second one: it is the implicit tail of the last element); integer stores that stop running
ahead of an x87 chain at a fixed point (count nodes up to 81).

## 162. An asserting accessor (`T* p = expr; __assume(p); return p;` in an inline) hides the pointer from value numbering: every use walks the chain again from the one register that holds the pointer, the global is enregistered, and members read through it are loaded again; the early layout pass puts a jump target behind its last jump; four smaller readings  -- MATCH x3 (CPageLayout::FitCrewBar 0x47b1c0, 459 bytes; CPageFore::Message 0x456790, 382 bytes; CMenuAnimScroll::Draw 0x44aba0, 516 bytes; fableA5 pass)

**Symptom (two functions with the same signature).** sh3.exe has *less* cross-block CSE than our compile although no store or
call lies between the two reads:
* FitCrewBar: `g_pGame` sits in ecx over the whole loop (reloaded only behind a store or a call), and every statement walks
  `[ecx+0xd8] -> [+0x7ec]` again (the loop test, `Prev`, the `Get` arguments, `Next`, the statement behind the loop). Ours kept
  the walked pointer (`UnitsCfgL()`) in a register across the loop header and loaded `g_pGame` as a plain temp at each kill.
  The tested `m_27f0` values sit in esi / ebp (callee-saved for a value that dies at once): all three scratch registers are
  taken, by n, the game pointer and the chain temp.
* PageFore Message: the else arm reads `m_title` and `m_scroll` again (`mov edi,[esi+0x108]`, `add ecx,[esi+0x10c]`) although
  ecx and ebp hold exactly these values from the first part.

**What it is not (measured, 60 forms).** c2's value numbering names an expression by a hash, so two computations of one
expression share a temp and are available behind a merge whatever the statement structure: `if (A) while (B) { ..; if (!A)
break; }`, `while (A && B)`, `for (k = ..; ..; k = ..)`, macros against inline accessors, int-typed against pointer-typed
loads, `Prev` through a reference parameter, flags, gotos, inverted arms all give the CSE. Loop rotation is done by the pass
in front of the optimizer (the bottom copy of the test carries the same destination temp as the top copy).

**Cause.** The pointer comes out of an inline accessor that asserts it:
```
inline CGame* GameL() { CGame* g = g_pGame; __assume(g); return g; }        // FITTED: ASSERT(g) in the original, text unknown
#define UnitsCfgChecked() ((CUnitsCfgL*)GameL()->m_sim->m_7ec)
while (UnitsCfgChecked()->m_27f0 > 0 && n < maxCount) { DecAbove0(UnitsCfgChecked()->m_27f0); .. }
```
Item 160's marker (op 0x2bf) keeps the local `g` a variable; the accessor's result is a second variable assigned from it,
one per expansion. The load of `g_pGame` itself is still one value (so the colourer's kind-7 node for the global gets enough
references: benefit 4 instead of 0, and the global is enregistered with a reload behind each kill), but `[g + 0xd8]` is an
expression over a different variable at every site and is never shared. Exactly the listing: one register for the pointer,
a fresh walk per statement. In PageFore the asserted pointer is the page itself:
```
inline CPageFore* CheckedFore(CPageFore* p) { CPageFore* page = p; __assume(page); return page; }      // FITTED
CPageFore* page = CheckedFore(this);  t = page->m_title;  .. t->m_text + page->m_scroll ..
```
**The shape matters.** Only "local inside the inline, asserted, returned" works. `__assume` on the inline's by-value parameter
(item 160's `Chk`), a local `CPageFore* page = this; __assume(page);` in the function, or the accessor's body wrapped in a
second inline function (`UnitsCfgChecked()` as an inline calling `GameL()`: 451 bytes, as a macro / written out: MATCH) do
not give it. fableA4's csweep used the by-value form, which is why it missed both functions.

**How to recognise it.** (1) A global pointer in one register across statements, reloaded only behind stores and calls,
while everything reached through it is walked again per statement; (2) members of `this` (or of one pointer) loaded again in
an arm although the registers still hold them; (3) immediately dying values in callee-saved registers because the scratch
registers are all taken. Then: put the asserted accessor on exactly the statements that walk again; statements whose chains
rotate through eax / ecx / edx as plain temps (FitCrewBar's first statement and its four trailing `Get` calls) use the plain
accessor.

**Sweep (scratch, fableA5).** `template <class T> inline T* ChkA5(T* p) { T* q = p; __assume(q); return q; }` around
`g_pGame` and around the zero-argument accessors (`GIC()`, `CareerI()`, `GIU()`, `UCareer()`, `CareerC()`) of every SH3/
DIFF, all sites and each single site: results in diff_classes.md (fableA5 section).

**The other facts of FitCrewBar (each one byte pattern, natural source).**
* `jg` back to the `n < maxCount` compare with the `m_27f0 > 0` test at the bottom = `while (A && B)`: the rotation copies
  only the first condition to the bottom.
* `mov edx,[eax+0x27f0] / add eax,0x27f0 / .. / mov [eax],edx` (load through the displacement, store through the address)
  = the decrement through a reference parameter of an inline (`DecAbove0(int& v)`), against the in-class `Next()` which
  stores through the displacement.
* `push esi / inc esi, push esi / inc esi, push esi / lea eax,[esi+1], push eax` = `Get(i++)` four times: the third increment
  has one use left and becomes the pushed temp, the fourth is dead. `Get(i); Get(++i); Get(++i); Get(i + 1)` gives
  `inc esi / push esi` at the end (i dies there).
* `and eax,ecx` against our `and ecx,eax` behind the `sets / dec` mask (item 148's operand sort) = the clamp through an
  inline with by-value parameters, `MaxInt(m_104 - first, 0)`; `d < 0 ? 0 : d` on a local sorts the other way.

**CMenuAnimScroll::Draw (item 155 applied).** sh3.exe issues `fstp b` one integer slot early and the first `push 1.0f` behind
the format load. c2sched: the `fstp` is ready in cycle 7 in ours (fadd in cycle 4, latency 3) and must be ready in cycle 6,
i.e. one x87 copy node between the add and the store. `float b = (float)(color & 0xff) * f; b += 8388608.0f;` (the idiom of
the other float-to-int helpers in the tree, `f += 8388608.0f`) is MATCH; so are `float a = ..; float b = a + ..` and a
`(float)` cast of the product. A `double` temp or a comma expression moves it too far (1 / 6 / 21 bytes left).

**The early layout pass (measured on PageAudioSettings Message 0x454050 and probes; open).** c2 orders the blocks before the
optimizer runs (the IL at the `opt` stop is already in the final order, block numbers are source order):
* a block that is the target of an unconditional jump (`goto`, `break`, a loop back edge, the join of an if / else) is placed
  **behind its last jump in IL order**, whatever precedes it: a fall-through predecessor gets a `jmp` instead, a conditional
  `goto` is inverted so that the target follows. Two gotos: behind the later one. A dead later `goto` (`if (msg ==
  BUTTON_RELEASED) goto back;` inside another case) still pulls the block there and leaves it there when the optimizer
  deletes the test (896 bytes, sh3.exe's size, but not its place);
* the bodies of a `switch` keep IL order, except that the body of the last compared case follows the compare chain when
  nothing falls into it; the source order of the two cases does not matter;
* equal statement lists at the end of two arms that join are sunk into the join (one copy behind the later arm, the earlier
  arm becomes a `jmp`); when the function's return was duplicated into the arms first, the tail merge works block by block
  and keeps the copy that is entered by fall-through (crosswise: one call block in each copy, both tests kept).
So a block that is jumped to from a later block and still lies in front of it (sh3.exe: the back case in front of the apply
case, entered by `je` and `jmp` from the end of apply) cannot come from a jump that exists when this pass runs. 45 forms of
the transfer (goto, fall-through in both orders, the code behind the switch, loops with `continue`, flags, duplicated code in
both orders and through an inline, returns in the arms, dead gotos, `__asm jmp`) all put the back code behind apply or keep
a second mode test. Not solved.

**PageCareerMenu Action 0x451a00 read with c2col --splits (open).** `g_startMonth` (2 references) and `g_startYear` (3) are
kind-7 nodes with benefit -2 / -4: skipped, then handled by the region pass: a web is opened at the load pseudo instruction
(op 0x26a) in front of the first compare, the later uses are "last use read from memory". Ours leaves that region web
uncoloured (`cmp ecx,[g_startMonth]`), sh3.exe colours it (`mov edx,[g_startMonth] / cmp ecx,edx`, edx is free there);
the year's web is uncoloured in both (no scratch register free). `g_startDay` has one reference, is no node at all and is
loaded as a tree temp in both. What colours a region web (0x1078b372 / 0x1078b79c) is not mapped; operand order, `a - b != 0`,
negated forms and locals are identical or larger.

**PageFore's emission order (all MATCH after this pass; fullcheck failed at 0x456650).** Plain compile: ctor, `??_G`, SaveScrollOrigin .. Message, Action, Back; sh3.exe: ctor .. Refresh 0x456720, `??_G` 0x456750, Message 0x456790 (Action / Back are ICF-folded to 0x476980 / 0x477500, so they must come last). The PageCaptainLog / PageTDC device with one addition: the TU's own PCH through `PageFore_inl.h` (PagesD_ext.h + PageFore.h + the TU's inlines; build.json tu_options) makes `??_G` (operator delete) and Message (`CheckedFore`) end-phase functions, `??_G` first; Action and Back stay in place in front of them unless they read through PCH inlines too (`IsShownFore`, `BackFore`: same code, FITTED), which sends them behind Message. With the helper in the TU and only the headers in the PCH, Message is compiled in place and `??_G` comes last; an out-of-class destructor adds a `??1` and leaves `??_G` last.

**Apply to:** DIFFs noted as "sh3.exe reloads X", "keeps g_pGame / the page in a register", "no global CSE of the index",
"career read written out": try the asserting accessor in the returned-local shape on the statements that walk again before
reading them as register allocation.

## 163. Four readings that needed no new c2 mechanism: a parenthesized float sum is a narrowing node (count them against the 81-node cut), a double consumed in place is a float local, a frame order that the final code cannot explain is a statement written once per arm, a register that "should be free" is a declaration read before the next one is set  -- MATCH x3 (menucontrols DrawBitmapRotated 0x4cda70, 934 bytes; NavMap CMapView::Center 0x4a9a60, 689 bytes; menucontrols MenuListBox::Draw 0x4d2ae0, 1386 bytes; fableB5 pass)

All three functions had "stack layout / x87 scheduling / frame slots differ" notes and the right instructions at the right size.

**1. Redundant parentheses around a float sum or difference are IL op 269 (item 51's "not free" in scheduler terms).**
DrawBitmapRotated had sh3.exe's 190 instructions in another interleaving (147 of 190 in place). c2sched: ours cut the vertex
block's first 81-node region one node later than sh3.exe (sh3.exe's region 1 ends with the first zero-fill store of p[1],
ours with the `xor`), and region 1 held one op-269 node in `((hh * c) + cy) - (hw * s)`. The parenthesized left operand of
a `+` / `-` is narrowed (269, an integer-unit node without bytes, item 155); a parenthesized product (`(hw * s)`) or a
subexpression c2 turns into a CSE temp is not. Written `hh * c + cy - hw * s`, `wc + cx - hs`, `cy - hh * c - hw * s`,
`cy - hh * c + hw * s` (no parentheses in any of the four vertices) the function is byte-identical. permute.py's
"drop parens" rewrite only fires when the inner precedence is HIGHER than the parent's, so it never tried `(a + b) - c`.
Scratch sweeps over all DIFFs of this scope (AST, copies only): dropping every redundant pair (left operand of equal
precedence included) and adding one pair around each arithmetic subexpression, singly and greedily. No other function
matches from parentheses alone; adding one moves SeaFFT 189 -> 194 of 207, SeaFFTInv 192 -> 195 of 206, CSeaWaves::Update
237 -> 246 of 357, Place 129 -> 132 of 166 (none applied: no MATCH, FITTED devices otherwise).
* NavMap AddBitmap 0x4a5a10 (263 of 265) in these terms: sh3.exe has one more node between crop[0][3]'s `fdiv` and `fadd`
  (`((y - m_scrTop) / (y - b)) + v0` puts the `fadd` where sh3.exe has it) and one node fewer later in the same region
  (the cut then falls one node early and the operand order of the last `fadd` flips, item 148). About 400 combinations of
  the four quotient statements (parenthesized, a float local, operands swapped, the negation as a local / in parentheses):
  none has both. Open.

**2. A `double` member loaded once and consumed in place by its second use is a FLOAT local.** CMapView::Center:
`fld qword [m_58] / fld hw / fsubr st(1) / fstp l / fadd [hw] / fstp r` and the same for m_60 with `fld st(0) / fadd st(2) /
.. / fsub st(1)`. With `double cx = m_58;` c2 reloads hw, adds into the copy and pops cx separately (`fstp st(0)`: item
161's "popped behind its last use = a double"); with `m_58` written at each use it reads memory twice. `float cx =
(float)m_58; float l = cx - hw; float r = cx + hw;` loads the double once, narrows without bytes (269) and lets the last
use overwrite it. Symptom to look for: `fld qword` of a member followed by an in-place `fadd` / `fsub` and no `fstp st(0)`.

**3. Frame slot order that the final instructions cannot explain: the packing weights are counted before equal tails are
merged.** MenuListBox::Draw differed only in six frame offsets (and one register that followed). c2frame.py gives the
weights (memory references per symbol: left 7, a 7, arrowW 7, itemW 6, .., itemH 4) and c2-internals' rule orders equal
sizes by weight, a symbol moving forward only while its weight EXCEEDS its predecessor's, i.e. ties stay in the order in
which the symbols reached that weight. sh3.exe's order (left, itemW, a, arrowW, i, itemH, arrowH, y, x) needs exactly one
more memory reference of itemW and of itemH inside the row loop, and none of `a`: the hit test `left + itemW` /
`rowY - itemH` exists twice when the frame is packed. Source: the text colour is chosen per selection arm, like the row
bitmap three lines above it (`if (m_sel != -1) { if (i == m_sel) .. else { hit test } } else { hit test }`); c2 merges the
two copies afterwards, so the listing shows one. With it 385 -> 429 of 441; the rest was `int rows = m_visible;` (a copy
`mov ecx, ebp / dec ecx` where sh3.exe has `lea edx, [ebp-1]`): m_visible read in place.
* The same reading on gameinfo CheckDamageStatus 0x4f91d0: nIntact / nTubes sit in front of the loop pointer `n` in
  sh3.exe (ours: n first, weights 5 / 4 / 5), which is one more `UpdateGauge2(.., &nIntact, &nDamaged, &nWorse, &nTubes,
  ..)` call: written once per conning-tower arm instead of once behind the if / else, 359 -> 444 of 467 instructions
  (applied, natural). Left there: nDamaged in front of nWorse (equal weights 10, nWorse reaches it first), time / date in
  front of hullIntact (they need a fourth reference), and `&m_1fea90`, which sh3.exe recomputes from `this` behind the
  report where ours keeps it in a slot.
* Recipe: `c2frame.py --tu TU --func F` (weights) + `frame_map.py TU F ADDR --by-orig --loose` (sh3.exe's order). For each
  pair that is out of order, the symbol that is too far back is missing references; look for a statement that uses
  exactly the symbols that are short and write it once per arm. A frame that is 8 bytes larger with a float at an offset
  that is not 4-aligned to its neighbours is an aggregate (CMineItem::Place: sh3.exe's `y` sits behind the 8-byte doubles,
  an 8-byte object; not solved).

**4. Which value keeps a callee-saved register is set by where the next local is first written.** CNetChat::Action: `this`
in ebp and `prev` in ebx, sh3.exe the other way round. c2col: `this` is not coloured in the first round; its region web
interferes with `sep` (bl) because `bool sep = false;` stands in front of the `m_head` read, so only ebp is left. With
`CNetTextLine* l = m_head; bool sep = false; for (; l; ..)` the web ends in front of `sep` and takes ebx (115 -> 129 of
136 at the original size, applied). Left: sh3.exe ends that web one statement earlier still (at the `m_buf[0] = 0` store,
`lea eax, [ebx+0x188]`) and re-reads `this` from its spill into eax for the join loop; strcpy / memset / pointer forms of
the store and a tested pointer do not move it.

**Measured, no form (this pass):** CSunHalo::Update (the material chain behind the unsigned conversion: parenthesized and
re-read forms, 15 more; a temp-count parity is excluded, five zero-trip probes change nothing); CMenuInput::Update
(sh3.exe reads g_MenuInputLocked once per iteration in front of the key test and keeps 0.25f in edi with the key pointer
spilled; ours promotes the global over the loop; a local at the body top is forwarded); DrawScrambledText (sh3.exe gives
`text` ebp and leaves `left` in memory; colourer priorities 27 against 29; single decrement forms are worse); ReadData
(`left - tLeft * 120000` as imul + sub against ours' add of the negated product; `top / 200` computed twice by magic
multiply against ours' one idiv; several independent facts open).

**Apply to:** same instructions in another interleaving with a block of more than 81 nodes (count the 269 nodes: drop or
add parentheses); `fld qword` + in-place second use (float local); frame offsets permuted at an equal frame size
(weights, then a duplicated statement); `this` and another pointer swapped between two callee-saved registers
(declaration order of the locals that follow).

## 164. Out-parameters copied through an inline's own locals are plain locals afterwards: their loads survive calls and take callee-saved registers, where a variable whose address went to a call is reloaded at every use; reading a large size-diff with an aligned diff; one function under two names in two TUs is unified on the type both bodies compile with  -- MEASURED (EvaluateTarget 0x4c07a0: 88 -> 50 aligned hunk lines; 8 cross-TU names; fableC4 pass)

**Tool: re/tools/aligndiff.py** (`sh3match.py TU --show > f; aligndiff.py f ADDR`). `--show` prints the two listings
positionally, so one inserted instruction marks the rest of a 2,000-byte function as different and the report's byte count
grows with every frame slot that moves. aligndiff re-aligns the instruction lists with difflib (esp displacements, relocated
fields and branch targets normalised) and prints the hunks only; its last line (`n diff lines`) is a distance that a frame
shift does not change (`--strict` counts frame offsets too). EvaluateTarget's "808 byte diffs, similarity 61%" was 88 hunk
lines in about ten sites; the changes that brought it to 50 hunk lines read "1080 byte diffs, 48%" in the report. Score with the hunk count (and frame_map) while a function is being restructured, with the report at the end.

**Three smaller structural readings (same function, applied, natural).**
* **A member read stored behind the loop's entry test, reloaded from its slot at the loop top** (`call GetTargets / test eax,
  eax / mov [n], eax / je out / mov ebx, [ebp+0xc] / mov [own], ebx`): the variable is declared inside an `if` on the list
  (`n = GetTargets(); if (n) { own = m_pCtl; for (; n; n = n->m_pNext) .. }`). Declared in front of the `for` (in its init or
  before it) the load is scheduled into the call's block and the web is spilled at the loop end instead of reloaded at the top.
  The for-loop's own guard folds into the `if`.
* **A walked pointer whose start is loaded behind the count test** (`mov eax, [w+count] / xor ebx, ebx / test eax, eax / jle
  / mov edi, [w+ptr]`, count re-read in the latch): `i = 0; if (w->count <= 0) return false; for (p = w->ptr; i < w->count;
  i++, p++)`. With `p = w->ptr` in front of the loop the load is issued before the test; an indexed `ptr[i]` is not
  strength-reduced when the loop has a call; a `do` form puts the pointer increment in front of the counter's.
* **`cmp [mem], reg` against `cmp reg, [mem]`** is the source operand order of the `==` (`tgt == other`).

**The main reading: a value that sh3.exe carries over a call in esi / edi although its variable was written through a
pointer argument.** `w->GetTraverse(&from, &to, &full)` and later `IsAngleBetween(right, from, to); IsAngleBetween(left, from,
to); if (!inL) left = from; if (!inR) right = to;`. sh3.exe: `mov esi, [to] / mov edi, [from]` once, both calls push the
registers, `left = from` is `mov eax, edi`, `right = to` reads the slot. Ours loaded from / to before each use into scratch
registers (c2il: four single-use tree temps; a call kills an address-exposed local, so value numbering has nothing to merge)
and gave edi to `unit` instead. What makes them mergeable is not a cast or a reference at the use but **where the address is
taken**: `inline void GetTraverseLimits(SWeaponMount* w, float& from, float& to) { float a, b; bool full; w->GetTraverse(&a, &b,
&full); from = a; to = b; }`. a / b die with the inline's scope, the caller's from / to are plain locals: c2 gives them a / b's
slots without a copy instruction (the GetTraverse call still writes the same two slots, the listing in front of the site is
unchanged), their loads are one value across calls, and the colourer keeps a two-use value in a callee-saved register. A
block `{ float a, b; ..; from = a; to = b; }` is the same code; the same pair at function scope, or in a block that reaches
the end of the function, materialises both copies (two stores). By-value inline parameters and float locals copied at the
use site are stored into slots of their own; references to the caller's locals fold away.
*Signature to look for:* a float (or any 4-byte) local that a callee fills through a pointer, pushed to two later calls from
one callee-saved register, with our build reloading it per push and a neighbour value sitting in "its" register.

**Still open in the function** (diff_classes.md, fableC4): the frame is 8 bytes short because a / b now join other groups
(sh3.exe keeps them alone: a packing-list order question); `fld spread / fmul st(1) / .. / fstp st(0)` (the factor popped
behind the product: `double span` gives the shape and qword constants); a product whose factor order is the temp-number sort
of item 148; three coordinates computed before the first of three `fstp` (a by-value `Sub(out, x, y, z, b)` inline gives the
shape in another load order).

**One function, two names (link level).** With every fullcheck-OK TU linked as a full member the link stops on 13 unresolved
externals, each an `ALIAS .. (code)` line of progress.py: a full member exports its own TU's name, a caller in another object
asks for its own. Unifying them is a typing question, not a rename: both bodies have to compile to their bytes with the one
signature. What decided the eight done here (alias-decisions.md):
* the definer only stores or forwards the argument (`m_x = v`, `g->Order(v)`): it takes the caller's type (float, bool) and
  the member / the forwarded virtual's parameter change with it; the bytes are the same dword moves;
* the caller's argument is a pointer: a cast at the call (no code);
* the definer returns an int in eax and the caller tests al (`int IsReloaded()` / `if (!x->IsMuted())`): a `bool` definer is
  3 bytes shorter and an `int` caller tests eax, but `!(char)x->IsReloaded()` is `test al, al` on the int result;
* a destructor known to the caller as a plain member (`tdc->Destroy()` = `~CTargetPtr` of the first member): calling the real
  destructor compiles to the same bytes and moves the caller in its TU's emission order (fullcheck); left as it is;
* one class under three names with different virtuals (CLogbook / CMisLog / CNetLogFile) is not a name problem: the full
  members would each emit their own vftable.

**Apply to:** any DIFF above 1 KB whose report says "similarity 20-60%" (run aligndiff first: the sites are usually few);
a loop whose first block holds a load that sh3.exe has behind the entry test; before promoting a TU to a full member, grep
progress.py's ALIAS lines for its addresses.

## 165. An inline accessor against the same pointer chain written out is not code-neutral: the accessor is evaluated where it stands (in front of the call's arguments), the written-out chain behind them; a string through an inline with a by-value id (`MenuStr(expr)`) puts the id in eax as a colourer variable and takes one pick out of the rotation  -- MATCH x3 (CPageLoadCareer::UpdateInfo 0x468c40, 1940 bytes; CPageBarracks::UpdateCrew 0x435b30, 5129 bytes; CPageBarracks::FillSecondOfficer 0x42aea0, 437 bytes; fableA6 pass)

**Symptom 1 (UpdateInfo): every dynamic string id ends in eax, the chain in front of it rotates with four picks.**
sh3.exe: `mov edx,[g_pGame] / mov eax,[edx+0xd8] / mov ecx,[eax+0x83c] / mov edx,[ecx+edi*4+..] / mov eax,[edx+esi+0x44] /
push eax`, at five sites, the first register of each chain continuing the rotation of the site before (edx, eax, ecx, edx,
ecx: four picks per site, one more for `status + 0x6b5` in between). Ours with `g_MenuStrings.GetString(expr)`: five picks
per site, the last load in whatever register the rotation reached. The id is the by-value parameter of an inline:
`inline char* MenuStr(int id) { return g_MenuStrings.GetString(id); }` (menubase/menuruntime.h, already in the tree). The
parameter is a variable for the colourer (eax first), the load into it is no RegForTemp pick. Constant ids compile the same
either way, so "every string of the function through MenuStr" is the natural form. Two more facts of the same function, read
from the listing: `status = m_5c9 ? 6 : 2` (the `lea ecx,[ecx*4+2]` in place; `(m_5c9 != 0) * 4 + 2` takes a new pick, one
phase off for the whole else branch), and the record fields in the sprintf through the written-out career chain
(`g_pGame->m_sim->m_career->m_careers[career][idx].m_renown`, not a `rec[idx]` local: base / index order `[edi+ebx]`, item
148's operand sort). With the rotation right the colourer follows by itself (sRenown in ebx, idx spilled, the zero cached
late): the old "register allocation differs from +0x7e" was the phase only.

**Symptom 2 (UpdateCrew): `mov ecx,eax / push ecx` in front of a `this` chain that starts one register later.**
sh3.exe: `cmp eax,-1 / je / mov edx,[g_pGame] / mov ecx,eax / mov eax,[edx+0xd8] / push ecx / mov ecx,[eax+0x83c] / call
IsCrewSlotFilled`; ours `mov ecx,[g_pGame] / mov edx,[ecx+0xd8] / mov ecx,[edx+0x83c] / push eax`. The copy is the second
read of an address-taken local (`slot`, filled by `GetItemLogInfo(.., &slot, ..)`): the optimizer does not share the two
reads across the `&&`, the reload is a rotation pick (ecx), and a late pass turns `mov ecx,[slot]` into `mov ecx,eax` because
eax still holds it (item 154's deleted reload). That only happens when the argument is evaluated *in front of* the object
chain; with `CareerInfo()->IsCrewSlotFilled(slot)` the inline accessor is expanded first (g_pGame takes ecx, the reload comes
behind the chain and is a real load or shares eax). `g_pGame->m_sim->m_career->IsCrewSlotFilled(slot)` in the by-value
helper BkLog: MATCH. Rule: c1 expands an inline accessor at its position in the expression (object first, then the
arguments right to left); a plain member chain is evaluated behind the arguments.

**Symptom 3 (FillSecondOfficer): `this` and the cached -1 in swapped callee-saved registers, an index kept in eax and copied
to esi late (`mov esi,eax` in front of the call), `k*4 + 0x74` not shared.** The two skill updates went through a FITTED
`__forceinline` helper with a `const int&` index (it is DropCrew's form and stays there). Written out in place with the
career chain spelled `g_pGame->m_sim->m_career` and `slots[i]` named at every use
(`..->m_30[slots[i]] = GetSkill(slots[i], &..->m_74[slots[i]]); m_1300[slots[i]]->m_value = ..->m_74[slots[i]];`): MATCH.
The same statements through `CareerB()` are 18 bytes shorter (the accessor's result is shared across the call), an `int cat =
slots[i]` local loads the slot before AssignOfficer. The colourer's `this` / -1 order follows from the block contents (R of
the blocks that reference `this`), not from a reference count that a dummy use would have to supply.

**How to recognise it.** (1) A value that is pushed at once sits in eax at every site although the rotation should have
moved on; (2) `mov reg,eax / push reg` where a plain `push eax` would do, in front of a `[g_pGame] -> +0xd8 -> +0x83c` chain;
(3) notes of the kind "register allocation differs", "this / constant swapped", "a +1 dummy reference flips them" on a
function that reads the career through an accessor. Then spell the chain both ways per statement (the per-site sweep is
`sweep_acc.py`-like: accessor <-> written-out at each site, all sites, greedy) and put string ids through `MenuStr`.

**Measured with these levers, DIFF kept (fableA6; diff_classes.md):** PageLoadCareer FillList 0x4693e0 (`char section[36]`
as in UpdateInfo is sh3.exe's frame layout with eleven 4-byte slots, ours has twelve; realMonth in ebx needs the FITTED
double arm; the save loop's ebx), TryPromote 0x42ad00 (`mov ecx,this` in front of `push 7` at the second MoveToOfficer only:
a scheduler tie that 40 forms do not move), ShowPoolRange 0x41d4a0 (a's split web is popped behind p: priority 58 against
60), UpdateCareerDate 0x442a80 (item 162's signature in the last loop: g_pGame in ecx, one walk for the two date tests, one
for the base test, one for the body; 16 placements of the asserting accessor do not give that grouping), MoveToCareer,
ShowCrewPage, FillFlotillas, Game.cpp SetupSlot.

**Apply to:** every DIFF that reaches the career (or any global object) through a zero-argument inline accessor or a
`#define` of the chain, and every sprintf / AddItem whose string id is computed.

## 166. A promoted global that sh3.exe reads once per iteration is a store written once per arm; the pop order of the colourer as three inequalities; tails are merged textually after scheduling, so a statement moved inside an arm un-merges it; `%` by a constant is always `idiv`, and a product that feeds an `idiv` is negated  -- MEASURED (menumanagers CMenuInput::Update 0x4cac30 144 -> 155 of 179, font ComputeLines 0x50e280, TerrainMaps ReadData 0x506330; fableB6 pass)

**1. A global bool promoted over a loop (ours) against one load per iteration (sh3.exe).** CMenuInput::Update: ours loaded
`g_MenuInputLocked` into dl in front of the key loop and again behind the `m_prev[k] = ..` store at the latch; sh3.exe has
`mov al, [g_MenuInputLocked]` behind the `fnstsw ax` of the key test, in every iteration, and 0.25f in edi. The global is a
kind-7 colourer candidate; its benefit is the saved loads minus one reload per killing store that it stays live behind
(c2col: benefit 2 -> dl). Written once per arm (`m_prev[k] = keys[g_MenuKeyMap[k].input];` at the end of the pressed arm and at
the end of the released arm; c2 merges the two tails afterwards, the listing still shows one) there are two reloads,
benefit -2, the candidate is skipped, both arms read the byte from memory and the two loads are merged into the block in
front of the branch (al, because ah holds the status word). With dl free the 0.25f constant becomes a candidate (edi).
Applied, natural: 144 -> 155 of 179. `g_MenuInputLocked` needs no `volatile`, accessor or local.

**2. What is left there, as numbers (c2col --blocks; pops are one list in descending priority, region webs of a failed
node enter that list with their own priorities).** sh3.exe: 0.25f edi (loop), i ebp (loop), keys spilled over the loop
(edi in front of it, reloaded into edx per iteration, edi again behind it), 1.0f ebp (behind the loop). That is the pop
order 0.25f, i, keys (no register left: fails), keys' region webs, 1.0f. Ours: 0.25f -36, 1.0f -41, keys -43, i -48, so keys
takes ebp, i falls back to edx (a counter takes a scratch register only when no callee-saved one is left) and 1.0f shares
edi. Needed: prio(keys) <= prio(i) (equal is enough: ties pop the larger ordinal, i) and prio(1.0f) <= prio(keys). Both
are live through the mouse blocks behind the loop, so the missing amount is about 5 (keys) and 7 (1.0f) of `W * R` there.
Measured: the redundant condition terms of item 81 are removed before the colourer (no priority change); with ClearKeys
inlined at the right-click site (one more W=2, R=6 block: -12 / -14) every other instruction of the function is
sh3.exe's (the permuter's 14.0, minimised to that one hunk: not a source form, sh3.exe calls ClearKeys there); a
`do { .. } while (0)` around the mouse section gives the order too (W = 2) but inlines every ClearKeys (818 bytes).
Open: which statement of the mouse section sh3.exe wrote so that those blocks weigh more.

**3. Tail merging is textual and runs after scheduling.** font ComputeLines: sh3.exe's three "advance" arms each end in
their own `.. / call Next / jmp top`, the no-clip arm as `fild m_spacing / lea ecx,[c] / mov [prev],bl / fadd gw / fadd cx /
fstp cx / call`. Ours merged them. `prev = ch;` written in front of `cx += ..` (source order = IL ordinal = the
scheduler's tie break) puts the two integer instructions in front of the x87 chain; the tail that is left in common is then
`fstp cx / call / jmp`, whose `call` reads the `lea` temp of its own arm, and c2 does not merge it. The no-clip arm is
sh3.exe's with that. Two copies whose suffix is identical from the `lea` on are still merged (ours) where sh3.exe keeps
both (`mov ecx,[glyph]` / `mov edx,[glyph]`: two rotation picks, so two source copies); a `continue` in one of the two
copies keeps them apart but then the other merged pair (the two line-break blocks) keeps its tail in the later copy where
sh3.exe keeps it in the earlier one. 32 combinations of `continue` in the five arms: none gives sh3.exe's 675 bytes.
Also read there: the rotation is one step off from the top because ours pops the zero (priority 25) before `text`
(16) and gives it eax; the address `&c.m_str[c.m_pos]` has only ebp available in ours (c2col; which instruction of its range excludes edx was not
isolated), sh3.exe has it in edx and the pushed `sx` bits in ebp, loaded in front of the loop.

**4. `%` and the negated product (probe functions, TerrainMaps.cpp's flags).** `a % 200` is `cdq / idiv` in every form
(alone, with `a / 200` in the same or in another block: one idiv for both), never the magic multiply; a remainder made
with `imul 0x51eb851f / imul 200 / sub` is `a - a / 200 * 200` in the source. `x -= t * 120000` is `imul 0x1d4c0 / sub`
when x only feeds magic divisions and `imul -120000 / add` as soon as x feeds an `idiv`: the "negated product" of
ReadData is the `idiv` of `top % 200` seen from the other end. Not found: why sh3.exe computes `top / 200` a second time
behind the `*outY` store (c2 merges the two quotients across the store, across a block, through an inline with a constant
divisor parameter and through `__assume` on the dividend, the divisor or the quotient: about 15 probe forms).

**Apply to:** a loop where ours reloads a global at the latch and sh3.exe at the top (count the stores that kill it per
arm); a colourer DIFF with a spilled pointer: write the pop order sh3.exe needs as inequalities first, then look at
`c2col.py --blocks` for the blocks that carry the difference; un-merged arm tails (move the statement whose instructions
are scheduled early).

## 167. A callee whose body the TU has seen kills nothing: address-taken locals survive calls to an `inline` function that is not expanded (weight and frame rows of a function-level variable, registers of a plain one); a float's symbol number is its first reference (reused scratch variables, declaration order, an inline helper's pointer parameter), and the operand sort of items 72 / 148 is then the source order; hidden operand swaps under a frame diff  -- MATCH (CrewAI CWeaponStations::EvaluateTarget 0x4c07a0, 2081 bytes; fableC5 pass)

EvaluateTarget had five open sites after item 164 (frame 8 bytes short, three x87 operand orders, one schedule). All of them
were source readings; the frame was the last and the one with a new mechanism.

**1. `inline` + not expanded = "this call writes no memory".** sh3.exe passes `&from, &to, &full` to the virtual GetTraverse,
later loads from / to once into esi / edi, pushes the registers for two `IsAngleBetween(x, from, to)` calls and copies
`left = from` from edi (`mov eax, edi`); the frame keeps from / to in groups of their own (0x30 / 0x38) although nothing after
line 892 reads them. Item 164's inline-with-own-locals form gave the instructions but not the frame: its a / b are dead after
their last use and the packer joins them with later symbols (frame 0x98 for 0xa0). The packer's interference rows (table
`[0x108a7894]`, one sparse bit set of symbol indices per packing symbol, tested by 0x1077b3c9 from 0x10790d6a) show what
sh3.exe needs: a function-level address-taken local has every later symbol in its row (c2 treats it as live to the end of its
scope), a block- or inline-scoped one only what is live in that scope. So from / to are function-level variables written
through GetTraverse's pointers, and c2 must still believe that the calls between do not change them. It does when it has
compiled the callee: **with `IsAngleBetween` defined in the TU (`inline bool IsAngleBetween(float a, float from, float to)
{..}`, a COMDAT that c2 does not expand), calls to it no longer kill address-taken locals**: the loads are one value across
the calls (weight 4 instead of 5), the late copy pass turns `left = from` into `mov eax, edi`, and the rows stay "everything".
A 20-line repro (`void G(float*, float*, bool*); float from, to; bool full; G(&from, &to, &full); .. IAB(x, from, to);
IAB(y, from, to);` with IAB declared `extern`, or defined in front of the caller as `inline` or as a plain function) shows
it in the packer: weight 5 and reloads for the declaration, weight 4 and one load for both definitions. An `extern` declaration reloads after every call. (Item 39's rule, an unexpanded
inline gives its callers no *register*-preservation knowledge, is the register side; this is the memory side.)
*Signature:* an address-taken local (written by a callee through a pointer) that sh3.exe keeps in a callee-saved register
across calls to one small helper while ours reloads it, with the frame slots right or the frame only reachable by an inline
form that makes it too small. Look at what the helper is: a few compares or float operations, declared `extern` in our TU and
defined in another one. Define it `inline` in the TU (a header inline in the original; the linker keeps the first object's
copy, which is why its address lies in another TU's range). Tool: `re/experiments/c2probe/c2rows.py --tu TU --func F [--text VARIANT] [--edge A:B]`
(the packer's candidates with their interference rows by name, and a replay of the first-fit, groups scanned from the
newest back, that reproduces c2frame's groups; `--edge` answers "which extra interference gives sh3.exe's groups").

**2. The symbol number of a scalar is its first reference in the function, and for float locals the commutative sort is
"newest first".** c2keys shows `k2 #n` keys `0x10000 | n * 32` for user variables; n counts first references (declarations
without an initializer do not count, `float k;` moved anywhere changes nothing). Every x87 operand order of the function
that differed was sh3.exe's source order under another numbering:
* `v = deck + bottom` (sh3.exe `fld deck / fadd bottom`): `bottom` is initialised before `deck` (`float bottom = ..; float
  deck = 0.0f;`).
* `halfWidth = spread * span * 0.5f` with `span` left on the stack and popped behind the product (`fld spread / fmul st(1) /
  .. / fstp st(0)`: not a double): `span` is the older symbol, i.e. the scratch variable `v` reused (`v = Clamp(v ..) -
  Clamp(top ..); if (v <= 0.001f) ..; halfWidth = spread * v * 0.5f`).
* `ocover * k * range * inv * 0.5f` (sh3.exe: ocover, k, range, inv; ours k, ocover, inv, range): c2 flattens the chain and
  sorts the four leaves. Two facts: `k` is older than `ocover` although it is computed later, i.e. a variable first used in
  front of the loop (`t`, the range ratio: an x87-only value there, so its frame symbol has only the loop's three
  references, which is what the frame groups need; `along` reused gives the same order and the wrong frame), and the product
  is `inv * (ocover * t * range) * 0.5f`: the parenthesized product is a nested node, placed in front of every leaf, and only
  its own three leaves are sorted. Same formula as the outer `atan(inv * cover * 0.5f)`.
* `d[1] * dir[1] + d[2] * dir[2] + d[0] * dir[0]` (the odd source order was a fit of an earlier pass and did nothing: all six
  orders compile to the same code): the keys of the three products are `32 * n(d[i]) + 64 * n(dir[i])`, the pieces of an
  array get numbers at their first *direct* reference. sh3.exe's order d1, d2, d0 needs dir's pieces numbered 0, 2, 1 while
  its three stores come out 0, 1, 2: the stores are not direct references, they go through the pointer parameter of an
  inline helper (`Vec3Diff(dir, tgt->m_vPos, own->m_vPos)`, which also explains the `&own->m_vPos` formed once that was a
  FITTED pointer local before), and `dir[0]`, `dir[2]` are first named in the cover width, `dir[1]` in the loop. The leaf
  order inside the first product (`fld d[1] / fmul dir[1]`) is then `dir[i] * d[i]` in the source.
  VecSub 0x449be0 itself cannot be that helper: as an `inline` in the TU it is also expanded in ComputeDeckGunAim, where
  sh3.exe calls it.
*Reading:* list the leaf pairs with c2keys (names: `c2frame.symname`), write sh3.exe's order next to them and ask which
first-reference order gives it: a variable that must be older than one defined earlier is a reused variable (or initialised
earlier); two leaves whose order contradicts every numbering are separated by parentheses or a named temporary.

**3. Three values loaded before the first of three stores, and "x, z, y".** `fld x / fld z / fld .. y / fxch st(2) / fsub ..`
is a local array filled in the order x, z, y and subtracted afterwards (`aimPt[0] = ..; aimPt[2] = ..; aimPt[1] = ..; to3[i] =
aimPt[i] - from3[i]`): single-use scalar locals are forwarded into the subtraction (the first one is loaded last), array
elements are not. The same order x, z, y in `from3` and the ray's `m_tmin` store in front of the two copies, `far3` behind
them, give the scheduler's order of the last block (statement moves found with a one-statement-move sweep, 72 forms a round).

**4. An aligned diff with normalised frame offsets hides operand swaps.** `fmul [range] / fmul [inv]` against `fmul [inv] /
fmul [range]` and the dot product's first two terms were invisible in aligndiff's default mode while the frame was wrong
(every displacement differs anyway). Once the instruction count is right, compare with `--strict` on a variant that has
sh3.exe's frame, or use frame_map's crosswise lines (`range -> 0x18 x8; 0xc x1 [918]`): a variable that maps to a neighbour's
slot on one line is a swapped operand.

**Measured with the same lever, no change:** FindContactInSector 0x4c9c60 and UpdateAirStrikes 0x4bf4d0 with the inline
IsAngleBetween (no address-taken local crosses those calls); SelectAttackTarget 0x4c4490 (GetUnitHeading is two loads: as an
inline it would be expanded).

**Apply to:** every DIFF note of the form "reloads x after the call" / "sh3.exe keeps x in esi over the calls" where x was
written through a pointer argument; helpers declared `extern` in several TUs (IsAngleBetween, IsAngleOutside, AddAngles,
AngleDifference, the Vec* helpers, Rand01-style wrappers): try the definition as `inline` in the TU before any inline-scope
device; x87 operand orders (reuse of scratch variables, first-reference order) before a pin sweep.

## 168. Conditional values written in the call (not through locals) change the colourer's webs; a `case K:` body that indexes with the switch variable is folded late and keeps its load in a register; a small counted loop over a constant index leaves `(i * 10 + k) * 8`; float vector helpers, `c ? 1 : -1`, `th + (..)` and an int local in front of x87 sums  -- MATCH x2 (CGame::AttachSlotModel 0x406530, 1162 bytes; CPageBarracks::PoolPageUp 0x426e20, 1543 bytes), CMenuProgressBar::Draw 0x44a2b0 938 -> 129 raw bytes at sh3.exe's size (fableA7 pass)

**1. `hands` / `body` / `extra` as arguments (AttachSlotModel).** sh3.exe's model-0 arm tests `dressed` twice (`test cl,cl / je` .. `test cl,cl / je`), lays both NULL arms out of line behind the arm (`xor edi,edi / jmp back`), reads `extra` behind the join of the body arm and keeps hands in edi, body in ebp, extra in the dead `officer` slot. Read in three steps: (a) two tests that c2 does not merge and out-of-line NULL arms are the nested `special == 1 ? A : dressed ? B : NULL` of the model-1 arm (an `if (special == 1) {..} else {..}` with `dressed ? B : NULL` inside merges the two tests and keeps the NULL arms in line); c2 threads the repeated `special == 1` tests, so the listing still shows one special block. (b) With the three values in the locals `hands`, `body`, `extra` the layout is sh3.exe's but the colourer pops body (30), extra (28), hands (23) (c2col --blocks: a web gains 2 x R per reference and loses R per block it is live in without one; hands is live through the five body blocks): extra takes edi and hands is spilled. (c) The same three expressions written in the call (`CreateCrewModel(.., extras[special][special == 1 ? 0 : ..extra], special == 1 ? .. : dressed ? .. : NULL, special == 1 ? .. : ..)`, evaluated right to left: hands, body, extra) are compiler temps, not variables: MATCH. All three must be in the call (one or two of them through a local: 64..73 aligned lines). A local that holds a conditional value for one call is therefore not code-neutral against the expression in the argument list.

**2. `m_1330[list]` inside `case 1:` (PoolPageUp).** Cases 1 and 2 of `switch (list)` are the same four statements; ours matched in case 0 and case 2 and differed in case 1 only: sh3.exe loads the scroll origin into a register for the sprintf line (`mov eax,[base] / mov edx,[esi+0x1334] / lea ecx,[edi+eax] / add ecx,edx`) where case 2 has `add eax,[esi+0x1338]`, and ours had the three-term index in another association (item 148: the memory operand's key `(temp & 3) << 14`). Thirty spellings of `base + i + m_1330[1]` (all orders, mixed between the two sprintf arguments, locals) are one IL. With `m_1330[list]` in case 1 c1 emits `this + list * 4 + 0x1330`; c2 propagates the case constant after CSE has made the element a two-use value, the load stays a register load and the sum sorts as in sh3.exe: MATCH (no frame slot, 1543 bytes). c2 does propagate a case constant into its arm (`return MenuGroup::Message(msg, ..)` written inside `case 0xaaaa0004:` pushes the constant), so "the constant of the case written as the switch variable" is a lever wherever one arm of otherwise equal arms differs in a load form or an operand order.

**3. A two-trip loop (PageTransfer Message).** `fld qword [ecx+eax*8+0x237948]` twice with `eax = (f * 0x180 + j) * 10` against ours' index times 80 and scale 1: c1 folds `m_pos[j].x` to `j * 80`, but inside `for (k = 0; k < 2; k++) .. m_departurePoint[j][k]` the index is `(j * 10 + k) * 8` when c2 unrolls the loop (item 150), and the common part `j * 10` survives. Both stores of sh3.exe go to the same field, so the loop body does not index its destination. (GameShared.h: `double m_departurePoint[2][10]` in the flotilla union.) The function stays DIFF: the flotilla loop walks the career a second time from the g_pGame register (an asserting accessor for the loop's career pointer, item 162, gives exactly that walk: 106 -> 89 aligned lines, not applied), msg / id sit in esi / ebp against ebx / esi, and the common return lies behind the first arm of case 0xaaaa0005 where ours has it behind the loop of case 0xaaaa0004 (breaks, returns, gotos and the case order in the source do not move it).

**4. CMenuProgressBar::Draw (177 -> 19 aligned lines, sh3.exe's 1675 bytes).** Four readings, each visible in the listing:
* the gradient colour: `fld [esi+0xd4] / fsub [esi+0xe0]`, the second component the same, the third through a pointer (`lea eax,[esi+0xd4] / fld [eax+8]`), the factor stored as a float and multiplied from memory three times, the base colour through a pointer (`fadd [edx] / [edx+4] / [edx+8]`): three inline helpers with pointer and float parameters, `SubVec3(cur, m_rgb[0], m_rgb[1]); ScaleVec3(cur, f); AddVec3(cur, m_rgb[m_dir != 0]);` (the x87 allocator keeps elements of `cur` on the stack between the helpers; the earlier `double d0, d1` fit is gone);
* `(m_dir != 0)` computed twice (`setne dl` for the sign and again for the index): the sign is `m_dir ? 1 : -1` (lowered to `setne / lea [edx+edx-1]` after CSE), the index `m_dir != 0`;
* c2 reorders a float sum chain by its operand keys (text order of `+ B + th` is irrelevant, as is `(float)` on an int operand), but not across parentheses (item 163): sh3.exe adds the text height last in every chain, which is `th + (y - m_h + border ..)`;
* (float)m_border was hoisted in front of the `m_horizontal` branch in ours (both arms start with the same conversion: c2 merges equal heads, as it does for `push a`); sh3.exe converts in each arm. An int local for the border in one of the two arms (and in the first grey quad) makes the two conversions different expressions.
Left: in the two horizontal calls and the vertical main quad the int store of the (float)m_border conversion is scheduled one instruction late and (float)(m_border * 2) takes a second int slot (in sh3.exe both conversions share one). 49 combinations of {member, int local, float local, casts} per arm give no further change; pins 1..71: none.

**Measured with these levers, DIFF kept (diff_classes.md fableA7):** Game SetupSlot 0x403580 (sh3.exe pops ctl and index before the cached 1 / 2; ours 1 / 0 against 10; `__assume(ctl)` at 12 positions, table types, loop forms, a permuter run: one IL), PageUboat Message 0x4602e0 (the inlined SetCampaign copy: sh3.exe loads the vtable from m_c04 in front of GetString and reloads m_c04 behind it, ours spills the adjusted pointer; macro, local, asserted local, by-value inline: no change), MoveToCareer, FillFlotillas, FillGunLists (`version` reused as the counter stays enregisterable: GetStartInfo is a same-TU callee, item 156).

**Apply to:** a DIFF whose locals carry `?:` values into one call (write them in the argument list, all of them); equal `case` arms of which one differs (index with the switch variable in that arm); a member array of structs read field by field at an index that sh3.exe scales in the address mode (a counted loop over the field index); float code with a pointer-based third component or a factor multiplied from memory (inline helpers with pointer / float parameters); an int member converted in both arms of an if (an int local in one arm).

## 169. Reading a frame diff with a first-fit what-if search: one symbol moved to the weight-8 class is two locals that were one variable; a memory operand compared at each use is an inline's by-value parameter; a float initialised with a constant is live around its loops; x87 orders through a reused scratch float  -- MEASURED (MisFight CMisUnitsConfig::UpdateAirStrikes 0x4bf4d0: identical instructions 612 -> 719 of 828, aligned hunk lines 113 -> 40, still DIFF; fableC6 pass)

UpdateAirStrikes was recorded as "3004 of 3005 bytes, frame packing left". The byte count hid 113 aligned hunk lines; nine of
the eleven sites were source readings. Natural forms only, no device added.

**1. The what-if search on the packer's rows (c2rows.py's data, a 60-line script).** Take the candidate list with rows of
our build, write sh3.exe's groups from frame_map's `--by-orig` table, and search (a) single moves of one symbol to another
list position and (b) one or two added interference edges for the first-fit result that equals sh3.exe's grouping. Here no
set of one or two edges worked and exactly one move did: `sq` (or any member of sh3.exe's group {i, sq, half, n}) at position 2 or 3, i.e. in
the weight-8 class. Reading: the list is ordered by size, then weight, and inside one weight (as far as this function shows)
by the reference that brought the symbol to that weight, not by the first one (`j` stands in front of `i` although `i` is
referenced first: i's fourth reference is loop 2's latch, behind j's; reach / power, half, n, pick, t, b follow in the order
of their last references); a symbol that has to stand in the weight-8 class while its visible references count 4 is **two of our locals that
are one variable in sh3.exe**: `half` (the clamped group size) and `n` (the plane count computed from it), 4 + 4. With
`half = (int)((float)half * f * crew)` the list reads dark, odds, half, this, ag, j, i: `i` no longer joins odds (newest
group first: half's) and reach / power cannot join. Check the candidate against the frame sort before believing it: the
group's key must still fit sh3.exe's offset order (here 14 * 1000 / 4 = 3500 between dark's 4000 and (ag j)'s 3000; a real
weight-8 `sq` would have made 5000 and moved the group below `dark`).
*Signature:* a 4-byte group of sh3.exe that holds one more member than ours and stands earlier in the list than any of its
members' weights allow.

**2. `cmp [mem], imm` at each use + a condition's second half out of line = an inline predicate with by-value parameters.**
sh3.exe compares playerSide in memory three times (`cmp [esp+0x48], 1` .. `cmp eax, [esp+0x48]` .. `cmp [esp+0x48], 2`, frame
weight 4) where ours loaded it once (`mov ecx, [playerSide]`, weight 3), and it lays the `ts == 1 && ps == 2` half of the
odds test behind the squadron loop. Both come with `inline bool IsEnemySide(int a, int b) { return a == 2 && b == 1 || a == 1
&& b == 2; }` called as `IsEnemySide(target->m_nSide, playerSide)`: the argument of a by-value parameter is a copy that c2
forwards to each use as the memory operand (no common subexpression across the parameter's uses), and the inlined `||` keeps
its second arm as a separate tail that the layout places behind the next loop. The first test of the function (`cmp eax, 1 /
jmp` into a shared `jne`: two arms whose failing jumps were merged) is the same inline as `if (!IsEnemySide(base->m_nSide,
target->m_nSide)) continue;`, not `if (IsEnemySide(..)) {`. Body forms measured (11): `return .. || ..`, `if (..) return true;
return false`, nested ifs and `?:` fall in two classes; BOOL / int return types change nothing.
*Signature:* a local that sh3.exe never loads into a register although it is compared two or three times in a row; an `||`
whose halves are laid out apart.

**3. A float local initialised with a constant is not killed by that store.** `float power = 0.0f` is `mov [power], 0`, an
integer store on the float symbol; c2's liveness does not take it for a definition, so the symbol is live around the back
edges of every enclosing loop and stands in the row of every symbol defined there (rows of t, b, half, pick, seed all hold
odds, reach, power). Initialised through the x87 unit (`float power = crew * 0.5f`, an `fstp`), the same variable has exact
rows. Consequence for reading frames: constant-initialised float accumulators always get groups of their own inside their
loop nest, a `double` or an `fstp`-defined float does not.

**4. x87 operand orders (item 167 applied).** (a) `odds = (power * odds * v) * sideShare[side]`: the indexed operand's hash
key puts it second in every unparenthesized order (six orders, pointer, local index and split statements measured), the
parenthesized product is a nested node in front of it. (b) The three scalars come out power, odds, reach when reach is the
oldest symbol: the sum is the function's scratch float `v` reused (first referenced at the top), `odds` declared next, `power`
last; with `reach` declared in front of odds its zero store moved in front of the side test (sh3.exe has the three zero
stores together in the preheader). (c) `v = v + ((float)(r - dist) / r + 1.0f)` gives `fadd 1.0f / fadd [v]`; `v += ..` and
every unparenthesized order give `fadd [v] / fadd 1.0f` (16 spellings; with the younger `reach` in place of `v` the
parenthesized spelling changed nothing either: it needs the old symbol and the written-out sum). (d) `(float)(r - dist) / r` keeps r on the stack (`fdiv st(1)` .. `fstp st(0)`), `(float)((r - dist) / r)`
consumes it (`fdivrp`): the cast in front of the division is sh3.exe's form at both sites of the function. (e) `call ceil /
fild [half] / fmul st(1) / .. / fstp st(0)` is a named float (`float f = (float)ceil(..)`), `fimul [half]` the call result
used in place. (f) `fcomp dword [odds]` behind an inline that returns double is `(float)RandomDouble() < odds`; the double
compare loads odds and uses `fcompp`. (g) `mov [h], 4 / .. / mov [h], eax / jl / mov [h], 12`: `int half = size < 4 ? 4 : size
< 12 ? size : 12` on a second variable (the `>= 12 ? 12 : size` spelling stores 12 first).

**5. A named local for a loaded element takes a pick out of the rotation.** sh3.exe's base loop starts its loads at eax
(`mov eax, [bases.data] / mov ecx, [b]`), ours started at edx: RegForTemp's cursor stood one step back. The pick too many
was in the loop in front of it: `sideCount[bases[i]->m_nSide] += 1.0f` loads the element into a rotation temp (cursor
moves) and the side through a base-register preference (no move); with `CUnit* u = bases[i]; sideCount[u->m_nSide] += 1.0f;`
the element is an IL variable of the global colourer and only the preference pick is left. The same edit put the g_pSim load
in front of the crew index in the base loop's head (the scheduler's ties follow the registers). c2trace.py shows it as one
`rot` line less; the code of the edited loop itself is unchanged (ecx both ways). *Signature:* a loop whose first rotation
temps are one register off while everything in front of it is identical: look for an unnamed loaded value in the code just
before (not in the loop itself).

**Left open (measured, no form): one colourer decision.** `sq` is in ecx and `def` in esi in sh3.exe, ours crosswise (the
colourer pops def first, priority 152 against 136, and def takes ecx; eight spellings of the two locals, a derived-class
`sq` and other element types of the vector are identical). The rest follows from it: the inlined push_back's `cmp [size],
eax`, one rotation step in the latch and at the product's index, and the frame: on the final source the what-if search has
one solution class again, `sq` moved in front of `k`, i.e. sq with weight 3 for our 2 (a scratch-register sq is reloaded
behind the calls of the grow path, the store at the join uses the register on the other path); sq then joins half / i
before k is packed, k opens its own group and the conversion temps join the capacity temp, which is sh3.exe's layout. Not
explained: sh3.exe has a sixteenth 4-byte group without a surviving access beside k (esp+0x78). Tried for k alone before
this was seen: function-level `int k`, one k for both loops, `unsigned`, the loop on `i` / `j`, an `int&` through an expanded
inline, an iterator struct (other code).

**Tool:** `re/experiments/c2probe/c2whatif.py --tu TU --func F --target "a b|c|.." [--text VARIANT] [--edges N]` (the search
of reading 1 on c2rows.py's data).

**Apply to:** every DIFF recorded as "frame packing": run the what-if search before trying declaration orders; a "(n bytes
of N)" note is not a distance (use aligndiff's line count); floats initialised with constants when a frame group refuses to
share.

## 170. A "store scheduled one instruction late" next to a second int slot is a frame-packing fact, not a scheduler one: the packer scans the groups newest first, a conversion temp shared by several calls is one heavy symbol that opens its group early, and the scheduler takes order edges between stores to symbols packed into one slot; an edge reload is appended to its predecessor only when one edge needs it  -- MATCH (CMenuProgressBar::Draw 0x44a2b0, 1675 bytes; MenuMovie.cpp 53/53) / MEASURED (PickBoatName 0x45c7f0, LoadMenus 0x4047b0; fableA8 pass)

**The DIFF (CMenuProgressBar::Draw, 129 raw bytes at sh3.exe's size).** In three of six `MakeQuad` calls the int store of the `(float)m_border` conversion came one instruction late against the first push, and `(float)(m_border * 2)` used a second int slot where sh3.exe has one slot for every int conversion of the function. fableA7 read it as a scheduling fact (an op-269 node, item 155) and stopped on novelty saturation. It is one fact, and it is in the frame:

* **c2sched with the stack symbols printed** (operand kind 2: the symbol pointer at +0x18; a scratch wrapper around c2sched.py that patches `c2il.opstr`): the store node of the conversion (`001 k2 <- eax`) needs exactly +1024 priority in all three calls (one more successor: 71680 = 71680 against `push ebp` and then the smaller ordinal; 64512 = 64512 against the `lea edx,[eax+eax]`). In the calls that already matched, the store has an extra successor edge to the *later store of the other conversion temp* although the two are different symbols: both symbols sit in one frame slot. In the differing calls the two temps are in different slots and there is no edge. So the scheduler runs after the frame packer and adds order edges between stores (and the loads between them) of symbols that share a slot; "one cycle late" and "second slot" are the same fact, and the cause is the packing.
* **frame_map.py --by-orig**: sh3.exe has every int conversion temp, the sign temp and `f` in the slot at esp+0x10, then x, y, th, tw, a. Ours had `a` at 0x14 with five conversion temps and one more with `tw`.
* **c2frame.py / c2rows.py**: the packer's first-fit scan goes over the existing groups *from the newest back* (c2rows.py's header says so; c2frame.py's "first group" wording is the creation order). The candidates are sorted by size, then weight; equal weights keep first-reference order. With `(float)m_border` written in four calls the conversion is one global CSE symbol (the same expression in four blocks: one temp, weight 8) and opens its group third, before th / a / tw (weight 5). Every later weight-2 temp then tries tw's group, then a's, and joins a's as soon as `a` is dead (it is pushed early): the second slot. In sh3.exe no conversion symbol is heavier than `f` (weight 4): `f` is the first small symbol that fits no group, opens the newest group, and every conversion temp (weight 2 each) joins it.
* **Source.** A conversion symbol of weight 2 per call is an `int b = m_border;` local per call (four calls), or the member read in place in at most two calls (the CSE temp then has weight 4 and is referenced after `f`). The two quads that only a horizontal bar draws read `(float)m_border` in place, the four others take `int b`: MATCH. (All six through `int b` puts the head of both arms of `if (m_horizontal)` in one value and c2 hoists the conversion; one arm must read the member. Three equivalent assignments match; the horizontal / vertical split is the one that reads as a source habit.)

**Reading rule.** When a function with a frame above 0x80 bytes shows an integer store "one instruction early / late" around x87 code, or two temps in two slots where sh3.exe has one: run frame_map.py --by-orig first. If sh3.exe packs more symbols into one slot, the scheduling follows from the slot (edges between same-slot stores), and the lever is the *weight and first-reference order of the symbols that open groups*: a CSE'd expression repeated in n blocks is one symbol of weight 2n; a local per block is n symbols of weight 2. Do not look for 269 nodes before the frame agrees.

**PickBoatName 0x45c7f0 (12 bytes, was filed as EQUIV-TIE "scheduler ordinal tie"): not a tie.** sh3.exe's `mov [n],eax / mov eax,[i] / mov [list],ecx` has the reload of `i` *between* the two stores, in the block of the `if` body; ours reloads `i` at the head of the latch block, behind a region boundary (op 0x2c3), so the two stores are alone in their region and keep IL order. The reload is the region pass's edge reload (c2-internals "Split reloads at an edge"): `i` lives in eax from the latch around the back edge to the loop top and on into the latch over the two not-taken branches; only the edge from the `if` body needs a reload. With one such edge c2 appends the reload to the predecessor block (sh3.exe); the FITTED device of the current source (`if (list) { .. } else { .. }` with identical arms, item 63) makes two predecessor edges, and c2 then puts the reload at the head of the join block. The device exists to give `list` one more reference (list 26 against i: list takes ebp, i stays in memory); without it list ends at priority 6 against i's 10 and i takes ebp (296 raw bytes). Needed: a single-arm form in which list's priority exceeds i's (list +5: one more reference of list in a loop block, or the append block with R = 4 instead of 3). `list->Add(e)` (three forms), `n++` first, the count through the member: the same priorities. A permuter run from the single-arm form (1258 candidates) found none; an `if (list)` without else keeps its test, and with only the count in two arms the increments fold to `inc [mem]` (the read-modify-write fold works on adjacent triples after scheduling).

**LoadMenus 0x4047b0 re-read (5044 bytes; body identical apart from ten hunks).** The aligned diff shows the whole `do` body matching sh3.exe including its ebx / edi / ebp uses; the differences are confined to the function entry (this in ebx, `&m_menuIni` in edi against edi / esi), the group-loop head (sh3.exe: this ebx, the `this + 0x670` temp edi, sprintf ebp, `ini` copied `mov esi,edi`; ours rematerialises the temp from the spilled this and gives sprintf edi), the reload of this in front of FindByID (sh3.exe reloads it once at the `do` latch, before the branch: an edge reload merged into the predecessor because both successors want it), the exit compare (`lea edi,[ebx+0x670]`) and one progress-bar colour store. c2col: `this` (n7) and the temp (#1574) are not coloured in the main round in ours either; the region pass then kills them in nearly every block (kill = all bits but one), where sh3.exe carries both across the loop head. `__assume` on the pointer (item 162's device) is folded for an address expression (identical object code); `while` / `for` / `do` forms of the item loop and the place of the `delete` compare are one IL. Open, with the question now precise: which region-pass round / kill set lets two symbols survive the head block.

**Apply to:** DIFFs noted as "store scheduled one step late", "a second int slot", "frame 4 bytes larger with one more temp" in functions whose frame is above 0x80 bytes and that convert the same int member in several blocks; EQUIV-TIE records of the "scheduler ordinal" kind whose store pair sits next to a reload (check where sh3.exe places the reload and how many predecessor edges need it before accepting the tie).

## 171. What the x87 allocator, the frame and the store order say about the SOURCE TYPES: a clamp written in the product keeps a float on the x87 stack, fast-math helpers that read their parameter's bits through a cast, a vector set through `SetVector(float *)`, a local `CEarthCoords`  -- MATCH x2 (WaterObject CWaterObject::Render 0x503400, 966 bytes; Locations CMineItem::Place 0x50b740, 612 bytes; fableB7 pass)

Both functions had sh3.exe's size (or 8 bytes of frame less) and notes of the "x87 stack use / frame slots differ" kind. All four readings are natural source; no device.

**1. `dist2` on the x87 stack over a clamp: the clamp is not a local (Render).** sh3.exe keeps `dist2` in st(1) while `h = max(1, |d[1]|)` is built in st(0) and stores it twice (`fld st(1) / fstp [x] / .. / fxch / fstp [x]`), ours gave dist2 a memory home (`fst` in front of the compare) and copied it with integer moves. `c2col.py --x87` names the cause: the candidates are tested in priority order (definitions x 2W, ties to the later last reference); `h` with two definitions (the `fabs` and the `h = 1.0f` arm) has priority 12 against dist2's 8, is accepted first, and dist2 then fails at h's kill point (`fail at IL op 063`: the `fstp st(0)` of the arm that replaces h cannot be moved below dist2's range). With `double dist2` the order flips and h is the one that fails. Both are stack values only when the clamp is **no variable at all**: `lod = __max(1.0f, fabs(d[1])) * CAMF(cam, 0xf0) * FastInvSqrt(dist2) * FastRcp(dist2) * lodScale` (the macro's conditional is a tree temp; an inline `FMax` gives the same code). The product order (h * camera factor first, then the two helpers) follows from it as well.
*Signature:* a float that sh3.exe keeps on the stack across a two-armed clamp / select of ANOTHER value while ours spills it, or the other way round. Run `c2col.py --x87` and read which accepted node the `fail at` line belongs to; the lever is to take that node out of the candidate set (write the select in the expression).

**2. A bit-trick helper reads its parameter through a cast, not through a union (Render).** With `union { float f; int i; } u; u.f = x; u.i = K - (u.i >> 1); return u.f;` the two unions are one frame symbol each that lives from the argument store to the final `fmul` (they interfere with each other and with `lod`: c2rows.py), the frame is 8 bytes larger and the argument is forwarded into the union as an integer copy. sh3.exe's frame has the argument copies and the results as four short-lived symbols packed into the dead `cam` parameter slot (x of FastInvSqrt, x of FastRcp, FastRcp's result, lod) and one in the loop counter's slot (FastInvSqrt's result): `int i = 0x5f3485bd - (*(int *)&x >> 1); return *(float *)&i;` and `int i = 0x7ef0d000 - *(int *)&x; return *(float *)&i;`. The parameter is address-taken, so its initialisation is a real `fstp` from the stack value, and parameter and result are two symbols.
*Signature:* `fstp [slot] / mov reg, [slot]` once per helper call with the same slot reused, where ours has one home and integer copies; a dead parameter slot that holds several temps in sh3.exe.

**3. A vector written through `SetVector(float *v, x, y, z)` and then modified in place (Render), or a position written through it (Place).** (a) Render: `fild x / fmul tileX / fld [z*tileZ] / fxch / fsub [cam.x] / fstp d[0] .. fsub [cam.z] / fstp d[2]`: the hoisted `z * tileZ` is loaded BEFORE the subtraction of d[0], which the plain `d[0] = x * tileX - t[0]; d[1] = -t[1]; d[2] = z * tileZ - t[2]` cannot produce (x87 code keeps IL order). Array elements are x87 candidates of their own and are not forward-substituted: `SetVector(d, x * tileX, 0.0f, z * tileZ); d[0] -= cam->world.t[0]; d[1] -= cam->world.t[1]; d[2] -= cam->world.t[2];` defines d[0] and d[2] as stack variables first (the `fld`), then subtracts (`fxch`); `0.0f - t[1]` is folded to `fchs`. Written with three element stores followed by `-=` the same holds (a `for (k..) d[k] -= t[k]` as well). (b) Place: `mov byte [obj+0x68], 1` (local.flag) stands BEHIND the three float stores of local.t in sh3.exe and in front of them in ours (the scheduler moves the byte store up). A store through an inline helper's `float *` parameter is an ambiguous store (item 154) and keeps an order edge to every later store: `SetVector(obj->local.t, .., .., ..)` (the helper Terrain.cpp and WaterObject.cpp already use); `SetPosition(sObject *, ..)` with member stores does not.
*Signature:* a value loaded one statement early with an `fxch` behind it (a vector element that is a variable); a byte / int store that sh3.exe keeps behind a group of float stores to the same object.

**4. Three locals that sit side by side behind the 8-byte slots, with 8 unused bytes in front of them, are one class object (Place).** sh3.exe's frame: doubles at 0x18 .. 0x48, nothing at 0x50, x at 0x58, z at 0x60, the float y at 0x68 (behind the doubles, where the packer never puts a 4-byte scalar). That is a `CEarthCoords` (vptr +0, m_dX +8, m_dZ +0x10, m_fY +0x18, 0x20 bytes): `CEarthCoords pos; pos.m_dX = ..; pos.m_dZ = ..; .. pos.m_fY = ..;`. The constructor's stores and the vptr store are dead (the object never escapes) and leave no instruction; what remains is the layout. With the object in the frame the 8-byte slot count is sh3.exe's, and `minDepth` (a split x87 web of priority 1 in the scalar version, `fst` + `fsub st(1)` + `fstp st(0)`) is a plain memory variable (`fstp qword` / `fsub qword`).
*Signature:* a frame that is 8 (or 0x10) bytes larger than ours with a 4-byte value at an offset above the doubles, and unused bytes directly below a run of two doubles: look for the engine class with that layout (CEarthCoords here) before trying declaration orders.

**Measured with the same levers, not solved:**
* `CMineFields::AddLine` 0x50c390: `double dirZ = dz * inv;` + `z = dirZ * t * len + z` (the mirror of the x line) gives sh3.exe's `fmul [dirZ] / fmul st(1)` and the frame order (rMin 0x38, dz / dirZ 0x48): the x87 part and every frame offset now agree (applied, natural). Left at both `new CMineItem` sites: sh3.exe stores gridY from ecx, reloads gridX into another register (ebx / eax), copies gridY (`mov edx, ecx / shl edx, 16`) and holds the key in two registers (`mov eax, edx`, edx to m_key, eax to the pair). Ours reloads both grid members and has one key register. About 45 forms (chained assignments, by-value inline `GridKey`, locals for one or both cells, the key in front of / behind the position stores, references for one / both / the key, pointer forms, operand orders of the key): sizes 790 .. 802, none with the two copies and one reload at 800. Reading that fits every site: the Y value stays live in its register behind its store (the X reload cannot take it), i.e. sh3.exe's IL reads Y back as the stored temp and X from memory. `CNets::Load` 0x50c6c0 has the same pair of sites (reload X into edi / eax, copy Y) without the second key register.
* `CWaterObject::ComputeHorizon` 0x502930: sh3.exe has three induction variables `j - cz`, `j - cz - 64`, `j - cz + 64` (initialised -2 - cz, -66 - cz, 62 - cz in front of the outer loop), assigns one of them per arm and shifts behind the merge (`shl eax, 6`); ours keeps one variable `(j - cz) * 64` and adds +-0x1000 in the arms. 18 more forms (explicit shifts, `<< 1`, unsigned, the symmetric `qz = j - cz; if (qz < 0) qz += 64 ..`, a by-value inline for the face index, a row local, the default assignment first): one IL. c2 distributes the multiplication over every reaching definition that is a member of the induction family; no source form found that hides one of the three.
* `CSunHalo::Update` 0x503ce0 (4 instructions): the material chain is loaded behind the unsigned-conversion branch in sh3.exe; an inline for the conversion or the fraction, an array element for `n`, a local for alpha: identical or worse.

**Apply to:** DIFFs at the original size with "x87 stack / frame slot" notes: (1) `c2col.py --x87` and the `fail at` owner; (2) frame_map `--by-orig` for values in parameter slots and for 4-byte values above the doubles; (3) a store that the scheduler moved across float stores of the same object.

## 172. Emission order of a TU whose inline virtuals sit in the middle of the object: read it as "in place / PCH leaves / end sweeps"; a virtual called in the constructor is a direct reference; the PCH release point is moved by the system headers in front of the engine headers; `inline` destructors place `??_G`  -- APPLIED (SH3 Pages/MenuMovie.cpp: 11 order breaks -> 0, 53/53 kept, fullcheck OK; fableA9 pass)

**Symptom.** An all-MATCH TU fails fullcheck on order, and sh3.exe has a block of vftable-only virtuals (CloneItem / IsKindOf / `??_G` of
several classes, led by the virtuals of a base class from the engine headers) *between* two source functions, a group of `GetClassID` in
front of the first constructor, and a `??_G` or `CloneItem` of one class far behind its constructor.

**Reading (re/docs/cl-emission-order.md, section of 2026-11-15).** Everything in front of the base class's virtuals was compiled in
place; those virtuals are the PCH leaves at the TU end (the inline base destructor emits the base vftable there); everything behind them
is end-phase, in list order, sweep by sweep. So every function behind the block must use a PCH inline or call a function defined behind
it, and nothing in front of the block may.

**Levers, all code-neutral (each measured on MenuMovie).**
1. *The group of `GetClassID` in front of the constructors:* the constructor calls the virtual (`s_MenuTypeNames[GetClassID() -
   MCID_ITEM]` for the default name). c1xx devirtualises a virtual call in the class's own constructor, the call folds to the constant,
   and the direct reference compiles the in-class body at its class. A function in front of the group is defined in front of the class
   definitions (in front of the `#include`).
2. *The TU's own PCH with the leaves at the TU end:* build.json `tu_options` `"pch"` with a header that holds the TU's ext header.
   With the ext header alone c1xx releases the PCH inlines between the TU's functions (operator new behind the second constructor ..);
   put system headers that define inline functions *in front of* the ext header (`<math.h>` moved the first release 11 functions
   later, `<math.h>` + `<string>` behind the last function; the same headers behind the ext header do nothing). FITTED: note it in the
   PCH header.
3. *Functions that must be end-phase:* spell their engine helpers through the PCH inlines: `new char[n]` / `delete[] p` for
   `EngAlloc(n, 0, 0)` / `EngFree(p)` (operator new[] / delete[] are PCH inlines; identical code), `FastFtoi(x)` for the written-out
   `x + 2^23` mantissa read, `Base::IsKindOf(id)` for the written-out chain. Functions that must stay in place use none.
4. *Order inside the head group:* the in-class declaration order (CloneItem, GetClassID, IsKindOf as the engine headers declare them).
5. *A member that is a plain call to the base* (`Action(dt) { MenuItem::Action(dt); }`) found between two in-place functions is an
   out-of-line definition at that place.
6. *`??_G` in front of its out-of-line-looking destructor* (`call ~X` in `??_G`, the destructor right behind it): `inline X::~X()`
   defined in front of the constructor. *`??_G` far behind the head group with the destructor inlined:* `inline X::~X() {}` defined at
   that place (in front of the deferred member it precedes).
7. *Second sweep:* define a member in front of the members it calls when sh3.exe has it behind them and behind later classes' code.
8. fullcheck's span counts local COMDATs: a `static inline` helper that is always inlined costs its size; make it plain `inline`.

**Checks.** Every function compared with the unedited compile (ordprobe-style copies, relocations by symbol), sh3match 53/53,
`emission_out_of_order` empty, fullcheck OK, and the reports of all other TUs unchanged (MenuMovie.h is included by Game.cpp and the
page headers: the full recheck shows no order or match change).

**Apply to:** all-MATCH TUs that fullcheck lists with `order:` breaks and that define several small control / page classes with in-class
virtuals (the Menu / menubase control TUs, MisNet): read the block's first entry (a base-class virtual from the headers = PCH leaves at
the TU end), then sort the functions into in-place and end-phase by what they use.

## 173. A register-web DIFF "needs +10 / +6": make the competing value disappear in a scratch copy first (the diagnostic twin), then combine the natural spellings that each move a few points; the colourer's block step is `+savings x W x R` for a referenced node and `-R x W` for a live, unreferenced one  -- MATCH x1 (Game `CGame::SetupSlot` 0x403580, 512 bytes; fableA9 pass)

**The block step, read off c2col --blocks.** In a block with R distinct register values and weight W (1 << loop depth) a node that is
referenced gains `savings x W x R` (2 per int reference, 1 per cached-constant reference) and a node that is live but not referenced
loses `R x W`. A block that stores many different constants (a table initialiser: R = 9 .. 11) is therefore worth a lot to the cached
constants it stores and costs every variable that is merely live across it; inside a loop the amounts double. PickBoatName's ledger
(list 6 against i 10) and SetupSlot's (ctl 1, index 5 against the constants' 10) are sums of such steps.
**The diagnostic twin.** SetupSlot stores `1` and `2` in two tables (the modes table in front of the loop, the map table inside it);
c2 keeps one cached-constant node per value, whatever the element type (int / unsigned / long / pointer / enum tables: identical
code), and that node, live across the calls between the tables, took ebx / ebp from ctl and index. Writing other values into the
loop's table in a scratch copy (`{ 0, 11, 12, .. }`: not a candidate source, a probe) removes the competitor: the object code is then
sh3.exe's except for the two immediates and **one other hunk**, the SetLight call (`push esi` / `push 0` arms in sh3.exe against
`xor esi,esi; push esi`). So the function had two facts, not one, and the second was invisible behind the first: with the twin the
SetLight statement could be solved alone (two calls in an if / else: 2 bytes left, the probe's own immediates).

**Then combine.** With the if / else form in the real text the ledger read ctl 9, index 7, constants 10 (was 1 / 5 / 10). Ten
single natural spellings on top of it, each tried alone: eight change nothing, one is worse, and `int arg = part == 3 || part == 4 ||
part == 5 ? part - 3 : 0;` (for `int arg = 0; if (..) arg = part - 3;`) gives sh3.exe's function: the constants' node no longer
reaches the first round's last pops (ctl 7 and index 5 take ebp / ebx there; the constants come back as split pieces for the modes
table only). Each of the two spellings alone had been tried in earlier passes and rejected ("one IL or worse"): alone, neither
crosses the threshold.

**Recipe.**
1. c2col --blocks: name the nodes that take the registers sh3.exe gives to others and the distance in points.
2. Build the twin: remove the competitor by any means in a scratch copy (other constants, a `static` table, a dropped statement). If
   the remaining diff is not empty, solve those hunks on the twin first: each is a separate fact.
3. Put the solved hunks into the real text, read the ledger again, then run the single natural spellings *on top of that* (fn.py-style
   batch: one compile per variant, the function compared with sh3.exe relocation-masked), and pairs of them if no single one crosses.

**Measured, DIFF kept.** PageUboat PickBoatName 0x45c7f0 (ledger of the single-arm form: list 20 - 2 + 36 (the append block, R = 3, W = 2) - 36 (the
other loop blocks) - 12 (net behind the loop) = 6; i 10 - 2 + 16 + 16 - 30 = 10; `roster->m_names[i]` / `.size()` through
the inline accessors, `__assume(list)` at nine places, the list as a reference, the member written in place: identical or worse).
Game LoadMenus 0x4047b0 (the entry pieces: sh3.exe's `this + 0x670` temp keeps edi from the entry through the group-loop head and is
rematerialised into edi at the latch, so its entry piece meets `ini` (esi) and takes edi, and `this` takes ebx; ours evaluates the temp
again at the head from the spilled `this`, straight into ini's register, so the entry piece is free to take esi and `this` takes edi.
That the entry piece reaches the head in sh3.exe is read from its code, not traced. The member written in place, a reference, `ini`
declared in front of the loop and reset at the latch, the compare reversed: identical, one byte off or larger.
A probe with the pointer assigned again at the latch (`menuIni = &m_menuIni; if (ini != menuIni) delete ini;`, the bar case and the
exit through the member) makes it a two-definition variable with a short live range, popped in the first round into edi: entry,
head, bar case and latch `lea` are then sh3.exe's (12 hunks for 15, 5028 bytes for 5044); `this` in ebx across the head is still
open, and no natural spelling of the second definition was found. Not applied).

**Apply to:** every row of the reachability table whose note is a priority distance ("needs +N", "pop order", "priority 12 against
20"), and DIFFs with a table initialiser or a run of constant stores between the definition of a pointer and its uses.

## 174. An all-MATCH TU whose tail is out of order: read the tail as the fewest end sweeps over a list in DEFINITION order; a never-emitted in-class destructor is a list node; a function template (or an inline defined behind its user) is what defers a function with no visible callee; a `const float` that is only stored is an unreferenced plain `.rdata` item

**Seen in** menubase/menubase.cpp (0x4caf10-0x4ccd10, 43 functions, all MATCH since long, fullcheck failing on order through three
rounds; parB4's reading needed five sweeps and a stack of dead references), and in the 8 `.rdata` bytes between Menu/PeriscopeView
and Mission/MisContacts (0x529c78: -1000.0f without a reference, 7.13f read by one function).

**Emission order (cl-emission-order.md, "Reading an end phase back: menubase.cpp").**
1. List the tail in address order with every `__LINE__` you know. Functions without one are free to stand anywhere in the
   source. Cut the tail into the fewest runs that can be ascending in definition order: each run is one end sweep. menubase:
   {Ease, SetBitmap 92, Free, Action, SetAnimation 531, `??_G` move controller} {ctor 275, copy ctor, dtor, `??_GMenuItem`}.
   The free functions then have a definition slot: Ease in front of SetBitmap, Free and Action between SetBitmap and
   SetAnimation. Check the slot against the blank lines the padding left (Free: exactly the 17 blank lines in front of the ctor).
2. A constructor / destructor group one sweep behind everything else needs no reference of its own: an in-class base or member
   destructor that is never emitted (`~MenuMaterials() { Free(); }`) is a node early in the list; when the function it calls is
   itself deferred, the node is passed over in sweep 1 and its users come out in sweep 2.
3. A `??_G` in the middle of a sweep: the class is defined in the .cpp at that point (a class the header never names: look for a
   factory that returns the base type). A `??_G` at the head of the tail, in front of the first deferred function: the
   destructor is an ordinary out-of-line function defined behind the last in-place function (its own COMDAT is inlined into
   `??_G` and dropped by /OPT:REF).
4. A deferred function with no later-defined callee uses a **function template** (instance IL at the end of the TU) or an
   **inline defined behind it**. Look for the helper in the code: a doubled test (`while (p) if (p) delete p;` =
   `while (p) SafeDelete(p);`), a clamp (`if (k < 0) k = 0;` = `ClampMin(k, 0)`; `k = Max(k, 0)` is other code), a statement
   group two functions share (`ReleaseMat(i)`). Take each one out in a probe: the function must go back in place.
5. Expect ties to move: a function compiled in the end phase sees another c2 heap (SetBitmap's two equal-weight frame
   candidates swapped with the text unchanged, the temp number unchanged). Try the natural variants before any device; here
   the first complete natural set matched.
6. Before touching a shared header, run the probe over ALL TUs against a baseline tree (statuses, `emission_out_of_order`, the
   objects' section lists). The Pages PCH turns a header's token stream into heap ties of other TUs (a 4-byte frame tie in
   `CPageVideosettings::Message`, the position of a PCH inline in PagePatrolHist). If no natural header survives (32 variants:
   none), keep the tokens for the other includers: a guard macro the TU defines (`MENUBASE_CPP`), `X_BODY(body)` /
   `X_OWN(decl)` on the declarator lines, `#ifndef` / `#endif` on lines that were blank. FITTED form, natural content.

**Plain `.rdata` items nobody reads (measured, synthetic TUs under the scratch dir).**
* `const float k = 5.0f;` at namespace scope is emitted as plain `.rdata` as soon as the TU uses it. A store (`m_x = k;`) or an
  argument push takes the immediate, so the item has no reference; a load (`x * k`) reads the item itself, **and c2 then reads
  every equal literal of the TU from it** (`__real@40a00000` disappears: PeriscopeView's `tube->m_reload * 5.0f` moved to the
  const's address, 3 functions lost in the probe). So "plain constant, unreferenced, equal literal pooled elsewhere in the same
  TU" is not a plain `const float`: PeriscopeView's head `"-"` / 5.0f stays as it is (FITTED `extern const`).
* Inside the plain section the items stand in definition order, but the **sections are created newest symbol first**: a plain
  const defined behind a `.data` table puts the plain `.rdata` in front of the table's `.data` and its string literals; defined
  in front of the table, behind them. A function-local static table's literals come at that function.
* sh3.exe's 0x529c78 / 0x529c7c are therefore MisContacts.obj's own two consts, not a third object and not a discarded function:
  -1000.0f is stored as an immediate at 0x4b2d43 / 0x4b33d6 (the contact constructor in MisContacts.h), 7.13f is read by
  `CContactsManager::Action` (`fadd [0x529c7c]`). Probe copy: `const float kContactUnknown = -1000.0f;` in front of the contact
  struct in MisContacts.h, `const float kContactTimerStep = 7.13f;` behind `g_ContactFlagNames` in MisContacts.cpp, the three
  uses spelled with the names: 49/49 MATCH, object `.rdata` = [-1000.0f, 7.13f] plain, then "D", "W", "H", "S", "R": sh3.exe's
  0x529c78..0x529c93. Not applied (Mission/ was not this pass's scope).

**Apply to:** all-MATCH TUs that fail fullcheck on order (MisNet is the last one), unexplained plain floats at the head of a
member's `.rdata` (search the member's code for the value as an immediate first), and any plan to edit a header the Pages PCH
includes.

## 175. The colourer's fences are register-free block groups; a saturated call marks only the candidates not yet popped (so the LATER of two twin loops gets the markers); a split `cmp reg, [mem]` is fused back unless its load was moved or its memory is read again; an unreferenced plain float at the head of several objects' `.rdata` is one `const float` in a shared header  -- MEASURED (c2 rules exact, `c2mark.py` / `c2fuse.py`; fableX1 pass, 2026-11-15) / applied: Mission/MisContacts.h + .cpp (`.rdata` of three objects), layout (menubase full member links)

**Rules (cl 13.10 /O2 /G6; c2-internals.md "The marker producers and the region webs, exact" and "Load-op splitting"):**

* **Fences.** When colouring a node leaves three or more neighbours without a register (and the function has 100 blocks or
  more) c2 groups the blocks where they are live, in layout order: a block joins the group of its first already grouped
  predecessor, then successor, when one class register is unused in the block AND in the whole group so far; otherwise it
  opens a group. Every edge between two groups gets a marker, and no uncoloured value crosses a marker in a register.
  `c2mark.py` prints the groups with the registers each uses and predicts the fences exactly (159 of 159 passes checked).
  Reading: a "reload at the use" behind a jump is a group boundary; which side a join block belongs to is decided by the
  first grouped neighbour in its edge list, i.e. by layout and jump order, not by the value.
* **Saturation.** A call with all four callee-saved registers held (coloured globals + temps >= 7) gets a marker for the
  candidates that cross it and have NOT been popped yet. The same call saturated again later (another node coloured through
  it) marks nothing new once those candidates went through the region pass. With two twin loops the saturating node of the
  later loop pops first (equal priority: larger first-appearance ordinal), so the later loop gets the markers and the
  earlier loop keeps its values in block-local register webs: `inc [v]` in loop 2 against `mov r,[v]; inc r; mov [v],r` in
  loop 1 is this, not a source difference between the loops.
* **A value popped with benefit <= 0** is retried once with a preferred register, deferred once, and then marked at the
  top of every block where it is live-in: its region webs are block-local. A use that is not the last one in its block
  opens a web with a reload (`mov r, [v]`), a lone last use reads the home slot (and is then a memory operand).
* **Load-op pairs.** At /G6 every `cmp` / `test` / `push` / arithmetic tuple with a memory operand is split into
  `mov temp, [mem]` + op before scheduling (the temp's register comes from a per-block backward round robin) and fused
  again after scheduling when the load still stands right in front of its user. It stays split when the scheduler issued
  the load early (typically among a run of stores), when the same memory is read again before the temp's register is
  overwritten (load forwarding: the second reader uses the register), or when the load was never a split product (a
  colourer web, a tree temp). `c2fuse.py` lists each pair and its fate.
* **`const float` in a header.** A namespace-scope `const float k = -1000.0f;` that an inline function only STORES leaves an
  unreferenced 4-byte plain `.rdata` item in every object that compiles the inline (the store itself stays an immediate);
  one that code LOADS is read from the plain item. Plain sections are created newest symbol first (item 174).

**Cases.**

* **Mission/MisContacts.h (applied).** `const float kContactUnknown = -1000.0f;` in front of `ContactSample`, the
  constructor's two stores through it; `const float kContactTimerStep = 7.13f;` behind `g_ContactFlagNames` in
  MisContacts.cpp, `m_fTimer += kContactTimerStep;`. All functions unchanged (49/49, 23/23, 4/5). Object `.rdata` heads now
  equal sh3.exe's: MisContacts.obj `[-1000.0f, 7.13f]` + the table strings = 0x529c78..0x529c93, MisTargeting.obj
  `-1000.0f` in front of FLT_MAX = 0x529e40, SM_Mission.obj `-1000.0f` in front of `??_7CAction` = 0x52c6c4 (the first is
  TU_MAP's "unreferenced" item). No other TU's sections change (A/B compile of all 160 TUs). sh3.exe has the same lone
  -1000.0f at the head of further Mission objects (0x529e68, 0x52a034, 0x52a0c8, 0x52a340, 0x52a758, 0x52a948, 0x52ab7c,
  0x52c5a0): those objects included MisContacts.h and compiled the constructor; ours use local struct copies there.
* **SM_Mission FindContactInSector 0x4c9c60 (537 / 546, DIFF kept).** Loop 2's `found++` is `inc [found]` in ours and
  load / inc / store in sh3.exe (as loop 1 in both), and the rotation behind it is one pick off. Our loop 2 has the
  saturation markers `{found, #8, x87}` behind its three calls (made when loop 2's `#15` web, priority -18, ordinal 96,
  takes ebx); loop 1's twin web (ordinal 46) comes later and marks nothing. sh3.exe: no such marker in either loop.
* **PageCareerMenu Action 0x451a00 (624 / 626, DIFF kept).** `mov edx,[g_startMonth]; cmp ecx,edx` in sh3.exe is a pair
  the fuser left alone; ours has the identical pair at scheduling time and fuses it. Not a colourer decision.
* **Game LoadMenus 0x4047b0 (DIFF kept).** The fences are the same kind in both compiles (sh3.exe reloads `this` at the
  do-latch too). The entry web of `this` pops with all four callee-saved registers free and takes esi; sh3.exe's ebx needs
  two interfering webs coloured before it.

**Apply to:** a DIFF whose hunk is "memory operand against load + register operand" (run `c2fuse.py` first: if the pair
exists and is fused in ours, look for a second read of the same memory behind it, not for a colourer lever); a DIFF where one
of two twin loops differs from sh3.exe and the other does not (`c2mark.py`: SAT / MARK lines per loop); lone plain floats at
the head of an object's `.rdata`.

## 176. Readings that changed what a DIFF note means: a memory copy that is a spill, a global counter kept in a register by block shape, a header `const float` that needs a referrer; three pitfalls of private probe copies  -- MEASURED, no MATCH (fableS1 pass)

**1. A value "kept in its stack slot and reloaded at every use" need not be a memory variable of the source (PageBarracks
`CPageNetObject::Serialize` 0x42b060).** sh3.exe stores the int to be written in front of the two error tests and reloads it
for each shifted byte (`mov edx,[esp+0x1c]; shr edx,0x18; mov [ecx],dl; mov edx,[esp+0x1c]; ..`, one load for the `dh` /
`dl` pair). That is ordinary spill code: the loop counter sits in edi and the cached constant 1 in bl, so no register is free
across the tests. A `volatile` copy reproduces the instructions of the site but is the wrong reading; the lever is whatever
gives the counter and the constant their registers. Inline writers that take the value by `const unsigned&` (bound to a
temporary) or through a pointer give every expansion a frame slot of its own (the frame grows by 4 per site): a single slot
shared by all sites says "spilled temp", not "address taken".

**2. Which of several global counters c2 keeps in a register (CareerUtils `PrepareCareerStart` 0x440900).** In
`if (a) g1++; else if (b) g2++;` inside a loop, the counter whose increment block falls through into the latch (`g2`) is
kept in a register (`inc ebp`, with a store behind it when the loop reads the same object), the other one is `inc [mem]`;
turning the `if` round swaps them. A counter zeroed at the top of the function and incremented in a later loop is kept in
a register only when a register is free from the zero store to that loop; with `g = 0` moved in front of its loop it is.
So "sh3.exe keeps counter X in a register, ours Y" is first a question of which values are live across the earlier loop.

**3. A namespace-scope `const float` in a header reaches an object's plain `.rdata` only through a referrer.** The bare
definition emits nothing; an inline function of the header that reads it (used or not, e.g. `ContactSample`'s
constructor) does, at the position of the definition among the object's plain items. Including the header in a TU whose
`.rdata` head shows the item is code-neutral when the TU's local views of the header's classes are put under the header's
include guard (`#ifndef MISCONTACTS_H .. #endif` around the view, the real header included first in that TU only). Check
three things before applying: the plain `.rdata` bytes against the image, the section list (one section more), and the
private recheck: more declarations change the hash order in which byte-identical adjustor thunks are emitted, and
position-bound thunks then MISBIND (MisNet.cpp: 52, taken back).

**4. Probe copies (a TU copied beside the real file under another name).** (a) `__FILE__` changes with the name: put
`#line 1 ".\\Name.cpp"` (the path cl is given) on a first line or every EngAlloc user reports a DIFF. (b) Reports go to a
private directory through `SH3MATCH_REPORT_DIR`; with a private `SH3MATCH_PROGRESS` instead, PageLayout's byte-identical
Message showed as `DIFF .. similarity 100%, 0 byte diffs, 0 reloc errors` (MATCH with the real directory; cause not traced,
presumably the checks that read other TUs' reports). (c) aligndiff's last line counts the bytes behind the shorter of the two
functions (a switch table, the next function) as instructions: count the `*` lines whose columns are instructions.

**Apply to:** notes of the form "the original keeps X in memory" (check the registers around it first), "keeps counter X
in a register", lone plain constants at an object's `.rdata` head.

## 177. Force the decision first, then count: a global loaded for one compare is compared twice in the source; a rotation that is one step off behind an if / else is the tail written out in the first arm; a constant cached for two stores only lost its register to an import pointer  -- MATCH x3 (CPageCareerMenu::Action 0x451a00, 626 bytes; FindContactInSector 0x4c9c60, 546 bytes; CMenu::Init 0x4ad510, 599 bytes; fableX2 pass, 2026-11-15)

**Method.** Three near misses that had 8 to 60 spellings each on record fell to the same two steps. (1) Ask c2 what its
compile would need, with a forced decision: the old `cur:` / `adv:` / `col:` and the new node forces of `ilpatch.py`
(`sben:` keep a short web, `ben:` set a node's benefit at its pop, `pri:` move a node in the pop order; c2-internals.md
"Benefit bookkeeping"). A force that reaches sh3.exe's size names the one fact that is missing. (2) Translate the fact with
the bookkeeping rules: a web's benefit is `2 x W` per use minus `2 x W` for its reload; RegForTemp's cursor steps once per
pick, in layout order, in every copy of a statement that c2 merges later.

**A. `mov r, [global]; cmp x, r` where ours has `cmp x, [global]` (Action, +2 bytes).** Not the fuser and not a second read
"somewhere": the global's block-local web needs TWO uses to survive the short-web filter (one use: benefit 0, dissolved).
c2 deletes the second of two identical compares after register allocation and folds `jl L; jne L` (or `jg L; jne L`) into
`jne L`, so the second use leaves no instruction:
```
if (m_day != g_startDay || m_month < g_startMonth || m_month != g_startMonth || m_year != g_startYear)   // FITTED
```
gives `mov edx, [g_startMonth]; cmp ecx, edx; jne` and the 626 bytes. The same pattern with both jumps kept is plain source
elsewhere (`if (mo < g_startMonth) return true; if (mo == g_startMonth && ..)`, CanTransfer 0x465da0). Find the sites with a
scan for `mov r, [abs]; cmp x, r; jcc` whose register dies (22 in sh3.exe; the two in DIFF functions were Action and
scene `CSceneLoader::Answer` 0x4da731, `mov eax, [0x56688c]; cmp eax, edi`, not worked here). Marked FITTED: the doubled
compare is equivalent to `!=`; which relation the original wrote (`<` or `>`) cannot be read from the code.

**B. Two twin loops in an if / else, the second one rotated by a step, `inc [v]` in one and load / inc / store in the other
(FindContactInSector).** `ben:9:2:0` (the second loop's `found` web coloured) gave sh3.exe's size, `ilsearch --kinds adv,cur`
then gave `cur:301:edx` at 3 raw bytes: the whole second loop is two picks ahead. The tail behind the if / else
(`GetLocalVarsFrom(obj)`, `SetFloat(.., hi)`) moves the cursor by exactly two steps (three picks, one of them skipping a
busy register), so the first arm ends with its own copy of the tail:
```
if (subs == 0.0f) { for (..) {..}  if (!found) return false; vars = GetLocalVarsFrom(obj); if (vars) vars->SetFloat(..); return true; }
else { for (..) {..} }
if (!found) return false; ...
```
c2 merges the copies after the picks (item 147), the loops come out register-identical, and the `inc [found]` goes away
by itself: the split load / inc / store is fused back only while it is adjacent, and with the copy temp in another
register the scheduler puts the copy between them.

**C. `mov eax, 0; mov [val], eax; je ..; mov [val], eax`, immediates at the later stores (CMenu::Init).** Two stores of 0 to
one variable in front of the first read (`unsigned int val = 0; if (!cmd) continue; val = 0;`); every form with the second
store had the zero in ebx and `call [sprintf]` uncached (588 bytes). `ben:0:-1:0` on that form (the zero's node not
coloured) gave 6 raw bytes: the zero must lose ebx to the sprintf pointer, which pops at priority -26 against the zero's
-22. What was left was a rotation step at the last `sprintf` / `WriteMessage` pair, i.e. a merged tail again:
```
sprintf(msg, "GoBack for <%s> command will be ignored!!", ..);
if (WriteMessage) WriteMessage(msg);      // written in this arm too
continue;
```
With the copy the two nodes end at the same priority (c2short.py: the zero `n3(#0 k13)` -22 -> -10, the pointer
`n25(#96 k10)` -26 -> -10), the tie goes to the larger first-appearance ordinal (the pointer, 37 against 0), the pointer
takes ebx, the zero has no register left, and its block-local web with two stores is the `mov eax, 0` pair. 599 bytes,
MATCH; nothing FITTED.

**Apply to:** a DIFF whose note says "one rotation step", "loads X into a register for one compare", "caches 0 for N stores",
"the store is fused / not fused". Run the forces before any spelling. Rows of the fableX2 list where a force already gives
MATCH or the original size and the source form is still open: DrawPlayerName 0x44c860 (`pri:5:4`: cam +4 or names -4),
CMenu::Init is done; rows where no single force helps are listed in diff_classes.md (fableX2 table).

## 178. Structural DIFFs read as source types: a local struct assigned as a struct is kept field by field, a member struct read materialises the pointer, vector elements are variables, a pointer that is a variable per use stops CSE, an int step used twice, two-dimensional tables and a vertex index  -- MATCH x2 (scene CGameSim::DrawMuseum 0x4d90f0, 2833 bytes; NavMap CMapView::DrawTerrain 0x4a66e0, 1340 bytes), CSeaWaves::Update 0x504b30 237 -> 300 of 357 (fableS2 pass)

All three had notes of the "frame / scheduling / register allocation" kind. Every lever below was found by reading one hunk of the aligned listing (`sh3match --show` re-aligned with difflib) and asking which source TYPE gives it; none is a device except 2c.

**1. A local struct that is assigned as a struct (DrawMuseum, the fog).** `SFogParams fog; fog.start = 0.0f; fog.end = 10.0f; fog.color = 0; .. fog = *p; .. SetFog(1, fog.color, fog.start * 0.1f, fog.end * 0.1f, 1.0f)` compiles to the same code as `float fog[2]` + `memcpy(fog, p, 8)` + a separate `fogColor`: c2 treats the fields of a local struct whose address is not taken as separate candidates (`color` lives in ebp, start / end are copied with two integer moves), but the frame keeps the whole 12 bytes, with a dword that is never written. `memcpy(&fog, p, 12)` is the same again. *Signature:* a frame 4 (or 8) bytes larger than ours with an unused dword next to an 8-byte copy, and a third value of the same record in a register.

**2. `add eax, K` in front of the loads against the loads in front of the add (DrawMuseum, the interior fog).** sh3.exe: `test eax, eax / je / add eax, 0x18 / mov ecx, [eax] / mov edx, [eax+4]`; ours `mov ecx, [eax+0x18] / mov edx, [eax+0x1c] / add eax, 0x18`. c2sched shows why ours is legal: the scheduler issues a load whose base register is redefined by an `add reg, imm` BEFORE the add and adjusts the displacement (the load is in the ready list while the add is unscheduled; loads carry the +32768 memory-read priority). That interchange needs the add and the load in one scheduling region. Twenty spellings of the pointer (`p = (T *)((char *)p + 0x18)`, a second variable, a real multiple-inheritance cast, an inline with a by-value pointer, a reference, `__assume`, struct / memcpy / field copies) are one IL. What gives sh3.exe's order: the struct is read as a MEMBER of the found object, `fog = ud->fog;` (a view struct with the member at +0x18) -- the member's address is a tree temp of the copy, not a variable. (2b) The same symptom with a real branch between the add and its use is a block boundary: `p = ..; if (cond) ..; fog = *p`. *Signature:* a pointer adjusted in place right behind its null test with all users behind it. Measure with a probe function (20 forms in one compile) before touching the TU.

**2c. No CSE between two evaluations of one expression over `this` members (DrawMuseum, the two world heights).** sh3.exe computes `m[1][2] * 10.0f` and `m[1][0] * 0.0f` twice, 30 bytes apart, with nothing but a store to a local between them. A by-value inline, an out-parameter, a reference clamp and local arrays all keep the CSE. What stops it is a pointer that is a variable of its own at each use: `this ? &m_camera.world : 0` (c1's shape for a derived-to-base conversion of `this`, item 158: c2 folds the test, keeps the variable, and loads through two such variables are never value-numbered together; the addresses still print as `[esi+K]`). `__assume` on a local copy (item 162) stops the CSE too but moves two unrelated picks; a conversion of `&member` is not folded (`test edi, edi` stays). Written as the FITTED inline `CamWorld(CGameSim *g)`; the class relation of the original is not known.

**3. Vector elements are variables (DrawMuseum).** (a) `float pt[3]; pt[1] = h * 10.0f;` keeps `h * 10` as a value of its own: sh3.exe's `fld h / fmul 10 / fld h / fmul -10 / fxch / fmul [m11]`. A scalar local or a by-value parameter is forward-substituted and c2 reassociates the constants (`(m11 * h) * 10`, the second product as a negation of the first). (b) The two results are elements of one more local vector (`y[0]`, `y[1]`; the third element is never written): that is the 12 frame bytes with `top` in a slot of its own (a scalar `top` shares clearFlags' slot) and `bottom` on the x87 stack. (c) A scale applied to three members with one factor `1.0f`: `scale[0] = m_930; scale[1] = 1.0f; scale[2] = m_930; m_930 = 1.0f; ScaleVec(&sea.m_heightScale, &sea.m_heightScale, scale);` -- the two loads of m_930 stand in front of the reset, and `d[1] = s[1] * 1.0f` through two pointer parameters that are equal survives as `mov eax, [m_14] / mov [m_14], eax` (written as `m_14 = m_14` or `v[1] *= 1.0f` c1 drops it). *Signature:* a self-copy of one member between two scaled neighbours; two loads of one member in front of a store to it.

**4. A mask that c2 sinks behind calls is an int that is used twice (DrawTerrain).** `float step = q + 8388608.0f; *(int *)&step &= 0x7fffff; .. (float)*(int *)&step` lets c2 delay load / and / store to the use behind the two `ceil` calls. sh3.exe masks at once and converts once behind the calls: `int lonStep = FastFloatToInt(q); .. x = (i - lonL) * lonStep + ..; .. x += lonStep;` (the engine's inline; the int has two uses, so it is a variable with a home, and c2 hoists the one conversion out of the loop). With a `float fStep = (float)step` local the int has one use and is substituted again.

**5. A guard that compares the call result in eax before the loop counter takes it (DrawTerrain).** `cmp eax, [jEnd] / .. / mov ebx, eax` against `mov ebx, eax / mov eax, [jEnd] / cmp ebx, eax` (2 bytes, the 5-byte loop padding `jmp +3 / lea ecx, [ecx]` is the visible part): the first value is a variable of its own, `int jFirst = (int)ceil(latB); float y = (jFirst - latB) * ..; for (int j = jFirst; j < jEnd; j++)`.

**6. Declaration order facts that each moved one hunk (DrawMuseum):** a local declared first when its store stands between the first stores of the next statement (`int clearFlags = 7;` in front of the saved vector); a pointer local declared where its `lea` stands (`sCamera *cam = &m_camera;` in front of the first call that takes it, not at the top).

**7. Wave tables (CSeaWaves::Update, not solved).** (a) `and eax, 0x3f / add eax, edx / shl eax, 3 / .. [eax + table]` where ours had `[eax*8 + table]`: the table is two-dimensional (`g_seaHeight[z & 63][x & 63]`); with a flat index c2 folds the scale into every address. (b) The row index as a variable of the outer loop (`int zi = z & 63;`) decides which induction variable gets the fourth callee-saved register (the omega pointer, +32 instructions). (c) A mesh written through `SetVector(verts[k], ..)` / `SetVector(norms[k], ..)` with `k = z * 65 + x`: c2's induction family gives `&verts[k][2]` and `&norms[k]` as the two pointers and addresses `norms[k][2]` as `(norms - verts) + esi`; with `k++` c2 adds row pointers that advance by 0x30c, with two walking pointers it uses plain bases. (d) An index read from a global inside a 2-D subscript is read again behind an ambiguous store (item 154): put it in a local. (e) `for (int ix = 0; ix < N; ix++, x++)` beside the coordinate gives the down-counter in memory with the coordinate as its own variable.

**Measured, not solved:** `CMapView::UpdateLayers` 0x4a9190 has the same instructions as sh3.exe in another order; `fmul / fdiv st(1) / fstp [w]` back to back with integer stores pending is a region end (the scheduler never issues four x87 nodes in a row otherwise), so sh3.exe has a block boundary behind `w` with sx / sy loaded in front of it. Aggregate initializers for the points are the same IL as member stores + memset.

**Apply to:** a frame that is larger than ours by a multiple of 4 with unused dwords (look for a struct or a 3-vector whose other elements are registers or x87 values, item 171.4); `add reg, K` placed differently from ours (2 / 2b); an expression over members evaluated twice (2c); a member copied to itself (3c); a bit mask on a float's int view that sits on the other side of a call (4); `[r*8 + table]` against `shl r, 3` (7a).

## 179. Loop and tail shapes read from the listing: a statement behind an if / else chain is written ONCE (c2 copies it into the arms), `fabsf` for a scheduler slot, comma increments, a member read at each use instead of a pointer local, a chained zero, `a || (b && c)` behind a test of `a`  -- MATCH x2 (font CFontBase::ComputeLines 0x50e280, 675 bytes; CFontBase::Render 0x50e530, 1770 bytes), scene CSceneLoader::Answer 0x4da190 101 -> 52 aligned lines, TerUtils UpsampleHeights restructured (fableS3 pass)

Both font functions carried "register allocation / not matched" notes. Every lever is a statement-shape fact read from one hunk of `aligndiff`; no device.

**1. The tail of a loop body written once (ComputeLines, 110 -> 3 aligned lines).** Our source ended every arm of the glyph test with its own `prev = ch; c.Next(); continue;`. sh3.exe: each arm is ONE scheduling block (`fild w / lea ecx, [c] / mov [prev], bl / fmul / fiadd / fadd / fstp / call Next / jmp top`: the `lea` and the `prev` store are issued in the `fild`'s latency slots), and only the `'\n'` / no-glyph paths share an out-of-line `prev = ch; Next()`. Written per arm, c2 merges the equal statements at IL level into blocks of their own (the store and the `lea` then stand BEHIND the float chain) and tail-merges the rest textually (`jmp` into the middle of another arm). Written once behind the whole if / else chain, with no `continue`, c2 copies the statement into every arm that ends in a jump (item 149) and schedules the copy with the arm's own code. *Signature:* an arm's trailing store / call argument interleaved with the arm's computation in sh3.exe, behind it in ours; arms that jump into each other's tails in ours and are complete in sh3.exe; `inc [m]` in one arm against `mov / inc / mov` in its twin (the fused form needs the whole arm in one block).

**2. `fabsf(x)` makes the x87 copy node of item 155.** `sx = (float)fabs(sx);` schedules `fld / mov / fabs / push 1`; sh3.exe has `fld / mov / push 1 / fabs`. `sx = fabsf(sx);` (<math.h>'s C++ inline `(float)fabs((double)x)`) gives the node and the order; a `double` local, a float local, a comma expression, `(float)fabs((double)sx)` and plain `fabs(sx)` do not. DrawString in the same TU is MATCH with `(float)fabs`: the node is only visible where an integer instruction competes for the slot.

**3. `!(a > b)` against `a <= b`** in an `&&` chain: `test ah, 0x41 / je` against `jp` (one byte, the NaN case differs).

**4. Loop counters in comma expressions (Render, 76 -> 60).** `inc ebx` in FRONT of `call Next` with the bound compared behind the call, and `mov ebx, edi` in front of the `Seek` call: `for (i = start, ch = c.Seek(start); i <= m_lineEnds[line]; i++, ch = c.Next().Cur())`. With `ch = c.Next().Cur();` as the last body statement and `i++` in the header c2 increments behind the call.

**5. A counter incremented in front of the last statement (Render, 60 -> 23).** sh3.exe steps `line` and the `&m_lineEnds[line]` pointer in the FIRST block of the closing `cy -= (float)FtoU(..)` (FtoU's sign fix-up is a branch, three blocks). A `for (..; line++)` puts both in the last block. `while (line < m_lineCount) { ..; start = i; line++; cy -= ..; }` (or `for (..; ..; cy -= ..)` with `line++` in the body: the same code).

**6. A pointer local is one more web (Render, 22 -> MATCH).** `CGlyph *g = m_glyphs[idx];` in the draw arm made the load ONE web over the clip test in front of it (ecx from the `test` to the four UV loads). sh3.exe reloads `m_glyphs[idx]` into eax behind the join. Written as `m_glyphs[idx]->m_x * invW` at each use: MATCH. (DrawString has the local and is MATCH; there is no test of the same load in front of it. The inverse of item 151: read the reload as "no local".)

**7. `float first = (float)(i = 0);`** (Render's tail): sh3.exe zeroes the float with the loop counter's register (`xor edi, edi / .. / mov [first], edi`) although the cached zero (ebp) is live. `float first = 0; int i = 0;` in either order stores an immediate and zeroes edi behind the call; `int i = 0; float first = (float)i;` is the same code as the chain.

**8. `if (a || (b && c))` where `a` was tested by the statement in front (Answer, case 2; 101 -> 62).** c2 threads the first test and lays the THEN arm out of line behind the else arm. sh3.exe has it in place, with its own epilogue: `bool conflict = loaded; if (!conflict) conflict = *materialList && memcmp(..); if (conflict) {..} else {..}` (`loaded ? true : ..` and a `goto` into the arm give the same code; an explicit `return` in the arm merges the epilogues instead).

**9. A copy loop that is not strcpy (Answer, case 1000; 62 -> 52).** `mov al, [ecx] / inc ecx / mov [edx], al / inc edx / test al, al / jne` is `do { c = *name++; *d++ = c; } while (c);`; the intrinsic gives `sub edx, ecx / mov cl, [eax] / mov [eax + edx], cl / inc eax`. The guard in front reads the chunk again (`Chunk()[8] && ..` with `name = Chunk() + 8`): `lea ecx, [eax + 8] / cmp byte [ecx], 0` against `mov al, [ecx + 8] / add ecx, 8 / test al, al`.

**10. UpsampleHeights 0x507670 (applied, still DIFF).** `cmp eax, 3 / jle` with `n + 4` kept in a slot and both counts made as `m - 3` is `for (y = 3; y < n + 4; y++)` (with `y < n + 4 - 3` from 0 c2 folds `n + 1`); the output origin is two running variables (`oy += k` / `ox += k`: sh3.exe's `[0x34]` / ebx), and the 4x4 copy indexes `src[(y - 1) * stride + x - 1 + c]` in a `for (c)` loop that c2 unrolls completely (16 straight moves; with four row pointers `r1 = r0 + stride` the loop stays). Frame 0x94 as sh3.exe. Left: the colourer (sh3.exe k / dim / stride / out in the callee-saved registers and n dead after the head; ours k / n / src / the IAT pointer, with `stride` forward-substituted as `n + 6`).

**Measured, not solved.**
* **MenuGroup::UpdateScroll 0x4d48f0:** sh3.exe's case 0 jumps into case 3's `mode = 1` (`je 0x105`); only a `goto` gives that. The other half: at the `local` stop the two zero stores of case 3 stand in source order (pos, mode); a pass behind it swaps them so that `mov [esi + 0xc], ebx` can be tail-merged with case 0's lone `pos = 0`. sh3.exe has pos, mode unmerged. Twelve spellings (chains, casts, `do {} while (0)`, an `if (inside)` around the second store, `__assume`) are one code. With the second store made unmergeable (`while (s->mode) s->mode = 0;`, a diagnostic) case 0 comes out exactly as sh3.exe's.
* **Answer's `h[8] |= 8` (0x4da5be):** c2sched shows an order edge from the `g_bObjectUnlit` byte store to the split load of the `|=` (node 7 -> 8); sh3.exe issues that load first (priority 40960 against the `xor edx, edx` 27648), so its DAG has no such edge and the triple stays unfused. With the two globals `static` the edge goes, but the optimizer then shares the two loads (`mov dl, al`). The source that keeps two loads without the edge was not found (char / unsigned char / int temporaries, bit fields).
* **CTerrainMap::ReadData 0x506330:** `left -= t * C` is always `imul -C / add`; sh3.exe's `imul C / sub` comes out when the difference is a NEW local (`int l = left - tLeft * TM_DEG;`). c2 merges `top % 200` and `top / 200` into one `idiv` in every spelling tried (inline helpers, a local remainder, empty `if` / `do` / label between them); sh3.exe has two magic-multiply sequences, the remainder first, the quotient again behind the `*outY` store. Not applied (the register picture moves, 98 -> 135 lines).
* **CMapView::UpdateLayers 0x4a9190:** our 82-node region starts at the label in front of `push eax` (SetMaterial's argument) and is cut by the 81-node limit; sh3.exe's first region ends 13 nodes behind the same label, right behind `fstp [w]`, so it is a real block boundary (fableS2's reading stands). An inline point initialiser with by-value x / y sends the computed coordinates through the x87 stack (not it).
* **CGameInfo::CheckDamageStatus 0x4f91d0:** sh3.exe's `add eax, 0x1fea90` in front of the compare is DEAD (eax is overwritten 4 instructions later) and the pointer is made again by `lea` from the reloaded `this` in front of `if (pFlag)`: WatchReport's `&m_1fea90` never has a home because `this` is in memory there. One fact: `this` loses its register to the first WatchReport's pFlag (esi).

**Tool note.** A scratch `tv.py` (sh3match with `_compile_tu` redirected to a variant text in the scratch dir, reports to a private dir, `show_diff` captured and re-aligned by aligndiff; `SPEC.py` with `EDITS` / `VARIANTS = {name: [(old, new)]}`, one score line per variant, `OSIZE=` to disassemble the original to its real size) made 5-10 variants per minute possible. `__FILE__` differs in such a run: functions with `new(__FILE__, __LINE__)` report one relocation error each and must be ignored.

## 180. Sweep one node force over every colourer node before any spelling; a `ben:` MATCH on a skipped node = its whole web must keep a register (count the reloads: identical arms carry one each); R of a block grows by one with a call result kept in a local; the early layout is a reverse postorder  -- MATCH x1 (CPageUboat::PickBoatName 0x45c7f0, 447 bytes; PageUboat 71/73) / MEASURED (PageShell Action 0x4119a0, PageAudioSettings Message 0x454050, EvolvePlayerRank 0x4e3290; fableX3 pass, 2026-11-15)

**Method.** `re/experiments/c2probe/nodesweep.py TU ADDR [--size N] [--kinds ben,pri,sben,zero] [--fix EDIT]` runs item 177's node
forces over every popped node of one function, one compile at a time (a 450-byte function: about 2 minutes), and prints every
force that improves the score. Two of the 13 reserved rows swept gave MATCH under ONE force that the `adv` / `cur` / `col`
searches of three earlier rounds had not found (`ben:11:2:0` PickBoatName, `ben:731:-1:0` PageShell Action); three more reach
sh3.exe's size (TryPromote `ben:229:-1:0`, CMenuInput::Update `ben:3:-1:0`, ShowPoolRange `ben:5:-1:0`) with other facts left.
Then read the node with `c2ben.py TU FUNC SYM..` (c2col's block ledger plus the running benefit).

**A. `ben:S:2` on a node that is skipped with benefit 0 (PickBoatName, 12 raw bytes: one store scheduled early).** The registers
were already sh3.exe's through a FITTED device (item 63: `if (list) { list->m_count++; n++; } else { the same }`, +1 reference
for `list`). The device was the DIFF: i lives in memory around the calls, its re-made node (eax across the calls) pays 2 x W for
the reload behind the last call, and the reload exists once per ARM (c2 merges the arms later). Benefit 2 + 4 + 8 - 2 - 4 - 4 - 4
= 0: skipped, split, and the block-local web orders the stores differently. Without the device the benefit is 4, but `list`
(priority 6) no longer pops before i (10). What `list` needed was not a reference but R: the `Link` / count block has R = 3
(e, list, n), and with R = 4 `list` gains 12 and i loses 2. A fourth node without any code is the call result in a local:
```
sAutoList** tail = GetListTail((sAutoList**)&list->m_head);
e->Link(tail);
list->m_count++; n++;
```
MATCH, natural, the device is gone. (`slot = f(); g(slot)` is a node with two references; `g(f())` is a tree temp. The reverse
move, nesting the call, takes one node OUT of a block: DrawPlayerName needs exactly that for its GetPlayerSlot block, but there
the nested form loads the vtable first and costs ebx.)

**B. `ben:S:-1` / `pri:S:-N` on a coloured node (PageShell Action, 15 raw bytes, open).** The node is not wrong, it is early:
it must pop behind the live-range split that another node's pick causes (c2-internals.md, "A coloured node can be too early").
Bisect with `pri:S:-N` to get the threshold (here -63: below `id`'s 114), then look for a block of the node with a large R.
No form found here (the ternary as if / else stores: 2984 bytes; permuter 1,476 candidates: none).

**C. The early layout is a reverse postorder** (`c2layout.py`; c2-internals.md): every block lies in front of its successors
unless a loop back edge is involved. A DIFF whose original has a block in front of a block that jumps to it (PageAudioSettings
Message's back case) or a two-instruction block behind its own target (EvolvePlayerRank's `xor esi,esi; jmp`) cannot be
reached with gotos, labels, case order or statement order; the jump or the block was made after the layout. Do not spend
spellings on such a row before the pass that makes it is known.

**D. An all-MATCH page TU whose `??_G` sits right behind the constructor instead of in the middle** (PageCareerMenu, one
order break): the GroupComStatus device (`#define KERNEL_DEFER_OPERATORS`, `EngOperators.h` included behind the class headers:
`??_G` waits for `??3` and heads the end phase) plus an empty late inline called by the functions that follow `??_G` in sh3.exe
(ResetAlpha, Refresh, Action). FITTED, no code, line numbers kept; 8/8 and no order break.

**Apply to:** every DIFF of the tie class that has no `ben` sweep on record (the sweep costs minutes); a FITTED identical-arms
device behind a call (check the arms for `*:0` items in c2ben.py: each is a reload that costs the crossing value 2 x W).

## 181. A structural DIFF taken apart with three tools in a row (aligndiff, a `pri:` force, c2frame): callees whose bodies the TU has seen make argument loads optimizer temps; an arm sh3.exe wrote twice raises a variable's first-round priority by `2 x R` per reference; address-taken locals declared at the head of a block interfere with the whole block (frame groups); a key read back from the member it was stored to; what c2 knows about a callee (body in the TU / unexpanded inline / declaration); a local in an address-taken buffer's slot is that buffer  -- MATCH x4 (RadioReports `CRadioReports::AddContact` 0x491f70, 2204 bytes; Locations `CMineFields::AddLine` 0x50c390, 800 bytes, `CNets::Load` 0x50c6c0, 1016 bytes; scene `CSceneLoader::Answer` 0x4da190, 2536 bytes; fableS4 pass, 2026-11-15)

AddContact carried a "slot groups / registers" note and 159 aligned diff lines; it fell in three steps, each read from one tool.

**1. `mov eax, [c + 0xfc] / push eax / call IsXType` at every call where ours rotated edx / ecx / eax (159 -> 119 lines).**
c2trace shows which loads are RegForTemp picks: ours had six rotation picks in the branch, sh3.exe's cursor arithmetic allows
none (the one true pick, the `fabs` temporary, takes edx with the cursor where it stood before the branch). The loads in front
of `IsWarshipOrSubClass` (an `inline` of this TU that c2 does not expand here) were already colourer nodes in ours. So: **the
argument of a call to a function whose body the TU has seen as an inline candidate is evaluated into an optimizer temp
(a colourer node, eax), where the argument of a plain external function is a tree temp (a rotation pick).** The five unit type
predicates (`IsSubmarineType` .. `IsOrdnanceType`, SimExternalData.h's inlines, out of line in PageMuseum) get their bodies in
RadioReports.cpp: `inline bool IsSurfaceType(int type) { if (..) return true; return false; }`. c2 does not expand them in
AddContact (`static inline` is expanded and wrong). *Signature:* one register (eax) for every argument load of a run of calls
where ours rotates; verify with c2trace before spelling anything.

**2. A variable that needs a register in ONE block and loses it to another (119 -> 9).** sh3.exe keeps `type` in ebx over the
last block of the 0xc branch and reads `bearing` twice from its home; ours gave ebx to `bearing`. c2col `--splits`: `bearing`
is uncoloured in the first round and gets block webs in the FIRST region round (its web of that block: priority 32); `type`
loses its last register only when `range` takes ebp, one round later, and finds ebx gone. Both are sent to the region pass by
"a neighbour took my last register" (c2-internals.md, driver 0x107821a7), so the order is the first-round pop order of the
neighbours: `range` (66) must pop before `pos` (84). `ilpatch.py pri:16:18` (range +18) gave sh3.exe's block; +17 did not.
The first-round priority is a sum over blocks of `savings x W x R` (c2col `--blocks`: `d*:4` in a block with R = 5 is +20),
so +18 is ONE more pair of references in some block: **the sound contact's report is written per arm** (`if (IsWarshipOr
SubClass(cls)) { sprintf(.. 0x32e ..); v[..]; PostLogMessage(..); } else if (IsLandType(cls)) { the same }`, as the visual
contact's arms above it, which differ in one constant). c2 merges the two arms after colouring (item 147); the second copy's
`SIMSTR(range)` / `range - 0x321` count. *Method:* find the node that must move with `pri:` (bisect the delta), read the
needed delta as references x R of an existing block, and look for a statement the neighbouring code writes per arm.

**3. Frame groups: an address-taken local interferes with everything in its scope (9 -> MATCH).** Left were frame slots only.
`c2frame.py` prints the candidate list (weight descending; equal weights in the order the weights were REACHED in layout
order, not first reference) and the groups (a symbol joins the NEWEST group it does not interfere with). sh3.exe's slot 0x18
holds the `fabs` temporary, `op` and the radio report's `time`; ours put `time` with `type` and the temporary with `aspect`.
For `time` (weight 3, in front of the two) to open a group that both then join, it must interfere with `knots` / `course` /
`side` and not with the 0xc branch: **the radio report is a block `if ((c->m_flags & 0x40) && !(c->m_104 & 0x40)) { long
date, time; .. }` with the pair declared at its head** (an address-taken local is live over its whole scope; declared in a
block of its own at the end it interferes with nothing, at function scope with everything). The early `return`s inside the
block stay.

**4. Locations: `mov [item + 0x24], ecx / mov eax, [item + 0x20] / mov edx, ecx / shl edx, 16 / or edx, eax / mov eax, edx`
(AddLine 48 lines, CNets::Load 37).** The key is computed right behind the two grid stores and stored to the member, and the
map pair reads the member again: `item->m_gridX = ..; gy = ..;` (the existing indirect store) `item->m_key = LOC_GRID_KEY(
item->m_gridX, item->m_gridY); item->m_x = x; ..; insert(value_type(item->m_key, item));` -- CMineFields::Load's MATCH form.
With `int key = ..; item->m_key = key; insert(value_type(key, ..))` behind the coordinate stores the reload of gridY is not
forwarded and the key has one register. CNets::Load needed one more fact, a frame one: `ux` / `uz` are ONE pair of variables
for both kinds of segment (declared once per unit): their weights add up (18 against x0 / z0's 10) and they take the two
lowest double slots, as in sh3.exe; two block-scope pairs weigh 9 each.

**5. What c2 knows about a callee (DrawAttackView 0x4a7190, 219 -> 151 aligned lines applied; with WrapAngle out of the
TU the function is identical up to 0x551 and 1691 of 3354 bytes differ positionally, for 2465; still DIFF).** Three levels, each with its own signature at the call site:
* *Body anywhere in the TU, plain function* (in front of the caller or behind it: the same code): c2 uses the COMPILED
  callee. A scratch register survives the call (`mov ecx, [angle] / push ecx / call / .. / push ecx / call`), the first
  call's result stays on the x87 stack across the second call (`fcompp`), a store that the callee cannot read is deleted,
  and the argument is forwarded (`push ecx / fstp [esp]`).
* *`inline`, not expanded* (pick-any COMDAT: the linker may take another object's copy): only what the IL says. Loads are
  shared across the call but in a CALLEE-SAVED register (`mov esi, [angle] / push esi / call / push esi / call`), the first
  result is spilled (`fstp [d] / .. / fcomp [d]`), and the argument loads are optimizer temps (step 1).
* *Declaration only* (the body is another object's): a store in front of the call is kept and the argument is read back
  from memory (`fstp [angle] / mov eax, [angle] / push eax`), memory is reloaded behind the call.
  sh3.exe shows the third form for `WrapAngle` 0x4a3530 and the second for `AngleDiff` 0x4a3570, so NavMap.cpp's first
  two functions (`MakeMapQuad` 0x4a31d0, `WrapAngle`) belong to another object and `AngleDiff` is an inline that NavMap's
  object emits first (in place: no order break). `AngleDiff` is `inline` now; the move of the two functions needs a layout
  piece and is left to the link level (measured on a scratch copy without them: the function is identical up to 0x206 and
  70 lines remain). `__declspec(noinline)`, `#pragma auto_inline(off)`, `extern "C"` and a definition behind the caller
  do not hide a body.
* The other levers of the function, all read from one hunk each: (a) vectors are set through a by-value setter
  `SetVec3(float *v, float x, float y, float z)`: the arguments are evaluated right to left (z first; a y that is a plain
  member copy goes through an integer register) and stored 0, 1, 2 -- where sh3.exe stores the sine first and scales it
  BEHIND the cosine call the source has the hand-written `float s = sin; v[0] = cos * 100; v[2] = s * 100` instead;
  (b) the base register of a loop over an array of structs is decided by the loop variable: `for (..; cur++) { prev = cur
  - 1;` gives sh3.exe's `[esi - 8]` .. `[esi + 0x6c]` (base `&prev->end[2]`, the source of the `Copy3(cur->start, prev->
  end)` in front), `prev++` with `cur = prev + 1` another base; (c) `float c = obj->Get(); c = -(c * K);` issues the next
  statement's load in front of the `fmul` (the one-statement form behind it); (d) `float d = f(a); if (d > f(b))` keeps
  the calls in source order, `if (f(b) < d)` swaps them when the callee is known as an inline; (e) `(float)fabs(x)` in
  the expression is evaluated in front of a virtual call, `fabsf(x)` (by-value parameter) behind it; (f) a member read in
  place (`p->q->local.t[0]`, `.t[2]`) where a `float *` local materialises the pointer (`add eax, 0x5c`); (g) an explicit
  `(float)(..)` on BOTH arms of an if / else that sets one float is a narrowing node in front of the statement behind
  the join (`len *= 0.1f`): the next statement's integer load is issued in front of the `fmul` (as in (c): an x87 copy
  node, item 155, delays the x87 instruction by one slot).
* Left with WrapAngle out of the TU: x87 variables that sh3.exe pops at their kill point instead of consuming them at the
  last use (`fld [turn] / fadd st(1) / fstp [a1] / fstp st(0)`; `fld [s1] / fmul st(2)` .. `fstp st(0)`), the vtable load
  of `GetLegLength()` behind the vector stores (ours hoists it over them: sh3.exe's stores are ambiguous for the scheduler,
  ours exact), and four more commutative operand orders (item 148's keys: tracks[1].sign, `turn * sign`, `sign * radius`,
  the spread transform), which move with every temp that is added in front of them and are to be tuned last.

**6. CSceneLoader::Answer 0x4da190 (2536 bytes, MATCH; scene.cpp 47/47): seven single facts, each read from one hunk.**
(a) The sector box through `SetVector(sector->bmin, ..)` / `SetVector(sector->bmax, ..)`: the setter's stores keep their
order edges (bmin[1] in front of the second cached constant). (b) below. (c) No pointer local for a member used twice
behind a call (`if (!g_tri->geometry->_unk_0x9c) g_tri->geometry->CreateDrawList(..)`: the object in eax, the geometry in
ecx; with `sGeometry *geom` both loads take ecx; item 179.6). (d) **A local that sh3.exe keeps in memory across a call and
that sits in the frame slot of an address-taken buffer IS that buffer**: `int before = allocsize; .. if (before ==
allocsize)` has `before` in esi; `volatile` reproduces sh3.exe's loads but not the slot; `ilpatch ben:29:-1` (the node
uncoloured) leaves one rotation step and the slot. sh3.exe's slot [esp + 0x14] is the id buffer of the object and
material cases: one function-scope `unsigned int id[2]`, and the controller case writes `id[0] = allocsize` (an escaping
array is a memory variable for c1: the reads are tree temps, the slot is shared). (e) `if (type < 8) { char *data =
Chunk(); if (data[..]) {..} }` for `jae` in front of the load (`char *data` in front of `if (type < 8 && ..)` hoists the
load between `cmp` and `jae`). (f) `GlobalFind((unsigned int *)_unk_0x2010)`: the member itself is a tree temp (a
rotation pick), the same value through the inline accessor `Chunk()` a colourer node in eax (read from `c2il.py`: `v662
= eax` against a `t` line). (g) Four early exits that jump to the LAST epilogue copy where ours jumped to the one behind
"Owner not found": which arm has its own `return ret` -- the search loop only breaks, `if (!o) { log; AddLoadError();
return ret; }` returns on its own and the clone message runs into the common return. Read from the four `jcc rel32`
fields that were the only differing bytes (compare the object with the image outside relocations).

(b) `mov cl, [p + 8] / .. mov dl, [p + 8] .. / or cl, 8 / mov [flag], dl / mov [p + 8], cl` where ours has `or byte [p +
8], 8` behind the flag store. Two facts: the
flag is a `static` of the TU (a store to a global whose address cannot escape has no scheduler edge to a load through a
pointer, so the `|=`'s load is issued first and the split instruction is not fused back, item 175), and the byte is read
through the asserting accessor at each use (`flag = !(Chunk()[8] & 8); Chunk()[8] |= 8;`; with a `char *h` local and a
static flag the optimizer shares the two loads: `mov dl, al`). A global that only one TU uses and that no object defines
is a `static` candidate (scene_decls.h listed it as `extern`).

**Apply to:** a run of predicate calls with one argument register (1); "X in a callee-saved register in sh3.exe, Y in ours" in
ONE block with both values in memory elsewhere (2: `pri:` bisect, then count references); a frame diff where two block-scope
temporaries share a slot with a variable of another branch (3: c2frame, ask which symbol must OPEN the group).

## 182. A block that lies in FRONT of the block that jumps to it (or a loop with `jmp head` and no padding) is code the source has TWICE: c2 merges the copies late, branches included; a wrong save BLOCK is the save-placement pass (`c2save.py`, `use:`)  -- SOLVED: PageAudioSettings Message 0x454050 (natural), MapRuler OnClick 0x4aa800 (FITTED, pinned) / MEASURED: OnEvent, EvolvePlayerRank (fableX4 pass)

**Symptom.** sh3.exe ends one arm with `jmp L` (plus a `je L` for an earlier exit of the arm) where L is the first instruction
of code that lies EARLIER in the function, and no loop is involved; or a loop whose back jump is a plain `jmp head` while the
head has no alignment padding. Our source reaches that code with a `goto`, a fall-through or a loop and gets the target laid
out BEHIND the jump (the early layout is a reverse postorder, item 180) or gets a rotated, padded loop.

**Mechanism (c2-internals.md "Save placement, traced; late merging of duplicated code").** The identical-tail merge of item 147
runs behind register allocation and merges whole duplicated regions, blocks that end in a conditional jump included, when the
two copies have the same successors and the same jump sense. The copy that is merged away leaves `jmp` / `jcc` to the first
instruction of the surviving copy, wherever that lies. So the layout of such a function is the layout of the source WITH BOTH
COPIES, and the jump is made afterwards.

**PageAudioSettings Message 0x454050 (896 bytes; was 888, exact 190 / 251).** The apply case ended in `goto back;`. Now the
back code stands in both cases, each as `if (g_gameMode == 1 || g_gameMode == 7) { Open(0x5000000, 0.1f); break; }
Open(0x6c000000, 0.1f); break;`. Measured over the 16 combinations of four spellings per copy: the early-exit form in both
copies is MATCH (the first copy keeps its code, with the condition inverted too); `if / else` in the second copy 908 bytes
(the two `Open` blocks merge crosswise, both tests stay); `if / else` in the first copy and the early exit in the second
900 bytes (the first copy becomes the `jmp`). A `__forceinline` helper for the back code gives 908 in both of its spellings;
a recursive `return Message(msg, 0x6d00001c, p)` has sh3.exe's layout with a virtual call at the end (916). Natural source,
no device.

**MapRuler OnClick 0x4aa800 (86 bytes; was 91).** sh3.exe: `head: mov esi,[ecx+4]; test; je out; cmp; je out; cmp; je out;
mov ecx,[esi+4]; jmp head`, head unpadded. c2 rotates every `while` / `for` / `do` spelling (it copies the first header block
to the bottom with the sense flipped: 91 bytes); a `goto top` loop is unrotated but padded and threads the exit (item 6); a
flag loop `while (more) { if (C) a = b->next; else more = false; }` is unrotated, unthreaded and still PADDED (93 bytes, every
instruction equal). The padding goes only when c2 knows no loop at that address: the first step written out in front of the
flag loop (`if (C) { a = b->next; bool more = true; while (more) { .. } }`) gives two unflipped copies of the test, the late
merge folds the loop into the first step and the loop head that carried the padding no longer exists. MATCH, FITTED (the
spelling is not believable source; listed in pinned_matches). 21 loop forms and two `#pragma optimize` trials measured, table in diff_classes.md.

**The same reading on the save side (`c2save.py`, the `use:` force).** A `push` / `pop` of a callee-saved register in another
BLOCK than sh3.exe's is decided by the save-placement pass 0x107952ef, which runs before the late merge. PageEffects OnEvent
0x46c160: `use:10:esi` is MATCH: sh3.exe's compile had esi needed in the `ev->m_44` block without an instruction naming it,
which the pass produces only for several save points (common dominator), i.e. a block on the false edges of the m_44 /
parent tests that needed esi when the pass ran and is gone in the listing. Forms measured with the trace (a `return false`
inside `if (o)` makes a separate join block with ebx / ebp forced into it, esi still gets its own restore block because the
block laid out in front of the join is one of esi's restore blocks; `else return false`: 125 raw): none.

**gameinfo EvolvePlayerRank 0x4e3290 (254 bytes, ours 252).** The `xor esi,esi; jmp` block behind its target is the else arm
of a test that was threaded into `if (inCareer)`: ternary / ternary / if puts the merged else arm at exactly that address,
but threads the first ternary too (246). sh3.exe has the first ternary unthreaded; in our IL that needs a live statement
between it and the next test, and every candidate either leaves code there (`patrol = 0`, 252) or dies and lets the ternary
thread (flags, dead inits, casts, duplicated arms: 33 forms, 246 or larger). Open.

**Apply to:** (1) a DIFF with a FITTED or natural `goto` into shared code whose target sh3.exe lays out earlier: write the
shared code out at both places, both copies in the same early-exit spelling, and look at which copy survives; (2) "sh3.exe's
loop is unrotated and unpadded": a hand-written first iteration in front of the loop; (3) a save / restore in the wrong block:
`c2save.py` first, then `use:B:REG` to name the block that must need the register. Candidates seen, not in this pass's scope:
scene `CSceneLoader::Answer` 0x4da190 (`goto obj_done`, "the failure path jumps back": the plain duplicate was measured,
2536 bytes, not it), CRadioMessageList::Load 0x4c8940 (`goto next` / `goto found`), Sensors Detect 0x518700 (`goto aspectOk`
/ `bearingOk`), PageBarracks 0x42f3e0 (ten gotos).

## 183. Was the object a PCH user? Three independent readings (import order, selectany data, where the PCH leaves stand); the release point counts function bodies; data ranges from zero-initialised definitions and the 64-byte alignment rule  -- APPLIED: PageComMain (55/55, order 0, -16 phantoms), gameinfo / PageBarracks / MapGrid / menucontrols data (fableL3 pass, 2026-11-15)

No function changed status in this item; it is about what an object contains besides its matched functions. Supersedes item
110's note that PageComMain is not a PCH user, the bullet "A /Yu PCH also drops the TU's unused header inlines .." (true, and
it was the evidence *for* the PCH: the IAT cannot take those references) and the PageComMain paragraphs of items 127 / 128 (the
line-85 device is gone).

**A. PCH user or not** (cl-emission-order.md "The PCH release point is a merge by function count ..").
1. *Import order.* A /Yu object's undefined import symbols are numbered when emitted code first uses them, a plain compile's
   when the header text first mentions them. Compare the object's `__imp_` sequence per DLL with the original's load sequence
   (`fullarray_iat.original_sequence()`): PageComMain's `memmove, _strnicmp, _strlwr, strtol, free, malloc` is the /Yu order.
2. *Selectany data.* A /Yu object emits no `__declspec(selectany)` object of its PCH (nor its initializer or anything it
   reaches) unless the TU's code names it. Extra `.CRT$XCU` entries, `.data` / `.bss` surplus and imports that only discarded
   code references (phantoms the IAT model cannot take: test by inserting them into `original_sequence()` and sorting) are
   the signature of a header that was precompiled in the original and is included directly in ours.
3. *Leaves between the first functions.* PCH inlines alternating with the TU's first functions mean a small count of function
   bodies in front of them in the PCH and a matching count on the TU side: tune with whole headers (one system header in
   front of the PCH's first header shifts every release; a header included between two functions of the TU releases the
   leaves that are due there), never with dummy functions. Only function bodies count (inline, static inline, in-class
   members, the TU's own functions); declarations, types, variables and body size do not.
4. Keep the phantom count the IAT needs with one dead function when the PCH removes the natural carriers, and say so (FITTED:
   the model fixes the number per DLL run, not the names or the object).

**B. Data ranges** (cl-data-order.md "Alignment").
1. A piece's trailing `.data` / `.bss` that the layout gives to its last member belongs to the *next* objects in link order
   when those have no range of their own: order the known globals by address and read the owners off the object order.
2. Define a range's globals as zero-initialised definitions in address order (cl keeps that order); verify on a scratch copy
   that every symbol's offset equals its address delta, that initialised data equals the image, and that every code COMDAT is
   byte-identical (name the scratch file like the real one: `__FILE__` literals).
3. Read the alignment: every object of 64 bytes or more is 8-aligned. Padding where it is due confirms separate objects; no
   padding where it would be due means one array (declared bounds too small) or members of one struct; an object of 64 bytes
   or more at an odd multiple of 4 is a struct member.
4. Other files' "globals" that fall inside such an object are views: list them, do not define them.
5. `constcheck` used to flag a biased base (`table[i - k]`) on a table the TU defines; fixed in this pass.

## 184. Three facts that leave no instruction: a `return` of its own makes a return block (save placement sees it, the late merge removes it); a test that c2 cannot unify with its neighbour stays unthreaded; lookups written out per arm, in the order that gives the copies equal registers. Plus a scheduler force (`sch:`)  -- MATCH x3 (PageEffects `CPageEffects::OnEvent` 0x46c160, 395 bytes; gameinfo `CGameInfo::EvolvePlayerRank` 0x4e3290, 254 bytes; MisUnitsConfig `CMisUnitsConfig::GetUnitTexture` 0x4b9260, 910 bytes) / MEASURED (Gauss, SelectAttackTarget, CRadioMessageList::Load; fableX5 pass, 2026-11-15)

**A. `push reg` one block early = a block that needed the register and is gone (OnEvent 0x46c160, raw 17 -> MATCH).**
fableX4's `use:10:esi` said: esi was needed in the `ev->m_44` block although no instruction there names it, which the save
pass only produces by forcing (several save points -> their common dominator). The block that supplies the second save point
is a RETURN BLOCK OF ITS OWN on the false edges: with `return false;` at the end of the `if (o) { .. }` body the three false
edges (`m_44`, `parent`, `e`) get a join J that is not the function's common return, and with a second `return false;` behind
the `m_138->Message(..)` call the block laid out in front of J no longer falls into it. Then esi's restore list is not
"flagged" (c2-internals.md, 0x107ab5c9: F is set when the block in front of the join is one of the register's restore
blocks), esi is forced into J, J's predecessors give two more save points and the dominator of all three is the `m_44`
block. The late identical-tail merge then folds the return blocks into the two epilogue copies the listing shows. Measured
on 10 placements (then-end / `if (o)`-end / after the call / inside `level != 0`): only the pair `{ Message(..); return
false; }` + `return false;` at the end of `if (o)` is MATCH; `return` at the end of the then-branch plus the `if (o)` one
gives 376 bytes, one alone 17 or 125 raw. Seven forms that change only how `e` is computed (init + if, ternary, if / else,
inverted, three inline helpers, a float helper returning the level) compile to the same bytes: the optimizer removes every
block that has no `return`. FITTED (two redundant returns, commented at the site).
*Signature:* a `push` / `pop` of a callee-saved register in another block, and more epilogue copies in sh3.exe than our
source has `return`s that differ. *Method:* `c2save.py` (which block is the join, is the list flagged), then put `return`s
where a new join would make the restore list unflagged.

**B. Two tests of one variable in a row, the first not threaded (EvolvePlayerRank 0x4e3290, 252 -> MATCH 254).** fableX2..X4
looked for "a live statement between the ternary and the next test" (55 forms). It is the CONDITION: `(inCareer > 0) ?
m_curCareer : 0` gave all 73 instructions with `jbe` for `je` (c2 does not unify `>` with `!= 0`), and an explicit mask
that is a no-op on the zero-extended bool gives `test bl, bl / je` and stays apart: `(inCareer & 0xffff) ? m_curCareer :
0`, with `patrol = inCareer ? m_curPatrol - 1 : 0; if (inCareer) CheckIndex(..)` behind it (those two thread into each
other and their else arm lands out of line, as fableX4 measured). Also MATCH: `& 0xffffff`, `& 0x1ff`, `(.. & 0xffff) != 0`.
Threaded like the plain test (246 bytes): every cast (`(unsigned short)`, `(short)`, `(char)`, `(wchar_t)`, `(int)`), `!!`,
`!= 0`, `0 != x`, `| 0`, `* 1`, `+x`, `^ false`, `& 0xff`, `& -1`, a copy in a second variable of any integer type, inline
helpers with `int` / `char` / `short` parameters, `switch`. `== true`, `>= 1`, `& 1`, `& 0x7f` change the instruction.
FITTED (the mask has no effect; what sh3.exe's source had there is not known, a flag mask on a byte parameter would do).
*Signature:* `test r, r / jcc` twice in a row on one register with the first arm's join in between. *Method:* try a
comparison c2 cannot canonicalise before looking for statements.

**C. Jumps BACK into an earlier `call` sequence, pushes in front of the branch (GetUnitTexture 0x4b9260, 908 -> MATCH 910).**
sh3.exe: `test al, al / push esi / push edi / je <FindUnitEquipment code of the SNK arm>` in the non-commander arm and `jne
<FindUnitSensor code> / jmp <FindUnitEquipment code>` behind the commander's ini lookup: the sensor / equipment lookups stand
in BOTH arms of `if (!unit->m_nCommander)` (ours had them once, behind the if). Item 182's rule alone gave 943 bytes: the
copies merge only as far as their instructions are equal, registers included, and the register of the `g_pSim` load is a
rotation pick, i.e. it depends on the ORDER of the two lookups in each arm. `if (!sensor) { equipment; return } sensor;
return` in both arms (equipment first) gives ecx for every equipment copy and edx for the sensor copies: all four merge up
to the pushes, the common pushes are hoisted in front of the branch, and the SNK arm's block becomes push-first because the
merge has split it behind the pushes (the scheduler works per block). 16 order / `else` combinations measured: the four
with equipment first in both arms are MATCH, sensor first in the first arm 943..947, in the second 936. The FLS arm's FITTED
own `return` is no longer needed (removed): natural source.
*Signature:* `jmp` / `jcc` to an EARLIER call sequence, `push` of the arguments in front of a conditional jump. *Method:*
write the code out in each arm (item 182), then permute the order of the copies inside the arms until the merged copies
have the same rotation registers.

**D. The scheduler force.** `ilpatch.py .. sch:R:ORD:DELTA` adds DELTA to the priority of DAG node #ORD of scheduling region
R at the cycle loop's entry (0x107b5338; R and #ORD as `c2sched.py --nodes` prints them, the REGION line carries `[R<n>]`
now); `schsweep.py TU ADDR` tries +-300000 on every node. Gauss 0x504800: `sch:2:26:2000` (the `pop esi`) or
`sch:2:10:-2000` (the op-269 copy of fastcos's result into `c`) is MATCH: in cycle 11 the integer unit must go to the pop,
i.e. that copy node must be absent or not ready; `r * fastcos(..)` in one expression (8 forms) changes the evaluation order
(126..139 bytes), `const float c` is identical. SelectAttackTarget 0x4c4490: no single force helps (310 candidates); the
c2sched trace shows why: the vptr store and the last member store of the `CEarthCoords` copy have dependence edges to the
`[handler + 0x84]` load (every store has one to every later load), so they must issue before it; sh3.exe's order (load, `push
esi`, `push eax`, the two stores, call) is exactly what the same priorities give WITHOUT those two edges, i.e. with the load
in front of the two stores in IL order. A `sim` local in front of the copy does that (stores behind the pushes) but moves the
loads (raw 30). Open.

**E. CRadioMessageList::Load 0x4c8940 (1167 -> 1201 of 1232, structural).** The insert loop (`mov ecx, [eax + 0x14] / mov
esi, [ebx + 0x14] / cmp / mov edx, [eax + 0x18]`, k and the cached size in memory) is the comparison with the fields read in
pairs: `NotBefore(e, m)` now starts `int y = e->m_nYear, mo = e->m_nMonth;` and reads `int md = m->m_nDay, d = e->m_nDay, mh
= m->m_nHour, h = e->m_nHour;` behind the month test (header; Seek keeps its written-out form). A by-value form `NotBefore(e,
year, month, day, hour, minute)` serves Seek as well (MATCH there) but hoists `m->m_nYear` out of the loop here: an
assignment to an inline's parameter is loop-invariant code, an operand of a compare is not. Not a recipe-182 case (no jump to
an earlier block besides the loop latch). Left: sh3.exe keeps the cached 0 (edi) and the vtable address (esi) alive over the
whole loop and fp in eax from the latch to `fgets`; `ben:0:2:3` (the zero's fourth web coloured) is the best single force
(1219 bytes), a second force on top reaches 1229..1235: several decisions.

**Apply to:** save / restore in another block with spare epilogue copies (A); `test r, r` twice in a row (B); DIFFs with the
same call sequence at the end of two arms where sh3.exe jumps backwards (C): UpdateAirStrikes, ComputeHorizon and the page
`Message` functions were not checked for it in this pass.

## 185. An object's data read back from the image: function statics behind the plain section, initialiser strings at the head of `.rdata`, a header's static const table, a dynamic initialiser folded from a file static; views bound to the defining object  -- APPLIED: scene / gameinfo / Game / Terrain / MapGrid / PageEffects / PageBackground data, 14 views; MATCH x2 (PageEffects `_$E1` 0x51b2c0, `_$E2` 0x51c8b0); PageAudioSettings order 1 -> 0 (fableL4 pass, 2026-11-15)

No game function changed its bytes in this item (the two new MATCHes are the initializer and atexit thunk of a global that was
missing). Rules and measurements: cl-data-order.md "Reading an object's data back from the image". The recipe:

1. **Lay the object's range out by address and look at what kind of thing each piece must be.** In section-table order an
   object contributes: the string literals of its namespace-scope initialisers (last definition first), its plain `.rdata`
   (const objects in definition order), then per emitted function its literals and vftables; plain `.data` (definition order),
   then the COMDAT `.data` of function statics in function order; plain `.bss` (uninitialised by hash walk, zero-initialised in
   definition order, dynamic objects), then the COMDAT `.bss` of function statics.
2. **Anything behind a function static is a function static** (or the next object's). scene.cpp: three "globals" each
   became statics of the one function that uses them (`static T s_x;` on an existing line of the function, uses renamed);
   every function byte-identical, and the three layouts (`.data`, `.bss`, the string order in `.rdata`) came out as the image's
   at once. Do this even inside a function that is not MATCH yet: a declaration moves no code.
3. **A table the image has twice** (once per object, the second copy unreferenced) is a `static const` of a header, with an
   inline next to it that names it: give it a header of its own when not every includer of the obvious header has a copy
   (game/TerHeights.h: TerUtils.obj and Terrain.obj have the heights table, TerrainMaps.obj and Env.obj do not).
4. **Initialised data nothing references, in front of an object that lies behind its file's static data**: make it `static`
   and write the later object's initialiser in terms of it, in front of the other folded initialiser's definition
   (MapGrid: `static double g_grid53cfb0[7]`, `double g_gridRowTop[11] = { g_grid53cfb0[6], .. }` in front of `g_MapGrid`).
5. **An object with a constructor that nothing uses** shows only as a `.CRT$XCU` entry, a `.text$yc` / `.text$yd` pair and
   a hole in `.bss`: read the initializer's pushes (PageEffects: `sMaterial g_fadeMaterial(0xffff0050, 0, 0.0f, ..)`,
   annotate both thunks).
6. **Views.** A name another TU uses for a piece of an object that now exists is bound to the object: use the element
   directly in MATCH functions (`g_gaugeRecord[9]`), else a `#define` at the declaration (`#define g_546da8
   g_SlotsUZO14[8].dummy`, `#define g_daysAtBase (*(int *)&g_5f5fc8)` with an incomplete struct declaration,
   `((char (*)[5][0x100])((char *)g_BoatNames + 6))`). Symbol + constant folds to the same address: every user kept its
   bytes (sh3match per TU). A second object of the same view type needs a same-named stand-in struct of the right size.
7. **Define a plain section completely or not at all** (sh3match's intra-section check turns users of a misplaced static
   DIFF); `extern const` keeps a const cl would drop while its user still spells a literal (Game.cpp, FITTED until
   LoadMenus uses the names).
8. **Emission order with a PCH of the TU's own first include** (item 110 / 183 again, PageAudioSettings): when the page
   PCH's leaves are released in front of the TU's first function nothing is deferred; `/Yc` of the TU's first header
   puts `??_G` at the head of the end phase, and the functions sh3.exe has behind it need a PCH inline each: here the
   float overloads of math.h (`pow(10.0f, x)` for `(float)pow(10.0, (double)x)`: same code, but an inline of the PCH) and,
   for a function with no inline at all, a TU inline defined behind it (FITTED). A helper that would be natural
   (`g_gameMode == 1 || g_gameMode == 7` as an inline) changed the user's bytes; a plain accessor did not.

## 186. Which object a function is in, read from `.rdata`: a COMDAT constant lies behind its object's plain `.rdata`; a named constant whose only use is folded stays in the plain section; a constant between two functions' literals belongs to a function between them  -- APPLIED: Menu/MapQuad.cpp (new TU, 2/2 MATCH; NavMap 85/88 unchanged, DrawAttackView 2466 -> 1691 differing bytes) / MEASURED: RadioReports as a /Yu object (fableL5 pass, 2026-11-16)

No function changed status in this item. It is the link-level check of item 181's "declaration only" reading (sh3.exe's
DrawAttackView 0x4a7190 was compiled without `WrapAngle`'s body).

1. **Moving a function to another object moves its first-defined constants.** Every object that references a floating
   constant defines the `__real@` COMDAT; the linker keeps the first definition in link order, at that object's place in
   `.rdata`. `WrapAngle` 0x4a3530 is the only user of -pi (0x528fcc, the only copy in the image), so 0x528fcc lies in the
   `.rdata` of the object that holds `WrapAngle`.
2. **Inside one object the plain `.rdata` (namespace-scope constants, definition order) stands in front of every COMDAT
   constant and literal.** The bytes in front of 0x528fcc are the five map colours 0x528f78 (read by NavMap's GetSideColor /
   GetUnitColor / DrawUnits) and a float 14.377 at 0x528fc8 that nothing references. With `WrapAngle` in an object of its own
   in front of NavMap.obj and the colours `static const` in NavMap.cpp, the link from source has -pi in front of the
   colours. So either the body is in NavMap's TU after all, or the colours are that front object's. Seven in-TU forms
   (plain, block-scope declaration, namespace + using, `static`, a call through a const function pointer, an
   `optimize` pragma pair in front, the definition at the end of the file) all give DrawAttackView the "compiled callee"
   code, as do item 181's four. The front object therefore owns the colours: external constants defined in
   Menu/MapQuad.cpp, declared in NavMap.cpp (every NavMap function byte-identical: a `static const` struct is read from
   memory either way). The object's `.rdata` is the image's 0x528f78-0x528fd0.
3. **A `static const float` whose only use the front end folds is still emitted** (plain `.rdata`, unreferenced):
   `static const float k = 14.377f;` with `x * (k * 0.5f)` compiles to the code of `x * 7.1885f` and leaves 14.377 in the
   object. 0x528fc8 is twice the 7.1885f of `CMapView::UpdateLayers` (0x529388), which is how such a constant gets into an
   image unreferenced; here the object order puts it in front of -pi, so it is defined in MapQuad.cpp as an external
   constant (FITTED: its name and user are not known; a header constant the front object also "used" would do it).
4. **Leads this reading leaves (not applied; function bodies of other agents):** 0x528f68 / 0x528f70 (3.0f and
   0.0872665f, each followed by four zero bytes, no reference) lie between Dials.obj's last literal and the colours: the
   head of the same plain section or UnitPicker.obj's (which has none from source). 120000.0f at 0x528fe8, between
   DrawSymbol's literal and the 1 / 120000 of DrawCoarseGrid (0x528fec), is referenced only by UpdateLayers: a function
   between 0x4a3eb0 and 0x4a4ef0 created the constant and lost the use (`x / 120000.0f` compiles to the multiplication
   without emitting it: not that form).
5. **A promotion candidate is not promotable because it is clean.** MapQuad.obj passes fullcheck and has the image's
   `.text` / `.rdata`; as a full member of the default relink it flips 9 of the 13 fold groups (two more nodes, `??2` /
   `??3` of Kernel.h, in the ICF array: fableC4's race). Measure with `run_members.py OUT <member>` before adding a member.

RadioReports (cl-emission-order.md, "RadioReports.obj read as a /Yu object"): `CEarthCoords::AngleTo` 0x4909c0 belongs to
the contiguous on-demand group of CTypeID / CEarthCoords inline members, i.e. it is an in-class inline of the header; a
template member that a PCH inline requested is released between the TU's functions like a PCH inline (sh3.exe's `resize`
in the middle, `push_back` in the end block); one item leaves per TU function. Not reproduced: the TVector constructor in
front of the class group.

## 187. Integer loads in FRONT of an int -> float fix-up branch that sh3.exe has BEHIND it: the conversion was a statement c2 could not forward (a double local holding the float value); a hunk that crosses a block is not a scheduler row; the 81-node cut as a constraint  -- MATCH x1 (SunHalo `CSunHalo::Update` 0x503ce0, 848 bytes) / MEASURED (AddBitmap, Gauss, ResetPatrolState, SelectAttackTarget, PageTransfer Message; fableX6 pass, 2026-11-16)

**A. SunHalo Update 0x503ce0 (raw 21 -> MATCH).** `m_intensity = cur + (n * m_sun->geometry->materials[0]->alpha - cur) * 0.2f`
with `float n = pixels * (1.0f / 3072.0f)` (pixels unsigned). sh3.exe: `fld cur / mov [tmp], eax / fild / jge / fadd [2^32
float]`, then IN THE JOIN BLOCK the four loads of the material chain (eax, edx, eax, edx: eax is free again) and `fmul [k] /
fmul [edx + 0x38]`. Ours had the four loads in front of the `mov [tmp], eax` (all in edx, eax still holds the count). Cause:
c2 forwards the single-use `n` into the product; the statement's address temps are linearised first, the forwarded
conversion (which makes the branch at lowering) lands behind them. Every float spelling is forwarded (two statements, `n *=
k`, a second float local, an inline helper, `(float)(double)pixels`, operand orders, a material local: 21 raw each).
Not forwarded: a DOUBLE local between the conversion and the product.
* `double n = pixels; float f = (float)n * k;` -> everything right but `fadd qword [2^32]` (the conversion is to double: raw 1).
* `double n = (float)pixels; float f = (float)n * k;` -> MATCH: the conversion is to float (sh3.exe's `fadd dword
  [0x4f800000]`), the double variable stops the forwarding, `(float)n * k` keeps the float constant.
* `float n = (float)pixels; double d = n; float f = (float)d * k;` -> MATCH too. `(float)(double)n` in one expression is
  folded (21 raw); `double n = (float)pixels` used directly in the big expression: 25 raw.
FITTED in the source (the double local is a device as far as we know; a helper with a double parameter was measured and is
forwarded like a float).
*Signature:* integer loads (a pointer chain) in the block in front of `fild / jge / fadd [2^32]`, in one scratch register,
where sh3.exe has them behind the join with rotating registers. *Method:* a double local for the converted value, the
float cast on the conversion if the fix-up constant is the float 2^32.

**B. Check the block before sweeping the scheduler.** `schsweep.py` on SunHalo gave 21 -> 17 -> 13 and never 0: its forces
reorder nodes inside one region, and the hunk was four loads in another block (IL order, not a priority). On AddBitmap (530
forces) and UpdateNormals (734) it found no line and one line (58 -> 54): neither is a single scheduling decision.

**C. AddBitmap 0x4a5a10: the 81-node cut is a second constraint.** The mask block has 90 IL nodes; the scheduler cuts it
behind the 81st (crop[3][0]'s `fadd`), and the tail (`mov edx, eax / fstp / mov eax, [..] / fstp st(0)`, three stores) is
already sh3.exe's. The open hunk (crop[0][3]'s `fadd` two integer stores early, its `fstp` late) is fixed by one more op-269
node at crop[0][3] and one at crop[1][1] (a double local and a float local: heights change, the x87 backlog rule lets the
`fadd` issue on time) but the two extra nodes move the cut and break the tail (raw 19, was 24). Forms that take two nodes
out of crop[2][2] / crop[3][0] lose the `fchs` (c1 rewrites `-a + b`; an inline `NegF(a) + b` is rewritten too; only the
float local keeps `fchs / fadd`). About 260 forms, none. Count the op-269 nodes per expression (`c2sched.py --nodes`: one
behind a float `fsub` that feeds a `fdiv`, one behind a `fdiv` that feeds a negation or a local, one per local) before
choosing spellings for such a block.

**D. Verdicts that are exact and still open.**
* ResetPatrolState 0x4e10e0: `cur:544:eax` is MATCH (399 / 399). One invisible rotation pick between the first memset's
  zero temp (eax) and the m_reported fill's (ours ecx; with the cursor at edx it wraps past `this` to eax). c2 normalises
  every loop / memset spelling of the three fills to the same two picks (26 forms); a real `memset(m, 0, 6)` picks its
  `lea` BEHIND the zero. The old three differences (xor position, `xor ecx, ecx`, the unpadded outer head: a 12-byte gap is
  not padded) all follow from that pick.
* Gauss 0x504800: 47 more forms; the copy of fastcos's result into `c` depends only on the call (ready in cycle 9 wherever
  the statement stands); it would be late only as a copy that reads st(1) behind the `fxch`.
* SelectAttackTarget 0x4c4490: needed IL order = the copy constructor's vptr store and last member store behind the next
  statement's two loads, its other loads and stores in front; by-value parameters of the inline in either order: raw 87..116.
* PageTransfer Message 0x4664f0 has recipe 182's signature (seven jumps back to the `MenuGroup::Message` tail behind case
  0xaaaa0005). A `return MenuGroup::Message(msg, id, p)` at the end of case 0xaaaa0004 gives sh3.exe's entry (msg esi, id
  ebp) and the tail's place, 1645 of 1656 bytes, but c2 folds msg to the case constant in that copy, so it does not merge.

**Apply to:** DIFFs with a pointer chain in front of an unsigned / int conversion (A); any "scheduler" row: look at the
block boundaries and the region size first (B, C).

## 188. An early `return` in an inlined helper is one more edge into the join behind the call: a region web that crosses the helper pays one more reload and drops to benefit 0; the identical first instruction of both arms is hoisted late; an unused label cuts x87 store forwarding  -- MATCH x1 (gameinfo `CGameInfo::CheckDamageStatus` 0x4f91d0, 1506 bytes) / MEASURED (Serialize 0x4fb440, DrawAttackView, CNetChat::Action, UpdateScroll, ReadData; fableS5 pass, 2026-11-16)

**A. CheckDamageStatus 0x4f91d0 (1515 -> 1506 bytes, MATCH; natural).** sh3.exe reads `this` from its home at every use
behind the first watch report (`mov ecx, [this]` for QueueMessage, `mov eax, [this]` in front of the `nWorse` branch) and
makes the second report's flag pointer again by `lea` (with a dead `add eax, K` at its definition); ours kept `this` in esi
from the first QueueMessage on and gave the flag pointer a frame slot. Read with three runs:
* `ilpatch.py --col`: the tail of `this` is one region web (`n16 #1`, 3 references, benefit 2 = 3 uses x 2 - the opening
  reload 2 - ONE edge reload 2: the four early exits of the first report reach the join through one label).
* `ben:1:-1:0` (that web left uncoloured) gives sh3.exe's code but for the flag pointer's slot: with the web gone its uses
  are block-local webs, the two arms behind `if (nWorse)` both open with `mov eax, [this]` and that identical first
  instruction is hoisted in front of the `je` (a late peephole: it stands between `test` and `je`).
* Source: the helper's body as `if (!text[0] || ..) return; AddEntry; flag store; QueueMessage;` for `if (text[0] && ..) {
  .. }`. The `return` jumps to the inline's exit label, the fall-through path reaches the join on its own edge: two edge
  reloads, benefit 0, the web is skipped, and the flag pointer (a CSE temp `this + K` that lost its register) is folded
  into its use (c2-internals: 0x1073fea0 with an uncoloured input). Frame slots follow (the pointer's slot is gone).
So: **when sh3.exe reloads a value at each use behind an inlined helper and ours carries it in a callee-saved register,
count the edges into the join behind the helper; an early-exit spelling of the helper adds one.**

**B. The hoisted first instruction (measured on Serialize 0x4fb440, not solved).** Ours has `mov cl, [esi + 0x18]` (the
error flag) in front of the `je` of `if (writing)`, sh3.exe has it in each arm. The IL has the copy of the written value
in front of the error test in the write arm at every stop (`opt`, `lower`, `col`), so nothing is hoisted in the IL: our
write arm's block is scheduled `mov cl / test / copy` because the copy's temp is edx, and the late peephole then finds the
same first instruction in both arms. sh3.exe's copy is `mov ecx, [v] / mov [x], ecx` in front of `mov cl, ..`: the written
value is a colourer candidate there (a definition web in ecx with a store to its home, reloaded into edx per byte), i.e.
NOT an address-taken parameter. With the bytes as shifts (`(unsigned char)(v >> 24)` ..) the value is a candidate but gets
edx for good, because the loop counter and the cached 4 have no register in ours (sh3.exe: counter edi, 4 ebx, `this`
ebp; pop order there = the short webs, then the counter, the constant, `this` last). Open: what puts the counter in
front. PageBarracks Serialize 0x42b060 is the same function shape (its FITTED `volatile` imitates the spill).

**C. An unused label is a block boundary for the x87 store forwarding (probe, not applied).** DrawAttackView 0x4a7190:
sh3.exe has `fstp [tracks[1].sign] / fld [tracks[0].sign] / fmul [tracks[1].sign]`, ours `fst / fmul [tracks[0].sign]`.
Casts, a second statement, pointer or reference access to `tracks[1]`, inline helpers for the store or for the reading
expression: all forwarded. `lbl:;` behind the statement gives sh3.exe's three instructions (94 lines for 98). `do {} while
(0)`, `while (0) {}`, `for (;0;) {}`, `{ }`, `__noop`, `(void)0`, `if (0) ..`, an empty inline, an inline with a folded
early return: no boundary. The label does nothing to the integer colourer (CNetChat::Action, four placements) and does not
give UpdateLayers' boundary behind `fstp [w]` (529 raw for 347). What the original had at that place is not known.

**Apply to:** a DIFF whose tail differs only in "reload per use" against "one callee-saved web" behind an inlined
helper (A); a load in front of a `jcc` that sh3.exe has in both arms: read the temp registers of the arm, not the IL (B).

## 189. A value kept in its array element, not in a local; a member array copied by a constant-count loop (the unroller runs after the CSE pass: its copies form their addresses again); `%` by a constant is always `idiv`; two basic induction variables stay two pointers  -- MATCH x2 (menucontrols `DrawScrambledText` 0x4ce060, 338 bytes; AI_SM_Actions `OrdersQueue::PopOrder` 0x516c90, 585 bytes) / MEASURED (PrepareCareerStart, DrawAttackView, CSeaWaves::Update, ReadData; fableS6 pass, 2026-11-16)

**A. DrawScrambledText 0x4ce060 (ours 355 -> 338 bytes, MATCH; natural).** sh3.exe keeps the `text` parameter in ebp from
its null test to the loop's `text - buf` delta and the frame count only in memory (`dec [left]`); ours gave the count ebp
and reloaded `text` for the delta. Two runs read it: `c2col.py` (the first-round node of `text` at priority -12 behind
`shift` at -10, so it found no register and was split) and `ilpatch.py pri:9:3` (+3 on that node = sh3.exe's code).
Three priority points are no declaration-order matter: priorities are sums over blocks (a referenced node gains
`savings x R x W`, a live unreferenced one loses `R x W`, R = distinct register values in the block), so they move with
the block structure of code the node merely lives through or is used in. Source: the loop body written ON the buffer
element (`buf[i] = tolower(text[i]); if (buf[i] >= 'a' && buf[i] <= 'z') { buf[i] += shift; if (buf[i] > 'z') buf[i] -=
0x19; if (buf[i] < 'a' || buf[i] > 'z') buf[i] = shift; } else buf[i] = shift;`, `unsigned char buf[52]`) instead of a
`ch` local stored to `buf[i]` at each step with a `continue`. The emitted loop is the same instructions either way (c2
forwards the element); the blocks and reference counts c2 saw are not. **When a reconstruction carries a value in a
local and also stores it to an element / member after each step, try the text without the local first**: the local was
introduced to explain `mov [mem], al` after each operation, which the compound operators on the element give as well.

**B. PopOrder 0x516c90 (22 raw bytes -> MATCH; natural).** sh3.exe forms the shift loop's pointer from the index again
(`lea eax, [ebx + ebx*2] / lea eax, [eax*4 + s_params]`, induction variable `&s_params[j]`, loads at +0xc / +0x10 /
+0x14) although `i * 12` was computed a few instructions earlier for the copy to the caller; ours reused it (`lea eax,
[eax + s_params + 0x10]`, a biased pointer). No spelling of three member statements changes that (60 forms): they are
in the IL when the CSE pass runs. The original had the three parameters as an array and copied them with loops: `for (k
= 0; k < 3; k++) params[k] = s_params[i].p[k];` and `for (k = 0; k < 3; k++) s_params[j].p[k] = s_params[j + 1].p[k];`.
**c2's loop unroller (item 80: call-free body, up to 10 iterations) runs after the common-subexpression pass**, so the
copies it makes compute their addresses on their own and the induction variable is chosen from the unrolled body.
Signature in the listing: an address formed twice from the same index within a few instructions (`lea` + `shl`, then
`lea` + `lea` again), a "fresh `imul`" for an element whose address a register already holds, or an induction pointer at
the element's start where ours has a bias. Both loops were needed here (one alone: 5 .. 104 bytes). Side facts:
* The induction variable's bias with three element statements is the address of the SECOND statement's load (0x10 for
  p1 / p2 / p3, 0xc for p3 / p1 / p2): a bias that is neither 0 nor the first access says "member statements", bias 0
  says "one loop body".
* A struct copy `a[j] = a[j + 1]` in a loop is recognised as a move and becomes a second `rep movsd` (also through a
  pointer or a temporary); element statements and element loops are not.
* Changing the array's TYPE (`int s_params[16][3]` for `Params s_params[16]`) changes its decorated name and with it
  the object's `.bss` order (every data symbol of the TU moved by 0x360): keep the name's type, change the member.
* The same loop copy removed a FITTED spelling in `PeekOrder` 0x516ee0 (a float-typed copy of the third parameter that
  imitated "stored to the slot, reloaded for the store").
* In a function whose unroller is switched off (item 80's folded narrow argument: gameinfo Serialize) the lever does
  not exist; and the unroller is per function, so check the function's other constant loops first.

**C. `x % c` is always `idiv` in cl 13.10 (measured on ReadData 0x506330, not solved).** Alone, in another block than
the matching `/`, or next to it: `cdq / idiv` (with the quotient taken from it when a `/` of the same operands
exists anywhere). A remainder made by magic multiply, `imul c`, `sub` is therefore SOURCE (`x - x / c * c`, as
sh3.exe's X: `left - col0 * 200`). ReadData's Y has that remainder and a second magic division of the same register
behind a store; ours shares the quotient. Open: what keeps the two apart (B's mechanism is the one known).

**D. Two basic induction variables stay two pointers (measured on PrepareCareerStart 0x440900, not applied).** `a[k]`
and `b[m * 12 + k]` in one loop share one induction variable `k * 8` (`[edi + const]`, `[edi + eax]`); two walking
pointers stepped together become one pointer + a difference (`[ebx + edi]`); `a[k]` with `b[n]`, `n` a second counter
started at `m * 12` and stepped beside k, gives two pointer induction variables with the loop test on the constant-based
one (`mov edi, offset a[0].last / lea ebx, [eax + b] / .. / add edi, 8 / add ebx, 8 / cmp edi, end`): sh3.exe's loop.
With that text and InitCrewRanges' statements as the head, one node force (`pri:43:20`, g_CampaignMode's node above
the inner loop's two webs) gives the whole function but the choice which crew counter is promoted.

**E. Reading two x87 hunks as one (DrawAttackView 0x4a7190, 98 -> 66 lines applied through `Copy3` / `SetVec3`).** "Store
not forwarded" (`fstp [m] / fld [a] / fmul [m]` against `fst [m] / fmul [a]`) and "store forwarded" (`fst [t] / fmul
[m]` against `fstp [t] / fld [m] / fmul [t]`) a few statements apart are the same fact when the same memory operand is
the second factor in sh3.exe both times and the first in ours: its operand key (item 148), not a block boundary. An
unused label "fixes" one of them only by renumbering.

**Apply to:** A: a local shadowing an element (search the DIFFs for `x = ..; a[i] = x;` chains); B: addresses formed
again, biased induction pointers, three or four parallel element statements (vector copies, parameter triples); C: any
magic-multiply remainder; D: a loop over two tables where sh3.exe steps two pointers.

## 190. A 60-line probe that reproduces the DIFF makes 0.4 s experiments; a fill whose zero is a colourer variable takes no rotation pick; a call result used in place has no op-269 copy, and a home for the other operand sinks its tree behind the call; `(float)` on a quotient is one op-269 node and `-(a) / b` keeps `fchs`  -- MATCH x3 (gameinfo `CGameInfo::ResetPatrolState` 0x4e10e0, 399 bytes, FITTED + pinned; Sea `CSeaWaves::Gauss` 0x504800, 134 bytes, FITTED; NavMap `CMapView::AddBitmap` 0x4a5a10, 1028 bytes, natural; fableX7 pass, 2026-11-17)

**Method (all three).** The three rows were "one fact" verdicts with 26, 55 and 260 spellings behind them, all tried in the
real TU. What changed: (1) a stand-alone probe of the function (one class with padding, the globals `extern`) compiled
with `ilpatch.py SRC.cpp FUNCSUB --rft` costs 0.4 s and prints the picks and the code; its target listing is made once with
the oracle's own force (`cur:544:eax` on the probe), so every variant is compared with "the probe as sh3.exe would have it";
(2) the IL at the `opt` stop (c1's order) against the IL at `col` / `local` says which pass made a decision, where the
listing alone suggests the wrong one; (3) a spelling grid as a generated spec (`itertools.product` over per-statement
alternatives) instead of hand-picked forms: AddBitmap's first MATCH came out of a 63-variant grid.

**A. ResetPatrolState 0x4e10e0 (`cur:544:eax`): the fill's zero is a colourer variable, not a rotation temp.** sh3.exe
clears `m_reported` (6 bytes) with `mov [m], eax / mov word [m + 4], ax` out of the eax that the two gauge memsets left
zero; ours picked ecx for it (`xor ecx, ecx`). The oracle asked for "one invisible pick between the two zero temps". There
is none: the first memset's zero is the only rotation pick in sh3.exe's compile, and the third fill's value never went
through RegForTemp. Measured on the probe (about 90 variants):
* every loop / `memset` spelling of the three fills gives the same two picks (the optimizer turns the loop into the
  intrinsic; a duplicate `memset` is removed before the picks; a fill of 1, 2 or 4 bytes is an immediate store without a
  pick; 3, 5, 8 bytes pick and are visible);
* `m_reported = R()` (a value-initialised temporary, struct copy) has the right zero (eax, no pick) and a visible `lea`:
  the temporary is cleared by the memset EXPANSION, which runs behind the optimizer, so its fields are frame variables with
  a value the optimizer never saw; the colourer promotes them (eax), and the late pass deletes their `xor eax, eax`
  because eax is known zero;
* the same value with direct addressing is MATCH: `bool none[6]; memset(none, 0, sizeof(none)); *(int *)&m_reported[0] =
  *(int *)&none[0]; *(short *)&m_reported[4] = *(short *)&none[4];` (also an `int` local, or a struct `{int; short}` copied
  field by field). No pick, the cursor stays behind the first zero, and the three old differences (the position of `xor
  eax, eax`, the `xor ecx, ecx`, the unpadded outer loop head) go together.
FITTED and listed in pinned_matches: no believable source has a cleared local copied as a dword and a word (`memcpy` from
the local and every struct assignment keep the `lea`).
*Reading:* an `adv:` / `cur:` verdict on straight-line code is "one pick more" OR "one of the picks is no pick". A value c2
cannot fold because it comes out of an intrinsic expansion (`memset` of a local) is a colourer variable.

**B. Gauss 0x504800 (`sch:2:26:2000`): the op-269 copy is the assignment `c = fastcos(..)`; the call result used in place has
none.** With `float c = fastcos(..)` the scheduler has a copy node `c <- result` that is ready behind the call and takes the
integer unit in the cycle where sh3.exe issues `pop esi`. In `fastcos(..) * (float)sqrt(..)` the product reads the call's
result itself: no node. But c1 evaluates the operand without a call first (IL at `opt`: logarithm, root, then the second
`Rand01` and the call), and in every plain spelling c2 leaves it there: 126 bytes with the radius in front of the call, or
131 with its inner half in front (`sqrt(..) * fastcos(..)`; the argument of an intrinsic is evaluated first, the intrinsic
behind the other operand). What sinks the whole radius behind the call is a HOME for u1: with `float u1` the single-use
value is forwarded into the logarithm, and that tree hangs on `Rand01`'s result and cannot cross a call; with `const float
&u1 = ..` (or `float &u = u1`, or `*p`) u1 is stored, the tree starts at a memory load, has one use, and c2 evaluates it at
that use, behind the call (c1's order at `opt` is the same in both: it is c2 that moves it). `const float &u1 =
(float)(Rand01() * K1) + 0.00001f; return fastcos((float)(Rand01() * K2) + 0.00001f) * (float)sqrt(-2.0f *
(float)log(u1));` is MATCH. The two `fst [esp]` of sh3.exe are the two `(float)` casts (they are there in the one-product
forms, which have no `l` / `r` locals). FITTED (the reference).
Measured besides (each 134 bytes raw 3 or another size): the product through inline helpers with by-value or by-reference
parameters (a parameter is a local: the copy is back), commas, nested assignments (`l = ..` inside the product is evaluated
in front of the call), an array for u1 / u2, a static u1, `const float &c = fastcos(..)` with the three statements kept
(right `pop esi`, but both `fst` are gone: 128 bytes).
*Signature:* a scheduler row where an integer instruction (`pop`, `add esp`) is one x87 instruction late right behind a
call whose float result is assigned to a local. *Method:* use the result in place; if the other operand then moves in front
of the call, give its input a home (a reference).

**C. AddBitmap 0x4a5a10 (the 81-node cut): `(float)(a / b) + c` is one node more than `a / b + c`, `-(a) / b` keeps the
`fchs` without a local.** fableX6 had the constraint (+1 node at crop[0][3], +1 at crop[1][1], -2 between it and the cut)
and no form for the "-2": the `fchs / fadd` of the u offsets needed the FITTED float locals `du` / `du2`, because c1 rewrites
`-(a / b) + c` into `c - a / b`. It does not rewrite `-(a) / b + c` (and the bytes are sh3.exe's), and a `(float)` cast on
a quotient is one op-269 node, as a float local is. So the four statements written alike, `crop[0][3] = (float)((y -
m_scrTop) / (y - b)) + v0;` .. `crop[3][0] = (float)(-(r - m_scrRight) / (r - x)) + u1;`, have the node counts sh3.exe's
scheduler saw: MATCH, no local, no device. 16 of the 149 variants of the last grid are MATCH: [0][3] always needs the cast
(or a float local); then either [1][1] and both u statements take the new form, or [1][1] stays plain and exactly one of
the u statements changes.
*Apply to:* any block over 81 IL nodes with a "one store early / late" hunk: count the op-269 nodes (`c2sched.py --nodes`),
then grid `(float)` casts over the float expressions before trying locals.

**D. Measured, not solved.**
* PageTransfer `Message` 0x4664f0: the tail at 0x46665f reads msg from the stack because NO predecessor keeps it in a
  register (zero in esi in case 0xaaaa0004), i.e. one tail and a first-round colouring in which msg loses its register,
  not a duplicated `return`: a copy in a case is folded to the case constant whether it reads msg, a copy made before the
  switch, a reference or a pointer to it (7 forms, all 1645 bytes with the constant). `nodesweep.py` (ben, pri; a second
  round with the best force fixed): nothing below 650 differing bytes at sh3.exe's size.
* SeaFFT / SeaFFTInv: `(float)` casts on the six statements change the keys (SeaFFT reaches sh3.exe's size 672 with one
  cast), but a grid of operand orders x casts (12 binary choices, both functions scored per compile; 2616 of the 4096
  spellings run) has no MATCH: best SeaFFT 152 raw at 672 bytes, SeaFFTInv stays at 47.
* CrewAI SelectAttackTarget 0x4c4490: the two late stores (vptr, m_fY) are late in sh3.exe because NONE of the copy's
  stores has an alias edge to the `[handler + 0x84]` load: with a diagnostic twin in which the loop works on a second
  object (`CEarthCoords q(pos)`, so `pos` is never address-taken) the entry block is sh3.exe's instruction for
  instruction. The picks and the IL order are ours already; what is missing is a source in which the object the copy
  constructor fills is not address-taken while the loop passes an address in the same frame slots. Not it: typed member
  access for the load (no type-based disambiguation), BearingTo / RelativeBearing / DistanceTo defined `inline` in the
  TU (item 167's knowledge covers what a call kills, not what a load may alias), a by-value parameter, two objects.

**Apply to:** A: rotation DIFFs behind inline-expanded fills (`xor r, r` in another register than sh3.exe's shared zero);
B: x87 scheduler rows behind a call (Env, Terrain, Sensors rows with `float v = f(..)` used once); C: the scheduler rows of
blocks with many float statements (UpdateLayers, DrawAttackView's vector blocks, CSeaWaves::Update).

## 191. A local is NUMBERED at its first reference (the operand keys of item 148 follow the numbers); `a -= b * C` is an add of the negated product, a new variable keeps the `sub`; a variable and a written-out expression of the same value are not paired; a derived counter is an induction temp; a branch written per arm counts twice for the colourer  -- MATCH x1 (TerrainMaps `CTerrainMap::ReadData` 0x506330, 912 bytes; TerrainMaps 10/10) / 0 BYTE DIFFS (Sea `CSeaWaves::Update` 0x504b30: a link-level rest) / MEASURED (PrepareCareerStart, DrawAttackView; fableS7 pass, 2026-11-17)

**A. ReadData 0x506330 (882 -> 912 bytes, MATCH; natural).** Four facts, each read from one hunk and each with a
0.4 s stand-alone probe first (`cl /FAs` on a ten-line function):
* **`left -= tLeft * 120000` is `imul r, r, -120000 / add`; sh3.exe has `imul r, r, 120000 / sub`.** c2 canonicalises
  the compound form (also `left = left - ..`, `-(.. - left)`, the product through a local, an inline, `600 * 200`,
  an unsigned cast: 6 forms, one code). A NEW variable keeps the subtraction: `int lx = left - tLeft * TM_DEG;`.
* **Two equal divisions of one register, the second behind a store (S5 / S6: "what keeps them apart").** Not a kill
  and not a loop: the remainder is taken from the variable (`ty - ty / 200 * 200`, `int ty = top - tTop * TM_DEG`) and
  the row from the expression written out again (`(top - tTop * TM_DEG) / 200`). c2 unifies `top - tTop * TM_DEG`
  with the variable's definition (one `sub`), but `ty / 200` and `(..) / 200` were different trees when the common
  subexpressions were collected: two magic divisions. The probe `g1` gave sh3.exe's instructions on the first try
  once the idea was "variable + expression" (the reverse order of the two statements, or a copy `top = y`, pairs them).
* **A value forwarded from a store and spilled at once = the reading statement stands right behind the store.**
  `int sy = *outY;` directly behind `*outY = ..` (it stood behind the row's computation): the forwarded temp dies in
  the block of its definition, takes eax and goes to sy's slot; three registers of the tail follow.
* **`int lat = tTop + 1, x = 0, y = 0;` in front of the loop (`for (; lat >= tBottom; lat--)`)** where the for-init
  declared lat: the last three register choices (lat edx, y ebx). Eight other declaration forms of x / y / lat: one code.
  This one is B's numbering rule (lat referenced before x and y).

**B. c1 numbers a local when it is first REFERENCED, not when it is declared (CSeaWaves::Update 0x504b30, 360 -> 0
differing bytes).** Item 148's operand key of a variable is `number * 32`, so the order of the two operands of every
commutative x87 operator between variables is the order of their numbers, descending. Measured with `c2keys.py`
(the pairs `#16 | #13`: fz / re) and 30 variants: a declaration without an initialiser, at any scope or position,
changes nothing; an initialiser (also a dead one: `float fx = 0.0f`) or any earlier use numbers the variable there.
sh3.exe's products (`im * x` with im first, `fz * re` with fz first, `(a.im - b.im) * c` in front of `(a.re - b.re) *
s`) need fx < s < c < re < im < fz: `float fx = 0.0f, s = 0.0f, c = 0.0f;` at the head (FITTED: dead initialisers; a
programmer who initialises his locals at the declaration writes exactly this) and `float fz = (float)z;` behind im.
S6's "exact reverse, which no shift gives" was this: fz was defined first and x last in our text. Fields of a local
struct array with constant indices are numbered the same way, one number per field (`tracks[1].sign` #416 against
`tracks[0].sign` #227 in DrawAttackView): an early reference of `tracks[1].sign` removes the two hunks S5 / S6 read as
one operand-key fact (0x551, 0x73c), and moves other keys (a search over reference orders, not done).
* The same function, the integer side: **`x = ix - 32;` in the loop body** (the counter is the loop variable, x is
  derived) makes x an induction temp: its `inc` stands with the other induction updates at the latch, its initial store
  behind the hoisted row offset, and its frame slot behind `this` (it is no user variable for the frame packer's
  weights). `x++` in the for header gave the three opposite orders. `int xi = x & 63;` as a local is one rotation pick
  (`cur:2945:eax` named it: "one pick more in front of the first FFT argument").
* What is left is not c2: sh3.exe's Update reads the pooled `__real@3fc00000` (0x52aaac, CrewAI's copy) and
  `CSeaFoam::Update` reads a 1.5f of its own (0x530a04, behind an unreferenced 0.25f and a 0.8f, in front of the foam
  strings). **c2 pools float constants per TU by value: the FIRST symbol with the value (a named `const float` or the
  `__real@` COMDAT) serves every later use, also the named constant's own uses** (probe: `static const float k = 1.5f`
  in front of a function with the literal: `fmul [_k]`; behind it: every later `x * k` reads `__real@3fc00000`). Tried
  in the one TU: the constant defined in front of the foam function (both functions read it), declared `extern` and
  defined at the end of the file (both read the `__real@`), `extern` without a definition (Update is MATCH, but the
  unknown value changes the foam function's operand order: `fld [k] / fmul [m]`). Two symbols for one value in two
  functions = two objects. So the foam class (0x5050b0 .. 0x50570f, plain `.rdata` 0x5309fc .. 0x530a04, `.bss`
  0x62b588) is very probably a TU of its own with named constants in front of its code; the split was not made or
  tested in this pass (link level, handed over).

**C. PrepareCareerStart 0x440900 (238 -> 209 raw, 535 / 535 bytes, applied; one fact left).** S6's two colourer facts:
* "officers against seamen" is source: **the officer test written per arm** (`if (mode != 0 && mode != 3)
  g_nOfficers++; else if (i != 10) g_nOfficers++;`, CountCrewGrades' shape; c2 merges the two increments). Two
  referencing blocks instead of one put g_nOfficers' node in front of g_nSeamen's (priority = sum over blocks of
  savings x R x W), it takes ebp and the zero register with it.
* "mode + 12" is NOT a priority of the mode: `ben:182:-1:0` alone gives 124 / 126 instructions. #182 is the variable
  the optimizer makes for the loop bound `g_CrewRanges[k].last` (hoisted in front of the guard, used by the guard and
  the trip count); sh3.exe has no such variable (`cmp ecx, [edi] / jge / mov esi, [edi] / .. / sub esi, ecx`: two
  loads) and yet a counted loop. With the ranges inside `g_CrewData` (aliased by the counter stores) the guard reads
  memory and the head is sh3.exe's, but the bound is then reloaded in every iteration. About 60 forms (locals for the
  bound, guard + do-while, explicit counts, walking range pointers, increments through pointers / references / an
  inline, twelve object models and nine loop forms in a 0.4 s probe): either one shared load or a reload per
  iteration. Open.

**Apply to:** A: `imul .. / sub` against `imul -C / add`; a recomputed division, product or address a few
instructions behind its twin (look for "variable + expression", not for a kill); B: every operand-order row between
variables or fields of a local array (DrawAttackView, UpdateLayers, AddBitmap-like blocks): list the pairs with
`c2keys.py`, read the wanted order of numbers from sh3.exe's operand order, then order the first references; an
`inc` of a user counter among the induction updates = the counter is derived; C: a counter kept in a register by
sh3.exe and in memory by ours next to a twin with the opposite fate: count the referencing blocks.

## 192. An x87 store one integer slot late right behind a float LOAD: a `double` local that holds the float variable is the op-269 node between the load and the operation; the destination of a struct copy is a tree temp, the pointer parameter of an inline element-copy helper a colourer variable (it takes eax and the index web moves on); many spellings of a small function as separate functions of ONE probe file (30 ms each)  -- MATCH x1 (Terrain `CTerrainSector::UpdateNormals` 0x508920, 1131 bytes, one FITTED double local; Terrain 38/38) / MEASURED (SeaFFT / SeaFFTInv: about 200,000 scored spellings in six generated grids, no MATCH; SelectAttackTarget, CRadioMessageList::Load; fableX8 pass, 2026-11-17)

**A. UpdateNormals 0x508920, hunk 1 (the first `fstp` of the normal one integer slot late; 15 of the 58 bytes).** sh3.exe:
`fld dx0 / lea eax, [nrm] / fsub dx1 / push eax / mov ecx, eax / fstp [nrm] / push ecx / fld ..`; ours had `push ecx` in
front of the `fstp`. Read from `c2sched.py` (the region of the join block): cycle 0 `fld` + `lea`, cycle 1 `fsub` + `push
eax`, cycle 2 `mov ecx, eax`, cycle 3 `push ecx`, cycle 4 the `fstp` (the `fsub` has latency 3). sh3.exe's order needs the
integer unit taken once in cycle 1 or 2 by a node without bytes: then `mov ecx, eax` falls into cycle 3 and `push ecx`
shares cycle 4 with the `fstp` (the x87 node of a cycle is printed first). An op-269 node BEHIND the `fsub` (`(float)(dx0 -
dx1)`, item 190 C) is ready in cycle 4 and only moves the next `fld` (48 bytes). It has to stand between the load and the
subtraction: a 269 and its consumer are issued in the same cycle (latency 0), so `fld / 269 + fsub / push eax / mov / fstp
+ push` is exactly the listing. Item 155 said "a float load makes none", and that holds for every float spelling:
`(float)dx0 - dx1`, `(float)(double)dx0 - dx1`, a float local, `nrm[0] = dx0; nrm[0] -= dx1;`, commas, `dx0 * 1.0f`, inline
helpers with by-value float or double parameters (about 20 forms, all folded to the plain load). **A `double` local is not folded:
`double nx = dx0; nrm[0] = (float)nx - dx1;`** (also `nrm[0] = (float)nx; nrm[0] -= dx1;`; the code bytes are the same `fld
dword`). The subtraction inside the cast (`(float)(nx - dx1)`), the double on the other operand, both operands double, no
cast (`nx - dx1`): other orders. FITTED (what the source had is not known; SunHalo Update's lever, item 187, at a load).
*Method:* write the cycles down, name the cycle in which an integer instruction is one slot early, and ask which x87 value
is ready there: a 269 on THAT value is the node. For a loaded float variable the only spelling found is the double local.

**B. Hunk 2 (the normal copy: `k * 12` in eax where sh3.exe has ecx, the base in ecx / eax, k in edx / edi; 43 bytes; the
oracle's `col:1043:ecx`).** The copy was a struct assignment (`((Vec3 *)geometry->normals)[k] = nrm`, an invented struct):
its destination address is a tree temp (a rotation pick), so at the colourer the tail piece of the index web `k * 12` has
every register free and takes eax. Tried on the way: 15 forms of the `Normalize` call (inline wrappers, members, references:
one code), the forces `ben:630` / `ben:5` (the latch webs of the row counter and of k coloured: 47 / 57; they do not even
interfere with the index web). What it is: **the destination is a pointer VARIABLE: `CopyVector(geometry->normals[k], nrm)`
with `inline void CopyVector(float *dst, float *v) { dst[0] = v[0]; dst[1] = v[1]; dst[2] = v[2]; }` (or `float *out =
geometry->normals[k]; out[0] = ..`).** The inline's pointer parameter is a colourer variable with three references; it pops
in front of the index web and takes eax, the index web (priority 96 now) has ecx, edx, ebx, edi left and takes ecx, and
RegForTemp's picks behind it (base, transfer register, k) are sh3.exe's. The float element copies are emitted as the same
`mov edx, [..] / mov [..], edx` pairs as the struct copy. Not it: `memcpy(.., 12)`, a `Vec3 *` local, inline struct-copy
helpers by pointer or reference (the struct copy keeps its tree temp), three statements through `geometry->normals[k][i]`
(the base is read again), `SetVector(geometry->normals[k], nrm[0], nrm[1], nrm[2])` (by-value floats: x87 copies), `k++` in
five placements. Natural: the vector is a plain `float nrm[3]` and the invented `Vec3` struct is gone.
*Signature:* a block copy of 12 / 16 bytes (`mov r, [src + i] / mov [dst + i], r`) in which the destination register and an
index or counter have each other's registers: write the copy as element assignments through a pointer parameter or local.

**C. The multi-function probe (SeaFFT 0x505710 / SeaFFTInv 0x5059b0; scratch `fftgrid.py`).** A function without TU
context can be scored far below the 0.4 s of item 190's probe: N spellings as N differently named functions of ONE probe
file (each is its own COMDAT under /O2; cl takes 15 .. 35 ms per function; c2's temp numbering starts again in every
function: the baseline spelling at positions 0, 3 and 6 of a file gives the same bytes, and the probe's baseline reproduces
the real TU's raw counts 47 / 152). The object is read with `coff.py`, relocation fields masked, the image's bytes compared
at equal size. Grids run (both functions scored per spelling, no MATCH in any):
* the 12 binary choices of fableX7's grid (operand order of the two sums and four products, a `(float)` cast on each of the
  six statements), all 4,096: SeaFFT 152 raw at 672 bytes (casts on both sums) and 670 bytes otherwise, SeaFFTInv 47 (the
  current text);
* the same + a cast on each of the four sub-products, all 65,536: SeaFFTInv 40 (`(float)(d[j].im * w.re)`), SeaFFT 152;
* 14,000 random structural spellings (21 levers: the forms of j and t, `+=`, casts, loop / shift / tail forms, the twiddle
  entry through a pointer or a reference, product and sum orders): most leave the size (SeaFFTInv at 670 bytes in 902,
  SeaFFT at 672 in 344); the floors stay 40 / 152;
* item 191 B's lever (dead initialisers of i, j, t.re, t.im and an alias of d in every first-reference order) x the order
  of the j / t statements x the 64 operand orders, 23,400 of 41,728: SeaFFTInv in six classes from 47 up, SeaFFT always
  670 bytes. The keys here are those of the address temps (item 158), which are numbered behind the locals: a local's
  number only shifts them uniformly;
* pins (zero-trip loops) in front of and behind the loop, 20,000 of the 32,768 count vectors 0..7 at five positions: the sum
  of the counts mod 4 picks one of four classes and the counts themselves a sub-class; SeaFFT in {99, 101, 186, 188, 361,
  363} raw or at 670 / 671 / 673 / 675 bytes, SeaFFTInv in 13 classes from 30 to 61. A zero-trip loop INSIDE the loop body
  stops the unroller (188 bytes), so no device can shift one copy against another;
* pins (0..7 / 0..3 / 0..7 at three positions) x the 64 operand orders x casts on the two sums, all 65,536: SeaFFT 99 (the
  pins alone), SeaFFTInv 35;
* 28 option sets (/G5 .. /G7, /Ox, /Op, /Oy-, /arch:SSE, /O1, /Ob2 ..): only the /O2 family gives the shape; /G7 moves both.
*Reading:* every lever family ends on a floor of its own and the floors are a handful of classes, as item 158's residue
system says (the operand keys are `number & 3` of address temps the optimizer creates per unrolled copy). A source that
changes how many temps lie BETWEEN the copies' temps is needed; nothing in these grids does that.

**D. Measured, not solved.**
* CrewAI SelectAttackTarget 0x4c4490: the copy and the heading in the member function with the loop in a `__forceinline`
  helper that takes the position by reference, const reference or pointer (4 forms): 93 bytes, the base class's vptr store
  survives and the copy's loads are not grouped; a `sim` / handler local in front of the copy: fableX5's 30. The helper with
  the owner as its parameter stays. No form found for fableX7's fact (the filled object not address-taken).
* CampaignRadioMessages `CRadioMessageList::Load` 0x4c8940, read again from the listing: sh3.exe keeps THREE constants in
  registers across the line loop with a hole inside it: the zero (edi: `xor edi, edi` at the entry and again in the latch
  block in front of the loop test, used by `n == 0`, `text == 0`, the `fromEnd = 0` store and the three tests of the
  destructor behind the loop), the vtable address (esi, loaded again with `mov esi, offset` on the loop's exit edge for the
  destructor's one store) and `free`'s import (ebx, loaded in the zero-trip test block and again on the exit edge; the
  early return's destructor copy has it in esi, so the two copies do not merge and the early return keeps an epilogue of
  its own). `fromEnd` lives in edi from `fromEnd = i` to `end == fromEnd + 1` (`inc edi`) and `end` only in memory. Ours
  has none of the three constants live behind the loop (`test eax, eax`, an immediate store, `free` loaded behind
  `fclose`). Not worked beyond the reading: fableX5's sweeps stand (at least three colourer decisions).

**Apply to:** A: scheduler rows where an `fstp` (or the next `fld`) is one integer instruction late and the block's first
x87 instruction is a load of a float variable; B: struct / vector copies next to an index web (Detect's vector copies,
DrawAttackView's `Copy3`, the sector builders of Terrain / WaterObject); C: any DIFF function of up to about 100 lines that
needs no class context (operand-order and scheduler rows): build the grid as one file of N functions.

## 193. c2's alias test is by SCOPE: a store to an address-taken local orders against a load through a pointer only when the pointer got its value inside the local's block; `if (x) { T a[..]; .. }` against `if (!x) return / continue;`; a struct field reached through a pointer variable has no number until the text names the field  -- MATCH x1 (NavMap `CMapView::UpdateLayers` 0x4a9190, 2192 bytes; NavMap 87/88) / APPLIED (NavMap `DrawAttackView` 0x4a7190: 1639 -> 1171 differing bytes; fableS8 pass, 2026-11-17)

**A. The rule (probes `p1`..`p5`, 0.3 s each: a local `T t[4]` filled through a pointer in a loop, then `v->g()` on an
unrelated object; the vtable load `mov eax, [v]` either stands 29 instructions early or right in front of the call).**
The scheduler gives a store to an address-taken local (direct or through a pointer derived from it) an edge to a later
load through another pointer only if that pointer MAY point into the local, and c2 decides that by where the pointer's
value was made:

| pointer `v` | local `t` | edge store -> load |
|---|---|---|
| a parameter | anywhere (also with `esc(t)` in front) | none (load hoisted over the stores) |
| assigned in the block that declares `t` (in front of or behind the declaration: `V* v = getv(); T t[4];`, `T t[4]; V* v = ..`) | same block | **yes** (load behind the last store) |
| assigned in an enclosing block (`V* v = getv(); if (v) { T t[4]; .. }`, also two levels up) | inner block | none |
| declared outside, ASSIGNED inside `t`'s block (`V* v; if (..) { v = getv(); T t[4]; .. }`, or reassigned there) | inner block | **yes** |
| copy of an outer pointer made inside (`V* v = p;`) | inner block | none (the copy is propagated) |
| an outer pointer indexed by a value made inside `t`'s block (`p->arr[n3]`, n3 assigned in the block) | same block | **yes** (the address is made inside) |

So the same statements schedule differently in `if (c) { T t[..]; .. }` and behind `if (!c) return;` (or `continue;`):
in the first form `t` is out of reach of every pointer made in front of the `if`, in the second it shares their scope.
*Signature:* a load through a pointer (a vtable load `mov edx, [ebx]`, an `fild [tex + 0x2c]`) that sh3.exe keeps
BEHIND a run of stores to frame slots and ours issues early (or the reverse), often together with "a value stored at
once" (`fstp [w]` in front of the next load) and other store orders in the same block. It is not a scheduler priority
and no `sch:` force gives it: read the DAG edges (`c2sched.py --nodes`: the load's node has only the call as successor
and no store lists it), then look at the scopes.

* **UpdateLayers 0x4a9190 (347 -> 8 -> 0 bytes, MATCH; natural).** `if (!tex) continue;` for `if (tex) { .. }` around the
  quad block: w, h, c and pts then live in the loop body that assigns `tex`, the store of w gets its edge to `fild
  [tex + 0x2c]` (`fdiv st(1) / fstp [w] / fild height`: S3..S7's "w stored at once") and the three memset zeros fall into
  sh3.exe's places. S7's 71-variant `(float)` grid and S5's label could not find it: nothing in the block's own text
  differs. The last 8 bytes were one load in front of a branch (`mov esi, [u + 0xac]` between `cmp` and `jl`): the
  label's two dates are locals (`int d0 = u->m_startDate, d1 = u->m_endDate;`) behind a `continue` of the box test.
* **DrawAttackView 0x4a7190 (66 -> 46 aligned lines).** `if (!(tdc->m_nSolution & ..)) return;` for the `if (..) {` that
  held the whole drawing: `tracks` is then declared in the block that assigns `torp`, and both `GetLegLength` vtable
  loads stand behind the vector stores (the two hunks S5 read as "store -> load edges ours has not"). The same change
  made `origin[0] = 0; origin[1] = 0;` order against `tubes->m_fOffset[stern]` (stern is assigned in that block: the
  last table row); sh3.exe has the load first, so the z statement is written first (`origin[2] = ..; origin[0] = 0.0f;
  origin[1] = 0.0f;`).
* The lever as a sweep: `re/experiments/tieclass/scopesweep.py TU ADDR` rewrites every tail `if (c) { .. }` of a loop
  body / void function as an early exit and back (one tv variant each); `hoistsweep.py` moves the uninitialised
  declarations of nested blocks to the function top. Both over the 31 open rows outside fableX8's list: no further
  hit (the tail form is rare; a block that is not a tail needs the declaration moved by hand).
* Handed to fableX8 (its row): CrewAI `SelectAttackTarget` 0x4c4490 is the mirror case (ours has the alias edges from
  the copy's stores to `[handler + 0x84]`, sh3.exe none): the copied `CEarthCoords` must be declared in a block INSIDE
  the scope that loads the handler pointer.

**B. A field of a local struct that is only reached through a pointer variable is not numbered where it is used
(DrawAttackView, 46 -> 34 lines, 1601 -> 1171 bytes).** Item 191 B: c1 numbers a field of `tracks[0]` at its first
reference in emission order (arguments right to left), and the operand order of every commutative x87 operator follows
the numbers. Through `STorpTrack* t0 = tracks; t0->radius = ..` c1 sees memory operands; c2 propagates the address and
makes the fields variables before the final operand sort, and a field c1 never named gets its number then (after
every symbol of the function: 1039, 1041, .. in IL order; past 2048 the key `number * 32` wraps to a small one). So
"radius first in `radius * dir[0]`", "tracks[0].sign in front of tracks[1].sign" and "end[2] in front of mid[2]" are
one statement about the source: the first leg is written through a pointer and the fields that are named later
(`tracks[0].dir[..]` in the spread loop, `tracks[0].mid[..]` / `.end[..]` in the draw calls) are numbered there.
Applied: the first leg and its uses in the pattern block through `t0`, a variable of its own for the doubled turn
(`float dt = turn + turn;`, numbered behind `tracks[1].sign`), the scaled z of the spread points in a local.
Measured besides: `tracks[1]` through a pointer too (`&tracks[1]`, `tracks + 1`, a reference) is other and worse code,
the same in 8 number phases of the pointer; an inline helper with a reference parameter defers the numbers alike but
moves `fabs` behind the next call (a single-use tree that starts at a home is sunk: item 190 B).
*Reading aid:* `aligndiff.py` normalises `[esp + K]`, so `fld [esp + 0x68] / fmul [esp + 0x94]` against `fld [esp +
0x9c] / fmul [esp + 0x60]` counts as equal. `re/experiments/tieclass/ad2.py ADDR NAME --list` prints the aligned pairs
whose frame displacement differs outside the scalar slots (DrawAttackView had six such hidden operand swaps).

**C. Measured, not solved (DrawAttackView, 34 lines left).** (1) `k * tracks[1].dir[0]` needs k numbered behind the
field and in front of the sine temp of `SetVec3(tracks[1].dir, ..)`: element-wise `dir` stores give the first and lose
the second (the sine is then a local in front of k); k as a repeated expression is a CSE temp with a key above the sine
temp. (2) `cur->a1 = dt + cur->a0` wants `dt` in front of the forwarded a0 (an optimizer temp: key `(T << 6) & 0xffff`,
ours T = 2373). (3) The spread transform's nine products (memory operands of two bases). (2) and (3) are temp-number
phases; the usual pin (zero-trip loops, item 94) cannot be used here: with one such loop in the function c2 aligns the
frame (`push ebp / mov ebp, esp / and esp, -8`, the double arguments of MapToScreenX), dead initialised locals and
identity inlines move no key.

**Apply to:** A: every scheduler row whose hunk is a pointer load on the wrong side of frame stores (first test: the
early-exit form of the enclosing `if`, then the declaration's block); B: operand-order rows between fields of one local
struct array, and any row where ad2 shows hidden operand swaps.

## 194. One object walk for both halves of an `&&` = the second half is a local in front of the test; a counter read from memory right at a fill loop = the fill has its own counter; an inline defined behind its first caller is expanded only in later functions, and its parameter ORDER moves operand keys; availability of a pointer walk is killed by a store, not by a block boundary  -- APPLIED (PageTransfer `CPageTransfer::FillFlotillas` 0x466080: 163 -> 73 aligned lines; NavMap `DrawAttackView` 0x4a7190: 34 -> 29) / MEASURED (UpdateCareerDate, MoveToCareer, UpdateScroll, FillGunLists; fableS9 pass, 2026-11-17)

**A. FillFlotillas 0x466080, the period test (163 -> 129 lines).** sh3.exe: `mov ecx, [eax + 0xd8] / mov ecx, [ecx + 0x83c]`
once, the start date from `[edx + ecx + ..]`, `cmp [date], ebp / jl skip`, then the end date from `[ecx + edi*4 + ..]`: the
career pointer of the first half is still in ecx behind the branch. Ours walked `g_pGame->m_sim->m_career` again behind the
`&&` (c2 shares such a walk inside one block only; behind a block boundary every inline `CareerI()` is a new walk unless
the value comes from a hoist). The shape is NOT a pointer local and needs no helper: the second half is a local that is
computed in front of the test,
```
int last = CareerI()->m_flotillas[i].m_nPeriods - 1;
int end = (CareerI()->m_flotillas[i].m_endYear[last] * 100 + CareerI()->m_flotillas[i].m_endMonth[last]) * 100 + 0x1f;
if (date >= (CareerI()->m_flotillas[i].m_startYear * 100 + CareerI()->m_flotillas[i].m_startMonth) * 100 + 1 && date < end)
```
so the optimizer sees one block (one walk for `last`, the start and the end), and c2 then sinks the single-use tree of
`end` behind the first branch: the listing looks lazy, the source is not. This is the form the MATCH twins already have
(`UpdateCareerAfterDays` 0x442760: "`last` and `end` computed before the test"; `UpdateFlotillaBase` 0x443060: `s` / `e`
locals). A by-value inline (`FlotillaOpen(CareerI(), i, last, date)`, fableA7) gives the same code. *Signature:* two
loads of one object chain in ours where sh3.exe has one, with a conditional branch between the two uses.

**B. The fill behind the loop (129 -> 73).** `for (; n < CareerI()->m_nFlotillas; n++) m_ids[n] = -1;` made n one web with
a register piece behind the loop (`mov ebx, [n]` on the loop's exit edge, a copy into the fill's register). sh3.exe reads
n from its slot right at the fill (`mov edx, [esp + 0x10] / cmp edx, [..] / lea ecx, [ebp + edx*4 + 0x108]`): the fill
has a counter of its own, `for (int j = n; j < ..; j++) m_ids[j] = -1;` (UpdateCareerAfterDays' note: "the -1 fill with
its own counter copied from n"). With it n stays in memory everywhere, the freed register goes to the loop's second
induction variable, and the loop body is sh3.exe's. *Signature:* a counter that sh3.exe keeps in memory through a loop
and loads once in front of a following loop that counts on in a register.

**C. What is left there: the cached zero is one function-wide node.** sh3.exe has 0 in edi wherever edi is free
(`xor edi, edi` again behind every range that used edi for something else: on the loop's exit edge, behind the then arm
of the second loop). Measured: the constant's first-round node (`#0 k13`, priority -168 here) is function-wide; with a
register it is re-made by `xor` at the entry of every piece of its range, and loops without a reference are not part of
the range. Four dummy `= 0` stores in the k loop's head are enough to get sh3.exe's shape (with ebx / edi exchanged);
`pri:0:+N` from 170 up gives the zero ebx for the whole function, below that nothing; no single `ben:0` force. A grid of
2,160 natural spellings (`mfp.py`, 33 s) does not move it. Same fact as fableX9's reading of `CRadioMessageList::Load`.

**D. DrawAttackView 0x4a7190, the spread transform (34 -> 29 lines by ad2).** The listing stores z FIRST (`fstp [esi]`),
scales x and y from the stack and reads `[esi]` back for its own scale: `Project`'s statements (`TransformPoint(v,
&m_xform, v); v[0] *= 10.0f; ..`) with TransformPoint's body (x, y, z, then `out[2] = z; out[0] = x; out[1] = y;`)
expanded. Two things measured:
* **An inline defined BEHIND its first caller is expanded only in later functions.** `Project` 0x4a7120 calls
  TransformPoint out of line and stays MATCH when an inline with the same name and signature is defined right behind it
  (c1 expands only what it has seen; the earlier call keeps its `call`), and DrawAttackView, behind the definition,
  expands it. So "one function calls a helper, the next one has it inline" is ordinary source order (a helper defined
  in the .cpp between the two, or a header included late), not two helpers. (Applied under a name of its own,
  `XformPoint`, because its parameter order differs from TransformPoint's, next point.)
* **The parameter order of an inline numbers its parameters, and the memory-operand keys follow** (item 191 B for
  parameter symbols): (out, v, tr) and (v, out, tr) give 37 aligned lines, the four orders with the transform in front
  of `v` 49 (pointer or reference: no difference). Three bodies (matrix element first / vector element first / loaded
  x, y, z), four signatures, two tails, pointer or indexed access: 48 forms, 37 at best. Left are the three `v[0]`
  products (ours `v[0]` first, sh3.exe the matrix element first) and one addend order: address-temp numbers.

**E. Measured, not solved.**
* **UpdateCareerDate 0x442a80: availability of a walk across blocks, and what ends it.** Ours keeps the `GIC()` of the
  f loop's head (latch + entry) in a frame slot and uses it two blocks later (`m_flotList[0] == -1`, `m_flotSel = i`,
  both in the block that leaves the n loop); sh3.exe walks again at both. So c2 DOES carry a walk across blocks when it
  is available on every path (a value computed in both predecessors of a loop head), and sh3.exe's compile saw a kill on
  the way. Diagnostic twins: a store to a global in front of the i loop gives the two walks; at the top of the n loop's
  body it gives the whole scan's registers (g_pGame cached in ecx, no frame slot). The only store sh3.exe has on that
  path is the n loop's counter (in memory in both compiles). A dead `&n`, other declaration places: no change. Open:
  what made that counter a store that kills loads through pointers.
* **MoveToCareer 0x426010.** Reading corrected: `mov [esp + 0x24], eax` behind two pending pushes is the LOCAL slot 0x1c
  (count the pending pushes before naming a slot); r = &g_Crew[idx] is a pointer in a frame slot, idx
  lives in esi and is reloaded from its argument slot behind the `rep movsd` loops. `pri:4:+1000` (the bool `high`:
  benefit 2, priority 28, only bl can hold it across the call) gives the head, the two shift counters in ebx and `lea
  ebx, [esi + 0xd]`; with `g_Crew[k]` as the copy source 747 / 747 bytes and 167 of 212 instructions. A bool that is
  pushed has only its definition and its test as references (the push goes through a temp slot: `mov [t], bl / mov edx,
  [t] / push edx`), so it loses bl to any variable with three references that also needs ebx.
* **UpdateScroll 0x4d48f0: c2 knows the switch value inside a case arm.** `s->pos = (float)s->mode;` in `case 0:` is the
  same code as `s->pos = 0;`. Case 0 written with both stores (`pos = 0; mode = 0;`) merges with case 3's whole tail and
  leaves it in source order; the lone `pos = 0` makes the merge pass swap the tail's stores. sh3.exe has neither merge.
* **FillGunLists 0x45ccc0.** Item 156's per-case arms: two copies of an arm merge back to one (no change for the
  colourer here), three or more stay separate code.

**Apply to:** A: PageTransfer `Message` 0x4664f0 (its record: "walks the career a second time"), UpdateCareerDate's final
loop (shape reached, registers open), any test of two halves over one object chain; B: every loop pair "count, then
fill / shift from the count on"; D: a transform / vector block that matches a helper's statement order (stores in the
helper's odd order, a reload of an element just stored): write the call and try the helper's parameter orders before
tuning operand orders by hand.

## 195. A `goto` out of a search loop was a flag and a `break`: the same threaded branches, another fence structure (cached constants carried over the loop's back edge); a pointer tested against 0 behind a search loop; the colourer's priority step as arithmetic  -- APPLIED: CampaignRadioMessages `CRadioMessageList::Load` 0x4c8940 (134 -> 14 aligned instructions, one force from MATCH), PageTransfer `CPageTransfer::Message` 0x4664f0 (item 194 A, the loop exact) / MEASURED: SelectAttackTarget, DrawPlayerName (fableX10 pass, 2026-11-17)

**A. `goto next` against `done = true; break; .. if (!done)`.** c2 threads the flag test away, so both forms have the
same branches, and a reconstruction that was written from the listing naturally has the `goto`. They are still two
programs for the colourer: the fence pass (c2-internals.md "The marker producers ..") groups blocks along the edge
lists, and the block that jumps out of the loop sits elsewhere in them. Load 0x4c8940: with `m_msgs.insert(k, m); goto
next;` the latch block joined the group of the insert block and every pending constant got a marker behind the latch
and in front of the loop top; with the flag those markers are not made and the constants cross the back edge. One
source change gave what four rounds had recorded as "at least four colourer decisions": the zero kept in a register
through the loop with `xor r, r` in front of the latch test, the vtable address and an import pointer reloaded on the
exit edge, a variable left in memory (frame + 4), the file pointer in eax from the latch to the first call.
*Signature:* a cached constant (`cmp eax, edi` for `== 0`, a store from a zero register) that sh3.exe keeps over a
loop with a hole in it and ours materialises per block, in a function whose source has a `goto` to the loop's end.
*Forms, all natural and all tried first in one `mfp.py` grid:* an insert-or-append loop = `bool done`; a line to skip
= `bool comment` + `if (comment) continue;`; an error inside a second scan loop = the first loop's `bad = true; break;`
(the test behind the loops is already there).

**B. `if (!p)` on a pointer that can never be 0** (`lea ecx, [ecx + buf] / cmp ecx, edi / je`) behind a search loop
whose end goes straight to the next iteration: `char* p = 0; for (..) { if (found) { p = &buf[i]; break; } } if (!p)
continue;`. The loop end is threaded (p is known 0 there), the found path keeps its test.

**C. The priority step, exact (read from `c2col.py --blocks` on DrawPlayerName 0x44c860).** Per block, with R = the
number of candidate nodes referenced in it (cached constants included): a node referenced there gets `+ savings x R`,
a node live through it without a reference `- R`. So a tie row can be written as arithmetic: names 25 = +4 +6 -2 +4 -3
+16, cam 21 = +12 -4 -2 -3 +12 +6; one more referenced node in the transform block (R 3 -> 4) gives cam 25 / names 24,
one fewer in the GetPlayer block (R 4 -> 3) gives names 21 / cam 22. What does NOT add a node: a pointer, reference or
bool local that the optimizer folds (single use, or a copy of an address); what does: a call result in a named local,
an inline's parameter or local. A nested call (`a->f(g())`, also through a returning inline) has no node for the
result but evaluates the callee's vtable load in front of the inner call.

**D. Measured.** (1) A by-value class parameter of an inline is built through its address in the caller's statement:
it is an address-taken object of the caller's block for item 193 A (SelectAttackTarget 0x4c4490: "the object
constructed before its block is entered" does not exist as a source form; 21 variants). (2) The fence pass's grouping
threshold (100 blocks) can be patched in the debugged process to test "was the per-node walk used": Load has 108
blocks, the per-node walk gives other code (222 / 391), so no. (3) Item 194 A again: PageTransfer `Message`'s flotilla
loop is exact with `end` in front of the test and `CareerI()` in both halves; a second career local is folded onto the
first in every position.

**Apply to:** A / B: every open row whose source has a `goto` out of a loop or to a loop's end (PageBarracks `Message`
0x42f3e0, Sensors Detect 0x518700, the rows of item 182's list); C: priority ties between two callee-saved webs
(`pri:S:+-4` verdicts).

## 196. A store between `cmp` and `jcc` = the statement stands in BOTH arms (c2 hoists the common head store, and the test's load serves the argument behind it); a "cached constant" row can be the consequence of one misplaced statement; a pointer loaded behind the first half of an `&&` and kept over a call = a local in a nested `if`; an address made behind the loop guard = written out inside the loop  -- MATCH x2 (PageTransfer `CPageTransfer::FillFlotillas` 0x466080, 951 bytes, natural; MissionGenerator `CMissionGenerator::AddEscorts` 0x4bcd60, 1888 bytes, natural, on fableX11's `TVector::resize`) / MEASURED (UpdateCareerDate, MoveToCareer, MenuCheckBox::Draw, UpdateScroll, UpdateAirStrikes; fableS10 pass, 2026-11-17)

**A. FillFlotillas 0x466080 (439 differing bytes, 73 aligned lines -> MATCH).** fableS9 left the row as "ONE fact, the cached
zero's first-round priority" (zero in edi over the k loop's head and the second loop, k offset in ebx, the second loop's
base pointer `m_names[i]`), with 2,160 spellings and the zero's forces behind it. The fact was none of these. sh3.exe's
second loop starts
```
mov eax, [esi]          ; m_ids[i]
cmp eax, -1
mov byte ptr [ebx], 0   ; m_names[i][0] = 0
je  else_arm
push eax                ; MenuStr(m_ids[i]): the test's load, no reload behind the byte store
```
A store between the compare and the branch that does not depend on the compared value is a statement c2 found at the
head of BOTH successors and hoisted in front of the branch (`mov` leaves the flags alone). The proof that it is no
scheduler order is the `push eax`: with `m_names[i][0] = 0;` written in front of the test (ours) the byte store may alias
`m_ids[i]`, so the test's load cannot serve the call (`mov eax, [esi]` again behind the store in every form with the store
first; an `int id` local in front gives the load / store order but then lives over the call or leaves `m_ids[i]` with two
references, and the induction base moves to `m_icons[i]`). Source:
```
if (m_ids[i] != -1) {
    m_names[i][0] = 0;
    strcpy(m_names[i], MenuStr(m_ids[i]));
    ..
} else {
    m_names[i][0] = 0;
    m_icons[i]->m_current = -1;
    ..
```
(the clear + `strcpy` pair is the function's idiom for all three texts). In the IL the store stands behind the test in
both arms, the argument's load is the test's load (nothing between them), and the hoist is made late. Everything S9
recorded followed from this one statement: the induction base of the `[i * 50]` family (`m_names`, the status text
derived at its use, `lea edi, [ebx + 0x5c4]`), edi free for the zero in the k loop's head, the k offset in ebx, the else
arm's two stores from the zero register. *Found by:* a diagnostic twin first (`char* st = name + 0x5c4`: 12 bytes left,
which showed that the function-wide registers follow the second loop's induction choice), then the four-line hunk that
was left (the store's position) read as a statement about the source.
*Signature:* `cmp / mov [mem], x / jcc` where ours has the store in front of the load or the compare, especially with a
value of the compare reused behind the store. *Side facts measured on the way:* (1) c2 picks the base of a family of
addresses `p + i * S + C` by displacement cost (references x displacement size; ids x3 beats icons x2, a tie goes to the
family member referenced first in the else arm): changing how often one member is named moves the base and, with it,
every register of the loop. (2) A row recorded as "one colourer fact, the cached zero" after an honest sweep can still
be structural: before sweeping forces, make the function's LAST small hunks exact with a twin and see whether the
function-wide differences go with them.

**B. AddEscorts 0x4bcd60 (194 bytes after fableX11's `TVector::resize` change -> MATCH).** Three source facts, each one
hunk:
* `mov esi, [edx + 0x34] / mov eax, [esi + 0x4c]` behind the `size == 0` branch and `mov [edx + eax*4], esi` behind the
  `push_back` call (ours loaded `group->m_pLeader` twice): the leader is a local of a nested block, `if (escorts.size()
  == 0) { CUnit* leader = group->m_pLeader; if (!IsSmallShipType(leader->m_eType)) escorts.push_back(leader); }`.
* `mov ecx, [mission] / add ecx, 0x282c / mov [slot], ecx` BEHIND the loop guard `nEscorts > size` (ours in front of
  it): no `CUsedNamesMap* names` local in front of the `while`; the loop body names `mission->m_usedNames` (as the
  merchant loop does) and c2 hoists the address behind the guard.
* two frame slots exchanged (`mov [esp + 0x14], esi / mov [esp + 0x10], esi` for the two zero initialisations; hidden
  from aligndiff's `[esp + K]` normalisation, 2 bytes): `int nMerchants = 0; int nEscorts = 0;` (declaration order).
*Signature of the second:* an invariant address / load that sh3.exe computes behind a zero-trip test and ours in front
of it: the source has no local for it.

**C. Measured, not solved.**
* **Rows where sh3.exe reads a value again that ours carries (UpdateCareerDate 0x442a80 `GIC()`, MenuCheckBox::Draw
  0x4d04d0 `m_mats[bmp]->textures[0]`, PrepareCareerStart 0x440900 `g_CrewRanges[k].last`).** IL at `lower`
  (UpdateCareerDate): ours has ONE optimizer variable (t730) defined in both predecessors of the f loop's head and
  used for `m_nbDate`, `m_flotList[0] == -1` and `m_flotSel = i`; sh3.exe uses it for the first only. A local made
  address-taken through an inline's reference / pointer parameter (`IncRef(n)`, `SetRef(i, 0)`, six forms on n and i)
  is the same code: the inliner removes the address before the optimizer sees it, so "an aliased counter" is not
  reachable this way. Flag / `goto` forms of the two `break`s (item 195; six forms): 181 .. 291 lines for 131; `f <
  .. && GIC()->m_flotSel == -1` in the loop head: 106 lines but the wrong test order. MenuCheckBox::Draw: the height
  as a statement + `if (m_uv) bh *= ..`, through inline helpers with the item / the two arrays / the material as
  parameters (8 forms): the load is shared in every one. Reading for the next pass: fableS7's `ben:182:-1:0` (the
  bound's variable uncoloured = read again from its memory) says an optimizer variable that is a plain load and gets
  no register is read from its home, so these rows are colourer rows (who took the register), not kills.
* **UpdateScroll 0x4d48f0.** sh3.exe's `je mode1` in case 0 is reached with `if (!inside) goto leave;` + a label on
  case 3's `s->mode = 1` (13 lines for 17), i.e. the two `mode = 1` are one block there; the lone `pos = 0` of case 0
  still merges into case 3's tail in 15 further forms (pointer / alias forms of either tail store, chained stores,
  `continue`). Not applied.
* **UpdateAirStrikes 0x4bf4d0** (9 bytes after fableX11's change: sq in ecx / def in esi exchanged): 11 spellings of
  the two declarations, one code or worse.

**Apply to:** A: every row with a store or a flag-neutral instruction between a compare and its branch in sh3.exe's
listing (`hoistscan`-style: list the `cmp / mov [m], x / jcc` triples of the original that ours lacks), and every
"cached constant" row whose last block has an unexplained instruction order; B: pointer reloads around a call
(a local in the nested block), invariant addresses on the wrong side of a loop guard.

## 197. The SHAPE of an inline's body is part of every caller: `if (c) { body }` against `if (!c) return; body` gives other fence groups at the caller's join (`this` reloaded per block around an inlined `resize`); a shared header is measured on a private copy of the tree; a count read once and an array pointer LOADED behind the empty test, with one test, is a guard and a do-while  -- MATCH x1 (CampaignRadioMessages `CRadioMessageList::Load` 0x4c8940, 1232 bytes, natural, through `TVector::resize`; the same change: SimData `CMission` 0x10008730 MATCH, MisFight `UpdateAirStrikes` 0x4bf4d0 963 -> 9 bytes, MissionGenerator `AddEscorts` 0x4bcd60 1449 -> 194) / APPLIED (Sensors `CSensorsCtl::Detect` 0x518700: 452 -> 226 non-frame lines) / MEASURED (DrawPlayerName, PageLoadCareer `Message`, PageTransfer `Message`; fableX11 pass, 2026-11-17)

**A. Load 0x4c8940 (14 aligned instructions, fableX10's `ben:1:-1:1` -> MATCH).** The force said: the `this` web of the
inlined `push_back` / `resize` blocks must stay uncoloured (sh3.exe reloads `this` in every block, `mov ecx, [this]`
twice around `cmp [ecx + 0xc], eax`). Read with `c2mark.py --groups` (new: blocks, registers and edge lists of each fence group): after `m`
takes ebx the fence pass groups the grow block (`capacity = m_grow + m_capacity; if (capacity != m_capacity)`) and the
join block (`m_data[m_size] = v; m_size++`) into one group, because the join's FIRST listed predecessor is the grow
block (edge of the `capacity != m_capacity` test) and it joins that block's group; `this` gets one region web through
both (1 + 4 uses, three edge reloads, benefit 8, eax). No spelling of Load changes that (fableX10: about 2,600; this
pass: 15 forms of the call, hand-inlined `push_back`), because the edge belongs to the INLINE: `TVector::resize` was
```
if (capacity != m_capacity) { T *p = EngAlloc(..); .. m_data = p; m_capacity = capacity; }
```
and sh3.exe's is
```
if (capacity == m_capacity) return;
T *p = EngAlloc(..); .. m_data = p; m_capacity = capacity;
```
Same instructions in every out-of-line copy and in most callers (the whole tree: no MATCH lost), but the inline's
`return` is a block of its own between the test and the caller's join (`c2mark.py` on the new text: the grow block's
successors are that block and the allocation block; the join's predecessors are the return block, the `size <
capacity` edge and the tail of resize). The return block is not in the fence's set when the grow block opens its
group, so the grow block stays alone (one use of `this`: dissolved into a reload) and the join gets a web of its own
one round later (four uses, eax): block-local webs, sh3.exe's reloads. *Found by:* a private copy of the template in the probe, cast onto the member
(`((TV_@@<T>*)&m_msgs)->push_back(m)`, `mfp.py`), with 10 spellings of `push_back` x 5 of `resize`: every `resize` with
the early return is MATCH, every other one the old code. So when a force names a web that lives in INLINED code, vary
the inline before the caller; a shared header's inline is tried as a private copy first.
*Signature:* a `col:` / `ben:` verdict on a web whose uses are an inline's `this` or parameters; rows that touch the
same inline and share one odd reload pattern (here four functions in two images moved together).

**B. Measuring a shared header.** `re/experiments/tieclass/hv.py SPEC.py [--all]` keeps a private copy of
`silenthunter_root` (HV_SCR, 12 MB) and a copy of sh3match.py rooted there, re-copies the named files from the real
tree before each variant, patches them and reports every row that differs from the unpatched run (the private paths
change absolute `__FILE__` strings: about 35 rows report a relocation error in base and variant alike, so the base run
is the reference, not re/progress). The TVector change was measured over all 180 sh3exe + SimData TUs this way before
the real header was touched (about 12 minutes at 2 jobs); nothing else is safe while other agents compile the tree.
Keep `__LINE__` users on their lines (resize's EngAlloc on line 133) and the line count.

**C. Detect 0x518700: a search loop over `(count, pointer)` fields with a call in it.** sh3.exe:
```
mov ebx, [s + 0xa8] / xor ebp, ebp / test ebx, ebx / jle next      ; the count, once
mov edi, [s + 0xa4]                                                ; the pointer, BEHIND the test
L: mov ecx, [edi + 4] / mov edx, [edi] / .. call IsAngleOutside .. / inc ebp / add edi, 8 / cmp ebp, ebx / jl L
```
Ours (`for (k = 0; k < s->m_nAspectArcs; k++) .. s->m_pAspectArcs[k] ..`) read both fields again in every iteration:
the call kills loads through `s`, c2 hoists nothing. Measured in `mfp.py` probes (about 220 variants): locals for both (`n`, `a`)
keep `[a + k*8]` addressing; an explicit pointer walk gives the loop body but loads the pointer in FRONT of the test;
a by-value struct parameter of an inline is strength-reduced with the load in front as well; a guard followed by a
`for` keeps a second zero-trip test (c2 does not prove it away). Only a guard and a bottom-tested loop is sh3.exe's code:
`int n = s->m_nAspectArcs; k = 0; if (n <= 0) continue; SAngleRange* r = s->m_pAspectArcs; do { if (..) goto ok; k++;
r++; } while (k < n);` (the same with `k = 0; if (k >= n)` and a flag). The two loops are exact, and with them the
sensor loop's registers (`this` in esi, the 53 hidden operand swaps of the old record are gone). `goto` against flag is
2 lines here (item 195 does not apply: 359 / 361).
*Signature:* a field kept in a register across a call inside a loop = a local; a LOAD (not an address, compare item 196
B) behind the loop's guard = the source has the guard, and one test means a do-while.

**D. Measured without a change.** DrawPlayerName 0x44c860: 11 forms of an inline with a pointer / reference parameter
in the transform block (the camera transform, the geometry transform, the scale, the normalise, all three): identical
code, an inline's pointer parameter is folded there, so item 195 C's "one node more" is not reachable through a helper.
PageLoadCareer `Message` 0x46a400: five shapes of the list's inline `Remove` (tail block, both blocks, through `Get`):
no change of the row. PageTransfer `Message` 0x4664f0: read again; msg in esi / id in ebp with every argument of the
shared `MenuGroup::Message` return reloaded from the frame, i.e. both webs end at the dispatch: not worked further.

**Apply to:** A: every row with a force on an inlined web (list the inlines the function expands, try block / early
return and `if / else` / `return` shapes of each with `hv.py`); `inlscan.py`-style: 164 inline definitions of the tree
end in a tail `if` block or start with an early return. C: every search loop with a call in it whose bound is a field.

## 198. WHERE hoisted code stands says where the expression is written (invariant terms between two calls = written in the loop, no local in front of it); an arm value scaled behind the merge = an element of a small local aggregate (c2 does not strength-reduce it); a forced "uncoloured" web is coloured again by the region pass; a mem-to-mem copy's load has no ambiguity flag  -- APPLIED (WaterObject `CWaterObject::ComputeHorizon` 0x502930: 836 -> 406 differing bytes, 81 -> 16 aligned lines; PageBarracks `Action` 0x43a2d0 at sh3.exe's size on fableX12's lead) / MEASURED (PrepareCareerStart, MenuCheckBox::Draw, ShowPoolRange, ShowCrewPage, TryPromote, UpsampleHeights; fableS11 pass, 2026-11-17)

**A. ComputeHorizon 0x502930: hoisted terms between two calls.** sh3.exe:
```
call __ftol2                       ; cz
mov esi, -2 / mov ebx, -66 / mov ebp, 62
sub esi, eax / sub ebx, eax / sub ebp, eax   ; -2 - cz, -66 - cz, 62 - cz, stored to three slots
call __ftol2                       ; cx
mov ecx, -2 / sub ecx, eax
```
Ours had `int cz = ..; int cx = ..;` in front of the loops: the terms of the j loop came behind BOTH calls and cz
lived in esi across the second one. c2 hoists a loop's invariant expressions in the order the loop evaluates them, so
terms of the first conversion that stand in front of the second conversion mean both conversions are loop
expressions: `int qx = i - (int)((fx + 0.5f) * -64.0f), z = j - (int)((fz + 0.5f) * -64.0f) + 64;` (a macro in the
source). The conversion is still made once (CSE), fz's first although fx's stands first in the text.
*Signature:* invariant integer code between two calls (or in front of a call) that ours has behind it; a call result
used straight from eax where ours copies it to a callee-saved register.
**Three induction variables instead of one:** written from the conversion, `j - cz + 64`, `j - cz - 64` and `j - cz`
are three hoisted expressions and three induction variables (sh3.exe's three slots stepped at the latch); written as
`z`, `z - 128`, `z - 64` from one variable they are one.

**B. An arm value scaled behind the merge.** sh3.exe selects the z index in the arms (`mov eax, ebp` / `mov eax, [zl]`
/ the preloaded middle value) and shifts once behind the join (`shl eax, 6 / add eax, ecx`). With `int qx, qz` ours
kept a SHIFTED induction variable and added `0x1000` / `-0x1000` in the arms: c2 treats a variable whose every
definition is `induction variable + invariant` as a derived induction variable and reduces `qz * 64` at each
definition. 30 spellings of the product, the arms and the declarations change nothing (c2 normalises them). What stops
it: the two indices as elements of one small local aggregate, `int quad[2]` (or a two-int struct). Its elements are
registers for the colourer (eax / ecx as before) but no induction candidates, so the product stays behind the merge.
*Found by:* a diagnostic twin with a non-linear operator, `(qz << 6) | qx` (the reduction is impossible, sh3.exe's
shape appears with `or` for `add`: 81 -> 39 lines), then the object form that keeps the `add` (24 lines).
*Signature:* `add r, C * S` / `sub` in the arms of ours where sh3.exe has `shl` / `imul` behind the join; more
generally a strength reduction, a promotion or a forward substitution that sh3.exe did not make on a local.
Side facts: the z index initialised in front of the x tests and overwritten in two arms (no `else`) is sh3.exe's
`mov eax, [slot]` in front of the first test; the frame grows by the 8 bytes sh3.exe has.

**C. Numbers again (item 191 A).** `float fx = pos[0]; float sx = m_sea.m_heightScale * 3.0f; fx /= sx;` (fx
numbered in front of sx) turns `fld st(1) / fmul [sx]` into sh3.exe's `fld [sx] / fmul st(2)` and, 200 lines further
down, gives the three `p[k] * m_sea.m_xx` products their operand order (one of three was right before, the other two
after the aggregate was introduced: the keys move with every symbol added in front). Tune operand orders LAST.

**D. Measured: what a `ben:S:-1` verdict does not say.** fableS10's reading of the "read again" rows was: an
optimizer variable that gets no register is read from its home at each use. Tested on PrepareCareerStart 0x440900
(`ilpatch.py ben:182:-1:0 --show`): the bound `g_CrewRanges[k].last` is one promoted variable (p182; the optimizer
puts its load in FRONT of the loop guard and the guard uses it), and with the first-round node switched off the
region pass colours it again in the guard block: `mov esi, [edi] / cmp ecx, esi / jge`. sh3.exe has `cmp ecx, [edi] /
jge / mov esi, [edi]`: two loads in the IL, no variable. Probes (stand-alone, 0.3 s each): c2 hoists a latch bound
BEHIND the guard and merges it with the guard's operand only when both are the same expression; a guard on another
expression of the same address (another array name, a second pointer walking the array) leaves `cmp r, [m]` in the
guard and the load behind it. Not a limit of the CSE (0 .. 300 statements in front of the loop: no change), not the
object model (ranges and counters in one object: the bound is reloaded per iteration and the loop is not counted).
With no p182 node the colourer's arithmetic gives sh3.exe's registers without any force (j and the grade ecx, the
mode edx, the count esi). MenuCheckBox::Draw 0x4d04d0: no node force moves the row either; its `mov ebx, edi` for
`m_uv[bmp][3]` is a copy between two variables (a late-forwarded load takes the register, it does not copy it).
So: `--show` a force's listing before building a mechanism on it.

**E. Measured: a float copy made from a product with 1.0f.** `p[2] *= scale[2];` with `scale[2] = 1.0f` is folded
by the optimizer to ONE mem-to-mem tuple (`[t] <- [t]` in the IL at `lower`); the load made from it at lowering has
no ambiguity flag and no store predecessor (`c2sched.py --nodes`: `fl 04` against `fl 05` of the neighbouring
loads), issues in the first cycle of its block, and when it is issued in front of the `lea` that makes its base the
scheduler rewrites the address to the `lea`'s operands (`mov ecx, [edi + edx*4 + 8]`, one byte longer). sh3.exe's
copy is `mov ecx, [eax + 8]` behind the store of the element in front of it: a flagged load. 40 source forms do not
give it; `(float)((double)p[2] * scale[2])` gives an x87 `fld / fstp` at sh3.exe's place and size (a twin, not
applied). Also measured (probe of 20 functions, the code in front of one loop grown a store at a time): a loop head reached
by fall-through is padded with `npad` only when at most 7 bytes are needed and gets nothing otherwise (ShowPoolRange
0x41d4a0: sh3.exe's unpadded j loop needs 15; ours, 5 bytes further on, needs 10 and gets `jmp` + padding), so a
missing or extra padding is an address fact, not a loop fact.

**Apply to:** A: rows with "X kept in a callee-saved register across a call" or hoisted terms on the other side of a
call (UpdateCareerDate, LoadMenus); B: rows where ours has a per-arm constant add and sh3.exe a scale behind the join,
and rows with a promotion / induction variable sh3.exe lacks (try the variable as a member of a small local
aggregate first as a twin); D: before a "one node" record is carried forward, check the forced listing; PrepareCareerStart
next: the guard and the bound through two names of one address.

## 199. A row with a MATCH twin is written with the twin's statements (a value "kept in one slot" = the same variable again, a reciprocal stored and read back = the older scratch variable, loads in front of the first subtraction = the twin's arrays in its element order); the shape lever swept over the whole tree moves nothing but `resize`; c1's inline budget is a running size of the caller per static call site  -- MATCH x1 (Sensors `CSensorsCtl::Detect` 0x518700, 4134 bytes, natural) / MEASURED (gameinfo `Serialize` 0x4fb440, PageBarracks `Serialize` 0x42b060, UpdateAirStrikes, DrawPlayerName, PageBarracks `Message`; fableX12 pass, 2026-11-17)

**A. Detect 0x518700 (4169 bytes, 2814 differing -> MATCH).** The row had a record of four structural facts (frame 4
bytes larger, stores in front of the sensor loop, the occlusion loop, an out-of-line block). It has a MATCH twin: the
gun's line-of-sight test in Mission/CrewAI.cpp is the same algorithm (occlusion by the units between, then a terrain
ray), and every hunk of Detect was one of the twin's source forms. In the order found, each one `mfp.py` probe:
* **A zero stored between `push` and `call`** (`xor esi, esi / push eax / mov [seen], esi / call`): the initialisation
  stands in front of the call's statement (`unsigned int seen = 0; int cls = GetTargetClassGroup(..);`).
* **One store behind a pair of wrap loops** (`fstp [left]` after both `while`s, then `faddp` and the next pair): the
  loops run on a scratch variable, `float a = brg - half; while (a > 360.0f) a -= 360.0f; while (a < 0.0f) a += 360.0f;
  float left = a; a = brg + half; ..`. With the loops on `left` itself c2 stores in every iteration (`left` is assigned
  again later, so it is a memory variable).
* **A pointer loaded into a frame slot BEHIND the empty test of a list walk** (`test eax, eax / mov [e], eax / je` then
  `mov ecx, [this + 0x254] / mov [sub], ecx`): item 197 C for a list, `e = ..GetAllUnits(); if (e) { sub = m_pSub; do {
  .. } while ((e = e->m_pNext) != 0); }`; the compare operands are in source order (`cmp ebp, [sub]` = `o == sub`,
  `cmp [obj], ebp` = `obj == o`).
* **Three `fld / fsub` pairs in front of the products of a dot product**: the differences go through an array and an
  inline (`float rel[3]; Sub3(rel, o->m_pos, sub->m_pos); proj = Dot3(rel, dir);`); the stores are forwarded and leave
  no slot. Locals `dx, dy, dz` fold back into the interleaved form.
* **`frame_map.py --by-orig` shows two of our variables in ONE original slot with disjoint lines, and ours has a slot
  alone that the original lacks**: the two are one variable. Here `top` (the clamped top) and the visible height:
  `top = hi - Clamp(targetBottom, ..)`. Frame 0xc0 -> 0xbc and 174 of the 211 remaining aligned differences (all
  frame displacements) at once.
* **`fld X` in front of both arms and `fadd Y` behind them** where ours loads Y first in one arm: a sum of two locals
  is sorted by symbol number (the younger first), so X is DECLARED behind Y (`float targetTop = ..; float smoke =
  0.0f;`); with both arms starting `fld smoke` c2 hoists the load in front of the branch and merges the tails.
* **`fstp [m] / fmul [m]` where ours has `fst [m] / fmulp st(1)`**: the stored value is an OLDER variable that is used
  again (`a = 1.0f / proj; ow = ow * a * dist;`), not a new local at that line (the twin: `t = 1.0f / along; // t
  reused`).
* **The terrain ray**: x, z, then y; the aim point in an array filled in that order; `tmin` first; the length computed
  behind the direction stores: 36 statement orders in one probe, the twin's is the only one at distance 5.
* **The last 6 bytes, an operand order `fld [global] / fmul [p + 0xc]`**: no local for the sum used in the test and the
  quotient (`if (smoke + targetTop > 0.0f) { .. / (smoke + targetTop)`): one temp fewer in front of the product moves
  the sort key (c2-internals "Sort"); six spellings of the product itself and eight numbering shifts by dead locals
  did not.
*Signature of the lever:* a structural row whose algorithm exists twice in the tree. *Method:* grep for the twin first
(shared helper calls, the same constants), take each of its statements as the hypothesis for the matching hunk, keep the
`mfp.py` distance as the ledger (359, 355, 300, 218, 211, 37, 27, 24, 5, 3, 0).

**B. The shape lever of item 197 A over the whole tree.** `re/experiments/tieclass/hvx.py` (base cache, include
closure per TU, compile + report) and `hvy.py` (the flips; `list`, `var`, `bisect`) apply a FAMILY of flips to every
inline of the 180 sh3exe + SimData TUs' include closure at once on `hv.py`'s private tree and bisect the rows that
move: 384 flips (240 `if (c) { .. jump; } rest` -> `else { rest }`, 41 `if / else` arms exchanged, 58 tail `if` ->
early return, 17 loop-tail `if` -> `continue`, 28 `if (c) return / continue; rest` -> `if (!c) { rest }`), six
compiles of the tree. Result: besides `TVector::resize` (item 197) NO shape of any shared inline is on the path of an
open row except through three size effects: gameinfo `Serialize` (C below), PageBarracks `Serialize` 0x42b060 (arm
swaps of its stream inlines: 6078 .. 6366 bytes for 5895, none with sh3.exe's arm) and PageBarracks `Action` 0x43a2d0
(the inner `if / else if` of the .cpp inline `BarracksShowSel` exchanged = sh3.exe's size). Arm swaps lose 27 MATCH
rows, else-wraps 10: the shape of an inline IS code in most callers, so the present shapes are confirmed by the rows
that match. *A class to know:* RandomUnits 0x10010d40 / 0x10010980 (SimData), PageVideosettings 0x471cd0 and
PageNavalAcademy 0x466d20 differ or flip by an operand / reload ORDER only and move with any header edit that changes
the number of temps in front of them (`GetTypeCategory` as an `else if` chain: +1 simdata, -1 sh3exe, not applied).
16 shapes of `TVector::push_back` and two of `resize`'s tail: no gain (UpdateAirStrikes stays at 9 bytes).

**C. c1's inline budget, read from gameinfo `Serialize` 0x4fb440 (10751 bytes for 10592).** `callseq.py OBJ SYM ADDR
SIZE` prints the sequence of direct calls of ours and of the image: sh3.exe `RRRxxRRRRR` + 20 x `WR` (R = ReadInt
0x409430, W = WriteInt 0x429230, x = WriteString / ReadBytes), ours `RRRxxRRRRRRRRR` + 16 x `WR`: ReadInt stops being
inlined at static site 46 in both, WriteInt at site 54 in sh3.exe and 58 in ours. Measured with 67 helper variants:
* the budget is a running size of the CALLER counted over STATIC call sites in source order (a loop over 11 elements is
  one site: with the element groups written as loops and without the unroller pin nothing is ever cut);
* each callee is cut at its own point (the larger ReadInt first), and every unit of c1 size in any helper (one local,
  one `else`, one more statement) moves the cuts: one unit moves the WriteInt cut by two sites, the second one the
  ReadInt cut too. The shift form of WriteInt (`(unsigned char)(v >> 24)`) is so much larger that it is never inlined;
* weight spent BETWEEN the two cuts moves the later one alone: 120 dead locals in the inlined ReadString (the single
  SerializeString site between sites 48 and 49) give sh3.exe's call sequence exactly.
So the open fact of that row is "about four WriteInt's worth of c1 size between `g_startYear` and `m_tubeCounts[0]`
that leaves no instruction" plus fableS5's colourer fact (the registers of the first loop do not move with the
budget). Not applied (a weight device without a MATCH). *Use:* on any function made of inlined helpers whose size is
off by a multiple of a helper's size, run `callseq.py` first: the cut-off position is a number that helper spellings
move predictably.

**D. Measured without a change.** UpdateAirStrikes 0x4bf4d0 (26 forms of the squadron loop incl. the element type of
the candidate vector: raw 9 or another size); DrawPlayerName 0x44c860 (fableL10's import-order lead: 20 forms of an
early inline around ProjectToViewport / VectorInverseTransform, raw 18 or other code: reference parameters of an
inlined helper fold also when the helper holds the call); PageBarracks `Message` 0x42f3e0 (item 195 on `goto
qualDone`: the flag form is the same code).

**Apply to:** A: any structural row with a twin (UpdateAirStrikes against CreateAirStrike's and MissionGenerator's
squadron loops; the `Message` handlers of PageUboat / PageTorpedo against each other); the single facts wherever their
signature shows (one store behind wrap loops; two variables in one original slot; `fstp [m] / fmul [m]`). C: gameinfo
`Serialize`.

## 200. The inline decision is c2's and can be read per site: callee code size in bytes, a penalty that grows with the caller's tuple count past 9000, a block frequency that is low in front of the first loop and x5 behind every loop (calls in front of a function's first loop + inline code behind it = one plain `inline` helper)  -- MEASURED (gameinfo `Serialize` 0x4fb440, PageBarracks `CPageNetObject::Serialize` 0x42b060; fableX13 pass, 2026-11-17)

**Rule (cl 13.10 /O2 /Ob1; c2.dll `0x1078d1aa(site, block)`, knobs `-inlS` 9, `-inlT` 74, `-inlld` 3, `-inld` 7 as read
at run time).** This replaces item 81 rule 3 and item 199 C ("c1's budget"). For a call site of an inline candidate:
* `size` = the callee's own code size in BYTES (callee + 0x81, written when the callee was compiled): the length of its
  out-of-line copy without the padding. Source forms with the same code have the same size.
* `T` = the caller's IL tuple count: the whole caller before inlining plus every expansion so far (`0x10882b58`).
* `c = size - savings + penalty`; savings = 1 + 2 per int argument (`this` counts; +3 for a constant address);
  penalty = `(size / 2) * (T + s) / 9000` when `size > 9` and `T + s > 9000` (s = a small per-site number), else 0.
* inline if `(c * 1e8 / freq + (k - 1) * c) / k < 74` with k = 7 for `freq <= 1e8` and 3 above. `freq` is the block
  frequency of the site: 1e8 at the function entry, x5 behind every loop of the caller (and inside one), x0.5 per
  `if` arm; it saturates, and then the test is `2c / 3 < 74`.
*Read it with* `re/experiments/c2probe/c2inl.py REAL.cpp [--text VARIANT.cpp]` (one line per decision: size, T, savings,
frequency, result) and `c2inlsum.py`.

**What follows from it.**
* **A cut in a long run of sites is a T threshold per callee size**: an 85-byte callee is refused at the first site
  with `T + s > 9000`, a 74-byte one at `T >= 10198` (75 bytes: 9954, 76: 9455). The distance between two cuts is
  what the sites between them add to T (+59 per inlined WriteInt, +12 per wrapper, +2 per dead local of a callee per
  expansion): item 81's "quantum" and item 199 C's "weight between the cuts".
* **Sites in front of the caller's first loop are called, the same sites behind it are inlined**: at the entry
  frequency a 74-byte callee in an `if` arm scores 78, an 85-byte one 91; behind one loop 55 and 64. PageBarracks
  `Serialize` (four `WriteInt` / `ReadInt` call pairs, then 5800 bytes of inline code) is this with ONE plain `inline`
  helper set; the `__forceinline` twins and the called wrapper of the present source are an emulation.
* **A callee that fits is inlined into its wrapper first** (bottom-up): the wrapper's size then includes it and the
  wrapper is refused as a whole. A helper whose candidate source changes its out-of-line size is wrong before any
  caller is looked at.
* gameinfo `Serialize`: sh3.exe's cuts need 230 .. 300 tuples more at site 54 with at most 128 more at site 45; no
  helper form with sh3.exe's out-of-line code moves one cut without the other (43 forms).

**Apply to:** every row whose record says "inline budget" (gameinfo `Serialize`, CMenuInput::Update, the `resize` call
mix of PickTargetGroup); NetStream.h's `__forceinline` / `noinline` attributes TU by TU once the first-loop fact of the
two Serialize rows is solved (diff_classes.md section fableX13).

## 201. Two same-size objects in each other's frame slots = a WEIGHT, i.e. a variable the source lacks (c2frame's list against the original's order); an element scaled through a reference keeps its load and store apart (a `*= 1.0f` copy issued late); a load between `test` and `jcc` of a loop guard = a statement in front of the loop  -- MATCH x2 (WaterObject `CWaterObject::ComputeHorizon` 0x502930, 1793 bytes, natural; MapGrid `CMapGrid::DrawSubGrid` 0x49b860, 312 bytes, natural) / MEASURED (PrepareCareerStart, TryPromote, CNetChat::Action, CMenuInput::Update, MenuCheckBox::Draw, FillGunLists; fableS12 pass, 2026-11-17)

**A. ComputeHorizon 0x502930: `pos` and `saved` in each other's slots.** Identical code, 22 frame displacements; six
declaration orders and the assignment order had not moved them (fableS11). `c2frame.py --tu .. --func ComputeHorizon`:
```
cand  _pos    k4  size 12  weight 16
cand  _saved  k4  size 12  weight 9
cand  _scale  k4  size 12  weight 6
```
The packer's list is size ascending, then weight descending, and the list order is the bottom-up frame order (item
29 / c2-internals "Frame slots"): ours has pos, saved, scale; sh3.exe saved, pos, scale. So in sh3.exe the object at
pos's place weighs LESS than 9. Counted in the source: 8 references in the head (the camera position wrapped into the
centre tile) and 8 in the loops (the tile offset `pos[0]` / `pos[2]` = 0 / -3 / 3 and its two reads). With the loop's
eight in an object of their own (`float off[3]` in the loop body) `pos` weighs 8, `saved` comes first, and `off`
(its range starts behind pos's last reference) joins pos's group: sh3.exe's frame, no code change.
*Signature:* a clean exchange of two same-size frame objects with identical code. *Method:* weights first; the object
that stands too low has references that belong to another variable (look for a part of its range that is disjoint
from the rest: here the head against the loops). Declaration order never moves such a pair.

**B. The same function: `p[2] *= scale[2]` with `scale[2] == 1.0f`.** sh3.exe: `fstp [eax + 4] / mov ecx, [eax + 8] /
.. / mov [eax + 8], ecx` (the copy in statement order); ours loaded `[edi + edx*4 + 8]` in front of the `lea` that
makes eax (item 198 E: one mem-to-mem tuple whose load has no ambiguity flag). What gives the load a tuple of its own
is the element's ADDRESS in a variable:
```
static inline void ScaleCoord(float &v, float s) { v *= s; }
ScaleCoord(p[0], scale[0]); ScaleCoord(p[1], scale[1]); ScaleCoord(p[2], scale[2]);
```
MATCH also with the helper on `p[2]` alone, a pointer parameter (`WMul(&p[2], scale[2])`), three references in one
helper (`VMul(p[0], p[1], p[2], scale)`), and the locals `float &pz = p[2]; pz *= scale[2];` / `float *pz = &p[2];
*pz *= scale[2];`. NOT with a whole-vector helper (`VMul(float *v, float *s) { v[0] *= s[0]; .. }`: the element
address is an expression again), by-value helpers (`p[2] = WMul(p[2], scale[2])`), a `z` local, `/=`, operand orders,
loops over the three elements (the old code); `*= 1.0f`, `/= 1.0f`, `-= 0.0f`, `p[2] = p[2]` and `*(int *)&p[2] =
*(int *)&p[2]` leave no code at all; `(float)(p[2] * scale[2])` keeps an x87 `fld / fstp`.
*Signature:* an integer-register copy of a float (`mov r, [m] / mov [m], r`, a product or sum folded with a constant
element of a local array) that stands in statement order in sh3.exe and in front of its address in ours.

**C. DrawSubGrid 0x49b860: a load between `test` and `jcc`.** sh3.exe at the second loop: `mov ebp, [nx] / test ebp,
ebp / mov ebx, [cntX] / jle`; ours loaded cntX behind the guard (`jle / .. / mov ebx, [cntX]`) and had ny and the nx
count in each other's registers from the entry. The load in the guard's block is a statement in front of the loop: the
countdown is a local assigned there (`cnt = cntX; for (..) { if (--cnt == 0) { ..; cnt = stepX; } .. }`), and with one
local `cnt` for both loops (`int cnt = cntY;` at the top) the former FITTED copy of cntY is the natural variable.
`int cx = cntX;` in front of the loop and `for (int j = 0, cx = cntX; ..)` are the same code; a second local declared
at the top of the function is not (254 bytes). `frame_map.py --by-orig` pointed at it: ours' `cntX` access aligned
with a slot that is not cntX's. Tool: `re/experiments/tieclass/gapscan.py TU.cpp ADDR..` prints the instructions
between a flag setter and its `jcc` that only one side has (loads and stores).

**D. Measured without a change.**
* PrepareCareerStart 0x440900: fableS11's lead (guard and bound through the alias pair `g_CrewRanges` /
  `g_CrewData.ranges`) run in full, 57 variants. The symbol the oracle forces (#182) is c2's COUNTDOWN variable (`C =
  last - first`, `dec C / jne`); ours merges its initial load with the guard's operand. Through `g_CrewData.ranges` the
  guard is sh3.exe's `cmp r, [m]` and the whole head matches, but the counter stores (fields of the same object) kill
  the bound: no countdown. Through `g_CrewRanges` (an object of its own) the bound is merged. A hand-written guard +
  do-while through both names has guard and reload but no countdown: c2 counts down only loops it rotated itself.
  Counters through pointer / reference parameters of an inline fold before the CSE. The triple `cmp r, [m] / jge /
  mov r2, [m]` occurs nowhere else in sh3.exe.
* TryPromote 0x42ad00 is the same class: the guard loads `ranges[cat].last` itself, the loop's address
  `&ranges[cat].last` is a spilled variable made between `cmp` and `jge`; 16 forms (pointer / reference locals, inline
  bound tests) are folded back onto `cat`.
* FillGunLists 0x45ccc0: the frame order read as counts (g 8, campaign 4, n 3, year 2, month 2, version 1) says n is a
  memory variable and `this` a register one; a counter written in the address-taken `version` is the same code as a
  local (c2 gives it a register once the address is dead), so that is the colourer's verdict, not an aliased counter.
* MenuCheckBox::Draw 0x4d04d0 is 11 bytes of code (the rest is shift): a diagnostic store to a global in front of the
  height reproduces sh3.exe's reload of `m_mats[bmp]->textures[0]`, so the fact is a kill of pointer loads that leaves
  no instruction, plus a second variable holding `m_uv` (`mov ebx, edi`).
* CMenuInput::Update 0x4cac30: `int i = 0;` in front of the first call gives sh3.exe's frame slot with the roles of i
  and keys exchanged; by the pick's cost rule i in ebp needs edx unavailable to i, not only a pop order.

**Apply to:** A: every "two frame slots exchanged" record (run c2frame, compare weights); B: float copies issued early
around a `lea`; C: run `gapscan.py` on a row before reading its registers.

## 202. A statement written once per arm against once behind the `if` moves colourer PRIORITIES (a variable with two references is coloured behind the split of `this`); the order of three statements decides which use falls behind a register kill; the oracle's `pri:` force on a VARIANT text names the window to reach  -- MATCH x1 (ListModelCtl `CNetChat::Action` 0x4af420, 396 bytes, natural) / MEASURED (CMenuInput::Update, TryPromote, UpdateScroll, PrepareCareerStart, DrawPlayerName; fableS13 pass, 2026-11-17)

**The row.** sh3.exe keeps `this` in ebx up to the store `m_buf[0] = 0` (`lea eax, [ebx + 0x188] / mov byte [eax], 0`), re-reads
it from its home slot into eax for `m_head`, carries that web round the join loop and uses it for `m_dirty = false`; ours
read `m_head` through ebx (77 bytes, fableS12: 27 forms of the clear).

**A. Statement order = which use falls behind the kill.** `sep` (a `bool` that lives across the inline `strcat`s) can only
have bl, so its definition kills ebx for `this`. The uses of `this` in that block are served by the ebx web in front of
the definition and by a new region web (a reload) behind it. sh3.exe's picture is the SOURCE order `m_buf[0] = 0; bool sep =
false; for (CNetTextLine* l = m_head; ..)`: the clear in front of the kill, `m_head` behind it. The old text had `l =
m_head` in front of `sep` "so that `this` keeps ebx": with the natural order `this` moved to ebp for the whole function
(see B), which is why the order looked wrong.

**B. Why `this` moved: the pop order of a two-reference variable.** `this` is live across calls and has no first-round
register once `sep` took ebx; its region webs are made at that moment and take whatever is free then. `prev` (`prev =
n->m_prev; .. n = prev;`: two references, priority -14) was popped BEHIND `sep` (-12), so ebp was still free in the first
loop and `this`'s web ran from the entry to `m_head` in ebp. sh3.exe has `prev` in ebp before that: then no single
register is free from the entry to `m_head`, the web ends at the clear (ebx) and `m_head` opens a new one (eax). One
force proves it: with the join in source order `pri:5:3` .. `pri:5:9` on `prev` is **MATCH** (window: above `sep`'s
-12, not above `len`'s -5, or `prev` takes edi).
The priority is arithmetic (c2-internals "Priority"): `+ W x R x savings` in every block that references the node, `- W x R`
in every block it crosses (R = nodes referenced in the block). `prev` = +16 (definition, R 4) -12 (strlen loop) -12 -2 -2
-6 (the `RemoveLine` arm) -4 (the `len = total` arm) +8 (`n = prev`, R 2). What moves it is WHERE `n = prev` stands:

| loop body | prev | len | result |
|---|---|---|---|
| `if (expired) Remove; else len = total; n = prev;` (one copy behind the `if`) | -14 | -5 | `this` in ebp (91 / 77 bytes) |
| `else if (expired) { Remove; n = prev; } else { len = total; n = prev; }` (a copy per arm) | 20 | 5 | prev before len: edi / ebp exchanged, 29 |
| three arms, a copy in each (`if (m_time != 0) { m_time -= dt; if (m_time <= 0) {Remove; n = prev;} else {len = total; n = prev;} } else {len = total; n = prev;}`) | 36 | 21 | 12 |
| **`else if (m_time != 0) { m_time -= dt; if (m_time <= 0) Remove; else len = total; n = prev; } else { len = total; n = prev; }`** | 2 | 11 | **MATCH** |

The MATCH form is the natural one: the timed line and the untimed line each end with their own `n = prev` (the
too-long arm has none in sh3.exe either: the same line is tested again). The copy in the `len = total; n = prev` block
has R 4, so it lifts `len` as much as `prev`; the copy alone behind the inner `if` has R 2. `(m_time -= dt) <= 0` in one
expression, and the arms in the other order (`m_time == 0` first), are the same code.
*Signature:* a callee-saved exchange between `this` (or another value that lives across calls) and a short-lived
variable of an early loop, plus a reload of `this` in the middle of straight-line code. *Method:* (1) put the statements
of the block in the order of sh3.exe's instructions (which use reads the old register, which the reload); (2) run the
oracle on that VARIANT with `pri:` forces on the short variable (`re/experiments/tieclass/ilv.py REAL.cpp ADDR SPEC.py
[variant] pri:S:D`, a tv.py spec); (3) with the window known, count blocks: a statement repeated in each arm adds a
reference per copy (`W x R x 2`) and removes the crossing of the shared block; the same statement shared behind the `if`
is one small-R block.

**C. Two things the trace says on the way.** (1) `lea r, [this + off] / mov [r], 0` for a plain member store is an
optimizer temp (the member's address is common to the store and the inline `strcat`s); its register is the pick of a
region web: it took the dying `this` register (`add ebx, 0x188 / mov byte [ebx], 0`, a +1 preference) while the entry
web of `this` (priority 37) was coloured in front of the re-made eax web (32), and eax once the entry web's priority
had dropped behind it (29 / 25 with the two-level form: one more crossed block). (2) A report size that stops short of the last `ret` (`size N+1/N` with
every instruction equal) is the report's extent, not a difference: run the oracle with `TP_SIZE`.

**D. Measured without a change (diff_classes.md section fableS13).**
* CMenuInput::Update 0x4cac30: two priorities from byte equality: `pri:4:9 pri:3:3` (i -48 -> -39, keys -43 -> -40; both
  above the 1.0f constant's -41 and i above keys) gives every instruction of sh3.exe (707 bytes: the report extent 706
  cuts the last `ret 4`). Then keys finds no register (edi has 0.25f, ebp has i), its region webs take edi / edx / edi and
  the 1.0f constant gets ebp. fableS12's "edx unavailable to i" is that order (i's avail is ebp alone once it pops
  first). By the arithmetic: one more node in the loop's top block (+4 each) and one more in the latch (+8 for i).
* TryPromote 0x42ad00: the real extent is 410 bytes (two epilogues), the report compares 403. `ben:229:-1` (the address
  temp of the second loop uncoloured) + `pri:1:12` (`this` in front of both record pointers) leave 8 bytes (`push esi /
  mov ecx, edi / push 7` at the second call of both loops). 64 body forms x 2 loops and 11 guard forms: none.
* UpdateScroll 0x4d48f0: the merge of a lone `pos = 0` is into the fall-through predecessor of the join only (a
  diagnostic `pos = 5.0f` leaves both `mode = 1` blocks apart). Case 3 written `if (inside) { .. } else mode = 1;` has
  both of sh3.exe's facts (the `je mode1`, the tail in source order) with the arm in the other place (58 bytes).

**Apply to:** every row whose record says "X pops before Y" or names one `pri:` / `ben:` force; first re-run the force
on the variant with the block in sh3.exe's statement order.

## 203. A written value stored to a stack slot in front of the `error` test and read back for every byte = a FLOAT passed by value to the int writer; the unroll factor names the element type (12 floats = 2 x 6, 12 ints = 3 x 4); the "hand-unrolled" bodies of a serialiser were c2's; a function that inlines a deferred inline waits one end sweep behind it  -- MATCH x1 (PageBarracks `CPageNetObject::Serialize` 0x42b060, 5895 bytes, natural) / 9964 -> 3 differing bytes (gameinfo `CGameInfo::Serialize` 0x4fb440, at sh3.exe's size) / a `volatile` device replaced (MisNet `NetSwap64` 0x4c4c90; fableS14 pass, 2026-11-17)

**The row.** sh3.exe's inline write arm at the loop sites: `mov ecx, [eax - 2] / mov [slot], ecx / mov cl, [s + 0x18] / test cl, cl / jne`,
then `mov edx, [slot] / shr edx, 0x18`, `mov edx, [slot] / shr edx, 0x10`, `mov edx, [slot] / mov [p + 2], dh / mov [p + 3], dl`; the loop
counter in edi, the constant 1 in bl for the whole function, the read arm's `x` in a slot of its own. Ours (every int form since parA5,
incl. the `volatile` device): the value in edx, the `error` load hoisted above the `writing` branch, the counter in memory, no bl.

**A. Read it as ONE fact with a force.** In a stand-alone copy of the function with plain `inline` helpers (the natural class of item 200)
the 16 loop-site nodes of the written value (`POP .. prio 52 benefit 8 refs 3`) forced uncoloured (`ben:S:-1`) give every instruction of
sh3.exe: the counter, the constants 1 and 4 and `pos` then take edi / bl / ebp / edx by themselves, and the `error` load cannot be hoisted
because the value's tree temp and the `error` byte share ecx. So the registers were never the fact; the fact is "the written value is no
register candidate". The frame says the same (the read arm's `x` of the loop sites cannot share the value's slot).

**B. What is no integer candidate: a float.** `bool WriteFloat(float v) { return WriteInt(*(unsigned int *)&v); }` and `void
SerializeFloat(float *v) { if (writing) WriteFloat(*v); else ReadFloat(v); }`. The by-value float parameter is copied through an integer
tree temp into its home, and the inlined `WriteInt` reads the bytes of that home (bytes 3 and 2 by `mov r, [slot] / shr`, bytes 1 and 0
through a reload web `mov r, [slot] / dh / dl`): sh3.exe's three reloads. An `unsigned int` in every spelling (by value, a union, a struct
of four bytes, a copy in the wrapper, a function-level local) is ONE code, the value in a byte register plus two reloads; a `const
unsigned int &` parameter reads the member itself (no slot); a reference bound to a temporary or to a local gives one slot per site.
*Signature:* an inline big-endian write whose value is loaded, stored to the stack and loaded again for EVERY byte, next to sites of the
same function that keep it in a register (`mov [p + 2], ch`): the first are floats, the second ints. `gsites.py ADDR SIZE` lists the
sites of sh3.exe (three reloads = float, two = int). The same holds for eight bytes: MisNet `NetSwap64(unsigned __int64 v, ..)` with
`out[0] = ((unsigned char *)&v)[7]; ..` is sh3.exe's code (the per-byte reloads are natural for a parameter read through its address;
the `volatile` dword view is gone).

**C. The loops are the source's loops.** With the float helper `for (i = 0; i < 12; i++) s->SerializeFloat(&m_38[i]);` is unrolled by c2
into sh3.exe's 2 x 6 (the int body gives 3 x 4), 44 elements into 11 x 4, 12 bytes into 3 x 4, 6 bytes into 2 x 3, 11 floats at a
constant address into eight straight copies plus a rolled loop of three (gameinfo's `g_gaugeRecord`: the `FoldPin` device that kept
`for (i = 8; i < 11; i++)` rolled is gone); 11 bytes stay rolled. The hand-unrolled bodies of the old texts (`&m_38[i * 6 + 0] ..`)
were c2's work, and the factor of a 12-element loop is a type test (6 = float, 4 = int). The unrolled copies share ONE symbol per loop,
which is why the read arm's `x` has a slot of its own at the loop sites only (the value's home is live through the loop).

**D. Applied form (PageBarracks).** PageBarracks.h: `float m_98[44]`, `float m_154` (which straight-line site is a float was a
31-variant grid in `mfx.py`: only m_154). PageBarracks_ext.h: the TU-only `CBarracksStream` is three float helpers. NetStream.h: the
opt-in `NETSTREAM_NOINLINE` (FITTED) in place of `__declspec(noinline)` on ReadInt / WriteByte / ReadByte, defined by PageBarracks.cpp,
so that c2 decides per site (item 200: the four sites in front of the first loop are calls, everything behind it is inline);
`WriteInt` is `inline` at its place in PageBarracks.cpp. Three float helpers written INTO NetStream.h flip the two PCH heap-tie rows
0x466d20 / 0x471cd0 (item 105; measured over all TUs on `hv.py`'s private tree); the macro-only form, on the header's old lines, moves
nothing.

**E. Emission order (FITTED, no code).** `Serialize` now inlines `WriteInt`, a late-chain function of the TU: a caller waits one end
sweep behind a deferred inline it references (item 109), so `Serialize` came out behind every later function. The functions behind it
therefore call a 3-level chain (`#define PB_Late2 PB_Late3` behind `Serialize`; `PB_Late3 -> PB_LateB -> PB_Late` defined on the last
line: a chain defined in the middle of the file collapses, a deeper one changes nothing): `Serialize` heads sweep 3 and the object order
is sh3.exe's again. With the macro empty the two `??_E` thunk batches exchange places (a pointer tie); `__declspec(nothrow)` as its
value in PageBarracks.cpp keeps them.

**F. gameinfo `Serialize` 0x4fb440: 3 bytes left, two weights without a source.** The float sites (m_30[12], m_60 .. m_70, m_74[12],
m_1fea60, g_lastHull, m_hull, g_gaugeRecord2[44], g_gaugeRecord[11]) and plain loops give all 70 sites in front of the first cut
instruction for instruction, without `FoldPin` and with `SerializeByte` plain `inline`. The cuts are item 200's with a number each:
natural loops have far fewer static sites than the hand-unrolled text, so the caller's tuple count at g_startYear is 6329 where
sh3.exe's must lie above 8981 (ReadInt refused) with the byte site in front of it below 8960: **2653 .. 2772 tuples in front of site 70
that left no code** (16 int sites would be 2672, 25 byte sites 2725), and **508 .. 578 more in front of m_tubeCounts[0]** (five byte
sites: 545). Dead locals in a `__forceinline` helper are one tuple each (`GiPadA` 2700, `GiPadB` 540; FITTED, DIFF only): with them
every instruction is sh3.exe's and 3 bytes remain, the slot of the read arm's `x` at m_60 / m_64 / m_68 (sh3.exe: the slot of the
loops' `x`; ours: the value's). A 3-trip loop over them (4 forms) shares the symbols as a loop does but changes the registers from the
entry on; ints at m_6c / m_70, braces, a one-trip loop, a `SerializeVector` helper, a 15-element loop (c2: 5 x 3): none. Zero-trip
loops with real sites do not count like the dead locals (c1 keeps less of them).

**Apply to:** every stream serialiser with a "value kept in its slot" record or a `volatile` device; any 12 / 44-element loop written as
`i * 6 + k` / `i * 4 + k` groups (write the plain loop and read the factor); a call cut that needs "weight" (count the static sites of
the natural loops first: `c2inl.py --text`).

## 204. Straight-line sites that use a LOOP's frame slot are a short loop c2 unrolled completely (read the slot map per site); a weight device made of dead LOCALS changes the code through its symbol count: write it as dead STORES to one local  -- MATCH x1 (gameinfo `CGameInfo::Serialize` 0x4fb440, 10592 bytes, pinned for the two weights; fableS15 pass, 2026-11-17)

**The row.** Item 203 F left 3 bytes: the read arm's `x` of m_60 / m_64 / m_68 at `[esp + 0x10]` in sh3.exe, at `[esp + 0x2c]` in ours.

**A. Read the slot of every site, not only of the differing ones.** A per-site map of sh3.exe's frame references (split at the load of
`writing`, list the `[esp + N]` reads and writes of each site) shows two classes: `W2c r2c r2c r2c W10` at every site that comes out of a
loop c2 unrolled (the 2 x 6 of m_30 and m_74, the 11 x 4 of g_gaugeRecord2, the eight peeled copies and the rolled three of
g_gaugeRecord) and `.. W2c` (the read arm's `x` in the PARAMETER's home, with the value) at every straight-line site, float or int
(m_6c, m_70, m_1fea60, g_lastHull, m_hull, the ints). m_60 / m_64 / m_68 are in the first class, m_6c / m_70 next to them in the
second. So the three are a loop: `float m_60[3]` and `for (i = 0; i < 3; i++) s->SerializeFloat(&m_60[i]);`. c2 unrolls three trips
into three straight copies that share the loop's symbols (one `v`, one `x`), which is what keeps `x` out of the parameter's group.
Hand-written groups are excluded by the same map: `for (i = 0; i < 2; i++) { six statements }` gives sh3.exe's instructions with one
value slot PER statement (frame 0x1c for 0x18).
*Signature:* a few adjacent straight-line sites whose frame slots (or registers) are those of the function's unrolled loops while their
neighbours of the same type are not. *Method:* the slot map first; then a loop over exactly those members.

**B. Why the loop looked wrong before (fableS14: "`this` and the constant 4 exchange ebp / ebx from the entry").** The loop has two
static sites fewer than the three statements, so the caller's tuple count is 335 lower and the weight in front of the first cut
(item 200) must grow from 2700 to 3040. Made of dead LOCALS (`int n = 0;`, one symbol each) the two weights then are 3580 symbols, and
the code changes everywhere: the `error` load is hoisted above the `writing` branch, the read arm reads `x` back from its slot, the
stream parameter has 568 references for 788, and the colourer exchanges `this` and the constant. The number of dead symbols is an
input of its own, and not a monotonic one (same tuples, same cuts in every row):

| dead locals (the rest of the 3580 as dead stores) | result |
|---|---|
| 0 | **MATCH** |
| 3040 | 94 bytes |
| 3240 | MATCH |
| 3410 | the hoisted form (9863 bytes differ) |
| 3580 | the hoisted form (9795) |

The weight as dead STORES to ONE local (`int z; z = 0; z = 0; ..` in the `__forceinline` helper) is one IL tuple per store as well
(`c2inl.py`: T at the first site = 567 + 3040) and adds no symbols: the neutral setting, and MATCH.
*Rule for devices:* a tuple weight is written as dead stores, never as dead locals (item 92 / 94's zero-trip loops are a different
thing: they are there FOR their symbols); a row that was measured with a dead-local weight has to be measured again without the
symbols before a register or hoisting difference is read as a fact of the source.

**C. The windows, for the record.** With the loop: the last byte site in front of g_startYear must see T <= 8960 (the 102-byte
`SerializeByte` wrapper, s = 40) and g_startYear's ReadInt T + 19 > 9000: weight A in 2985 .. 3104 (3040 applied). m_tubeCounts[0]'s
WriteInt needs T >= 10198 while m_1d9eb8's is still inlined: the two weights together at least about 3545 (540 applied; no upper
bound at that place). Measured edges: A 3000 / 3100 with B 540 = DIFF (662: the second cut, 3540 in all) / MATCH, A 2980 and 3110 =
the first cut moves; B 500 = DIFF, 510 and 1000 = MATCH. The natural source of the two weights is not known (hand-written sites
are excluded by A; a weight spread evenly over the static sites does not fit both cuts); the function is listed in
`pinned_matches`.

**Apply to:** any serialiser or table filler with "one frame slot at a few sites" left; any FITTED weight device.

## 205. A value "loaded again without a cause" = a twin's pair of statements with one result UNUSED (width and height per arm, the width dead); redundant PARENTHESES in a float expression are an op-269 node (x87 ops issue later); the "symbol-count effect" is item 148's sort key over its whole period (2048 user symbols)  -- MATCH x1 (menucontrols `MenuCheckBox::Draw` 0x4d04d0, 905 bytes, natural; menucontrols 185/186) / MEASURED (key-period sweeps over 12 rows, DrawAttackView, PrepareCareerStart, ShowCrewPage, DrawPlayerName; fableS16 pass, 2026-11-17)

**The row.** sh3.exe re-reads `m_mats[bmp]->textures[0]` for the height right behind the test that loaded both (`mov eax, [esi + 0x30] /
mov eax, [eax + ecx*4] / mov eax, [eax + 0x50] / fild [eax + 0x2c]`, in front of the `m_uv` test), copies `m_uv` inside the arm
(`mov ebx, edi / fmul [eax + ebx + 0xc]`), and issues four x87 operations earlier than ours (`fsub [tmp]` in front of `push eax`,
`fsub [7.0f]` right behind the fourth `push 0`). Record since fableS10 (fableS13: 14 forms of the height): "two missing CSEs, no source".

**A. The statements of the twin, one of them dead.** `DrawMenuBitmap` (the same TU, MATCH) computes width and height together:
`if (uv) { tw = ..width * uv[2]; th = ..height * uv[3]; } else { tw = ..width; th = ..height; }`. Written the same way in the row, with
the width never used:
```
float bw, bh;
if (m_uv) { bw = (float)m_mats[bmp]->textures[0]->width * m_uv[bmp][2]; bh = (float)m_mats[bmp]->textures[0]->height * m_uv[bmp][3]; }
else { bw = (float)m_mats[bmp]->textures[0]->width; bh = (float)m_mats[bmp]->textures[0]->height; }
```
gives both re-reads. The dead statement's loads take the value numbers shared with the test in front; the height's loads behind
them stay values of their own, c2 hoists the head that the two arms have in common (the three loads and the `fild`, item 196 A) and
the load forwarder turns the arm's second `m_uv` load into a register copy. A plain local is enough (`bw` through a pointer, `*pw =
..`, and both through pointers are the same code); a ternary per variable (`bw = m_uv ? .. : ..; bh = m_uv ? .. : ..;`), an array
`sz[2]` + `bh = sz[1]` (23 bytes) and an inline helper with out-parameters (other code) are not it; dead statements in front of a
loop (PrepareCareerStart: 8 forms of an unused `last` / count) leave no trace, so the lever needs the two arms.
*Signature:* loads repeated right behind a test that already made them, in a function that has a MATCH twin computing MORE than
the row uses. *Method:* copy the twin's statements whole, unused results included, before fitting the used one.

**B. Parentheses in a float expression.** `c2sched.py --nodes` on the variant of A shows an op-269 node between the inner
operation and the outer one at each of the four late sites (`v342 <- v532` between `fadd` and `fsub`): c1 keeps `(x + m_w) -
(float)m_108` as a parenthesised operand and c2 carries it as a 269 copy that leaves no instruction but one more step of scheduler
height (the load in front of it gets a higher priority, the operation behind it becomes ready a cycle later). `x + m_w - (float)m_108`
(the same parse) has no such node: three sites exact. The fourth (`(m_w - box) - 7.0f` with a `box = (float)m_108` local used
twice) is exact as `m_w - (float)m_108 - 7.0f` with `(float)m_108` written out in both arguments; `m_w - box - 7.0f` alone is
other code (the font load sinks to the end), with `(m_frameB[..] + box + x) + 7.0f` it is exact too.
*Signature:* an x87 `fsub / fadd [mem]` issued one or more pushes LATER than in sh3.exe in otherwise equal code. *Method:* list the
269 nodes (`re/experiments/tieclass/scan269.py` runs c2sched over a row list and prints them), then remove the parentheses that
only repeat the left-to-right parse; the reverse (sh3.exe later than ours) is a missing pair of parentheses or a float local.
Open rows with 269 nodes: DrawAttackView 19, ShowCrewPage 51 (two per `RandomFloatInl` expansion: its `float r` local and the
macro's parentheses; the twin `RandomFloat`'s spelling and four others are worse than the present one), UpdateAirStrikes 11,
UpdateScroll 5, SelectAttackTarget 4, DrawPlayerName 2 (needed: `(a + b) * 0.5f`), PickTargetGroup 1, Action 1; every other row 0.

**C. fableS15's "symbol-count effect", located.** N dead locals at the top of `MenuCheckBox::Draw` (`tv.py`, 5 s each):

| N | code |
|---|---|
| 1 .. 257 (every N up to 33, then steps) | unchanged (715 bytes differ) |
| 275, 425 .. 725, 925 .. 1125, 1475 .. 1525, 1625 .. 1925 | another code (80 bytes: the height's loads in the arms) |
| the same N + 2048 (2325, 2475 .. 2725, 2975 .. 3175, 3525 .. 3575, 3675 .. 3975) | the same |
| 6000, 12000 | a third code |

Exactly periodic with 2048, and `c2keys.py` on N = 0 against N = 275 shows ONE comparison of 554 with another result (the
product `(float)height * m_uv[bmp][3]`: node key 0x01049870 against memory key 0x0104334e, then 0x0104d870 against 0x0104e1ae).
So the effect is the commutative operand sort of item 148 / c2-internals "Commutative operand sort": a user symbol's key is
`rotl16(n, 5)` (period 2048), an optimizer temp's `n << 6` (period 1024), and the first new states appear where `n * 32` passes
0x2000 (N about 258). It is function-local: the same 500 / 700 / 1000 symbols as locals of the PRECEDING function, as file-scope
`extern` declarations, as a dead static function or as typedefs in front change nothing, and variants of equal path length
differ, so it is neither the TU's heap layout nor a path length. The earlier pin sweeps (1 .. 64 / 1 .. 112 zero-trip loops)
covered a twentieth of the period. `re/experiments/tieclass/gspec.py` (a tv.py spec: `d<N>` dead locals, `s<N>` dead stores, ..
behind the opening brace of the function named by `GS_SIG`), `scan.py` and `sweep.py` run a row over the period.
**Swept, 16 .. 2032 dead locals in steps of 16 or 32:** UpdateAirStrikes (9 bytes at best = the present code), SelectAttackTarget
(14 at every N), PageShell `Action` (15 / 16 / 2248), CMenuInput::Update (296 / 297 / 300), PrepareCareerStart (209 at every N),
MapTools `Fill` (12 / 13 / 331), and the rows of diff_classes.md section fableS16: no row has a key state that is sh3.exe's. A count
device of this size is a pinned FITTED device with the window recorded; none was needed.

**D. Measured without a change.** DrawAttackView 0x4a7190 (37 aligned lines, not worked since fableS9): its open sites are
operand ORDERS (`fld dt / fadd st(1) / fstp [a1] / fstp st(0)` = `dt + cur->a0` with the variable first; the nine products of the
spread transform). 1 .. 32 dead locals at the top, 1 .. 8 inside `XformPoint` and in front of its call, the six parameter orders
and seven spellings of the transform (direct in the loop on `p` / `pts[i]`, a reference, `v * m`, `t` first, an inner pair) give
37 / 41 / 49 / 53 lines, never less: every memory operand through an optimizer temp turns with `n & 3` at once, so the row
needs ONE more temp in front of the leg loop's base and not behind it (item 148's "one more inlined predicate"), i.e. a
structural fact in the first half of the function.

**Apply to:** A: every "re-read / reload without a cause" record whose function has a twin (the `Message` handlers against each
other, FillList against the other list fillers); B: every x87 scheduling difference (run scan269 first); C: a row whose only
difference is one operand order and which no natural numbering reaches: sweep the period before calling it a tie.

## 206. A statement that several `case`s share and that lies inside the LAST of them, right behind its test, stands once behind the `switch` (those cases `break`, the others `continue`); the late cross-jump is located (c2 0x107b6ddd): only the block in front of a label hosts shared code, any DAG sink is shared out of the middle of a tail, and a store through a reference / pointer LOCAL is ordered against the stores behind it and stays out of the merge  -- MATCH x1 (menucontrols `MenuGroup::UpdateScroll` 0x4d48f0, 384 bytes, natural; menucontrols 186/186) / MEASURED (DrawAttackView, PageTorpedo `Message`, MapTools `Fill`, NetStream.h's `__forceinline` attributes; fableS17 pass, 2026-11-18)

**The row.** sh3.exe's `UpdateScroll`: case 0 is `cmp al, bl / je <into case 3> / mov [pos], ebx / jmp`, case 3 is `cmp al, bl / jne body / mov [mode], 1 / jmp / body ..`, and the tail of case 3 is `mov [pos], ebx / mov [mode], ebx` in source order. Ours had its own `mode = 1` in case 0 and shared case 0's `pos = 0` with the tail of case 3 (206 differing bytes; record since fableS13: "sh3.exe has the merge of the other arm order with the layout of ours", 58 bytes with case 3's arms exchanged; 64 more arm spellings in this pass: 58 at best).

**A. The statement behind the switch.** `s->mode = 1;` stands ONCE, behind the `switch`: cases 0 and 3 leave with `break` when the mouse is outside, every other path ends in `continue` (and `default: continue;`). The early layout (a reverse postorder, c2-internals) places a block that only cases 0 and 3 reach behind the last of them, i.e. right behind case 3's test, and case 0 jumps into it: sh3.exe's blocks, all of them. Without the `default: continue;` the block is also the default's and lies at the end (59 bytes).
*Signature:* a one-statement block that lies INSIDE the last of several cases, between its test and its body, with a `je` / `jmp` into it from the other cases, while equal blocks of other cases (two `mode = 3`) are not shared. *Method:* write it once behind the switch, `break` to it, `continue` / `return` everywhere else.

**B. The late cross-jump (c2-internals "The late cross-jump, located").** With A the function was one decision from sh3.exe: c2 shared case 0's `mov [pos], ebx` with the tail of case 3 (3 bytes shorter; with `s->range = 0` in case 0 as a diagnostic ONE byte differed). The pass was found with a hardware watch on the IL node's links (`re/experiments/c2probe/ilwatch.py`) and is traced with `xjtrace.py`:
* for every `jmp L`, in layout order, sweep after sweep until nothing changes: region A = the instructions in front of the jump, region B = the instructions in front of L (each at most 30 instructions back to the last branch); both get the scheduler's dependence DAG; every instruction that has NO dependant left in B is compared with every such instruction of A (opcode, size, operands by register / displacement / base / index and the flag nibbles of a memory operand); equal pairs are moved to the end of both regions and shared, the jump goes to a new label in B.
* So (1) only the block that FALLS INTO L hosts shared code; two blocks that both jump to L are never merged (which is why the two `mode = 3` arms stay two and why A's block had to be one source statement); (2) the match is on sinks, not on the textual tail: `pos = 0; mode = 0;` shares its FIRST store with an arm that is only `pos = 0`, and the two stores come out exchanged (the signature of this merge: `mov [mode] / L: mov [pos]` for a source `pos = 0; mode = 0;`); (3) an instruction with a dependant behind it is not shared.
* **The lever: `float& pos = s->pos;`** (one reference for the loop body; a `float*` local is the same, and it is enough when only the tail's store goes through it). A store through a reference / pointer local may alias, so the DAG builder orders it against the `mode` store behind it: it is no sink (`xjtrace.py`: the same regions, the same two instructions, no match), the cross-jump leaves it alone and the stores keep their source order: MATCH. Views that leave the member access (`*(int*)&s->pos`, `(&s->range)[2]`, `(&s->mode)[0]`, `*(int*)s`), `0.0` / `(float)0`, chained assignments, a comma expression, braces / `do { } while (0)` / a folded `if` around the second store are the same code as the plain statements; the index form `m_scroll[2 - i].pos` is other code. The instruction and operand flags the equality test reads (`ilmem.py`) are the same with and without the reference: the difference is the DAG edge alone.
*Signature:* ours 3 .. 7 bytes SHORTER than sh3.exe with a `jmp` into the middle of a tail whose stores are exchanged against the source; or two stores to members of one object in source order where c2 would exchange or share them. *Method:* `xjtrace.py` shows the pair that is shared; put the member behind a reference local in the block that sh3.exe keeps whole. The reverse (sh3.exe shares, ours does not) is a reference / pointer local too many, or the shared statement written as two (A).

**C. Measured without a change.**
* PageTorpedo `Message` 0x40e610: the later chain's swap bodies end in `jmp 0x40f1fa` / `jmp 0x40f1fc` / `jmp 0x40f288`, i.e. into the `cmp` / `jge` of the EARLIER chain's range test. That is not the pass of B (its host is always the block in front of the jump's label, and the earlier copy keeps a register compare the merge needs: an IL-level merge, item 35). The twelve swap bodies as early exits (`if (!(a && b)) { ReturnSlot(); break; } swap`, also `!a || !b`), all / the `!m_700` chain / the other chain: the same code byte for byte (3190).
* NavMap `DrawAttackView` 0x4a7190: graded temp shifts measured with `c2keys.py` (`g = 5;` +1 optimizer temp, `g++` +2, `g = g ? 3 : 5` +3, `g = *(int*)g` +4, an inlined `SignOf` +5, `g` an int global; the place of the statement does not matter: 152 statement positions give one result). +1 turns the three `v[0]` products of the spread transform (14 -> 8 lines there) and exchanges `m[1][2] * v[2]` and one leg product; +3 / +1 make the base temp of `cur->a0` / `cur->a1` `n & 3 == 0` and leave `dt + cur->a0` as it is, so item 205 D's reading of that site does not hold; the `k` product moves with no shift.
* MapTools `CSubTypeList::Fill` 0x4a9d50 (12 bytes): 15 declaration places of `j` / `k` / `index` (one code), 24 loop forms (the outer loop as `do { } while (++j < 11)` gives sh3.exe's store order of the two outer induction values and another reload order, 10 bytes), 9 forms with a name / row / type pointer (800+ bytes): no form.
* NetStream.h (fableS15's lead; measured, NOT applied): each `__forceinline` removed on its line, base against variant over all 198 TU files on a private tree whose root has the build path's length: `SerializeInt`, `WriteRef`, `WriteIntRef`, `SerializeString`, `SerializeStr` are plain in-class inlines without any row moving; `SerializeByte` is needed by PageNetSession 0x4836d0 (a site in front of the function's first loop: item 200's frequency rule refuses the plain inline), `WriteByteI` / `ReadByteI` by Game.cpp's WriteString 0x409660 / ReadString 0x4096f0. Emission order was not measured.

**Apply to:** A: `Message` / state-machine switches whose shared exit block lies inside the last case; B: store-order and "ours is a few bytes shorter" rows on objects reached through a pointer (run `xjtrace.py` first); every record that says "c2 merges the two copies" can now be read: the host is the block in front of the label.

## 207. ONE loop that is an unroll CANDIDATE makes c2 rebuild the whole function's IL from trees; in rebuilt IL the object of `p->f(g())` is loaded once in front of the nested call and kept across it, without the rebuild it is re-read behind the call; a `do .. while` is never a candidate, a `for` with a constant trip count, a pointer count-down `for` and a `for` with a variable bound and an `if` / ternary / `break` in its body are (unrolled or not)  -- MEASURED (PageUboat `CPageUboat::Message` 0x4602e0: 232 -> 98 differing lines as a what-if, no source form yet; about 80 probe functions; a forced sweep over every open row; fableS18 pass, 2026-11-18)

**The row.** sh3.exe's `Message` has three `m_c04->SetText(g_MenuStrings.GetString(..))` sites of the shape `mov ecx, [esi + 0xc04] / mov ebx, [ecx + 0x3c] / .. / call GetString / mov ecx, [esi + 0xc04] / push eax / add ecx, 0x3c / call [ebx + 0xc]`: the vptr in front of the argument call, the object re-read behind it. Ours computed `m_c04 + 0x3c` in front and spilled it (`mov [esp + 0x14], eax`); the out-of-line `SetCampaign` (MATCH, the same statement) keeps the adjusted pointer in ebx. Record since fable1: "a register-pressure decision of this function".

**A. What c1 hands over, and the two ways c2 compiles it.** `ilpatch.py --stop opt --dump`: the statement is `[load p; vptr; .. ; t = call g; load p AGAIN; +0x3c; call]`, two loads of `p` with the nested call between them as an instruction of its own. Compiled as it stands the call kills the second load: **re-read behind the call**. When the function's IL is rebuilt (B), every single-use temp is sunk back into its user, the nested call becomes a child of the outer call's tree, and value numbering numbers a call tree as function address, object, arguments: the two loads are one value defined in front of the nested call: **kept across the call** (callee-saved register or spill). It is an evaluation order, not a kill model: the pointer is kept even when the nested callee is a same-TU function that visibly writes the member. Under the rebuild no spelling re-reads (measured: an override in the static type, a derived-to-base cast, inline wrappers for the string in 6 forms, an inline member wrapper, `s = g()` inside the argument, a comma expression); `char* s = g(); p->f(s);` moves the vptr load behind the call too.
*Signature:* in ONE function, `p->f(g())` / `list->Add(x.Get(i)->name)` statements where sh3.exe re-reads `p` behind the argument call and ours keeps it, or the reverse. *Not this:* a pointer kept across a call to a same-TU callee that writes no memory is item 101's callee knowledge (measured again: `list` kept even in edx across an out-of-line `Arr::GetAt` of the same TU, in a callee-saved register across a template member; an external or a writing callee: re-read).

**B. The rebuild, located.** Inside the global optimizer (0x10763204 .. 0x10763212): the gate 0x10766b70 (option globals, a non-empty loop list), then the walk 0x107a506a over the loop tree. Per loop the classifier 0x107a509a returns a class; classes 1 .. 4 are examined (jump table at 0x1074c690). When the walk returns nonzero, 0x1073bea5 / 0x107a4ea9 walk EVERY instruction of the function (0x1073beef) and build its IL again with the IL builder 0x1075da44 (found as the three return addresses 0x1073beed / 0x1073bef4 / 0x1076a369 that `c2origin.py` shows in every probe that keeps the pointer and in none that re-reads it). `rebuilt.py` prints the lines: always the whole function, wherever the loop stands (in front of the statement, behind it, in another branch, in another `case`).

**C. Which loop is a candidate** (`looptrace.py`: class, statistics, decision per loop):

| loop | class / decision | candidate |
|---|---|---|
| `do { } while (..)`, a guarded `if (k < n) do { } while (++k < n)`, a `goto` loop with the test at the bottom | 15 | no |
| a `for` / `while` with a `return` inside, or with a bound a store of the body may change (`while (k < m_n) { a[k]->x = 0; k++; }`) | 5 | no |
| any loop with a call inside | 1, the legality test 0x1074c534 refuses the call | no |
| `for (i = 0; i < 12; i++)` constant trip count (a search loop with `break` too) | 1, factor 6 / 8 | yes, and unrolled |
| `for (n = 8; n != 0; n--) (*p++)->x = 0;` (pointer count-down) | 2 | yes, not unrolled |
| `for (k = 1; k < v; k++) { if (a[k]->x == 1) a[k]->x = ..; }`, the same with a ternary or a `break` (variable bound, two or more IL blocks) | 1, factor 4 | **yes, never unrolled** |
| `for (k = 0; k < v; k++) a[k]->x = 0;` (variable bound, stores == loads), `.. g[k].a = 0;` (stores, no loads) | 1, factor 0 | no |

The decision 0x1073bbbc for an unknown trip count: 0 when N > 0x80, when stores != 0 and loads == 0, when stores == loads, when N > 50, when the body has 16 blocks; otherwise 4. The statistics are taken on normalised IL: inline accessors, a pointer local, `continue` change nothing (blocks 3 / stores 1 / loads 6 / N 31 for PageUboat's deselect loops in every spelling). The count-down induction (`lea ebp, [ecx - 1] .. dec ebp / jne`) belongs to the loop flag (test at the top), not to the class: a guarded `do .. while` with a variable bound keeps `inc / cmp / jl`.

**D. The what-if oracle.** `nounroll.py --tu TU ADDR` scores a row with the walk forced off (every class set to 15: no unroll, no rebuild), `NU_KEEP=1 NU_REBUILD=1` with the rebuild forced on. PageUboat `Message`: forced off 232 -> 98 differing lines; the three `m_c04` sites and a 60-line hunk (the gun / equipment compare chain at 0x16f2 .. 0x178f) become exact. So sh3.exe's `Message` was not rebuilt and has no candidate. Ours has 14: ten copies of pointer count-down loops (`HideInfo`, two `n = 8` loops; `do .. while` is the same code) and four `for (k = ..; k < i; k++)` deselect loops, which by C must be candidates as they are written, with the count-down form sh3.exe has. **Open:** the form of those four loops; the two `AddItem` loops (sh3.exe: `m_list2` in ebp and the vptr spilled across `GetAt`, i.e. the unrebuilt order with a callee c2 knows) and `m_bfc->SetText(GetString(..))` (the adjusted pointer kept: a pointer temp). Sweep over the other 25 open rows: forced off = unchanged or worse (real unrolls), forced on = unchanged or worse: no other row differs from sh3.exe in its rebuild state.

**Apply to:** every record that reads "the `this` of a call is kept on the stack instead of reloaded" or "reloads X after the call" (run `looptrace.py` first); every pointer count-down `for` that an earlier pass wrote to keep c2 from unrolling a short loop: it is a class-2 candidate and rebuilds its function, the `do .. while` form does not; a row with a "worse with a `do` loop" record: the loop form changes the whole function, measure it with the oracle before fitting the loop.

## 208. A `for` whose test names the BOUND first (`for (k = a; n > k; k++)`) is class 5: never an unroll candidate, with the same code (the count-down induction stays); a callee that is only DECLARED in the TU is an external (item 101 needs its body compiled in front of the caller: a template member defined out of class in the header); one local for several `case`s whose address is taken elsewhere makes a single-use load a colourer variable; `(x * c1) * c2` keeps two products  -- 2760 -> 14 differing bytes, natural (PageUboat `CPageUboat::Message` 0x4602e0, at sh3.exe's size 8288) / a device removed (PageUboat `InstallGun` 0x45ac10) / MEASURED (PageTransfer `Message`, PageLoadCareer, a 32-state numbering sweep; fableS19 pass, 2026-11-18)

**The row.** Item 207 had shown that sh3.exe's `Message` is not rebuilt, i.e. has no unroll candidate, while ours had 14 (ten copies of pointer count-down `for` loops and four `for (k = ..; k < i; k++)` deselect loops whose count-down code sh3.exe has). Four source facts, found in this order; each is natural source.

**A. The bound first.** The classifier 0x107a509a, decoded on a copy of c2.dll: loop flag bit 0 -> class 12, bit 2 -> 13 (a block with word +0xa8 set, only in functions with the 0x40000 flag), a child loop -> 14, flag bit 1 clear (`do .. while`, `goto` loops) -> 15; then the counted-loop recognizer (0x107481fb on the loop's conditional branch, 0x1073b525: `cmp [branch + 0x10], iv`, the induction variable must be the FIRST operand of the test) -> class 1, otherwise 0x10748566 -> class 2 or 5. So `for (k = 1; i > k; k++)` (also `7 > k` with a constant) is class 5: no candidate, no rebuild, and the code is byte for byte that of `k < i` (guard `cmp / jle`, `lea n, [bound - 1] .. dec n / jne`: the count-down belongs to the loop flag, item 207). Probe (18 loop bodies, `looptrace.py`): `__noop`, an empty inline, a `goto next` label, `while`, a test in the body, `++k`, unsigned, a block-scoped `k`, `k <= i - 1` are all class 1 / factor 4 like the plain loop; a one-`case` `switch` in the body fails the legality test (kind 0x16) but is other code; `__assume` is factor 0 and still rebuilds.
*Signature:* sh3.exe re-reads the object of `p->f(g())` behind the argument call in a function whose `for` loops with a variable bound have the count-down form. *Method:* `looptrace.py` on the row; write the tests of the class-1 loops with the bound first, the constant-trip and pointer loops as `do .. while` (index form: `k = 0; do a[k]->x = 0; while (++k < 8);` is the code of the pointer count-down loop).

**B. A declared-only callee is an external.** With A the function re-read `m_list2` behind `TNodeList<CUboatEquip>::GetAt` in the two `AddItem` loops where sh3.exe keeps it in ebp and spills only the vptr (2063 bytes differed). `GetAt` was declared in the class and resolved at link time to 0x471420; sh3.exe's object had compiled it (the linker folded the copies). **The body in the header as a template member defined out of class, not `inline`** (the text of `CReplayList::Get`): each TU that calls it emits its COMDAT in front of the callers (function index 85 / 86 against `Message` at 112), both copies are byte-identical to 0x471420, and item 101's callee knowledge gives the loops: 2063 -> 292 bytes. Measured over all 198 TU files on a private tree with a root of the build path's length: no other row moves; the default relink on two private trees (base / variant): 951 bytes, 13 groups, 0 flipped in both. With the callee known the `game` local of `InstallGun` 0x45ac10 ("cl cannot keep a global across a call") is not needed: `GIU()` / `UCareer()` in every place, MATCH.
*Signature:* a list / container pointer re-read behind a small out-of-line call where sh3.exe keeps it, and the callee is a template or class member that this TU only declares (an "ICF-folded with X" comment at the declaration). *Not this:* PageLoadCareer `Message` / `FillList` with `CReplayList::Get` / `Remove` given bodies (measured on the private tree): unchanged.

**C. A pointer temp for `p->f(g())`.** `m_bfc->SetText(g_MenuStrings.GetString(sel + 0x514))` in case 5: sh3.exe keeps the ADJUSTED pointer in ebx across `GetString` and spills the vptr, while the three `m_c04` sites re-read. `MenuItem* t = m_bfc; t->SetText(..)`: the local has two uses (vptr, `this`), so it is a variable that lives across the call (292 -> 38). A `MenuText*` local, a reference, a cast are other code.

**D. One variable for the cases.** Left: `ShowTorpedo(m_items.GetAt(m_list->m_sel)->m_str)` in case 3 took `eax, ecx, edx` where sh3.exe has `mov eax, [m_list] / mov eax, [eax + 0x110]`, and every rotation pick of case 4 behind it was one step off. The oracle: `cand:` on either load (an optimizer temp instead of a tree temp) gives sh3.exe's code; 30 spellings of the statement (locals, inline wrappers, casts, a dead second use) are the same code. **`int sel;` declared ONCE for the cases of the message (cases 2, 4 and 5 pass `&sel` to the Match functions, all at `[esp + 0x10]`), and case 3 assigns it too**: `sel = m_list->m_sel; ShowTorpedo(m_items.GetAt(sel)->m_str);`. The store to the address-taken variable is dead and removed, but the value has two uses when c2 numbers it, so it is a colourer variable (eax, the scratch cursor does not move): 34 -> 14 bytes. A two-armed assignment with equal arms (`d ? a : a`) does the same and would be a device.
*Signature:* a single-use load that takes the register of its own base (`mov eax, [x] / mov eax, [eax + N]`) with the following rotation picks one step off, in a `switch` whose other cases declare the same local per block at the same frame slot.

**E. Parentheses keep two products.** PageTransfer `Message` 0x4664f0: `(int)(Random32() * 2.3283064365386963e-10 * 5.0)` compiled to ONE `fmul` by 5 * 2^-32 (a constant sh3.exe does not contain; found by fableL20 from the literal pool); `(Random32() * 2.3283064365386963e-10) * 5.0` (also `5.0 * (..)`, `5.0f`) gives sh3.exe's two products (item 205 B: the parentheses are an IL node). 1130 -> 1126 bytes, the row stays open (the zero register of case 0xaaaa0004).

**F. What is left in `Message` (14 bytes, seven sites), measured.** All are item 148's sort in the ten mark loops: `[GIU() + (K - this) + &slot[k]]`, sh3.exe adds `K - this` first in every loop, ours only in the first loop of each constant. `c2keys.py`: the two `K - this` temps (#4295, #4460) are created with the first loop of their kind and are OLDER than the later loops' induction temps, so `(n << 6) & 0xffff` puts them behind, unless the numbering wraps between them. Dead locals shift every optimizer temp in steps of 32 (the first optimizer temp number is the c1 symbol count rounded up to 32; c1 count 2551 here): 32 states swept (10 + 32 j dead locals in a block at the end). 586 .. 649 dead locals: all ten loops are sh3.exe's and ONE other site turns (`m_a78->SetText(m_aac)` in case 4: `lea ecx, [eax + 0x3c] / mov eax, [ecx]` for `mov eax, [ecx + 0x3c] / add ecx, 0x3c`, the fold of the pooled `m_a78 + 0x3c` into the vptr load; it flips together with the loop at 0xdaf in every state); 650 .. 809: that site right and three loops wrong (6 bytes). Zero-trip loops (5 optimizer temps each, in front of the loops' temps wherever they stand: at the top, at the head of the case, in front of the statement) and four spellings of the `SetText` statement do not separate the two. So sh3.exe's numbering is not ours plus a constant; no device applied.

**Apply to:** A: every function with `for` loops over a variable bound and a re-read / spill difference (the Message handlers); B: every declared-only member with an "emitted by another TU" or "ICF-folded" comment (the callers' register choices across the call); D: `switch` cases that each declare the same local; E: every `x * c1 * c2` float expression and every literal the link level reports as absent from sh3.exe.

## 209. A register that differs for a short optimizer temp with the same IL and the same POP order is a PREFERENCE COUNT: the colour loop hands a node its preference for a register coloured meanwhile only in a pending round, and a loop's saturation round moves with an operand order (an uncoloured operand of the tuple counts as a temp); "two sites that flip together in every numbering state" are one difference and its consequence; repeated loop bodies as `__forceinline` helpers are the same code with another numbering  -- MEASURED (PageUboat `CPageUboat::Message` 0x4602e0: MATCH under a count device with ONE `pri:` force, no source form for the priority unit yet; fableS20 pass, 2026-11-18)

**The row.** Item 208 F left 14 bytes: seven operand orders in the mark loops (item 148) and the record "with 586 .. 649 dead locals all ten loops are sh3.exe's and one other site turns, `m_a78->SetText(m_aac)`: `lea ecx, [eax + 0x3c] / mov eax, [ecx]` for `mov eax, [ecx + 0x3c] / add ecx, 0x3c`, the fold of the pooled `m_a78 + 0x3c` in the address-mode pass; it flips together with the loop at 0xdaf in every state".

**A. Not a fold: one register of one colourer node.** `ilpatch.py --dump` on the two variants (640 dead locals: site wrong; 672: site right) shows the same IL at the `col` stop (`t = [m_a78]; u = lea t + 0x3c; v = [u]; push; ecx = u; call [v + 0xc]`) and at the `local` stop `t` in eax against ecx. `t` is no RegForTemp temp (`c2trace.py` has no line for it) but a colourer node: an optimizer temp with two references. `u` is ecx in both. With `t` = ecx the `lea` is `add ecx, 0x3c` and the scheduler issues the load in front of it with the displacement; with `t` = eax the `lea` stays.

**B. The preference comes from a pending round.** `c2col.py`: the same nodes pop in the same order in both variants, and `t`'s PICK line reads `pref [esi x6]` (cost 0 everywhere: eax, the first of the class list) against `pref [ecx x1; esi x7]` (ecx). `re/experiments/c2probe/colwatch.py` (new: the available set and the preference list of chosen nodes behind every POP / PICK) shows when the counts grow: by one at each PENDING ROUND of the colour loop (the region pass over a marker set or over neighbours left without a register: the `NEW` block of the trace), for every preference of every node still uncoloured. A node's preference for the register of a copy-related node that was coloured since the round before appears in that round and not at the pick. So `t` prefers ecx only when one round lies between the pick of `u` (priority 54) and its own pop (priority 36).
*Signature:* equal IL, equal POP order, a short web (2 .. 3 references) in the first free register of the class list where sh3.exe has the register of its neighbour (`mov r, [m] / lea ecx, [r + d]` for `mov ecx, [m] / .. / add ecx, d`). *Method:* `colwatch.py VARIANT REAL FUNC n,n,..`, then find the round in `c2mark.py` (`SAT` + `MARK` lines).

**C. Where the round comes from: the saturation test and an operand order.** The round in question is the marker at the `cmp` of the loop at 0xdaf (`for (k = i + 1; 7 > k; k++)`, body `GIU()->m_equip[k]` as `[GIU() + (K - this) + p]`). The saturation test (c2-internals "Markers") counts `globals + temps` per tuple, and **an uncoloured candidate that is an operand of the tuple counts as a temp**:
* sh3.exe's order `add t, K / cmp [t + p], 0`: at the `cmp`, `globals 5 temps max(0,1)` while the loop count is coloured (priority 38); saturated only when the loop's `K - this` web is coloured (priority 36, tie 916), i.e. BEHIND the node of A (priority 36, tie 2015: the larger ordinal pops first);
* the other order `add t, p / cmp [t + K], 0`: `K` is uncoloured and in the `cmp`: `globals 5 temps max(0,2)`, saturated at the loop count, the marker set (the web of `i`, the parameters) is a pending round in front of the node of A.
So the site is right exactly when that loop's operand order is wrong, whatever the numbering: a coupling through the colourer, not through a key. **Check:** on the 640 variant `ilpatch.py pri:6477:-1` (the node of A one priority unit lower) is MATCH, `pri:5100:1:2` (the loop's `K` web one unit higher) is MATCH too.
*Rule:* two differences that flip together in every state of a sweep are searched as one mechanism: dump the IL of the second site in both states first; when it is equal, the difference is in the allocator and its inputs are the pop order and the rounds.

**D. What the row needs.** (1) The numbering window of item 208 F (c1 symbol count 3137 .. 3200 for 2551; period 1024). (2) ONE priority unit: the node of A at most 35 or the 0xdaf loop's `K` web at least 37. A's priority is 4 x R of the `if (e)` block (R = 9: the pooled `+ 0x3c` value, `&m_aac`, the node, `fmt`, the `sel == 7 ? 0 : sel` value, `GIU()`, `e`, the x87 value, `this`); the `K` web's is 28 (preheader, R = 7) - 6 + 20 (body, R = 5, W = 2) - 6. Each value is referenced by sh3.exe's instructions, so the unit is a value that is one node more (or less) without an instruction: not found. Measured on top of the count device without a change of the two priorities, or with other code: loop 2 as `k = i + 1; for (; ..)`, `++k`, `1 + i`, `k = i; for (k++; ..)`, the ternary through an int local, the load through a local, `continue`, the inverted ternary, `k = id - 0x700000c` (same code); a slot pointer local, `&& k > i`, `item = m_slots[id - 0x700000d]` (other code); the block with an `int s` for the ternary, `sel = sel == 7 ? 0 : sel`, `if (!e) break;`, `*..m_nameIdx` (same code); `int ty = e->m_type`, a `MenuText*` local, `fmt` nested in the call (other code); a zero-trip loop at six places.

**E. The count is the function's own, and helpers move it.** Referenced in front of `Message`, a dead static function, 40 new globals, 40 string literals and 40 callees shift nothing: c1's symbol count for the key of item 148 is made of the function's locals, the symbols of every inline expansion and its tree temps. An inline one-line setter costs 3 symbols per expansion (40 expansions: the window moves by 96); **the function's repeated loop bodies written as `__forceinline` helpers** (`HideInfo`, three mark loops, two hide loops, six slot resets, two `m_state = 1` loops, and the six deselect loops as `PuSlots(this, a, b)` / `PuEquip(this, a, b)` with `for (int k = a; b > k; k++)`; 30 expansions) **compile to the same code** (the calls with constant bounds fold to the guard-less `do` form that item 208 A wrote by hand) and move the window from 586 .. 649 dead locals to 288 .. 320, i.e. +320 symbols. A plain `inline` helper is not expanded in a caller of this size (item 200), `k < b` in the helper is an unroll candidate (item 208 A). The colourer's nodes, priorities and the coupling of C are unchanged by the helpers, so the style alone closes nothing and was not applied; it is the natural candidate for the window once D (2) is known.
`re/experiments/tieclass/extscan.py` (new) lists, per DIFF row, the small callees that the reports place in another TU (item 208 B's candidates): `GetListTail` 0x4b7950 for MapTools `Fill` (its body in the TU: inlined, 782 bytes; with `__declspec(noinline)`: unchanged, 12 bytes: an external for sh3.exe's object as well), `MenuPage::IsActive`, `GetMenuStringA`, `IsTimeStopped`, `SetDragMoves`, `GetCurrentCareer` for the PageBarracks / PageTorpedo handlers (not run).

**Apply to:** every "one site flips with another" record; every short-web register difference behind an operand-order difference in a loop (fix or force the loop first, then read the site again); every numbering sweep made with dead locals only on a function that repeats loop bodies (the helper style is a second axis of the same sweep).

> **Policy (user decision 2026-11-11):** a MATCH that needs a large FITTED code-neutral device (such as item 92's macros of many zero-trip loops) is allowed, marked FITTED in the source, and must be listed in `re/tools/data/pinned_matches/<image>.json` (address, symbol, tu, device) so `progress.py` reports it separately. Remove the entry when a natural source form replaces the device.
