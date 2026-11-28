#include "../Stability/Stability.h"   // property.cpp - property.dll (CRuntimeProps and the CProperty node classes); see re/docs/property.md
#include <string.h>
#include <stdio.h>
#include "property.h"
// FUNCTION: PROPERTY 0x10001350
CRuntimeProps::~CRuntimeProps() {
    if (m_pInfo)
        EngFree(m_pInfo);
    if (m_pProps)
        delete m_pProps;
} inline void *__cdecl operator new(unsigned int size) { return EngAlloc(size, 0, 0); } inline void *__cdecl operator new(unsigned int size, char const *file, int line) { return EngAlloc(size, file, line); }
// FUNCTION: PROPERTY 0x10001380
CProperty *CRuntimeProps::FindProperty(sRuntimeInstance *inst, char *name, void **addr) {
    if (inst && name) {
        CRuntimeProps *rc = (CRuntimeProps *)inst->GetRuntimeClass();
        if (rc && rc->version == 1 && rc->m_pProps)
            return rc->m_pProps->Find(inst, inst, name, addr);
    }
    return NULL;
}
// FUNCTION: PROPERTY 0x10003330
void CRuntimeProps::ExportClass(char *name, char *comment, RuntimeCategory cat, CProperty *props) {
    category = (unsigned short)cat;
    CGroupProp *group = new(__FILE__, __LINE__) CGroupProp(sRuntimeClass::name = name, comment, NULL, m_pProps, NULL);
    group->m_pszTypeName = "class";
    m_pProps = group;
    CProperty *p = group->m_pChild;
    if (p) {
        CProperty **pp;
        do {
            pp = &p->m_pNext;
        } while ((p = *pp) != NULL);
        *pp = props;
    } else
        group->m_pChild = props;
}
// GetInfo (cached): [total][len][declaration text][GetData of a default instance], i.e. what an
// editor needs to show the class: the C-like declaration and the default values.
// FUNCTION: PROPERTY 0x100013d0
char *CRuntimeProps::GetInfo() {
    if (!m_pInfo && m_pProps) {
        char *info = m_pProps->GetInfo();
        sRuntimeInstance *inst = CreateInstance(NULL, 0, 0);
        char *data = GetData(inst, 0, NULL);
        if (inst->IsKindOf(5))
            ((sRefTarget *)inst)->DeleteMe();
        else delete inst;
        unsigned int len = info ? strlen(info) : 0;
        unsigned int dsize = data ? *(unsigned int *)data + 4 : 0;
        unsigned int total = dsize + len + 4;
        m_pInfo = (char *)EngAlloc(total + 4, __FILE__, __LINE__);
        *(unsigned int *)m_pInfo = total;
        *(unsigned int *)(m_pInfo + 4) = len;
        if (len) memcpy(m_pInfo + 8, info, len);
        if (dsize)
            memcpy(m_pInfo + 8 + len, data, dsize);
        else *(unsigned int *)(m_pInfo + 8 + len) = 0;
        if (data) EngFree(data);
        if (info) EngFree(info);
    }
    return m_pInfo;
}
// FUNCTION: PROPERTY 0x100033c0
char *CRuntimeProps::GetData(sRuntimeInstance *inst, int what, int *size) {
    if (!inst || !m_pProps) return NULL;
    unsigned int n = m_pProps->Store(inst, inst, NULL) + 4;
    char *buf = (char *)EngAlloc(n, __FILE__, __LINE__);
    *(unsigned int *)buf = n - 4;
    m_pProps->Store(inst, inst, buf + 4);
    if (size) *size = n;
    return buf;
}
// FUNCTION: PROPERTY 0x10003450
int CRuntimeProps::Load(sRuntimeInstance *inst, char *data, int size) {
    if (!inst || !m_pProps || !data)
        return 0;
    m_pProps->Load(inst, inst, data + 4, *(unsigned int *)data);
    return *(unsigned int *)data + 4;
}
// FUNCTION: PROPERTY 0x10001510
CProperty::CProperty(char *name, char *comment, void *offset, CProperty *child, CProperty *next) {
    m_pszName = name;
    m_pszComment = comment;
    m_pOffset = offset;
    m_pChild = child;
    m_pNext = next;
}
// FUNCTION: PROPERTY 0x10003240
CProperty::~CProperty() {
    CProperty *p = m_pChild;
    while (p) {
        CProperty *next = p->m_pNext;
        delete p;
        p = next;
    }
}

