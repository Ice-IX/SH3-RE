// FileTransfer.cpp - the file transfer of the multiplayer controllers (Multiplayer.act
// 0x10002e20-0x10005320; no __FILE__ string: FITTED file name): CFileMessage (net type 0x1F5, the
// creator's GetName attests the class name) and the download manager CGSDownload (FITTED name; it
// distributes the session's files, see below; net type 0x1F6), with the TU's std::map/std::vector instantiations.  Evidence for a TU of its
// own after Client.cpp: its .bss (the path buffer 0x10059230) follows the client's runtime class
// (0x10059210), and its creator has the second .CRT$XCU slot.  No /GS, no /EHsc (the EH frames are
// the STL headers' try/catch(...)).  /YuStdAfx.h (logic_error::what calls the imported c_str).
//
// What it does: before a session starts, the session page uses this object to exchange files
// between the players over the MessageNet messenger (in this plug-in: Data/Cfg/PlayerSettings.cfg
// per player, and the host's Data/Cfg/themap.map; PageNetSession.cpp).  A file is read from the user directory and sent as
// a CFileMessage: a header (name, size, owner id, per-player flag), then chunks that fill each
// outgoing packet, then a final state.  A receiver appends the chunks to <user path>/<name>, or,
// for per-player files, to <user path>/<name><sender slot>.<ext> (BuildPath), so every machine
// ends up with one copy per player.  The manager keeps, per file name, the transfer state of every
// player slot (1 pending, 2 in progress, 4 done/not needed) and IsComplete reports when every
// present slot is done.  Result codes: 0 ok, 1 bad name/path, 2 already known, 3 unknown file,
// 100 map insert failed (Load returns 100 for success, as in the original).
#include "StdAfx.h"
#include <map>
#include <string>
#include <vector>
#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"
#include "MultiplayerShared.h"
#include "MPStream.h"
#include "../Stability/Stability.h"
#ifndef SH3_STL_PAD    // VC7.1: empty (VS2022: vs/shared/toolchain_check.h)
#define SH3_STL_PAD
#endif
// --- views of the client TU (FITTED: names; slot order of the client's player interface) ---
struct SPlayerId;

class IClientPlayers
{
public:
    virtual void vf00() = 0;
    virtual int GetPlayerCount() = 0;                       // 1
    virtual void vf02() = 0;
    virtual void vf03() = 0;
    virtual void vf04() = 0;
    virtual void vf05() = 0;
    virtual SPlayerId *FindPlayerBySlot(short slot) = 0;    // 6
    virtual void vf07() = 0;
    virtual int GetMySlot() = 0;                            // 8
    virtual void vf09() = 0;
    virtual int GetMasterSlot() = 0;                        // 10
};

// --- the file transfer: CFileMessage (net type 0x1F5) and the download manager (net type
// 0x1F6).  FITTED: every name but CFileMessage (its creator's
// GetName), and the field names. ---
using namespace MsgNet;

// The download path of a file for a player: <user path>/<name without extension><slot>.<ext>
// (0xFF: slot 0).  The second argument is not used.
static char s_Path[0x500];      // 0x10059230

typedef char *(*PathBuilder)(char *name, SPlayerId *player, unsigned char slot);

// FUNCTION: MULTIPLAYER 0x10002e20
char *BuildPath(char *name, SPlayerId *player, unsigned char slot)
{
    if (!name)
        return 0;
    if (!GetUserPath())
        return 0;
    strcpy(s_Path, GetUserPath());
    unsigned int n = strlen(s_Path);
    s_Path[n++] = '/';
    char *p = s_Path + n;
    unsigned int len = strlen(name);
    if (n + len + 1 >= 0x500)
        return 0;
top:
    while (name[len] != '.') { STAB_RETV(len == 0, 0)    // MP-109: no '.' in the name (the caller skips the path)
        len--;
        goto top;
    }
    int id = slot != 0xff ? slot : 0;
    strncpy(p, name, len);
    p[len] = 0;
    sprintf(p + len, "%d.%s", id, name + len + 1);
    return s_Path;
}

