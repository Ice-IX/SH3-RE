// property.h - public interface of property.dll: runtime property descriptions of engine
// classes (CRuntimeProps, an sRuntimeClass that can describe, serialise and load the data
// members of its instances through a tree of CProperty nodes).
//
// Original header name unknown (the DLL's only source file is .\property.cpp).
// No other SH3 module imports property.dll.
#ifndef PROPERTY_PROPERTY_H
#define PROPERTY_PROPERTY_H

#if _MSC_VER > 1000
#pragma once
#endif

#include "../Kernel/Kernel.h"


#ifdef PROPERTY_EXPORTS
#define PROPERTY_API __declspec(dllexport)
#else
#define PROPERTY_API __declspec(dllimport)
#endif

class CProperty;

// Client view (no PROPERTY_EXPORTS): every member that is inline for the DLL's own compile is a
// plain exported function for its clients, and every class declares its (exported) virtual
// destructor.  The plugins (BezierWaypoint.act, ...) call the imported constructors
// (`call [__imp_??0CCopyProp...]`, then store a locally emitted vftable whose ??_G calls
// [__imp_??1CCopyProp]) and their local vftables point at the import thunks of GetAddr,
// LoadValue, Find, GetElemAddr, ... (re/docs/bezierwaypoint.md).

// The class descriptor: an sRuntimeClass whose category is 1 and whose properties are
// the tree m_pProps (a CGroupProp named "class", see ExportClass).
// vtable: sRuntimeClass's, with [0] ~CRuntimeProps [6] GetInfo [7] Load [8] GetData.
class PROPERTY_API CRuntimeProps : public sRuntimeClass
{
public:
    char      *m_pInfo;           // +0x14 cached GetInfo() result
    CProperty *m_pProps;          // +0x18

#ifdef PROPERTY_EXPORTS
    CRuntimeProps() : sRuntimeClass(NULL, 1, (RuntimeCategory)0) { m_pProps = NULL; m_pInfo = NULL; }
#else
    CRuntimeProps();
#endif
    virtual ~CRuntimeProps();
    virtual char *GetInfo();
    virtual int Load(sRuntimeInstance *inst, char *data, int size);
    virtual char *GetData(sRuntimeInstance *inst, int what, int *size);

    void ExportClass(char *name, char *comment, RuntimeCategory category, CProperty *props);
    static CProperty *FindProperty(sRuntimeInstance *inst, char *name, void **addr);
};

// One described member.  Serialised form of a named property: [size][name\0][value].
// m_pOffset is the member's offset written as an address relative to a NULL object
// (&((T *)0)->member); unnamed nodes (array elements) store just [value].
// vtable: [0] ~CProperty [1] GetInfo [2] GetType [3] GetAddr [4] LoadValue [5] StoreValue [6] Find
#ifdef PROPERTY_EXPORTS
// The DLL defines the engine's inline operators itself (KERNEL_DEFER_OPERATORS): operator
// delete/delete[] after CRuntimeProps (EngFree is the 7th Kernel.dll import), operator
// new/new(file, line) in property.cpp after ~CRuntimeProps (EngAlloc is the 9th).  Which
// operators are defined matters: their discarded COMDATs steer link's /OPT:ICF survivors.
inline void __cdecl operator delete(void *p) { EngFree(p); } inline void __cdecl operator delete[](void *p) { EngFree(p); }
#endif

class PROPERTY_API CProperty
{
public:
    CProperty *m_pChild;          // +0x04 first sub-property
    CProperty *m_pNext;           // +0x08 next sibling
    char      *m_pszName;         // +0x0C
    char      *m_pszComment;      // +0x10 written as /* comment */ by GetInfo
    void      *m_pOffset;         // +0x14 offset of the member in its owner

    CProperty(char *name, char *comment, void *offset, CProperty *child, CProperty *next);
    virtual ~CProperty();
    virtual char *GetInfo();
    virtual char *GetType();
#ifdef PROPERTY_EXPORTS
    virtual void *GetAddr(sRuntimeInstance *inst, void *base) { return (char *)base + (int)m_pOffset; }
    virtual void LoadValue(sRuntimeInstance *inst, void *base, char *data, unsigned int size) {}
    virtual unsigned int StoreValue(sRuntimeInstance *inst, void *base, char *out) { return 0; }
#else
    virtual void *GetAddr(sRuntimeInstance *inst, void *base);
    virtual void LoadValue(sRuntimeInstance *inst, void *base, char *data, unsigned int size);
    virtual unsigned int StoreValue(sRuntimeInstance *inst, void *base, char *out);
#endif
    virtual CProperty *Find(sRuntimeInstance *inst, void *base, char *name, void **addr);

    void Load(sRuntimeInstance *inst, void *base, char *data, unsigned int size);
    unsigned int Store(sRuntimeInstance *inst, void *base, char *out);
};

