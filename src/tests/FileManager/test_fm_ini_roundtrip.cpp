// test_fm_ini_roundtrip.cpp -- T3 list 3 / T5 (docs/modernization/TEST_PLAN.md): the round trip of FileManager's ini
// format (IniFile.cpp, CIniFile::CreateIniData 0x10005dc0 / SaveFileAs 0x10004d80) on every text ini file the
// original ships, read-only from the installed game, plus synthetic files.
//
// The invariant, per file F:
//   parse(F) == parse(F) (the reader is deterministic),
//   parse(save(parse(F))) == parse(F) (sections, keys, values and comments in file order, null and empty kept apart),
//   save(parse(save(parse(F)))) == save(parse(F)) byte for byte (the writer's output is a fixed point).
// The shipped files are the original's (calibration: TEST_PLAN T3 "formats": round trips on files the original
// shipped); the game folder is SH3_GAME_DIR if set, else the Steam install; absent: the shipped part is skipped.
//
// Teeth: a lossy save (one line of the saved file dropped) must fail the comparison (CheckTeeth).
// Corrupted inputs must be rejected or reported: the cases where the parser silently accepts them are printed as
// "FINDING" lines (original behaviour, not changed here; listed in src/tests/invariants/status/formats.tsv), they do
// not count as failures.
#define FILEMANAGER_EXPORTS
#define FM_USE_INIFILE
#define FM_USE_TEXTFILE
#include "../../silenthunter_root/silenthunter3/src/FileManager/FileManager.h"
#include "../../silenthunter_root/silenthunter3/src/Kernel/Kernel.h"
#include "../../silenthunter_root/silenthunter3/src/FileManager/IniFileData.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string>
#include <vector>

#define FAIL() (fails++, printf("  %s(%d): check failed\n", __FILE__, __LINE__))
#define CHECK(c) do { if (!(c)) FAIL(); } while (0)

extern "C" void *fake_unused = 0;
extern "C" void fake_unused_fn() {}
static void *FakeAlloc(unsigned int n, char const *, int) { return malloc(n); }
static void FakeFree(void *p) { free(p); }
extern "C" void *fake_EngAlloc = (void *)&FakeAlloc;
extern "C" void *fake_EngFree = (void *)&FakeFree;
// --stability: the category B switches off (1.4b's parser; IniParserFix is test_fm_inifile_parser's)
extern "C" __declspec(dllexport) int __cdecl SH3_StabilitySwitch(const char *, int) { return 0; }
void GetFileCallback(sVirtual **cb, unsigned int *param)
{
    if (cb) *cb = 0;
    if (param) *param = 0;
}

static int g_findings;
static void FINDING(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    g_findings++;
    printf("  FINDING: ");
    vprintf(fmt, ap);
    printf("\n");
    va_end(ap);
}

// ---- the parsed content as one canonical text -----------------------------------------------------------------
static void Put(std::string &out, char tag, const char *s, CIniFile &ini)
{
    out += tag;
    if (!s) {
        out += "<null>\x01";
        return;
    }
    std::string v(s);
    if (ini.m_bCrypted) {               // the in-memory strings of a crypted file are scrambled (stateless)
        std::vector<char> b(v.begin(), v.end());
        b.push_back(0);
        ini.m_Crypt.DecodeString(&b[0]);
        v = &b[0];
    }
    out += v;
    out += '\x01';
}

// set by Dump: a comment holds a line break (a '|' in the file): SaveFileAs writes comments without turning it back
static bool g_commentBreak;

static std::string Dump(CIniFile &ini, int *nSections = 0, int *nEntries = 0)
{
    std::string out;
    g_commentBreak = false;
    int ns = 0, ne = 0;
    for (CIniFile::strSection *s = ini.m_pSections; s; s = s->next, ns++) {
        Put(out, 'S', s->name, ini);
        Put(out, 'c', s->comment, ini);
        g_commentBreak |= s->comment && strchr(s->comment, '\n') != 0;
        for (CIniFile::strEntry *e = s->entries; e; e = e->next, ne++) {
            Put(out, 'k', e->key, ini);
            Put(out, 'v', e->value, ini);
            Put(out, 'c', e->comment, ini);
            g_commentBreak |= e->comment && strchr(e->comment, '\n') != 0;
        }
        out += '\n';
    }
    if (nSections) *nSections = ns;
    if (nEntries) *nEntries = ne;
    return out;
}

