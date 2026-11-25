// SH3ColMessages.h - the network messages of SH3Collisions.act (FITTED file name).  The message
// names are attested by their creators' GetName strings (CDamageMessage ... CSaveDamageMessage,
// net types 0x4A-0x53); their members are inline, so each is emitted with the first TU that uses
// it (ColisionableObject.cpp for CDamageMessage, CShipDiedMessage, CObjectDestroyedMessage and
// CSaveDamageMessage, DamageMessages.cpp for the others).  The creators are DamageMessages.cpp's.
#ifndef SH3COLMESSAGES_H
#define SH3COLMESSAGES_H
#include "../Kernel/Kernel.h"
#include "../MessageNet/IMessageNet.h"

using namespace MsgNet;

#define MSGNET_IMESSAGE_IID 0xEF92D140

// The byte stream of Serialize (as EnvSim's CEnvMsgStream).   // FITTED name
class CColMsgStream : public CMsgStream
{
public:
    __declspec(noinline) bool SerializeShort(unsigned short *v)     // FITTED: noinline (0x10015e20)
    {
        if (writing) {
            unsigned short x = *v;
            if (error) return false;
            if (pos + 2 > size) { error = true; return false; }
            buffer[pos] = (unsigned char)(x >> 8); buffer[pos + 1] = (unsigned char)x; pos += 2; return true;
        }
        if (error) return false;
        if (pos + 2 > size) { error = true; return false; }
        unsigned short x = *(unsigned short *)(buffer + pos);
        ((unsigned char *)v)[1] = (unsigned char)x; ((unsigned char *)v)[0] = (unsigned char)(x >> 8); pos += 2; return true;
    }
    __declspec(noinline) bool SerializeByte(unsigned char *v)       // FITTED: noinline (0x10015db0)
    {
        if (writing) {
            unsigned char x = *v;
            if (error) return false;
            if (pos + 1 > size) { error = true; return false; }
            buffer[pos] = x; pos++; return true;
        }
        if (error) return false;
        if (pos + 1 > size) { error = true; return false; }
        *v = buffer[pos]; pos++; return true;
    }
    bool WriteInt(unsigned int v)
    {
        if (error) return false;
        if (pos + 4 > size) { error = true; return false; }
        unsigned char *p = buffer + pos;
        p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16); p[2] = (unsigned char)(v >> 8); p[3] = (unsigned char)v;
        pos += 4; return true;
    }
    bool ReadInt(void *v)
    {
        if (error) return false;
        if (pos + 4 > size) { error = true; return false; }
        unsigned int x = *(unsigned int *)(buffer + pos);
        ((unsigned char *)v)[0] = (unsigned char)(x >> 24); ((unsigned char *)v)[1] = (unsigned char)(x >> 16);
        ((unsigned char *)v)[2] = (unsigned char)(x >> 8); ((unsigned char *)v)[3] = (unsigned char)x;
        pos += 4; return true;
    }
    void SerializeInt(int &v) { if (writing) WriteInt(v); else ReadInt(&v); }
    __forceinline void SerializeByteInline(unsigned char *v)     // FITTED: __forceinline (CDamageMessage)
    {
        if (writing) {
            unsigned char x = *v;           // read before the tests, as the original
            if (error) return;
            if (pos + 1 > size) { error = true; return; }
            buffer[pos] = x; pos++; return;
        }
        if (error) return;
        if (pos + 1 > size) { error = true; return; }
        *v = buffer[pos]; pos++;
    }
    // The same, expanded in place (SerializeDamagePos, CSaveDamageMessage::Serialize).   // FITTED: __forceinline; the value through a float store (write) and the bytes of a local (read) keep both in memory
    __forceinline void SerializeIntInline(int &v)
    {
        if (writing) {
            unsigned int x; *(float *)&x = *(float *)&v;
            if (error) return;
            if (pos + 4 > size) { error = true; return; }
            unsigned char *p = buffer + pos;
            p[0] = (unsigned char)(x >> 24); p[1] = (unsigned char)(x >> 16); p[2] = (unsigned char)(x >> 8); p[3] = (unsigned char)x;
            pos += 4;
            return;
        }
        if (error) return;
        if (pos + 4 > size) { error = true; return; }
        unsigned int x = *(unsigned int *)(buffer + pos);
        ((unsigned char *)&v)[0] = ((unsigned char *)&x)[3]; ((unsigned char *)&v)[1] = ((unsigned char *)&x)[2];
        ((unsigned char *)&v)[2] = ((unsigned char *)&x)[1]; ((unsigned char *)&v)[3] = ((unsigned char *)&x)[0];
        pos += 4;
    }
};

