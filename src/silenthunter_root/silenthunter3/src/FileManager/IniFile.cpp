// IniFile.cpp - CIniFile (in-memory ini file, optionally scrambled with CCfgCrypt) and
// CTextFile (tokenising text reader): FileManager.dll 0x10003ed0-0x100064ff, one object.
// Functions below 0x10005000 by FM-A, the rest by FM-B (merged from IniFile_hi.cpp).
// Original file name unknown.
#define FM_USE_INIFILE
#define FM_USE_TEXTFILE
#include "FileManager.h"
#include "../Kernel/Kernel.h"
#include "IniFileData.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <io.h>
#include <fcntl.h>
#include "../Stability/StabFile.h"
#include "../Kernel/LoadTimes.h"   // [Debug] LoadTimeLog: CIniFile and CTextFile files, timed (below)
#if _MSC_VER >= 1900   // stage 3a: float text written into data files as MSVCR71 printed it (WP6 audit)
#include "../SH3/Crt71Fmt.h"
#endif
#if _MSC_VER >= 1900
// "%f" as MSVCR71 printed it, cut to the caller's buffer (MSVCR71 would have overrun it for huge values)
static inline void Crt71F(char *buf, size_t size, double v)
{
    char tmp[400];
    Crt71FormatFixed(tmp, v, 6);
    strncpy(buf, tmp, size - 1);
    buf[size - 1] = 0;
}
#endif
// The class definitions emit CIniFile's copy ctor/op= (0x10003ed0/0x10003f80), CTextFile's
// inline members (0x10004020-0x10004130) and CTextFile's copy ctor/op= (0x10004170/0x100041e0);
// IniFileData.h's IniHash is 0x10004260.

// File format (CreateIniData/SaveFileAs): "[section]" lines, "key=value" lines, ';' starts a
// comment to the end of the line, '|' in a value stands for a newline.  Section and key
// names are case-sensitive.  A scrambled ("crypted") file starts with the byte 0xAE and a
// random seed byte (the initial CCfgCrypt chaining byte); every following byte goes through
// CCfgCrypt::EncodeChar.  Loading detects the 0xAE marker by itself.

// The cache of GetIniFile: one sRefTarget per opened file, named by the path.
// .bss 0x1000e0dc (the object's only .bss item).
sRefTarget *CIniFile::inilist;

// ---- [Debug] LoadTimeLog (Kernel/LoadTimes.h, docs/stability/LOAD_TIMES.md) ----
// Kernel.dll's table when the log is on (else NULL, and every hook below is one test of g_fmLtOn).  Read when
// FileManager.dll initialises (Kernel.dll, which it imports, is initialised before).
const SH3LoadTimes *g_fmLt = SH3LoadTimesLog();
int g_fmLtOn = g_fmLt != 0;
// The CTextFiles that are open: the file's name, when it was opened, the time spent in NewLine.  A text file is one
// record from AssignFile to the next AssignFile or the destructor (its bytes: the read position then).
struct FmLtText { CTextFile *f; char name[120]; LONGLONG t0, lines; };
static FmLtText s_fmLtText[32];
static FmLtText *FmLtTextFind(CTextFile *f)
{
    for (int i = 0; i < 32; i++)
        if (s_fmLtText[i].f == f)
            return &s_fmLtText[i];
    return 0;
}
void FmLtTextClose(CTextFile *t)
{
    FmLtText *r = FmLtTextFind(t);
    if (!r)
        return;
    LONGLONG now = LtNow();
    long pos = t->m_pFile ? ftell(t->m_pFile) : 0;
    g_fmLt->File(LT_TEXT, r->name, pos > 0 ? (unsigned int)pos : 0, now - r->t0, r->lines);
    r->f = 0;
}
static FmLtTextCloseFn s_fmLtHookSet = g_fmLtTextClose = g_fmLtOn ? FmLtTextClose : 0;   // CTextFile's destructor
static void FmLtTextOpen(CTextFile *t, const char *name, LONGLONG t0)
{
    FmLtText *r = FmLtTextFind(0);
    if (!r)
        return;                     // (more than 32 open at once: not timed)
    r->f = t;
    strncpy(r->name, name, sizeof(r->name) - 1);
    r->name[sizeof(r->name) - 1] = 0;
    r->t0 = t0;
    r->lines = 0;
}

// FUNCTION: FILEMANAGER 0x10004d50
CTextFile::CTextFile()
{
    SetSeparator("", "", "", "");
    m_pFile = 0;
}

// Deletes every cached ini file (without saving) and its list node.
// FUNCTION: FILEMANAGER 0x10004290
void CIniFile::CloseAllIniFiles()
{
    while (inilist) {
        CIniFile *ini = (CIniFile *)EngIdPtr(inilist, 0);
        if (ini)
            delete ini;
        if (inilist)
            delete inilist;
    }
}

