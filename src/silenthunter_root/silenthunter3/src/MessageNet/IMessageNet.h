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

#ifndef ENG_STATIC_ASSERT
#define ENG_CAT2_(a, b) a##b
#define ENG_CAT_(a, b) ENG_CAT2_(a, b)
#define ENG_STATIC_ASSERT(cond) typedef char ENG_CAT_(eng_static_assert_, __LINE__)[(cond) ? 1 : -1]
#define ENG_ASSERT_SIZE(type, size) ENG_STATIC_ASSERT(sizeof(type) == (size))
#define ENG_ASSERT_OFFSET(type, member, off) ENG_STATIC_ASSERT(offsetof(type, member) == (off))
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
    // In-class, never-inlined bodies: cl then calls these through [__imp_] at every call site
    // instead of caching the IAT slot in a register, as sh3.exe does (codegen-recipes.md, item 1).
    __declspec(noinline) SIDNet() { id = 0xFFFF; machine = 0xFF; }
#else
    SIDNet();
#endif
    SIDNet(unsigned short id, unsigned char machine);
#ifndef MESSAGENET_EXPORTS
    __declspec(noinline)
#endif  // DLL: in-class inline, memberwise (StdAfx.obj 0x10005ac0; an implicit one copies a dword)
    SIDNet &operator=(SIDNet const &other) { id = other.id; machine = other.machine; return *this; }
#if defined(MSGNET_INLINE_SIDNET_EQ) && !defined(MESSAGENET_EXPORTS)  // opt-in, sh3.exe builds only (SH3/Menu build.json): sh3.exe never caches ??8SIDNet (0x44c1e0 calls it through [__imp_]); the extra inline body moves SimData's PCH volume pins, so other clients keep the declaration
    __declspec(noinline) bool operator==(SIDNet const &other) const { return id == other.id && machine == other.machine; }
#else
    bool operator==(SIDNet const &other) const;
#endif
#ifndef MESSAGENET_EXPORTS  // (IsNil: the DLL body's test, ||: MP-22, the header once had && and no build compiled it) IsNil/SetNil: never register-cached in sh3.exe either (scan_impsym.py: IsNil cached in 0 of 52 calling functions, SetNil 0 of 9) => in-class noinline bodies (codegen-recipes item 1).
    __declspec(noinline) bool IsNil() { return id == 0xFFFF || machine == 0xFF; } __declspec(noinline) void SetNil() { id = 0xFFFF; machine = 0xFF; }
#else
    bool IsNil(); void SetNil();
#endif
};
ENG_ASSERT_SIZE(SIDNet, 4);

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
#if !defined(MESSAGENET_EXPORTS) && defined(MSGNET_INLINE_IBASEOBJECT_DTOR)   // EnvSim.act only: no ??1IBaseObject import
    virtual ~IBaseObject() {}
#else
    virtual ~IBaseObject();
#endif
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
#if defined(MSGNET_INLINE_ISAVELOAD_DTOR)
    // game library (game/build.json) and EnvSim: ~CGameInfo (0x4e4460) restores the imported vftable without a call; the
    // exe's own objects call [__imp_??1ISaveLoad] (0x40d5b0, 0x40a750, 0x4b2800, 0x510fa0): older header.  DLL: inline too.
    virtual ~ISaveLoad() {}
#else
    virtual ~ISaveLoad();
#endif
#endif
};
ENG_ASSERT_SIZE(ISaveLoad, 4);

