// IMessageNet.h - public interface of MessageNet.dll (namespace MsgNet: message objects,
// messenger, object IDs and object factories).
//
// The file name is original: sh3.exe contains the __FILE__ string
// "../MessageNet/IMessageNet.h" (used with EngAlloc at line 285 by an inline
// object-creator template, see ENGINE_HEADERS.md).
//
// All classes are imported with __declspec(dllimport) by sh3.exe.  The jmp thunks
// for CMessage/IMessage/ISaveLoad virtuals come only from the vtables of the ~70
// message classes sh3.exe derives from CMessage.
#ifndef MESSAGENET_IMESSAGENET_H
#define MESSAGENET_IMESSAGENET_H

#if _MSC_VER > 1000
#pragma once
#endif

#ifdef MESSAGENET_EXPORTS
#define MSGNET_API __declspec(dllexport)
#else
#define MSGNET_API __declspec(dllimport)
#endif
#ifndef ENG_STATIC_ASSERT   // compile-time checks usable by VC7.1 (no static_assert).  D10 (docs/modernization/STAGE3C_WORKPLAN.md): ENG_ASSERT_SIZE / _OFFSET = the in-memory x86 layout, checked on x86 only; ENG_ASSERT_ARCH(sizeof / offsetof, x86, x64) = checked on both (save / network / mod structures, our modules' interfaces)
#define ENG_CAT2_(a, b) a##b
#define ENG_CAT_(a, b) ENG_CAT2_(a, b)
#define ENG_STATIC_ASSERT(cond) typedef char ENG_CAT_(eng_static_assert_, __LINE__)[(cond) ? 1 : -1]
#define ENG_ASSERT_SIZE(type, size) ENG_STATIC_ASSERT(sizeof(void *) != 4 || sizeof(type) == (size))
#define ENG_ASSERT_OFFSET(type, member, off) ENG_STATIC_ASSERT(sizeof(void *) != 4 || offsetof(type, member) == (off))
#define ENG_ASSERT_ARCH(value, x86, x64) ENG_STATIC_ASSERT((value) == (sizeof(void *) == 4 ? (x86) : (x64)))
#endif

#include <stddef.h>
#if _MSC_VER >= 1900 && defined(KERNEL_EXPORTS)   // Kernel.h's EngFree for TObjectCreator below (two-phase lookup)
__declspec(dllexport) void EngFree(void *p);
#elif _MSC_VER >= 1900                             // (VC7.1 looks it up at instantiation: no declaration)
__declspec(dllimport) void EngFree(void *p);
#endif

class CSimData;   // SimData.dll: creates/releases the default ID manager (friend of IIDManager)

