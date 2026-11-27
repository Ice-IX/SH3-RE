// StabFile.h -- stage-2 file helpers for the category A fixes (Stability.h): replacing a file only once its new
// content is complete.  In every compile (the callers gate them with StabOn()).  CRT (fopen family, rename, remove,
// sprintf) and, for StabCloseAndReplace, kernel32 MoveFileExA / DeleteFileA.
#ifndef STABFILE_H
#define STABFILE_H
#include "Stability.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>

// A2-EXE-06: the suffixes of this build's own temporaries.  No player or tool names a file like this, so
// StabCleanSaveLeftovers touches only what an interrupted save of this build left behind (a player's own
// "MySave.sav.bak" or "crew_config_x.cfg.tmp" stays where it is).  The final names are unchanged.
#define STAB_TMP_SUFFIX ".sh3tmp"
#define STAB_BAK_SUFFIX ".sh3bak"
#define STAB_SUFFIX_LEN 7           // strlen of either suffix

// 1 when the file can be opened for reading (fopen: imported by every image that includes this header)
static int StabFileExists(const char *name)
{
    FILE *f = fopen(name, "rb");
    if (!f)
        return 0;
    fclose(f);
    return 1;
}

// A2-MP-08: 1 when final may be replaced: it does not exist, or it can be opened for writing.  A read-only or
// write-locked file is refused, as the original's fopen(final, "wb") refused it (rename would move it anyway).
static int StabCanReplace(const char *final)
{
    FILE *f = fopen(final, "r+b");     // (opens for writing without changing a byte)
    if (f) {
        fclose(f);
        return 1;
    }
    return !StabFileExists(final);
}

// Puts tmp in place of final: final -> final.sh3bak, tmp -> final, then the .sh3bak is removed.  If the second
// step fails, final is restored from the .sh3bak.  A crash in between leaves final or final.sh3bak (and tmp),
// never nothing.  A final that may not be written (read-only) is not replaced (A2-MP-08).  1 on success.
static int StabReplaceFile(const char *tmp, const char *final)
{
    char bak[0x810];
    if (strlen(final) + STAB_SUFFIX_LEN + 1 > sizeof(bak))
        return 0;
    sprintf(bak, "%s" STAB_BAK_SUFFIX, final);     // A2-EXE-06
    if (!StabCanReplace(final))                    // A2-MP-08
        return 0;
    remove(bak);
    int had = rename(final, bak) == 0;
    if (rename(tmp, final) != 0) {
        if (had)
            rename(bak, final);
        return 0;
    }
    if (had)
        remove(bak);
    return 1;
}