// A structure: its children are the members.
class PROPERTY_API CGroupProp : public CProperty
{
public: ENG_NO_IMPLICIT_MOVE(CGroupProp)
    char *m_pszTypeName;          // +0x18 "group", "class"

#ifdef PROPERTY_EXPORTS
    CGroupProp(char *name, char *comment, void *offset, CProperty *child, CProperty *next)
        : CProperty(name, comment, offset, child, next)
    {
        m_pszTypeName = "group";
    }
#elif defined(PROPERTY_NOINLINE_GROUP_CTORS)
    // opt-in (Particles.act's build.json): a noinline in-class body like CCopyProp's.  It is
    // never emitted (call [__imp_??0CGroupProp]), but it changes cl's register allocation in a
    // long nested `new` expression: Particles.act's property-tree constructors match only with it
    __declspec(noinline) CGroupProp(char *name, char *comment, void *offset, CProperty *child, CProperty *next)
        : CProperty(name, comment, offset, child, next) { m_pszTypeName = "group"; }
    virtual ~CGroupProp();
#else
    CGroupProp(char *name, char *comment, void *offset, CProperty *child, CProperty *next);
    virtual ~CGroupProp();
#endif
    virtual char *GetType();
    virtual void LoadValue(sRuntimeInstance *inst, void *base, char *data, unsigned int size);
    virtual unsigned int StoreValue(sRuntimeInstance *inst, void *base, char *out);
};

// A fixed array of m_nCount elements of m_nElemSize bytes described by m_pChild.
// vtable: + [7] GetElemAddr
class PROPERTY_API CArrayProp : public CGroupProp
{
public: ENG_NO_IMPLICIT_MOVE(CArrayProp)
    unsigned int m_nCount;        // +0x1C
    unsigned int m_nElemSize;     // +0x20

#ifdef PROPERTY_EXPORTS
    CArrayProp(char *name, char *comment, void *offset, unsigned int count, unsigned int elemSize,
                           CProperty *child, CProperty *next)
        : CGroupProp(name, comment, offset, child, next)
    {
        m_nCount = count;
        m_nElemSize = elemSize;
    }
#elif defined(PROPERTY_NOINLINE_GROUP_CTORS)
    __declspec(noinline) CArrayProp(char *name, char *comment, void *offset, unsigned int count, unsigned int elemSize,
                                    CProperty *child, CProperty *next)
        : CGroupProp(name, comment, offset, child, next) { m_nCount = count; m_nElemSize = elemSize; }
    virtual ~CArrayProp();
#else
    CArrayProp(char *name, char *comment, void *offset, unsigned int count, unsigned int elemSize,
               CProperty *child, CProperty *next);
    virtual ~CArrayProp();
#endif
    virtual char *GetType();
    virtual void LoadValue(sRuntimeInstance *inst, void *base, char *data, unsigned int size);
    virtual unsigned int StoreValue(sRuntimeInstance *inst, void *base, char *out);
#ifdef PROPERTY_EXPORTS
    virtual CProperty *Find(sRuntimeInstance *inst, void *base, char *name, void **addr) { *addr = NULL; return NULL; }
    virtual void *GetElemAddr(sRuntimeInstance *inst, void *base, int index)
    { return (char *)GetAddr(inst, base) + m_nElemSize * index; }
#else
    virtual CProperty *Find(sRuntimeInstance *inst, void *base, char *name, void **addr);
    virtual void *GetElemAddr(sRuntimeInstance *inst, void *base, int index);
#endif
};

// A heap array: the member is a pointer, its count is another member (m_pCountOffset).
// vtable: + [8] GetCountAddr
class PROPERTY_API CAllocListProp : public CArrayProp
{
public: ENG_NO_IMPLICIT_MOVE(CAllocListProp)
    void *m_pCountOffset;         // +0x24
    void (*m_pfnAlloc)(void *list, unsigned int count, bool alloc);   // +0x28 (NULL: EngAlloc/EngFree)

#ifdef PROPERTY_EXPORTS
    CAllocListProp(char *name, char *comment, void *offset, void *countOffset, unsigned int elemSize,
                                   void (*alloc)(void *, unsigned int, bool), CProperty *child, CProperty *next)
        : CArrayProp(name, comment, offset, 0, elemSize, child, next)
    {
        m_pCountOffset = countOffset;
        m_pfnAlloc = alloc;
    }
    virtual void *GetAddr(sRuntimeInstance *inst, void *base) { return *(void **)((char *)base + (int)m_pOffset); }
    virtual void LoadValue(sRuntimeInstance *inst, void *base, char *data, unsigned int size);
    virtual unsigned int StoreValue(sRuntimeInstance *inst, void *base, char *out);
    virtual void *GetElemAddr(sRuntimeInstance *inst, void *base, int index)
    { return (char *)GetAddr(inst, base) + m_nElemSize * index; }
    virtual void *GetCountAddr(sRuntimeInstance *inst, void *base) { return (char *)base + (int)m_pCountOffset; }
#else
    CAllocListProp(char *name, char *comment, void *offset, void *countOffset, unsigned int elemSize,
                   void (*alloc)(void *, unsigned int, bool), CProperty *child, CProperty *next);
    virtual ~CAllocListProp();
    virtual void *GetAddr(sRuntimeInstance *inst, void *base);
    virtual void LoadValue(sRuntimeInstance *inst, void *base, char *data, unsigned int size);
    virtual unsigned int StoreValue(sRuntimeInstance *inst, void *base, char *out);
    virtual void *GetElemAddr(sRuntimeInstance *inst, void *base, int index);
    virtual void *GetCountAddr(sRuntimeInstance *inst, void *base);
#endif
};

