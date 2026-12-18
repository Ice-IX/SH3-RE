// FileManager.h - public interface of FileManager.dll (paths, ini files, plain and
// encrypted config files, big-file archives).
//
// Original header name unknown (FileManager.dll source: fmutil.cpp).  Use the Steam
// FileManager.dll as reference (the GWX copy differs).
//
// sh3.exe imports everything here through __declspec(dllimport).
//
// NOTE: <windows.h> is included on purpose: CIniFile declares GetPrivateProfileInt and
// GetPrivateProfileString, which the Win32 macros rename to ...A; the DLL exports
// exactly those renamed names (?GetPrivateProfileIntA@CIniFile@@...).
#ifndef FILEMANAGER_FILEMANAGER_H
#define FILEMANAGER_FILEMANAGER_H

#if _MSC_VER > 1000
#pragma once
#endif

#include <windows.h>

#ifdef FILEMANAGER_EXPORTS
#define FILEMANAGER_API __declspec(dllexport)
#else
#define FILEMANAGER_API __declspec(dllimport)
#endif
#ifndef ENG_STATIC_ASSERT   // compile-time checks usable by VC7.1 (no static_assert).  D10 (docs/modernization/STAGE3C_WORKPLAN.md): ENG_ASSERT_SIZE / _OFFSET = the in-memory x86 layout, checked on x86 only; ENG_ASSERT_ARCH(sizeof / offsetof, x86, x64) = checked on both (save / network / mod structures, our modules' interfaces)
#define ENG_CAT2_(a, b) a##b
#define ENG_CAT_(a, b) ENG_CAT2_(a, b)
#define ENG_STATIC_ASSERT(cond) typedef char ENG_CAT_(eng_static_assert_, __LINE__)[(cond) ? 1 : -1]
#define ENG_ASSERT_SIZE(type, size) ENG_STATIC_ASSERT(sizeof(void *) != 4 || sizeof(type) == (size))
#define ENG_ASSERT_OFFSET(type, member, off) ENG_STATIC_ASSERT(sizeof(void *) != 4 || offsetof(type, member) == (off))
#define ENG_ASSERT_ARCH(value, x86, x64) ENG_STATIC_ASSERT((value) == (sizeof(void *) == 4 ? (x86) : (x64)))
#endif
#ifndef ENG_NO_IMPLICIT_MOVE   // as Kernel.h: no exported implicit move members under VS2022 (stage 3a)
#if defined(_MSC_VER) && _MSC_VER >= 1900
#define ENG_NO_IMPLICIT_MOVE(T) T &operator=(const T &) = default;
#else
#define ENG_NO_IMPLICIT_MOVE(T)
#endif
#endif
#include <stddef.h>

struct _iobuf;
struct sVirtual;      // Kernel.dll
struct sTexture;      // Kernel.dll
struct sRefTarget;    // Kernel.dll

// DLL build (FILEMANAGER_EXPORTS): every TU that sees a dllexport class emits its implicit
// copy ctor/operator=, so a DLL TU selects the classes it sees with FM_USE_<X> before
// including this header; clients see everything.
#ifndef FILEMANAGER_EXPORTS
#define FM_USE_STRUCTS          // SFindItem, SGetFileInfo, SFileBlock
#define FM_USE_CFGCRYPT
#define FM_USE_INIFILE
#define FM_USE_STDFILE
#define FM_USE_TEXTFILE
#define FM_USE_FOLDERMANAGER
#define FM_USE_BIGFILEMANAGER
#define FM_USE_ARCHIVE          // SArchiveFile, SArchive, CArchiveProto
#define FM_USE_LOCALPROTO
#define FM_STRUCT_API
#else
#define FM_STRUCT_API FILEMANAGER_API   // the DLL exports the structs' operator=
#endif
#ifdef FM_USE_INIFILE
#define FM_USE_CFGCRYPT         // CIniFile::m_Crypt
#endif
#ifdef FM_USE_STDFILE
#define FM_USE_STRUCTS          // CStdFile::m_Blocks
#endif

