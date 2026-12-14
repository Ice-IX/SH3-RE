// IDManager.cpp - IIDManager's exported members and the implementation CIDManager.
// MessageNet.dll 0x100016b0-0x10002cb4.
//
// The ID manager hands out network object IDs {slot, world} from per-world free lists and maps
// an ID back to its object (IDManager.h).  The *Dbg variants take __FILE__/__LINE__ of the
// caller for a trace file; in the release DLL tracing is compiled out except SetCrtWorldDbg's
// fprintf, which only runs when a trace file is open (never, SetTraceFile is empty).
#include "StdAfx.h"
#include "IDManager.h"
#include "../Stability/Stability.h"
namespace MsgNet {

// Trace markers (.data 0x1000a078 / 0x1000a07c).  Nothing references them: the trace
// output that used them is compiled out of the release DLL, only the definitions remain.
char g_szIDReleased[] = "---";
char g_szIDRegistered[] = "+++";

// FUNCTION: MESSAGENET 0x100016e0
IIDManager::~IIDManager()
{
}

// FUNCTION: MESSAGENET 0x100016f0
void IIDManager::I_ReleaseIDManager(IIDManager *m)
{
    delete m;
}

// FUNCTION: MESSAGENET 0x10001700
void CIDManager::Reset()
{
    for (unsigned int world = 0; world < GetNumWorlds(); world++)
        ResetWorld((unsigned char)world);
    Trace("--->> Reset ID Manager", 0);
}

// FUNCTION: MESSAGENET 0x10001740
unsigned char CIDManager::GetCrtWorld()
{
    return m_crtWorld;
}

// FUNCTION: MESSAGENET 0x10001750
unsigned char CIDManager::GetLocalMachine()
{
    return m_localMachine;
}

// FUNCTION: MESSAGENET 0x10001760
void CIDManager::SetServer(bool server)
{
    m_server = server;
}

// FUNCTION: MESSAGENET 0x10001770
bool CIDManager::IsServer()
{
    return m_server;
}

// FUNCTION: MESSAGENET 0x10001780
SIDNet::SIDNet()
{
    id = 0xFFFF;
    machine = 0xFF;
}

// FUNCTION: MESSAGENET 0x10001790
bool CIDManager::SetObjectDbg(SIDNet id, IBaseObject *obj, char const *file, unsigned int line)
{
    return SetObject(id, obj);
}

// FUNCTION: MESSAGENET 0x100017b0
bool SIDNet::IsNil()
{
    return id == 0xFFFF || machine == 0xFF;
}

// FUNCTION: MESSAGENET 0x100017d0
SIDNet CIDManager::RegisterObjectDbg(IBaseObject *obj, char const *file, unsigned int line)
{
    return RegisterObject(obj);
}

// FUNCTION: MESSAGENET 0x100017f0
void CIDManager::ReleaseIDDbg(SIDNet id, char const *file, unsigned int line)
{
    ReleaseID(id);
}

// FUNCTION: MESSAGENET 0x10001800
IIDManager::IIDManager()
{
}

// FUNCTION: MESSAGENET 0x10001810
void CIDManager::Trace(char const *text, unsigned int flags)
{
}

// FUNCTION: MESSAGENET 0x10001820
void CIDManager::CloseTrace()
{
}

// FUNCTION: MESSAGENET 0x10002dc0
void CIDManager::SetTraceFile(char const *file)
{
}

// FUNCTION: MESSAGENET 0x100018f0
unsigned int CIDManager::GetNumWorlds()
{
    return m_tables.size();
}

// FUNCTION: MESSAGENET 0x10001910
unsigned char CIDManager::SetCrtWorld(unsigned char world)
{
    if (world >= m_tables.size())
        world = 0xFF;
    unsigned char old = m_crtWorld;
    m_crtWorld = world;
    return old;
}

static char s_file[MAX_PATH];
static char const *StripPath(char const *file);

// FUNCTION: MESSAGENET 0x10001940
unsigned char CIDManager::SetCrtWorldDbg(unsigned char world, char const *file, unsigned int line)
{
    if (!m_trace)
        return SetCrtWorld(world);
    fprintf(m_trace, "(%u):    ; %32s:%4u; %s%u%s\n", world, StripPath(file), line, "SetCrtWorldID(", world, ")");
    return SetCrtWorld(world);
}

// trace helper: the file name part of __FILE__ (in a static buffer)
static char const *StripPath(char const *file)
{
    strncpy(s_file, file, MAX_PATH);
    s_file[MAX_PATH - 1] = 0;
    PathStripPathA(s_file);
    return s_file;
}

// FUNCTION: MESSAGENET 0x100019d0
unsigned char CIDManager::SetLocalMachine(unsigned char machine)
{
    if (machine >= m_tables.size())
        return 0xFF;
    unsigned char old = m_localMachine;
    m_localMachine = machine;
    return old;
}

// FUNCTION: MESSAGENET 0x10001d00
void CIDManager::InitFreeList(unsigned short first, unsigned short last, unsigned char world)
{
    for (int i = first; i <= last; i++) {
        (*m_tables[world])[i].next = i + 1;
        (*m_tables[world])[i].obj = 0;
    }
    (*m_tables[world])[last].next = 0xFFFF;
}

// Replace the object behind an ID that is in use (only when m_allowSet).
// FUNCTION: MESSAGENET 0x10001d70
bool CIDManager::SetObject(SIDNet id, IBaseObject *obj)
{
    if (m_allowSet && id.id != 0xFFFF && id.machine != 0xFF && id.machine < GetNumWorlds()
        && id.id <= GetMaxID(0xFF) && (*m_tables[id.machine])[id.id].next == 0xFFFE) {
        (*m_tables[id.machine])[id.id].obj = obj;
        return true;
    }
    return false;
}

// Return a slot to the tail of its world's free list (freed IDs are reused last).
// FUNCTION: MESSAGENET 0x10001df0
void CIDManager::ReleaseID(SIDNet id)
{
    if (id.id == 0xFFFF || id.machine == 0xFF)
        return;
    unsigned char world = id.machine;
    STAB_RET(world >= m_tables.size() || id.id >= m_tables[world]->size() || (*m_tables[world])[id.id].next != 0xFFFE) if (m_worlds[world].empty)    // MP-16 / GA-10: only an id in use
        return;
    if (m_lastFree[world] == 0xFFFF)
        m_firstFree[world] = id.id;
    else
        (*m_tables[world])[m_lastFree[world]].next = id.id;
    (*m_tables[world])[id.id].next = 0xFFFF;
    (*m_tables[world])[id.id].obj = 0;
    m_lastFree[world] = id.id;
    m_worlds[world].count--;
}

// FUNCTION: MESSAGENET 0x10001ea0
IBaseObject *CIDManager::FindObject(SIDNet id)
{
    if (id.IsNil())
        return 0;
    STAB_RETV(id.machine >= m_tables.size() || id.id >= m_tables[id.machine]->size(), 0) return (*m_tables[id.machine])[id.id].obj;    // MP-15
}

// FUNCTION: MESSAGENET 0x10001ee0
unsigned short CIDManager::GetMaxID(unsigned char world)
{
    if (world == 0xFF)
        world = m_crtWorld;
    STAB_RETV(world >= m_tables.size(), 0xFFFF) return (unsigned short)(m_tables[world]->capacity() - 1);    // MP-15
}

// Iterate the IDs in use: the first used slot after `id` (0xFFFF starts), 0xFFFF at the end.
// World 0xFF means the current world (also in GetMaxID/GetNumIDs).
// FUNCTION: MESSAGENET 0x10001f10
unsigned short CIDManager::GetNextID(unsigned short id, unsigned char world)
{
    if (world == 0xFF)
        world = m_crtWorld;
    if (world < GetNumWorlds()) {
        unsigned int size = m_tables[world]->size();
        for (unsigned short i = (id == 0xFFFF) ? 0 : id + 1; i < size; i++)
            if ((*m_tables[world])[i].next == 0xFFFE)
                return i;
    }
    return 0xFFFF;
}

// FUNCTION: MESSAGENET 0x10001f80
unsigned int CIDManager::GetNumIDs(unsigned char world)
{
    if (world == 0xFF)
        world = m_crtWorld;
    STAB_RETV(world >= m_worlds.size(), 0) return m_worlds[world].count;    // MP-15
}

// FUNCTION: MESSAGENET 0x10002880
CIDManager::~CIDManager()
{
    if (m_trace)
        fclose(m_trace);
    for (unsigned int i = 0; i < m_tables.size(); i++)
        delete m_tables[i];
}

// Set the number of worlds (= machines in the session).  Shrinking or keeping the count resets
// every world and allocates new tables for all of them (the old ones are not freed); growing
// only adds fresh tables for the new worlds.
// FUNCTION: MESSAGENET 0x10002960
void CIDManager::SetNumWorlds(unsigned int count)
{
    unsigned int world = m_tables.size();
    if (count <= world) {
        Reset();
        world = 0;
    }
    m_tables.resize(count);
    m_firstFree.resize(count);
    m_lastFree.resize(count);
    m_worlds.resize(count);
    for (; world < count; world++) {
        m_worlds[world].empty = true;
        m_worlds[world].count = 0;
        m_tables[world] = new std::vector<SIDEntry>;
        ResetWorld((unsigned char)world);
    }
}

// FUNCTION: MESSAGENET 0x10002a30
void CIDManager::ResetWorld(unsigned char world)
{
    m_tables[world]->resize(m_tableSize);
    m_worlds[world].empty = true;
    m_worlds[world].count = 0;
    InitFreeList(0, (unsigned short)(m_tableSize - 1), world);
    m_firstFree[world] = 0;
    m_lastFree[world] = (unsigned short)(m_tableSize - 1);
}

// Give an object the next free slot of the current world; when the world's table is full it
// grows by a factor 1.4 (no ID once it would pass 0xFFFF slots, or without a current world).
// FUNCTION: MESSAGENET 0x10002aa0
SIDNet CIDManager::RegisterObject(IBaseObject *obj)
{
    SIDNet id;
    id.id = 0xFFFF;
    id.machine = 0xFF;
    if (m_crtWorld == 0xFF)
        return id;
    if (m_firstFree[m_crtWorld] == 0xFFFF) {
        unsigned int oldSize = m_tables[m_crtWorld]->capacity();
        unsigned int newSize = (unsigned int)(oldSize * 1.4f);
        if (newSize > 0xFFFF)
            return id;
        m_tables[m_crtWorld]->resize(newSize);
        InitFreeList((unsigned short)oldSize, (unsigned short)(newSize - 1), m_crtWorld);
        m_firstFree[m_crtWorld] = (unsigned short)oldSize;
        m_lastFree[m_crtWorld] = (unsigned short)(newSize - 1);
    }
    unsigned short n = m_firstFree[m_crtWorld];
    m_firstFree[m_crtWorld] = (*m_tables[m_crtWorld])[n].next;
    if (m_firstFree[m_crtWorld] == 0xFFFF)
        m_lastFree[m_crtWorld] = 0xFFFF;
    (*m_tables[m_crtWorld])[n].next = 0xFFFE;
    (*m_tables[m_crtWorld])[n].obj = obj;
    id.machine = m_crtWorld;
    m_worlds[m_crtWorld].empty = false;
    m_worlds[m_crtWorld].count++;
    id.id = n;
    return id;
}

// FUNCTION: MESSAGENET 0x10002c20
CIDManager::CIDManager(unsigned int tableSize, unsigned char crtWorld, unsigned int numWorlds)
    : m_crtWorld(crtWorld), m_server(false), m_localMachine(0xFF), m_trace(0),
      m_traceOn(false), m_allowSet(false)
{
    m_tableSize = tableSize;
    SetNumWorlds(numWorlds);
}

// FUNCTION: MESSAGENET 0x10002c90
IIDManager *IIDManager::I_CreateIDManager(unsigned int tableSize, unsigned char crtWorld, unsigned int numWorlds)
{
    return new CIDManager(tableSize, crtWorld, numWorlds);
}

} // namespace MsgNet
