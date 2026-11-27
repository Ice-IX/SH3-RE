// CString.cpp - utl::CString, a heap string with a capacity (Utils.dll 0x100038a0-0x10003e31).
// m_nSize is the buffer size in bytes (including the terminator); the buffer only grows.
// Comparisons use strcmp, falling back to comparing the pointers when one buffer is null.
#include <string.h>
#include "../Kernel/Kernel.h"
#include "utlString.h"
#include "../Stability/Stability.h"
namespace utl {

// FUNCTION: UTILS 0x100038a0
CString::CString(CString const &s)
{
    m_nSize = 0;
    m_pBuf = NULL;
    *this = s;
}

// FUNCTION: UTILS 0x100038d0
char const *CString::c_str() const
{
    return m_pBuf;
}

// FUNCTION: UTILS 0x100038e0
int CString::Len() const
{
    return m_pBuf ? strlen(m_pBuf) : 0;
}

// FUNCTION: UTILS 0x10003900
int CString::Size() const
{
    return m_nSize;
}

// FUNCTION: UTILS 0x10003910
bool CString::operator==(CString const &s) const
{
    if (m_pBuf && s.m_pBuf)
        return strcmp(m_pBuf, s.m_pBuf) == 0;
    return m_pBuf == s.m_pBuf;
}

// FUNCTION: UTILS 0x10003980
bool CString::operator<(CString const &s) const
{
    if (m_pBuf && s.m_pBuf)
        return strcmp(m_pBuf, s.m_pBuf) < 0;
    return m_pBuf < s.m_pBuf;
}

// FUNCTION: UTILS 0x100039f0
bool CString::operator>(CString const &s) const
{
    if (m_pBuf && s.m_pBuf)
        return strcmp(m_pBuf, s.m_pBuf) > 0;
    return m_pBuf > s.m_pBuf;
}

// FUNCTION: UTILS 0x10003a60
CString::CString(int size)
{
    m_pBuf = NULL;
    m_nSize = size + 1;
    if (m_nSize)
        m_pBuf = (char *)EngAlloc(m_nSize, 0, 0);
    if (m_pBuf)
        memset(m_pBuf, m_nSize, 0);   // (sic: fill and count swapped in the original; it reads m_nSize and clears nothing)
    else
        m_nSize = 0;
}

// FUNCTION: UTILS 0x10003ab0
CString::CString(char const *s)
{
    m_pBuf = NULL;
    m_nSize = s ? strlen(s) + 1 : 1;
    if (m_nSize)
        m_pBuf = (char *)EngAlloc(m_nSize, 0, 0);
    if (m_pBuf)
        STAB_SEL(s ? strcpy(m_pBuf, s) : (m_pBuf[0] = 0, m_pBuf), strcpy(m_pBuf, s));     // KRN-32: CString(NULL) is ""
    else
        m_nSize = 0;
}

// FUNCTION: UTILS 0x10003b30
CString::~CString()
{
    if (m_pBuf)
        EngFree(m_pBuf);
}

// FUNCTION: UTILS 0x10003b50
CString &CString::operator=(CString const &s)
{
    if (s.m_nSize > m_nSize)
    {
        if (m_pBuf)
            EngFree(m_pBuf);
        m_nSize = s.m_nSize;
        m_pBuf = (char *)EngAlloc(m_nSize, 0, 0);
    }
    if (m_pBuf)
        memcpy(m_pBuf, s.m_pBuf, s.m_nSize);
    else
        m_nSize = 0;
    return *this;
}

// FUNCTION: UTILS 0x10003bc0
CString &CString::operator=(char const *s)
{
    if (s)
    {
        int len = strlen(s) + 1;
        if (len > m_nSize)
        {
            if (m_pBuf)
                EngFree(m_pBuf);
            m_nSize = len;
            m_pBuf = (char *)EngAlloc(len, 0, 0);
        }
        if (m_pBuf)
        {
            memcpy(m_pBuf, s, len);
            if (m_nSize > len)
                memset(m_pBuf + len, 0, m_nSize - len);
        }
        else
            m_nSize = 0;
    }
    return *this;
}

// FUNCTION: UTILS 0x10003c60
CString &CString::operator+=(char const *s)
{
    if (s)
    {
        int len = strlen(s);
        int need = (m_pBuf ? strlen(m_pBuf) : 0) + len + 1;
        if (need > m_nSize)
        {
            char *p = (char *)EngAlloc(need, 0, 0);
            if (p && m_pBuf)
            {
                memcpy(p, m_pBuf, m_nSize);
                p[m_nSize - 1] = 0;
            }
            if (m_pBuf)
                EngFree(m_pBuf);
            m_pBuf = p;
            m_nSize = need;
        }
        if (m_pBuf)
            strcat(m_pBuf, s);
        else
            m_nSize = 0;
    }
    return *this;
}

} // namespace utl

// Compiler-generated members:
// FUNCTION: UTILS 0x10003d60
// ??_FCString@utl@@QAEXXZ
// FUNCTION: UTILS 0x10003db0
// ??_ECString@utl@@UAEPAXI@Z