struct SFindItem;
struct SGetFileInfo;
struct SFileBlock;
struct SArchive;
struct SArchiveFile;
// Item kinds for EnumItems: EnumFiles passes 0, EnumFolders 1.
enum ENUMITEM { ENUMITEM_FILES = 0, ENUMITEM_FOLDERS = 1 };

#ifdef FM_USE_STRUCTS
// One name returned by EnumFiles/EnumFolders.
struct FM_STRUCT_API SFindItem
{ ENG_NO_IMPLICIT_MOVE(SFindItem)
    char szName[0x20];
};

// Result of FileGetInfo: the mapped root and the path below it.
struct FM_STRUCT_API SGetFileInfo
{ ENG_NO_IMPLICIT_MOVE(SGetFileInfo)
    char szRoot[0x100];       // +0x000 folder map root ("" for a plain local file)
    char szPath[0x100];       // +0x100 path relative to the root
    int  nType;               // +0x200 1 local folder, 3 archive
};

// A memory block (FileWriteEx; CStdFile holds 0x80 of them).  8 bytes.
struct FM_STRUCT_API SFileBlock
{ ENG_NO_IMPLICIT_MOVE(SFileBlock)
    char *data;
    int   size;
};
#endif

class CFolderManager;

// ---------------------------------------------------------------------------
// Free functions
// ---------------------------------------------------------------------------
#ifdef FILEMANAGER_EXPORTS
// Exported inline helpers (0x10001060/0x10001080 in the DLL).
FILEMANAGER_API inline bool IsPathSep(char c) { return c == '/' || c == '\\'; }
FILEMANAGER_API inline unsigned long RoundPow2Up(unsigned long n, unsigned long a) { return (n + a - 1) & ~(a - 1); }
#else
FILEMANAGER_API bool IsPathSep(char c);
FILEMANAGER_API unsigned long RoundPow2Up(unsigned long, unsigned long);
#endif
FILEMANAGER_API long GetFileSize(char *file);
FILEMANAGER_API void CreateBigFile(char *, char *, char *);
FILEMANAGER_API void SetFileCallback(sVirtual *cb, unsigned int param);
FILEMANAGER_API void GetFileCallback(sVirtual **cb, unsigned int *param);
FILEMANAGER_API bool EnumFiles(char const *mask, SFindItem *items, int *count);
FILEMANAGER_API bool EnumFolders(char const *mask, SFindItem *items, int *count);
FILEMANAGER_API bool WriteBinaryFile(char *file, char *data, int size, bool);
FILEMANAGER_API char *ReadBinaryFile(char *file, int *size);
FILEMANAGER_API sTexture *LoadTgaTexture(char *, char *, unsigned int, unsigned int);
FILEMANAGER_API sTexture *LoadTgaTexture(char *, unsigned int, unsigned int, char *);
FILEMANAGER_API void SetFolderManager(CFolderManager *fm);
FILEMANAGER_API bool FileGetInfo(char const *, SGetFileInfo *, bool);
FILEMANAGER_API bool RemoveFile(char *file);
FILEMANAGER_API bool ExistFile(char *file);
FILEMANAGER_API unsigned int FileGetSize(char *file);
FILEMANAGER_API int FileRead(char const *file, int offset, int size, char **data);
FILEMANAGER_API int FileWrite(char const *file, int size, char const *data);
FILEMANAGER_API int FileWriteEx(char const *file, int count, SFileBlock const *const blocks);
FILEMANAGER_API bool FileGetPath(char const *, char *, bool);
FILEMANAGER_API char *StrCopyN(char *dst, char const *src, int n);
FILEMANAGER_API void PathCopy(char *dst, char const *src);
FILEMANAGER_API void PathCat(char *dst, char const *src);
FILEMANAGER_API bool MakePath(char *, char const *, char const *);
FILEMANAGER_API bool IsPathEqual(char const *, char const *);
FILEMANAGER_API int FindPathSepReverse(char const *path, int from);
FILEMANAGER_API void ConvertToLocalPath(char *);
FILEMANAGER_API void CopyToLocalPath(char *, char const *);
FILEMANAGER_API bool PathCmpWildcard(char const *, char const *);
FILEMANAGER_API bool SplitFilePath(char const *, char *, char *);
FILEMANAGER_API void ResetFileBlocks(SFileBlock *const blocks, int count);
FILEMANAGER_API void FreeFileBlocks(SFileBlock *const blocks, int count);
FILEMANAGER_API char *FileMemAlloc(int size);
FILEMANAGER_API void FileMemFree(char *p);
FILEMANAGER_API unsigned short GetU16LE(char const *);
FILEMANAGER_API unsigned long GetU32LE(char const *);
FILEMANAGER_API void SetU16LE(char *, unsigned short);
FILEMANAGER_API void SetU32LE(char *, unsigned long);
FILEMANAGER_API char *GetUserPath();
FILEMANAGER_API int SetUserPath();
FILEMANAGER_API char *GetDataPath();
FILEMANAGER_API char *GetPlayerPath();
FILEMANAGER_API char *GetCurrentPlayer();
FILEMANAGER_API void SetCurrentPlayer(char *name);
FILEMANAGER_API char *GetSaveLoadPath();
FILEMANAGER_API void SetSaveLoadPath(char *);
FILEMANAGER_API char *GetSaveLoadFile();
FILEMANAGER_API void SetSaveLoadFile(char *);