// A heap array allocated with EngAlloc (CAllocListProp without an allocator callback).
class PROPERTY_API CListProp : public CAllocListProp
{
public: ENG_NO_IMPLICIT_MOVE(CListProp)
#ifdef PROPERTY_EXPORTS
    CListProp(char *name, char *comment, void *offset, void *countOffset, unsigned int elemSize,
                         CProperty *child, CProperty *next)
        : CAllocListProp(name, comment, offset, countOffset, elemSize, NULL, child, next)
    {
    }
#else
    // in-class noinline body (like CCopyProp/CAllocStrProp): the client's ??_GCListProp then
    // gets its IL with the class, ahead of ??_GCCopyProp (anim.act end-phase order, docs/anim.md)
    __declspec(noinline) CListProp(char *name, char *comment, void *offset, void *countOffset, unsigned int elemSize,
              CProperty *child, CProperty *next)
        : CAllocListProp(name, comment, offset, countOffset, elemSize, NULL, child, next) {}
    virtual ~CListProp();
#endif
};

// A plain block of m_nSize bytes.
class PROPERTY_API CCopyProp : public CProperty
{
public: ENG_NO_IMPLICIT_MOVE(CCopyProp)
    char        *m_pszTypeName;   // +0x18
    unsigned int m_nSize;         // +0x1C

#ifdef PROPERTY_EXPORTS
    CCopyProp(char *name, char *typeName, char *comment, void *offset, unsigned int size, CProperty *next)
        : CProperty(name, comment, offset, NULL, next)
    {
        m_pszTypeName = typeName;
        m_nSize = size;
    }
    virtual char *GetType();
    virtual void LoadValue(sRuntimeInstance *inst, void *base, char *data, unsigned int size)
    {
        if (m_nSize <= size)
            size = m_nSize;
        memcpy(GetAddr(inst, base), data, size);
    }
    virtual unsigned int StoreValue(sRuntimeInstance *inst, void *base, char *out)
    {
        if (out)
            memcpy(out, GetAddr(inst, base), m_nSize);
        return m_nSize;
    }
#else
    // never register-cached by the clients (movietex.act and BezierWaypoint.act call
    // [__imp_??0CCopyProp] up to 8 times in a row): in-class noinline body, codegen-recipes item 1
    __declspec(noinline) CCopyProp(char *name, char *typeName, char *comment, void *offset, unsigned int size, CProperty *next)
        : CProperty(name, comment, offset, NULL, next) { m_pszTypeName = typeName; m_nSize = size; }
    virtual ~CCopyProp();
    virtual char *GetType();
    virtual void LoadValue(sRuntimeInstance *inst, void *base, char *data, unsigned int size);
    virtual unsigned int StoreValue(sRuntimeInstance *inst, void *base, char *out);
#endif
};

// A heap block: the member is a pointer, its size another member (m_nSize holds that offset).
class PROPERTY_API CAllocCopyProp : public CCopyProp
{
public: ENG_NO_IMPLICIT_MOVE(CAllocCopyProp)
#ifdef PROPERTY_EXPORTS
    CAllocCopyProp(char *name, char *typeName, char *comment, void **offset, unsigned int *sizeOffset,
                                   CProperty *next)
        : CCopyProp(name, typeName, comment, offset, (unsigned int)sizeOffset, next)
    {
    }
#else
    CAllocCopyProp(char *name, char *typeName, char *comment, void **offset, unsigned int *sizeOffset,
                   CProperty *next);
    virtual ~CAllocCopyProp();
#endif
    virtual void LoadValue(sRuntimeInstance *inst, void *base, char *data, unsigned int size);
    virtual unsigned int StoreValue(sRuntimeInstance *inst, void *base, char *out);
};

