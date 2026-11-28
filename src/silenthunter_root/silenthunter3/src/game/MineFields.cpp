// MineFields.cpp (name guessed; split from Locations.cpp by fableL11: sh3.exe has two objects here) - mine fields
// and anti-submarine nets (CNetItem, CMineItem, CMineFields, CNets).
// Code 0x50b660-0x50cd3f (sh3.exe piece A, game library).  The std::multimap code
// is instantiated from VC7.1's <xtree> (the only C++ EH frames of the piece: the try/catch(...) in _Tree::_Buynode, compiled without /EHsc).
#include "../Kernel/Kernel.h"   // in front of Locations.h's <map>: the engine's inline operator delete is then defined before <stdexcept>'s classes and their ??_G do not wait for it (sh3.exe: ??_Gout_of_range 0x50b660 is the object's first function; fableL20)
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "Locations.h"
#include "../FileManager/FileManager.h"
#include "../SimData/SimData.h"
#include "../Utils/Utils.h"
#include "Locations_decls.h"
#include "../Stability/Stability.h"
STAB_SWITCH(FixMineDepthBand, 0)   // A3-G2-05 (user decision: default 0)
inline void MF_L1();  // FITTED (emission order, fableL20): an empty late inline, defined behind the last function. sh3.exe's object: ??_Gout_of_range, CNetItem::Place, the tree's node constructor 0x50b700, CMineItem::Place (one walk late: MF_L1), the tree members up to the range erase, then the file from Clear on in one walk (the dead references in the two Clear and in CMineFields::Load: they wait for insert / for the map's destructor, as CLocations::Clear does). What these functions wait for in the original is not known.
// The _Buynode copies of MineMap (0x50bb10/0x50bbc0) and LocationMap (0x50cf80/0x50d030)
// survive; NetMap's were folded into MineMap's.  The four are byte-identical, so they are
// instantiated here first, in that order, to make sh3match bind the annotations to them.
// (They precede the annotation block below: sh3match's tie-break then follows annotation
// order instead of the distance to the first `_Insert(`/`insert(` line, which bound the
// LocationMap copies to the MineMap addresses.)

// Template / compiler generated code emitted in this TU (bound by sh3match.py):
// FUNCTION: SH3 0x0050b660 std::out_of_range::`scalar deleting destructor'
#if 0   // binder name marker: sh3match ties the byte-identical ??_G of out_of_range and length_error by the
        // nearest line naming them (MATCH since the sh3match cross-TU fix: ??1logic_error, folded into G at
        // 0x480ff0 and owned by another TU, is no longer bound to a local STUB by similarity)
_Gout_of_range()
#endif
// FUNCTION: SH3 0x0050b9b0 std::_Tree<multimap<int,CMineItem*> traits>::_Lrotate (ICF: all three trees)
// FUNCTION: SH3 0x0050ba10 std::_Tree<...>::_Rrotate (ICF: all three trees)
// FUNCTION: SH3 0x0050ba70 std::_Tree<MineMap traits>::_Erase
// FUNCTION: SH3 0x0050bac0 std::_Tree<NetMap traits>::_Erase
// FUNCTION: SH3 0x0050bb10 std::_Tree_nod<MineMap/NetMap traits>::_Buynode()
// FUNCTION: SH3 0x0050bbc0 std::_Tree<MineMap/NetMap traits>::_Buynode(...)
// FUNCTION: SH3 0x0050bc60 std::_Tree<MineMap/NetMap traits>::_Insert
// FUNCTION: SH3 0x0050bdf0 std::_Tree<...>::erase(iterator) (ICF: all three trees)
// FUNCTION: SH3 0x0050c090 std::out_of_range copy constructor (byte-identical to length_error's 0x481660 except the vtable)
// FUNCTION: SH3 0x0050c0c0 std::_Tree<MineMap/NetMap traits>::insert(const value_type &)
// FUNCTION: SH3 0x0050c130 std::_Tree<MineMap traits>::erase(iterator, iterator)
// FUNCTION: SH3 0x0050c1f0 std::_Tree<NetMap traits>::erase(iterator, iterator)
// EH handler thunks (.text$x) of the four surviving _Buynode copies:
// FUNCTION: SH3 0x0051a210 __ehhandler$ _Buynode() (MineMap/NetMap)
// FUNCTION: SH3 0x0051a220 __ehhandler$ _Buynode(...) (MineMap/NetMap)


#define NET_SEGMENT_LEN 86.3f       // metres between two net elements
#define NET_SEGMENT_LEN_D ((double)NET_SEGMENT_LEN)   // the float 86.3f widened: sh3.exe divides by 86.30000305
#define MIN_MINE_RADIUS 15.0        // metres