// The object creator of a message (as NetworkTester.cpp's).
template <class T, unsigned short ID>
class TMPCreator : public IObjectCreator
{
public:
    TMPCreator() { Register(this); }
    virtual ~TMPCreator() { UnRegister(ID); }
    virtual unsigned short GetType() { return ID; }
    virtual char const *GetName() { return T::GetStaticName(); }
    virtual IBaseObject *CreateObject() { return new T(false); }
    virtual void vf03() {}
    virtual IObjectCreator *GetCreator() { return &T::s_creator; }
    static void operator delete(void *p) { EngFree(p); }
};

// A message with its own network ID (+0x24).
template <unsigned short ID>
class TMPMessage : public CMessage
{
public:
    SIDNet m_ID;                // +0x24

    TMPMessage(bool bStatic) : CMessage(bStatic) {}
    virtual ~TMPMessage()
    {
        if (!m_ID.IsNil())
            GetDefaultIDManager()->ReleaseID(m_ID);
    }
    virtual unsigned short GetObjectType() { return ID; }
    virtual SIDNet &GetID() { return m_ID; }
    static void operator delete(void *p) { EngFree(p); }
};

// A network object with its own ID (+0x04).
template <unsigned short ID>
class TMPObject : public IBaseObject
{
public:
    SIDNet m_ID;                // +0x04

    virtual ~TMPObject()
    {
        if (!m_ID.IsNil())
            GetDefaultIDManager()->ReleaseID(m_ID);
    }
    virtual unsigned short GetObjectType() { return ID; }
    virtual SIDNet &GetID() { return m_ID; }
    static void operator delete(void *p) { EngFree(p); }
};

// A message that is cancelled in the messenger when it is destroyed while queued.
class CMPQueuedMessage : public TMPMessage<0x1F5>
{
public:
    CMPQueuedMessage(bool bStatic) : TMPMessage<0x1F5>(bStatic) {}
    virtual ~CMPQueuedMessage();
    virtual void *GetInterface(unsigned int iid, unsigned short role)
    {
        if (iid == 0xEF92D140 && role == 0)
            return static_cast<IMessage *>(this);
        return 0;
    }
    virtual unsigned int GetPhysicalDest() { return 7; }
};

class CGSDownload;

// A file sent to the other players (0x640 bytes).
// m_nStatus is the transfer phase, serialized first in every packet: 1 header, 2 data chunk,
// 3 last packet sent, 4 finished (the message then stops being re-sent and is released).
class CFileMessage : public CMPQueuedMessage
{
public:
    char  m_nStatus;            // +0x28
    bool  m_bPerPlayer;         // +0x29  the name is built with BuildPath
    unsigned int m_n2C;         // +0x2C  the file size
    unsigned int m_n30;         // +0x30  the bytes sent or received
    SIDNet m_Owner;             // +0x34  the download manager
    char  m_Name[0x100];        // +0x38  file name relative to the user directory
    char  m_Path[0x500];        // +0x138 local path written (receiver) or copied to (sender)
    char *m_pData;              // +0x638 the whole file (sender side)
    int   m_nSent;              // +0x63C number of OnSend calls

    static const char *GetStaticName() { return "CFileMessage"; }
    static TMPCreator<CFileMessage, 0x1F5> s_creator;

    CFileMessage(bool bStatic);
    virtual ~CFileMessage()
    {
        if (m_pData)
            EngFree(m_pData);
    }
    short SetNames(char *name, char *path);
    virtual void Serialize(CMsgStream *s);
    virtual bool OnSend(IMessenger *messenger);
    virtual bool OnReceive(IMessenger *messenger);
};

TMPCreator<CFileMessage, 0x1F5> CFileMessage::s_creator;      // 0x100580d8 (dynamic initializer 0x1004d7c0)

// The transfer state of one file per player slot (1: expected, 2: transfer under way, 4: complete
// or not needed; IsComplete waits for 4).  m_pfnPath builds the per-player file name.
class CFileEntry : public std::vector<int>
{
public: SH3_STL_PAD
    PathBuilder m_pfnPath;      // +0x10

    CFileEntry(unsigned int n, long state);
};

typedef std::map<std::string, CFileEntry *> CFileMap;

