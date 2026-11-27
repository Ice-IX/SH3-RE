// StabFile.h -- stage-2 file helpers for the category A fixes (Stability.h): replacing a file only once its new
// content is complete.  STAB_ENABLED builds only (empty otherwise).  CRT (fopen family, rename, remove,
// sprintf) and, for StabCloseAndReplace, kernel32 MoveFileExA / DeleteFileA.
#ifndef STABFILE_H
#define STABFILE_H
#include "Stability.h"
#ifdef STAB_ENABLED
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
#endif
#endif  // STABFILE_H
