// DatStream.h - part of the public interface of Utils.dll (see Utils.h).
#ifndef UTILS_DATSTREAM_H
#define UTILS_DATSTREAM_H

#include "UtilsDefs.h"

// Stream interfaces; the implementations are local to Utils.dll (DatStream.cpp).
// The user-declared inline constructors keep cl from deferring the implementations'
// constructors (and NewDatStream) to the end of DatStream.obj.
// Only the factories are exported (member-level UTILS_API): no vftable/implicit
// members of the interfaces appear in the export table.
class IDatRead
{
public:
    virtual void Release() = 0;
    virtual unsigned int Read(void *dst, unsigned int n) = 0;
    virtual unsigned int ReadString(char *dst, unsigned int max) = 0;
    virtual unsigned int Skip(unsigned int n) = 0;
    static UTILS_API IDatRead *__cdecl NewDatStream(char *data, int size);
    IDatRead() {}
};

class IDatWrite
{
public:
    virtual void Release() = 0;
    virtual void Write(void *src, int n) = 0;
    virtual void Reserve(char *src, int n) = 0;   // leaves n zero bytes, filled from src by Flush()
    virtual int GetPos() = 0;
    virtual void Flush() = 0;
    static UTILS_API IDatWrite *__cdecl NewDatStream(char *&data, int &size);
    IDatWrite() {}
};

#endif // UTILS_DATSTREAM_H
