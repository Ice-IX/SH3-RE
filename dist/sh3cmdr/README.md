# SH3 Commander patch

SH3 Commander 3.2.0.203 (as shipped with GWX and OneAlex) finds the game's folder in My Documents
(`SH3` for the original game, `KC` for GWX) by reading three bytes at a fixed offset of `FileManager.dll`.
Our `FileManager.dll` takes that name from `communitypatches.ini` (`[Misc] UserFolderName`) instead, so
an unpatched SH3 Commander looks for the careers and saves in the wrong folder.

`patch_sh3cmdr.py` changes `SH3Cmdr.exe` so that it picks the name with the game's rules:

| `communitypatches.ini` next to `sh3.exe` | Folder |
|---|---|
| missing, or `[General] Enabled = 0 / false / off / no` | `SH3` |
| `[Misc] UserFolderName`, else `[GWX] UserFolderName` | that name |
| neither key | `KC` (the GWX default) |
| a name that is not one valid folder name (empty, more than 15 characters, `\ / : * ? " < > \|`, `..`) | `SH3` |

The ini is read from the game folder SH3 Commander is pointed at (its `SH3Cmdr.ini`, `SH3Location`).

## Use

Needs Python 3, nothing else. Close SH3 Commander first.

```
python patch_sh3cmdr.py "C:\Games\Silent Hunter III\SH3 Commander\SH3Cmdr.exe"           (patch in place)
python patch_sh3cmdr.py "...\SH3Cmdr.exe" --check            (only say whether it is patched / patchable)
python patch_sh3cmdr.py "...\SH3Cmdr.exe" --out X.exe        (write the patched program to X.exe instead)
```

Patching in place keeps the original as `SH3Cmdr.exe.orig`. **Undo:** delete `SH3Cmdr.exe` and rename
`SH3Cmdr.exe.orig` back. Running the script on a patched copy does nothing.

The script accepts only SH3 Commander 3.2.0.203 (GWX's and OneAlex's copies are the same program); any
other file is left alone with the reason. It contains none of SH3 Commander's code: the original bytes it
replaces are checked by SHA-256.

## What it changes

A new code section `.cpufold` at the end of the file holds the routine of `src\cmdr_userfolder.c`
(no imports of its own: it calls `GetPrivateProfileStringA` and `GetFileAttributesA` through SH3
Commander's import table). The 98 bytes that opened `FileManager.dll` and read the name are replaced
by a call to it.

## The sources

| File | What |
|---|---|
| `src\cmdr_userfolder.c` | The added routine (the game's rules: `CommunityPatches.cpp` Load, Apply, ParseBool, ValidUserFolderName). |
| `src\build_blob.cmd` | Builds it with the VC7.1 toolchain (`build_blob.cmd [TOOLS]`) into `src\out\`. |
| `src\make_blob.py` | Moves the built code to its address in SH3Cmdr.exe and writes it into `patch_sh3cmdr.py` (needs `pefile`). |
| `src\emulate_test.py` | `emulate_test.py PATCHED.exe WORK_DIR`: runs the patched code in Unicorn against test ini files (needs `unicorn`). |
