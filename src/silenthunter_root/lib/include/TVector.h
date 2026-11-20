// TVector.h - growable array template shared by the engine DLLs and sh3.exe.
// __FILE__ is used for EngAlloc: the line numbers of the four EngAlloc calls are
// part of the generated code and must stay at 23, 29, 44 and 133.
#ifndef TVECTOR_H
#define TVECTOR_H

#include <string.h>

#ifdef KERNEL_EXPORTS
__declspec(dllexport) void *EngAlloc(unsigned int size, char const *file, int line);
__declspec(dllexport) void EngFree(void *p);
#else
__declspec(dllimport) void *EngAlloc(unsigned int size, char const *file, int line);
__declspec(dllimport) void EngFree(void *p);
#endif
template <class T>
class TVector
{
public:
    TVector()
    {
        m_grow = 16; m_data = 0; m_size = 0; m_capacity = 64;
        m_data = (T *)EngAlloc(m_capacity * sizeof(T), __FILE__, __LINE__);
    }
    TVector(long capacity)
    {
        m_grow = 16; m_size = 0;
        m_capacity = capacity;   // after grow/size: sh3.exe inline copies store grow, size, cap (PickTargetGroup 0x4bdc59)
        m_data = (T *)EngAlloc(m_capacity * sizeof(T), __FILE__, __LINE__);
    }
    TVector(TVector const &v)
    {
        m_data = 0; m_capacity = 0;
        *this = v;
    }
    ~TVector() { if (m_data) EngFree(m_data); }

    TVector &operator=(TVector const &v)
    {
        if (m_data) EngFree(m_data);
        m_grow = v.m_grow;
        m_capacity = v.m_capacity;
        m_size = v.m_size;
        m_data = (T *)EngAlloc(m_capacity * sizeof(T), __FILE__, __LINE__);
        memcpy(m_data, v.m_data, v.m_capacity * sizeof(T));
        return *this;
    }

    T &operator[](long i) const { return m_data[i]; }
    long size() const { return m_size; }
    long capacity() const { return m_capacity; }
    unsigned int bufbytes() const { return m_capacity * sizeof(T); }

    void push_back(T const &v)
    {
        if (m_size >= m_capacity)
            resize(m_grow + m_capacity);
        m_data[m_size] = v;
        m_size++;
    }

    T pop_back()
    {
        m_size--;
        return m_data[m_size];
    }

    void insert(long i, T const &v)
    {
        if (i == m_size)
        {
            push_back(v);
            return;
        }
        if (m_size + 1 >= m_capacity)
            resize(m_grow + m_capacity);
        memmove(&m_data[i + 1], &m_data[i], (m_size - i) * sizeof(T));
        m_data[i] = v;
        m_size++;
    }

    void erase(long i)
    {
        if (i == m_size - 1)
        {
            m_size--;
            return;
        }
        memmove(&m_data[i], &m_data[i + 1], (m_size - i - 1) * sizeof(T));
        m_size--;
    }

    void clear()
    {
        if (m_data) EngFree(m_data);
        m_data = 0;
        m_capacity = 0;
        m_size = 0;
    }

    // resize: reallocates the buffer to hold `capacity` elements, keeping the
    // current contents.
    // (reconstruction note: the body of resize() must contain the EngAlloc call
    //  on line 133 of this file; keep the padding above it.)
    //
    //
    //
    //
    //
    //
    //
    //
    //
    //
    //
    //
    //
    //
    //
    //
    //
    //
    //
    //
    //
    //
    //
    //
    void resize(long capacity)
    {
        if (capacity == m_capacity)
            return;
        T *p = (T *)EngAlloc(capacity * sizeof(T), __FILE__, __LINE__);
        if (m_data)
        {
            memcpy(p, m_data, m_size * sizeof(T));
            EngFree(m_data);
        }
        m_data = p;
        m_capacity = capacity;
    }


public:
    long  m_grow;       // +0x00  growth step (16)
    T    *m_data;       // +0x04
    long  m_size;       // +0x08
    long  m_capacity;   // +0x0C
};

#endif // TVECTOR_H
