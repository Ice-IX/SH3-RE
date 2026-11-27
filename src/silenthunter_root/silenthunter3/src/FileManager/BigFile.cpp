// BigFile.cpp - big files (archives): CreateBigFile packs a directory tree into
// "<name>.BFI" (index: count, then name\0 + size per file) and "<name>.BFD" (data);
// CBigFileManager, the CIBigFileManager implementation, loads indexes into a
// std::map from the file-name hash to the entry (FileManager.dll 0x10001000-0x1000271f,
// plus the static initializer/terminator 0x10008010/0x10008090).  Original file name unknown.
#define FM_USE_STRUCTS
#define FM_USE_BIGFILEMANAGER
#include "FileManager.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <io.h>
#include <direct.h>
#include "../Kernel/Kernel.h"
// The class definitions emit SFindItem/SGetFileInfo/SFileBlock::operator= (0x10001000/20/40), IsPathSep/RoundPow2Up (0x10001060/80) and CIBigFileManager's dtor/ctor/copy ctor (0x100010a0/b0/c0); then come the engine operators (COMDATs first emitted here: new 0x100010d0, delete 0x100010f0).
#include "../Kernel/EngOperators.h"
#include <map>
#ifdef STAB_ENABLED     // (the include only in the fixed build: in the reference build an #include shifts the codegen)
#include "../Stability/Stability.h"
#else
#define STAB_DO(stmt)
#endif
// Size in bytes of a plain disk file (0 if it does not exist); no folder mapping.
// FUNCTION: FILEMANAGER 0x100011b0
long GetFileSize(char *file)
{
    WIN32_FILE_ATTRIBUTE_DATA data;
    return GetFileAttributesEx(file, GetFileExInfoStandard, &data) ? data.nFileSizeLow : 0;
}

// CreateBigFile's recursion: appends every file below `dir` (relative to the current
// directory) to the index ("<path>\0" + u32 size) and its bytes to the data file, in
// _findfirst order, and counts them.  Copies in 1 KB chunks.
// FUNCTION: FILEMANAGER 0x100011e0
void BigFileAddDir(char *dir, FILE *index, FILE *data, int *count)
{
    // Function-local static (0x1000d0d0): cl gives it its own .bss section after the TU's
    // .bss (ms_pIBFManager 0x1000d0c8, s_BigFileManagerInit 0x1000d0cc), as in the original.
    static char s_acCopyBuffer[0x1000];
    char path[0x400];
    _finddata_t fd;
    strcpy(path, dir);
    strcat(path, "*");
    long h = _findfirst(path, &fd);
    if (h == -1) {
        _findclose(h);
        return;
    }
    do {
        if (strcmp(fd.name, ".") != 0 && strcmp(fd.name, "..") != 0) {
            if (fd.attrib & _A_SUBDIR) {
                strcpy(path, dir);
                strcat(path, fd.name);
                strcat(path, "/");
                BigFileAddDir(path, index, data, count);
            } else {
                strcpy(path, dir);
                strcat(path, fd.name);
                fwrite(path, 1, strlen(path) + 1, index);
                fwrite(&fd.size, 1, 4, index);
                (*count)++;
                FILE *f = fopen(path, "rb");
                size_t n;
                while ((n = fread(s_acCopyBuffer, 1, 0x400, f)) != 0)
                    fwrite(s_acCopyBuffer, 1, n, data);
                fclose(f);
            }
        }
    } while (_findnext(h, &fd) == 0);
    _findclose(h);
}

// Packs the tree below srcDir into outDir/<name>.BFI and outDir/<name>.BFD (a tool
// function: the game itself only reads big files).  The index starts with a u32 file count,
// written as 0 first and patched at the end.  File offsets are not stored: they are the
// running sum of the sizes (OpenBigFile recomputes them).
// FUNCTION: FILEMANAGER 0x10001450
void CreateBigFile(char *name, char *srcDir, char *outDir)
{
    char index[0x200];
    char data[0x200];
    if (!name || !srcDir || !strcmp(srcDir, outDir))
        return;
    char cwd[0x400] = "";
    if (getcwd(cwd, 0x400) && chdir(srcDir) == 0) {
        sprintf(index, "%s/%s.%s", outDir, name, "BFI");
        sprintf(data, "%s/%s.%s", outDir, name, "BFD");
        FILE *fi = fopen(index, "wb");
        FILE *fd = fopen(data, "wb");
        char path[0x200] = "";
        int count = 0;
        fwrite(&count, 1, 4, fi);
        BigFileAddDir(path, fi, fd, &count);
        fseek(fi, 0, SEEK_SET);
        fwrite(&count, 1, 4, fi);
        fclose(fi);
        fclose(fd);
        chdir(cwd);
    }
}

