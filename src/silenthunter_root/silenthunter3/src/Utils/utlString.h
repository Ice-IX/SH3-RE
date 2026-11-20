// utlString.h - part of the public interface of Utils.dll (see Utils.h).
#ifndef UTILS_UTLSTRING_H
#define UTILS_UTLSTRING_H

#include "UtilsDefs.h"

namespace utl {

// Heap string.  vtable: [0] ~CString [1] operator=(char const *)
// [2] operator=(CString const &) [3] operator+=(char const *)
// (MSVC lays out overloaded virtuals in reverse declaration order.)
class UTILS_API CString
{
public:
    char *m_pBuf;      // +0x04
    int   m_nSize;     // +0x08

    CString(CString const &s);
    CString(int size = 0);
    CString(char const *s);
    virtual ~CString();
    virtual CString &operator=(CString const &s);
    virtual CString &operator=(char const *s);
    virtual CString &operator+=(char const *s);
    char const *c_str() const;
    int Len() const;
    int Size() const;
    bool operator==(CString const &s) const;
    bool operator<(CString const &s) const;
    bool operator>(CString const &s) const;
};
ENG_ASSERT_SIZE(CString, 0xC);

} // namespace utl

#endif // UTILS_UTLSTRING_H