// A char array of m_nSize bytes.
class PROPERTY_API CStrProp : public CCopyProp
{
public: ENG_NO_IMPLICIT_MOVE(CStrProp)
#ifdef PROPERTY_EXPORTS
    CStrProp(char *name, char *comment, void *offset, unsigned int size, CProperty *next)
        : CCopyProp(name, "string", comment, offset, size, next)
    {
    }
#else
#ifdef PROPERTY_NOINLINE_CSTRPROP_CTOR
    // opt-in (EventCamera.act build.json): in-class noinline body like CCopyProp's; the client's
    // ??_GCStrProp then gets its IL right after the first user, as ??_GCCopyProp (eventcamera.md)
    __declspec(noinline) CStrProp(char *name, char *comment, void *offset, unsigned int size, CProperty *next)
        : CCopyProp(name, "string", comment, offset, size, next) {}
#else
    CStrProp(char *name, char *comment, void *offset, unsigned int size, CProperty *next);
#endif
    virtual ~CStrProp();
#endif
    virtual void LoadValue(sRuntimeInstance *inst, void *base, char *data, unsigned int size);
    virtual unsigned int StoreValue(sRuntimeInstance *inst, void *base, char *out);
};

// A heap string (char *).
class PROPERTY_API CAllocStrProp : public CCopyProp
{
public: ENG_NO_IMPLICIT_MOVE(CAllocStrProp)
#ifdef PROPERTY_EXPORTS
    CAllocStrProp(char *name, char *comment, char **offset, CProperty *next)
        : CCopyProp(name, "string", comment, offset, 0, next)
    {
    }
#else
    // in-class noinline body like CCopyProp's: movietex.act's ??_GCAllocStrProp is then deferred
    // to the end of the object right after ??_GCCopyProp, as in the original (movietex.md)
    __declspec(noinline) CAllocStrProp(char *name, char *comment, char **offset, CProperty *next)
        : CCopyProp(name, "string", comment, offset, 0, next) {}
    virtual ~CAllocStrProp();
#endif
    virtual void LoadValue(sRuntimeInstance *inst, void *base, char *data, unsigned int size);
    virtual unsigned int StoreValue(sRuntimeInstance *inst, void *base, char *out);
};

class CRuntimeProp;

// A reference to another runtime instance, stored as its 64-bit ID and resolved through
// sRuntimeInstance::Bind (SolvedReference is the bind callback).
class PROPERTY_API CInstanceProp : public CCopyProp
{
public: ENG_NO_IMPLICIT_MOVE(CInstanceProp)
    sRuntimeInstance **m_pList;   // +0x20 owner list passed to Bind (CRuntimeProp: offset in the owner)
    void (*m_pfnResolved)(sRuntimeInstance *inst, sRuntimeInstance **target);   // +0x24

    CInstanceProp(char *name, char *typeName, char *comment, void *offset, sRuntimeInstance **list,
                  void (*resolved)(sRuntimeInstance *, sRuntimeInstance **), CRuntimeProp *child, CProperty *next);
#ifndef PROPERTY_EXPORTS
    virtual ~CInstanceProp();
#endif
    virtual char *GetType();
    virtual void LoadValue(sRuntimeInstance *inst, void *base, char *data, unsigned int size);
    virtual unsigned int StoreValue(sRuntimeInstance *inst, void *base, char *out);

protected:
    static void SolvedReference(sBind *bind);
};

class CPropertyProp;

// Second level of a reference: a sub-instance (by ID) of the instance the enclosing
// CInstanceProp resolved; m_pList is then an offset into that instance (see property.cpp).
class PROPERTY_API CRuntimeProp : public CInstanceProp
{
public: ENG_NO_IMPLICIT_MOVE(CRuntimeProp)
    CRuntimeProp(char *typeName, void *offset, sRuntimeInstance **list,
                 void (*resolved)(sRuntimeInstance *, sRuntimeInstance **), CPropertyProp *child);
#ifndef PROPERTY_EXPORTS
    virtual ~CRuntimeProp();
#endif
    virtual char *GetType();
    virtual void LoadValue(sRuntimeInstance *inst, void *base, char *data, unsigned int size);
};

// Innermost level of a reference: a named property of the resolved instance, kept as a heap
// string (offset) plus an id member (m_pIdOffset).
class PROPERTY_API CPropertyProp : public CInstanceProp
{
public: ENG_NO_IMPLICIT_MOVE(CPropertyProp)
    unsigned int *m_pIdOffset;    // +0x28

    CPropertyProp(char *typeName, char **offset, unsigned int *idOffset,
                  void (*resolved)(sRuntimeInstance *, char **, unsigned int *));
#ifndef PROPERTY_EXPORTS
    virtual ~CPropertyProp();
#endif
    virtual char *GetType();
    virtual void LoadValue(sRuntimeInstance *inst, void *base, char *data, unsigned int size);
    virtual unsigned int StoreValue(sRuntimeInstance *inst, void *base, char *out);
};

#endif // PROPERTY_PROPERTY_H