// The download manager's interface.
class IGSDownload
{
public:
    virtual ~IGSDownload() {}
    virtual void Update(int) = 0;                                   // 1
    virtual short Load(char *file, char *name) = 0;                 // 2
    virtual short Send(char *name, PathBuilder fn) = 0;             // 3
    virtual short AddFile(char *name) = 0;                          // 4
    virtual bool IsComplete() = 0;                                  // 5
};

// The download manager (0x3c bytes).
class CGSDownload : public IGSDownload, public TMPObject<0x1F6>
{
public:
    IClientPlayers *m_pPlayers;             // +0x0C
    CFileMap        m_Files; SH3_STL_PAD                // +0x10
    std::vector<CFileMessage *> m_Pending; SH3_STL_PAD  // +0x1C
    bool            m_bSlot[8];             // +0x2C
    int             m_nSlots;               // +0x34
    int             m_nPlayers;             // +0x38

    CGSDownload(IClientPlayers *players);
    virtual ~CGSDownload();
    virtual void *GetInterface(unsigned int iid, unsigned short role) { return 0; }   // ICF: 0x10009ca0
    virtual bool HandleMessage(IBaseObject *sender) { return false; }

    virtual void Update(int);
    virtual short Load(char *file, char *name);
    virtual short Send(char *name, PathBuilder fn);
    virtual short AddFile(char *name);
    virtual bool IsComplete();

    short SendFile(char *name, char *path, bool all);
    void SetStatus(char *name, int slot, int state);
    short OnFile(CFileMessage *msg);
};

// --- the message stream helpers (out-of-line members of CMPStream, MPStream.h) ---

// FUNCTION: MULTIPLAYER 0x10003210
bool CMPStream::WriteBytes(char *data, unsigned int n)
{
    for (unsigned int i = 0; i < n; i++) {
        char c = data[i];
        if (!Check(1))
            return false;
        buffer[pos] = c;
        pos++;
    }
    return true;
}

// FUNCTION: MULTIPLAYER 0x10003260
bool CMPStream::ReadBytes(char *data, unsigned int n)
{
    for (unsigned int i = 0; i < n; i++) {
        if (!Check(1))
            return false;
        data[i] = buffer[pos];
        pos++;
    }
    return true;
}

// FUNCTION: MULTIPLAYER 0x100036c0
// the original places the length check's failure block first (31 bytes; goto/|| forms tried)
bool CMPStream::WriteString(char *s)
{
    if (error)
        return false;
    unsigned int len = strlen(s);
    if (len > 0xff) {
        error = true;
        return false;
    }
    if (!Check(1))
        return false;
    buffer[pos] = (unsigned char)len;
    pos++;
    return WriteBytes(s, len);
}

// FUNCTION: MULTIPLAYER 0x10003870
bool CMPStream::SerializeByte(unsigned char *v)
{
    if (writing) {
        unsigned char x = *v;
        if (!Check(1))
            return false;
        buffer[pos] = x;
        pos++;
        return true;
    }
    if (!Check(1))
        return false;
    *v = buffer[pos];
    pos++;
    return true;
}

// FUNCTION: MULTIPLAYER 0x10003960
bool CMPStream::ReadString(char *s)
{
    if (!Check(1))
        return false;
    unsigned char len = buffer[pos];
    pos++;
    if (!ReadBytes(s, len))
        return false;
    s[len] = 0;
    return true;
}

