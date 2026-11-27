// StabFile.h -- stage-2 file helpers for the category A fixes (Stability.h): replacing a file only once its new
// content is complete.  In every compile (the callers gate them with StabOn()).  CRT (fopen family, rename, remove,
// sprintf) and, for StabCloseAndReplace, kernel32 MoveFileExA / DeleteFileA.
#ifndef STABFILE_H
#define STABFILE_H
#include "Stability.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>

// Puts tmp in place of final: final -> final.bak, tmp -> final, then the .bak is removed.  If the second step
// fails, final is restored from the .bak.  A crash in between leaves final or final.bak (and tmp), never
// nothing.  1 on success.
static int StabReplaceFile(const char *tmp, const char *final)
{
    char bak[0x810];
    if (strlen(final) + 5 > sizeof(bak))
        return 0;
    sprintf(bak, "%s.bak", final);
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
// deleted and final stays as it was.  The stream's error flag is read directly (_IOERR: no ferror import).
// 1 on success.
static int StabCloseAndReplace(FILE *f, const char *tmp, const char *final)
{
    int failed = (f->_flag & _IOERR) != 0;
    if (fclose(f) != 0)
        failed = 1;
    if (!failed && MoveFileExA(tmp, final, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return 1;
    DeleteFileA(tmp);
    return 0;
}

// The leftovers of an interrupted save in the CURRENT folder (a save folder: a career patrol folder or
// SingleMissions; never data\cfg, whose save.tmp / replay.tmp are the game's own working files).  Only names
// "<x>.<ext>.tmp" / "<x>.<ext>.bak" with a save extension are touched:
//   <x>.<ext>.bak  without <x>.<ext>: StabReplaceFile was cut between its two renames -> put the old file back;
//                  with <x>.<ext>: the replace finished -> remove the .bak;
//   <x>.<ext>.tmp  an unfinished or uncommitted temporary (the old file, if any, is still in place) -> remove.
// Called before the save list of the folder is read, so no leftover is shown as a save.
static int StabIsSaveExt(const char *ext)
{
    const char *const kExts[] = { "sav", "isf", "psc", "rsf", "cfg", "map", "hlm", "nav", "wea", "rad", "son",
                                  "wat", "dte", "msf", "nop" };
    for (int i = 0; i < (int)(sizeof(kExts) / sizeof(kExts[0])); i++)
        if (!_stricmp(ext, kExts[i]))
            return 1;
    return 0;
}

static void StabCleanSaveLeftovers()
{
    WIN32_FIND_DATAA fd;
    for (int pass = 0; pass < 2; pass++) {          // the .bak files first (they may restore a final file)
        const char *suffix = pass == 0 ? ".bak" : ".tmp";
        char pattern[8];
        sprintf(pattern, "*%s", suffix);
        HANDLE h = FindFirstFileA(pattern, &fd);
        if (h == INVALID_HANDLE_VALUE)
            continue;
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                continue;
            char final[MAX_PATH];
            size_t n = strlen(fd.cFileName);
            if (n <= 4 || n - 4 >= sizeof(final))
                continue;
            memcpy(final, fd.cFileName, n - 4);
            final[n - 4] = 0;                       // <x>.<ext>
            const char *dot = strrchr(final, '.');
            if (!dot || dot == final || !StabIsSaveExt(dot + 1))
                continue;
            if (pass == 0 && GetFileAttributesA(final) == INVALID_FILE_ATTRIBUTES)
                MoveFileExA(fd.cFileName, final, 0);
            else
                DeleteFileA(fd.cFileName);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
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
// written as <dir>/<name>.<ext>.tmp and replace the old set only when all four are complete, the big .sav
// (the whole message log) last.  1 when every file was replaced.

static int StabCommitSaveSet(const char *dir, const char *name)
{
    const char *const kStabSaveExts[4] = { "rsf", "psc", "isf", "sav" };   // (locals: no data in an unused TU)
    char tmp[0x800], fin[0x800];
    int ok = 1;
    for (int i = 0; i < 4; i++) {
        if (strlen(dir) + strlen(name) + 16 > sizeof(tmp))
            return 0;
        sprintf(fin, "%s/%s.%s", dir, name, kStabSaveExts[i]);
        sprintf(tmp, "%s.tmp", fin);
        if (!StabReplaceFile(tmp, fin))
            ok = 0;
    }
    return ok;
}

// A failed save: the temporaries are removed, the old set stays as it was.
static void StabDiscardSaveSet(const char *dir, const char *name)
{
    const char *const kStabSaveExts[4] = { "rsf", "psc", "isf", "sav" };
    char tmp[0x800];
    for (int i = 0; i < 4; i++) {
        if (strlen(dir) + strlen(name) + 16 > sizeof(tmp))
            return;
        sprintf(tmp, "%s/%s.%s.tmp", dir, name, kStabSaveExts[i]);
        remove(tmp);
    }
}
#endif  // STABFILE_H
