// MisNet.h -- network messages replicating mission logic between multiplayer peers.
//
// Every message is built in three layers:
//   TMisNetMsg<ID>            CMessage + the net id under which the message is registered (abstract: Serialize is pure)
//   TNetMessage<BASE, DEST>   generic "sendable" layer: role, physical destination and removal from the messenger queue on destruction
//   C...Msg                   the concrete message with its payload, Serialize and OnSend/OnReceive handlers
// One TObjectCreator per concrete message registers it with MessageNet (ids 0x6f-0x7d).
#ifndef MISNET_H
#define MISNET_H

#include "MissionBase.h"

using MsgNet::SIDNet;
using MsgNet::CMessage;
using MsgNet::CMsgStream;
using MsgNet::IBaseObject;
using MsgNet::IMessage;
using MsgNet::IMessenger;

// Big-endian store of a 64-bit value (the doubles' bit patterns, passed as unsigned __int64).
__declspec(noinline) void __cdecl NetSwap64(unsigned __int64 v, unsigned char* out);
#ifndef MISNET_ORDER   // FITTED opt-in (emission order only, codegen-recipes items 108-110): MisNet.cpp defines it as `x`
#define MISNET_ORDER(x)   // (the TNetMessage instances before the message classes, late calls in the default ctors);
#endif                    // every other includer gets nothing, i.e. the same tokens
#ifndef MISUNITS_ORDER   // FITTED opt-in (emission order only, pb35): MisUnits.cpp declares the TMisNetMsg<0x6f> operator delete and
#define MISUNITS_ORDER   // TNetMessage<TMisNetMsg<0x6f>, 7> destructor specialisations before CUpdateLogicMsg (it defines them);
#endif                   // every other includer gets nothing, i.e. the same tokens
// The MessageNet stream helpers (SH3/Pages/NetStream.h CNetStream; the SIDNet/int/byte ones were first instantiated by earlier objects) and the double/int& forms only this TU uses (the double ones are first instantiated here).
#include "../SH3/Pages/NetStream.h"
class CNetArchive : public CNetStream {
public:
    bool WriteDouble(double v)
    {
        if (error)
            return false;
        if (pos + 8 > size) {
            error = true;
            return false;
        }
        NetSwap64(*(unsigned __int64*)&v, buffer + pos);
        pos += 8;
        return true;
    }
    bool ReadDouble(double* v)
    {
        if (error)
            return false;
        if (pos + 8 > size) {
            error = true;
            return false;
        }
        NetSwap64(*(unsigned __int64*)(buffer + pos), (unsigned char*)v);
        pos += 8;
        return true;
    }
    void SerializeInt(int& v)
    {
        if (writing)
            WriteInt(v);
        else
            ReadInt(&v);
    }
    void SerializeFloat(float& v)
    {
        if (writing)
            WriteInt(*(unsigned int*)&v);
        else
            ReadInt(&v);
    }
    void SerializeDouble(double& v)
    {
        if (writing)
            WriteDouble(v);
        else
            ReadDouble(&v);
    }
};

template <unsigned short ID>
class TMisNetMsg : public CMessage {
public:
    SIDNet m_netID;                              // +24
    TMisNetMsg(bool owned) : CMessage(owned) {}
    static void operator delete(void* p) { EngFree(p); }
    virtual ~TMisNetMsg()
    {
        if (!m_netID.IsNil())
            MsgNet::GetDefaultIDManager()->ReleaseID(m_netID);
    }
    virtual unsigned short GetObjectType() { return ID; }
    virtual SIDNet& GetID() { return m_netID; }
    virtual void Serialize(CMsgStream* s) = 0;
};

