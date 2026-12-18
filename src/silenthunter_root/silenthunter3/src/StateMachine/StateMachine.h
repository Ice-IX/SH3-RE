// StateMachine.h - public interface of StateMachine.dll (namespace SME: state machine graph elements, scripted actions and their argument parser).  Original header name unknown.  CGraphElem, CArgsParser and CActionRegister are imported by sh3.exe with __declspec(dllimport).  CAction is NOT a dllimport class (its vftable is not exported); only its static members are imported.
// CAction does not override DeleteMe: sh3.exe's SoundSM.obj loads the import ?DeleteMe@CGraphElem@SME@@UAEXXZ between SetName and ??0CGraphElem (slot 1 of CAction's own vftable, a COMDAT the linker drops: re/archive/docs/sh3exe-link.md), and StateMachineCtl's registered CFakeAction has CGraphElem::DeleteMe in slot 1.  Each concrete action class has its own `delete this` (one folded copy per image).  Transitional: only the sh3.exe projects define SME_ACTION_PLAIN (build.json); the DLL projects still take the override from CAction until their action classes declare it.
#ifdef SME_ACTION_PLAIN
#define SME_ACTION_DELETEME
#else
#define SME_ACTION_DELETEME virtual void DeleteMe() { delete this; }
#endif
#ifndef STATEMACHINE_STATEMACHINE_H
#define STATEMACHINE_STATEMACHINE_H

#if _MSC_VER > 1000
#pragma once
#endif

#ifdef STATEMACHINE_EXPORTS
#define SME_API __declspec(dllexport)
#else
#define SME_API __declspec(dllimport)
#endif
#ifndef ENG_STATIC_ASSERT   // compile-time checks usable by VC7.1 (no static_assert).  D10 (docs/modernization/STAGE3C_WORKPLAN.md): ENG_ASSERT_SIZE / _OFFSET = the in-memory x86 layout, checked on x86 only; ENG_ASSERT_ARCH(sizeof / offsetof, x86, x64) = checked on both (save / network / mod structures, our modules' interfaces)
#define ENG_CAT2_(a, b) a##b
#define ENG_CAT_(a, b) ENG_CAT2_(a, b)
#define ENG_STATIC_ASSERT(cond) typedef char ENG_CAT_(eng_static_assert_, __LINE__)[(cond) ? 1 : -1]
#define ENG_ASSERT_SIZE(type, size) ENG_STATIC_ASSERT(sizeof(void *) != 4 || sizeof(type) == (size))
#define ENG_ASSERT_OFFSET(type, member, off) ENG_STATIC_ASSERT(sizeof(void *) != 4 || offsetof(type, member) == (off))
#define ENG_ASSERT_ARCH(value, x86, x64) ENG_STATIC_ASSERT((value) == (sizeof(void *) == 4 ? (x86) : (x64)))
#endif
#ifndef ENG_NO_IMPLICIT_MOVE   // as Kernel.h: no exported implicit move members under VS2022 (stage 3a)
#if defined(_MSC_VER) && _MSC_VER >= 1900
#define ENG_NO_IMPLICIT_MOVE(T) T &operator=(const T &) = default;
#else
#define ENG_NO_IMPLICIT_MOVE(T)
#endif
#endif
#include <stddef.h>

namespace SME {

enum EActionType { EActionType_0 = 0, EActionType_1 = 1 };   // sh3.exe registers with 0 and 1

// Named graph element.  vtable: [0] ~CGraphElem [1] DeleteMe [2] SetName [3] GetName
class SME_API CGraphElem
{
public:
    int   m_nID;          // +0x04  -1
    char *m_pName;        // +0x08

    CGraphElem();
    virtual ~CGraphElem();
#ifdef STATEMACHINE_EXPORTS
    // in-class in the DLL (0x10001120); sh3.exe imports the exported copy
    virtual void DeleteMe() { delete this; }
#else
    virtual void DeleteMe();
#endif
    virtual void SetName(char *name);
    virtual char *GetName();
};
ENG_ASSERT_SIZE(CGraphElem, 0xC);

class CArgsParser;

// Scripted action (sh3.exe derives ~40 of them, 0xC bytes each).
// vtable: CGraphElem + [4] Execute (pure, 2 arguments, returns bool).
class CAction : public CGraphElem
{
public:
    SME_ACTION_DELETEME                                     // see the head of the file
    virtual bool Execute(void *owner, char *args) = 0;       // name/types reconstructed