struct SBigArchive;

// One file of an archive (0x10 bytes).
struct SBigFileEntry
{
    char        *name;      // +0x00 "<dir>/<file>", lower case, '/' separators
    int          offset;    // +0x04 in the .BFD
    int          size;      // +0x08
    SBigArchive *archive;   // +0x0C

    SBigFileEntry(char *file, char *dir, int off, int len);
    ~SBigFileEntry() { if (name) delete name; }
};

// One loaded archive (0x10 bytes).
struct SBigArchive
{
    char           *name;     // +0x00 the .BFD path
    char           *dir;      // +0x04 the index's directory (OpenBigFile's useDir)
    unsigned int    count;    // +0x08
    SBigFileEntry **entries;  // +0x0C

    SBigArchive() { name = 0; dir = 0; count = 0; entries = 0; }
    ~SBigArchive()
    {
        if (name)
            delete name;
        if (dir)
            delete dir;
        if (entries) {
            for (unsigned int i = 0; i < count; i++)
                if (entries[i])
                    delete entries[i];
            delete entries;
        }
    }
};

// The stored name is "<dir>/<file>" (or just <file>), normalised to lower case with '/'
// separators, so lookups are case-insensitive and accept either separator.
// FUNCTION: FILEMANAGER 0x100015e0
SBigFileEntry::SBigFileEntry(char *file, char *dir, int off, int len)
{
    name = 0;
    archive = 0;
    offset = 0;
    size = 0;
    if (!file)
        return;
    if (dir) {
        name = new char[strlen(file) + strlen(dir) + 2];
        sprintf(name, "%s/%s", dir, file);
    } else {
        name = new char[strlen(file) + 1];
        strcpy(name, file);
    }
    for (int i = 0; i < (int)strlen(name); i++) {
        name[i] = tolower(name[i]);
        if (name[i] == '\\')
            name[i] = '/';
    }
    offset = off;
    size = len;
    archive = 0;
}

// Key of the file map: h = h * 33 + c over the normalised name (starting at 0).  The map
// stores the hash only, so two names with the same hash collide: std::map::insert keeps
// the entry loaded first.
inline unsigned long BigFileHash(char const *s)
{
    unsigned long h = 0;
    while (*s)
        h = h * 33 + *s++;
    return h;
}

typedef std::map<unsigned long, SBigFileEntry *> TBigFileMap;

// The one big-file manager (CIBigFileManager::ms_pIBFManager): every opened archive and
// one lookup map over the files of all of them.
class CBigFileManager : public CIBigFileManager
{
public:
    int           m_nArchives;    // +0x04
    SBigArchive **m_ppArchives;   // +0x08  grown by one per OpenBigFile
    TBigFileMap   m_Files;        // +0x0C  BigFileHash(name) -> entry, all archives

    CBigFileManager()
    {
        m_ppArchives = 0;
        m_nArchives = 0;
    }
    virtual ~CBigFileManager();
    virtual void OpenBigFile(char const *index, bool useDir);
    virtual bool FileExists(char const *file);
    virtual long GetFileSize(char const *file);
    virtual int FileRead(char const *file, int offset, int size, char **data);

    SBigFileEntry *FindFile(char const *file);
};

// Looks a path up in the map after the same normalisation as SBigFileEntry's.
// FUNCTION: FILEMANAGER 0x10001ff0
SBigFileEntry *CBigFileManager::FindFile(char const *file)
{
    if (!file)
        return 0;
    int len = strlen(file);
    char *s = new char[len + 1];
    strcpy(s, file);
    for (int i = 0; i < len; i++) {
        s[i] = tolower(s[i]);
        if (s[i] == '\\')
            s[i] = '/';
    }
    unsigned long h = BigFileHash(s);
    STAB_DO(TBigFileMap::iterator f = m_Files.find(h); bool ok = f != m_Files.end() && f->second->name && !strcmp(f->second->name, s); delete s; return ok ? f->second : 0) delete s;     // KRN-23: a hash hit must also be that file's name
    TBigFileMap::iterator it = m_Files.find(h);
    if (it != m_Files.end())
        return it->second;
    return 0;
}