// The text form is a C-like declaration: GetType of a node concatenates its children's GetInfo;
// GetInfo appends the member name (a '?' in the type text marks where array brackets go, after
// the name) and the /*comment*/.
// (Blank lines in this file keep the EngAlloc calls on their original __LINE__ values.)


// FUNCTION: PROPERTY 0x10001540
char *CProperty::GetType() {
    char *type = NULL;
    unsigned int len = 0;
    for (CProperty *p = m_pChild; p; p = p->m_pNext) {
        char *s = p->GetInfo();
        if (s) {
            len += strlen(s) + (len == 0);
            if (len) {
                char *n = (char *)EngAlloc(len, __FILE__, __LINE__);
                *n = 0;
                if (type) {
                    strcat(n, type);
                    EngFree(type);
                }
                strcat(n, s);
                type = n;
            }
            EngFree(s);
        }
    }
    return type;
}
// FUNCTION: PROPERTY 0x10001650
char *CProperty::GetInfo() {
    char *type = GetType();
    char *info = type;
    if (type) {
        if (m_pszName && *m_pszName) {
            char *q = strchr(type, '?');
            unsigned int n = q ? q - type : strlen(type);
            info = (char *)EngAlloc(n + strlen(m_pszName) + (q ? strlen(q + 1) : 0) + (m_pszComment ? strlen(m_pszComment) + 5 : 0) + 5, __FILE__, __LINE__);
            strncpy(info, type, n);
            strcpy(info + n, " ");
            strcat(info, m_pszName);
            if (q)
                strcat(info, q + 1);
            if (m_pszComment) {
                strcat(info, " /*");
                strcat(info, m_pszComment);
                strcat(info, "*/");
            }
            strcat(info, ";\r\n");
        }
        EngFree(type);
    }
    return info;
}
// FUNCTION: PROPERTY 0x10001840
void CProperty::Load(sRuntimeInstance *inst, void *base, char *data, unsigned int size) {
    if (m_pszName && *m_pszName) {
        while (size > 4) {   // scan the [size][name\0][value] records for this property's name
            unsigned int n = *(unsigned int *)data;
            if (STAB_SEL(n > size - 4, n + 4 > size))   // COL-70: n + 4 wraps for n >= 0xFFFFFFFC (endless loop)
                return;
            if (!strcmp(data + 4, m_pszName)) {
                unsigned int l = strlen(m_pszName) + 1;
                LoadValue(inst, base, data + 4 + l, l < n ? n - l : 0);
                return;
            }
            size -= n + 4;
            data += n + 4;
        }
    }
}
// FUNCTION: PROPERTY 0x10001920
unsigned int CProperty::Store(sRuntimeInstance *inst, void *base, char *out) {
    if (!m_pszName || !*m_pszName)
        return 0;
    if (!out)
        return strlen(m_pszName) + 5 + StoreValue(inst, base, NULL);
    strcpy(out + 4, m_pszName);   // record [size][name\0][value]; size counts name and value
    unsigned int l = strlen(m_pszName) + 5;
    l += StoreValue(inst, base, out + l);
    *(unsigned int *)out = l - 4;
    return l;
}
// FUNCTION: PROPERTY 0x100019c0
CProperty *CProperty::Find(sRuntimeInstance *inst, void *base, char *name, void **addr) {
    char *arrow = strstr(name, "->");   // "group->member->...": descend through named nodes
    if (!arrow) {
        if (strcmp(m_pszName, name)) {
            *addr = NULL;
            return NULL;
        }
        *addr = base;
        return this;
    }
    int n = arrow - name;
    if (!strncmp(m_pszName, name, n) && !m_pszName[n]) {
        void *a = GetAddr(inst, base);
        for (CProperty *p = m_pChild; p; p = p->m_pNext) {
            CProperty *r = p->Find(inst, a, arrow + 2, addr);
            if (r) return r;
        }
    }
    return NULL;
}
// FUNCTION: PROPERTY 0x10001ab0
char *CGroupProp::GetType() {
    char *type = CProperty::GetType();
    char *s = type;
    if (m_pszTypeName && *m_pszTypeName) {
        s = (char *)EngAlloc(strlen(m_pszTypeName) + (type ? strlen(type) : 0) + 7, __FILE__, __LINE__);
        strcpy(s, m_pszTypeName);
        strcat(s, "\r\n{\r\n");
        if (type) strcat(s, type);
        strcat(s, "}");
    }
    if (type) EngFree(type);
    return s;
}
// FUNCTION: PROPERTY 0x10001ba0
void CGroupProp::LoadValue(sRuntimeInstance *inst, void *base, char *data, unsigned int size) {
    void *addr = GetAddr(inst, base);
    for (CProperty *p = m_pChild; p; p = p->m_pNext)
        p->Load(inst, addr, data, size);
}
// FUNCTION: PROPERTY 0x10001bf0
unsigned int CGroupProp::StoreValue(sRuntimeInstance *inst, void *base, char *out) {
    unsigned int total = 0;
    void *addr = GetAddr(inst, base);
    for (CProperty *p = m_pChild; p; p = p->m_pNext)
        total += p->Store(inst, addr, out ? out + total : NULL);
    return total;
}