// Byte stream used by IMessage::Serialize (layout from sh3.exe overrides:
// big-endian dwords read/written at buffer[pos]).  Name not known.
struct CMsgStream
{
    void         *_vtbl_or_unk;   // +0x00
    unsigned char *buffer;        // +0x04
    unsigned int   size;          // +0x08
    unsigned int   pos;           // +0x0C
    bool           writing;       // +0x10
    char           _pad_0x11[7];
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
    virtual void vf03() = 0;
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
// object from its 16-bit type on the receiving machine.  (These lines replace blank padding: see 285.)
// Object-creator template: one global instance per network-replicated class of sh3.exe, e.g.
//     TObjectCreator<sUnitContact, 0xC317> sUnitContact::s_creator;
// statically initialised (vptr in .data), registered by its dynamic initializer, unregistered at atexit.
// T provides `static const char *GetStaticName()`, `T(bool)`, a static `s_creator`. vtable (6 slots, 0x529D78):
//   [0] GetType  [1] GetName  [2] CreateObject  [3] vf03 (empty)  [4] ~dtor  [5] GetCreator
// CreateObject() must stay on line 285: sh3.exe embeds __FILE__/__LINE__ of this header in all 22
// instances (EngAlloc(sizeof(T), "../MessageNet/IMessageNet.h", 285)).  operator new(size, file, line):
// Kernel.h, at instantiation; EngFree (non-dependent: two-phase lookup) is declared above MsgNet, as in Kernel.h.
template <class T, unsigned short ID>
class TObjectCreator : public IObjectCreator
{
public:
    TObjectCreator() { Register(this); }
    virtual ~TObjectCreator() { UnRegister(ID); }
    virtual unsigned short GetType() { return ID; }
#ifdef MSGNET_CREATOR_GETCREATOR_FIRST  // opt-in (FITTED, emission order only; ENGINE_HEADERS.md)
    virtual IObjectCreator *GetCreator() { return &T::s_creator; }
#endif
    virtual char const *GetName() { return T::GetStaticName(); }
    virtual IBaseObject *CreateObject() { return new(__FILE__, __LINE__) T(false); } typedef char CreateObject_must_be_on_line_285[(__LINE__ == 285) ? 1 : -1];
    virtual void vf03() {}
#ifndef MSGNET_CREATOR_GETCREATOR_FIRST
    virtual IObjectCreator *GetCreator() { return &T::s_creator; }
#endif
    static void operator delete(void *p) { EngFree(p); } };
// Message dispatcher.  17 pure virtuals + destructor; none is exported, the
// names below are placeholders (argument byte counts from the implementation's
// `ret N`: see ENGINE_HEADERS.md).  vtable: [0..16] [17] ~IMessenger
#ifdef MESSAGENET_EXPORTS
#include "IMessengerDll.h"   // the DLL's view (real names/types; same slots)
#else
class MSGNET_API IMessenger
{
public:
    virtual int  vf00(void *a) = 0;                         // ret 4
    virtual int  Post(IMessage *msg, int a, int b) = 0;          // ret 12 (sh3.exe: Post(msg,0,0))
    virtual int  CancelMessage(IMessage *msg) = 0;          // ret 4; sh3.exe message destructors (MisNet)
    virtual int  vf03(int a, int b) = 0;                    // ret 8
    virtual int  vf04(int a, int b) = 0;                    // ret 8
    virtual int  vf05() = 0;                                // ret 0
    virtual int  vf06() = 0;                                // ret 0
    virtual int  vf07() = 0;                                // ret 0
    virtual int  vf08(int a) = 0;                           // ret 4
    virtual int  vf09() = 0;                                // ret 0
    virtual int  vf10(int a) = 0;                           // ret 4
    virtual int  vf11() = 0;                                // ret 0
    virtual int  vf12(int a) = 0;                           // ret 4
    virtual int  vf13(int a) = 0;                           // ret 4
    virtual int  vf14(int a) = 0;                           // ret 4
    virtual int  vf15(int a, int b) = 0;                    // ret 8
    virtual int  vf16(int a, int b) = 0;                    // ret 8
    virtual ~IMessenger();