static bool ReadAll(const char *path, std::string &out)
{
    out.clear();
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    char buf[0x4000];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0)
        out.append(buf, n);
    fclose(f);
    return true;
}

static void WriteAll(const char *path, const std::string &s)
{
    FILE *f = fopen(path, "wb");
    fwrite(s.data(), 1, s.size(), f);
    fclose(f);
}

static std::string FirstDiff(const std::string &a, const std::string &b)
{
    size_t i = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i])
        i++;
    size_t from = i > 40 ? i - 40 : 0;
    std::string x = a.substr(from, 80), y = b.substr(from, 80);
    for (size_t k = 0; k < x.size(); k++) if ((unsigned char)x[k] < 0x20) x[k] = '~';
    for (size_t k = 0; k < y.size(); k++) if ((unsigned char)y[k] < 0x20) y[k] = '~';
    char at[32];
    sprintf(at, "at %u: \"", (unsigned)i);
    return at + x + "\" vs \"" + y + "\"";
}

// One file through the round trip; returns the number of failed checks (0: the invariant holds).  A file whose
// comments hold a '|' (a line break once parsed) gets the parse-twice check only (*narrowed = true): 1.4b's writer
// does not turn the break back into '|' (a FINDING); the game only reads such files (the shipped menu texts and
// academy manuals), it never writes comments with a break.
static int g_narrowed;
static int RoundTrip(const char *path, bool verbose, int *nSections = 0, int *nEntries = 0, bool *narrowed = 0)
{
    int fails = 0;
    CIniFile a(0, false), a2(0, false);
    a.Empty();
    a2.Empty();
    if (!a.CreateIniData(path) || !a2.CreateIniData(path)) {
        printf("  %s: not read\n", path);
        return 1;
    }
    std::string da = Dump(a, nSections, nEntries);
    bool breakInComment = g_commentBreak;
    std::string da2 = Dump(a2);
    if (da != da2) {
        fails++;
        printf("  %s: two parses differ %s\n", path, FirstDiff(da, da2).c_str());
    }
    if (narrowed)
        *narrowed = breakInComment;
    if (breakInComment && narrowed)
        return fails;
    if (!a.SaveFileAs("fm_rt_1.tmp")) {
        printf("  %s: SaveFileAs failed\n", path);
        return fails + 1;
    }
    CIniFile b(0, false);
    b.Empty();
    if (!b.CreateIniData("fm_rt_1.tmp")) {
        printf("  %s: the saved copy is not read\n", path);
        return fails + 1;
    }
    std::string db = Dump(b);
    if (db != da) {
        fails++;
        if (verbose)
            printf("  %s: parse(save(parse)) != parse %s\n", path, FirstDiff(da, db).c_str());
    }
    if (!a.m_bCrypted) {                // a crypted save starts with a random seed byte: not byte-comparable
        if (!b.SaveFileAs("fm_rt_2.tmp")) {
            printf("  %s: second SaveFileAs failed\n", path);
            return fails + 1;
        }
        std::string s1, s2;
        ReadAll("fm_rt_1.tmp", s1);
        ReadAll("fm_rt_2.tmp", s2);
        if (s1 != s2) {
            fails++;
            if (verbose)
                printf("  %s: the writer is not a fixed point %s\n", path, FirstDiff(s1, s2).c_str());
        }
    }
    remove("fm_rt_1.tmp");
    remove("fm_rt_2.tmp");
    return fails;
}

// ---- the shipped files ----------------------------------------------------------------------------------------
static const char *const kExt[] = { ".cfg", ".ini", ".eqp", ".sns", ".mis", ".log", ".txt", ".upc", 0 };

static bool IsIniCandidate(const char *path)
{
    const char *dot = strrchr(path, '.');
    if (!dot)
        return false;
    bool ext = false;
    for (int i = 0; kExt[i]; i++)
        if (!_stricmp(dot, kExt[i]))
            ext = true;
    if (!ext)
        return false;
    // a text ini: the first non-blank byte is '[' or ';' (or the 0xAE marker of a scrambled one)
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    int c;
    do
        c = fgetc(f);
    while (c == ' ' || c == '\t' || c == '\r' || c == '\n');
    fclose(f);
    return c == '[' || c == ';' || c == 0xae;
}