// Arrays: type text "T?{n}"; the value is one [size][value] record per element (no names).





// FUNCTION: PROPERTY 0x10001c40
char *CArrayProp::GetType() {
    if (!m_pChild)
        return NULL;
    char *type = m_pChild->GetType();
    char *s = type;
    if (type) {
        char num[12];
        if (m_nCount)
            sprintf(num, "%u", m_nCount);
        else
            num[0] = 0;
        char *q = strchr(type, '?');
        unsigned int n = q ? q - type : strlen(type);
        s = (char *)EngAlloc(n + strlen(num) + (q ? strlen(q + 1) : 0) + 4, __FILE__, __LINE__);
        strncpy(s, type, n);
        strcpy(s + n, "?{");
        strcat(s, num);
        strcat(s, "}");
        if (q)
            strcat(s, q + 1);
        EngFree(type);
    }
    return s;
}
// FUNCTION: PROPERTY 0x10001db0
void CArrayProp::LoadValue(sRuntimeInstance *inst, void *base, char *data, unsigned int size) {
    if (m_pChild) {
        char *p = data;
        for (unsigned int i = 0; i < m_nCount; i++) {
            if (p + 4 >= data + size)
                return;
            m_pChild->LoadValue(inst, GetElemAddr(inst, base, i), p + 4, STAB_SEL(*(unsigned int *)p < (unsigned int)(data + size - p - 4) ? *(unsigned int *)p : (unsigned int)(data + size - p - 4), *(unsigned int *)p));   // COL-70: the element size bounded by the bytes left
            // COL-70b: an element size past the array's end ends the array.  The original stepped over it and
            // could wrap below `data`, so the end test above passed and the next size was read from wherever
            // p landed (GWX's and OneAlex's data\Library\particles.dat, effect Oil_spot: the third Color key
            // says 10 bytes instead of 8, the next "size" is the float -71.5; crash at start-up, 2026-11-28)
            STAB_DO(if (*(unsigned int *)p > (unsigned int)(data + size - p - 4)) return)
            p += *(unsigned int *)p + 4;
        }
    }
}
// FUNCTION: PROPERTY 0x10001e30
unsigned int CArrayProp::StoreValue(sRuntimeInstance *inst, void *base, char *out) {
    char *p = out;
    if (m_pChild) {
        for (unsigned int i = 0; i < m_nCount; i++) {
            if (out) {   // n per branch: p is then updated in both branches (codegen-recipes #20)
                unsigned int n = m_pChild->StoreValue(inst, GetElemAddr(inst, base, i), p + 4);
                *(unsigned int *)p = n;
                p += n + 4;
            } else
                p += m_pChild->StoreValue(inst, GetElemAddr(inst, base, i), NULL) + 4;
        }
    }
    return p - out;
}

// Heap arrays: the element count is the number of records in the data; the list is reallocated
// (through m_pfnAlloc, else EngAlloc, zeroed) when the count changes.  m_nCount holds the count
// only during the call (the node is shared by all instances).