inline int GridX(int x) { return (x + 21600000) / LOC_GRID; }
inline int GridY(int z) { return (10800000 - z) / LOC_GRID; }
inline int GridXNeg(int x) { return (21600000 - x) / LOC_GRID; }

inline void SetVector(float *v, float x, float y, float z) { v[0] = x; v[1] = y; v[2] = z; }   // as Terrain.cpp's
inline void SetPosition(sObject *obj, float x, float y, float z)
{
    obj->local.t[0] = x;
    obj->local.t[1] = y;
    obj->local.t[2] = z;
}

// Mine fields and nets are mission units (SimData) with waypoints.  They are not simulated
// objects: when a terrain sector is built (Terrain.cpp PlaceMines / PlaceNets), the items of its
// grid cell whose unit is active at the current date/time are turned into scene objects.
// Positions are map metres; scene positions are 10 m units (* 0.1).

// One net element: a clone of the net prototype at the item's position, at the unit's depth
// (m_y), turned to the segment's heading.
// FUNCTION: SH3 0x0050b690
void CNetItem::Place(sObject *proto, sObject *parent, int originX, int originZ)
{
    sObject *obj = utl::CloneObject(proto, parent, 0);
    SetPosition(obj, (float)(m_x - originX) * 0.1f, m_owner->m_y * 0.1f, (float)(m_z - originZ) * 0.1f);
    obj->local.SetRotation(0, m_heading, 0, (AxisMode)0);
    obj->local.flag = true;
    obj->UpdateMatrix(1);
}

// a uniform random value in [0, 1)
inline float RandomUnit() { return (float)(Random32() * (1.0 / 4294967296.0)); }
// a uniform random value in [-50, 50)
#define RANDOM_PERCENT() ((float)(RandomUnit() * 100.0) - 50.0f)

// The mines of one circular patch: a square grid with spacing 1 / sqrt(m_mineDensity) km
// (density: mines per square km), each mine jittered by up to +-25% of the spacing and kept when
// it lies inside the circle; depth = m_minDepth + (-0.5..0.5) * (m_maxDepth - m_minDepth) as
// coded.  The random generator is seeded with the grid key, so a field looks the same every time
// its sector is rebuilt.
// FUNCTION: SH3 0x0050b740 (fableB7: the mine position is a local CEarthCoords (sh3.exe's frame has its 0x20 bytes: x +8, z +0x10, y +0x18, the vptr store is dead) and the object position goes through SetVector(float *): the flag store stays behind the three float stores, minDepth has a memory home)
void CMineItem::Place(sObject *proto, sObject *parent, int originX, int originZ)
{   MF_L1();  // FITTED: empty late inline (emission order, see line 14)
    double spacing = m_owner->m_mineDensity;
    if (fabs(spacing) < 1e-15)
        return;
    int key = m_key;
    unsigned int seed = Random32();
    RandomSeed(key);
    double minDepth = m_owner->m_minDepth;
    spacing = 1.0 / sqrt(spacing);
    double depthRange = m_owner->m_maxDepth - minDepth;
    int n = (int)((m_radius + m_radius) / spacing);
    for (int i = 0; i < n; i++)
    {
        double dx = (i + 0.5) * spacing - m_radius;
        for (int j = 0; j < n; j++)
        {
            double dz = (j + 0.5) * spacing - m_radius;
            float rx = RANDOM_PERCENT();
            float rz = RANDOM_PERCENT();
            CEarthCoords pos;
            pos.m_dX = ((float)(rx * 0.01) * spacing * 0.5 + dx) * 1000.0 + m_x;
            pos.m_dZ = ((float)(rz * 0.01) * spacing * 0.5 + dz) * 1000.0 + m_z;
            double ddx = pos.m_dX - m_x;
            double ddz = pos.m_dZ - m_z;
            // A3-G2-05 (B, FixMineDepthBand, default 0): the depth draw is the centred -50..50 % of the x / z jitter,
            // so a field with HeightIntervalMin / Max = -30 / -15 lies at -37.5..-22.5 m (half an interval below the
            // band).  Fixed: 0..100 % of the interval above Min (the same number of random draws: x / z unchanged).
            // (A3-REV-06: the switch-off arm is the original expression, so the draw stays on the x87 stack)
            if (STAB_FIX(FixMineDepthBand))
                pos.m_fY = (RANDOM_PERCENT() + 50.0f) * depthRange * 0.01 + minDepth;
            else
                pos.m_fY = RANDOM_PERCENT() * depthRange * 0.01 + minDepth;
            if (!(sqrt(ddz * ddz + ddx * ddx) > m_radius * 1000.0))
            {
                sObject *obj = (sObject *)proto->Clone();
                obj->ChangeParent(parent, true);
                SetVector(obj->local.t, (float)(pos.m_dX - originX) * 0.1f, pos.m_fY * 0.1f, (float)(pos.m_dZ - originZ) * 0.1f);
                obj->local.flag = true;
                obj->UpdateMatrix(1);
            }
        }
    }
    RandomSeed(seed);
}