// FUNCTION: FILEMANAGER 0x100020d0
bool CBigFileManager::FileExists(char const *file)
{
    return FindFile(file) ? true : false;
}

// FUNCTION: FILEMANAGER 0x100020f0
long CBigFileManager::GetFileSize(char const *file)
{
    SBigFileEntry *e = FindFile(file);
    if (!e)
        return 0;
    return e->size;
}

// Reads `size` bytes (0 = to the end; clamped to the file) from `offset` of an archived
// file into *data, allocating it when *data is null.  Returns the byte count, -1 on error.
// The .BFD is opened and closed on every call.
// FUNCTION: FILEMANAGER 0x10002110
int CBigFileManager::FileRead(char const *file, int offset, int size, char **data)
{
    if (!data || !file || !*file)
        return -1;
    SBigFileEntry *e = FindFile(file);
    if (!e)
        return -1;
    int total = e->size;
    if (offset < 0 || offset >= total)
        return -1;
    if (!size)
        size = total;
    if (offset + size > total)
        size = total - offset;
    FILE *f = fopen(e->archive->name, "rb");
    if (!f)
        return -1;
    if (!*data) {
        *data = new char[size];
        if (!*data) {
            fclose(f);
            return -1;
        }
    }
    fseek(f, e->offset + offset, SEEK_SET);
    int n = fread(*data, 1, size, f);
    fclose(f);
    return n;
}

// Loads a .BFI index (read whole) and registers its files; the data file is the same path
// with the extension replaced by "BFD".  Each entry's offset is the sum of the sizes of the
// entries before it.  An empty or short-read index is ignored.
// FUNCTION: FILEMANAGER 0x10002390
void CBigFileManager::OpenBigFile(char const *index, bool useDir)
{
    char name[0x200] = "";
    char dir[0x200] = "";
    WIN32_FILE_ATTRIBUTE_DATA attr;
    SplitFilePath(index, dir, name);
    if (!GetFileAttributesEx(index, GetFileExInfoStandard, &attr) || !attr.nFileSizeLow)
        return;
    unsigned int size = attr.nFileSizeLow;      // kept in a register (esi) like the original
    char *buf = (char *)EngAlloc(size, 0, 0);
    if (!buf)
        return;
    FILE *f = fopen(index, "rb");
    unsigned int n = fread(buf, 1, size, f);
    fclose(f);
    if (n == size) {
        SBigArchive *a = new SBigArchive;
        SBigArchive **list = (SBigArchive **)EngAlloc((m_nArchives + 1) * 4, 0, 0);
        for (int i = 0; i < m_nArchives; i++)
            list[i] = m_ppArchives[i];
        list[m_nArchives] = a;
        EngFree(m_ppArchives);
        m_nArchives++;
        m_ppArchives = list;
        a->count = *(unsigned int *)buf;
        char *p = buf + 4;
        a->name = (char *)EngAlloc(strlen(index) + 1, 0, 0);
        strcpy(a->name, index);
        strcpy(a->name + strlen(index) - 3, "BFD");
        if (useDir && dir[0]) {
            a->dir = (char *)EngAlloc(strlen(dir) + 1, 0, 0);
            strcpy(a->dir, dir);
        }
        a->entries = (SBigFileEntry **)EngAlloc(a->count * 4, 0, 0);
        int offset = 0;
        for (unsigned int i = 0; i < a->count; i++) {
            int len = strlen(p);
            int fsize = *(int *)(p + len + 1);
            a->entries[i] = new SBigFileEntry(p, a->dir, offset, fsize);
            a->entries[i]->archive = a;
            SBigFileEntry *e = a->entries[i];
            m_Files.insert(TBigFileMap::value_type(BigFileHash(e->name), e));
            offset += fsize;
            p += len + 5;
        }
    }
    EngFree(buf);
}

// FUNCTION: FILEMANAGER 0x10002680
CBigFileManager::~CBigFileManager()
{
    if (m_ppArchives) {
        for (int i = 0; i < m_nArchives; i++) {
            if (m_ppArchives[i])
                delete m_ppArchives[i];
        }
        EngFree(m_ppArchives);
    }
}

