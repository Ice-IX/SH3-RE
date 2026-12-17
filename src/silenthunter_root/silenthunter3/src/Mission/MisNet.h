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
void __cdecl NetSwap64(unsigned __int64 v, unsigned char* out);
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
    static void operator delete(void* p) { EngFree(p); } static void operator delete(void *p, char const *, int) { EngFree(p); }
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
        NAME(bool owned); \
        virtual ~NAME() {} \
        virtual void Serialize(CMsgStream* s);

// The replicated mission objects are SimData's (SimData.h, through MissionBase.h): CUnit, CUnitGroup, CEvent,
// CRandomUnitGroup / CRandomUnitGroupInst; their net id is CMissObjID::m_ID.
// 0x6f: periodic logic update.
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
    void Init(SIDNet to, CRandomUnitGroup* group, CRandomUnitGroupInst* inst, int count);
};

// 0x71: remove a 3D instance.
class CRemove3DInstMsg : public TNetMessage<TMisNetMsg<0x71>, 7> {
    MISNET_MSG(CRemove3DInstMsg, 0x71, 7)
    SIDNet m_inst;                               // +28
    CEarthCoords m_pos;                          // +30
    union { int m_headingBits; float m_fHeading; };      // +50 the unit's CUnit::m_fHeading
    union { int m_speedBits; float m_fSpeed; };        // +54 its m_fSpeed
    int m_nWaypoint;                             // +58 its m_nCurWaypoint
    void Init(SIDNet to, CUnit* unit);
};

// 0x72-0x75, 0x78: messages carrying a single object id.
class CCreate3DInstMsg : public TNetMessage<TMisNetMsg<0x72>, 7> {
    MISNET_MSG(CCreate3DInstMsg, 0x72, 7)
    SIDNet m_obj;                                // +28
    void Init(SIDNet to, CUnit* unit);
};

class CDisbandGroupMsg : public TNetMessage<TMisNetMsg<0x73>, 7> {
    MISNET_MSG(CDisbandGroupMsg, 0x73, 7)
    SIDNet m_group;                              // +28
    void Init(SIDNet to, CUnitGroup* group);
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
    void Init(SIDNet to, CUnit* unit, int wp);
};

class CUnitDestroyedMsg : public TNetMessage<TMisNetMsg<0x77>, 7> {
    MISNET_MSG(CUnitDestroyedMsg, 0x77, 7)
    SIDNet m_unit;                               // +28
    SIDNet m_killer;                             // +2c
    int m_nCause;                                // +30
    int m_nTonnage;                              // +34
    void Init(SIDNet to, CUnit* unit, SIDNet killer, int cause, int tonnage);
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
    void Init(SIDNet to, CUnit* base, int planes, int type, CUnit* target, int side,
              CEarthCoords from, CEarthCoords dest);
};

// CMissLogicSaveMsg mirrors the mission logic CMisUnitsConfig (MisUnitsConfig.h; found through the net id manager).
#include "Logging.h"
typedef CLogbook CNetLogFile;                    // the four logs of the mission state are CLogbook (Logging.cpp; Clear 0x4b7a50, vftable 0x5237a4)


class CMissLogicSaveMsg : public TNetMessage<TMisNetMsg<0x7a>, 2> {
    MISNET_MSG(CMissLogicSaveMsg, 0x7a, 2)
    // In-class default constructor: inlined into CMisUnitsConfig::InstantSave (0x4c78e0),
    // while the creators call the out-of-line NAME(bool) one.
    CMissLogicSaveMsg() : Base(false) { m_Flags = 0; }
    // (CMisUnitsConfig's members of the same names; the ints are what Serialize writes)
    bool m_bObjectivesDone, m_bGridReached, m_bGridDone;   // +28
    union { int m_timeInGridBits; float m_fTimeInGrid; };   // +2c
    union { int m_logicTimerBits; float m_fLogicTimer; };   // +30
    int m_nRadioReportSteps;                     // +34
    double m_dMinSpawnRadius;                    // +38
    union {
        int m_reportInts[12];                    // +40 the twelve fields below as Serialize writes them
        struct {
            long m_nReportTime, m_nReportDate, m_nReports, m_nReportsAcked, m_nPatrolReports, m_nPatrolReportsAcked;
            long m_nPatrolTime, m_nPatrolDate;
            int m_nPatrolAnswer, m_unused_58;
            float m_fEnemyOdds, m_fFriendlyOdds;
        };
    };
    virtual bool OnSend(IMessenger* m);
    void Init(SIDNet to) { m_To = to; }
    virtual bool OnReceive(IMessenger* m);
};

class CUnitsReportTimeISMsg : public TNetMessage<TMisNetMsg<0x7b>, 2> {
    MISNET_MSG(CUnitsReportTimeISMsg, 0x7b, 2)
    CUnitsReportTimeISMsg() : Base(false) { m_Flags = 0; m_unit.machine = 0; }
    SIDNet m_unit;                               // +28
    double m_dReportTime;                        // +30
    virtual bool OnReceive(IMessenger* m);
    void Init(SIDNet to, SIDNet unit, double time) { m_To = to; m_unit = unit; m_dReportTime = time; }
};

class CEventsStateISMsg : public TNetMessage<TMisNetMsg<0x7c>, 2> {
    MISNET_MSG(CEventsStateISMsg, 0x7c, 2)
    CEventsStateISMsg() : Base(false) { m_Flags = 0; m_event.machine = 0; }
    SIDNet m_event;                              // +28
    bool m_bFired;                               // +2c the event's CEvent::m_bFired
    bool m_bDone;                                // +2d its m_bDone
    virtual bool OnReceive(IMessenger* m);
    void Init(SIDNet to, CEvent* ev);   // inline, below
};

class C3DUnitsDataMsg : public TNetMessage<TMisNetMsg<0x7d>, 2> {
    MISNET_MSG(C3DUnitsDataMsg, 0x7d, 2)
    C3DUnitsDataMsg() : Base(false) { m_Flags = 0; m_unit.machine = 0; }
    SIDNet m_unit;                               // +28
    int m_data;                                  // +2c
    virtual bool OnReceive(IMessenger* m);
    void Init(SIDNet to, SIDNet unit, int data) { m_To = to; m_unit = unit; m_data = data; }
};

inline void CEventsStateISMsg::Init(SIDNet to, CEvent* ev)
{
    m_To = to;
    m_event = ev->m_ID;
    m_bFired = ev->m_bFired;
    m_bDone = ev->m_bDone;
}

#endif // MISNET_H