// FUNCTION: PROPERTY 0x10001ec0
void CAllocListProp::LoadValue(sRuntimeInstance *inst, void *base, char *data, unsigned int size) {
    if (!m_pChild)
        return;
    char *end = data + size;
    char *p = data;
    for (m_nCount = 0; p < end; m_nCount++)
        { STAB_DO(if ((unsigned int)(end - p) < 4) break; if (*(unsigned int *)p > (unsigned int)(end - p) - 4) { m_nCount++; break; }) p += *(unsigned int *)p + 4; }   // COL-70: a record size past the end ends the count (0xFFFFFFFC never advanced); COL-70c: that last record is still counted, as the original did, and CArrayProp loads it with its size bounded (OneAlex TheDarkWraith_Pilot_Ejection_Particles.dat: its only object particle)
    unsigned int *count = (unsigned int *)GetCountAddr(inst, base);
    void **list = (void **)((char *)base + (int)m_pOffset);
    if (!*list || m_nCount != *count) {
        if (m_pfnAlloc) {
            if (*list) {
                m_pfnAlloc(list, *count, false);
                *list = NULL;
            }
            if ((*count = m_nCount) != 0)
                m_pfnAlloc(list, m_nCount, true);
        } else {
            if (*list) {
                EngFree(*list);
                *list = NULL;
            }
            if ((*count = m_nCount) != 0) {
                unsigned int bytes = m_nElemSize * m_nCount;
                *list = EngAlloc(bytes, __FILE__, __LINE__);
                memset(*list, 0, m_nElemSize * m_nCount);
            }
        }
    }
    CArrayProp::LoadValue(inst, base, data, size);
    m_nCount = 0;
}
// FUNCTION: PROPERTY 0x10001fd0
unsigned int CAllocListProp::StoreValue(sRuntimeInstance *inst, void *base, char *out) {
    if (GetAddr(inst, base) && GetCountAddr(inst, base)) {
        m_nCount = *(unsigned int *)GetCountAddr(inst, base);
        unsigned int n = CArrayProp::StoreValue(inst, base, out);
        m_nCount = 0;
        return n;
    }
    return 0;
}

// Blocks and strings: the value is the bytes themselves (strings NUL-terminated, truncated to
// the buffer on load).






// FUNCTION: PROPERTY 0x10002030
char *CCopyProp::GetType() {
    char *s = NULL;
    if (m_pszTypeName && *m_pszTypeName) {
        s = (char *)EngAlloc(strlen(m_pszTypeName) + 1, __FILE__, __LINE__);
        strcpy(s, m_pszTypeName);
    }
    return s;
}

// Heap block: here m_nSize is the offset of the size member; reallocated when the size differs.

// FUNCTION: PROPERTY 0x10002080
void CAllocCopyProp::LoadValue(sRuntimeInstance *inst, void *base, char *data, unsigned int size) {
    void **addr = (void **)GetAddr(inst, base);
    unsigned int *psize = (unsigned int *)((char *)base + m_nSize);
    if (!*addr || *psize != size) {
        if (*addr) {
            EngFree(*addr);
            *addr = NULL;
        }
        *psize = size;
        *addr = EngAlloc(size, __FILE__, __LINE__);
    }
    memcpy(*addr, data, size);
}
// FUNCTION: PROPERTY 0x100020f0
unsigned int CAllocCopyProp::StoreValue(sRuntimeInstance *inst, void *base, char *out) {
    void **addr = (void **)GetAddr(inst, base);
    if (!*addr)
        return 0;
    unsigned int *psize = (unsigned int *)((char *)base + m_nSize);
    if (out)
        memcpy(out, *addr, *psize);
    return *psize;
}
// FUNCTION: PROPERTY 0x10002140
void CStrProp::LoadValue(sRuntimeInstance *inst, void *base, char *data, unsigned int size) {
    char *dst = (char *)GetAddr(inst, base);
    unsigned int n = m_nSize;
    if (n > size)
        n = size;
    STAB_DO(if (!n) { if (m_nSize) dst[0] = 0; return; }) unsigned int l = n - 1;   // COL-71: an empty value (l = 0xFFFFFFFF)
    memcpy(dst, data, l);
    dst[l] = 0;
}
// FUNCTION: PROPERTY 0x10002190
unsigned int CStrProp::StoreValue(sRuntimeInstance *inst, void *base, char *out) {
    char *src = (char *)GetAddr(inst, base);
    if (out)
        strcpy(out, src);
    return strlen(src) + 1;
}

// Heap string: reallocated when the length differs; an empty value frees it.