static void Walk(const std::string &dir, std::vector<std::string> &out)
{
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do {
        if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, ".."))
            continue;
        std::string p = dir + "\\" + fd.cFileName;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            Walk(p, out);
        else if (IsIniCandidate(p.c_str()))
            out.push_back(p);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

static int TestShipped()
{
    int fails = 0;
    const char *env = getenv("SH3_GAME_DIR");
    std::string game = env && *env ? env : "E:\\SteamLibrary\\steamapps\\common\\Silent Hunter 3";
    DWORD attr = GetFileAttributesA((game + "\\data").c_str());
    if (attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
        printf("  shipped files: SKIPPED (no %s\\data)\n", game.c_str());
        return 0;
    }
    std::vector<std::string> files;
    Walk(game + "\\data", files);
    int bad = 0, sections = 0, entries = 0;
    std::vector<std::string> badList;
    for (size_t i = 0; i < files.size(); i++) {
        int ns = 0, ne = 0;
        bool narrowed = false;
        int f = RoundTrip(files[i].c_str(), badList.size() < 10, &ns, &ne, &narrowed);
        g_narrowed += narrowed;
        sections += ns;
        entries += ne;
        if (f) {
            bad++;
            badList.push_back(files[i]);
        }
    }
    printf("  shipped ini files: %d read (%d sections, %d entries), %d not round-tripping, %d parse-twice only "
           "(a '|' in a comment)\n", (int)files.size(), sections, entries, bad, g_narrowed);
    CHECK(files.size() > 100);          // the vanilla data folder has ~1300 of them
    fails += bad;
    return fails;
}

// ---- synthetic files: the cases the shipped files may not reach -----------------------------------------------
static int TestSynthetic()
{
    int fails = 0;
    WriteAll("fm_rt_in.ini",
             ";leading comment\r\n"
             "; second leading comment\r\n"
             "\r\n"
             "[General] ;section comment\r\n"
             "Count=12\r\n"
             "Name=Type VIIC ;inline\r\n"
             "Text=line one|line two|\r\n"
             "Empty=\r\n"
             "=novalue;c\r\n"
             "a=b=c\r\n"
             "  ;indented comment\r\n"
             "[Empty]\r\n"
             "[Spaces In Name]\r\n"
             " key with spaces = value with spaces \r\n"
             "\xe4\xf6\xfc=\xdf latin-1\r\n");
    int ns = 0, ne = 0;
    fails += RoundTrip("fm_rt_in.ini", true, &ns, &ne);
    CHECK(ns == 4);
    // crypted: built through the setters of a crypted file (as the existing test does), saved, round-tripped
    {
        CIniFile c(0, true);
        c.SetPrivateProfileInt("A", "x", 5, 0);
        c.SetPrivateProfileString("A", "t", "two|lines", 0);
        c.SetPrivateProfileFloat("B", "f", 0.5f, 0);
        CHECK(c.SaveFileAs("fm_rt_c.ini"));
        fails += RoundTrip("fm_rt_c.ini", true);
        remove("fm_rt_c.ini");
    }
    remove("fm_rt_in.ini");
    return fails;
}

// The comparison must see a lossy save: one line of the saved file dropped (or one value changed) must differ.
static int CheckTeeth()
{
    int fails = 0;
    WriteAll("fm_rt_t.ini", "[S]\r\na=1\r\nb=2\r\n[T]\r\nc=3\r\n");
    CIniFile a(0, false);
    a.Empty();
    a.CreateIniData("fm_rt_t.ini");
    std::string da = Dump(a);
    WriteAll("fm_rt_t.ini", "[S]\r\na=1\r\n[T]\r\nc=3\r\n");           // b lost
    CIniFile b(0, false);
    b.Empty();
    b.CreateIniData("fm_rt_t.ini");
    CHECK(Dump(b) != da);
    WriteAll("fm_rt_t.ini", "[S]\r\na=1\r\nb=2 \r\n[T]\r\nc=3\r\n");   // a value padded
    CIniFile c(0, false);
    c.Empty();
    c.CreateIniData("fm_rt_t.ini");
    CHECK(Dump(c) != da);
    remove("fm_rt_t.ini");
    return fails;
}