    IMessenger();
    static IMessenger *__cdecl CreateMessenger();
    static void __cdecl ReleaseMessenger(IMessenger *m);
};
#endif
ENG_ASSERT_SIZE(IMessenger, 4);

// Object-ID manager.  24 pure virtuals + protected destructor (placeholders,
// see IMessenger).  vtable: [0..23] [24] ~IIDManager
#ifdef MESSAGENET_EXPORTS
// The DLL's view: names chosen from the implementation (IDManager.cpp), types exact
// (they decide the implementation's code).  Same slots as the client view below.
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
    // inline in the DLL's header: emitted by StdAfx.obj (0x10005ae0-0x10005b20)
    unsigned char SetCrtWorldAsLocalMachine() { return SetCrtWorld(GetLocalMachine()); }
    bool IsObjectServer() { return GetLocalMachine() == GetCrtWorld(); }
    bool IsWorldServer(unsigned char world) { return GetLocalMachine() == world; }
    friend class ::CSimData;
    friend struct CDefaultIDManager;    // MessageNetImpl.h
protected:
    static IIDManager *__cdecl I_CreateIDManager(unsigned int, unsigned char, unsigned int);
    static void __cdecl I_ReleaseIDManager(IIDManager *m);
};
ENG_ASSERT_SIZE(IIDManager, 4);
#else
class MSGNET_API IIDManager
{
public:
    // slot 0: sh3.exe message destructors call it with the object's SIDNet (by value)
    // when the ID is not nil, i.e. it releases/unregisters the ID.
    virtual void ReleaseID(SIDNet id) = 0;                  // ret 4
    virtual int  vf01(int a, int b, int c) = 0;             // ret 12
    virtual int  vf02(int a) = 0;                           // ret 4
    virtual int  vf03() = 0;                                // ret 0
    virtual int  vf04(int a, int b) = 0;                    // ret 8
    virtual unsigned char SetCrtWorld(unsigned char world) = 0;  // ret 4; used by SetCrtWorldAsLocalMachine; unsigned char per sh3.exe 0x4b2e80 (byte save/restore)
    virtual int  vf06(int a, int b, int c) = 0;             // ret 12
    virtual int  vf07() = 0;                                // ret 0
    virtual int  vf08() = 0;                                // ret 0
    virtual int  vf09(int a) = 0;                           // ret 4
    virtual int  vf10(int a) = 0;                           // ret 4
    virtual int  vf11(int a, int b) = 0;                    // ret 8
    virtual int  vf12(int a) = 0;                           // ret 4
    virtual int  vf13(int a, int b) = 0;                    // ret 8
    virtual int  vf14() = 0;                                // ret 0
    virtual int  vf15(int a) = 0;                           // ret 4
    virtual unsigned int GetLocalMachine() = 0;             // ret 0; used by SetCrtWorldAsLocalMachine
    virtual int  vf17(int a) = 0;                           // ret 4
    virtual bool vf18() = 0;                                // ret 0; CIDManager::IsServer (bool: only al defined)
    virtual SIDNet RegisterObject(IBaseObject *obj) = 0;    // ret 8 (hidden SIDNet return + obj); sh3.exe 0x4b2f1e
    virtual int  vf20(int a, int b, int c, int d) = 0;      // ret 16
    virtual IBaseObject *FindObject(SIDNet id) = 0;         // ret 4; sh3.exe MisNet OnSend/OnReceive
    virtual int  vf22(int a, int b) = 0;                    // ret 8
    virtual int  vf23(int a, int b, int c, int d) = 0;      // ret 16
protected:
    virtual ~IIDManager();
public:
    IIDManager();
    unsigned char SetCrtWorldAsLocalMachine();
    bool IsObjectServer();
    bool IsWorldServer(unsigned char world);
    friend class ::CSimData;    // SimData.dll 0x10014350 / 0x10014490 call the two statics below
protected:
    static IIDManager *__cdecl I_CreateIDManager(unsigned int, unsigned char, unsigned int);
    static void __cdecl I_ReleaseIDManager(IIDManager *m);
};
ENG_ASSERT_SIZE(IIDManager, 4);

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