template <class BASE, unsigned int DEST>
class TNetMessage : public BASE {
public:
    TNetMessage(bool owned) : BASE(owned) {}
    virtual ~TNetMessage()
    {
        if (this->m_bStatic && (this->m_Flags & 0x84))
            MsgNet::GetDefaultMessenger()->CancelMessage(this);
    }
    virtual void* GetInterface(unsigned int iid, unsigned short cls)
    {
        if (iid == 0xef92d140 && cls == 0)
            return static_cast<IMessage*>(this);
        return 0;
    }
    virtual unsigned short GetRole() { return 0; }
    virtual unsigned int GetPhysicalDest() { return DEST; }
};

#define MISNET_MSG(NAME, ID, DEST) \
    public: \
        typedef TNetMessage<TMisNetMsg<ID>, DEST> Base; \
        static const char* GetStaticName() { return #NAME; } \
        static MsgNet::TObjectCreator<NAME, ID> s_creator; \
        __declspec(noinline) NAME(bool owned); \
        virtual ~NAME() {} \
        virtual void Serialize(CMsgStream* s);

// Anything replicated by id: the id lives at +3c (units, groups, 3D instances).
struct SNetEntity {
    char _a[0x3c];
    SIDNet m_netID;                              // +3c
};

// A 3D instance record as seen by CRemove3DInstMsg::Init.
struct S3DInstance : public CEarthCoords {       // +00 position
    char _a[0x34 - 0x20];
    int m_nType;                                 // +34
    char _b[0x3c - 0x38];
    SIDNet m_netID;                              // +3c
    char _c[0x78 - 0x40];
    int m_nClass;                                // +78
    int m_nFlags;                                // +7c
};

struct SNetGroup {
    char _a[0x0c];
    SIDNet m_netID;                              // +0c
};
MISNET_ORDER(typedef char MN_TNet6f[sizeof(TNetMessage<TMisNetMsg<0x6f>, 7>)]; typedef char MN_TNet70[sizeof(TNetMessage<TMisNetMsg<0x70>, 7>)]; typedef char MN_TNet71[sizeof(TNetMessage<TMisNetMsg<0x71>, 7>)]; typedef char MN_TNet72[sizeof(TNetMessage<TMisNetMsg<0x72>, 7>)]; typedef char MN_TNet73[sizeof(TNetMessage<TMisNetMsg<0x73>, 7>)]; typedef char MN_TNet74[sizeof(TNetMessage<TMisNetMsg<0x74>, 7>)]; typedef char MN_TNet75[sizeof(TNetMessage<TMisNetMsg<0x75>, 7>)]; typedef char MN_TNet76[sizeof(TNetMessage<TMisNetMsg<0x76>, 7>)]; typedef char MN_TNet77[sizeof(TNetMessage<TMisNetMsg<0x77>, 7>)]; typedef char MN_TNet78[sizeof(TNetMessage<TMisNetMsg<0x78>, 7>)]; typedef char MN_TNet79[sizeof(TNetMessage<TMisNetMsg<0x79>, 7>)]; typedef char MN_TNet7a[sizeof(TNetMessage<TMisNetMsg<0x7a>, 2>)]; typedef char MN_TNet7b[sizeof(TNetMessage<TMisNetMsg<0x7b>, 2>)]; typedef char MN_TNet7c[sizeof(TNetMessage<TMisNetMsg<0x7c>, 2>)]; typedef char MN_TNet7d[sizeof(TNetMessage<TMisNetMsg<0x7d>, 2>)];)  // FITTED (no code): instantiated before the message classes and so before their creators (sh3.exe order of the TMisNetMsg / creator / TNetMessage vftables and of the ??_G blocks)
MISUNITS_ORDER   // 0x6f: periodic logic update.
class CUpdateLogicMsg : public TNetMessage<TMisNetMsg<0x6f>, 7> {
    MISNET_MSG(CUpdateLogicMsg, 0x6f, 7)
    int m_nTick;                                 // +28
};

// 0x70: instantiate a random group.
class CCreateRndGrpInstMsg : public TNetMessage<TMisNetMsg<0x70>, 7> {
    MISNET_MSG(CCreateRndGrpInstMsg, 0x70, 7)
    SIDNet m_group;                              // +28
    SIDNet m_inst;                               // +2c
    int m_count;                                 // +30
    void Init(SIDNet to, SNetEntity* group, SNetEntity* inst, int count);
};

// 0x71: remove a 3D instance.
class CRemove3DInstMsg : public TNetMessage<TMisNetMsg<0x71>, 7> {
    MISNET_MSG(CRemove3DInstMsg, 0x71, 7)
    SIDNet m_inst;                               // +28
    CEarthCoords m_pos;                          // +30
    int m_nClass;                                // +50
    int m_nFlags;                                // +54
    int m_nType;                                 // +58
    void Init(SIDNet to, S3DInstance* inst);
};

// 0x72-0x75, 0x78: messages carrying a single object id.
class CCreate3DInstMsg : public TNetMessage<TMisNetMsg<0x72>, 7> {
    MISNET_MSG(CCreate3DInstMsg, 0x72, 7)
    SIDNet m_obj;                                // +28
    void Init(SIDNet to, SNetEntity* obj);
};

class CDisbandGroupMsg : public TNetMessage<TMisNetMsg<0x73>, 7> {
    MISNET_MSG(CDisbandGroupMsg, 0x73, 7)
    SIDNet m_group;                              // +28
    void Init(SIDNet to, SNetGroup* group);
};

class CDetachFromGroupMsg : public TNetMessage<TMisNetMsg<0x74>, 7> {
    MISNET_MSG(CDetachFromGroupMsg, 0x74, 7)
    SIDNet m_unit;                               // +28
};

class CSetGroupLeaderMsg : public TNetMessage<TMisNetMsg<0x75>, 7> {
    MISNET_MSG(CSetGroupLeaderMsg, 0x75, 7)
    SIDNet m_unit;                               // +28
};

class CWPReachedMsg : public TNetMessage<TMisNetMsg<0x76>, 7> {
    MISNET_MSG(CWPReachedMsg, 0x76, 7)
    SIDNet m_unit;                               // +28
    int m_nWaypoint;                             // +2c
    void Init(SIDNet to, SNetEntity* unit, int wp);
};

class CUnitDestroyedMsg : public TNetMessage<TMisNetMsg<0x77>, 7> {
    MISNET_MSG(CUnitDestroyedMsg, 0x77, 7)
    SIDNet m_unit;                               // +28
    SIDNet m_killer;                             // +2c
    int m_nCause;                                // +30
    int m_nTonnage;                              // +34
    void Init(SIDNet to, SNetEntity* unit, SIDNet killer, int cause, int tonnage);
};

class CLocationReachedMsg : public TNetMessage<TMisNetMsg<0x78>, 7> {
    MISNET_MSG(CLocationReachedMsg, 0x78, 7)
    SIDNet m_unit;                               // +28
    void Init(SIDNet to, SIDNet unit);
};

class CCreateAirStrikeMsg : public TNetMessage<TMisNetMsg<0x79>, 7> {
    MISNET_MSG(CCreateAirStrikeMsg, 0x79, 7)
    SIDNet m_base;                               // +28
    int m_nPlanes;                               // +2c
    int m_nType;                                 // +30
    SIDNet m_target;                             // +34
    int m_nSide;                                 // +38
    CEarthCoords m_from;                         // +40
    CEarthCoords m_to;                           // +60
    void Init(SIDNet to, SNetEntity* base, int planes, int type, SNetEntity* target, int side,
              CEarthCoords from, CEarthCoords dest);
};

// The mission-logic object CMissLogicSaveMsg mirrors (found through the net id manager).
#include "Logging.h"
typedef CLogbook CNetLogFile;                    // the four logs of the mission state are CLogbook (Logging.cpp; Clear 0x4b7a50, vftable 0x5237a4)

struct SMissionLogicState {
    char _a[0x1c];
    int m_nDate;                                 // +1c
    int m_nTime;                                 // +20
    char _b[0x28 - 0x24];
    double m_dElapsed;                           // +28
    unsigned char m_state[3];                    // +30
    char _c[0x34 - 0x33];
    int m_counters[12];                          // +34
    int _r64;
    int m_nScore;                                // +68
    char _d[0x27b8 - 0x6c];
    CNetLogFile m_clg;                           // +27b8 .clg
    CNetLogFile m_rms;                           // +27c8 .rms
    CNetLogFile m_rmr;                           // +27d8 .rmr
    CNetLogFile m_crp;                           // +27e8 .crp
};

class CMissLogicSaveMsg : public TNetMessage<TMisNetMsg<0x7a>, 2> {
    MISNET_MSG(CMissLogicSaveMsg, 0x7a, 2)
    // In-class default constructor: inlined into CMisUnitsConfig::InstantSave (0x4c78e0),
    // while the creators call the out-of-line NAME(bool) one.
    CMissLogicSaveMsg() : Base(false) { m_Flags = 0; MISNET_ORDER(MN_L4();) }  // FITTED: MISNET_ORDER late call (emission order, item 109)
    unsigned char m_state[3];                    // +28
    int m_nScore;                                // +2c
    int m_nDate;                                 // +30
    int m_nTime;                                 // +34
    double m_dElapsed;                           // +38
    int m_counters[12];                          // +40
    virtual bool OnSend(IMessenger* m);
    void Init(SIDNet to) { m_To = to; }
    virtual bool OnReceive(IMessenger* m);
};

class CUnitsReportTimeISMsg : public TNetMessage<TMisNetMsg<0x7b>, 2> {
    MISNET_MSG(CUnitsReportTimeISMsg, 0x7b, 2)
    CUnitsReportTimeISMsg() : Base(false) { m_Flags = 0; m_unit.machine = 0; MISNET_ORDER(MN_L4();) }
    SIDNet m_unit;                               // +28
    double m_dReportTime;                        // +30
    virtual bool OnReceive(IMessenger* m);
    void Init(SIDNet to, SIDNet unit, double time) { m_To = to; m_unit = unit; m_dReportTime = time; }
};

class CEventsStateISMsg : public TNetMessage<TMisNetMsg<0x7c>, 2> {
    MISNET_MSG(CEventsStateISMsg, 0x7c, 2)
    CEventsStateISMsg() : Base(false) { m_Flags = 0; m_event.machine = 0; MISNET_ORDER(MN_L4();) }
    SIDNet m_event;                              // +28
    unsigned char m_bActive;                     // +2c
    unsigned char m_bDone;                       // +2d
    virtual bool OnReceive(IMessenger* m);
    void Init(SIDNet to, struct SNetEvent* ev);   // inline, below SNetEvent
};

class C3DUnitsDataMsg : public TNetMessage<TMisNetMsg<0x7d>, 2> {
    MISNET_MSG(C3DUnitsDataMsg, 0x7d, 2)
    C3DUnitsDataMsg() : Base(false) { m_Flags = 0; m_unit.machine = 0; MISNET_ORDER(MN_L4();) }
    SIDNet m_unit;                               // +28
    int m_data;                                  // +2c
    virtual bool OnReceive(IMessenger* m);
    void Init(SIDNet to, SIDNet unit, int data) { m_To = to; m_unit = unit; m_data = data; }
};

// A mission event as replicated by CEventsStateISMsg (SimData CEvent).
struct SNetEvent {
    char _a[0x0c];
    SIDNet m_netID;                              // +0c
    char _b[0x2c - 0x10];
    unsigned char m_bActive;                     // +2c
    unsigned char m_bDone;                       // +2d
};

inline void CEventsStateISMsg::Init(SIDNet to, SNetEvent* ev)
{
    m_To = to;
    m_event = ev->m_netID;
    m_bActive = ev->m_bActive;
    m_bDone = ev->m_bDone;
}

#endif // MISNET_H