#ifdef FM_USE_CFGCRYPT
// ---------------------------------------------------------------------------
// Config-file scrambler.  vtable: [0] ~CCfgCrypt
// ---------------------------------------------------------------------------
class FILEMANAGER_API CCfgCrypt
{
public:
    int  m_nPosV1;              // +0x04  position in m_acV1 (0..28)
    int  m_nPosV2;              // +0x08  position in m_acV2 (0..38)
    int  m_nPosV3;              // +0x0C  position in m_acV3 (0..40)
    char m_cLast;           // +0x10  previous cipher byte (CharCombineE/D chaining)
    // (no explicit padding: the implicit copy ctor/operator= copy exactly these fields)

    CCfgCrypt();
    virtual ~CCfgCrypt();
    void ResetData();
#ifdef FILEMANAGER_EXPORTS
    void SetLastChar(char c) { m_cLast = c; }   // emitted first in CfgCrypt.obj (0x10002720)
#else
    void SetLastChar(char c);
#endif
    void EncodeChar(char &c);
    void DecodeChar(char &c);
    void EncodeString(char *s);
    void DecodeString(char *s);
    void EncodeVector(char *const v, int n);
    void DecodeVector(char *const v, int n);
    void CharCombineE(char &c);
    void CharCombineD(char &c);
    void Xor13(char &c);
protected:
#ifdef FILEMANAGER_EXPORTS
    // key streams of 29, 39 and 41 bytes (0x10002730/50/70)
    unsigned char GetB1() { unsigned char b = m_acV1[m_nPosV1]; if (++m_nPosV1 >= 29) m_nPosV1 = 0; return b; }
    unsigned char GetB2() { unsigned char b = m_acV2[m_nPosV2]; if (++m_nPosV2 >= 39) m_nPosV2 = 0; return b; }
    unsigned char GetB3() { unsigned char b = m_acV3[m_nPosV3]; if (++m_nPosV3 >= 41) m_nPosV3 = 0; return b; }
#else
    unsigned char GetB1();
    unsigned char GetB2();
    unsigned char GetB3();
#endif
    // arrays (decorated 1QBEB like a const pointer); defined in CfgCrypt.cpp
    static unsigned char const m_acV1[];
    static unsigned char const m_acV2[];
    static unsigned char const m_acV3[];
    static unsigned char const m_acAE[];
    static unsigned char const m_acAD[];
    static unsigned char const m_acXS[];
};
ENG_ASSERT_SIZE(CCfgCrypt, 0x14);
#endif // FM_USE_CFGCRYPT

