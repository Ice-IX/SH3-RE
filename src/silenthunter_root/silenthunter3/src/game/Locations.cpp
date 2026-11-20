// Locations.cpp (name guessed) - terrain object placement: land locations
// (Data/Terrain/Locations.cfg); the mine fields and nets are MineFields.cpp (fableL11: two objects).
// Code 0x50cd40-0x50d7df (sh3.exe piece A, game library).  The std::multimap code
// is instantiated from VC7.1's <xtree> (the only C++ EH frames of the piece: the
// try/catch(...) in _Tree::_Buynode, compiled without /EHsc).
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "Locations.h"
#include "../FileManager/FileManager.h"
#include "../SimData/SimData.h"
#include "../Utils/Utils.h"
#include "Locations_decls.h"

// The _Buynode copies of MineMap (0x50bb10/0x50bbc0) and LocationMap (0x50cf80/0x50d030)
// survive; NetMap's were folded into MineMap's.  The four are byte-identical, so they are
// instantiated here first, in that order, to make sh3match bind the annotations to them.
// (They precede the annotation block below: sh3match's tie-break then follows annotation
// order instead of the distance to the first `_Insert(`/`insert(` line, which bound the
// LocationMap copies to the MineMap addresses.)

// Template / compiler generated code emitted in this TU (bound by sh3match.py):
#if 0   // binder name marker: sh3match ties the byte-identical ??_G of out_of_range and length_error by the
        // nearest line naming them (MATCH since the sh3match cross-TU fix: ??1logic_error, folded into G at
        // 0x480ff0 and owned by another TU, is no longer bound to a local STUB by similarity)
_Gout_of_range()
#endif
// FUNCTION: SH3 0x0050cd90 std::_Tree<...>::_Max
// FUNCTION: SH3 0x0050cf30 std::_Tree<LocationMap traits>::_Erase
// FUNCTION: SH3 0x0050cf80 std::_Tree_nod<LocationMap traits>::_Buynode()
// FUNCTION: SH3 0x0050d030 std::_Tree<LocationMap traits>::_Buynode(...)
// FUNCTION: SH3 0x0050d0d0 std::_Tree<LocationMap traits>::_Insert
// FUNCTION: SH3 0x0050d260 std::_Tree<LocationMap traits>::insert(const value_type &)
// FUNCTION: SH3 0x0050d2d0 std::_Tree<LocationMap traits>::erase(iterator, iterator)
// EH handler thunks (.text$x) of the four surviving _Buynode copies:
// FUNCTION: SH3 0x0051a230 __ehhandler$ _Buynode() (LocationMap)
// FUNCTION: SH3 0x0051a240 __ehhandler$ _Buynode(...) (LocationMap)


#define NET_SEGMENT_LEN 86.3f       // metres between two net elements
#define NET_SEGMENT_LEN_D ((double)NET_SEGMENT_LEN)   // the float 86.3f widened: sh3.exe divides by 86.30000305
#define MIN_MINE_RADIUS 15.0        // metres

static inline int GridX(int x) { return (x + 21600000) / LOC_GRID; }
static inline int GridY(int z) { return (10800000 - z) / LOC_GRID; }
static inline int GridXNeg(int x) { return (21600000 - x) / LOC_GRID; }

inline void SetVector(float *v, float x, float y, float z) { v[0] = x; v[1] = y; v[2] = z; }   // as Terrain.cpp's
static inline void SetPosition(sObject *obj, float x, float y, float z)
{
    obj->local.t[0] = x;
    obj->local.t[1] = y;
    obj->local.t[2] = z;
}

// FUNCTION: SH3 0x0050cd40
CLocationObj::CLocationObj(sObject *obj, char *name)
{
    m_obj = obj;
    m_name = new char[strlen(name) + 1];
    strcpy(m_name, name);
}

// FUNCTION: SH3 0x0050cdb0
void CLocations::ClearObjects()
{
    for (int i = 0; i < m_objects.size(); i++)
    {
        CLocationObj *o = m_objects[i];
        if (o)
        {
            if (o->m_obj)
                o->m_obj->DeleteMe();
            if (o->m_name)
                delete[] o->m_name;
            delete o;
        }
    }
    m_objects.clear();
}