namespace MsgNet {

class IBaseObject;
class IMessage;
class IMessenger;
class IIDManager;
class IObjectCreator;
class ISaveLoad;
class CMessage;
template <class T> class TIDManager;

// Network object ID: object number + machine (world) number.  Nil = {0xFFFF, 0xFF}.
// Non-POD (user constructors), so it is returned through a hidden pointer.
struct MSGNET_API SIDNet
{
    unsigned short id;         // +0
    unsigned char  machine;    // +2

#ifndef MESSAGENET_EXPORTS
    // sh3.exe's view: in-class bodies (the DLL defines them out of line)
    SIDNet() { id = 0xFFFF; machine = 0xFF; }
#else
    SIDNet();
#endif
    SIDNet(unsigned short id, unsigned char machine);
#ifndef MESSAGENET_EXPORTS
    
#endif  // DLL: in-class inline, memberwise (StdAfx.obj 0x10005ac0; an implicit one copies a dword)
    SIDNet &operator=(SIDNet const &other) { id = other.id; machine = other.machine; return *this; }
    bool operator==(SIDNet const &other) const;
#ifndef MESSAGENET_EXPORTS  // IsNil: the DLL body's test (||, MP-22: the header once had && and no build compiled it)
    bool IsNil() { return id == 0xFFFF || machine == 0xFF; } void SetNil() { id = 0xFFFF; machine = 0xFF; }
#else
    bool IsNil(); void SetNil();
#endif
};
ENG_ASSERT_ARCH(sizeof(SIDNet), 4, 4);

// Anything that can receive messages / be looked up by ID.
// vtable: [0] GetInterface [1] GetObjectType (pure; not exported, name unknown - "GetClassID" would clash with sVirtual::GetClassID in classes deriving from both) [2] GetID (pure)
//         [3] HandleMessage (pure) [4] ~IBaseObject
class MSGNET_API IBaseObject
{
public:
    virtual void *GetInterface(unsigned int iid, unsigned short role) = 0;
    // slot 1: pure, not exported.  sh3.exe overrides return a 16-bit class id
    // constant (e.g. `mov ax, 0xF0F8; ret`).
    virtual unsigned short GetObjectType() = 0;
    virtual SIDNet &GetID() = 0;
    virtual bool HandleMessage(IBaseObject *sender) = 0;   // the argument is the delivered message object (CMessenger::Deliver)
    virtual ~IBaseObject();
#ifdef MESSAGENET_EXPORTS
    IBaseObject();      // Message.cpp; clients never call it (their ctors set the vptr inline)
#endif
};
ENG_ASSERT_SIZE(IBaseObject, 4);

// Save/load hook.  vtable: [0] ConfigObject [1] InstantSave [2] ~ISaveLoad
// (sh3.exe constructs it inline, hence its import of ISaveLoad's vftable).
class MSGNET_API ISaveLoad
{
public:
#ifdef MESSAGENET_EXPORTS
    // The DLL's own revision: InstantSave and ~ISaveLoad inline (with the PCH-generated members, 0x10005b60/0x10005b70;
    // vftable emitted by StdAfx.obj only).  ConfigObject out of line (Message.cpp; folded with the IMessage setters, 0x10002dc0).
    virtual void ConfigObject(unsigned int cfg);
    virtual int InstantSave(IMessenger *messenger, char const *const file, char const *const name) { return 0; }
    virtual ~ISaveLoad() {}
#else
    virtual void ConfigObject(unsigned int cfg);
    virtual int InstantSave(IMessenger *messenger, char const *const file, char const *const name);
    virtual ~ISaveLoad();
#endif
};
ENG_ASSERT_SIZE(ISaveLoad, 4);

// Byte stream used by IMessage::Serialize (layout from sh3.exe overrides:
// big-endian dwords read/written at buffer[pos]).  Name not known.
struct CMsgStream
{
    unsigned int   length;        // +0x00  the length of the message being read (0 when writing): MessageNet's CNetStream::m_length (Messenger.h)
    unsigned char *buffer;        // +0x04
    unsigned int   size;          // +0x08
    unsigned int   pos;           // +0x0C
    bool           writing;       // +0x10
    int            nest;          // +0x14  the Begin/End nesting depth (CNetStream::m_nest; +0x11..0x13 padding)
    bool           error;         // +0x18
};

// Message interface.
// vtable (27 slots):
//  [0] GetRole [1] GetPhysicalDest [2] Serialize (pure) [3] GetOwner (pure)
//  [4] CheckFlags [5] SetFlags [6] GetAllFlags [7] ResetFlags [8] SetOrgFlags
//  [9] GetOrgFlags (4..9 pure) [10] OnEnterInQueue [11] OnSend [12] OnReceive
//  [13] Get_To [14] Get_From [15] Get_ToMacID [16] Get_DispatchRate
//  [17] Get_TimePosted [18] Get_TimeToDispatch [19] Set_To [20] Set_From
//  [21] Set_ToMacID [22] Set_DispatchRate [23] Set_TimePosted
//  [24] Set_TimeToDispatch [25] DeleteMe (pure) [26] ~IMessage
class MSGNET_API IMessage
{
public:
    virtual unsigned short GetRole();
    virtual unsigned int GetPhysicalDest();
    // slot 2: pure, not exported; sh3.exe overrides (1 argument) serialise the
    // message body into/out of a byte stream.
    virtual void Serialize(CMsgStream *stream) = 0;
    virtual IBaseObject *GetOwner() = 0;
    virtual unsigned short CheckFlags(unsigned short mask) = 0;
    virtual unsigned short SetFlags(unsigned short mask) = 0;
    virtual unsigned short GetAllFlags() = 0;
    virtual unsigned short ResetFlags(unsigned short mask) = 0;
    virtual void SetOrgFlags(unsigned short flags) = 0;
    virtual unsigned short GetOrgFlags() = 0;
    virtual bool OnEnterInQueue(IMessenger *messenger);
    virtual bool OnSend(IMessenger *messenger);
    virtual bool OnReceive(IMessenger *messenger);
    virtual SIDNet Get_To();
    virtual SIDNet Get_From();
    virtual unsigned char Get_ToMacID();
    virtual float Get_DispatchRate();
    virtual float Get_TimePosted();
    virtual float Get_TimeToDispatch();
    virtual void Set_To(SIDNet to);
    virtual void Set_From(SIDNet from);
    virtual void Set_ToMacID(unsigned char mac);
    virtual void Set_DispatchRate(float rate);
    virtual void Set_TimePosted(float t);
    virtual void Set_TimeToDispatch(float t);
    virtual void DeleteMe() = 0;
    virtual ~IMessage();