// FUNCTION: MULTIPLAYER 0x10002f00
short CFileMessage::SetNames(char *name, char *path)
{
    if (!name || strlen(name) > 0x100)
        return 1;
    if (!path || strlen(path) > 0x500)
        return 1;
    strcpy(m_Name, name);
    strcpy(m_Path, path);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10002f80
void ReleaseDownload(IGSDownload *d)
{
    if (d)
        delete d;
}

// FUNCTION: MULTIPLAYER 0x10003310
CMPQueuedMessage::~CMPQueuedMessage()
{
    if (m_bStatic && (m_Flags & 0x84))
        GetDefaultMessenger()->CancelMessage(this);
}

// FUNCTION: MULTIPLAYER 0x10003720
CFileMessage::CFileMessage(bool bStatic) : CMPQueuedMessage(bStatic)
{
    m_Flags = 0x500;
    m_Path[0] = 0;
    m_Name[0] = 0;
    m_nStatus = 1;
    m_bPerPlayer = true;
    m_n2C = 0;
    m_n30 = 0;
    m_pData = 0;
    m_nSent = 0;
}

// FITTED: the chunk copy as an inline helper (the original pushes the arguments once, then picks
// WriteBytes or ReadBytes)
static inline void SerializeBytes(CMPStream *s, char *p, unsigned int n)
{
    if (s->writing)
        s->WriteBytes(p, n);
    else
        s->ReadBytes(p, n);
}

// One packet of the transfer: the header (phase 1), or a chunk as large as the packet still holds
// (16-bit length + bytes; the receiver appends it to m_Path), or the end mark (phase 3 -> 4).
// FUNCTION: MULTIPLAYER 0x10003f50
// (all but the chunk write: the original loads m_n30 before m_n2C for the compare and reads the
// chunk length straight into ebx; ours loads it into ecx and copies it, 2 bytes longer)
void CFileMessage::Serialize(CMsgStream *st)
{
    char buf[0x400];
    CMPStream *s = (CMPStream *)st;
    s->SerializeByte((unsigned char *)&m_nStatus);
    switch (m_nStatus) {
    case 1:
        s->SerializeString(m_Name);
        s->SerializeInt((int *)&m_n2C);
        s->SerializeByte((unsigned char *)&m_Owner + 2);
        s->SerializeShort((short *)&m_Owner);
        s->SerializeByte((unsigned char *)&m_bPerPlayer);
        m_nStatus = 2;
        if (s->writing && !m_pData)
            m_nStatus = 3;
        break;
    case 2:
        if (s->writing) {
            unsigned int room = s->size - s->pos - 2;
            if (m_n30 < m_n2C) {
                unsigned int rest = m_n2C - m_n30;
                unsigned int n = room;
                if (room >= rest)
                    n = rest;
                s->SerializeShort((short *)&n);
                unsigned int len = n;
                SerializeBytes(s, m_pData + m_n30, len);
                m_n30 += len;
            }
            if (m_n30 == m_n2C)
                m_nStatus = 3;
        } else {
            int n = 0;
            s->SerializeShort((short *)&n);
            unsigned short len = n; STAB_DO(if (len > sizeof buf || s->pos + len > s->size) break)    // MP-110: a chunk longer than buf or than the packet is not written
            SerializeBytes(s, buf, len);
            WriteBinaryFile(m_Path, buf, len, true);
            m_n30 += len;
        }
        break;
    case 3:
        m_Flags &= ~0x400;
        m_bStatic = false;
        m_nStatus = 4;
        break;
    }
}

// FUNCTION: MULTIPLAYER 0x10004100
void CGSDownload::SetStatus(char *name, int slot, int state)
{
    std::string key(name);
    CFileMap::iterator it = m_Files.find(key);
    if (it != m_Files.end())
        { STAB_RET((unsigned int)slot >= it->second->size()) (*it->second)[slot] = state; }    // MP-111
}

// A file announced by the slot that sent it: a per-player file marks that slot under way; a shared
// file (one copy for all) marks the sender under way and every other slot as not needed.
// FUNCTION: MULTIPLAYER 0x10004190
short CGSDownload::OnFile(CFileMessage *msg)
{
    msg->m_Owner = m_ID;
    std::string key(msg->m_Name);
    CFileMap::iterator it = m_Files.find(key);
    if (it == m_Files.end())
        return 3;
    CFileEntry *e = it->second;
    unsigned int slot = msg->m_ID.machine;
    if (!e)
        return 3;
    STAB_RETV(slot >= e->size(), 3) if ((*e)[slot] != 1 && (*e)[slot] != 4)    // MP-111
        return 2;
    if (msg->m_bPerPlayer) {
        (*e)[slot] = 2;
        return 0;
    }
    for (unsigned int i = 0; i < e->size(); i++) {
        if (i != slot)
            (*e)[i] = 4;
        else
            (*e)[i] = 2;
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10004720
bool CFileMessage::OnSend(IMessenger *messenger)
{
    if (m_nSent == 1)
        m_Flags |= 4;
    m_nSent++;
    SIDNet owner = m_Owner;
    IBaseObject *o = GetDefaultIDManager()->FindObject(owner);
    CGSDownload *d = STAB_SEL(o && o->GetObjectType() == 0x1F6 ? static_cast<CGSDownload *>((TMPObject<0x1F6> *)o) : 0, o ? static_cast<CGSDownload *>((TMPObject<0x1F6> *)o) : 0);    // MP-112: only the download manager
    if (d)
        d->SetStatus(m_Name, m_ID.machine, m_nStatus == 3 ? 4 : m_nStatus);
    return true;
}

// MP-108: the names 1.4b's peers send.  The only senders are CPageNetSession::PollLoading's Send / Load calls
// (original 0x1000ea8c / 0x1000ea9a with "Data/Cfg/PlayerSettings.cfg" 0x1004fafc, 0x1000eac3 with
// "Data/Cfg/themap.map" 0x1004fae8; SendFile 0x10004b90 has no other caller than Send 0x10004efa and Load
// 0x10004f64 and copies the name unchanged).  ASCII case-insensitive.
static bool FileNameIsTransferred(const char *n)
{
    return StabIEq(n, "Data/Cfg/PlayerSettings.cfg") || StabIEq(n, "Data/Cfg/themap.map");
}

// Receiver: the first packet registers the message under the sender's world, picks the local file
// name, deletes any old copy and notifies the manager; later packets only update the slot state.
// FUNCTION: MULTIPLAYER 0x10004780
bool CFileMessage::OnReceive(IMessenger *messenger)
{
    SIDNet owner = m_Owner;
    IBaseObject *o = GetDefaultIDManager()->FindObject(owner);
    CGSDownload *d = STAB_SEL(o && o->GetObjectType() == 0x1F6 ? static_cast<CGSDownload *>((TMPObject<0x1F6> *)o) : 0, o ? static_cast<CGSDownload *>((TMPObject<0x1F6> *)o) : 0);    // MP-112: only the download manager
    STAB_RETV(StabUnsafeRelPath(m_Name) || !FileNameIsTransferred(m_Name), true) if (m_ID.IsNil()) {     // MP-108: a peer's file name stays inside the user folder, and is one of the two files the game exchanges
        m_bStatic = true;
        unsigned char old = GetDefaultIDManager()->SetCrtWorld(m_From.machine);
        SIDNet id = GetDefaultIDManager()->RegisterObject(this);
        m_ID = id;
        GetDefaultIDManager()->SetCrtWorld(old);
        if (m_bPerPlayer)
            { STAB_ORIG(strcpy(m_Path, BuildPath(m_Name, 0, m_From.machine))) STAB_DO(char *bp = BuildPath(m_Name, 0, m_From.machine); strcpy(m_Path, bp ? bp : "")) }    // MP-109: no path, no file
        else
            sprintf(m_Path, "%s/%s", GetUserPath() ? GetUserPath() : "", m_Name);
        RemoveFile(m_Path);
        if (d)
            d->OnFile(this);
        return true;
    }
    if (d)
        d->SetStatus(m_Name, m_From.machine, m_nStatus);
    return true;
}

// When the player count changes, the slots of departed players are marked "not needed".
// FUNCTION: MULTIPLAYER 0x100048c0
void CGSDownload::Update(int)
{
    if (!m_pPlayers)
        return;
    if (m_nPlayers == m_pPlayers->GetPlayerCount())
        return;
    for (int i = 0; i < m_nSlots; i++) {
        if (!m_pPlayers->FindPlayerBySlot(i)) {
            for (CFileMap::iterator it = m_Files.begin(); it != m_Files.end(); ++it)
                if (it->second)
                    (*it->second)[i] = 4;
            m_bSlot[i] = false;
        }
    }
    m_nPlayers = m_pPlayers->GetPlayerCount();
}

// Posts the queued file messages to the messenger (first call after SendFile), then reports whether
// every file is complete for every present slot.  A single-player session is always complete.
// FUNCTION: MULTIPLAYER 0x10004950
bool CGSDownload::IsComplete()
{
    if (m_nSlots == 1)
        return true;
    while (m_Pending.begin() != m_Pending.end()) {
        std::vector<CFileMessage *>::iterator it = m_Pending.begin();
        if (*it)
            GetDefaultMessenger()->Post(*it, 0, 0);
        m_Pending.erase(it);
    }
    for (CFileMap::iterator it = m_Files.begin(); it != m_Files.end(); ++it) {
        CFileEntry *e = it->second;
        for (unsigned int i = 0; i < e->size(); i++)
            if (m_bSlot[i] && (*e)[i] != 4)
                return false;
    }
    return true;
}

// FUNCTION: MULTIPLAYER 0x10004b60
CFileEntry::CFileEntry(unsigned int n, long state) : std::vector<int>(n, state)
{
    m_pfnPath = BuildPath;
}

// Reads <user path>/<name>, copies it to `path` if that differs, creates the file's slot table
// (all = per-player file: every slot expected; else: not needed) and queues the message.
// FUNCTION: MULTIPLAYER 0x10004b90
short CGSDownload::SendFile(char *name, char *path, bool all)
{
    char file[0x500];
    if (!name || strlen(name) > 0x100)
        return 1;
    if (!path || strlen(path) > 0x500)
        return 1;
    unsigned char old = GetDefaultIDManager()->SetCrtWorldAsLocalMachine();
    CFileMessage *msg = new CFileMessage(false);
    msg->m_bPerPlayer = all;
    SIDNet id = GetDefaultIDManager()->RegisterObject(this);
    msg->m_ID = id;
    GetDefaultIDManager()->SetCrtWorld(old);
    short r = msg->SetNames(name, path);
    if (r) {
        msg->m_bStatic = false;
        msg->DeleteMe();
        return r;
    }
    sprintf(file, "%s/%s", GetUserPath() ? GetUserPath() : "", msg->m_Name);
    char *data = ReadBinaryFile(file, (int *)&msg->m_n2C);
    msg->m_pData = data;
    if (strcmp(file, path) && data)
        WriteBinaryFile(msg->m_Path, data, msg->m_n2C, false);
    std::string key(msg->m_Name);
    CFileMap::iterator it = m_Files.find(key);
    if (it != m_Files.end()) {
        msg->m_bStatic = false;
        msg->DeleteMe();
        return 2;
    }
    CFileEntry *e = new CFileEntry(m_nSlots, all ? 1 : 4);
    std::pair<CFileMap::iterator, bool> ins = m_Files.insert(std::pair<std::string, CFileEntry *>(key, e));
    if (!ins.second) {
        msg->m_bStatic = false;
        msg->DeleteMe();
        return 100;
    }
    OnFile(msg);
    m_Pending.push_back(msg);
    return 0;
}

// Send = this player's copy of a per-player file; Load = a shared file (one copy for everyone);
// AddFile = expect a per-player file from every slot without sending one.
// FUNCTION: MULTIPLAYER 0x10004ea0
short CGSDownload::Send(char *name, PathBuilder fn)
{
    if (!fn)
        fn = BuildPath;
    int slot = m_pPlayers ? m_pPlayers->GetMySlot() : 0xff;
    SPlayerId *me = m_pPlayers ? m_pPlayers->FindPlayerBySlot(m_pPlayers->GetMySlot()) : 0;
    char *path = fn(name, me, slot);
    return SendFile(name, path, true);
}

// FUNCTION: MULTIPLAYER 0x10004f10
short CGSDownload::Load(char *file, char *name)
{
    char path[0x500];
    if (!name)
        name = file;
    sprintf(path, "%s/%s", GetUserPath() ? GetUserPath() : "", name);
    short r = SendFile(file, path, false);
    if (!r)
        return 100;
    return r;
}

// FUNCTION: MULTIPLAYER 0x10004f80
short CGSDownload::AddFile(char *name)
{
    if (!name || strlen(name) > 0x100)
        return 1;
    std::string key(name);
    CFileMap::iterator it = m_Files.find(key);
    if (it != m_Files.end())
        return 2;
    CFileEntry *e = new CFileEntry(m_nSlots, 1);
    std::pair<CFileMap::iterator, bool> r = m_Files.insert(std::pair<std::string, CFileEntry *>(key, e));
    if (!r.second)
        return 100;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100050a0
CGSDownload::~CGSDownload()
{
    for (CFileMap::iterator it = m_Files.begin(); it != m_Files.end(); ++it) {
        CFileEntry *e = it->second;
        if (e)
            delete e;
    }
    for (std::vector<CFileMessage *>::iterator p = m_Pending.begin(); p != m_Pending.end(); ++p)
        if (*p)
            delete *p;
}

// One slot per player present now; the manager is a network object registered in the host's world
// so that every machine's file messages can find it by the same id.
// FUNCTION: MULTIPLAYER 0x100051d0
CGSDownload::CGSDownload(IClientPlayers *players) : m_pPlayers(players)
{
    m_nSlots = m_pPlayers ? m_pPlayers->GetPlayerCount() : 1;
    m_nPlayers = m_nSlots;
    for (int i = 0; i < 8; i++)
        m_bSlot[i] = m_nSlots > i;
    if (GetDefaultIDManager()) {
        int world = 0;
        if (m_pPlayers)
            world = m_pPlayers->GetMasterSlot();
        unsigned char old = GetDefaultIDManager()->SetCrtWorld(world);
        SIDNet id = GetDefaultIDManager()->RegisterObject(this);
        m_ID = id;
        GetDefaultIDManager()->SetCrtWorld(old);
    }
}

// The download manager's factory (the master's NewGSConfig view calls it).
// FUNCTION: MULTIPLAYER 0x10005320
IGSDownload *CreateGSDownload(IClientPlayers *players)
{
    return new CGSDownload(players);
}

// FUNCTION: MULTIPLAYER 0x10002ee0
// TMPCreator<CFileMessage>::GetCreator
// FUNCTION: MULTIPLAYER 0x10002ef0
// TMPCreator<CFileMessage>::GetName
// FUNCTION: MULTIPLAYER 0x10002f90
// TMPMessage<0x1F5>::GetID
// FUNCTION: MULTIPLAYER 0x10002fa0
// TMPObject<0x1F6>::GetObjectType
// FUNCTION: MULTIPLAYER 0x10002fb0
// TMPObject<0x1F6>::GetID
// FUNCTION: MULTIPLAYER 0x10002fc0
// TMPMessage<0x1F5>::GetObjectType (ICF: also the creator's GetType)
// FUNCTION: MULTIPLAYER 0x10002fd0
// ??_GTMPMessage<0x1F5>
// FUNCTION: MULTIPLAYER 0x10003020
// ??_GTMPObject<0x1F6>
// FUNCTION: MULTIPLAYER 0x10003070
// ??_GTMPCreator<CFileMessage>
// FUNCTION: MULTIPLAYER 0x100031f0
// ??_GIGSDownload
// FUNCTION: MULTIPLAYER 0x100032c0
// CMPQueuedMessage::GetInterface
// FUNCTION: MULTIPLAYER 0x100032f0
// CMPQueuedMessage::GetPhysicalDest
// FUNCTION: MULTIPLAYER 0x10003380
// ??_GCMPQueuedMessage
// FUNCTION: MULTIPLAYER 0x100037a0
// TMPCreator<CFileMessage>::CreateObject
// FUNCTION: MULTIPLAYER 0x100039b0
// ??_GCFileMessage
// FUNCTION: MULTIPLAYER 0x100051b0
// CGSDownload::HandleMessage
// FUNCTION: MULTIPLAYER 0x10005300
// ??_GCGSDownload
// FUNCTION: MULTIPLAYER 0x1004d7c0
// dynamic initializer of CFileMessage::s_creator
// FUNCTION: MULTIPLAYER 0x1004dd70 (atexit destructor thunk of CFileMessage::s_creator)
// --- the STL instantiations of the client TU (header code; FITTED: the uses below stand for the
// parts of the file-transfer code that are not written yet) ---
typedef CFileMap CNameMap;
typedef std::vector<int> CIntVector;

void UseClientContainers(CNameMap *m, CIntVector *v, std::string const &k)
{
    (*m)[k] = 0;
    CNameMap::iterator it = m->find(k);
    if (it != m->end())
        m->erase(it);
    m->insert(CNameMap::value_type(k, 0));
    m->clear();
    v->push_back(1);
    v->insert(v->begin(), 3, 2);
    v->erase(v->begin());
    v->resize(4);
}

// FUNCTION: MULTIPLAYER 0x100030b0
// std::_Tree<map<string,int>>::_Max
// FUNCTION: MULTIPLAYER 0x100030d0
// _Tree::_Min
// FUNCTION: MULTIPLAYER 0x100030f0
// pair<const string,int> copy constructor
// FUNCTION: MULTIPLAYER 0x10003110
// std::fill<int *, int>
// FUNCTION: MULTIPLAYER 0x10003150
// ??_Glogic_error
// FUNCTION: MULTIPLAYER 0x100033a0
// _Tree::_Lbound
// FUNCTION: MULTIPLAYER 0x100033f0
// _Tree::_Lrotate
// FUNCTION: MULTIPLAYER 0x10003450
// _Tree::_Rrotate
// FUNCTION: MULTIPLAYER 0x100034b0
// logic_error copy constructor
// FUNCTION: MULTIPLAYER 0x100034e0
// ~logic_error
// FUNCTION: MULTIPLAYER 0x10003500
// length_error copy constructor
// FUNCTION: MULTIPLAYER 0x10003530
// _Tree::const_iterator::_Dec
// FUNCTION: MULTIPLAYER 0x10003590
// _Tree::const_iterator::_Inc
// FUNCTION: MULTIPLAYER 0x10003640
// std::_Copy_backward_opt<int *>
// FUNCTION: MULTIPLAYER 0x10003670
// vector<int>::_Xlen
// FUNCTION: MULTIPLAYER 0x100037d0
// _Tree::_Buynode (try/catch(...))
// FUNCTION: MULTIPLAYER 0x100038e0
// vector<int>::_Ucopy
// FUNCTION: MULTIPLAYER 0x10003a00
// _Tree::find
// FUNCTION: MULTIPLAYER 0x10003a90
// _Tree::_Insert
// FUNCTION: MULTIPLAYER 0x10003c20
// vector<int>::_Ufill
// FUNCTION: MULTIPLAYER 0x10003c50
// vector<int>::_Insert_n (try/catch(...))
// FUNCTION: MULTIPLAYER 0x100042a0
// _Tree::insert
// FUNCTION: MULTIPLAYER 0x10004380
// _Tree::erase(iterator)
// FUNCTION: MULTIPLAYER 0x10004620
// out_of_range copy constructor
// FUNCTION: MULTIPLAYER 0x10004650
// _Tree::_Erase
// FUNCTION: MULTIPLAYER 0x10003130
// adjustor thunk of ??_GTMPMessage<0x1F5> (IMessage)
// FUNCTION: MULTIPLAYER 0x10003300
// adjustor thunk of ??_GCMPQueuedMessage (IMessage)
// FUNCTION: MULTIPLAYER 0x10003790
// adjustor thunk of ??_GCFileMessage (IMessage)
// FUNCTION: MULTIPLAYER 0x100051c0
// adjustor thunk of ??_GCGSDownload (TMPObject<0x1F6>)
// FUNCTION: MULTIPLAYER 0x100035f0
// _Tree_nod::_Node constructor
// FUNCTION: MULTIPLAYER 0x10003910
// vector<int>::_Buy
// FUNCTION: MULTIPLAYER 0x10003a60
// vector<int>::_Tidy
// FUNCTION: MULTIPLAYER 0x10003ea0
// _Tree::_Buynode() (the head node; try/catch(...))
// FUNCTION: MULTIPLAYER 0x100046a0
// vector<int>::_Construct_n (try/catch(...))
// FUNCTION: MULTIPLAYER 0x10004a50
// vector<int>::push_back
// FUNCTION: MULTIPLAYER 0x10004aa0
// _Tree::erase(iterator, iterator)
// FUNCTION: MULTIPLAYER 0x10003140
// logic_error::what (add ecx,0xc; jmp [c_str]: the PCH's imported c_str, seventh pass)