// FUNCTION: SH3 0x0050c2b0
void CMineFields::Clear()
{   if (0) insert(value_type(0, 0));  // FITTED: dead reference (emission order, see line 14; no code)
    for (iterator it = begin(); it != end(); ++it)
        if (it->second)
            delete it->second;
    clear();
}

// FUNCTION: SH3 0x0050c320
void CNets::Clear()
{   if (0) insert(value_type(0, 0));  // FITTED: dead reference (emission order, see line 14; no code)
    for (iterator it = begin(); it != end(); ++it)
        if (it->second)
            delete it->second;
    clear();
}

// Cover the leg from waypoint 0 (radius r0 km) to waypoint 1 (r1 km) with touching circles whose
// radii change from r0 to r1 (each at least 15 m); the last circle sits on waypoint 1.
// FUNCTION: SH3 0x0050c390
void CMineFields::AddLine(double x0, double z0, double r0, double x1, double z1, double r1, SimUnit *owner)
{
    double x = x0;
    double z = z0;
    double r = r0 * 1000.0;
    double rEnd = r1 * 1000.0;
    if (r < MIN_MINE_RADIUS)
        r = MIN_MINE_RADIUS;
    if (rEnd < MIN_MINE_RADIUS)
        rEnd = MIN_MINE_RADIUS;
    double rMin = r < rEnd ? r : rEnd;
    double dx = x1 - x0;
    double dz = z1 - z0;
    double len = sqrt(dx * dx + dz * dz);
    while (!(len < 1.0))
    {
        double inv = 1.0 / len;
        double dirX = dx * inv;
        double dirZ = dz * inv;
        double gap = len - r - rEnd;
        if (gap < 0.0)
            break;
        bool more = true;
        double rn;
        if (gap < rMin + rMin)
        {
            rn = gap * 0.5;
            more = false;
        }
        else
        {
            rn = (-len - (rEnd - r)) * r / ((rEnd - r) - len);
            if (gap < rn + rn)
            {
                rn = gap * 0.5;
                more = false;
            }
        }
        double t = (rn + r) * inv;
        x = dirX * t * len + x;
        z = dirZ * t * len + z;
        r = rn;
        CMineItem *item = new CMineItem;
        item->m_gridX = GridX((int)x);
        int &gy = item->m_gridY;   // FITTED: indirect store, gridX reloaded for the key (as CMineFields::Load)
        gy = GridY((int)z);
        item->m_key = LOC_GRID_KEY(item->m_gridX, item->m_gridY);
        item->m_x = x;
        item->m_z = z;
        item->m_radius = r * 0.001;
        item->m_owner = owner;
        insert(MineMap::value_type(item->m_key, item));
        if (!more)
            break;
        dx = x1 - x;
        dz = z1 - z;
        len = sqrt(dx * dx + dz * dz);
    }
    CMineItem *item = new CMineItem;
    item->m_gridX = GridX((int)x1);
    int &gy = item->m_gridY;   // FITTED: indirect store (as above)
    gy = GridY((int)z1);
    item->m_key = LOC_GRID_KEY(item->m_gridX, item->m_gridY);
    item->m_x = x1;
    item->m_z = z1;
    item->m_radius = r1;
    item->m_owner = owner;
    insert(MineMap::value_type(item->m_key, item));
}

