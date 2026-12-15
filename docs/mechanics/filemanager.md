# File handling (FileManager.dll)

FileManager.dll is the file layer every other image uses: path helpers, the "folder manager"
(virtual folders mapped to directories or archives), two archive formats, the ini/config file
class (plain or scrambled), a buffered file class, a text tokenizer and the per-user paths.
Source: `src/silenthunter_root/silenthunter3/src/FileManager/` (public header `FileManager.h`;
reconstruction notes in `TU_MAP.md` and `re/archive/docs/filemanager.md`). The reference binary is
the Steam `FileManager.dll` (the GWX copy is patched).

| Source file | Contents |
|---|---|
| `FileManager.cpp` | exported file API (EnumFiles, FileRead, FileWrite, ReadBinaryFile, LoadTgaTexture, ...) and the dispatch to the protocols |
| `FolderManager.cpp` | `CFolderManager`, the virtual folder map |
| `LocalProto.cpp` | `CLocalProto`, files on disk below a root |
| `Archive.cpp` | `CArchiveProto`, read-only single-file archives |
| `BigFile.cpp` | `CBigFileManager`, the .BFI/.BFD big files |
| `IniFile.cpp`, `IniFileData.h` | `CIniFile` (ini files) and `CTextFile` (tokenizer) |
| `CfgCrypt.cpp` | `CCfgCrypt`, the scrambler of "crypted" config files |
| `StdFile.cpp` | `CStdFile`, whole-file buffered reads and writes |
| `fmutil.cpp` | string/path helpers, file blocks, memory, little-endian accessors |
| `UserPath.cpp` | user, data, career and save-load paths |

## Paths

