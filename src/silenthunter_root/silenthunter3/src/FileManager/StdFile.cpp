// StdFile.cpp - CStdFile: a whole-file buffer read through FileRead / written through
// FileWriteEx (FileManager.dll, 0x10007070-0x1000793f).
//
// Original file name unknown.  The object starts with CStdFile's header members
// (IsOpen, then the implicit copy ctor and operator=), so the class header is first
// seen here.
#define FM_USE_STDFILE
#include "FileManager.h"
#include "../Kernel/Kernel.h"
#include "../Kernel/EngOperators.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

// Write-mode block size: data accumulates in up to 0x80 blocks of 0x7d00 bytes (so at most
// 4,096,000 bytes per file) and reaches the disk only in Close.  Read mode loads the whole
// file into block 0 at Open.  Paths go through the folder manager (FileRead/FileWriteEx).
#define STDFILE_BLOCK_SIZE 0x7d00

// FUNCTION: FILEMANAGER 0x10007070
// (CStdFile::IsOpen: in-class, FileManager.h)

// FUNCTION: FILEMANAGER 0x10007170
CStdFile::CStdFile()
{
    m_bOpen = false;
    m_nBlocks = 0;
    m_nPos = 0;
    m_nMode = 0;
    m_bExtBuffer = false;
    m_szName[0] = 0;
    ResetFileBlocks(m_Blocks, 0x80);
}

// FUNCTION: FILEMANAGER 0x100071c0
CStdFile::~CStdFile()
{
    if (!m_bExtBuffer)
        FreeFileBlocks(m_Blocks, m_nBlocks);
}

// Open is defined before Close (which it calls), so cl defers it to the end of the object,
// after ??_ECStdFile (0x100077a0), as in the original (relink, docs/filemanager.md).
// mode 1 = read, 2 = write.  buf/size: an optional caller buffer (read: the file is read
// into it, at most `size` bytes; write: output is limited to it); both or neither.
// FUNCTION: FILEMANAGER 0x10007850
bool CStdFile::Open(char const *file, unsigned int mode, char *buf, int size)
{
    if ((buf && !size) || (!buf && size))
        return false;
    if (IsOpen())
        Close();
    if (buf)
        m_bExtBuffer = true;
    switch (mode) {
    case 1:
        m_Blocks[0].data = buf;
        m_Blocks[0].size = FileRead(file, 0, size, &m_Blocks[0].data);
        if (m_Blocks[0].size < 0)
            break;
        m_bOpen = true;
        m_nBlocks = 1;
        break;
    case 2:
        if (m_bExtBuffer) {
            m_Blocks[0].data = buf;
            m_Blocks[0].size = size;
        } else {
            m_Blocks[0].data = FileMemAlloc(STDFILE_BLOCK_SIZE);
            if (!m_Blocks[0].data)
                return false;
            m_Blocks[0].size = STDFILE_BLOCK_SIZE;
        }
        m_bOpen = true;
        m_nBlocks = 1;
        break;
    default:
        m_bOpen = false;
        break;
    }
    if (m_bOpen) {
        PathCopy(m_szName, file);
        m_nMode = mode;
    }
    return m_bOpen;
}

// Write mode: flushes all blocks to the file in one FileWriteEx.  Returns false on a write
// error or when nothing was open.
// FUNCTION: FILEMANAGER 0x100071f0
bool CStdFile::Close()
{
    bool ok = true;
    if (!IsOpen())
        ok = false;
    else if (m_nMode == 2) {
        m_Blocks[m_nBlocks - 1].size = m_nPos;
        if (FileWriteEx(m_szName, m_nBlocks, m_Blocks) < 0)
            ok = false;
    }
    if (!m_bExtBuffer)
        FreeFileBlocks(m_Blocks, m_nBlocks);
    m_nBlocks = 0;
    m_nPos = 0;
    m_nMode = 0;
    m_bOpen = false;
    m_szName[0] = 0;
    m_bExtBuffer = false;
    return ok;
}

// FUNCTION: FILEMANAGER 0x10007280
bool CStdFile::Eof()
{
    if (!m_bOpen)
        return true;
    if (m_nMode != 1)
        return false;
    return m_nPos >= m_Blocks[0].size;
}

// FUNCTION: FILEMANAGER 0x100072b0
int CStdFile::Seek(long off, int whence)
{
    if (!m_bOpen || m_nMode != 1)
        return -1;
    long pos;
    switch (whence) {
    case SEEK_SET:
        pos = off;
        break;
    case SEEK_CUR:
        pos = m_nPos + off;
        break;
    case SEEK_END:
        pos = m_Blocks[0].size + off;
        break;
    default:
        return -1;
    }
    if (pos < 0 || pos >= m_Blocks[0].size)
        return -1;
    m_nPos = pos;
    return 0;
}