// FUNCTION: FILEMANAGER 0x100042d0
void CIniFile::DeleteAllEntries(strEntry **list)
{
    strEntry *e = *list;
    while (e) {
        if (e->key) {
            EngFree(e->key);
            e->key = 0;
        }
        if (e->value) {
            EngFree(e->value);
            e->value = 0;
        }
        if (e->comment) {
            EngFree(e->comment);
            e->comment = 0;
        }
        m_pLastEntry = 0;
        strEntry *next = e->next;
        EngFree(e);
        e = next;
    }
}

// Longest line read or written (bytes, including the terminator).
#define INI_LINE_SIZE 0x2b0c

// Writes the in-memory file (sections in order, "\n[name]" then the section comment or a
// newline, then "key=value" and ";comment" per entry, newlines in values written as '|').
// Crypted: header 0xAE + random seed, the strings are unscrambled and the whole stream
// re-encoded byte by byte.
// FUNCTION: FILEMANAGER 0x10004d80
bool CIniFile::SaveFileAs(char const *file)
{
    char name[0x100];
    char key[0x100];
    char comment[0x200];
    char path[0x100 + 8];            // (+8: the .sh3tmp suffix of GW-SaveFileAs, A2-EXE-06)
    char line[INI_LINE_SIZE];
    char value[0x2800];
    if (!file || !*file)
        return false;
    STAB_RETV(strlen(file) >= 0x100, false)     // a longer name overflowed the original's path[0x100]
    bool viaTmp = StabOn() && strlen(file) + STAB_SUFFIX_LEN + 1 <= 260;     // GW-SaveFileAs: write a temporary when its name fits MAX_PATH
    strcpy(path, file); if (viaTmp) strcat(path, STAB_TMP_SUFFIX);     // A2-EXE-06: <file>.sh3tmp (StabFile.h), a name StabCleanSaveLeftovers knows as ours
    FILE *f = fopen(path, m_bCrypted ? "wb" : "wt");
    if (!f)
        return false;
    if (m_bCrypted) {
        line[0] = (char)0xae;
        line[1] = (char)(rand() % 255);
        m_Crypt.ResetData();
        m_Crypt.SetLastChar(line[1]);
        fwrite(line, 1, 2, f);
    }
    for (strSection *s = m_pSections; s; s = s->next) {
        if (s->name) {
            STAB_SEL(StabCopy(name, s->name, sizeof(name)), strcpy(name, s->name));   // GW-SaveFileAs: stack buffers
            if (m_bCrypted)
                m_Crypt.DecodeString(name);
            sprintf(line, "\n[%s]", name);
            WriteStringToFile(line, f);
        }
        if (s->comment) {
            STAB_SEL(StabCopy(comment, s->comment, sizeof(comment)), strcpy(comment, s->comment));   // GW-SaveFileAs: stack buffers
            if (m_bCrypted)
                m_Crypt.DecodeString(comment);
            sprintf(line, ";%s\n", comment);
            WriteStringToFile(line, f);
        } else {
            sprintf(line, "\n");
            WriteStringToFile(line, f);
        }
        for (strEntry *e = s->entries; e; e = e->next) {
            if (e->key) {
                STAB_SEL(StabCopy(key, e->key, sizeof(key)), strcpy(key, e->key));   // GW-SaveFileAs: stack buffers
                if (m_bCrypted)
                    m_Crypt.DecodeString(key);
                STAB_SEL(StabCopy(value, e->value, sizeof(value)), strcpy(value, e->value));   // GW-SaveFileAs: stack buffers
                if (m_bCrypted)
                    m_Crypt.DecodeString(value);
                sprintf(line, "%s=%s", key, value);
                if (line[0]) {
                    char *p = line;
                    do {
                        if (*p == '\n')
                            *p = '|';
                    } while (*++p);
                }
                int n = strlen(line);
                if (m_bCrypted)
                    m_Crypt.EncodeVector(line, n);
                fwrite(line, 1, n, f);
            }
            if (e->comment) {
                STAB_SEL(StabCopy(comment, e->comment, sizeof(comment)), strcpy(comment, e->comment));   // GW-SaveFileAs: stack buffers
                if (m_bCrypted)
                    m_Crypt.DecodeString(comment);
                sprintf(line, ";%s\n", comment);
                int n = strlen(line);
                if (m_bCrypted)
                    m_Crypt.EncodeVector(line, n);
                fwrite(line, 1, n, f);
            } else {
                sprintf(line, "\n");
                int n = strlen(line);
                if (m_bCrypted)
                    m_Crypt.EncodeVector(line, n);
                fwrite(line, 1, n, f);
            }
        }
    }
    if (viaTmp) return StabCloseAndReplace(f, path, file) != 0; fclose(f);     // GW-SaveFileAs: the old file stays unless all went well
    return true;
}

#define SECTION_MAP ((TIniSectionMap *)m_pData)

// Saves to the file it was loaded from, only when modified unless `force`.
// FUNCTION: FILEMANAGER 0x10005170
bool CIniFile::SaveFile(bool force)
{
    bool ok = true;
    if (force || m_bModified)
        ok = SaveFileAs(m_szFileName);
    m_bModified = STAB_SEL(m_bModified && !ok, false);     // GW-SaveFileAs: still modified when the save failed
    return ok;
}