// Every net unit's path (unit position -> waypoint 1 -> ...) is cut into elements 86.3 m apart;
// each element is filed under its grid cell with the leg's heading.
// FUNCTION: SH3 0x0050c6c0
void CNets::Load(SimUnitList *units)
{
    for (int i = 0; i < units->m_count; i++)
    {
        SimUnit *unit = units->m_units[i];
        if (unit->m_type != SIM_UNIT_NET || !unit->m_numWaypoints)
            continue;
        // first segment: from the unit's own position to its first waypoint
        double ux, uz;   // one pair of direction variables for every segment of the unit (one frame slot each)
        double x0 = unit->m_x;
        SimWaypoint *first = unit->m_waypoints[0];
        double z0 = unit->m_z;
        double dx = first->m_x - x0;
        double dz = first->m_z - z0;
        double len = sqrt(dx * dx + dz * dz);
        if (len > 1e-15)
        {
            double inv = 1.0 / len;
            ux = inv * dx;
            uz = inv * dz;
            int n = (int)(len / NET_SEGMENT_LEN_D);
            if (n * NET_SEGMENT_LEN < len)
                n++;
            float heading = (float)atan2(first->m_x - unit->m_x, first->m_z - unit->m_z) * 57.295776f;
            if (heading < 0.0f)
                heading += 360.0f;
            float rot = (heading - 90.0f) * -0.017453292f;
            for (int k = 0; k < n; k++)
            {
                CNetItem *item = new CNetItem;
                float d = k * NET_SEGMENT_LEN;
                item->m_x = ux * d + x0;
                item->m_z = d * uz + z0;
                int z = (int)item->m_z;
                int &gx = item->m_gridX; gx = GridX((int)item->m_x);   // FITTED: indirect grid stores, both reloaded for the key
                int &gy = item->m_gridY; gy = GridY(z);
                item->m_key = LOC_GRID_KEY(item->m_gridX, item->m_gridY);
                item->m_heading = rot;
                item->m_owner = unit;
                insert(NetMap::value_type(item->m_key, item));
            }
        }
        // the segments between the waypoints
        for (int w = 1; w < unit->m_numWaypoints; w++)
        {
            SimWaypoint *a = unit->m_waypoints[w - 1];
            SimWaypoint *b = unit->m_waypoints[w];
            double dx = b->m_x - a->m_x;
            double dz = b->m_z - a->m_z;
            double len = sqrt(dx * dx + dz * dz);
            if (len < 1e-15)
                continue;
            double inv = 1.0 / len;
            ux = inv * dx;
            uz = inv * dz;
            int n = (int)(len / NET_SEGMENT_LEN_D);
            if (n * NET_SEGMENT_LEN < len)
                n++;
            float heading = (float)atan2(b->m_x - a->m_x, b->m_z - a->m_z) * 57.295776f;
            if (heading < 0.0f)
                heading += 360.0f;
            float rot = (heading - 90.0f) * -0.017453292f;
            for (int k = 0; k < n; k++)
            {
                CNetItem *item = new CNetItem;
                float d = k * NET_SEGMENT_LEN;
                item->m_x = ux * d + a->m_x;
                item->m_z = d * uz + a->m_z;
                int z = (int)item->m_z;
                int &gx = item->m_gridX; gx = GridX((int)item->m_x);   // FITTED: as in the first segment
                int &gy = item->m_gridY;
                gy = GridY(z);
                item->m_key = LOC_GRID_KEY(item->m_gridX, item->m_gridY);
                item->m_heading = rot;
                item->m_owner = unit;
                insert(NetMap::value_type(item->m_key, item));
            }
        }
    }
}

// FUNCTION: SH3 0x0050cac0
CMineFields::~CMineFields()
{
    Clear();
}

// Every mine-field unit: one patch on its first waypoint, then AddLine for each leg.
// FUNCTION: SH3 0x0050cb00
void CMineFields::Load(SimUnitList *units)
{   if (0) { MineMap m; }  // FITTED: dead reference (emission order, see line 14; no code)
    for (int i = 0; i < units->m_count; i++)
    {
        SimUnit *unit = units->m_units[i];
        if (unit->m_type != SIM_UNIT_MINEFIELD || !unit->m_numWaypoints)
            continue;
        CMineItem *item = new CMineItem;
        SimWaypoint *wp = unit->m_waypoints[0];
        int z = (int)wp->m_z;
        item->m_gridX = GridX((int)wp->m_x);
        int &gy = item->m_gridY;   // (indirect store: gridX is reloaded after it, codegen-recipes 5)
        gy = GridY(z);
        item->m_key = LOC_GRID_KEY(item->m_gridX, item->m_gridY);
        item->m_x = wp->m_x;
        item->m_z = wp->m_z;
        item->m_radius = wp->m_radius;
        item->m_owner = unit;
        insert(MineMap::value_type(item->m_key, item));
        for (int w = 1; w < unit->m_numWaypoints; w++)
        {
            SimWaypoint **p = &unit->m_waypoints[w];
            SimWaypoint *b = p[0];
            SimWaypoint *a = p[-1];
            AddLine(a->m_x, a->m_z, a->m_radius, b->m_x, b->m_z, b->m_radius, unit);
        }
    }
}

// FUNCTION: SH3 0x0050cc80
CNets::~CNets()
{
    Clear();
}

// FUNCTION: SH3 0x0050ccc0
CMineFields::CMineFields(SimUnitList *units)
{
    Load(units);
}

// FUNCTION: SH3 0x0050cd00
CNets::CNets(SimUnitList *units)
{
    Load(units);
}
inline void MF_L1() {}  // FITTED (emission order, see line 14)
// FUNCTION: SH3 0x0050b700 std::_Tree_nod<map<int, CMineItem*>>::_Node::_Node (STL instance emitted here)