// FUNCTION: FILEMANAGER 0x10007310
long CStdFile::Tell()
{
    if (m_bOpen && m_nMode == 1)
        return m_nPos;
    return 0;
}

// FUNCTION: FILEMANAGER 0x10007330
long CStdFile::GetSize()
{
    if (m_bOpen && m_nMode == 1)
        return m_Blocks[0].size;
    return 0;
}

// FUNCTION: FILEMANAGER 0x10007350
int CStdFile::Read(char *buf, int size)
{
    if (!buf || !m_bOpen || Eof() || !(m_nMode & 1))
        return -1;
    if (m_nPos + size > m_Blocks[0].size)
        size = m_Blocks[0].size - m_nPos;
    if (size) {
        memcpy(buf, m_Blocks[0].data + m_nPos, size);
        m_nPos += size;
    }
    return size;
}

// FUNCTION: FILEMANAGER 0x100073d0
int CStdFile::Write(char const *buf, int size)
{
    if (!buf || size < 0 || !m_bOpen || !(m_nMode & 2))
        return -1;
    if (size == 0)
        return 0;
    if (m_bExtBuffer) {
        if (m_nPos + size > m_Blocks[0].size)
            size = m_Blocks[0].size - m_nPos;
        if (size) {
            memcpy(m_Blocks[0].data + m_nPos, buf, size);
            m_nPos += size;
        }
        return size;
    }
    int written = 0;
    while (m_nPos + size > m_Blocks[m_nBlocks - 1].size) {
        int avail = m_Blocks[m_nBlocks - 1].size - m_nPos;
        if (avail == 0) {
            if (m_nBlocks >= 0x80)
                return written;
            m_Blocks[m_nBlocks].data = FileMemAlloc(STDFILE_BLOCK_SIZE);
            if (!m_Blocks[m_nBlocks].data)
                return written;
            m_Blocks[m_nBlocks].size = STDFILE_BLOCK_SIZE;
            m_nPos = 0;
            m_nBlocks++;
        } else {
            memcpy(m_Blocks[m_nBlocks - 1].data + m_nPos, buf, avail);
            buf += avail;
            size -= avail;
            m_nPos += avail;
            written += avail;
        }
    }
    if (size) {
        memcpy(m_Blocks[m_nBlocks - 1].data + m_nPos, buf, size);
        m_nPos += size;
        written += size;
    }
    return written;
}

// FUNCTION: FILEMANAGER 0x100075a0
int CStdFile::GetChar()
{
    if (!m_bOpen || Eof() || !(m_nMode & 1))
        return -1;
    return (unsigned char)m_Blocks[0].data[m_nPos++];
}

// FUNCTION: FILEMANAGER 0x100075f0
int CStdFile::UngetChar(int c)
{
    if (!m_bOpen || !(m_nMode & 1))
        return -1;
    int pos = m_nPos - 1;
    if (pos < 0 || pos >= m_Blocks[0].size)
        return -1;
    m_nPos = pos;
    m_Blocks[0].data[pos] = (char)c;
    return c;
}

// Next line without its "\r\n" (at most 0x1fe characters); -1 at the end of the file.
// FUNCTION: FILEMANAGER 0x10007630
int CStdFile::ReadTextLine(char *line)
{
    char buf[0x200];
    int n = 0;
    int c = GetChar();
    if (c == -1)
        return -1;
    do {
        if (c == '\n')
            break;
        if (c != '\r') {
            buf[n++] = (char)c;
            if (n >= 0x1ff)
                break;
        }
        c = GetChar();
    } while (c != -1);
    buf[n] = 0;
    strcpy(line, buf);
    return 0;
}

// FUNCTION: FILEMANAGER 0x10007700
int CStdFile::WriteText(char const *text)
{
    int len = strlen(text);
    return Write(text, len) >= len ? 0 : -1;
}

// FUNCTION: FILEMANAGER 0x10007740
int __cdecl CStdFile::WriteTextF(char const *fmt, ...)
{
    char buf[0x200];
    va_list args;
    va_start(args, fmt);
    vsprintf(buf, fmt, args);
    int len = strlen(buf);
    return Write(buf, len) >= len ? 0 : -1;
}

// Compiler-generated members of CStdFile (emitted at the class definition):
// FUNCTION: FILEMANAGER 0x10007080
// (CStdFile::CStdFile(CStdFile const &))
// FUNCTION: FILEMANAGER 0x100070f0
// (CStdFile::operator=)
// FUNCTION: FILEMANAGER 0x100077a0
// (CStdFile::`vector deleting destructor')
