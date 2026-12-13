// Message.cpp - the exported interface base classes: IBaseObject, IMessage (default
// implementations), IMessenger/IObjectCreator ctor/dtor and CMessage.
// MessageNet.dll 0x10002cc0-0x100030a4 (plus the deferred deleting destructors).
//
// The second half is CMessenger, the message queue/dispatcher behind IMessenger (Messenger.h
// describes the flag bits and the wire format), and the IObjectCreator registry.  Image:
// MessageNet.dll.  Function order in this file follows the original object, not topic.
#include "StdAfx.h"
#include "../Stability/Stability.h"
#include "MessageNetImpl.h"
// Both change what a save contains (dist/communitypatches.ini says so at their keys); default off.
STAB_SWITCH(FixLargeMessages, 0)        // MP-20: a message bigger than a send stream goes out with an extended length
STAB_SWITCH(FixSaveWindowMessages, 0)   // MP-13: during an in-mission save only the save's own messages go to the .isf
namespace MsgNet {

// FUNCTION: MESSAGENET 0x10002cc0
SIDNet::SIDNet(unsigned short id_, unsigned char machine_)
{
    id = id_;
    machine = machine_;
}

// FUNCTION: MESSAGENET 0x10002ce0
IBaseObject::~IBaseObject()
{
}

// FUNCTION: MESSAGENET 0x10002cf0
IBaseObject::IBaseObject()
{
}

// FUNCTION: MESSAGENET 0x10002d60
IMessage::~IMessage()
{
}

// FUNCTION: MESSAGENET 0x10002d70
unsigned short IMessage::GetRole()
{
    return 0;
}

// FUNCTION: MESSAGENET 0x10002e70
unsigned int IMessage::GetPhysicalDest()
{
    return 0;
}

// FUNCTION: MESSAGENET 0x10002d80
bool IMessage::OnEnterInQueue(IMessenger *messenger)
{
    return true;
}

// FUNCTION: MESSAGENET 0x10003090
bool IMessage::OnSend(IMessenger *messenger)
{
    return false;
}

// FUNCTION: MESSAGENET 0x10003090
bool IMessage::OnReceive(IMessenger *messenger)
{
    return false;
}

// FUNCTION: MESSAGENET 0x10002d90
SIDNet IMessage::Get_To()
{
    return SIDNet(0xFFFF, 0xFF);
}

// FUNCTION: MESSAGENET 0x10002d90
SIDNet IMessage::Get_From()
{
    return SIDNet(0xFFFF, 0xFF);
}

// FUNCTION: MESSAGENET 0x10002da0
unsigned char IMessage::Get_ToMacID()
{
    return 0xFF;
}

// FUNCTION: MESSAGENET 0x10002db0
float IMessage::Get_DispatchRate()
{
    return 0.0f;
}

// FUNCTION: MESSAGENET 0x10002db0
float IMessage::Get_TimePosted()
{
    return 0.0f;
}

// FUNCTION: MESSAGENET 0x10002db0
float IMessage::Get_TimeToDispatch()
{
    return 0.0f;
}

// FUNCTION: MESSAGENET 0x10002dc0
void IMessage::Set_To(SIDNet to)
{
}

// FUNCTION: MESSAGENET 0x10002dc0
void IMessage::Set_From(SIDNet from)
{
}

// FUNCTION: MESSAGENET 0x10002dc0
void IMessage::Set_ToMacID(unsigned char mac)
{
}

// FUNCTION: MESSAGENET 0x10002dc0
void IMessage::Set_DispatchRate(float rate)
{
}

// FUNCTION: MESSAGENET 0x10002dc0
void IMessage::Set_TimePosted(float t)
{
}

// FUNCTION: MESSAGENET 0x10002dc0
void IMessage::Set_TimeToDispatch(float t)
{
}

// FUNCTION: MESSAGENET 0x10002dc0
void ISaveLoad::ConfigObject(unsigned int cfg)
{
}

// FUNCTION: MESSAGENET 0x10002dd0
IMessage::IMessage()
{
}

// FUNCTION: MESSAGENET 0x10002e40
IMessenger::IMessenger()
{
}

// FUNCTION: MESSAGENET 0x10002e50
IMessenger::~IMessenger()
{
}

// FUNCTION: MESSAGENET 0x10002e60
IObjectCreator::~IObjectCreator()
{
}

// FUNCTION: MESSAGENET 0x10002e70
char const *IObjectCreator::GetName()
{
    return 0;
}

// FUNCTION: MESSAGENET 0x10002e80
CMessage::CMessage(bool bStatic)
    : m_bStatic(bStatic), m_To(0xFFFF, 0xFF), m_From(0xFFFF, 0xFF), m_ToMacID(0xFF),
      m_DispatchRate(0.0f), m_TimePosted(0.0f), m_TimeToDispatch(0.0f), m_Flags(0), m_OrgFlags(0)
{
}

// Called by the messenger once a message is done with.  Static messages (bStatic: objects the
// owner keeps and reuses, not heap copies) and messages still queued (flag 0x80) survive.
// FUNCTION: MESSAGENET 0x10002ed0
void CMessage::DeleteMe()
{
    if (!m_bStatic && !(m_Flags & 0x80))
        delete this;
}

// FUNCTION: MESSAGENET 0x10002ef0
SIDNet CMessage::Get_To()
{
    return m_To;
}

// FUNCTION: MESSAGENET 0x10002f00
void CMessage::Set_To(SIDNet to)
{
    // member by member: SIDNet::operator= (in-class inline in the DLL) is then not used in
    // this TU, so only StdAfx.obj emits it (0x10005ac0), as in the original
    m_To.id = to.id;
    m_To.machine = to.machine;
}

// FUNCTION: MESSAGENET 0x10002f20
SIDNet CMessage::Get_From()
{
    return m_From;
}

// FUNCTION: MESSAGENET 0x10002f30
void CMessage::Set_From(SIDNet from)
{
    m_From.id = from.id;
    m_From.machine = from.machine;
}

// FUNCTION: MESSAGENET 0x10002f50
unsigned char CMessage::Get_ToMacID()
{
    return m_ToMacID;
}

// FUNCTION: MESSAGENET 0x10002f60
void CMessage::Set_ToMacID(unsigned char mac)
{
    m_ToMacID = mac;
}

// FUNCTION: MESSAGENET 0x10002f70
float CMessage::Get_DispatchRate()
{
    return m_DispatchRate;
}

// FUNCTION: MESSAGENET 0x10002f80
void CMessage::Set_DispatchRate(float rate)
{
    m_DispatchRate = rate;
}

// FUNCTION: MESSAGENET 0x10002f90
float CMessage::Get_TimePosted()
{
    return m_TimePosted;
}

// FUNCTION: MESSAGENET 0x10002fa0
void CMessage::Set_TimePosted(float t)
{
    m_TimePosted = t;
}

// FUNCTION: MESSAGENET 0x10002fb0
float CMessage::Get_TimeToDispatch()
{
    return m_TimeToDispatch;
}

// FUNCTION: MESSAGENET 0x10002fc0
void CMessage::Set_TimeToDispatch(float t)
{
    m_TimeToDispatch = t;
}

// FUNCTION: MESSAGENET 0x10002fd0
unsigned short CMessage::CheckFlags(unsigned short mask)
{
    return m_Flags & mask;
}

// FUNCTION: MESSAGENET 0x10002fe0
unsigned short CMessage::SetFlags(unsigned short mask)
{
    m_Flags |= mask;
    return m_Flags;
}

// FUNCTION: MESSAGENET 0x10002ff0
unsigned short CMessage::GetAllFlags()
{
    return m_Flags;
}

// FUNCTION: MESSAGENET 0x10003000
unsigned short CMessage::ResetFlags(unsigned short mask)
{
    m_Flags &= mask;
    return m_Flags;
}

// FUNCTION: MESSAGENET 0x10003010
void CMessage::SetOrgFlags(unsigned short flags)
{
    m_OrgFlags = flags;
}

// FUNCTION: MESSAGENET 0x10003020
unsigned short CMessage::GetOrgFlags()
{
    return m_OrgFlags;
}

// FUNCTION: MESSAGENET 0x10003030
CMessage::~CMessage()
{
}

// 0xEF92D140 is the interface ID of IMessage: the messenger asks a freshly created or looked-up
// network object for it to get the message view (Update).
// FUNCTION: MESSAGENET 0x10003050
void *CMessage::GetInterface(unsigned int iid, unsigned short role)
{
    if (iid == 0xEF92D140 && role == GetRole())
        return static_cast<IMessage *>(this);
    return 0;
}

// The nil ID returned by GetID (a plain initialised .data object: 0x1000a0a0).
static unsigned char s_nilID[4] = { 0xFF, 0xFF, 0xFF, 0x00 };

// FUNCTION: MESSAGENET 0x10003080
SIDNet &CMessage::GetID()
{
    return *(SIDNet *)s_nilID;
}

// FUNCTION: MESSAGENET 0x10003090
bool CMessage::HandleMessage(IBaseObject *sender)
{
    return false;
}

// FUNCTION: MESSAGENET 0x100030a0
IBaseObject *CMessage::GetOwner()
{
    return this;
}

// ---------------------------------------------------------------------------- CMessenger

} // namespace MsgNet