// FUNCTION: FILEMANAGER 0x10004340
bool CIniFile::WriteStringToFile(char *s, _iobuf *f)
{
    unsigned int n = strlen(s);
    if (m_bCrypted)
        m_Crypt.EncodeVector(s, n);
    return n == fwrite(s, 1, n, f);
}

// FUNCTION: FILEMANAGER 0x100043a0
bool CIniFile::FileExist(char const *file)
{
    int fd = _open(file, O_RDONLY);
    if (fd == -1)
        return false;
    _close(fd);
    return true;
}

// SetString/GetString convert between plain text and the in-memory form (scrambled with
// EncodeString when the file is crypted).
// FUNCTION: FILEMANAGER 0x100043d0
void CIniFile::SetString(char *dst, char const *src, int len)
{
    if (len < 0)
        return;
    strncpy(dst, src, len);
    dst[len] = 0;
    if (m_bCrypted)
        m_Crypt.EncodeString(dst);
}

// FUNCTION: FILEMANAGER 0x10004420
// Plain member: called out of line by GetPrivateProfileString; SaveFileAs has the
// strcpy/DecodeString pair written out.
void CIniFile::GetString(char *dst, char const *src)
{
    strcpy(dst, src);
    if (m_bCrypted)
        m_Crypt.DecodeString(dst);
}

// Appends a parsed line to the current section: `eq` = index of '=', `sc` = index of ';'
// (-1 if absent).  Lines before the first section are dropped.
// FUNCTION: FILEMANAGER 0x10004460
void CIniFile::AddEntry(char *line, int eq, int sc)
{
    if (!m_pLastSection)
        return;
    strEntry *e = (strEntry *)EngAlloc(sizeof(strEntry), 0, 0);
    e->next = 0;
    e->key = 0;
    e->value = 0;
    e->comment = 0;
    if (eq != -1 && m_pLastSection->name) {
        e->key = (char *)EngAlloc(eq + 1, 0, 0);
        SetString(e->key, line, eq);
        e->hash = IniHash(e->key);
        line += eq + 1;
        int len;
        if (sc == -1)
            len = strlen(line);
        else
            len = sc - eq - 1;
        e->value = (char *)EngAlloc(len + 1, 0, 0);
        SetString(e->value, line, len);
    }
    if (sc != -1) {
        line += sc - eq;
        int len = strlen(line);
        e->comment = (char *)EngAlloc(len + 1, 0, 0);
        SetString(e->comment, line, len);
    }
    strEntry **pp = &m_pLastSection->entries;
    while (*pp)
        pp = &(*pp)->next;
    *pp = e;
}

// [Stability] IniParserFix (INI-PARSER, docs/stability/GAMEPLAY_FIXES.md; 0 without STAB_ENABLED, e.g. in the
// byte-level builds): 1.4b's parser keeps the spaces and tabs around a value, so "x=true\t\t;comment" reads false.
STAB_SWITCH(IniParserFix, 1)
#ifdef STAB_ENABLED
#define INI_PARSER_FIX() STAB_FIX(IniParserFix)
#else
#define INI_PARSER_FIX() 0
#endif
static inline bool IniBlank(char c) { return c == ' ' || c == '\t'; }

// The typed getters' text.  Switch off: GetPrivateProfileString(..., size) as in 1.4b.  On: the value without its
// leading and trailing spaces and tabs, and `size` limits that trimmed text (a value padded to 0x20 characters or
// more no longer falls back to `def`).
static bool GetTypedText(CIniFile *ini, char const *section, char const *key, char const *def, char *out,
                         unsigned short size)
{
    if (!INI_PARSER_FIX())
        return ini->GetPrivateProfileString(section, key, def, out, size);
    char text[INI_LINE_SIZE];
    if (ini->GetPrivateProfileString(section, key, def, text, sizeof(text))) {
        char *s = text;
        while (IniBlank(*s))
            s++;
        int n = strlen(s);
        while (n > 0 && IniBlank(s[n - 1]))
            n--;
        if (n < size) {
            memcpy(out, s, n);
            out[n] = 0;
            return true;
        }
    }
    strcpy(out, def);
    return false;
}

// Typed getters/setters: text conversions over Get/SetPrivateProfileString.  The getters
// return `def` when the key is missing (or its text does not fit 0x20/0x40 bytes); Yes/No
// and true/false compare case-insensitively, anything else reads as No/false.  Floats are
// written with "%f".  (IniParserFix: the text through GetTypedText, i.e. trimmed.)
// FUNCTION: FILEMANAGER 0x10004590
int CIniFile::GetPrivateProfileInt(char const *section, char const *key, int def)
{
    char buf[0x40];
    if (!GetTypedText(this, section, key, "0", buf, 0x20))
        return def;
    return atoi(buf);
}

// FUNCTION: FILEMANAGER 0x100045d0
bool CIniFile::SetPrivateProfileInt(char const *section, char const *key, int value, char const *comment)
{
    char buf[0x40];
    itoa(value, buf, 10);
    return SetPrivateProfileString(section, key, buf, comment);
}

