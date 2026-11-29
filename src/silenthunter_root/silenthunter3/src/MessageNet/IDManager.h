// IDManager.h - the ID manager implementation (private to MessageNet.dll).
//
// Every network object gets an ID {number, world}.  Per world there is a table of
// SIDEntry slots; free slots form a singly linked list (m_firstFree .. m_lastFree,
// terminated by 0xFFFF), used slots are marked 0xFFFE and hold the object pointer.
// Size 0x15C (IIDManager::I_CreateIDManager, GetDefaultIDManager).
//
// A "world" is the ID namespace of one machine of a network game (world n = machine n; single
// player has one).  Objects are registered in the *current* world (SetCrtWorld), so an object
// created on behalf of machine 2 gets an ID {k, 2}; presumably every machine creates the same
// objects in the same order, so the ID is the same everywhere and a network message can name
// its target object by it (Messenger.h, addressing kinds).  The local machine number and the server flag
// are bookkeeping for the game (IsObjectServer/IsWorldServer in IMessageNet.h).
// A world's table starts with m_tableSize slots and grows by 40% when it is full (up to 0xFFFF).
#ifndef MESSAGENET_IDMANAGER_H
#define MESSAGENET_IDMANAGER_H

#include <vector>
#ifndef SH3_STL_PAD    // VC7.1: empty (VS2022: vs/shared/toolchain_check.h)
#define SH3_STL_PAD
#endif

namespace MsgNet {

struct SIDEntry
{
    unsigned short next;        // next free slot, 0xFFFF = end of list, 0xFFFE = used
    IBaseObject   *obj;
};

struct SWorldInfo
{
    bool         empty;         // no ID of this world is in use
    unsigned int count;         // IDs in use
    SWorldInfo() : empty(true), count(0) {}
};

class CIDManager : public IIDManager
{
public:
    CIDManager(unsigned int tableSize, unsigned char crtWorld, unsigned int numWorlds);
    virtual ~CIDManager();

    virtual void ReleaseID(SIDNet id);
    virtual void ReleaseIDDbg(SIDNet id, char const *file, unsigned int line);
    virtual void SetNumWorlds(unsigned int count);
    virtual unsigned int GetNumWorlds();
    virtual void ResetWorld(unsigned char world);
    virtual unsigned char SetCrtWorld(unsigned char world);
    virtual unsigned char SetCrtWorldDbg(unsigned char world, char const *file, unsigned int line);
    virtual unsigned char GetCrtWorld();
    virtual void Reset();
    virtual unsigned int GetNumIDs(unsigned char world);
    virtual unsigned short GetMaxID(unsigned char world);
    virtual unsigned short GetNextID(unsigned short id, unsigned char world);
    virtual void SetTraceFile(char const *file);
    virtual void Trace(char const *text, unsigned int flags);
    virtual void CloseTrace();
    virtual unsigned char SetLocalMachine(unsigned char machine);
    virtual unsigned char GetLocalMachine();
    virtual void SetServer(bool server);
    virtual bool IsServer();
    virtual SIDNet RegisterObject(IBaseObject *obj);
    virtual SIDNet RegisterObjectDbg(IBaseObject *obj, char const *file, unsigned int line);
    virtual IBaseObject *FindObject(SIDNet id);
    virtual bool SetObject(SIDNet id, IBaseObject *obj);
    virtual bool SetObjectDbg(SIDNet id, IBaseObject *obj, char const *file, unsigned int line);

protected:
    void InitFreeList(unsigned short first, unsigned short last, unsigned char world);

    std::vector<unsigned short>          m_firstFree; SH3_STL_PAD      // +0x04  per world
    std::vector<unsigned short>          m_lastFree; SH3_STL_PAD       // +0x14  per world
    unsigned char                        m_crtWorld;       // +0x24
    std::vector<std::vector<SIDEntry> *> m_tables; SH3_STL_PAD         // +0x28  per world
    unsigned int                         m_tableSize;      // +0x38  initial slots per world
    unsigned char                        m_localMachine;   // +0x3C
    bool                                 m_server;         // +0x3D
    std::vector<SWorldInfo>              m_worlds; SH3_STL_PAD         // +0x40
    FILE                                *m_trace;          // +0x50  debug trace file (never opened in the release DLL)
    char                                 m_traceName[MAX_PATH]; // +0x54
    bool                                 m_traceOn;        // +0x158
    bool                                 m_allowSet;       // +0x159  SetObject allowed; false from the ctor, nothing here sets it
};

// The default ID manager's class (GetDefaultIDManager).  Reset() first unregisters every
// object that still has its ID.
template <class T>
class TIDManager : public CIDManager
{
public:
    TIDManager(unsigned int tableSize, unsigned char crtWorld, unsigned int numWorlds)
        : CIDManager(tableSize, crtWorld, numWorlds) {}

    virtual void Reset()
    {
        unsigned char world = 0;
        SIDNet id;
        id.id = 0xFFFF;
        id.machine = world;
        for (; world < GetNumWorlds(); id.machine = ++world) {
            id.id = GetNextID(0xFFFF, id.machine);
            while (id.id != 0xFFFF && world != 0xFF) {
                IBaseObject *obj = FindObject(id);
                if (obj) {
                    SIDNet &oid = obj->GetID();
                    if (oid == id) {
                        ReleaseID(oid);
                        oid.SetNil();
                    }
                }
                id.id = GetNextID(id.id, id.machine);
                world = id.machine;
            }
        }
        CIDManager::Reset();
    }
};

} // namespace MsgNet

#endif // MESSAGENET_IDMANAGER_H