#include "Messenger.h"
#include "MsgLog.h"     // [Debug] MessageLog (stage 3a WP8)

namespace MsgNet {

// FUNCTION: MESSAGENET 0x100030b0
float CMessenger::GetTime()
{
    if (!m_transport)
        return 0.0f;
    return m_transport->GetTime();
}

// FUNCTION: MESSAGENET 0x100030d0
IIDManager *CMessenger::SetIDManager(IIDManager *idManager)
{
    IIDManager *old = m_idManager;
    m_idManager = idManager;
    Reset();
    return old;
}

// FUNCTION: MESSAGENET 0x100030f0
IIDManager *CMessenger::GetIDManager()
{
    return m_idManager;
}

// FUNCTION: MESSAGENET 0x10003100
void CMessenger::SetTransport(INetTransport *transport)
{
    m_transport = transport;
}

// FUNCTION: MESSAGENET 0x10003110
INetTransport *CMessenger::GetTransport()
{
    return m_transport;
}

// FUNCTION: MESSAGENET 0x10003120
void CMessenger::SetMaxQueue(unsigned int max)
{
    m_maxQueue = max;
}

// FUNCTION: MESSAGENET 0x10003130
void CMessenger::SetEnabled(bool enabled)
{
    m_enabled = enabled;
}

// FUNCTION: MESSAGENET 0x10003140
SNetStats CMessenger::GetSendStats(bool keep)
{
    SNetStats s = m_sendStats;
    if (!keep) {
        m_sendStats.count = 0;
        m_sendStats.bytes = 0;
    }
    return s;
}

// FUNCTION: MESSAGENET 0x10003170
SNetStats CMessenger::GetRecvStats(bool keep)
{
    SNetStats s = m_recvStats;
    if (!keep) {
        m_recvStats.count = 0;
        m_recvStats.bytes = 0;
    }
    return s;
}

// End of Update: hand every write stream that holds more than its leading machine byte to the
// transport.  Streams 0..machines-1 are the reliable ones, the rest the unreliable ones.
// FUNCTION: MESSAGENET 0x100031a0
void CMessenger::Flush()
{
    m_idManager->GetLocalMachine();
    unsigned char count = m_numMachines * 2;
    for (unsigned char i = 0; i < count; i++) {
        CNetStream *s = m_streams[i];
        unsigned int len = s->m_pos;
        if (len > 1)
            m_transport->SendNetChunk(s->m_buf, len, i < m_numMachines, 0xFF);
    }
}

// FUNCTION: MESSAGENET 0x10003220
void IMessenger::ReleaseMessenger(IMessenger *m)
{
    delete m;
}

// Bits 10-13 of a 16-bit message header word: the physical destination (IMessage::GetPhysicalDest)
// that Send packs into the wire header.
// FUNCTION: MESSAGENET 0x10003230
unsigned short GetMessageDest(unsigned short flags)
{
    return (flags >> 10) & 0xF;
}

// FUNCTION: MESSAGENET 0x10003240
IMessenger *ChangeDefaultMessenger(IMessenger *m)
{
    IMessenger *old = g_defMessenger.m_p;
    g_defMessenger.m_p = m;
    return old;
}

} // namespace MsgNet