// FUNCTION: PROPERTY 0x100021d0
void CAllocStrProp::LoadValue(sRuntimeInstance *inst, void *base, char *data, unsigned int size) {
    char **addr = (char **)GetAddr(inst, base);
    if (!*addr || strlen(*addr) + 1 != size) {
        if (*addr) {
            EngFree(*addr);
            *addr = NULL;
        }
        if (!size)
            return;
        *addr = (char *)EngAlloc(size, __FILE__, __LINE__);
    }
    if (size) {
        memcpy(*addr, data, size - 1);
        (*addr)[size - 1] = 0;
    }
}
// FUNCTION: PROPERTY 0x10002260
unsigned int CAllocStrProp::StoreValue(sRuntimeInstance *inst, void *base, char *out) {
    char **addr = (char **)GetAddr(inst, base);
    if (!*addr) return 0;
    if (out) strcpy(out, *addr);
    return strlen(*addr) + 1;
}
// Late binding record of Kernel.dll (only the members used here).
struct sBind : public sRuntimeInstance {
    int _unk_0x18;               // +0x18
    sRuntimeInstance **target;   // +0x1C slot that receives the bound instance
    int _unk_0x20;               // +0x20
    void *userData;              // +0x24 last argument of Bind
    int _unk_0x28;               // +0x28
    sBind() : sRuntimeInstance(NULL) {}
};
// User data of the CInstanceProp binds.
struct sInstRef {
    CInstanceProp *prop;         // +0x00
    sRuntimeInstance *inst;      // +0x04
    sRuntimeInstance *target;    // +0x08 bound instance when the property has no storage
    void *base;                  // +0x0C
    char *data;                  // +0x10 copy of the serialised sub-property data
    char *cur;                   // +0x14 read cursor in data
    unsigned int size;           // +0x18 bytes left at cur
};
// FUNCTION: PROPERTY 0x100034b0
CInstanceProp::CInstanceProp(char *name, char *typeName, char *comment, void *offset, sRuntimeInstance **list,
                             void (*resolved)(sRuntimeInstance *, sRuntimeInstance **), CRuntimeProp *child,
                             CProperty *next)
    : CCopyProp(name, typeName, comment, offset, 0, next) {
    m_pChild = (CProperty *)child;
    m_pList = list;
    m_pfnResolved = resolved;
    if (offset != (void *)-1) m_nSize = 4;
}