// Corrupted or hostile inputs: rejected or reported, else a FINDING (no failure: original behaviour).
static void CheckCorrupted()
{
    // 1. a line longer than the parser's buffer (INI_LINE_SIZE 0x2b0c)
    {
        std::string s = "[A]\r\nk=" + std::string(0x2c00, 'x') + "\r\nk2=after\r\n[B]\r\nz=1\r\n";
        WriteAll("fm_rt_x.ini", s);
        CIniFile a(0, false);
        a.Empty();
        bool ok = a.CreateIniData("fm_rt_x.ini");
        bool hasB = a.SectionExists("B");
        char v[16] = "";
        a.GetPrivateProfileString("A", "k2", "", v, sizeof v);
        if (ok && !hasB)
            FINDING("CreateIniData: a %d-character line ends the parse, the rest of the file ([B]) is dropped and "
                    "true returned (GROUNDWORK 2.4 item 2)", 0x2c00 + 2);
        else if (ok && hasB && strcmp(v, "after") == 0)
            FINDING("CreateIniData: a %d-character line is cut to the buffer silently (the rest of the file is kept)",
                    0x2c00 + 2);
    }
    // 2. binary garbage
    {
        std::string s;
        unsigned x = 12345;
        for (int i = 0; i < 4096; i++) {
            x = x * 1103515245 + 12345;
            char ch = (char)(x >> 16);
            s += ch == (char)0xae ? 'a' : ch;
        }
        WriteAll("fm_rt_x.ini", s);
        CIniFile a(0, false);
        a.Empty();
        int ns = 0, ne = 0;
        bool ok = a.CreateIniData("fm_rt_x.ini");
        Dump(a, &ns, &ne);
        if (ok)
            FINDING("CreateIniData: 4096 random bytes accepted as an ini file (%d sections, %d entries); the format "
                    "has no signature or checksum", ns, ne);
    }
    // 3. a file cut in the middle of a line (a write interrupted: GROUNDWORK 2.4 item 1)
    {
        WriteAll("fm_rt_x.ini", "[CREW_MEMBER_0]\r\nName=Hans\r\nGrad=3\r\nMora");
        CIniFile a(0, false);
        a.Empty();
        bool ok = a.CreateIniData("fm_rt_x.ini");
        if (ok && a.SectionExists("CREW_MEMBER_0"))
            FINDING("CreateIniData: a truncated file (cut inside a key) is read without a report; the missing keys "
                    "take their defaults");
    }
    // 4. player text with the format's special characters, through the setter and the writer (GROUNDWORK 2.4 item 3)
    {
        CIniFile a(0, false);
        a.Empty();
        const char *text = "Sunk [Convoy] HX-72; 3 ships|course=270";
        a.SetPrivateProfileString("LogEntry0", "EntryText", text, 0);
        a.SaveFileAs("fm_rt_x.ini");
        CIniFile b(0, false);
        b.Empty();
        b.CreateIniData("fm_rt_x.ini");
        char v[256] = "";
        b.GetPrivateProfileString("LogEntry0", "EntryText", "<missing>", v, sizeof v);
        if (strcmp(v, text))
            FINDING("SetPrivateProfileString + SaveFileAs: the value \"%s\" reads back as \"%s\" (no escaping of "
                    "[ ] ; = |)", text, v);
    }
    // 5. a comment with '|' (the parser turns it into a line break, the writer does not turn it back)
    {
        WriteAll("fm_rt_x.ini", "[S]\r\na=1 ;one|two\r\nb=2\r\n");
        if (RoundTrip("fm_rt_x.ini", false))
            FINDING("CreateIniData / SaveFileAs: an inline comment containing '|' does not survive a load-save-load");
    }
    remove("fm_rt_x.ini");
}

int test_fm_ini_roundtrip()
{
    int fails = 0;
    fails += CheckTeeth();
    fails += TestSynthetic();
    fails += TestShipped();
    CheckCorrupted();
    printf("  %d finding(s) (original behaviour, reported only)\n", g_findings);
    return fails;
}