CIBigFileManager *CIBigFileManager::ms_pIBFManager = 0;

// Creates the manager at DLL load (0x10008010) and deletes it at unload (0x10008090).
static struct CBigFileManagerInit
{
    __forceinline CBigFileManagerInit() { CIBigFileManager::ms_pIBFManager = new CBigFileManager; }
    ~CBigFileManagerInit()
    {
        if (CIBigFileManager::ms_pIBFManager)
            delete CIBigFileManager::ms_pIBFManager;
        CIBigFileManager::ms_pIBFManager = 0;
    }
} s_BigFileManagerInit;

// Compiler-generated / header-inline members (FileManager.h, <stdexcept>, <xtree>):
// FUNCTION: FILEMANAGER 0x10001000
// ??4SFindItem@@QAEAAU0@ABU0@@Z
// FUNCTION: FILEMANAGER 0x10001020
// ??4SGetFileInfo@@QAEAAU0@ABU0@@Z
// FUNCTION: FILEMANAGER 0x10001040
// ??4SFileBlock@@QAEAAU0@ABU0@@Z
// FUNCTION: FILEMANAGER 0x10001060
// ?IsPathSep@@YA_ND@Z
// FUNCTION: FILEMANAGER 0x10001080
// ?RoundPow2Up@@YAKKK@Z
// FUNCTION: FILEMANAGER 0x100010a0
// ??1CIBigFileManager@@UAE@XZ
// FUNCTION: FILEMANAGER 0x100010b0
// ??0CIBigFileManager@@QAE@XZ
// FUNCTION: FILEMANAGER 0x100010c0
// ??0CIBigFileManager@@QAE@ABV0@@Z
// FUNCTION: FILEMANAGER 0x100010d0
// operator new / new[] (EngAlloc(n, 0, 0))
// FUNCTION: FILEMANAGER 0x100010f0
// operator delete (EngFree)
// FUNCTION: FILEMANAGER 0x10001100
// std::logic_error::what
// FUNCTION: FILEMANAGER 0x10001110
// std::logic_error scalar deleting dtor
// FUNCTION: FILEMANAGER 0x10001150
// std::length_error scalar deleting dtor
// FUNCTION: FILEMANAGER 0x10001180
// std::out_of_range scalar deleting dtor
// FUNCTION: FILEMANAGER 0x100016f0
// _Tree_nod::_Node::_Node
// FUNCTION: FILEMANAGER 0x10001730
// _Tree::_Max
// FUNCTION: FILEMANAGER 0x10001750
// _Tree::_Min
// FUNCTION: FILEMANAGER 0x10001770
// _Tree::const_iterator::_Dec
// FUNCTION: FILEMANAGER 0x100017d0
// CIBigFileManager vector deleting dtor
// FUNCTION: FILEMANAGER 0x10001830
// SBigArchive::~SBigArchive
// FUNCTION: FILEMANAGER 0x100018a0
// _Tree::const_iterator::_Inc
// FUNCTION: FILEMANAGER 0x10001900
// _Tree::_Buynode(_Larg, _Parg, _Rarg, _Val, _Carg)
// FUNCTION: FILEMANAGER 0x100019a0
// _Tree::_Buynode()
// FUNCTION: FILEMANAGER 0x10001a50
// _Tree::_Erase
// FUNCTION: FILEMANAGER 0x10001aa0
// _Tree::find
// FUNCTION: FILEMANAGER 0x10001b10
// _Tree::_Insert
// FUNCTION: FILEMANAGER 0x10001ca0
// ?
// FUNCTION: FILEMANAGER 0x10001cd0
// ?
// FUNCTION: FILEMANAGER 0x10001d00
// _Tree::erase(iterator)
// FUNCTION: FILEMANAGER 0x10001fa0
// std::logic_error::~logic_error
// FUNCTION: FILEMANAGER 0x10001fc0
// std::out_of_range copy ctor
// FUNCTION: FILEMANAGER 0x10002210
// _Tree::insert(value)
// FUNCTION: FILEMANAGER 0x100022d0
// _Tree::erase(first, last)
// FUNCTION: FILEMANAGER 0x10002700
// CBigFileManager scalar deleting dtor
// FUNCTION: FILEMANAGER 0x10008010
// static initializer (new CBigFileManager)
// FUNCTION: FILEMANAGER 0x10008090
// static terminator (delete ms_pIBFManager)