    IMessage();
};
ENG_ASSERT_SIZE(IMessage, 4);

// Concrete message base.  IBaseObject subobject at +0, IMessage at +4.
// sh3.exe derives all of its messages from it.
class MSGNET_API CMessage : public IBaseObject, public IMessage
{
public:
    bool           m_bStatic;          // +0x08  ctor arg; DeleteMe() does not delete when set
    SIDNet         m_To;               // +0x0A  target object; nil = every handler of the type
    SIDNet         m_From;             // +0x0E  sender (set on receive: the sending machine)
    unsigned char  m_ToMacID;          // +0x12  0xFF; destination machine for destination class 3
    float          m_DispatchRate;     // +0x14  > 0: dispatch aligned to 1/rate periods (repeats with flag 0x400)
    float          m_TimePosted;       // +0x18  messenger time when posted / last dispatched
    float          m_TimeToDispatch;   // +0x1C  messenger time when it falls due
    unsigned short m_Flags;            // +0x20  bit meanings: MessageNet/Messenger.h
    unsigned short m_OrgFlags;         // +0x22  flags at Post time (restored on repeat)

    CMessage(bool bStatic);
    virtual ~CMessage();

    // IBaseObject
    virtual void *GetInterface(unsigned int iid, unsigned short role);
    virtual SIDNet &GetID();
    virtual bool HandleMessage(IBaseObject *sender);
    // IMessage
    virtual IBaseObject *GetOwner();
    virtual unsigned short CheckFlags(unsigned short mask);
    virtual unsigned short SetFlags(unsigned short mask);
    virtual unsigned short GetAllFlags();
    virtual unsigned short ResetFlags(unsigned short mask);
    virtual void SetOrgFlags(unsigned short flags);
    virtual unsigned short GetOrgFlags();
    virtual SIDNet Get_To();
    virtual SIDNet Get_From();
    virtual unsigned char Get_ToMacID();
    virtual float Get_DispatchRate();
    virtual float Get_TimePosted();
    virtual float Get_TimeToDispatch();
    virtual void Set_To(SIDNet to);
    virtual void Set_From(SIDNet from);
    virtual void Set_ToMacID(unsigned char mac);
    virtual void Set_DispatchRate(float rate);
    virtual void Set_TimePosted(float t);
    virtual void Set_TimeToDispatch(float t);
    virtual void DeleteMe();
};
ENG_ASSERT_OFFSET(CMessage, m_bStatic, 0x08);
ENG_ASSERT_OFFSET(CMessage, m_To, 0x0A);
ENG_ASSERT_OFFSET(CMessage, m_Flags, 0x20);
ENG_ASSERT_SIZE(CMessage, 0x24);

// Factory registered per message/object class id.
// vtable: [0] GetType (pure) [1] GetName [2] Create (pure) [3] (pure, void())
//         [4] ~IObjectCreator
class MSGNET_API IObjectCreator
{
public:
    virtual unsigned short GetType() = 0;
    virtual char const *GetName();
    virtual IBaseObject *CreateObject() = 0;
    virtual void OnUnRegister() = 0;
    virtual ~IObjectCreator();