// FUNCTION: FILEMANAGER 0x10004610
float CIniFile::GetPrivateProfileFloat(char const *section, char const *key, float def)
{
    char buf[0x40];
    if (!GetTypedText(this, section, key, "0.0", buf, 0x20))
        return def;
    return (float)atof(buf);
}

// FUNCTION: FILEMANAGER 0x10004650
bool CIniFile::SetPrivateProfileFloat(char const *section, char const *key, float value, char const *comment)
{
    char buf[0x40];
#if _MSC_VER >= 1900
    Crt71F(buf, sizeof(buf), value);
#else
    sprintf(buf, "%f", value);
#endif
    return SetPrivateProfileString(section, key, buf, comment);
}

// FUNCTION: FILEMANAGER 0x100046a0
double CIniFile::GetPrivateProfileDouble(char const *section, char const *key, double def)
{
    char buf[0x40];
    if (!GetTypedText(this, section, key, "0.0", buf, 0x40))
        return def;
    return atof(buf);
}

// FUNCTION: FILEMANAGER 0x100046e0
bool CIniFile::SetPrivateProfileDouble(char const *section, char const *key, double value, char const *comment)
{
    char buf[0x40];
#if _MSC_VER >= 1900
    Crt71F(buf, sizeof(buf), value);
#else
    sprintf(buf, "%f", value);
#endif
    return SetPrivateProfileString(section, key, buf, comment);
}

// FUNCTION: FILEMANAGER 0x10004730
bool CIniFile::GetPrivateProfileYesNo(char const *section, char const *key, bool def)
{
    char buf[0x40];
    if (!GetTypedText(this, section, key, "No", buf, 0x20))
        return def;
    return strcmpi(buf, "Yes") == 0;
}

// FUNCTION: FILEMANAGER 0x10004780
bool CIniFile::SetPrivateProfileYesNo(char const *section, char const *key, bool value, char const *comment)
{
    return SetPrivateProfileString(section, key, value ? "Yes" : "No", comment);
}

// FUNCTION: FILEMANAGER 0x100047b0
bool CIniFile::GetPrivateProfileBool(char const *section, char const *key, bool def)
{
    char buf[0x40];
    if (!GetTypedText(this, section, key, "false", buf, 0x20))
        return def;
    return strcmpi(buf, "true") == 0;
}

// FUNCTION: FILEMANAGER 0x10004800
bool CIniFile::SetPrivateProfileBool(char const *section, char const *key, bool value, char const *comment)
{
    return SetPrivateProfileString(section, key, value ? "true" : "false", comment);
}

// Finds a key in a section.  Sequential reads are fast: the last hit and its successor are
// tried before the linear search (m_pLastEntry).
// FUNCTION: FILEMANAGER 0x10004830
CIniFile::strEntry *CIniFile::FindSectionEntry(strSection *section, char const *key)
{
    char buf[0x100];
    if (!section || !key || !*key)
        return 0;
    strncpy(buf, key, 0xff);
    buf[0xff] = 0;
    if (m_bCrypted)
        m_Crypt.EncodeString(buf);
    int hash = IniHash(buf);
    strEntry *e = m_pLastEntry;
    if (m_pLastEntry && hash == m_pLastEntry->hash && !strcmp(m_pLastEntry->key, buf))
        return m_pLastEntry;
    if (m_pLastEntry && (e = m_pLastEntry->next) && hash == e->hash && e->key && !strcmp(e->key, buf)) {
        m_pLastEntry = e;
        return e;
    }
    for (e = section->entries; e; e = e->next)
        if (hash == e->hash && e->key && strcmp(e->key, buf) == 0)
            break;
    m_pLastEntry = e;
    return e;
}

// Defines the character classes: `words` = word separators (as are '\n' and '\t'),
// a run of seps2 characters forms a word of its own, every seps3 character is a
// one-character word (NewLine splits at those class changes), `callback` = characters
// passed to Callback() while reading.
// FUNCTION: FILEMANAGER 0x100049d0
void CTextFile::SetSeparator(char *words, char *seps2, char *seps3, char *callback)
{
    unsigned int i;
    for (i = 0; i < 0x100; i++)
        m_acType[i] = 0;
    for (i = 0; i < strlen(seps3); i++)
        m_acType[(unsigned char)seps3[i]] = 8;
    for (i = 0; i < strlen(seps2); i++)
        m_acType[(unsigned char)seps2[i]] = 4;
    for (i = 0; i < strlen(words); i++)
        m_acType[(unsigned char)words[i]] = 0x80;
    m_acType['\n'] = 0x80;
    m_acType['\t'] = 0x80;
    m_acType['\r'] = 1;
    m_acType[0xff] = 2;
    for (i = 0; i < strlen(callback); i++)
        m_acType[(unsigned char)callback[i]] |= 0x10;
    m_nWords = 0;
}