* Paths are char buffers of 0x100 bytes (255 characters); the helpers truncate silently.
* Either separator is accepted; `ConvertToLocalPath` turns every `\` into `/` and the DLL builds
  paths with `/` (Windows accepts both).
* Path comparison (`IsPathEqual`) ignores case, treats `/` and `\` as equal and ignores a
  trailing separator.
* `PathCmpWildcard` is a stub that accepts every name, so masks only work where Windows applies
  them (`_findfirst` in `CLocalProto::EnumItems`).

## Resolving a path: the folder manager

All functions of the exported file API (`ExistFile`, `FileGetSize`, `FileRead`, `FileWriteEx`,
`FileWrite`, `RemoveFile`, `FileGetPath`, `EnumFiles`, `EnumFolders`, `ReadBinaryFile`, the
file-name form of `LoadTgaTexture`) first resolve the path with `FileGetInfo`:

1. Without a folder manager (`SetFolderManager` never called, or called with 0) the path is
   taken as a plain local path relative to the current directory.
2. With a `CFolderManager`, the directory part of the path is split into the **longest leading
   part that is the name of a mapped folder** and the rest. If no prefix matches, the whole path
   belongs to the map named `""`, if one exists; otherwise the lookup fails.
3. A mapping (`FolderAddPath(name, type, archive, root)`, at most 128) has a type: **1** = local
   directory `root` (handled by `CLocalProto`), **3** = an archive whose path is `root`
   (handled by `CArchiveProto`). The third argument is stored but not used by any lookup.
4. Several mappings may use the same name: they form a **search path in registration order**.
   Reads and existence checks use the first mapping that has the file; writes (`check` = false)
   always go to the first mapping of the folder. `EnumFiles`/`EnumFolders` merge the listings
   of all mappings and drop names already listed by an earlier one (case-insensitive).

Whether and how sh3.exe installs a folder manager is not visible in this DLL.

### Read/write contract

`FileRead(file, offset, size, &data)` reads `size` bytes from `offset` (size 0 = to the end;
the size is clamped to the file) into `*data`, allocating the buffer with `FileMemAlloc` when
`*data` is null; it returns the byte count or -1. An empty local file cannot be read (offset 0
is not below its size). `FileWriteEx` writes an array of `SFileBlock {data, size}` in order to a
newly created file (local folders only; archives are read-only and return -1).

`ReadBinaryFile`, `WriteBinaryFile` (plain disk path, optional append) and the file form of
`LoadTgaTexture` report the byte count to the **progress callback** (`SetFileCallback(obj,
param)`: `obj->Message(param, bytes, 0)`), as does every ini file load; presumably this drives
a loading indicator. `LoadTgaTexture` returns the Kernel texture of that name if it is already
loaded; otherwise it reads the file through the folder manager and hands the memory image to
Kernel's texture manager.

## Archives (CArchiveProto)

A single-file archive, registered with `AddArchive(path)` (at most 16, matched
case-insensitively), read with an empty root, i.e. relative to the current directory:

* bytes 0..0x7cff: the index. A 16-byte header whose u32 at +0x0c is the file count (at most
  799), then 0x28-byte entries `{u32 id, u32 size, char name[0x20]}`;
* from 0x7d00: the file data. Each file starts at the running sum of the previous sizes,
  each rounded up to a multiple of 4 bytes.

`LoadIndex(name, true)` reads the index (it must be loaded before anything can be found);
`LoadData(name, true)` loads the whole data part into memory. Without the data in memory a
read goes straight to the archive file. `GetFileData` returns a pointer into the loaded data
(no copy). File names inside an archive are flat (no folders) and limited to 31 characters;
lookups are case-insensitive. Note the return values of LoadIndex/LoadData: true means "nothing
to do" (already in the requested state), a successful load returns false.

## Big files (.BFI/.BFD)

A second, independent archive mechanism, reached through `CIBigFileManager::ms_pIBFManager`
(created when the DLL loads). sh3.exe opens the terrain this way:
`OpenBigFile("Data/Terrain/Data/TerrainData.BFI", true)` (game/Terrain.cpp).

* `.BFI` (index): u32 file count, then per file the path (0-terminated) and a u32 size. Offsets
  are not stored: each file starts in the `.BFD` at the sum of the sizes before it, unpadded.
* `.BFD` (data): the files' bytes back to back. The data file is the index path with the
  extension replaced by "BFD".
* With `useDir`, the stored names are prefixed with the index file's directory, so files are
  looked up by their full path (e.g. `data/terrain/data/<file>`).
* Names are normalised to lower case with `/`; lookups apply the same normalisation, so they are
  case-insensitive and accept either separator.
* All archives share one `std::map` keyed by a 32-bit name hash `h = h * 33 + c` (starting at 0).
  Only the hash is compared: two names with the same hash collide, and the entry registered
  first wins (std::map::insert does not replace).
* `FileRead` opens the `.BFD`, seeks and reads on every call (same contract as `FileRead`
  above, buffer allocated with `new` when `*data` is null).

`CreateBigFile(name, srcDir, outDir)` builds such a pair from a directory tree (a tool function).

## Ini and config files (CIniFile)

`CIniFile` loads a whole file into memory; `Get*`/`Set*` work on the memory copy and `SaveFile`
writes it back (only when modified, unless forced). The format:

* `[section]` lines, `key=value` lines, `;` starts a comment to the end of the line. Comments
  are kept (per section and per entry) and written back. A comment line before the first
  section creates a nameless section; `key=value` lines before the first section are dropped.
* `|` in a value stands for a newline (converted on load and on save).
* Section and key names are **case-sensitive** (strcmp, hash `h * 33 + c`). Lookups are
  accelerated: the last section/entry found and its successor are tried first, then a hash
  index (sections) or a linear search (entries).
* Typed accessors: `Int` (atoi/itoa), `Float`/`Double` (written with `%f`), `YesNo` ("Yes"/"No")
  and `Bool` ("true"/"false"), compared case-insensitively, anything else reads as false. A getter
  returns its default when the key is missing or the text does not fit (0x20 bytes for most,
  0x40 for Double).
* `DeleteEntry` empties the entry but leaves a blank line in its place.
* `CIniFile::GetIniFile(path, crypted)` shares one instance per path string (cached in a Kernel
  reference list); `CloseAllIniFiles` deletes them without saving.
* Lines are limited to 0x2b0c bytes.

### Scrambled ("crypted") files: CCfgCrypt

A crypted file starts with the byte 0xAE and one random seed byte. Every following byte is
encoded by `CCfgCrypt::EncodeChar`: xor with the next byte of three cycling key tables of 29, 39
and 41 bytes (combined period 46,371 bytes), then xor with the previous cipher byte (byte-wise
chaining; the seed byte is the initial "previous byte"). Decoding reverses the two steps.
Loading detects the 0xAE marker by itself, so a crypted file opens even when the caller asked
for a plain one; a `CIniFile` created as crypted refuses a plain file.

While a crypted file is in memory, its names, values and comments are additionally kept
scrambled with `EncodeString`: a byte substitution table followed by an xor with a per-position
table (position mod 256), skipped where it would produce a 0 byte so that strings keep their
length and termination. Lookups scramble the requested name first; `GetPrivateProfileString`
returns plain text, but the `...Ptr` getters return the stored (scrambled) string. The tables
are in `CfgCrypt.cpp`.

## CStdFile

A whole-file buffer on top of the folder manager. Read mode (1) loads the whole file at `Open`
(into the caller's buffer, if one is given); `Read`, `GetChar`, `UngetChar`, `ReadTextLine`
(lines without `\r\n`, at most 0x1fe characters), `Seek`, `Tell` work in memory. Write mode (2)
collects output in up to 128 blocks of 0x7d00 bytes (at most 4,096,000 bytes, or the caller's
buffer) and writes the file in one `FileWriteEx` at `Close`.

## CTextFile

A line tokenizer over a `FILE*`. `SetSeparator(words, seps2, seps3, callback)` defines the
character classes: `words` (plus tab and newline) separate words, a run of `seps2` characters
forms a word of its own, every `seps3` character is a one-character word, and `callback`
characters are passed to the virtual `Callback`. `NewLine` reads one line (at most 255
characters, 39 words); `GetWordNo(i)` (1-based), `GetIntNo`, `GetFloatNo`, `GetBoolNo`,
`IsWordNo` (case-insensitive) access the words.

## User paths

`SetUserPath` (called by sh3.exe at start-up) builds and creates:

* user path: `<My Documents>\SH3` (via `SHGetFolderPathA(CSIDL_PERSONAL | CSIDL_FLAG_CREATE)`);
* data path: `<user path>\data\cfg` (despite the name, the config folder);
* it clears the player, save-load path and save-load file.

`SetCurrentPlayer(name)` sets the player path to `<data path>/Careers/<name>`. The save-load
path and file are plain string slots set by the game. sh3.exe copies `data\cfg\main.cfg` to the
user's `data\cfg` folder on first start and reads its settings from there (SH3/Main.cpp).

## Open points

* How sh3.exe sets up the folder manager and which archives (if any) it registers is not shown
  by this DLL.
* `CFolderManager`'s capacity check in `EnumItems` only stops the current mapping's listing; the
  next mapping may write one more item (behaviour of the original code).
* `SetUserPath` uses an uninitialised buffer when `shfolder.dll` is missing.
