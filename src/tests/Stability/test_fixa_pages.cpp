// test_fixa_pages.cpp -- round 2 slice fix_a (formats row SH3::CPageHelp::LoadHelp): sh3.exe's help page reader
// (SH3/Pages/PageHelp.cpp, included below; [Stability] settable: s_stabEnabled) on a fixture
// DATA/Menu/<language>_help.txt written into the run folder.  The page is plain zeroed memory (LoadHelp reads and
// writes m_sections only; ShowSection's FindByID (virtual) finds no item, as on a page without its text items).
//   format: the first non-blank character is the section separator, directly followed by an optional decimal tab
//   width (default 30; a tab becomes the "`T<n>`" font code); then 8 sections, each introduced by a line starting
//   with the separator (the rest of that line skipped); a section holds at most 4095 characters; missing sections
//   are empty strings.  A reload frees the old sections.
// Also SH3::CPageCredits::LoadCredits (SH3/Pages/PageCredits.cpp, FileManager's CStdFile / CCfgCrypt included):
//   DATA/Menu/credits.crd when its first byte is 0xae (the rest CCfgCrypt-decoded, seeded by the second byte), else
//   credits.zzz; one scroll line per text line, at most 400 lines of 127 characters (CMenuAnimScroll::AddLine is
//   inline: the scroll item is plain memory).
// Built and run by run_fixa_native.py.
// LINK:
// INCLUDE: ../../lib/include MessageNet Menubase SH3/Pages SH3
#define FILEMANAGER_EXPORTS
#define FM_USE_STDFILE
#define FM_USE_INIFILE
#define FM_USE_TEXTFILE
#define FM_USE_BIGFILEMANAGER
#define FM_USE_LOCALPROTO
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <direct.h>
static void *FakeAlloc(unsigned int n, char const *, int) { return calloc(1, n ? n : 1); }
static void FakeFree(void *p) { free(p); }
extern "C" void *fx_EngAlloc = (void *)FakeAlloc, *fx_EngFree = (void *)FakeFree;
#pragma comment(linker, "/alternatename:__imp_?EngAlloc@@YAPAXIPBDH@Z=_fx_EngAlloc")
#pragma comment(linker, "/alternatename:__imp_?EngFree@@YAXPAX@Z=_fx_EngFree")
#include "../../silenthunter_root/silenthunter3/src/FileManager/CfgCrypt.cpp"
#include "../../silenthunter_root/silenthunter3/src/FileManager/StdFile.cpp"
#include "../../silenthunter_root/silenthunter3/src/FileManager/fmutil.cpp"
#include "../../silenthunter_root/silenthunter3/src/FileManager/LocalProto.cpp"
#include "../../silenthunter_root/silenthunter3/src/SH3/Pages/PageHelp.cpp"
#include "../../silenthunter_root/silenthunter3/src/SH3/Pages/PageCredits.cpp"
#include "test_fixa_pages_stubs.h"
// FileManager's FileRead: the local protocol of the run folder (the folder manager's roots are not set up here)
int FileRead(char const *file, int offset, int size, char **data) { return CLocalProto::FileRead(".", file, offset, size, data); }
// Utils' language (text language 0, English)
int GetLanguage(int) { return 0; }
char const *const GetLanguageStr(int) { return "English"; }

static int s_failed, s_run;
static void Check(bool ok, const char *what)
{
    s_run++;
    if (!ok) {
        s_failed++;
        printf("FAILED: %s\n", what);
    }
}
// MenuItem::FindByID(id, parent, deep) is virtual: thiscall with 3 arguments = __stdcall's 12 bytes popped (ecx unused)
static int s_finds;
static void *__stdcall FindNothing(unsigned int, void *, int) { s_finds++; return 0; }
static void *s_vt[64];
static bool Eq(const char *a, const char *b) { return a && b ? !strcmp(a, b) : a == b; }

static void Write(const char *name, const char *text)
{
    FILE *f = fopen(name, "wb");
    fputs(text, f);
    fclose(f);
}

// SH3::CPageCredits::LoadCredits: DATA/Menu/credits.crd (first byte 0xae: the rest CCfgCrypt-encoded, seeded by the
// second byte) else credits.zzz (plain); one scroll line per text line, at most 400, 127 characters each
static int Credits(CPageCredits *pc)
{
    static char scroll[sizeof(CMenuAnimScroll)];
    memset(scroll, 0, sizeof scroll);
    pc->m_scroll = (CMenuAnimScroll *)scroll;
    memset(g_CreditLines, 0, sizeof g_CreditLines);
    pc->LoadCredits();
    return pc->m_scroll->m_numLines;
}

