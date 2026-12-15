// test_fixa_fmt_bigfile.cpp -- round 2 slice fix_a, formats rows FileManager::CreateBigFile / BigFileAddDir /
// CBigFileManager::OpenBigFile / CBigFileManager::FileRead: a round trip in a fixture folder of the run directory
// (run_fixa_native.py: a fresh folder per run; no game data).  CreateBigFile packs src/ (three files, one in a
// subfolder, one empty) into out/pack.BFI + .BFD; the .BFI layout is checked byte by byte (u32 count, then
// "<path>\0" + u32 size per file, _findfirst order); OpenBigFile registers it; FileRead returns every file's bytes
// (whole, from an offset, a clamped size), FileExists / GetFileSize answer, and a lookup is case- and
// separator-insensitive.  Built with the stability fixes on (KRN-23's name check runs in the lookups).
// Built and run by run_fixa_native.py (BigFile.cpp and fmutil.cpp included, built as the DLL (FILEMANAGER_EXPORTS); EngAlloc / EngFree: malloc / free).
// LINK:
// INCLUDE:
#define FILEMANAGER_EXPORTS
#define FM_USE_STRUCTS
#define FM_USE_BIGFILEMANAGER
#include "../../silenthunter_root/silenthunter3/src/FileManager/fmutil.cpp"
#include "../../silenthunter_root/silenthunter3/src/FileManager/BigFile.cpp"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <direct.h>
#include <windows.h>

static void *FxAlloc(unsigned n, const char *, int) { return malloc(n ? n : 1); }
static void FxFree(void *p) { free(p); }
extern "C" void *fx_EngAlloc = (void *)FxAlloc, *fx_EngFree = (void *)FxFree;
#pragma comment(linker, "/alternatename:__imp_?EngAlloc@@YAPAXIPBDH@Z=_fx_EngAlloc")
#pragma comment(linker, "/alternatename:__imp_?EngFree@@YAXPAX@Z=_fx_EngFree")

static int s_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_fail++; } } while (0)

static void Put(const char *path, const char *text, int n)
{
    FILE *f = fopen(path, "wb");
    fwrite(text, 1, n, f);
    fclose(f);
}

static long ReadAll(const char *path, char *buf, long max)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return -1;
    long n = (long)fread(buf, 1, max, f);
    fclose(f);
    return n;
}

int main()
{
    _mkdir("src");
    _mkdir("src/Sub");
    _mkdir("out");
    const char alpha[] = "alpha contents\n";
    const char beta[] = "BETA:0123456789abcdef";
    Put("src/Alpha.txt", alpha, sizeof alpha - 1);
    Put("src/Sub/Beta.dat", beta, sizeof beta - 1);
    Put("src/zero.bin", "", 0);
    char cwd[MAX_PATH], outDir[MAX_PATH], bfi[MAX_PATH], bfd[MAX_PATH];
    _getcwd(cwd, sizeof cwd);
    sprintf(outDir, "%s\\out", cwd);
    CreateBigFile("pack", "src", outDir);
    char now[MAX_PATH];
    _getcwd(now, sizeof now);
    CHECK(!strcmp(now, cwd));                       // the working directory restored
    sprintf(bfi, "%s\\pack.BFI", outDir);
    sprintf(bfd, "%s\\pack.BFD", outDir);

    // the index: count 3, then the files in _findfirst order (NTFS: by name, case-insensitive): Alpha.txt, Sub/,
    // zero.bin -> "Alpha.txt", "Sub/Beta.dat", "zero.bin"
    char ix[256], expect[256];
    long n = ReadAll(bfi, ix, sizeof ix);
    int k = 0;
    unsigned cnt = 3, s1 = sizeof alpha - 1, s2 = sizeof beta - 1, s3 = 0;
    memcpy(expect + k, &cnt, 4); k += 4;
    memcpy(expect + k, "Alpha.txt", 10); k += 10; memcpy(expect + k, &s1, 4); k += 4;
    memcpy(expect + k, "Sub/Beta.dat", 13); k += 13; memcpy(expect + k, &s2, 4); k += 4;
    memcpy(expect + k, "zero.bin", 9); k += 9; memcpy(expect + k, &s3, 4); k += 4;
    CHECK(n == k && !memcmp(ix, expect, k));
    // the data: the files' bytes back to back
    char dd[256], de[256];
    n = ReadAll(bfd, dd, sizeof dd);
    memcpy(de, alpha, s1);
    memcpy(de + s1, beta, s2);
    CHECK(n == (long)(s1 + s2) && !memcmp(dd, de, n));

    // OpenBigFile -> FileRead
    CIBigFileManager *m = CIBigFileManager::ms_pIBFManager;
    CHECK(m != 0);
    m->OpenBigFile(bfi, false);
    char *p = 0;
    CHECK(m->FileRead("alpha.txt", 0, 0, &p) == (int)s1 && p && !memcmp(p, alpha, s1));
    delete[] p;
    p = 0;
    CHECK(m->FileRead("SUB\\BETA.DAT", 0, 0, &p) == (int)s2 && p && !memcmp(p, beta, s2));   // case / separator
    delete[] p;
    char buf[64] = "";
    p = buf;
    CHECK(m->FileRead("sub/beta.dat", 5, 4, &p) == 4 && !memcmp(buf, "0123", 4));          // offset + size
    CHECK(m->FileRead("sub/beta.dat", 15, 100, &p) == (int)s2 - 15 && !memcmp(buf, beta + 15, s2 - 15));   // clamped
    CHECK(m->FileRead("sub/beta.dat", (int)s2, 0, &p) == -1);       // offset at the end
    CHECK(m->FileRead("zero.bin", 0, 0, &p) == -1);                  // an empty file has no offset 0
    CHECK(m->FileRead("missing.txt", 0, 0, &p) == -1);
    CHECK(m->FileRead(0, 0, 0, &p) == -1 && m->FileRead("alpha.txt", 0, 0, 0) == -1);
    CHECK(m->FileExists("Alpha.TXT") && !m->FileExists("beta.dat"));
    CHECK(m->GetFileSize("sub/beta.dat") == (long)s2 && m->GetFileSize("zero.bin") == 0 && m->GetFileSize("x") == 0);

    // useDir: the names get the index's folder ("<dir>/" prefix, lower case)
    _mkdir("out2");
    char out2[MAX_PATH], bfi2[MAX_PATH];
    sprintf(out2, "%s\\out2", cwd);
    CreateBigFile("dirpack", "src", out2);
    sprintf(bfi2, "out2/dirpack.BFI");
    m->OpenBigFile(bfi2, true);
    p = 0;
    int r = m->FileRead("out2/alpha.txt", 0, 0, &p);
    CHECK(r == (int)s1 && p && !memcmp(p, alpha, s1));
    delete[] p;
    // refusals: no name, the source folder as the output folder, an index that does not exist
    CreateBigFile(0, "src", outDir);
    CreateBigFile("x", "src", "src");
    CHECK(GetFileAttributesA("src/x.BFI") == INVALID_FILE_ATTRIBUTES);
    m->OpenBigFile("out/none.BFI", false);
    CHECK(m->FileExists("alpha.txt"));
    printf("test_fixa_fmt_bigfile: %d failure(s)\n", s_fail);
    return s_fail != 0;
}
