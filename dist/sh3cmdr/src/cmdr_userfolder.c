/* cmdr_userfolder.c -- the code the SH3 Commander patch adds to SH3Cmdr.exe (3.2.0.203).
 *
 * SH3 Commander finds the game's folder in My Documents by reading 3 bytes at file offset 0x9678 of
 * FileManager.dll (the original's "SH3" literal; GWX's DLL has "KC" there, OneAlex's "tst").  Our
 * FileManager.dll takes the name from communitypatches.ini instead, so the patch replaces that read with
 * a call to CmdrUserFolder, which picks the name with the same rules as the game:
 *
 *   communitypatches.ini missing (or a folder)              -> "SH3"
 *   [General] Enabled = 0 / false / off / no                -> "SH3"
 *   [Misc] UserFolderName, else [GWX] UserFolderName, else  -> "KC" (the GWX default)
 *   a name that is no single folder (empty, > 15 characters,
 *   \ / : * ? " < > | or a control character, ".", "..")    -> "SH3"
 *
 * (CommunityPatches.cpp: Load, Apply, ParseBool, ValidUserFolderName; CPInterface.cpp: PluginOptionsOf.)
 *
 * Built by build_blob.cmd into a fixed-address image (no relocations, no imports, no CRT): the two
 * Windows functions are called through SH3Cmdr.exe's own import address table.
 */
#include <windows.h>

typedef DWORD (WINAPI *PFN_GPPS)(LPCSTR, LPCSTR, LPCSTR, LPSTR, DWORD, LPCSTR);
typedef DWORD (WINAPI *PFN_GFA)(LPCSTR);
#define pGetPrivateProfileStringA (*(PFN_GPPS *)0x004AF340)   /* SH3Cmdr.exe IAT, kernel32 */
#define pGetFileAttributesA       (*(PFN_GFA *)0x004AF358)

static int IsBlank(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
static char Lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }

/* CommunityPatches.cpp Trim, in place */
static void Trim(char *s, int cutComment)
{
    char *p = s;
    int n = 0, i;
    while (IsBlank(*p))
        p++;
    while (p[n] && !(cutComment && p[n] == ';'))
        n++;
    while (n > 0 && IsBlank(p[n - 1]))
        n--;
    for (i = 0; i < n; i++)
        s[i] = p[i];
    s[n] = 0;
}

static int EqualNoCase(const char *a, const char *b)
{
    while (*a && Lower(*a) == Lower(*b)) {
        a++;
        b++;
    }
    return Lower(*a) == Lower(*b);
}

/* ParseBool's "off" words; anything else (also a malformed value) keeps the default, on */
static int IsOff(const char *s)
{
    return EqualNoCase(s, "0") || EqualNoCase(s, "false") || EqualNoCase(s, "off") || EqualNoCase(s, "no");
}

/* ValidUserFolderName, on a trimmed name */
static int ValidName(const char *s)
{
    int n = 0, i;
    const char *bad = "\\/:*?\"<>|";
    while (s[n])
        n++;
    if (n == 0 || n >= 16)
        return 0;
    for (i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        const char *b;
        if (c < 0x20 || c == 0x7f)
            return 0;
        for (b = bad; *b; b++)
            if (c == (unsigned char)*b)
                return 0;
        if (c == '.' && s[i + 1] == '.')
            return 0;
    }
    if (n == 1 && s[0] == '.')
        return 0;
    return 1;
}

static void Copy(char *d, const char *s)
{
    while ((*d++ = *s++) != 0)
        ;
}

static int Missing(const char *s) { return s[0] == 1 && s[1] == 0; }

/* dir: SH3Cmdr's game folder (a Delphi string: NULL when empty, normally ends in '\');
 * out: SH3Cmdr's 0x105-byte buffer; gets the folder name, NUL-terminated (at most 16 bytes). */
void __stdcall CmdrUserFolder(const char *dir, char *out)
{
    char ini[1024], buf[512];
    static const char kMissing[] = "\x01";
    int n = 0;
    DWORD attr;

    Copy(out, "SH3");
    if (dir)
        while (dir[n] && n < 900) {
            ini[n] = dir[n];
            n++;
        }
    if (n > 0 && ini[n - 1] != '\\' && ini[n - 1] != '/')
        ini[n++] = '\\';
    Copy(ini + n, "communitypatches.ini");

    attr = pGetFileAttributesA(ini);
    if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY))
        return;                                     /* no ini: the vanilla game */

    pGetPrivateProfileStringA("General", "Enabled", kMissing, buf, sizeof(buf), ini);
    if (!Missing(buf)) {
        Trim(buf, 1);
        if (IsOff(buf))
            return;                                 /* Enabled=0: the vanilla game */
    }

    pGetPrivateProfileStringA("Misc", "UserFolderName", kMissing, buf, sizeof(buf), ini);
    if (Missing(buf))
        pGetPrivateProfileStringA("GWX", "UserFolderName", kMissing, buf, sizeof(buf), ini);
    if (Missing(buf)) {
        Copy(out, "KC");                            /* key missing: the GWX default */
        return;
    }
    Trim(buf, 0);
    if (ValidName(buf))
        Copy(out, buf);
}