// A damage position (12 bytes) of the messages.   // FITTED
struct SDamagePos
{
    int a, b, c;
};
void SerializeDamagePos(CColMsgStream *s, SDamagePos *p);     // DamageMessages.cpp (0x10016010)

// The common base of the messages: the net type and the registered ID.   // FITTED name
template <unsigned short ID>
class TColMessage : public CMessage
{
public:
    SIDNet m_ID;                    // +0x24

    TColMessage(bool owned) : CMessage(owned) {}
    virtual ~TColMessage()
    {
        if (!m_ID.IsNil())
            MsgNet::GetDefaultIDManager()->ReleaseID(m_ID);
    }
    virtual unsigned short GetObjectType() { return ID; }
    virtual SIDNet &GetID() { return m_ID; }
    static void operator delete(void *p) { EngFree(p); }
};

// The object creator of a message (statically initialised, registered by the dynamic
// initializer).  CreateObject uses plain new.   // FITTED name
template <class T, unsigned short ID>
class TColCreator : public IObjectCreator
{
public:
    TColCreator() { Register(this); }
    virtual ~TColCreator() { UnRegister(ID); }
    virtual unsigned short GetType() { return ID; }
    virtual char const *GetName() { return T::GetStaticName(); }
    virtual IBaseObject *CreateObject() { return new T(false); }
    virtual void vf03() {}
    virtual IObjectCreator *GetCreator() { return &T::s_creator; }
    static void operator delete(void *p) { EngFree(p); }
};