#ifdef FM_USE_INIFILE
// ---------------------------------------------------------------------------
// Ini file (sections/entries kept in memory, optionally encrypted).
// vtable: [0] ~CIniFile [1] Empty [2] DeleteSection [3] SectionExists
//  [4] AddNewSection [5] EntryExists [6] DeleteEntry [7] GetPrivateProfileString
//  [8] GetPrivateProfileStringPtr [9] SetPrivateProfileString
//  [10] GetPrivateProfileInt [11] SetPrivateProfileInt [12] GetPrivateProfileFloat
//  [13] SetPrivateProfileFloat [14] GetPrivateProfileDouble
//  [15] SetPrivateProfileDouble [16] GetPrivateProfileYesNo
//  [17] SetPrivateProfileYesNo [18] GetPrivateProfileBool
//  [19] SetPrivateProfileBool [20] GetPrivateProfileCommentPtr
// ---------------------------------------------------------------------------
class FILEMANAGER_API CIniFile
{
public:
    struct strEntry;
    struct strSection;

    char        m_szFileName[0xff];   // +0x004  (0xff: the implicit copy ctor/op= copy 255 bytes)
    strSection *m_pSections;          // +0x104
    strSection *m_pLastSection;       // +0x108  current section (last found / added)
    strEntry   *m_pLastEntry;         // +0x10C  FindSectionEntry's cache of the last hit
    void       *m_pData;              // +0x110  section index by name hash (IniFileData.h)
    bool        m_bModified;          // +0x114  set by Set*/Delete*, cleared by SaveFile
    bool        m_bCrypted;           // +0x115  ctor arg
    CCfgCrypt   m_Crypt;              // +0x118

    CIniFile(char const *file = 0, bool crypted = false);
    virtual ~CIniFile();
    virtual void Empty();
    virtual bool DeleteSection(char const *section);
    virtual bool SectionExists(char const *section);
    virtual void AddNewSection(char const *section);
    virtual bool EntryExists(char const *section, char const *key);
    virtual bool DeleteEntry(char const *section, char const *key);
    virtual bool GetPrivateProfileString(char const *section, char const *key, char const *def, char *out, unsigned short size);
    virtual char *GetPrivateProfileStringPtr(char const *section, char const *key, char *def);
    virtual bool SetPrivateProfileString(char const *section, char const *key, char const *value, char const *comment);
    virtual int GetPrivateProfileInt(char const *section, char const *key, int def);
    virtual bool SetPrivateProfileInt(char const *section, char const *key, int value, char const *comment);
    virtual float GetPrivateProfileFloat(char const *section, char const *key, float def);
    virtual bool SetPrivateProfileFloat(char const *section, char const *key, float value, char const *comment);
    virtual double GetPrivateProfileDouble(char const *section, char const *key, double def);
    virtual bool SetPrivateProfileDouble(char const *section, char const *key, double value, char const *comment);
    virtual bool GetPrivateProfileYesNo(char const *section, char const *key, bool def);
    virtual bool SetPrivateProfileYesNo(char const *section, char const *key, bool value, char const *comment);
    virtual bool GetPrivateProfileBool(char const *section, char const *key, bool def);
    virtual bool SetPrivateProfileBool(char const *section, char const *key, bool value, char const *comment);
    virtual char *GetPrivateProfileCommentPtr(char const *section, char const *key, char *def);

    bool CreateIniData(char const *file);
    bool FileExist(char const *file);
    bool SaveFile(bool);
    bool SaveFileAs(char const *file);
    void Destroy();
    static CIniFile *__cdecl GetIniFile(char const *file, bool crypted);
    static void __cdecl CloseAllIniFiles();

protected:
    void DeleteAllEntries(strEntry **);
    void DeleteAllSections(strSection **);
    bool WriteStringToFile(char *, _iobuf *);
    void SetString(char *, char const *, int);
    void GetString(char *, char const *);
    void AddEntry(char *, int, int);
    void NewSection(char *, int, int, int);
    strEntry *FindSectionEntry(strSection *, char const *);
    strSection *FindSection(char const *);
    strEntry *FindEntry(char const *, char const *);
    static sRefTarget *inilist;
};
ENG_ASSERT_OFFSET(CIniFile, m_Crypt, 0x118);
ENG_ASSERT_SIZE(CIniFile, 0x12C);
#endif // FM_USE_INIFILE