// Reads the next line into m_szLine (at most 0xff characters) and splits it into words
// (at most 0x27).  Returns 0 at the end of the file.
// FUNCTION: FILEMANAGER 0x10004b10
int CTextFile::NewLine()
{
    LONGLONG ltT0 = g_fmLtOn ? LtNow() : 0;     // [Debug] LoadTimeLog
    char prev = (char)0x80;
    m_nWords = 0;
    if (!m_pFile)
        return 0;
    int n = 0;
    m_nLinePos = ftell(m_pFile);
    char c = fgetc(m_pFile);
    unsigned char type = m_acType[(unsigned char)c];
    char t = type & ~0x10;
    while (!(t & 3)) {
        if ((char)(t ^ prev) == 4 || (char)(t | prev) > 4) {
            ungetc(c, m_pFile);
            t = m_acType['\n'];
            c = '\n';
        } else if (type & 0x10) {
            Callback(c);
        }
        if (~(unsigned char)t & (unsigned char)prev & 0x80) {
            m_apWords[m_nWords] = &m_szLine[n];
            m_nWords += m_nWords < 0x27;
        }
        prev = t;
        m_szLine[n] = t < 0 ? 0 : c;
        n += n < 0xff;
        c = fgetc(m_pFile);
        type = m_acType[(unsigned char)c];
        t = type & ~0x10;
    }
    m_szLine[n] = 0;
    if (ltT0) {
        FmLtText *r = FmLtTextFind(this);
        if (r)
            r->lines += LtNow() - ltT0;
    }
    return t != 2;
}

// FUNCTION: FILEMANAGER 0x10004c60
int CTextFile::AssignFile(char *file)
{
    char buf[0x100];
    LONGLONG ltT0 = g_fmLtOn ? LtNow() : 0;     // [Debug] LoadTimeLog: the time from here to the close
    if (m_pFile) {
        if (ltT0)
            FmLtTextClose(this);
        fclose(m_pFile);
    }
    m_nWords = 0;
    m_nLinePos = 0;
    if (!file)
        return 0;
    strcpy(buf, file);
    m_pFile = fopen(buf, "rb");
    if (ltT0 && m_pFile)
        FmLtTextOpen(this, buf, ltT0);
    return m_pFile != 0;
}

// ---- 0x10005000 and up ----

// FUNCTION: FILEMANAGER 0x10005660
void CIniFile::DeleteAllSections(strSection **list)
{
    strSection *s = *list;
    while (s) {
        if (s->entries)
            DeleteAllEntries(&s->entries);
        if (s->name) {
            delete s->name;
            s->name = 0;
        }
        if (s->comment) {
            delete s->comment;
            s->comment = 0;
        }
        m_pLastSection = 0;
        m_pLastEntry = 0;
        strSection *next = s->next;
        delete s;
        s = next;
    }
    SECTION_MAP->clear();
}

// FUNCTION: FILEMANAGER 0x10005700
void CIniFile::Destroy()
{
    DeleteAllSections(&m_pSections);
    m_pSections = 0;
    m_pLastSection = 0;
    m_pLastEntry = 0;
    m_szFileName[0] = 0;
}

// FUNCTION: FILEMANAGER 0x10005730
void CIniFile::Empty()
{
    DeleteAllSections(&m_pSections);
    m_pSections = 0;
    m_pLastSection = 0;
    m_pLastEntry = 0;
}

// Copies the value (unscrambled) to `out`; if the key is missing or the value does not
// fit in `size` bytes, copies `def` and returns false.  The ...Ptr variants return the
// stored string itself (scrambled in a crypted file).
// FUNCTION: FILEMANAGER 0x100059b0
bool CIniFile::GetPrivateProfileString(char const *section, char const *key, char const *def, char *out, unsigned short size)
{
    strEntry *e = FindEntry(section, key);
    if (e && strlen(e->value) < size) {
        GetString(out, e->value);
        return true;
    }
    strcpy(out, def);
    return false;
}

// FUNCTION: FILEMANAGER 0x10005a20
char *CIniFile::GetPrivateProfileStringPtr(char const *section, char const *key, char *def)
{
    strEntry *e = FindEntry(section, key);
    if (e)
        return e->value;
    return def;
}

// FUNCTION: FILEMANAGER 0x10005a50
char *CIniFile::GetPrivateProfileCommentPtr(char const *section, char const *key, char *def)
{
    strEntry *e = FindEntry(section, key);
    if (e)
        return e->comment;
    return def;
}

// FUNCTION: FILEMANAGER 0x10005a80
bool CIniFile::DeleteSection(char const *section)
{
    strSection *s = FindSection(section);
    if (!s)
        return false;
    int h = IniHash(s->name);
    TIniSectionMap::iterator it;
    it = SECTION_MAP->find(h);
    while (it != SECTION_MAP->end()) {
        if (it->first != h)
            break;
        if (s == it->second) {
            SECTION_MAP->erase(it);
            break;
        }
        ++it;
    }
    if (s->entries) {
        DeleteAllEntries(&s->entries);
        s->entries = 0;
    }
    if (s->name) {
        delete s->name;
        s->name = 0;
    }
    if (s->comment) {
        delete s->comment;
        s->comment = 0;
    }
    m_pLastSection = 0;
    m_pLastEntry = 0;
    m_bModified = true;
    return true;
}