static void TestCredits()
{
    CPageCredits *pc = (CPageCredits *)calloc(1, sizeof(CPageCredits));
    s_stabEnabled = 1;
    Write("DATA/Menu/credits.zzz", "Silent Hunter III\r\n\r\nProducer\r\n");
    int n = Credits(pc);
    Check(n == 3 && Eq(pc->m_scroll->m_lines[0], "Silent Hunter III") && Eq(pc->m_scroll->m_lines[1], "")
          && Eq(pc->m_scroll->m_lines[2], "Producer"), "LoadCredits: credits.zzz, 3 plain lines");
    // a long line is cut to 127 characters; more than 400 lines: 400
    {
        static char big[0x7000];
        char *p = big;
        memset(p, 'L', 200), p += 200, *p++ = '\n';
        for (int i = 0; i < 450; i++)
            p += sprintf(p, "l%d\n", i);
        Write("DATA/Menu/credits.zzz", big);
        n = Credits(pc);
        Check(n == 400 && strlen(pc->m_scroll->m_lines[0]) == 127 && Eq(pc->m_scroll->m_lines[399], "l398"),
              "LoadCredits: a 200-character line cut to 127, 451 lines: 400 shown");
    }
    // credits.crd: 0xae, the seed, then the encoded text (decoded with the same cipher)
    {
        char text[] = "Encoded line\nSecond\n";
        CCfgCrypt c;
        c.ResetData();
        c.SetLastChar(0x5a);
        c.EncodeVector(text, (int)strlen(text));
        FILE *f = fopen("DATA/Menu/credits.crd", "wb");
        fputc(0xae, f), fputc(0x5a, f);
        fwrite(text, 1, strlen(text), f);
        fclose(f);
        n = Credits(pc);
        // (the two header bytes become " \n": a first line " ")
        Check(n >= 3 && Eq(pc->m_scroll->m_lines[1], "Encoded line") && Eq(pc->m_scroll->m_lines[2], "Second"),
              "LoadCredits: credits.crd (0xae, seed 0x5a, CCfgCrypt) preferred to credits.zzz and decoded");
        if (getenv("FIXA_TRACE"))
            for (int i = 0; i < n; i++)
                printf("crd %d [%s]\n", i, pc->m_scroll->m_lines[i]);
        // a .crd without the 0xae mark: the plain .zzz is read
        f = fopen("DATA/Menu/credits.crd", "wb");
        fputs("plain", f);
        fclose(f);
        Write("DATA/Menu/credits.zzz", "Z\n");
        n = Credits(pc);
        Check(n == 1 && Eq(pc->m_scroll->m_lines[0], "Z"), "LoadCredits: a credits.crd without the 0xae mark: credits.zzz read");
    }
    remove("DATA/Menu/credits.crd"), remove("DATA/Menu/credits.zzz");
    Check(Credits(pc) == 0, "LoadCredits: no credits file: no line");
}

int main()
{
    _mkdir("DATA"), _mkdir("DATA/Menu");
    Write("DATA/Menu/English_help.txt", "\n  %12 header line ignored\n%One\nfirst\tsection\n%Two (rest of the line skipped)\nsecond\n%\n%\n");
    CPageHelp *pg = (CPageHelp *)calloc(1, sizeof(CPageHelp));
    *(void ***)pg = s_vt;      // (a vtable whose every slot finds nothing: ShowSection's FindByID)
    for (int k = 0; k < 64; k++)
        s_vt[k] = (void *)FindNothing;
    for (int on = 0; on < 2; on++) {
        s_stabEnabled = on;
        s_finds = 0;
        pg->LoadHelp();
        Check(s_finds == (on ? 2 : 0), on ? "GB-18 on: LoadHelp ends with ShowSection(0) (title and text item looked up)"
                                          : "GB-18 off (1.4b): no ShowSection");
        bool empty = true;
        for (int i = 2; i < 8; i++)
            empty &= Eq(pg->m_sections[i], "");
        Check(Eq(pg->m_sections[0], "first`T12`section\n") && Eq(pg->m_sections[1], "second\n") && empty,
              on ? "LoadHelp on: separator '%', tab width 12, 2 sections, the other 6 empty"
                 : "LoadHelp off: separator '%', tab width 12, 2 sections, the other 6 empty");
    }
    Write("DATA/Menu/English_help.txt", "#\n#\na\tb\n");
    pg->LoadHelp();
    Check(Eq(pg->m_sections[0], "a`T30`b\n"), "LoadHelp: no tab width given: 30");
    TestCredits();
    printf("test_fixa_pages: %d checks, %d failed\n", s_run, s_failed);
    return s_failed ? 1 : 0;
}
