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

// The in-mission save set of Multiplayer.act's CPageModeC::Load (MP-03 / MP-04 / MP-05): the files are written
// as <file>.sh3tmp and replace the old set only when the save is complete, the big .sav (the whole message log)
// last.
//
// A3-FIX-01: the set is every file a save writes, not only the four Multiplayer writes itself:
//   crew_config_<name>.cfg, <name>.msf                 sh3.exe, before the save command (PageSaveInGame.cpp)
//   <name>.map                                         CMapTools::InstantSave (Menu/MapTools.cpp)
//   <name>.hlm .nav .wea .rad .son .wat                CGameInfo::InstantSave (game/gameinfo.cpp)
//   <name>.rsf .psc .isf .sav                          Multiplayer (the core: a commit needs all four)
// The side files are optional: one without a temporary is not part of the commit and stays as it is (the
// original leaves an old message list in place when the new one is empty, and writes the .msf only for a
// single mission).  A zero-length <name>.map.sh3tmp means "this save has no map file" (the original deletes the
// old .map before it writes): the commit removes the old one and moves nothing in.
// Every writer asks StabSaveSetUsesTmp(dir, name), so all of them agree on the temporary names or all write in
// place as the original does.
//
// A2-MP-01: the commit is all-or-nothing.  Before anything is touched every core temporary must exist and every
// old file must be replaceable (A2-MP-08).  Step 1 moves every old file to <file>.sh3bak (a file that has no old
// version gets a small marker as its .sh3bak, so a rollback knows the new file has to go), step 2 moves every
// temporary in, step 3 removes the .sh3bak files.  A failure in step 1 or 2 moves everything back (the new files
// to their temporaries, the old ones from their .sh3bak).  A crash leaves .sh3bak files next to the temporaries;
// StabRecoverSaveSet (from StabCleanSaveLeftovers, StabDiscardSaveSet or the next save) finishes it the same way:
// while one temporary is left, step 2 had not finished -> everything back; with none left only step 3 was cut ->
// the new set stays.  This relies on two rules: all core temporaries exist when step 1 begins, and no temporary is
// removed or written while a .sh3bak of its set exists (StabDiscardSaveSet keeps them then; A3-FIX-02: a save
// does not begin then).
#define STAB_SET_FILES 13
#define STAB_SET_MAP   2            // the file whose empty temporary means "no file"
#define STAB_SET_RSF   9            // (may be empty: writer B without a file, A2-MP-06)
#define STAB_SET_CORE  9            // the first of the four core files
#define STAB_NOFILE_MARK "SH3NOFILE"

// A3-FIX-01: 1 when the save <dir>/<name> is written as temporaries and committed at the end: the fixes are on
// and the longest temporary name (<dir>/crew_config_<name>.cfg.sh3tmp) stays under 0x100, the longest name
// CIniFile takes (IniFile.cpp CreateIniData / SaveFileAs) and under MAX_PATH; otherwise every writer writes in
// place as the original does.
static int StabSaveSetUsesTmp(const char *dir, const char *name)
{
    return StabOn() && strlen(dir) + strlen(name) + 17 + STAB_SUFFIX_LEN < 0x100;   // "/crew_config_" ".cfg"
}

static int StabSetPath(char *buf, const char *dir, const char *name, int i, const char *suffix)
{
    const char *const kStabSaveExts[STAB_SET_FILES] = { "cfg", "msf", "map", "hlm", "nav", "wea", "rad", "son",
                                                        "wat", "rsf", "psc", "isf", "sav" };   // (locals: no data in an unused TU)
    if (strlen(dir) + strlen(name) + strlen(suffix) + 22 > 0x800)          // "/crew_config_" "." ext NUL
        return 0;
    sprintf(buf, i == 0 ? "%s/crew_config_%s.%s%s" : "%s/%s.%s%s", dir, name, kStabSaveExts[i], suffix);
    return 1;
}

// 1 when the file exists and has no byte
static int StabFileEmpty(const char *name)
{
    char c;
    FILE *f = fopen(name, "rb");
    if (!f)
        return 0;
    int n = (int)fread(&c, 1, 1, f);
    fclose(f);
    return n == 0;
}

// A3-FIX-01: the .sh3bak of a file that had no old version (step 1).  1 when written.
static int StabWriteNoFileMark(const char *bak)
{
    FILE *f = fopen(bak, "wb");
    if (!f)
        return 0;
    int ok = fwrite(STAB_NOFILE_MARK, 1, sizeof(STAB_NOFILE_MARK) - 1, f) == sizeof(STAB_NOFILE_MARK) - 1;
    if (fclose(f) != 0)
        ok = 0;
    if (!ok)
        remove(bak);
    return ok;
}