    SME_API static bool __cdecl RegisterAction(char *name, CAction *action, EActionType type);
    SME_API static bool __cdecl UnRegisterAction(CAction *action);
    SME_API static bool __cdecl UnRegisterActions(int);
    SME_API static int __cdecl RegisterManual();
};

// RAII registration scope for actions.
class SME_API CActionRegister
{
public:
    int m_nFirst;           // +0x00

    CActionRegister();
    ~CActionRegister();
};
ENG_ASSERT_SIZE(CActionRegister, 4);

// Splits an argument string into up to 40 parameters (1-based access).
class SME_API CArgsParser
{
public: ENG_NO_IMPLICIT_MOVE(CArgsParser)
    char *m_apParams[40];   // +0x00
    int   m_nParams;        // +0xA0

    CArgsParser(char *args = 0);
    void Assign(char *args);
    int GetNoParams();
    char *GetStringParam(int index);
    int GetIntParam(int index);
    float GetFloatParam(int index);
    bool IsString(int index, char *s);
};
ENG_ASSERT_SIZE(CArgsParser, 0xA4);


class IStateMachineClass;
class IInstanceHandle;

// A running state machine (an instance of an IStateMachineClass).
// vtable 0x1000d170: CGraphElem + [4..14] (names reconstructed)
class IStateMachine : public CGraphElem
{
public:
    // implicit ctor; the dtor is out of line (StateMachine.cpp) and is called, not inlined,
    // by the implementation's dtor
    virtual ~IStateMachine();
    virtual void Start() = 0;                          // [4]
    virtual void Stop() = 0;                           // [5]
    virtual void Reset() = 0;                          // [6]
    virtual bool Update() = 0;                         // [7]
    virtual int GetStateIndex() = 0;                   // [8]
    virtual int GetNextStateIndex() = 0;               // [9]
    virtual void *GetState() = 0;                      // [10]
    virtual void *GetNextState() = 0;                  // [11]
    virtual IStateMachineClass *GetClass() = 0;        // [12]
    virtual void SetUserData(void *data) = 0;          // [13]
    virtual void *GetUserData() = 0;                   // [14]
};

// A state machine description (states, transitions with condition actions and
// actions).  vtable 0x1000d120: CGraphElem + [4..15] (names reconstructed)
class IStateMachineClass : public CGraphElem
{
public:
#ifdef STATEMACHINE_EXPORTS
    IStateMachineClass();              // inline, defined in StateMachine.cpp (vftable order)
#endif
    virtual ~IStateMachineClass();     // out of line, see IStateMachine
    virtual IStateMachine *CreateInstance() = 0;                                        // [4]
    virtual int AddStates(int count) = 0;                                              // [5]
    virtual int AddTransition(int state, int target, char *cond, char *args, int prio, int mode) = 0;   // [6]
    virtual bool AddAction(int state, int transition, char *action, char *args) = 0;   // [7]
    virtual bool SetInitialState(int state) = 0;                                       // [8]
    virtual int GetInitialState() = 0;                                                 // [9]
    virtual void SetStateData(int state, void *data) = 0;                              // [10]
    virtual void *GetStateData(int state) = 0;                                         // [11]
    virtual bool SetTransitionTarget(int state, int transition, int target) = 0;       // [12]
    virtual bool Load(void *data, unsigned int size) = 0;                              // [13]
    virtual IInstanceHandle *DetachInstances() = 0;                                    // [14]
    virtual void AttachInstances(IInstanceHandle *handle) = 0;                         // [15]

    SME_API static IStateMachineClass *__cdecl NewStateMachineClass();
};

SME_API unsigned int GetInfoFlags();
SME_API void UpdateInfoFlags();

} // namespace SME

#endif // STATEMACHINE_STATEMACHINE_H