// FUNCTION: PROPERTY 0x100022a0
char *CInstanceProp::GetType() {
    char *s = NULL;
    if (m_pszTypeName && *m_pszTypeName) {
        char *child = m_pChild ? m_pChild->GetType() : NULL;
        s = (char *)EngAlloc(strlen(m_pszTypeName) + (child && *child ? strlen(child) : 0) + 1, __FILE__, __LINE__);
        strcpy(s, m_pszTypeName);
        if (child) {
            if (*child) strcat(s, child);
            EngFree(child);
        }
    }
    return s;
}
// FUNCTION: PROPERTY 0x10003510
void CInstanceProp::LoadValue(sRuntimeInstance *inst, void *base, char *data, unsigned int size) {
    sRuntimeInstance **addr = (sRuntimeInstance **)GetAddr(inst, base);
    if (m_nSize) *addr = NULL;
    sInstRef *ref = (sInstRef *)EngAlloc(sizeof(sInstRef), __FILE__, __LINE__);
    ref->prop = this;
    ref->inst = inst;
    ref->target = NULL;
    ref->base = base;
    ref->size = 0;
    ref->data = NULL;
    ref->cur = NULL;
    if (size >= 8)   // value: the target's 8-byte ID, then the nested reference's data
    {
        if (m_pChild && (ref->size = size - 8) != 0)
        {
            ref->data = ref->cur = (char *)EngAlloc(ref->size, __FILE__, __LINE__);
            memcpy(ref->data, data + 8, ref->size);
        }
        if (((unsigned int *)data)[0] && ((unsigned int *)data)[1])
        {   // Kernel binds the ID (now or once that instance exists) and then calls SolvedReference
            inst->Bind((unsigned int *)data, m_nSize ? addr : &ref->target, m_pList, true, SolvedReference, (int)ref);
            return;
        }
    }
    sBind bind;   // no ID: resolve at once with a NULL target
    bind.ID[0] = 0;
    bind.ID[1] = 0;
    bind.target = m_nSize ? addr : &ref->target;
    bind.userData = ref;
    SolvedReference(&bind);
}
// FUNCTION: PROPERTY 0x10002370
unsigned int CInstanceProp::StoreValue(sRuntimeInstance *inst, void *base, char *out) {
    if (out) {
        if (!m_nSize) {
            ((unsigned int *)out)[1] = 0;
            ((unsigned int *)out)[0] = 0;
        } else {
            sRuntimeInstance **addr = (sRuntimeInstance **)GetAddr(inst, base);
            if (*addr) {
                ((unsigned int *)out)[0] = (*addr)->ID[0];
                ((unsigned int *)out)[1] = (*addr)->ID[1];
            } else {
                sBind *b;   // not bound yet: store the ID of the pending bind
                for (b = sRuntimeInstance::bindlist; b; b = (sBind *)b->next)
                    if (b->target == addr)
                        break;
                ((unsigned int *)out)[0] = b ? b->ID[0] : 0;
                ((unsigned int *)out)[1] = b ? b->ID[1] : 0;
            }
        }
    }
    if (m_pChild)
        return m_pChild->StoreValue(inst, base, out ? out + 8 : NULL) + 8;
    return 8;
}
// FUNCTION: PROPERTY 0x10002430
void CInstanceProp::SolvedReference(sBind *bind) {
    sInstRef *ref = (sInstRef *)bind->userData;
    if (ref->prop->m_pfnResolved)
        ref->prop->m_pfnResolved(ref->inst, bind->target);
    if (ref->prop->m_pChild)
        ref->prop->m_pChild->LoadValue(ref->inst, ref->base, (char *)bind, sizeof(sBind));   // the nested CRuntimeProp/CPropertyProp gets the bind record
    if (bind->userData) {
        if (ref->data)
            EngFree(ref->data);
        EngFree(ref);
    }
}
// FUNCTION: PROPERTY 0x10003650
CRuntimeProp::CRuntimeProp(char *typeName, void *offset, sRuntimeInstance **list,
                           void (*resolved)(sRuntimeInstance *, sRuntimeInstance **), CPropertyProp *child)
    : CInstanceProp(NULL, typeName, NULL, offset, list, resolved, (CRuntimeProp *)child, NULL) {
}

// CRuntimeProp: the second level of a reference.  Once the outer instance is bound, the next
// 8-byte ID of the saved data names a sub-instance of it: looked up in the list at offset
// m_pList of the bound instance, else with FindSubObjectByID; if the outer target is not there
// yet, the lookup is itself deferred through Bind.  Type text "::Type".





// FUNCTION: PROPERTY 0x10002490
char *CRuntimeProp::GetType() {
    char *s = NULL;
    if (m_pszTypeName && *m_pszTypeName) {
        char *child = m_pChild ? m_pChild->GetType() : NULL;
        s = (char *)EngAlloc(strlen(m_pszTypeName) + (child && *child ? strlen(child) : 0) + 3, __FILE__, __LINE__);
        strcpy(s, "::");
        strcat(s, m_pszTypeName);
        if (child) {
            if (*child)
                strcat(s, child);
            EngFree(child);
        }
    }
    return s;
}
// FUNCTION: PROPERTY 0x10002590
void CRuntimeProp::LoadValue(sRuntimeInstance *inst, void *base, char *data, unsigned int size) {
    if (size != sizeof(sBind))
        return;
    sBind *b = (sBind *)data;
    sInstRef *ref = (sInstRef *)b->userData;
    sRuntimeInstance **addr = m_nSize ? (sRuntimeInstance **)GetAddr(inst, base) : (sRuntimeInstance **)&size;
    *addr = NULL;
    unsigned int *id = (unsigned int *)ref->cur;
    if (id && ref->size >= 8) {
        ref->cur = (char *)(id + 2);
        ref->size -= 8;
        if (id[0] && id[1]) {
            if (*b->target) {
                if (m_pList)    // (the list pointer in a local: `this` is formed after the first push, as in the original; one line, keeps the __LINE__ of later EngAlloc calls)
                    { sRuntimeInstance *t = (sRuntimeInstance *)((char *)*b->target + (int)m_pList); *addr = t->FindBypID(id, 0); }
                if (!*addr)
                    *addr = (*b->target)->FindSubObjectByID(id[0], id[1], 0);
            } else {
                b->userData = NULL;
                ref->prop = this;
                ref->target = NULL;
                if (!m_nSize)
                    addr = &ref->target;
                inst->Bind(id, addr, NULL, true, SolvedReference, (int)ref);
                return;
            }
        }
    } else {
        ref->cur = NULL;
        ref->size = 0;
    }
    sBind bind;
    bind.ID[0] = 0;
    bind.ID[1] = 0;
    b->userData = NULL;
    bind.target = addr;
    bind.userData = ref;
    ref->target = NULL;
    ref->prop = this;
    SolvedReference(&bind);
}
// FUNCTION: PROPERTY 0x100036a0
CPropertyProp::CPropertyProp(char *typeName, char **offset, unsigned int *idOffset,
                             void (*resolved)(sRuntimeInstance *, char **, unsigned int *))
    : CInstanceProp(NULL, typeName, NULL, offset, NULL,
                    (void (*)(sRuntimeInstance *, sRuntimeInstance **))resolved, NULL, NULL) {
    m_pIdOffset = idOffset;
}