#ifdef FM_USE_STDFILE
// ---------------------------------------------------------------------------
// Buffered file.  vtable: [0] ~CStdFile
// ---------------------------------------------------------------------------
class FILEMANAGER_API CStdFile
{
public:
    // No explicit padding members: the implicit copy ctor/operator= (0x10007080/0x100070f0)
    // copy exactly these fields.
    SFileBlock m_Blocks[0x80];        // +0x004  read mode: the whole file in block 0;
                                      //         write mode: 0x7d00-byte blocks
    int        m_nBlocks;             // +0x404  blocks in use
    int        m_nPos;                // +0x408  position (in the last block when writing)
    bool       m_bOpen;               // +0x40C
    int        m_nMode;               // +0x410  1 read, 2 write (Open's mode)
    bool       m_bExtBuffer;          // +0x414  block 0 is the caller's buffer (not freed)
    char       m_szName[0x100];       // +0x415

    CStdFile();
    virtual ~CStdFile();
    bool Open(char const *file, unsigned int mode, char *buf, int size);
    bool Close();
#ifdef FILEMANAGER_EXPORTS
    bool IsOpen() { return m_bOpen; }   // emitted first in StdFile.obj (0x10007070)
#else
    bool IsOpen();
#endif
    bool Eof();
    int Seek(long off, int whence);
    long Tell();
    long GetSize();
    int Read(char *buf, int size);
    int Write(char const *buf, int size);
    int GetChar();
    int UngetChar(int c);
    int ReadTextLine(char *line);
    int WriteText(char const *text);
    int __cdecl WriteTextF(char const *fmt, ...);
};
ENG_ASSERT_OFFSET(CStdFile, m_nBlocks, 0x404);
ENG_ASSERT_OFFSET(CStdFile, m_bExtBuffer, 0x414);
ENG_ASSERT_OFFSET(CStdFile, m_szName, 0x415);
ENG_ASSERT_SIZE(CStdFile, 0x518);
#endif // FM_USE_STDFILE

#ifdef FM_USE_TEXTFILE
// Tokenising text file.  vtable: [0] Callback (no virtual destructor).
#ifdef FILEMANAGER_EXPORTS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
// [Debug] LoadTimeLog (Kernel/LoadTimes.h; IniFile.cpp): a text file's time from AssignFile to its close.  The
// close hook is a pointer defined here (selectany, 0), set by IniFile.cpp when the log is on, so that code that
// includes this view without IniFile.cpp (tests) links as before.
class CTextFile;
typedef void (*FmLtTextCloseFn)(CTextFile *t);
__declspec(selectany) FmLtTextCloseFn g_fmLtTextClose = 0;
#endif
// Character classes in m_acType: 0x80 separator (ends a word), 0x10 "callback" char,
// 8/4 the third/second SetSeparator sets, 1 '\r', 2 end of file (0xff).
class FILEMANAGER_API CTextFile
{
#ifdef FILEMANAGER_EXPORTS
    // The DLL emits these inline members in this order right after CIniFile's implicit
    // members (IniFile.obj 0x10004020-0x10004130), then CTextFile's copy ctor/op=.
protected:
    virtual void Callback(char) {}
public:
    ~CTextFile() { if (m_pFile) { if (g_fmLtTextClose) g_fmLtTextClose(this); fclose(m_pFile); } }
    char *GetWordNo(int i) { if (i > m_nWords || i <= 0) return 0; return m_apWords[i - 1]; }
    int GetWordsNo() { return m_nWords; }
    int IsWordNo(int i, char *s) { if (i > m_nWords || i <= 0) return 0; return strcmpi(m_apWords[i - 1], s) == 0; }
    void Seek(long pos) { fseek(m_pFile, pos, SEEK_SET); }
    int GetIntNo(int i) { return atoi(GetWordNo(i)); }
    float GetFloatNo(int i) { return (float)atof(GetWordNo(i)); }
    bool GetBoolNo(int i) { return atoi(GetWordNo(i)) == 0 ? false : true; }
#endif
public:
    char         *m_apWords[0x28];     // +0x004 word starts in m_szLine (GetWordNo is 1-based)
    unsigned char m_acType[0x100];     // +0x0A4 character classes (SetSeparator)
    char          m_szLine[0x100];     // +0x1A4 current line, separators replaced by 0
    _iobuf       *m_pFile;             // +0x2A4
    long          m_nLinePos;          // +0x2A8 ftell() at the start of the line
    int           m_nWords;            // +0x2AC