// Called by the last CLocationRef of a location object (Terrain.cpp) to free it.
// FUNCTION: SH3 0x0050ce20
void CLocations::RemoveObject(CLocationObj *obj)
{
    for (int i = 0; i < m_objects.size(); i++)
    {
        if (m_objects[i] == obj)
        {
            CLocationObj *o = m_objects[i];
            if (o)
            {
                if (o->m_obj)
                    o->m_obj->DeleteMe();
                if (o->m_name)
                    delete[] o->m_name;
                delete o;
            }
            m_objects.erase(i);
            return;
        }
    }
}

// FUNCTION: SH3 0x0050cec0
CLocationObj *CLocations::FindObject(char *name)
{
    int n = m_objects.size();
    for (int i = 0; i < n; i++)
    {
        CLocationObj *o = m_objects[i];
        if (!strcmp(name, o->m_name))
            return o;
    }
    return 0;
}

// FUNCTION: SH3 0x0050d390
void CLocations::Clear()
{   if (0) insert(value_type(0, 0));  // FITTED (emission order, fableL15; no code): a dead reference to the tree's insert. sh3.exe has Clear 0x50d390 behind the tree's insert 0x50d260 / erase 0x50d2d0 (every template member in front of Clear, Load, the destructor and the constructor); Clear itself only needs _Inc / _Erase and is compiled one sweep early without it. What it waits for in the original is not known.
    for (iterator it = begin(); it != end(); ++it)
    {
        CLocation *loc = it->second;
        if (loc)
        {
            if (loc->m_name)
                delete[] loc->m_name;
            if (loc->m_file)
                delete[] loc->m_file;
            delete loc;
        }
    }
    clear();
    ClearObjects();
}

// Read [Config] and the sections "Location 1", "Location 2", .. until one is missing; each
// location is filed under the grid cell of its Long/Lat.
// FUNCTION: SH3 0x0050d420
void CLocations::Load(char *cfg)
{
    CIniFile ini(cfg, false);
    char section[128];
    m_minBuildingTerrainHeight = ini.GetPrivateProfileInt("Config", "MinBuildingTerrainHeight", 3);
    m_maxBuildingSlope = ini.GetPrivateProfileFloat("Config", "MaxBuildingSlope", 0.25f);
    sprintf(section, "Location %d", 1);
    if (ini.SectionExists(section))
    {
        int n = 1;
        do
        {
            CLocation *loc = new CLocation;
            loc->m_long = ini.GetPrivateProfileFloat(section, "Long", 0);
            loc->m_lat = ini.GetPrivateProfileFloat(section, "Lat", 0);
            loc->m_heading = ini.GetPrivateProfileFloat(section, "Heading", 0);
            loc->m_onLand = ini.GetPrivateProfileBool(section, "OnLand", false);
            loc->m_showOnMap = ini.GetPrivateProfileBool(section, "ShowOnMap", false);
            loc->m_file = StrDup(ini.GetPrivateProfileStringPtr(section, "FileName", 0));
            loc->m_name = StrDup(ini.GetPrivateProfileStringPtr(section, "LocationName", 0));
            loc->m_minObjTerrainHeight = ini.GetPrivateProfileInt(section, "MinObjTerrainHeight", m_minBuildingTerrainHeight);
            loc->m_maxObjSlope = ini.GetPrivateProfileFloat(section, "MaxObjSlope", m_maxBuildingSlope);
            int z = (int)(loc->m_lat * 120000.0);
            int &gx = loc->m_gridX; gx = (21600000 - (int)(loc->m_long * -120000.0)) / LOC_GRID;   // FITTED: indirect grid stores; sh3.exe converts lat before long
            int &gy = loc->m_gridY; gy = (10800000 - z) / LOC_GRID;
            loc->m_key = LOC_GRID_KEY(loc->m_gridX, loc->m_gridY);
            insert(LocationMap::value_type(loc->m_key, loc));
            n++;
            sprintf(section, "Location %d", n);
        } while (ini.SectionExists(section));
    }
}

// FUNCTION: SH3 0x0050d720
CLocations::~CLocations()
{
    Clear();
}

// FUNCTION: SH3 0x0050d770
CLocations::CLocations()
{
    Load("Data/Terrain/Locations.cfg");
}