    // (the exported default ctor is the implicit one: it lies with the other
    // compiler-generated members of StdAfx.obj, 0x10005cd0)
    static bool __cdecl Register(IObjectCreator *creator);
    static bool __cdecl UnRegister(unsigned short type);
    static IObjectCreator *__cdecl GetCreator(unsigned short type);
    static IBaseObject *__cdecl Create(unsigned short type);
};
ENG_ASSERT_SIZE(IObjectCreator, 4);

// How the pieces fit (MessageNet.dll; Messenger.h, docs/mechanics/messagenet.md): game objects derive from
// IBaseObject and get a network ID {slot, world} from the ID manager; CMessage events Post()ed to the
// messenger are delivered when due to the target's HandleMessage (or every handler of its object type) and
// serialised for the other machines of a network game; each replicated class's TObjectCreator rebuilds an
// object from its 16-bit type on the receiving machine.
// Object-creator template: one global instance per network-replicated class of sh3.exe, e.g.
//     TObjectCreator<sUnitContact, 0xC317> sUnitContact::s_creator;
// statically initialised (vptr in .data), registered by its dynamic initializer, unregistered at atexit.
// T provides `static const char *GetStaticName()`, `T(bool)`, a static `s_creator`. vtable (6 slots, 0x529D78):
//   [0] GetType  [1] GetName  [2] CreateObject  [3] OnUnRegister (empty)  [4] ~dtor  [5] GetCreator
// CreateObject allocates with operator new(size, file, line) (sh3.exe: line 285 of this header, ignored by EngAlloc):
// Kernel.h, at instantiation; EngFree (non-dependent: two-phase lookup) is declared above MsgNet, as in Kernel.h.
template <class T, unsigned short ID>
class TObjectCreator : public IObjectCreator
{
public:
    TObjectCreator() { Register(this); }
    virtual ~TObjectCreator() { UnRegister(ID); }
    virtual unsigned short GetType() { return ID; }
    virtual char const *GetName() { return T::GetStaticName(); }
    virtual IBaseObject *CreateObject() { return new(__FILE__, __LINE__) T(false); }
    virtual void OnUnRegister() {}
    virtual IObjectCreator *GetCreator() { return &T::s_creator; }
    static void operator delete(void *p) { EngFree(p); } };
// Message dispatcher.  17 pure virtuals + destructor; none is exported, the
// names below are placeholders (argument byte counts from the implementation's
// `ret N`: see ENGINE_HEADERS.md).  vtable: [0..16] [17] ~IMessenger
#include "IMessengerDll.h"   // one declaration for the DLL and its clients (the client view had placeholders until the cleanup)
ENG_ASSERT_SIZE(IMessenger, 4);

// Object-ID manager.  24 pure virtuals + protected destructor.  vtable: [0..23] [24] ~IIDManager.
// Names chosen from the implementation (IDManager.cpp), types exact (MessageNet.dll: e.g. ResetWorld
// ret 4, GetLocalMachine defines only al); one slot list for the DLL and its clients (the client view
// had int placeholders until the cleanup).
class MSGNET_API IIDManager
{
public:
    virtual void ReleaseID(SIDNet id) = 0;                                              // 0
    virtual void ReleaseIDDbg(SIDNet id, char const *file, unsigned int line) = 0;      // 1
    virtual void SetNumWorlds(unsigned int count) = 0;                                  // 2
    virtual unsigned int GetNumWorlds() = 0;                                            // 3
    virtual void ResetWorld(unsigned char world) = 0;                                   // 4
    virtual unsigned char SetCrtWorld(unsigned char world) = 0;                         // 5
    virtual unsigned char SetCrtWorldDbg(unsigned char world, char const *file, unsigned int line) = 0; // 6
    virtual unsigned char GetCrtWorld() = 0;                                            // 7
    virtual void Reset() = 0;                                                           // 8
    virtual unsigned int GetNumIDs(unsigned char world) = 0;                            // 9
    virtual unsigned short GetMaxID(unsigned char world) = 0;                           // 10
    virtual unsigned short GetNextID(unsigned short id, unsigned char world) = 0;       // 11
    virtual void SetTraceFile(char const *file) = 0;                                    // 12
    virtual void Trace(char const *text, unsigned int flags) = 0;                       // 13
    virtual void CloseTrace() = 0;                                                      // 14
    virtual unsigned char SetLocalMachine(unsigned char machine) = 0;                   // 15
    virtual unsigned char GetLocalMachine() = 0;                                        // 16
    virtual void SetServer(bool server) = 0;                                            // 17
    virtual bool IsServer() = 0;                                                        // 18
    virtual SIDNet RegisterObject(IBaseObject *obj) = 0;                                // 19
    virtual SIDNet RegisterObjectDbg(IBaseObject *obj, char const *file, unsigned int line) = 0; // 20
    virtual IBaseObject *FindObject(SIDNet id) = 0;                                     // 21
    virtual bool SetObject(SIDNet id, IBaseObject *obj) = 0;                            // 22
    virtual bool SetObjectDbg(SIDNet id, IBaseObject *obj, char const *file, unsigned int line) = 0; // 23
protected:
    virtual ~IIDManager();
public:
    IIDManager();
#ifdef MESSAGENET_EXPORTS
    // inline in the DLL's header: emitted by StdAfx.obj (0x10005ae0-0x10005b20)
    unsigned char SetCrtWorldAsLocalMachine() { return SetCrtWorld(GetLocalMachine()); }
    bool IsObjectServer() { return GetLocalMachine() == GetCrtWorld(); }
    bool IsWorldServer(unsigned char world) { return GetLocalMachine() == world; }
    friend class ::CSimData;
    friend struct CDefaultIDManager;    // MessageNetImpl.h
#else
    unsigned char SetCrtWorldAsLocalMachine();
    bool IsObjectServer();
    bool IsWorldServer(unsigned char world);
    friend class ::CSimData;    // SimData.dll 0x10014350 / 0x10014490 call the two statics below
#endif
protected:
    static IIDManager *__cdecl I_CreateIDManager(unsigned int, unsigned char, unsigned int);
    static void __cdecl I_ReleaseIDManager(IIDManager *m);
};
ENG_ASSERT_SIZE(IIDManager, 4);

#ifndef MESSAGENET_EXPORTS
// Typed ID manager (the default one is a TIDManager<IBaseObject>, 0x15C bytes,
// created inside MessageNet.dll).  No members of it are exported.  The DLL defines
// it in IDManager.h (it derives from the implementation CIDManager there).
template <class T>
class TIDManager : public IIDManager
{
};
#endif

MSGNET_API IMessenger *GetDefaultMessenger();
MSGNET_API IMessenger *ChangeDefaultMessenger(IMessenger *m);
MSGNET_API TIDManager<IBaseObject> *GetDefaultIDManager();
MSGNET_API TIDManager<IBaseObject> *ChangeDefaultIDManager(TIDManager<IBaseObject> *m);
MSGNET_API unsigned short GetMessageDest(unsigned short);

} // namespace MsgNet

#endif // MESSAGENET_IMESSAGENET_H