// Frees the entry's strings but leaves the (now empty) node in the section's list.
// FUNCTION: FILEMANAGER 0x10005b70
bool CIniFile::DeleteEntry(char const *section, char const *key)
{
    strEntry *e = FindEntry(section, key);
    if (!e)
        return false;
    if (e->key) {
        delete e->key;
        e->key = 0;
    }
    if (e->value) {
        delete e->value;
        e->value = 0;
    }
    if (e->comment) {
        delete e->comment;
        e->comment = 0;
    }
    m_pLastEntry = 0;
    m_bModified = true;
    return true;
}

// FUNCTION: FILEMANAGER 0x10005c00
bool CIniFile::SectionExists(char const *section)
{
    return FindSection(section) != 0;
}

// FUNCTION: FILEMANAGER 0x10005c20
bool CIniFile::EntryExists(char const *section, char const *key)
{
    return FindEntry(section, key) != 0;
}

// Finds a section: the cached last one, then its successor, then the hash index.  Like
// FindSectionEntry it also makes the hit the current section.
// FUNCTION: FILEMANAGER 0x10005760
CIniFile::strSection *CIniFile::FindSection(char const *name)
{
    char buf[0x100];
    if (!name || !*name)
        return 0;
    strncpy(buf, name, 0xff);
    buf[0xff] = 0;
    if (m_bCrypted)
        m_Crypt.EncodeString(buf);
    int h = IniHash(buf);
    strSection *&last = m_pLastSection;
    strSection *s = last;
    if (s && s->hash == h && s->name && !strcmp(s->name, buf))
        return s;
    m_pLastEntry = 0;
    if (m_pLastSection) {
        s = m_pLastSection->next;
        if (s && s->hash == h && STAB_SEL(s->name && !strcmp(s->name, buf), !strcmp(s->name, buf))) {   // KRN-21: a DeleteSection node keeps its hash with name = 0
            m_pLastSection = s;
            return s;
        }
    }
    TIniSectionMap::iterator it;
    it = SECTION_MAP->find(h);
    if (it == SECTION_MAP->end() || it->first != h)
        return 0;
    STAB_DO(for (; it != SECTION_MAP->end() && it->first == h; ++it) if (it->second->name && !strcmp(it->second->name, buf)) break; if (it == SECTION_MAP->end() || it->first != h) return 0) s = it->second;     // KRN-20: the section of that name among the colliding hashes, else none
    if (s->name && !strcmp(s->name, buf))
        m_pLastSection = s;
    return s;
}

// FUNCTION: FILEMANAGER 0x10005920
CIniFile::strEntry *CIniFile::FindEntry(char const *section, char const *key)
{
    strSection *s = FindSection(section);
    return FindSectionEntry(s, key);
}

// Creates a section from a parsed "[name] ;comment" line (`start`/`end` = indices of '['
// and ']', end -1 for a comment-only section) and makes it the current section.
// FUNCTION: FILEMANAGER 0x10005c50
void CIniFile::NewSection(char *line, int start, int end, int commentPos)
{
    strSection *s = new strSection;
    s->entries = 0;
    s->next = 0;
    s->name = 0;
    s->comment = 0; s->hash = 0;    // GW-NewSection: a comment-only section has no name to hash (1.4b left it unset;
                                    // always zeroed, no switch: the user, 2026-11-29; GWX's FileManager.dll fixed it too)
    if (end != -1) {
        char *name = new char[end - start];
        int len = end - start - 1;
        s->name = name;
        line += start + 1;
        if (len >= 0) {
            strncpy(name, line, len);
            name[len] = 0;
            if (m_bCrypted)
                m_Crypt.EncodeString(name);
        }
        s->hash = IniHash(s->name);
    }
    if (commentPos != -1) {
        // `line` advanced in place past the value (as AddEntry does)
        line += end - start + 1;
        int len = strlen(line);
        char *comment = new char[len + 1];
        s->comment = comment;
        if (len >= 0) {
            strncpy(comment, line, len);
            comment[len] = 0;
            if (m_bCrypted)
                m_Crypt.EncodeString(comment);
        }
    }
    SECTION_MAP->insert(TIniSectionMap::value_type(s->hash, s));
    strSection **pp = &m_pSections;
    if (m_pLastSection)
        pp = &m_pLastSection;
    while (*pp)
        pp = &(*pp)->next;
    *pp = s;
    m_pLastSection = s;
}