// 1 when bak is such a marker.  A marker cut short by a crash counts too; an empty .sh3bak does, except the
// .rsf's, whose old file may have been empty (restoring an empty .rsf where there was none harms nothing).
static int StabIsNoFileMark(const char *bak, int i)
{
    char buf[sizeof(STAB_NOFILE_MARK) + 1];
    FILE *f = fopen(bak, "rb");
    if (!f)
        return 0;
    size_t n = fread(buf, 1, sizeof(buf), f);
    fclose(f);
    if (n == 0)
        return i != STAB_SET_RSF;
    for (size_t k = 0; k < n; k++)
        if (k >= sizeof(STAB_NOFILE_MARK) - 1 || buf[k] != STAB_NOFILE_MARK[k])
            return 0;
    return 1;
}

// The old file back from its .sh3bak (a marker: there was none, the marker goes)
static void StabRestoreBak(const char *bak, const char *fin, int i)
{
    if (StabIsNoFileMark(bak, i))
        remove(bak);
    else
        rename(bak, fin);
}

// A2-MP-01: finishes an interrupted or failed commit of <dir>/<name> (see above).  Leaves the temporaries for
// the caller.  1 when no .sh3bak of the set is left.
static int StabRecoverSaveSet(const char *dir, const char *name)
{
    char tmp[0x800], fin[0x800], bak[0x800];
    int i, anyBak = 0, anyTmp = 0;
    for (i = 0; i < STAB_SET_FILES; i++) {
        if (!StabSetPath(tmp, dir, name, i, STAB_TMP_SUFFIX) || !StabSetPath(bak, dir, name, i, STAB_BAK_SUFFIX))
            return 1;
        anyBak |= StabFileExists(bak);
        anyTmp |= StabFileExists(tmp);
    }
    if (!anyBak)
        return 1;
    for (i = 0; i < STAB_SET_FILES; i++) {
        StabSetPath(tmp, dir, name, i, STAB_TMP_SUFFIX);
        StabSetPath(fin, dir, name, i, "");
        StabSetPath(bak, dir, name, i, STAB_BAK_SUFFIX);
        if (!anyTmp)
            remove(bak);                        // step 2 had finished: the new set is complete
        else if (StabFileExists(bak)) {
            // A3-FIX-02: only a file whose old version is aside can be a new one (the commit moved it in); a file
            // without a .sh3bak was not part of that commit and is never moved (the old rule moved every final
            // without a temporary, a good old file among them, to a .sh3tmp that the discard then deleted)
            if (!StabFileExists(tmp))
                rename(fin, tmp);               // a new file already moved in goes back to its temporary
            else if (StabFileExists(fin))
                remove(bak);                    // (no commit leaves all three: the file in place stays, the stale
                                                // copy goes, so that the name is not refused for good)
            StabRestoreBak(bak, fin, i);        // the old file back
        }
    }
    for (i = 0; i < STAB_SET_FILES; i++) {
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
    char part[STAB_SET_FILES];      // A3-FIX-01: 1 = the file has a temporary (it is part of this commit), 2 = moved in
    int i, j;
    for (i = 0; i < STAB_SET_FILES; i++) {      // A2-MP-01 / A2-MP-08: refuse before anything is touched
        if (!StabSetPath(tmp, dir, name, i, STAB_TMP_SUFFIX) || !StabSetPath(fin, dir, name, i, "")
            || !StabSetPath(bak, dir, name, i, STAB_BAK_SUFFIX))
            return 0;
        part[i] = (char)StabFileExists(tmp);
        // A3-FIX-02: nothing is removed here.  The old pre-check removed a stale .sh3bak of each file while it
        // was still checking the next ones; a .sh3bak means an unfinished commit, which StabRecoverSaveSet has to
        // finish first (CPageModeC::Load does, and fails the save when it cannot), so the commit refuses.
        if (StabFileExists(bak) || (i >= STAB_SET_CORE && !part[i]) || (part[i] && !StabCanReplace(fin)))
            return 0;
    }
    for (i = 0; i < STAB_SET_FILES; i++) {      // step 1: the old files aside
        if (!part[i])
            continue;
        StabSetPath(fin, dir, name, i, "");
        StabSetPath(bak, dir, name, i, STAB_BAK_SUFFIX);
        if (rename(fin, bak) != 0 && (StabFileExists(fin) || !StabWriteNoFileMark(bak)))
            goto back;
    }
    for (i = 0; i < STAB_SET_FILES; i++) {      // step 2: the new ones in
        if (!part[i])
            continue;
        StabSetPath(tmp, dir, name, i, STAB_TMP_SUFFIX);
        StabSetPath(fin, dir, name, i, "");
        if (i == STAB_SET_MAP && StabFileEmpty(tmp) ? remove(tmp) != 0 : rename(tmp, fin) != 0) {
            for (j = 0; j < i; j++) {   // the new files already in go back to their temporaries
                if (part[j] != 2)
                    continue;
                StabSetPath(tmp, dir, name, j, STAB_TMP_SUFFIX);
                StabSetPath(fin, dir, name, j, "");
                rename(fin, tmp);
            }
            goto back;
        }
        part[i] = 2;
    }
    for (i = 0; i < STAB_SET_FILES; i++) {      // step 3
        StabSetPath(bak, dir, name, i, STAB_BAK_SUFFIX);
        remove(bak);
    }
    return 1;
back:
    for (j = 0; j < STAB_SET_FILES; j++) {      // the old files back from their .sh3bak
        StabSetPath(fin, dir, name, j, "");
        StabSetPath(bak, dir, name, j, STAB_BAK_SUFFIX);
        if (StabFileExists(bak))
            StabRestoreBak(bak, fin, j);
    }
    StabRecoverSaveSet(dir, name);  // (only if a rename back failed: as after a crash)
    return 0;
}

// A failed save: the temporaries are removed, the old set stays as it was.  A2-MP-01: a commit left unfinished
// is finished first, and while a .sh3bak is left the temporaries stay (the next StabCleanSaveLeftovers retries).
// A3-FIX-02: 0 then (the caller must not begin a save of this name), else 1.
static int StabDiscardSaveSet(const char *dir, const char *name)
{
    char tmp[0x800];
    if (!StabRecoverSaveSet(dir, name))
        return 0;
    for (int i = 0; i < STAB_SET_FILES; i++) {
        if (!StabSetPath(tmp, dir, name, i, STAB_TMP_SUFFIX))
            return 1;
        remove(tmp);
    }
    return 1;
}

// A3-FIX-01, for sh3.exe after a save command that succeeded: a side file still waiting as a temporary (the
// save was written by a Multiplayer.act without the set commit) is put in place one by one.  With this build's
// Multiplayer.act there is none left and nothing happens.
static void StabFinishSideFiles(const char *dir, const char *name)
{
    char tmp[0x800], fin[0x800];
    for (int i = 0; i < STAB_SET_CORE; i++) {
        if (!StabSetPath(tmp, dir, name, i, STAB_TMP_SUFFIX) || !StabSetPath(fin, dir, name, i, ""))
            return;
        if (!StabFileExists(tmp))
            continue;
        if (i == STAB_SET_MAP && StabFileEmpty(tmp)) {
            remove(fin);
            remove(tmp);
        } else if (!StabReplaceFile(tmp, fin))
            remove(tmp);
    }
}

// A3-FIX-01: copies src to dst (the crew file's temporary starts as a copy of the old file, because
// CGameInfo::SaveCrewFile reads the existing file before it writes).  fopen family only.  1 when copied.
static int StabCopyFile(const char *src, const char *dst)
{
    char buf[0x1000];
    FILE *in = fopen(src, "rb");
    if (!in)
        return 0;
    FILE *out = fopen(dst, "wb");
    if (!out) {
        fclose(in);
        return 0;
    }
    int ok = 1;
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), in)) != 0)
        if (fwrite(buf, 1, n, out) != n) {
            ok = 0;
            break;
        }
    if (ferror(in))
        ok = 0;
    fclose(in);
    if (fclose(out) != 0)
        ok = 0;
    if (!ok)
        remove(dst);
    return ok;
}