    CTextFile();
    int AssignFile(char *file);
    int NewLine();
    void SetSeparator(char *, char *, char *, char *);
#ifndef FILEMANAGER_EXPORTS
    ~CTextFile();
    void Seek(long);
    int GetWordsNo();
    char *GetWordNo(int);
    int IsWordNo(int, char *);
    int GetIntNo(int);
    float GetFloatNo(int);
    bool GetBoolNo(int);
protected:
    virtual void Callback(char c);
#endif
};
ENG_ASSERT_OFFSET(CTextFile, m_pFile, 0x2A4);
ENG_ASSERT_SIZE(CTextFile, 0x2B0);
#endif // FM_USE_TEXTFILE

#ifdef FM_USE_FOLDERMANAGER
// Virtual folder mapping (0x18208 bytes).  vtable: [0] ~CFolderManager
class FILEMANAGER_API CFolderManager
{
public:
    struct SFolderMap
    {
        char szName[0x100];   // +0x000 virtual folder name
        int  nType;           // +0x100 1 local folder, 3 archive
        char szArchive[0x100];// +0x104 archive / alias (FolderAddPath arg 3)
        char szRoot[0x100];   // +0x204 local root (FolderAddPath arg 4): a directory, or the archive path for type 3
    };
    SFolderMap m_aMaps[0x80];         // +0x00004
    int        m_nMaps;               // +0x18204

    CFolderManager();
    virtual ~CFolderManager();
    void ResetData();
    bool FolderAddPath(char const *, int, char const *, char const *);
    bool EnumItems(char const *, SFindItem *, int *, ENUMITEM);
    bool GetFileInfo(char const *, SGetFileInfo *, bool);
protected:
#ifdef FILEMANAGER_EXPORTS
    // emitted first in fmutil.obj (0x10002b50), at the class definition
    bool IsMapListValidIndex(int i) const { return i >= 0 && i < m_nMaps; }
#else
    bool IsMapListValidIndex(int) const;
#endif
    int FindMapIndex(char const *, int) const;
    bool SplitFolderStringAuto(char const *, char *, char *);
};
ENG_ASSERT_OFFSET(CFolderManager, m_nMaps, 0x18204);
ENG_ASSERT_SIZE(CFolderManager, 0x18208);
#endif // FM_USE_FOLDERMANAGER

#ifdef FM_USE_BIGFILEMANAGER
// Big-file (archive) manager interface.  The instance (BigFile.cpp's CBigFileManager)
// is created by a static initializer of the DLL (0x10008010) and deleted at exit.
// vtable: [0] ~CIBigFileManager [1] OpenBigFile [2] FileExists [3] GetFileSize [4] FileRead
// (names of [2]/[3] ours; sh3.exe calls [1] and [4]).
class FILEMANAGER_API CIBigFileManager
{
public:
#ifdef FILEMANAGER_EXPORTS
    // in-class: emitted in BigFile.obj in this order (0x100010a0/0x100010b0, then the
    // implicit copy ctor 0x100010c0) and inlined into CBigFileManager's ctor/dtor
    virtual ~CIBigFileManager() {}
    CIBigFileManager() {}
#else
    CIBigFileManager();
    virtual ~CIBigFileManager();
#endif
    // add the archive "<index>.BFI" (its data file is "<index>.BFD"); useDir: file names
    // are prefixed with the index file's directory
    virtual void OpenBigFile(char const *index, bool useDir) = 0;
    virtual bool FileExists(char const *file) = 0;
    virtual long GetFileSize(char const *file) = 0;
    virtual int FileRead(char const *file, int offset, int size, char **data) = 0;