// Loads and parses a file (see the format note at the top).  A file starting with 0xAE is
// treated as crypted whatever the constructor said; a CIniFile created as crypted refuses a
// plain file (returning without closing it, as the original does).  Reports the byte count
// to the FileManager progress callback.
// FUNCTION: FILEMANAGER 0x10005dc0
bool CIniFile::CreateIniData(char const *file)
{
    char path[0x100];
    char line[INI_LINE_SIZE];
    m_pSections = 0;
    m_pLastSection = 0;
    m_pLastEntry = 0;
    m_szFileName[0] = 0;
    if (!file || !*file)
        return false;
    STAB_RETV(strlen(file) >= sizeof(path) || strlen(file) >= sizeof(m_szFileName), false) strcpy(m_szFileName, file);     // GW-CreateIniData: path buffers
    strcpy(path, file);
    FILE *fp = fopen(path, "rb");
    if (!fp)
        return false;
    LONGLONG ltT0 = g_fmLtOn ? LtNow() : 0;     // [Debug] LoadTimeLog: the parse of the file
    int eqPos = 0;
    int secStart = -1;
    int secEnd = -1;
    int commentPos = -1;
    int i = 0;
    m_bModified = false;
    int ch = fgetc(fp);
    char c = (char)ch;
    bool crypted = c == (char)0xae;
    bool pending = !crypted;
    if (crypted)
        m_bCrypted = true;
    if (m_bCrypted) {
        if (!crypted)
            { STAB_DO(fclose(fp); m_szFileName[0] = 0) return false; }    // KRN-22
        ch = fgetc(fp);
        if (ch == -1)
            { STAB_DO(fclose(fp); m_szFileName[0] = 0) return false; }    // KRN-22
        m_Crypt.ResetData();
        m_Crypt.m_cLast = (char)ch;
    }
    int count = 0;
    bool trimPadding = INI_PARSER_FIX() != 0;     // IniParserFix (read once per file)
    line[0] = 0;
next:
    while (STAB_SEL(1, i < INI_LINE_SIZE - 2)) {      // GW-CreateIniData: see the cut below
        if (pending)
            pending = false;
        else
            ch = fgetc(fp);
        count++;
        c = (char)ch;
        if (m_bCrypted && ch != -1)
            m_Crypt.DecodeChar(c);
        if (c == '\n' || c == '\r' || ch == -1) {
            line[i] = 0;
            if (secEnd != -1)
                NewSection(line, secStart, secEnd, commentPos);
            else if (eqPos > 0 || commentPos != -1 && m_pLastSection) {
                // IniParserFix: the spaces / tabs between a value and its inline comment are padding, not part
                // of the value ("x=true\t\t;[true or false]" is "true"); the comment moves left over them.  A
                // value without a comment keeps its blanks (texts use them, e.g. en_menu.txt "33= Mission ...").
                if (trimPadding && eqPos >= 0 && commentPos > eqPos) {
                    int k = commentPos;
                    while (k > eqPos + 1 && IniBlank(line[k - 1]))
                        k--;
                    if (k < commentPos) {
                        for (int j = 0; j <= i - commentPos; j++)     // (a loop: memmove is not among
                            line[k + j] = line[commentPos + j];       //  FileManager.dll's imports)
                        commentPos = k;
                    }
                }
                AddEntry(line, eqPos, commentPos);
            }
            else if (commentPos != -1)
                NewSection(line, secStart, -1, commentPos);
            commentPos = -1;
            i = 0;
            secStart = -1;
            secEnd = -1;
            eqPos = -1;
            if (ch == -1)
                break;
            goto next;
        }
        STAB_DO(if (i >= INI_LINE_SIZE - 2) goto next) if (c == ';' && commentPos == -1)     // GW-CreateIniData: the rest of a too-long line is dropped
            commentPos = i;
        if (commentPos == -1) {
            if (c == '[') {
                if (secStart == -1) {
                    secStart = i;
                    line[i++] = c;
                    goto next;
                }
            } else if (c == ']') {
                if (secStart != -1) {
                    secEnd = i;
                    line[i++] = c;
                    goto next;
                }
            } else if (c == '=') {
                eqPos = i;
                line[i++] = c;
                goto next;
            }
        }
        if (c == '|')
            c = '\n';
        line[i++] = c;
    }
    fclose(fp);
    if (ltT0)
        g_fmLt->File(LT_INI, file, (unsigned int)count, LtNow() - ltT0, 0);
    sVirtual *cb;
    unsigned int param;
    GetFileCallback(&cb, &param);
    if (cb)
        cb->Message(param, count, 0);
    return true;
}

// Sets (creating section and key as needed) a value and optionally its comment; marks the
// file modified.  Nothing is written until SaveFile.
// FUNCTION: FILEMANAGER 0x10006090
bool CIniFile::SetPrivateProfileString(char const *section, char const *key, char const *value, char const *comment)
{
    char buf[INI_LINE_SIZE];
    if (!section || !key || !value)
        return false;
    strSection *s = FindSection(section);
    if (!s) {
        STAB_RETV(strlen(section) + 3 > sizeof(buf), false) sprintf(buf, "[%s]", section);   // GW-SetPrivateProfileString: buf (only a new section is printed into it)
        NewSection(buf, 0, strlen(section) + 1, -1);
        s = m_pLastSection;
    }
    m_pLastSection = s;
    strEntry *e = FindSectionEntry(s, key);
    if (!e) {
        STAB_RETV(strlen(key) + strlen(value) + 2 > sizeof(buf), false) sprintf(buf, "%s=%s", key, value);   // GW-SetPrivateProfileString: buf (only a new key is printed into it)
        AddEntry(buf, strlen(key), -1);
    } else {
        delete e->value;
        int len = strlen(value);
        e->value = new char[len + 1];
        SetString(e->value, value, len);
    }
    if (comment) {
        e = FindSectionEntry(s, key);
        if (e) {
            if (e->comment)
                delete e->comment;
            int len = strlen(comment);
            e->comment = new char[len + 1];
            SetString(e->comment, comment, len);
        }
    }
    m_bModified = true;
    return true;
}