// The leftovers of an interrupted save in the CURRENT folder (a save folder: a career patrol folder or
// SingleMissions; never data\cfg, whose save.tmp / replay.tmp are the game's own working files).  A2-EXE-06: only
// this build's own temporaries are touched (STAB_TMP_SUFFIX / STAB_BAK_SUFFIX):
//   <x>.<ext of the set>.sh3bak / .sh3tmp    the in-mission save set (A3-FIX-01: the side files' names too, and
//   crew_config_<x>.cfg.sh3bak / .sh3tmp     the crew file): StabDiscardSaveSet(".", <x>) (an interrupted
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
            const char *set = 0;                    // <x> when the file belongs to a save set
            if (dot && dot != final) {
                const char *const kExts[STAB_SET_FILES - 1] = { "msf", "map", "hlm", "nav", "wea", "rad", "son", "wat",
                                                                "rsf", "psc", "isf", "sav" };
                int k;
                for (k = 0; k < STAB_SET_FILES - 1 && !StabIEq(dot + 1, kExts[k]); k++)
                    ;
                if (k < STAB_SET_FILES - 1)
                    set = final;
                else if (StabIEq(dot + 1, "cfg") && dot - final > 12) {     // A3-FIX-01: crew_config_<x>.cfg
                    char head[13];
                    memcpy(head, final, 12);
                    head[12] = 0;
                    if (StabIEq(head, "crew_config_"))
                        set = final + 12;
                }
            }
            if (set) {
                *dot = 0;                           // <x>
                StabDiscardSaveSet(".", set);
            } else if (pass == 0 && GetFileAttributesA(final) == INVALID_FILE_ATTRIBUTES)
                MoveFileExA(fd.cFileName, final, 0);
            else
                DeleteFileA(fd.cFileName);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
}
#endif  // STABFILE_H