#define COLMSG_COMMON(NAME, ID, DEST) \
    public: \
        static const char *GetStaticName() { return #NAME; } \
        static TColCreator<NAME, ID> s_creator; \
        virtual ~NAME() \
        { \
            if (m_bStatic && (m_Flags & 0x84)) \
                MsgNet::GetDefaultMessenger()->CancelMessage(this); \
        } \
        virtual void *GetInterface(unsigned int iid, unsigned short role) \
        { \
            if (iid == MSGNET_IMESSAGE_IID && role == 0) \
                return static_cast<IMessage *>(this); \
            return 0; \
        } \
        virtual unsigned short GetRole() { return 0; } \
        virtual unsigned int GetPhysicalDest() { return DEST; } \
        virtual void Serialize(CMsgStream *s);

// What each message means in multiplayer (sent by the machine that owns the object):
//   0x4A CDamageMessage          the damage level and flooding of every zone (DamageEffects, every 5 s)
//   0x4B CDamageObjMessage       a destroyed part breaks off and floats (seed + hit direction)
//   0x4C CDamageObjMessage2      a destroyed part sinks in place
//   0x4D CShipDiedMessage        a ship ran out of hit points: sink it with this random seed
//   0x4E CObjectDestroyedMessage a sunk ship is removed
//   0x4F CShipBrakeMessage       a ship broke in two at this point
//   0x50 CAmmoDamageMessage      an ammunition hit, replayed with the sender's random seed
//   0x52 CExplosionMessage       the cargo of zone n exploded
//   0x53 CSaveDamageMessage      the damage state written into a save game
// CDamageMessage has an abstract middle class in the original (callcheck 2026-11-24): its vftables
// 0x1001a1bc / 0x1001a150 have Serialize pure, its destructor 0x10005d30 is the common cancel one, and
// CDamageMessage's own destructor (in ??_G 0x10005f60 and inlined into ~DamageEffects) frees the zone
// states first.  (Before, ours had no such destructor: every CDamageMessage but DamageEffects' leaked them.)
class CDamageMessageBase : public TColMessage<0x4A>     // FITTED name
{
public:
    CDamageMessageBase(bool owned) : TColMessage<0x4A>(owned) {}
    virtual ~CDamageMessageBase()
    {
        if (m_bStatic && (m_Flags & 0x84))
            MsgNet::GetDefaultMessenger()->CancelMessage(this);
    }
    virtual void *GetInterface(unsigned int iid, unsigned short role)
    {
        if (iid == MSGNET_IMESSAGE_IID && role == 0)
            return static_cast<IMessage *>(this);
        return 0;
    }
    virtual unsigned short GetRole() { return 0; }
    virtual unsigned int GetPhysicalDest() { return 5; }
};

class CDamageMessage : public CDamageMessageBase
{
public:
    static const char *GetStaticName() { return "CDamageMessage"; }
    static TColCreator<CDamageMessage, 0x4A> s_creator;
    virtual ~CDamageMessage()
    {
        if (m_pStates)
            EngFree(m_pStates);
    }
    virtual void Serialize(CMsgStream *s);
    class DamageEffects *m_pOwner;  // +0x28
    unsigned char *m_pStates;       // +0x2C  three bytes per zone
    unsigned char  m_nStates;       // +0x30
    CDamageMessage(bool owned) : CDamageMessageBase(owned) { m_Flags = 0; m_pStates = 0; m_pOwner = 0; }
    virtual bool OnReceive(IMessenger *messenger);
    void SetStates(unsigned char n);
};

class CDamageObjMessage : public TColMessage<0x4B>
{
    COLMSG_COMMON(CDamageObjMessage, 0x4B, 7)
    int        m_nObject;           // +0x28
    SDamagePos m_Pos;               // +0x2C
    CDamageObjMessage(bool owned) : TColMessage<0x4B>(owned)
    {
        m_nObject = 0; m_Flags = 0x100; m_Pos.c = 0; m_Pos.b = 0; m_Pos.a = 0;
    }
};

class CDamageObjMessage2 : public TColMessage<0x4C>
{
    COLMSG_COMMON(CDamageObjMessage2, 0x4C, 7)
    CDamageObjMessage2(bool owned) : TColMessage<0x4C>(owned) { m_Flags = 0x100; }
};

class CShipDiedMessage : public TColMessage<0x4D>
{
    COLMSG_COMMON(CShipDiedMessage, 0x4D, 5)
    int   m_nShip;                  // +0x28
    CShipDiedMessage(bool owned) : TColMessage<0x4D>(owned) { m_Flags = 0x100; m_nShip = 0; }
};

class CObjectDestroyedMessage : public TColMessage<0x4E>
{
    COLMSG_COMMON(CObjectDestroyedMessage, 0x4E, 7)
    CObjectDestroyedMessage(bool owned) : TColMessage<0x4E>(owned) { m_Flags = 0x100; }
};

class CShipBrakeMessage : public TColMessage<0x4F>
{
    COLMSG_COMMON(CShipBrakeMessage, 0x4F, 7)
    SDamagePos m_Pos;               // +0x28
    CShipBrakeMessage(bool owned) : TColMessage<0x4F>(owned) { m_Flags = 0x100; m_Pos.c = 0; m_Pos.b = 0; m_Pos.a = 0; }
};

class CAmmoDamageMessage : public TColMessage<0x50>
{
    COLMSG_COMMON(CAmmoDamageMessage, 0x50, 5)
    short          m_nShooter;      // +0x28
    unsigned int   m_nSeed;         // +0x2C
    unsigned char  m_nFlags;        // +0x30  2: the hit is on the object itself
    float          m_vPos[3];       // +0x34  local hit point
    short          m_nAttacker;     // +0x40
    CAmmoDamageMessage(bool owned) : TColMessage<0x50>(owned) { m_Flags = 0x100; }
};

class CExplosionMessage : public TColMessage<0x52>
{
    COLMSG_COMMON(CExplosionMessage, 0x52, 5)
    unsigned char m_nType;          // +0x28
    CExplosionMessage(bool owned) : TColMessage<0x52>(owned) { m_Flags = 0x100; }
};

class CSaveDamageMessage : public TColMessage<0x53>
{
    COLMSG_COMMON(CSaveDamageMessage, 0x53, 2)
    void *m_pData;                  // +0x28
    CSaveDamageMessage(bool owned) : TColMessage<0x53>(owned) { m_pData = 0; }
};

#endif // SH3COLMESSAGES_H