// FUNCTION: FILEMANAGER 0x10006230
void CIniFile::AddNewSection(char const *section)
{
    char buf[INI_LINE_SIZE];
    sprintf(buf, "[%s]", section);
    NewSection(buf, 0, strlen(section) + 1, -1);
}

// FUNCTION: FILEMANAGER 0x10006310
// (CIniFile::`default constructor closure')

// Shared access to an ini file: returns the cached CIniFile for this exact path string,
// loading it on first use (the `crypted` argument only matters then).
// FUNCTION: FILEMANAGER 0x10006320
CIniFile *CIniFile::GetIniFile(char const *file, bool crypted)
{
    if (!file)
        return 0;
    int len = strlen(file);
    if (!len)
        return 0;
    sRefTarget *r = inilist->FindByName((char *)file);
    if (!r) {
        r = new CIniFileRef((sRuntimeInstance **)&inilist);
        EngSetIdPtr(r, 0, new CIniFile(file, crypted));
        r->name = new char[strlen(file) + 1];
        strcpy(r->name, file);
    }
    return (CIniFile *)EngIdPtr(r, 0);
}

inline CIniFileRef::CIniFileRef(sRuntimeInstance **l) : sRefTarget(l) { }

// FUNCTION: FILEMANAGER 0x10006290
CIniFile::CIniFile(char const *file, bool crypted)
{
    m_pData = new TIniSectionMap;
    m_bCrypted = crypted;
    m_bModified = false;
    CreateIniData(file);
}

// FUNCTION: FILEMANAGER 0x100063e0
// (CIniFileRef::`scalar deleting destructor')

// FUNCTION: FILEMANAGER 0x10006400
CIniFile::~CIniFile()
{
    DeleteAllSections(&m_pSections);
    m_pSections = 0;
    m_szFileName[0] = 0;
    m_pLastSection = 0;
    m_pLastEntry = 0;
    delete SECTION_MAP;
}

// FUNCTION: FILEMANAGER 0x10006480
// (CIniFile::`vector deleting destructor')

// <xtree> members of TIniSectionMap emitted in this TU:
// FUNCTION: FILEMANAGER 0x100051a0
// (_Tree::_Lrotate)
// FUNCTION: FILEMANAGER 0x10005200
// (_Tree::_Erase)
// FUNCTION: FILEMANAGER 0x10005250
// (_Tree::_Buynode())
// FUNCTION: FILEMANAGER 0x10005300
// (_Tree::_Buynode(_Larg, _Parg, _Rarg, _Val, _Carg))
// FUNCTION: FILEMANAGER 0x100053a0
// (_Tree::find: `find`, not lower_bound; it re-checks the key)
// FUNCTION: FILEMANAGER 0x10005410
// (_Tree::erase(first, last))
// FUNCTION: FILEMANAGER 0x100054d0
// (_Tree::_Insert)
// FUNCTION: FILEMANAGER 0x10005940
// (_Tree::insert)
// FUNCTION: FILEMANAGER 0x10004cf0
// (_Tree::_Rrotate)

// Compiler-generated / class-inline members emitted at the class definitions (FileManager.h):
// FUNCTION: FILEMANAGER 0x10003ed0
// ??0CIniFile@@QAE@ABV0@@Z
// FUNCTION: FILEMANAGER 0x10003f80
// ??4CIniFile@@QAEAAV0@ABV0@@Z
// FUNCTION: FILEMANAGER 0x10004020
// ?Callback@CTextFile@@MAEXD@Z
// FUNCTION: FILEMANAGER 0x10004030
// ??1CTextFile@@QAE@XZ
// FUNCTION: FILEMANAGER 0x10004050
// ?GetWordNo@CTextFile@@QAEPADH@Z
// FUNCTION: FILEMANAGER 0x10004070
// ?GetWordsNo@CTextFile@@QAEHXZ
// FUNCTION: FILEMANAGER 0x10004080
// ?IsWordNo@CTextFile@@QAEHHPAD@Z
// FUNCTION: FILEMANAGER 0x100040b0
// ?Seek@CTextFile@@QAEXJ@Z
// FUNCTION: FILEMANAGER 0x100040d0
// ?GetIntNo@CTextFile@@QAEHH@Z
// FUNCTION: FILEMANAGER 0x10004100
// ?GetFloatNo@CTextFile@@QAEMH@Z
// FUNCTION: FILEMANAGER 0x10004130
// ?GetBoolNo@CTextFile@@QAE_NH@Z
// FUNCTION: FILEMANAGER 0x10004170
// ??0CTextFile@@QAE@ABV0@@Z
// FUNCTION: FILEMANAGER 0x100041e0
// ??4CTextFile@@QAEAAV0@ABV0@@Z
// FUNCTION: FILEMANAGER 0x10004260
// IniHash (IniFileData.h)