// For writers that may import MoveFileExA (FileManager's CIniFile::SaveFileAs): closes f (the temporary tmp),
// and only when every write and the close succeeded replaces final by it in one step; otherwise the temporary is
// deleted and final stays as it was.  A2-MP-12: ferror, not the FILE's _flag member (which the VS2022 runtime does
// not have); in VC7.1 ferror is a stdio.h macro over the same flag, so the image imports nothing new.
// MoveFileExA refuses a read-only final.  1 on success.
static int StabCloseAndReplace(FILE *f, const char *tmp, const char *final)
{
    int failed = ferror(f) != 0;
    if (fclose(f) != 0)
        failed = 1;
    if (!failed && MoveFileExA(tmp, final, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return 1;
    DeleteFileA(tmp);
    return 0;
}

// SH3A-30: a 24-bit BMP row is padded to a multiple of 4 bytes
static inline int StabBmpStride(int width) { return (width * 3 + 3) & ~3; }
static void StabWriteBmpRows(FILE *f, const void *data, int width, int height)
{
    char pad[4] = { 0, 0, 0, 0 };     // (a local: no static data in the caller's object)
    const char *row = (const char *)data;
    int n = width * 3, extra = StabBmpStride(width) - n;
    for (int y = 0; y < height; y++, row += n) {
        fwrite(row, 1, n, f);
        if (extra)
            fwrite(pad, 1, extra, f);
    }
}

// The in-mission save set of Multiplayer.act's CPageModeC::Load (MP-03 / MP-04 / MP-05): the four files are
// written as <dir>/<name>.<ext>.sh3tmp and replace the old set only when all four are complete, the big .sav
// (the whole message log) last.
//
// A2-MP-01: the commit is all-or-nothing.  Before anything is touched every temporary must exist and every old
// file must be replaceable (A2-MP-08).  Step 1 moves every old file to <name>.<ext>.sh3bak, step 2 moves every
// temporary in, step 3 removes the .sh3bak files.  A failure in step 1 or 2 moves everything back (the new files
// to their temporaries, the old ones from their .sh3bak).  A crash leaves .sh3bak files next to the temporaries;
// StabRecoverSaveSet (from StabCleanSaveLeftovers or StabDiscardSaveSet) finishes it the same way: while one
// temporary is left, step 2 had not finished -> everything back; with none left only step 3 was cut -> the new set
// stays.  This relies on two rules: all four temporaries exist when step 1 begins, and no temporary is removed
// while a .sh3bak of its set exists (StabDiscardSaveSet keeps them then).
static int StabSetPath(char *buf, const char *dir, const char *name, int i, const char *suffix)
{
    const char *const kStabSaveExts[4] = { "rsf", "psc", "isf", "sav" };   // (locals: no data in an unused TU)
    if (strlen(dir) + strlen(name) + strlen(suffix) + 6 > 0x800)           // "/" "." ext NUL
        return 0;
    sprintf(buf, "%s/%s.%s%s", dir, name, kStabSaveExts[i], suffix);
    return 1;
}

// A2-MP-01: finishes an interrupted or failed commit of <dir>/<name> (see above).  Leaves the temporaries for
// the caller.  1 when no .sh3bak of the set is left.
static int StabRecoverSaveSet(const char *dir, const char *name)
{
    char tmp[0x800], fin[0x800], bak[0x800];
    int i, anyBak = 0, anyTmp = 0;
    for (i = 0; i < 4; i++) {
        if (!StabSetPath(tmp, dir, name, i, STAB_TMP_SUFFIX) || !StabSetPath(bak, dir, name, i, STAB_BAK_SUFFIX))
            return 1;
        anyBak |= StabFileExists(bak);
        anyTmp |= StabFileExists(tmp);
    }
    if (!anyBak)
        return 1;
    for (i = 0; i < 4; i++) {
        StabSetPath(tmp, dir, name, i, STAB_TMP_SUFFIX);
        StabSetPath(fin, dir, name, i, "");
        StabSetPath(bak, dir, name, i, STAB_BAK_SUFFIX);
        if (!anyTmp)
            remove(bak);                        // step 2 had finished: the new set is complete
        else if (!StabFileExists(tmp))
            rename(fin, tmp);                   // a new file already moved in goes back to its temporary
    }
    if (anyTmp)
        for (i = 0; i < 4; i++) {
            StabSetPath(fin, dir, name, i, "");
            StabSetPath(bak, dir, name, i, STAB_BAK_SUFFIX);
            rename(bak, fin);                   // the old file back (fails harmlessly where there was none)
        }
    for (i = 0; i < 4; i++) {
        StabSetPath(bak, dir, name, i, STAB_BAK_SUFFIX);
        if (StabFileExists(bak))
            return 0;
    }
    return 1;
}

// 1 when every file was replaced; 0 = the old set is as it was (the temporaries are left for
// StabDiscardSaveSet).
static int StabCommitSaveSet(const char *dir, const char *name)
{
    char tmp[0x800], fin[0x800], bak[0x800];
    int i, j;
    for (i = 0; i < 4; i++) {       // A2-MP-01 / A2-MP-08: refuse before anything is touched
        if (!StabSetPath(tmp, dir, name, i, STAB_TMP_SUFFIX) || !StabSetPath(fin, dir, name, i, "")
            || !StabSetPath(bak, dir, name, i, STAB_BAK_SUFFIX))
            return 0;
        remove(bak);                // a stale .sh3bak of this name: this complete set replaces all of it
        if (StabFileExists(bak) || !StabFileExists(tmp) || !StabCanReplace(fin))
            return 0;
    }
    for (i = 0; i < 4; i++) {       // step 1: the old files aside
        StabSetPath(fin, dir, name, i, "");
        StabSetPath(bak, dir, name, i, STAB_BAK_SUFFIX);
        if (rename(fin, bak) != 0 && StabFileExists(fin))
            goto back;
    }
    for (i = 0; i < 4; i++) {       // step 2: the new ones in
        StabSetPath(tmp, dir, name, i, STAB_TMP_SUFFIX);
        StabSetPath(fin, dir, name, i, "");
        if (rename(tmp, fin) != 0) {
            for (j = 0; j < i; j++) {   // the new files already in go back to their temporaries
                StabSetPath(tmp, dir, name, j, STAB_TMP_SUFFIX);
                StabSetPath(fin, dir, name, j, "");
                rename(fin, tmp);
            }
            goto back;
        }
    }
    for (i = 0; i < 4; i++) {       // step 3
        StabSetPath(bak, dir, name, i, STAB_BAK_SUFFIX);
        remove(bak);
    }
    return 1;
back:
    for (j = 0; j < 4; j++) {       // the old files back from their .sh3bak
        StabSetPath(fin, dir, name, j, "");
        StabSetPath(bak, dir, name, j, STAB_BAK_SUFFIX);
        rename(bak, fin);
    }
    StabRecoverSaveSet(dir, name);  // (only if a rename back failed: as after a crash)
    return 0;
}

// A failed save: the temporaries are removed, the old set stays as it was.  A2-MP-01: a commit left unfinished
// is finished first, and while a .sh3bak is left the temporaries stay (the next StabCleanSaveLeftovers retries).
static void StabDiscardSaveSet(const char *dir, const char *name)
{
    char tmp[0x800];
    if (!StabRecoverSaveSet(dir, name))
        return;
    for (int i = 0; i < 4; i++) {
        if (!StabSetPath(tmp, dir, name, i, STAB_TMP_SUFFIX))
            return;
        remove(tmp);
    }
}

// The leftovers of an interrupted save in the CURRENT folder (a save folder: a career patrol folder or
// SingleMissions; never data\cfg, whose save.tmp / replay.tmp are the game's own working files).  A2-EXE-06: only
// this build's own temporaries are touched (STAB_TMP_SUFFIX / STAB_BAK_SUFFIX):
//   <x>.<rsf|psc|isf|sav>.sh3bak / .sh3tmp   the in-mission save set: StabDiscardSaveSet(".", <x>) (an interrupted
//                                             commit is finished, then the temporaries go)
//   <x>.<ext>.sh3tmp                         any other: an unfinished temporary of StabCloseAndReplace (it replaces
//                                             in one step, so the old file is still in place) -> remove
//   <x>.<ext>.sh3bak                         any other (no writer makes one): without <x>.<ext> put it back,
//                                             with it remove it
// Called before the save list of the folder is read, so no leftover is shown as a save.
static void StabCleanSaveLeftovers()
{
    WIN32_FIND_DATAA fd;
    for (int pass = 0; pass < 2; pass++) {          // the .sh3bak files first (they may restore a final file)
        const char *suffix = pass == 0 ? STAB_BAK_SUFFIX : STAB_TMP_SUFFIX;
        char pattern[16];
        sprintf(pattern, "*%s", suffix);
        HANDLE h = FindFirstFileA(pattern, &fd);
        if (h == INVALID_HANDLE_VALUE)
            continue;
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                continue;
            char final[MAX_PATH];
            size_t n = strlen(fd.cFileName);
            if (n <= STAB_SUFFIX_LEN || n - STAB_SUFFIX_LEN >= sizeof(final)
                || !StabIEq(fd.cFileName + n - STAB_SUFFIX_LEN, suffix))     // (the long name itself ends so)
                continue;
            memcpy(final, fd.cFileName, n - STAB_SUFFIX_LEN);
            final[n - STAB_SUFFIX_LEN] = 0;         // <x>.<ext>
            char *dot = strrchr(final, '.');
            if (dot && dot != final && (StabIEq(dot + 1, "rsf") || StabIEq(dot + 1, "psc") || StabIEq(dot + 1, "isf")
                                        || StabIEq(dot + 1, "sav"))) {
                *dot = 0;                           // <x>
                StabDiscardSaveSet(".", final);
            } else if (pass == 0 && GetFileAttributesA(final) == INVALID_FILE_ATTRIBUTES)
                MoveFileExA(fd.cFileName, final, 0);
            else
                DeleteFileA(fd.cFileName);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
}
#endif  // STABFILE_H