// CPropertyProp: the innermost level, a property of the bound object identified by name: saved
// as [uint32 id][name\0], loaded into a heap string member and an id member (m_pIdOffset); the
// resolve callback gets both.  Type text "->Type".








// FUNCTION: PROPERTY 0x100026e0
char *CPropertyProp::GetType() {
    char *s = NULL;
    if (m_pszTypeName && *m_pszTypeName) {
        s = (char *)EngAlloc(strlen(m_pszTypeName) + 3, __FILE__, __LINE__);
        strcpy(s, "->");
        strcat(s, m_pszTypeName);
    }
    return s;
}

// FUNCTION: PROPERTY 0x10002760
void CPropertyProp::LoadValue(sRuntimeInstance *inst, void *base, char *data, unsigned int size) {
    if (size != sizeof(sBind)) return;
    char **addr = (char **)GetAddr(inst, base);
    if (*addr) {
        EngFree(*addr);
        *addr = NULL;
    }
    unsigned int *id = (unsigned int *)((char *)base + (int)m_pIdOffset);
    *id = 0;
    sBind *b = (sBind *)data;
    if (*b->target) {
        sInstRef *ref = (sInstRef *)b->userData;
        if (ref->cur && ref->size > 4) {
            *id = *(unsigned int *)ref->cur;
            char *name = ref->cur + 4; STAB_DO(unsigned int k = 4; while (k < ref->size && ref->cur[k]) k++; if (k >= ref->size) ref->cur[ref->size - 1] = 0)   // COL-72: an unterminated name is cut at the end of the copied block
            if (!*addr || strlen(*addr) < strlen(name)) {
                if (*addr) EngFree(*addr);
                *addr = (char *)EngAlloc(strlen(name) + 1, __FILE__, __LINE__);
            }
            strcpy(*addr, name);
        }
    }
    if (m_pfnResolved) ((void (*)(sRuntimeInstance *, char **, unsigned int *))m_pfnResolved)(inst, addr, id);
}
// FUNCTION: PROPERTY 0x10002880
unsigned int CPropertyProp::StoreValue(sRuntimeInstance *inst, void *base, char *out)
{
    char **addr = (char **)GetAddr(inst, base);
    if (out)
    {
        *(unsigned int *)out = *(unsigned int *)((char *)base + (int)m_pIdOffset);
        strcpy(out + 4, *addr ? *addr : "");
    }
    return (*addr ? strlen(*addr) : 0) + 5;
}