namespace MsgNet {

// FUNCTION: MESSAGENET 0x10003630
void CMessenger::FreeBuffers()
{
    for (unsigned char i = 0; i < m_numMachines * 2; i++) {
        delete m_buffers[i];
        delete m_streams[i];
    }
    if (m_buffers)
        delete[] m_buffers;
    if (m_streams)
        delete[] m_streams;
    m_numMachines = 0;
}

// Start of a send pass: rewind every write stream and write its machine number as the first
// byte (stream i and i + machines both belong to machine i).
// FUNCTION: MESSAGENET 0x100036a0
void CMessenger::BeginBuffers()
{
    for (unsigned char i = 0; i < m_numMachines * 2; i++) {
        unsigned char machine = i - (i < m_numMachines ? 0 : m_numMachines);
        CNetStream *s = m_streams[i];
        s->m_pos = 0;
        s->m_writing = true;
        s->m_error = false;
        s->m_nest = 0;
        m_streams[i]->Serialize(machine);
    }
}

// MP-20 (stage 2, a diagnostic): messages Send dropped because they did not fit even an empty stream,
// the last one's object type (or id, for an addressed message) and how far it got (bytes written when
// the stream ran out).  Read through GetStat 3..5; Multiplayer.act logs them (MPStability.log).
static unsigned int s_stabDropped, s_stabDropType, s_stabDropSize;
// A2-MP-09: messages Send wrote, once per message (m_sendStats counts send passes: a message with flag 0x800 makes
// two); GetStat 6, for Multiplayer's MP-13 diagnostic.
static unsigned int s_stabSentMsgs;

// MP-20 (FixLargeMessages): the wire header keeps a message's length in 10 bits and a send stream holds at most
// 0x3FE bytes of messages, so the length field 0x3FF never occurs in the original format.  It is used as an
// escape: header (length field 0x3FF, destination and addressing bits as usual), then a 16-bit length of the
// whole message (header words included), then the message as usual.  Such a message is sent as a packet of its
// own, at most kStabLargeMax bytes (the replay mux copies a packet into 0x1000-byte streams; a network packet is
// at most 0x1000 bytes with its own header), and always on the reliable stream (A2-MP-03): GameService carries an
// unreliable packet as a UDP datagram through the server, whose receive buffer is 0x400 bytes (GameServer.cpp,
// RecvFrom(m_UdpBuf, 0x400)), so an unreliable large message (always above 0x3FF bytes) never arrived.  Only the
// network delivery changes: the save log (the replay mux) does not record the reliable bit.  The readers (Update
// below, Multiplayer's CReplayMux::Write) understand the escape whenever [Stability] Enabled=1; an original
// MessageNet or Multiplayer does not: a save or a session that contains such a message cannot be read by them.
static const unsigned int kStabLargeMax = 0xE00;
static bool StabSendLarge(INetTransport *tr, IMessage *msg, IBaseObject *owner, unsigned short kind,
                          unsigned char dest, bool reliable, SNetStats &stats)
{
    static unsigned char s_buf[kStabLargeMax];
    CNetStream s;
    s.Init(s_buf, sizeof s_buf, true);
    s.Serialize(dest);
    s.Begin();
    unsigned int start = s.m_pos;
    unsigned short header = 0, ext = 0;
    s.Serialize(header);
    s.Serialize(ext);
    if (kind == 0) {
        unsigned short type = owner->GetObjectType();
        s.Serialize(type);
    } else {
        SIDNet id = owner->GetID();
        s.Serialize(id.id);
        if (kind == 0xC)
            s.Serialize(id.machine);
    }
    msg->Serialize((CMsgStream *)&s);
    unsigned int end = s.m_pos;
    bool ok = !s.m_error;
    s.End();
    if (!ok)
        return false;
    header = (unsigned short)(((msg->GetPhysicalDest() | (kind << 2)) << 10) | 0x3FF);
    ext = (unsigned short)(end - start);
    s.m_pos = start;
    s.Serialize(header);
    s.Serialize(ext);
    s.m_pos = end;
    if (MsgLogOn())     // [Debug] MessageLog
        MsgLogSend(s_buf + start, end - start, owner->GetObjectType(), dest, true, true);
    tr->SendNetChunk(s_buf, end, true, 0xFF);   // A2-MP-03: reliable whatever the message's flag 0x100 (see above)
    (void)reliable;
    stats.count++;
    stats.bytes += end - start;
    return true;
}

// MP-13 (FixSaveWindowMessages): CPageModeC::Load (Multiplayer.act) switches the save writer to the save's .isf,
// lets every object post its InstantSave messages and sends them with Update.  Anything else sent in that window
// would land in the .isf instead of the running log.  While the window is open (GetStat 0x1301 opens it,
// 0x1300 closes it; an original MessageNet answers 0 to both): a remote message posted from inside Update (a
// handler's reaction to a delivered message) is held back and queued when the window closes, and the network is
// not read (incoming packets would be logged to the .isf too); both then go to the running log with the next
// Update, at the same game time (the clock does not move during a save).
static CMessenger *s_stabWindow;
static CMessageQueue s_stabHeld;
static inline bool StabInSaveWindow(CMessenger *m) { return s_stabWindow == m; }

// Queue statistics for the game's network monitor: 0 = messages queued now, 1/2 = queue length
// before/after the last Update's dispatch pass (3..5: the MP-20 counters, with the fixes on).
// FUNCTION: MESSAGENET 0x10003740
unsigned int CMessenger::GetStat(int which)
{
    switch (which) {
    case 0:
        return m_queue.size();
    case 1:
        return m_queuedBefore;
    case 2:
        return m_queuedAfter;
    }
    if (StabOn()) {     // MP-20 (stage 2): the oversized-message counters of Send (s_stabDrop*, below); an original
        switch (which) {    // MessageNet answers 0 here, as it does for any other value
        case 3:
            return s_stabDropped;
        case 4:
            return s_stabDropType;
        case 5:
            return s_stabDropSize;
        case 6:
            return s_stabSentMsgs;      // A2-MP-09
        case 0x1301:    // MP-13: open the save window (1: done; 0: switch off, the original behaviour)
            if (!STAB_FIX(FixSaveWindowMessages))
                return 0;
            s_stabWindow = this;
            return 1;
        case 0x1300:    // MP-13: close it; the held messages join the queue in posting order (returns their number)
            if (s_stabWindow != this)
                return 0;
            s_stabWindow = 0;
            {
                unsigned int n = s_stabHeld.size();
                m_queue.splice(m_queue.end(), s_stabHeld);
                return n;
            }
        }
    }
    return 0;
}

// Serialise one message into the write stream of its destination machine (reliable or not,
// flag 0x100).  The header word is written first as a placeholder and patched once the body's
// length is known.  If the message does not fit, the stream is rolled back, sent as it is and
// restarted, and the message is written again into the empty stream (the loop's second pass);
// flag 0x800 forces the same flush after a successful write (the flag is cleared and, as the
// code stands, the message is then written once more into the fresh stream).
// FUNCTION: MESSAGENET 0x10003770
void CMessenger::Send(IMessage *msg)
{
    if (!m_idManager)
        return;
    IBaseObject *owner = msg->GetOwner();
    if (!owner)
        return;
    bool broadcast = msg->CheckFlags(3) == 3;
    bool known = msg->Get_ToMacID() < m_numMachines;
    if (broadcast && !known)
        return;
    unsigned char dest = msg->Get_To().machine;
    if (dest == 0xFF) {
        dest = m_idManager->GetLocalMachine();
        if (dest >= m_numMachines)
            dest = 0;
    }
    STAB_RET(dest >= m_numMachines) bool reliable = msg->CheckFlags(0x100) != 0;     // MP-17: no stream for that machine, drop the message
    CNetStream *s = m_streams[dest + (!reliable ? m_numMachines : 0)];
    bool stabCounted = false;       // A2-MP-09: this message is in s_stabSentMsgs
    for (bool first = true; ; first = false) {
        bool sent = false;
        s->Begin();
        unsigned int start = s->m_pos;
        unsigned short header = 0;
        s->Serialize(header);
        unsigned short kind = msg->CheckFlags(0xC);
        if (kind == 0) {
            unsigned short type = owner->GetObjectType();
            s->Serialize(type);
        } else {
            SIDNet id = owner->GetID();
            s->Serialize(id.id);
            if (kind == 0xC)
                s->Serialize(id.machine);
        }
        msg->Serialize((CMsgStream *)s);
        unsigned int end = s->m_pos;
        if (s->m_error) {
            s->End();
            if (first)
                goto flush;
            if (STAB_FIX(FixLargeMessages) && StabSendLarge(m_transport, msg, owner, kind, dest, reliable, m_sendStats)) {
                msg->ResetFlags(0xF7FF);    // MP-20: sent as a packet of its own (with 0x800 the original would loop once more)
                if (!stabCounted)
                    s_stabSentMsgs++;       // A2-MP-09
                return;
            }
            STAB_DO(s_stabDropped++; s_stabDropType = kind == 0 ? owner->GetObjectType() : owner->GetID().id; s_stabDropSize = end - start)    // MP-20: count the silent drop
        } else {
            header = (unsigned short)(((msg->GetPhysicalDest() | (kind << 2)) << 10) | (end - start));
            s->m_pos = start;
            s->Serialize(header);
            s->m_pos = end;
            sent = true;
            if (MsgLogOn())     // [Debug] MessageLog
                MsgLogSend(s->m_buf + start, end - start, owner->GetObjectType(), dest, reliable, false);
        }
        s->End();
        if (sent) {
            m_sendStats.count++;
            m_sendStats.bytes += end - start;
            if (!stabCounted) {     // A2-MP-09
                stabCounted = true;
                s_stabSentMsgs++;
            }
        }
        if (!msg->CheckFlags(0x800))
            return;
        msg->ResetFlags(0xF7FF);
    flush:
        m_transport->SendNetChunk(s->m_buf, s->m_pos, reliable, 0xFF);
        s->m_pos = 0;
        s->m_writing = true;
        s->m_error = false;
        s->m_nest = 0;
        s->Serialize(dest);
    }
}

static inline bool IsNilID(SIDNet const &id);   // defined at the end of the file

// Local delivery of a due message: OnReceive may consume it; a message without a target ID goes
// to every handler registered for its object type, otherwise to the object with that ID.
// FUNCTION: MESSAGENET 0x100039e0
void CMessenger::Deliver(IMessage *msg)
{
    IBaseObject *owner = msg->GetOwner();
    if (!owner)
        return;
    SIDNet to = msg->Get_To();
    if (MsgLogOn())     // [Debug] MessageLog
        MsgLogDeliver(owner->GetObjectType(), to);
    if (msg->OnReceive(this))
        return;
    if (IsNilID(to)) {
        DispatchToHandlers(msg);
        return;
    }
    IBaseObject *target = m_idManager->FindObject(to);
    if (target)
        target->HandleMessage(owner);
}

// Message.obj's plain (non-COMDAT) .rdata, linked ahead of its vftables: 0.0f at 0x100071ec
// (no code reference) and Dequeue's 1e-4f at 0x100071f0.  A literal 0.0001f would be the
// __real@38d1b717 COMDAT after the list<T> string instead (8 bytes short there and every
// .rdata/.edata RVA after it 8..16 off; docs/messagenet.md "Fifth pass").  Names invented.
extern const float s_zero = 0.0f;
static const float s_eps = 0.0001f;

// After dispatch: a repeating message (0x400) gets its original destination bits back and is
// rescheduled to the next multiple of its period 1/rate (the 1e-4 nudge presumably keeps a
// message that fell exactly on a period boundary from being due again at once); any other message leaves the
// queue and is released.
// FUNCTION: MESSAGENET 0x10003e60
CMessageQueue::iterator CMessenger::Dequeue(CMessageQueue::iterator it)
{
    IMessage *msg = *it;
    if (msg->CheckFlags(0x400)) {
        msg->ResetFlags(0xFFFC);
        msg->SetFlags(msg->GetOrgFlags() & 3);
        float now = m_transport->GetTime();
        msg->Set_TimePosted(now);
        float wait = 0.0f;
        float rate = msg->Get_DispatchRate();
        if (rate > 0.0f) {
            float period = 1.0f / rate;
            wait = period - (float)fmod(now + s_eps, period);
        }
        msg->Set_TimeToDispatch(wait + now);
        return ++it;
    }
    it = m_queue.erase(it);
    msg->ResetFlags(0xFF7F);
    msg->DeleteMe();
    return it;
}

// Remove a queued message (clears its repeat bit first, so Dequeue really drops it).
// FUNCTION: MESSAGENET 0x10003f70
bool CMessenger::CancelMessage(IMessage *msg)
{
    if (!msg->CheckFlags(0x80))
        return false;
    for (CMessageQueue::iterator it = m_queue.begin(); it != m_queue.end(); ++it)
        if (msg == *it) {
            msg->ResetFlags(0xFBFF);
            Dequeue(it);
            return true;
        }
    if (StabInSaveWindow(this))     // MP-13: a message held back during the save window
        for (CMessageQueue::iterator it = s_stabHeld.begin(); it != s_stabHeld.end(); ++it)
            if (msg == *it) {
                s_stabHeld.erase(it);
                msg->ResetFlags(0xFF7F);
                msg->DeleteMe();
                return true;
            }
    return false;
}

// Broadcast: every object registered with AddHandler for the message's object type gets
// HandleMessage(message object).
// FUNCTION: MESSAGENET 0x10004380
void CMessenger::DispatchToHandlers(IMessage *msg)
{
    if (!m_transport || !m_idManager)
        return;
    IBaseObject *owner = msg->GetOwner();
    if (!owner)
        return;
    CHandlerMap::iterator it = m_handlers.find(owner->GetObjectType());
    if (it == m_handlers.end())
        return;
    for (CHandlerList::iterator h = it->second.begin(); h != it->second.end(); ++h)
        (*h)->HandleMessage(owner);
}

// The creator registry maps a 16-bit object type to its factory.  The network receive path uses
// it to rebuild a message of a given type on the remote machine (Update, addressing kind 0).
// FUNCTION: MESSAGENET 0x100043f0
IBaseObject *IObjectCreator::Create(unsigned short type)
{
    CCreatorMap::iterator it = g_creators.find(type);
    if (it != g_creators.end())
        return it->second->CreateObject();
    return 0;
}

// Note: does not erase the map entry; it only calls the creator's slot 3 (empty in
// TObjectCreator).
// FUNCTION: MESSAGENET 0x10004420
bool IObjectCreator::UnRegister(unsigned short type)
{
    CCreatorMap::iterator it = g_creators.find(type);
    if (it != g_creators.end()) {
        it->second->vf03();
        return true;
    }
    return false;
}

// FUNCTION: MESSAGENET 0x10004450
IObjectCreator *IObjectCreator::GetCreator(unsigned short type)
{
    CCreatorMap::iterator it = g_creators.find(type);
    if (it != g_creators.end())
        return it->second;
    return 0;
}

// The per-frame pump.  Phase 1: read every incoming packet from the transport and turn each
// message in it back into an object (created by type, or looked up by ID), deserialise its body,
// then deliver it at once if due or queue it.  Phase 2: walk the queue; due messages are sent to
// the network and/or delivered locally according to their destination class, messages not yet
// due but flagged "send ahead" go out early.  Phase 3: flush the write streams.  Returns the
// number of messages left in the queue (-1 without transport or ID manager).
// FUNCTION: MESSAGENET 0x100045a0
// Size and block layout match (messagenet.md, fourth pass): `header` is an unsigned short
// (widened dword loads/stores, 0xFFFF kept in edi), msg = 0 with nested ifs and one
// `if (msg) ... else skip` (with gotos the push_back/skip blocks are not moved out of line),
// `<=` compares, id/header declared before in.Init.  Left: loop 2 keeps `it` in ebp (spilled)
// and dest in edi; the original has it in edi and spills dest.
int CMessenger::Update()
{
    if (!m_transport || !m_idManager)
        return -1;
    STAB_RETV(m_bStabInUpdate, (int)m_queue.size()) STAB_DO(m_bStabInUpdate = true) m_idManager->GetCrtWorld();    // MP-19: no nested Update (A2-MP-11: a member of its own, no longer bit 7 of m_enabled)
    float now = m_transport->GetTime();
    if (MsgLogOn())     // [Debug] MessageLog: the time of this Update's lines
        s_msgLogNow = now;
    void *buf = 0;
    unsigned int size = 0;
    CNetStream in;
    unsigned char machine;
    if (!StabInSaveWindow(this))    // MP-13: no network reads during the save window (they would be logged to the .isf)
        m_transport->GetChunk(&buf, &size, &machine);
    while (buf && size > 0) {
        if (STAB_SEL(true, m_queue.size() < m_maxQueue)) {    // MP-18: a received packet is always parsed (the limit stays on Post); not receiving would stall the load fast-forward (Sync) instead
            SIDNet id(0xFFFF, 0xFF);
            unsigned short header = 0;
            in.Init(buf, size, false);
            SIDNet from(0xFFFF, 0xFF);
            in.Serialize(from.machine);
            id.machine = from.machine;
            while (in.m_pos < size) {
                unsigned int start = in.m_pos;
                in.Serialize(header);
                unsigned short kind = (unsigned short)((header >> 12) & 0xC);
                header &= 0x3FF;
                if (header == 0x3FF && StabOn()) {  // MP-20: the extended length (never a 10-bit length: see StabSendLarge)
                    in.Serialize(header);
                    if (in.m_error || header < 4 || header > size - start)   // a damaged packet: drop its rest (A2-MP-14: also a length past the packet, as the replay mux)
                        break;
                }
                id.id = 0xFFFF;
                IMessage *msg = 0;
                if (kind == 0) {
                    unsigned short type;
                    in.Serialize(type);
                    IBaseObject *obj = IObjectCreator::Create(type);
                    if (obj) {
                        msg = (IMessage *)obj->GetInterface(0xEF92D140, 0);
                        if (msg)
                            msg->Set_To(from);
                    }
                } else {
                    in.Serialize(id.id);
                    if (id.id != 0xFFFF) {
                        if (kind == 0xC)
                            in.Serialize(id.machine);
                        IBaseObject *obj = m_idManager->FindObject(id);
                        if (obj) {
                            msg = (IMessage *)obj->GetInterface(0xEF92D140, 0);
                            if (msg)
                                msg->Set_To(SIDNet(0xFFFF, id.machine));
                        }
                    }
                }
                if (msg) {
                    msg->Set_From(from);
                    in.m_length = header;
                    msg->Serialize((CMsgStream *)&in);
                    in.m_length = 0;
                    if (start + header != in.m_pos)
                        in.m_pos = start + header;
                    if (MsgLogOn())     // [Debug] MessageLog
                        MsgLogRecv(buf, size, start, in.m_pos, MsgLogType(msg), from.machine, true);
                    m_recvStats.count++;
                    m_recvStats.bytes += in.m_pos - start;
                    if (!msg->CheckFlags(0x80)) {
                        msg->OnEnterInQueue(this);
                        if (msg->Get_TimeToDispatch() <= now) {
                            Deliver(msg);
                            msg->DeleteMe();
                        } else {
                            msg->ResetFlags(0xFFFC);
                            msg->SetFlags(0x82);
                            m_queue.push_back(msg);
                        }
                    }
                } else {
                    in.m_pos = start + header;
                    if (MsgLogOn())     // [Debug] MessageLog
                        MsgLogRecv(buf, size, start, in.m_pos, 0xFFFF, from.machine, false);
                }
            }
        }
        m_transport->GetChunk(&buf, &size, &machine);
    }
    BeginBuffers();
    m_queuedBefore = m_queue.size();
    for (CMessageQueue::iterator it = m_queue.begin(); it != m_queue.end();) {
        IMessage *msg = *it;
        bool due = msg->Get_TimeToDispatch() <= now;
        unsigned short dest = msg->CheckFlags(3);
        bool remote = dest == 0 || dest == 1 || dest == 3;
        if (!due) {
            if (remote && msg->CheckFlags(0x200)) {
                msg->OnSend(this);
                Send(msg);
                if (msg->CheckFlags(3) == 1) {
                    msg->ResetFlags(0xFFFC);
                    msg->SetFlags(2);
                } else {
                    it = Dequeue(it);
                    continue;
                }
            }
            ++it;
            continue;
        }
        if (msg->CheckFlags(0x10)) {
            msg->Set_TimePosted(m_transport->GetTime());
            msg->SetFlags(0x20);
            if (!msg->CheckFlags(0x40)) {
                ++it;
                continue;
            }
            msg->ResetFlags(0xFF9F);
        }
        msg->OnSend(this);
        if (remote)
            Send(msg);
        if (dest == 2 || dest == 1)
            Deliver(msg);
        it = Dequeue(it);
    }
    m_queuedAfter = m_queue.size();
    Flush(); STAB_DO(m_bStabInUpdate = false)    // MP-19 / A2-MP-11
    if (MsgLogOn())     // [Debug] MessageLog
        MsgLogFlush();
    return m_queuedAfter;
}

// Queue a message.  Its dispatch time is now + max(delay, time to the next multiple of 1/rate)
// when it has a dispatch rate, else now + delay.  The flags at posting time are saved as the
// "original" flags (restored on each repeat).  A full queue first triggers an Update.
// FUNCTION: MESSAGENET 0x10004a90
bool CMessenger::Post(IMessage *msg, float delay, unsigned int reserved)
{
    if (!msg)
        return false;
    if (!m_transport || !m_idManager) {
        msg->DeleteMe();
        return false;
    }
    float now = m_transport->GetTime();
    msg->Set_TimePosted(now);
    if (msg->CheckFlags(0x80))
        return false;
    if (m_queue.size() >= m_maxQueue && (unsigned int)Update() >= m_maxQueue)
        return false;
    msg->OnEnterInQueue(this);
    msg->SetOrgFlags(msg->GetAllFlags());
    float wait;
    float rate = msg->Get_DispatchRate();
    if (rate > 0.0f) {
        float period = 1.0f / rate;
        wait = period - (float)fmod(now, period);
    } else
        wait = 0.0f;
    if (wait < delay)
        wait = delay;
    msg->Set_TimeToDispatch(wait + now);
    msg->SetFlags(0x80);
    if (StabInSaveWindow(this) && m_bStabInUpdate && msg->CheckFlags(3) != 2)   // A2-MP-13: CheckFlags only inside the window
        s_stabHeld.push_back(msg);      // MP-13: posted by a handler inside the save's Update; queued after the save
    else
        m_queue.push_back(msg);
    return true;
}

// FUNCTION: MESSAGENET 0x10004bb0
bool IObjectCreator::Register(IObjectCreator *creator)
{
    if (!creator)
        return false;
    std::pair<CCreatorMap::iterator, bool> r = g_creators.insert(CCreatorMap::value_type(creator->GetType(), creator));
    return r.second;
}

// FUNCTION: MESSAGENET 0x10005240
void CMessenger::RemoveHandler(unsigned short type, IBaseObject *handler)
{
    CHandlerMap::iterator it;
    if ((it = m_handlers.find(type)) != m_handlers.end()) {
        CHandlerList &list = it->second;
        list.remove(handler);
        if (list.empty())
            m_handlers.erase(it);
    }
}

// Drop every queued message and handler, then size the write streams for the ID manager's
// number of worlds (one machine per world): two 0x3FF-byte buffers per machine.
// FUNCTION: MESSAGENET 0x10005410
void CMessenger::Reset()
{
    for (CMessageQueue::iterator it = m_queue.begin(); it != m_queue.end(); ++it) {
        IMessage *msg = *it;
        msg->ResetFlags(0xFF7F);
        msg->DeleteMe();
    }
    m_queue.clear();
    if (StabInSaveWindow(this)) {   // MP-13: a window left open (a failed save): its held messages go too
        for (CMessageQueue::iterator it = s_stabHeld.begin(); it != s_stabHeld.end(); ++it) {
            (*it)->ResetFlags(0xFF7F);
            (*it)->DeleteMe();
        }
        s_stabHeld.clear();
        s_stabWindow = 0;
    }
    m_handlers.clear();
    FreeBuffers();
    if (m_idManager) {
        m_numMachines = (unsigned char)m_idManager->GetNumWorlds();
        unsigned int count = m_numMachines * 2;
        m_buffers = new char *[count];
        m_streams = new CNetStream *[count];
        for (unsigned int i = 0; i < count; i++) {
            m_buffers[i] = new char[0x3FF];
            m_streams[i] = new CNetStream;
            m_streams[i]->Init(m_buffers[i], 0x3FF, true);
        }
    }
}

// FUNCTION: MESSAGENET 0x100057a0
CMessenger::~CMessenger()
{
    m_idManager = 0;
    Reset();
}

// FUNCTION: MESSAGENET 0x10005810
void CMessenger::AddHandler(unsigned short type, IBaseObject *handler)
{
    m_handlers[type].push_back(handler);
}

// FUNCTION: MESSAGENET 0x10005850
CMessenger::CMessenger()
{
    m_buffers = 0;
    m_streams = 0;
    m_numMachines = 0;
    m_idManager = 0;
    m_transport = 0;
    m_queuedBefore = 0;
    m_queuedAfter = 0;
    m_sendStats.count = 0;
    m_sendStats.bytes = 0;
    m_recvStats.count = 0;
    m_recvStats.bytes = 0;
    m_maxQueue = 10000;
    m_enabled = true;
    m_bStabInUpdate = false;    // A2-MP-11
}

// FUNCTION: MESSAGENET 0x100058f0
IMessenger *IMessenger::CreateMessenger()
{
    return new CMessenger;
}

// FUNCTION: MESSAGENET 0x10005910
IMessenger *GetDefaultMessenger()
{
    if (!g_defMessenger.m_p)
        g_defMessenger.m_p = new CMessenger;
    return g_defMessenger.m_p;
}

} // namespace MsgNet

#include "NetStream.inl"

// nil test of Deliver; defined last, which defers Deliver to the end-of-object phase
namespace MsgNet {
static inline bool IsNilID(SIDNet const &id)
{
    return id.id == 0xFFFF || id.machine == 0xFF;
}
} // namespace MsgNet
