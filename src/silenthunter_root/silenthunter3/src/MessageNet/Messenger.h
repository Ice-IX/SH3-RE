// Messenger.h - the messenger implementation (private to MessageNet.dll).
//
// CMessenger queues posted messages (m_queue), dispatches them when they are due, and sends
// network messages through a transport: one write stream per machine and reliability class
// (2 * machines), each with a 0x3FF-byte buffer.  Size 0x50 (CreateMessenger); 0x54 with stage 2's m_bStabInUpdate.
//
// In game terms: every simulation event of sh3.exe and the plugins (orders, damage, contact
// reports, multiplayer state) is a CMessage-derived object that is Post()ed to the messenger and
// delivered later by Update(), which the game calls once per frame.  In single player the same
// path is used with one machine; in multiplayer the messages whose destination class includes
// "remote" are also serialised into the per-machine streams and handed to the game's transport.
//
// IMessage flag bits (m_Flags of CMessage; read from the code of this file, names invented):
//   0x0003  destination class: 0 = remote only, 1 = remote and local, 2 = local only,
//           3 = remote, only if Get_ToMacID() names a known machine (Send drops it otherwise)
//   0x000C  how the receiver finds the target: 0 = by object type (the receiver creates a fresh
//           object through IObjectCreator::Create), 4/8 = by object ID of the sender's world,
//           0xC = by object ID with an explicit world number
//   0x0010  hold: when due, stamp the time, set 0x20 and keep the message queued until 0x40 is set
//   0x0080  the message is in a messenger queue (Post sets it; DeleteMe never deletes it then)
//   0x0100  reliable: written to the machine's reliable stream (else the unreliable one)
//   0x0200  send ahead: serialise it to the network as soon as it is queued, deliver locally
//           when it falls due
//   0x0400  repeat: after dispatch the message is re-queued for the next period of its
//           dispatch rate (Dequeue) instead of being deleted
//   0x0800  flush: hand the stream to the transport right after writing this message
//
// Wire format of one packet: a machine-number byte (see BeginBuffers/Update), then messages,
// each a 16-bit big-endian header (bits 0-9 length in bytes including the header, bits 10-13
// the physical destination (GetMessageDest), bits 14-15 the addressing kind of 0x000C), then the
// object type (kind 0) or object ID (+ world byte for kind 0xC), then the body written by
// IMessage::Serialize.
#ifndef MESSAGENET_MESSENGER_H
#define MESSAGENET_MESSENGER_H

#include <list>
#include <map>
#ifndef SH3_STL_PAD    // VC7.1: empty (VS2022: vs/shared/toolchain_check.h)
#define SH3_STL_PAD
#endif

namespace MsgNet {

// Network transport used by the messenger (implemented by the game).  GetTime is the clock the
// whole queue runs on (message times and 1/dispatch-rate periods are in its units, which the
// game's transport defines; not established here);
// Send hands one packet to the network (dest 0xFF from every call site in this DLL); Receive
// returns the next incoming packet, or a null buffer when there is none.
class INetTransport
{
public:
    virtual float GetTime() = 0;
    virtual void Send(void *buf, unsigned int size, bool reliable, unsigned char dest) = 0;
    virtual void Receive(void **buf, unsigned int *size, bool *reliable) = 0;
};

// Byte stream for message bodies (IMessage::Serialize).  Big-endian.  The same object reads or
// writes (m_writing).  Begin/End bracket one message: if writing it overflowed the buffer, End
// rolls the stream back to where the message started, so a packet never holds half a message.
class CNetStream
{
public:
    unsigned int   m_length;        // +0x00  length of the message body being read (0 when writing)
    unsigned char *m_buf;           // +0x04
    unsigned int   m_size;          // +0x08  buffer size in bytes
    unsigned int   m_pos;           // +0x0C  read/write position
    bool           m_writing;       // +0x10
    int            m_nest;          // +0x14  Begin/End nesting depth
    bool           m_error;         // +0x18  overflow (sticky until Init or End's rollback)
    unsigned int   m_savedPos;      // +0x1C  state saved by the outermost Begin
    bool           m_savedError;    // +0x20

    CNetStream() : m_length(0), m_error(true) {}
    ~CNetStream() {}
    void Init(void *buf, unsigned int size, bool writing)
    {
        m_buf = (unsigned char *)buf;
        m_size = size;
        m_writing = writing;
        m_pos = 0;
        m_nest = 0;
        m_error = false;
    }
    void Begin()
    {
        if (m_nest++ == 0) {
            m_savedError = m_error;
            m_savedPos = m_pos;
        }
    }
    void End()
    {
        if (m_nest && --m_nest == 0 && m_error) {
            m_error = m_savedError;
            m_pos = m_savedPos;
        }
    }
    // a member template (NetStream.inl): its two instances are emitted with the end-of-TU
    // template instances, after const_iterator::_Dec (0x100033f0/0x10003460)
    template <class T> bool Serialize(T &v);
};

typedef std::list<IBaseObject *>                       CHandlerList;
typedef std::map<unsigned short, CHandlerList>         CHandlerMap;
typedef std::list<IMessage *>                          CMessageQueue;

class CMessenger : public IMessenger
{
public:
    CMessenger();
    virtual ~CMessenger();

    virtual void DispatchToHandlers(IMessage *msg);
    virtual bool Post(IMessage *msg, float delay, unsigned int reserved);
    virtual bool CancelMessage(IMessage *msg);
    virtual void AddHandler(unsigned short type, IBaseObject *handler);
    virtual void RemoveHandler(unsigned short type, IBaseObject *handler);
    virtual int  Update();
    virtual void Reset();
    virtual float GetTime();
    virtual IIDManager *SetIDManager(IIDManager *idManager);
    virtual IIDManager *GetIDManager();
    virtual void SetTransport(INetTransport *transport);
    virtual INetTransport *GetTransport();
    virtual void SetMaxQueue(unsigned int max);
    virtual void SetEnabled(bool enabled);
    virtual unsigned int GetStat(int which);
    virtual SNetStats GetSendStats(bool keep);
    virtual SNetStats GetRecvStats(bool keep);

protected:
    void Flush();
    void FreeBuffers();
    void BeginBuffers();
    void Send(IMessage *msg);
    void Deliver(IMessage *msg);
    CMessageQueue::iterator Dequeue(CMessageQueue::iterator it);

    CHandlerMap      m_handlers; SH3_STL_PAD        // +0x04  object type -> handlers (broadcast receivers)
    CMessageQueue    m_queue; SH3_STL_PAD           // +0x10  posted messages, in posting order
    unsigned int     m_maxQueue;        // +0x1C  10000; Post fails when the queue stays this full
    bool             m_enabled;         // +0x20  set by SetEnabled; nothing in this DLL reads it
    char           **m_buffers;         // +0x24  2 * machines
    CNetStream     **m_streams;         // +0x28  2 * machines
    unsigned char    m_numMachines;     // +0x2C
    IIDManager      *m_idManager;       // +0x30
    INetTransport   *m_transport;       // +0x34
    unsigned int     m_queuedBefore;    // +0x38  queue size before/after the last Update
    unsigned int     m_queuedAfter;     // +0x3C
    SNetStats        m_sendStats;       // +0x40
    SNetStats        m_recvStats;       // +0x48
    bool             m_bStabInUpdate;   // +0x50 (stage 2, MP-19 / A2-MP-11: inside Update; was bit 7 of m_enabled)
};

} // namespace MsgNet

#endif // MESSAGENET_MESSENGER_H