// FUNCTION: PROPERTY 0x10002a40
// CGroupProp ctor (inline in property.h)
// FUNCTION: PROPERTY 0x10002b60
// CArrayProp ctor (inline in property.h)
// FUNCTION: PROPERTY 0x10002ca0
// CAllocListProp ctor (inline in property.h)
// FUNCTION: PROPERTY 0x10002e00
// CListProp ctor (inline in property.h)
// FUNCTION: PROPERTY 0x10002e70
// CCopyProp ctor (inline in property.h)
// FUNCTION: PROPERTY 0x10002ef0
// CAllocCopyProp ctor (inline in property.h)
// FUNCTION: PROPERTY 0x10002f80
// CStrProp ctor (inline in property.h)
// FUNCTION: PROPERTY 0x100030b0
// CAllocStrProp ctor (inline in property.h)
// Inline members of property.h and compiler-generated members (copy constructors,
// operator=, vector deleting destructors).
// FUNCTION: PROPERTY 0x10001000
// ??0CRuntimeProps@@QAE@XZ (inline in property.h)
// FUNCTION: PROPERTY 0x10001030
// ??0CRuntimeProps@@QAE@ABV0@@Z
// FUNCTION: PROPERTY 0x10001060
// ??4CRuntimeProps@@QAEAAV0@ABV0@@Z
// FUNCTION: PROPERTY 0x100010a0
// ?GetAddr@CProperty (inline)
// FUNCTION: PROPERTY 0x100010b0
// ?LoadValue@CProperty (inline)
// FUNCTION: PROPERTY 0x100010c0
// ?StoreValue@CProperty (inline)
// FUNCTION: PROPERTY 0x100010d0
// ??0CProperty@@QAE@ABV0@@Z
// FUNCTION: PROPERTY 0x10001100
// ??4CProperty
// FUNCTION: PROPERTY 0x10001130
// ??4CGroupProp
// FUNCTION: PROPERTY 0x10001160
// ?Find@CArrayProp (inline)
// FUNCTION: PROPERTY 0x10001170
// ??4CArrayProp
// FUNCTION: PROPERTY 0x100011b0
// ?GetAddr@CAllocListProp (inline)
// FUNCTION: PROPERTY 0x100011c0
// ?GetElemAddr@CAllocListProp (inline; == CArrayProp, folded)
// FUNCTION: PROPERTY 0x100011f0
// ?GetCountAddr@CAllocListProp (inline)
// FUNCTION: PROPERTY 0x10001200
// ??4CAllocListProp (== CListProp, CPropertyProp)
// FUNCTION: PROPERTY 0x10001250
// ?LoadValue@CCopyProp (inline)
// FUNCTION: PROPERTY 0x10001290
// ?StoreValue@CCopyProp (inline)
// FUNCTION: PROPERTY 0x100012d0
// ??4CAllocCopyProp (== CCopyProp, CStrProp, CAllocStrProp)
// FUNCTION: PROPERTY 0x10001310
// ??4CInstanceProp (== CRuntimeProp)
// FUNCTION: PROPERTY 0x100028f0
// ??_ECRuntimeProps
// FUNCTION: PROPERTY 0x100029a0
// ??_ECProperty
// FUNCTION: PROPERTY 0x10002a80
// ??0CGroupProp@@QAE@ABV0@@Z
// FUNCTION: PROPERTY 0x10002ac0
// ??_ECGroupProp
// FUNCTION: PROPERTY 0x10002bb0
// ??0CArrayProp@@QAE@ABV0@@Z
// FUNCTION: PROPERTY 0x10002c00
// ??_ECArrayProp
// FUNCTION: PROPERTY 0x10002d00
// ??0CAllocListProp@@QAE@ABV0@@Z
// FUNCTION: PROPERTY 0x10002d60
// ??_ECAllocListProp (== CListProp, CPropertyProp)
// FUNCTION: PROPERTY 0x10002e50
// ??0CListProp@@QAE@ABV0@@Z
// FUNCTION: PROPERTY 0x10002eb0
// ??0CCopyProp@@QAE@ABV0@@Z
// FUNCTION: PROPERTY 0x10002f30
// ??0CAllocCopyProp@@QAE@ABV0@@Z
// FUNCTION: PROPERTY 0x10002fc0
// ??0CStrProp@@QAE@ABV0@@Z
// FUNCTION: PROPERTY 0x10003010
// ??_ECStrProp (== CCopyProp, CAllocCopyProp, CAllocStrProp)
// FUNCTION: PROPERTY 0x100030f0
// ??0CAllocStrProp@@QAE@ABV0@@Z
// FUNCTION: PROPERTY 0x10003140
// ??0CInstanceProp@@QAE@ABV0@@Z
// FUNCTION: PROPERTY 0x100031a0
// ??_ECInstanceProp (== CRuntimeProp)
// FUNCTION: PROPERTY 0x10003270
// ??0CRuntimeProp@@QAE@ABV0@@Z
// FUNCTION: PROPERTY 0x100032d0
// ??0CPropertyProp@@QAE@ABV0@@Z
// FUNCTION: PROPERTY 0x10003490
// ??_GsBind (local)
