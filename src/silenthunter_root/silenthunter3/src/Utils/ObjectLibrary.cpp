// ObjectLibrary.cpp - object libraries: maps id -> sRefTarget, one default library plus
// libraries created on demand (Utils.dll 0x100055b0-0x100063c0).  The STL code
// (0x100055b0-0x10005fa0) is the std::map instantiations.
#include "../Kernel/Kernel.h"
#include <map>
#include "UtilsInterfaces.h"
#ifndef SH3_STL_PAD    // VC7.1: empty (VS2022: vs/shared/toolchain_check.h)
#define SH3_STL_PAD
#endif

// Id of the always-present static library (cannot be created or deleted).
#define DEFAULT_LIBRARY 0x2ab52f64

// A library owns its objects: they are destroyed with it (DeleteMe) or by Remove (delete).
class CObjectLibrary : public IObjectLibrary
{
public:
    typedef std::map<int, sRefTarget *> Map;
    Map m_map; SH3_STL_PAD      // +0x04

    ~CObjectLibrary()
    {
        for (Map::iterator it = m_map.begin(); it != m_map.end(); ++it)
            it->second->DeleteMe();
    }
    virtual sRefTarget *Get(unsigned int id);
    virtual bool Add(unsigned int id, sRefTarget *obj, bool deleteIfTaken);
    virtual bool Remove(unsigned int id);
};

static CObjectLibrary s_DefaultLibrary;

typedef std::map<int, CObjectLibrary *> LibraryMap;

// The libraries made by CreateLibrary, by id; all deleted at DLL unload.
struct CLibraries
{
    LibraryMap m_map; SH3_STL_PAD

    ~CLibraries();
};
static CLibraries s_Libraries;

// FUNCTION: UTILS 0x10005fc0
IObjectLibrary *GetLibrary(unsigned int id)
{
    if (id == DEFAULT_LIBRARY)
        return &s_DefaultLibrary;
    LibraryMap::iterator it;
    it = s_Libraries.m_map.find(id);
    if (it != s_Libraries.m_map.end())
        return it->second;
    return 0;
}

// FUNCTION: UTILS 0x10006000
sRefTarget *CObjectLibrary::Get(unsigned int id)
{
    Map::iterator it;
    it = m_map.find(id);
    if (it != m_map.end())
        return it->second;
    return 0;
}

// FUNCTION: UTILS 0x10006040
bool CObjectLibrary::Remove(unsigned int id)
{
    Map::iterator it;
    it = m_map.find(id);
    if (it != m_map.end())
    {
        delete it->second;
        m_map.erase(it);
        return true;
    }
    return false;
}

// FUNCTION: UTILS 0x10006160
bool CObjectLibrary::Add(unsigned int id, sRefTarget *obj, bool deleteIfTaken)
{
    std::pair<Map::iterator, bool> r = m_map.insert(Map::value_type(id, obj));
    if (!r.second)
    {
        if (deleteIfTaken)
            obj->DeleteMe();
        return false;
    }
    return true;
}

// The next three are deferred to the end of the object (they call the compiler-generated
// ??_GCObjectLibrary).  This definition order (CreateLibrary, DeleteLibrary, ~CLibraries)
// gives the original emission order DeleteLibrary, ~CLibraries, CreateLibrary.
// FUNCTION: UTILS 0x10006340
bool CreateLibrary(unsigned int id)
{
    if (id == DEFAULT_LIBRARY)
        return false;
    CObjectLibrary *lib = new CObjectLibrary;
    std::pair<LibraryMap::iterator, bool> r = s_Libraries.m_map.insert(LibraryMap::value_type(id, lib));
    if (!r.second)
    {
        delete lib;
        return false;
    }
    return true;
}

// FUNCTION: UTILS 0x10006250
bool DeleteLibrary(unsigned int id)
{
    if (id == DEFAULT_LIBRARY)
        return false;
    LibraryMap::iterator it;
    it = s_Libraries.m_map.find(id);
    if (it != s_Libraries.m_map.end())
    {
        delete it->second;
        s_Libraries.m_map.erase(it);
        return true;
    }
    return false;
}

// FUNCTION: UTILS 0x100062c0
CLibraries::~CLibraries()
{
    for (LibraryMap::iterator it = m_map.begin(); it != m_map.end(); ++it)
        delete it->second;
}

// Compiler-generated / template members:
// FUNCTION: UTILS 0x100055b0
// ?_Max@?$_Tree@...
// FUNCTION: UTILS 0x100055d0
// ?_Min@?$_Tree@...
// FUNCTION: UTILS 0x100055f0
// ?_Lrotate@?$_Tree@...
// FUNCTION: UTILS 0x10005650
// ?_Inc@iterator@?$_Tree@...
// FUNCTION: UTILS 0x100056b0
// ?_Dec@iterator@?$_Tree@...
// FUNCTION: UTILS 0x10005710
// ??0_Node@?$_Tree_nod@...
// FUNCTION: UTILS 0x10005750
// ?_Rrotate@?$_Tree@...
// FUNCTION: UTILS 0x100057b0
// ?_Erase@?$_Tree@V?$_Tmap_traits@HPAUsRefTarget@@...
// FUNCTION: UTILS 0x10005800
// ?_Erase@?$_Tree@V?$_Tmap_traits@HPAVCObjectLibrary@@...
// FUNCTION: UTILS 0x10005850
// ?_Buynode@?$_Tree@... (value)
// FUNCTION: UTILS 0x100058f0
// ?erase@?$_Tree@... (iterator)
// FUNCTION: UTILS 0x10005b90
// ?find@?$_Tree@...
// FUNCTION: UTILS 0x10005c00
// ?_Insert@?$_Tree@...
// FUNCTION: UTILS 0x10005d90
// ?erase@?$_Tree@V?$_Tmap_traits@HPAUsRefTarget@@... (range)
// FUNCTION: UTILS 0x10005e50
// ?erase@?$_Tree@V?$_Tmap_traits@HPAVCObjectLibrary@@... (range)
// FUNCTION: UTILS 0x10005f10
// ?_Buynode@?$_Tree@... (head)
// FUNCTION: UTILS 0x100060a0
// ?insert@?$_Tree@...
// FUNCTION: UTILS 0x100061b0
// ??1CObjectLibrary@@QAE@XZ
// FUNCTION: UTILS 0x10006210
// ??0CObjectLibrary@@QAE@XZ