    static CIBigFileManager *ms_pIBFManager;
};
#endif // FM_USE_BIGFILEMANAGER

#ifdef FM_USE_ARCHIVE
// Archive directory entries (operator= exported, emitted in fmutil.obj 0x10002be0/0x10002c00).
// An archive is a "<name>" file: a 0x7d00-byte index (0x10-byte header, u32 file count at
// +0xc, then 0x28-byte entries {u32 id, u32 size, char name[0x20]}) followed by the data,
// each file 4-byte aligned (CArchiveProto::LoadIndex/LoadData).
struct FM_STRUCT_API SArchiveFile
{ ENG_NO_IMPLICIT_MOVE(SArchiveFile)
    char  szName[0x20];               // +0x00
    int   nOffset;                    // +0x20  offset in the data part
    int   nSize;                      // +0x24
    int   nId;                        // +0x28  first u32 of the index entry
};
struct FM_STRUCT_API SArchive
{ ENG_NO_IMPLICIT_MOVE(SArchive)
    char          szName[0x100];      // +0x000
    int           nFiles;             // +0x100
    SArchiveFile *pFiles;             // +0x104  index (FileMemAlloc)
    char         *pData;              // +0x108  whole data part (FileMemAlloc)
};
ENG_ASSERT_SIZE(SArchiveFile, 0x2c);
ENG_ASSERT_SIZE(SArchive, 0x10c);

class FILEMANAGER_API CArchiveProto
{
public: ENG_NO_IMPLICIT_MOVE(CArchiveProto)
    static bool __cdecl AddArchive(char const *);
    static bool __cdecl LoadIndex(char const *, bool);
    static bool __cdecl LoadData(char const *, bool);
    static bool __cdecl EnumItems(char const *, char const *, SFindItem *, int *, ENUMITEM);
    static bool __cdecl RemoveFile(char const *, char const *);
    static char *__cdecl GetFileData(char const *, char const *);
    static int __cdecl FileRead(char const *, char const *, int, int, char **);
    static int __cdecl FileWriteEx(char const *, char const *, int, SFileBlock const *const);
    static bool __cdecl FileExists(char const *, char const *);
    static long __cdecl GetFileSize(char const *, char const *);
protected:
    static SArchive *__cdecl FindArchive(char const *);
    static SArchiveFile *__cdecl FindArchiveFile(SArchive *, char const *);
    static SArchiveFile *__cdecl FindFile(char const *, char const *);
    // arrays (decorated like pointers: ?m_tmpBuff@CArchiveProto@@1PADA)
    static char m_tmpBuff[0x7d00];    // 0x1000e0e0  index buffer
    static SArchive m_aArchives[0x10];// 0x10015de0
    static int m_nArchives;           // 0x10016ea0
};
#endif // FM_USE_ARCHIVE

#ifdef FM_USE_LOCALPROTO
class FILEMANAGER_API CLocalProto
{
public: ENG_NO_IMPLICIT_MOVE(CLocalProto)
    static bool __cdecl EnumItems(char const *, char const *, SFindItem *, int *, ENUMITEM);
    static bool __cdecl FileExists(char const *, char const *);
    static bool __cdecl RemoveFile(char const *, char const *);
    static long __cdecl GetFileSize(char const *, char const *);
    static int __cdecl FileRead(char const *, char const *, int, int, char **);
    static int __cdecl FileWriteEx(char const *, char const *, int, SFileBlock const *const);
};
#endif // FM_USE_LOCALPROTO

#endif // FILEMANAGER_FILEMANAGER_H
