// StateMachine.cpp - StateMachine.dll (namespace SME): graph elements, the registry of
// scripted actions and their argument parser, and the state machine engine (classes
// of states with prioritised transitions; a transition fires when its condition action
// returns true and then runs its actions).  See re/docs/statemachine.md.
//
// Image: StateMachine.dll (build.json "image": "statemachine").  The DLL knows nothing about
// the game: sh3.exe and StateMachineCtl.act register the condition and execution actions
// (CAction subclasses) by name, load compiled state machine classes from memory (Load) and
// call IStateMachine::Update on their instances once per simulation step.
//
// Overview of the model:
//   CStateMachineClass  the description: a vector of CState, the initial state, and a handle
//                       (a heap cell holding the class pointer) shared with every instance so
//                       that a class can be reloaded under running instances
//                       (DetachInstances / AttachInstances).
//   CState              an ordered list of CTransition (sorted by priority) + user data.
//   CTransition         a condition call, a list of action calls, the target state.
//   CStateMachine       one running instance: current state, next state, running flag and a
//                       user pointer (the owner the actions work on).
// Update() -> Process(): the transitions of the current state are tried in order; the first
// whose condition action returns true runs its actions and makes its target the current
// state.  Only one transition fires per Update.
#include <string.h>
#include <stdlib.h>
#include "../Stability/Stability.h"
#include <windows.h>    // MIS-56: DllMain (Stability.h includes it only with STAB_ENABLED)
// In-memory input stream used to load state machine classes (vtable 0x1000d100).
// Read copies at most the bytes left; ReadString reads a NUL-terminated string of at most
// `max` characters and returns the number of bytes consumed (including the NUL).
class IInStream
{
public:
    IInStream() {}
    virtual void Release() = 0;
    virtual unsigned int Read(void *dst, unsigned int size) = 0;
    virtual unsigned int ReadString(char *dst, unsigned int max) = 0;
};

class CMemInStream : public IInStream
{
public:
    char        *m_pBase;     // +0x04
    char        *m_pCur;      // +0x08
    unsigned int m_nSize;     // +0x0C

    CMemInStream(void *data, unsigned int size);
    virtual void Release();
    virtual unsigned int Read(void *dst, unsigned int size);
    virtual unsigned int ReadString(char *dst, unsigned int max);
};

// FUNCTION: STATEMACHINE 0x10001000
void CMemInStream::Release()
{
    delete this;
}

// FUNCTION: STATEMACHINE 0x10001010
unsigned int CMemInStream::Read(void *dst, unsigned int size)
{
    unsigned int n = m_pCur + size > m_pBase + m_nSize ? m_pBase + m_nSize - m_pCur : size;
    memcpy(dst, m_pCur, n);
    m_pCur += n;
    return n;
}

// FUNCTION: STATEMACHINE 0x10001060
unsigned int CMemInStream::ReadString(char *dst, unsigned int max)
{
    unsigned int n;
    for (n = 0; n <= max; n++)
    {
        if (m_pCur >= m_pBase + m_nSize || !*m_pCur)
            break;
        STAB_DO(if (n >= max) { while (m_pCur < m_pBase + m_nSize && *m_pCur) m_pCur++; break; }) dst[n] = *m_pCur;   // MIS-41: dst[0..max-1] as 1.4b (0x10001085); a longer string is cut there and its rest skipped
        m_pCur++;
    }
    // one exit through a result local: the tail then computes n + 1 before m_pCur++
    // (with separate returns the increments are scheduled the other way round)
    unsigned int r;
    if (n > max || m_pCur == m_pBase + m_nSize)
    {
        STAB_SEL(dst[n ? n - 1 : 0], dst[n - 1]) = 0;   // MIS-41: terminator inside dst, no dst[-1]; A2-CPK-10: the last character is cut as in the original
        r = n;
    }
    else if (*m_pCur)
        r = n;
    else
    {
        dst[STAB_SEL(n < max ? n : max - 1, n)] = 0;   // MIS-41: a max-character string: terminator inside dst (1.4b 0x100010b8 writes dst[max])
        r = n + 1;
        m_pCur++;
    }
    return r;
}

// FUNCTION: STATEMACHINE 0x100010d0
CMemInStream::CMemInStream(void *data, unsigned int size)
{
    m_pBase = (char *)data;
    m_pCur = (char *)data;
    m_nSize = size;
}

// FUNCTION: STATEMACHINE 0x100010f0
IInStream *CreateMemInStream(void *data, unsigned int size)
{
    return new CMemInStream(data, size);
}

#include "StateMachine.h"
#include <string>
#include <map>
#include <vector>
#ifndef SH3_STL_PAD    // VC7.1: empty (VS2022: vs/shared/toolchain_check.h)
#define SH3_STL_PAD
#endif

namespace SME {

// --------------------------------------------------------------------- engine classes
// The order of the class definitions and of the action registry globals below fixes the
// order in which the vector/map templates are instantiated, and with it the order of the
// STL code in the end phase and the ICF survivors (re/docs/statemachine.md).
class CState;
class CStateMachineClass;
class CTransition;
class CStateMachine;

// An action call: the action (resolved lazily by name), its argument string.
struct SActionCall
{
    int         m_nAction;    // +0x00 index into the action vector, -1 = unresolved
    char       *m_pArgs;      // +0x04
    std::string m_name; SH3_STL_PAD       // +0x08

    SActionCall(int action, char *args, std::string name);
    ~SActionCall();
};

CAction *FindAction(SActionCall *call, int type);

// A transition (vtable 0x1000d234, 0x48 bytes): condition action, actions, target.
class CTransition : public CGraphElem
{
public:
    SActionCall                m_cond;       // +0x0C
    std::vector<SActionCall *> m_actions; SH3_STL_PAD    // +0x30
    CState                    *m_pTarget;    // +0x40
    unsigned int               m_nPriority;  // +0x44

    CTransition(CState *target, int action, char *args, char *name, int priority);
    virtual ~CTransition();
};

// A state machine class (vtable 0x1000d1f0, 0x28 bytes).
class CStateMachineClass : public IStateMachineClass
{
public:
    std::vector<CState *> m_states; SH3_STL_PAD     // +0x0C
    CState              *m_pInitial;    // +0x1C
    int                  m_nInitial;    // +0x20
    CStateMachineClass **m_ppHandle;    // +0x24

    CStateMachineClass();
    virtual ~CStateMachineClass();
    virtual IStateMachine *CreateInstance();
    virtual int AddStates(int count);
    virtual int AddTransition(int state, int target, char *cond, char *args, int prio, int mode);
    virtual bool AddAction(int state, int transition, char *action, char *args);
    virtual bool SetInitialState(int state);
    virtual int GetInitialState();
    virtual void SetStateData(int state, void *data);
    virtual void *GetStateData(int state);
    virtual bool SetTransitionTarget(int state, int transition, int target);
    virtual bool Load(void *data, unsigned int size);
    virtual IInstanceHandle *DetachInstances();
    virtual void AttachInstances(IInstanceHandle *handle);
    virtual bool Process(CStateMachine *sm);
};

// A registered action and the registration scope (CActionRegister) it belongs to.
struct ActionEntry
{
    CAction *first;
    int      second;
    ActionEntry(CAction *action, int reg);
};
typedef std::map<std::string, int> ActionNames;       // name -> index in the action vector
typedef std::vector<ActionEntry> ActionList;

// Deletes every registered action when the DLL is unloaded (its dtor is 0x10001eb0).
class CActionsCleanup
{
public:
    ~CActionsCleanup();
};

unsigned int s_dwInfoFlags;                 // 0x10010d00 bit 0: an action name is unresolved
static int s_nCurRegister;                  // 0x10010d04
static ActionNames s_condNames_0;             // 0x10010d08 (EActionType 0: conditions)
static ActionNames s_execNames;             // 0x10010d14 (EActionType 1)
static ActionList s_condActions_0;          // 0x10010d20
} // namespace SME
// At file scope: with every global in SME, the definition order that gives the original
// .bss layout would register the vectors' atexit thunks in the wrong order (cl-data-order.md).
static SME::ActionList s_execActions_3;     // 0x10010d30
namespace SME {
static CActionsCleanup s_cleanup;           // 0x10010d40
static int s_nNextClassID = 1;              // 0x10010050

// A state (vtable 0x1000d244, 0x20 bytes).
class CState : public CGraphElem
{
public:
    std::vector<CTransition *> m_transitions; SH3_STL_PAD   // +0x0C
    void                      *m_pData;         // +0x1C

    CState();
    virtual ~CState();
};

// Detached instance link (vtable 0x1000d160, 0x10 bytes). The public
// IInstanceHandle is only an opaque name for it: the unwind action of the
// ctor destroys a bare CGraphElem, so there is no class in between.
class CInstanceHandle : public CGraphElem
{
public:
    CStateMachineClass **m_ppClass;   // +0x0C

    CInstanceHandle(CStateMachineClass **pp);
    virtual ~CInstanceHandle();
    CStateMachineClass **Release();
};

// A running state machine (vtable 0x1000d1ac, 0x20 bytes).
class CStateMachine : public IStateMachine
{
public:
    CStateMachineClass **m_ppClass;   // +0x0C
    CState              *m_pState;    // +0x10
    CState              *m_pNext;     // +0x14
    bool                 m_bRunning;  // +0x18
    void                *m_pUser;     // +0x1C

    CStateMachine(CStateMachineClass **pp, int id);
    virtual ~CStateMachine();

    virtual void Start();
    virtual void Stop();
    virtual void Reset();
    virtual bool Update();
    virtual int GetStateIndex();
    virtual int GetNextStateIndex();
    virtual void *GetState();
    virtual void *GetNextState();
    virtual IStateMachineClass *GetClass();
    virtual void SetUserData(void *data);
    virtual void *GetUserData();
};

// FUNCTION: STATEMACHINE 0x100011b0
ActionEntry::ActionEntry(CAction *action, int reg)
{
    first = action;
    second = reg;
}

// Registers `action` under `name` in the condition (type 0) or execution (type 1) registry and
// tags it with the current registration scope (CActionRegister / RegisterManual).  A duplicate
// name is refused and the new action object is deleted.  The action's m_nID becomes its index
// in the registry vector; state machine calls cache that index (SActionCall::m_nAction).
// FUNCTION: STATEMACHINE 0x10004680
bool CAction::RegisterAction(char *name, CAction *action, EActionType type)
{
    if (!action || !name)
        return false;
    ActionNames &names = type == 0 ? s_condNames_0 : s_execNames;
    ActionList &actions = type == 0 ? s_condActions_0 : s_execActions_3;
    ActionNames::iterator it;
    it = names.find(name);
    if (it != names.end())
    {
        action->DeleteMe();
        return false;
    }
    actions.push_back(ActionEntry(action, s_nCurRegister));
    action->m_nID = actions.size() - 1;
    names[name] = action->m_nID;
    return true;
}

// Bit 0: some loaded state machine refers to an action name that is not registered (set by
// AddTransition/AddAction/FindAction, recomputed by UpdateInfoFlags).
// FUNCTION: STATEMACHINE 0x100011d0
unsigned int GetInfoFlags()
{
    return s_dwInfoFlags;
}

// A registration scope: actions registered while it lives carry its number and are deleted
// together by its destructor (or by UnRegisterActions with the number from RegisterManual).
// FUNCTION: STATEMACHINE 0x100011e0
CActionRegister::CActionRegister()
{
    m_nFirst = ++s_nCurRegister;
}

// FUNCTION: STATEMACHINE 0x10001200
int CAction::RegisterManual()
{
    return ++s_nCurRegister;
}

// Several definitions below precede their callees on purpose: cl defers a function that
// calls a not-yet-compiled one to the end of the object (re/docs/statemachine.md).

// FUNCTION: STATEMACHINE 0x10001830
IStateMachineClass::~IStateMachineClass()
{
}

// FUNCTION: STATEMACHINE 0x10001860
IStateMachine::~IStateMachine()
{
}

// FUNCTION: STATEMACHINE 0x10001210
CGraphElem::CGraphElem()
{
    m_nID = -1;
    m_pName = NULL;
}

// FUNCTION: STATEMACHINE 0x10001230
CGraphElem::~CGraphElem()
{
    if (m_pName)
        delete[] m_pName;
}

// FUNCTION: STATEMACHINE 0x10001250
void CGraphElem::SetName(char *name)
{
    if (m_pName)
        delete[] m_pName;
    m_pName = new char[strlen(name) + 1];
    strcpy(m_pName, name);
}

// FUNCTION: STATEMACHINE 0x100012a0
char *CGraphElem::GetName()
{
    return m_pName;
}

// FUNCTION: STATEMACHINE 0x100012b0
int CStateMachineClass::GetInitialState()
{
    return m_nInitial;
}

// Only inlined (into the CStateMachineClass ctor).  Defined here, not implicitly, because
// compiling it here emits the IStateMachineClass vftable ahead of CInstanceHandle's.
inline IStateMachineClass::IStateMachineClass()
{
}

// Detach/Attach let a class be replaced (e.g. reloaded) while instances run: Detach hands the
// shared handle cell to a token and nulls it (instances then see no class and stop updating);
// Attach on the new class adopts the cell and points it at itself, so the old instances now
// run the new class (Process resets an instance whose class ID changed).
// FUNCTION: STATEMACHINE 0x10001890
IInstanceHandle *CStateMachineClass::DetachInstances()
{
    CStateMachineClass **pp = m_ppHandle;
    m_ppHandle = NULL;
    CInstanceHandle *h = new CInstanceHandle(pp);
    *pp = NULL;
    return (IInstanceHandle *)h;
}

// FUNCTION: STATEMACHINE 0x100018f0
void CStateMachineClass::AttachInstances(IInstanceHandle *handle)
{
    CInstanceHandle *h = (CInstanceHandle *)handle;
    if (h && h->m_nID == 0x72d09d24)
    {
        if (m_ppHandle)
            delete m_ppHandle;
        m_ppHandle = h->Release();
        *m_ppHandle = this;
        delete h;
    }
}

// FUNCTION: STATEMACHINE 0x10001b10
IStateMachine *CStateMachineClass::CreateInstance()
{
    return new CStateMachine(m_ppHandle, m_nID);
}

// FUNCTION: STATEMACHINE 0x100012c0
CInstanceHandle::CInstanceHandle(CStateMachineClass **pp)
{
    m_ppClass = pp;
    if (m_ppClass && *m_ppClass)
        SetName((*m_ppClass)->GetName());
    m_nID = 0x72d09d24;
}

// FUNCTION: STATEMACHINE 0x10001330
CInstanceHandle::~CInstanceHandle()
{
    if (m_ppClass)
        delete m_ppClass;
}

// FUNCTION: STATEMACHINE 0x10001360
CStateMachineClass **CInstanceHandle::Release()
{
    CStateMachineClass **pp = m_ppClass;
    m_ppClass = NULL;
    return pp;
}

// FUNCTION: STATEMACHINE 0x10001950
CStateMachine::CStateMachine(CStateMachineClass **pp, int id)
{
    m_ppClass = pp;
    m_pState = (*pp)->m_pInitial;
    m_pNext = NULL;
    m_bRunning = false;
    m_pUser = NULL;
    m_nID = id;
}

// FUNCTION: STATEMACHINE 0x10001990
CStateMachine::~CStateMachine()
{
}

// FUNCTION: STATEMACHINE 0x100019a0
CArgsParser::CArgsParser(char *args)
{
    Assign(args);
}

// FUNCTION: STATEMACHINE 0x100019b0
int CArgsParser::GetIntParam(int index)
{
    if (index <= m_nParams && index > 0)
        return atoi(GetStringParam(index));
    return 0;
}

// FUNCTION: STATEMACHINE 0x100019e0
float CArgsParser::GetFloatParam(int index)
{
    if (index <= m_nParams && index > 0)
        return (float)atof(GetStringParam(index));
    return 0.0f;
}

// FUNCTION: STATEMACHINE 0x10001370
IStateMachineClass *CStateMachine::GetClass()
{
    return *m_ppClass;
}

// FUNCTION: STATEMACHINE 0x10001380
void CStateMachine::Start()
{
    m_bRunning = true;
}

// FUNCTION: STATEMACHINE 0x10001390
void CStateMachine::Stop()
{
    m_bRunning = false;
}

// FUNCTION: STATEMACHINE 0x100013a0
void CStateMachine::Reset()
{
    if (m_ppClass && *m_ppClass)
    {
        m_pState = (*m_ppClass)->m_pInitial;
        m_pNext = NULL;
        Start();
    }
}

// FUNCTION: STATEMACHINE 0x100013c0
bool CStateMachine::Update()
{
    if (m_pState && m_bRunning && m_ppClass && *m_ppClass)
        return (*m_ppClass)->Process(this);
    return false;
}

// FUNCTION: STATEMACHINE 0x100013f0
int CStateMachine::GetStateIndex()
{
    return m_pState ? m_pState->m_nID : -1;
}

// FUNCTION: STATEMACHINE 0x10001400
int CStateMachine::GetNextStateIndex()
{
    return m_pNext ? m_pNext->m_nID : -1;
}

// FUNCTION: STATEMACHINE 0x10001410
void *CStateMachine::GetState()
{
    return m_pState;
}

// FUNCTION: STATEMACHINE 0x10001420
void *CStateMachine::GetNextState()
{
    return m_pNext;
}

// FUNCTION: STATEMACHINE 0x10001430
void CStateMachine::SetUserData(void *data)
{
    m_pUser = data;
}

// FUNCTION: STATEMACHINE 0x10001440
void *CStateMachine::GetUserData()
{
    return m_pUser;
}

// Splits `args` at spaces and commas (any run of them) into at most 40 parameters.  The words
// point into one static 256-byte copy, so a later Assign (by any parser) overwrites them; the
// argument string must fit in 255 characters.
// FUNCTION: STATEMACHINE 0x10001450
void CArgsParser::Assign(char *args)
{
    static char s_argsBuffer[256];                             // 0x10010d48
    m_nParams = 0;
    if (!args)
        return;
    STAB_DO(StabCopy(s_argsBuffer, args, sizeof s_argsBuffer)) STAB_ORIG(strcpy(s_argsBuffer, args))   // MIS-42: 255 characters at most
    int state = 0;
    char *p = s_argsBuffer;
    while (*p)
    {
        switch (state)
        {
        case 0:
            if (*p == ' ' || *p == ',')
            {
                *p = 0;
                p++;
            }
            else
                state = 1;
            break;
        case 1:
            STAB_DO(if (m_nParams == 40) { *p = 0; break; }) m_apParams[m_nParams++] = p;   // MIS-42: m_apParams holds 40 (the rest of the string is dropped)
            state = 2;
            p++;
            break;
        case 2:
            if (*p == ' ' || *p == ',')
            {
                state = 0;
                *p = 0;
            }
            p++;
            break;
        }
    }
}

// FUNCTION: STATEMACHINE 0x100014f0
int CArgsParser::GetNoParams()
{
    return m_nParams;
}

// FUNCTION: STATEMACHINE 0x10001500
char *CArgsParser::GetStringParam(int index)
{
    if (index <= m_nParams && index > 0)
        return m_apParams[index - 1];
    return NULL;
}

// FUNCTION: STATEMACHINE 0x10001520
bool CArgsParser::IsString(int index, char *s)
{
    return s ? !strcmp(GetStringParam(index), s) : false;
}

// FUNCTION: STATEMACHINE 0x10001df0
void UpdateInfoFlags()
{
    ActionNames::iterator it;
    for (it = s_condNames_0.begin(); it != s_condNames_0.end(); ++it)
        if (it->second < 0)
        {
            s_dwInfoFlags |= 1;
            return;
        }
    for (it = s_execNames.begin(); it != s_execNames.end(); ++it)
        if (it->second < 0)
        {
            s_dwInfoFlags |= 1;
            return;
        }
    s_dwInfoFlags &= ~1;
}

} // namespace SME
// MIS-56: the DLL had no DllMain of its own (the CRT's default stub).  The CRT calls this one on
// DLL_PROCESS_DETACH before it runs the static destructors (s_cleanup), so the flag is set in time.
// lpReserved != NULL: process exit (ExitProcess), as opposed to a FreeLibrary.
static bool s_bProcessExit;
extern "C" BOOL WINAPI DllMain(HINSTANCE hModule, DWORD reason, LPVOID reserved)
{
    if (reason == DLL_PROCESS_DETACH && reserved)
        s_bProcessExit = true;
    return TRUE;
}
namespace SME {

// FUNCTION: STATEMACHINE 0x10001eb0
CActionsCleanup::~CActionsCleanup()
{
    STAB_RET(s_bProcessExit)     // MIS-56: at process exit the actions still registered belong to plugins detached before this DLL (RegisterManual actions of leaked controllers: their DeleteMe may use the plugin's torn-down statics); the process frees the memory anyway
    ActionList::iterator it;
    for (it = s_condActions_0.begin(); it != s_condActions_0.end(); ++it)
        if (it->first)
            it->first->DeleteMe();
    for (it = s_execActions_3.begin(); it != s_execActions_3.end(); ++it)
        if (it->first)
            it->first->DeleteMe();
}

// FUNCTION: STATEMACHINE 0x10001f00
CActionRegister::~CActionRegister()
{
    ActionList::iterator it;
    for (it = s_condActions_0.begin(); it != s_condActions_0.end(); ++it)
        if (it->first && it->second == m_nFirst)
        {
            it->first->DeleteMe();
            it->first = NULL;
        }
    for (it = s_execActions_3.begin(); it != s_execActions_3.end(); ++it)
        if (it->first && it->second == m_nFirst)
        {
            it->first->DeleteMe();
            it->first = NULL;
        }
}

// FUNCTION: STATEMACHINE 0x10001f70
bool CStateMachineClass::SetInitialState(int state)
{
    if (state >= 0 && state < (int)m_states.size())
    {
        m_nInitial = state;
        m_pInitial = m_states[state];
        return true;
    }
    return false;
}

// FUNCTION: STATEMACHINE 0x10001fb0
bool CStateMachineClass::SetTransitionTarget(int state, int transition, int target)
{
    if (state >= 0 && state < (int)m_states.size())
    {
        CState *s = m_states[state];
        if (target >= 0 && target < (int)m_states.size())
        {
            CState *t = m_states[target];
            if (STAB_SEL(transition >= 0 && transition < (int)s->m_transitions.size(), transition < (int)s->m_transitions.size()))   // MIS-40
            {
                s->m_transitions[transition]->m_pTarget = t;
                return true;
            }
        }
    }
    return false;
}

// Chunk tags of the binary state machine description.
enum
{
    TAG_TRANSITION = 0x596344fb,   // state, target, priority(?), cond, args
    TAG_NAME       = 0x423b410f,   // class name
    TAG_INITIAL    = 0x24ce7f70,   // initial state
    TAG_STATENAME  = 0x6cf46e74,   // state index, name
    TAG_STATES     = 0x73a2500a,   // number of states
    TAG_ACTION     = 0x7e03767b    // state, transition, action, args
};

// Builds the class from a binary description: a sequence of 4-byte tags, each followed by its
// fields (ints, NUL-terminated strings of at most 260 bytes).  States must come before the
// chunks that index them.  Note that a TAG_TRANSITION chunk's third int is passed as the
// `mode` (sort key) argument of AddTransition with prio 0.  Always returns false.
// FUNCTION: STATEMACHINE 0x10002030
bool CStateMachineClass::Load(void *data, unsigned int size)
{
    unsigned int tag;
    char name[260], args[260];
    IInStream *s = CreateMemInStream(data, size);
    while (s->Read(&tag, 4))
    {
        switch (tag)
        {
        case TAG_TRANSITION:
        {
            int state, target, prio;
            STAB_DO(state = -1) s->Read(&state, 4);   // MIS-39: a short read leaves an invalid index
            s->Read(&target, 4);
            s->Read(&prio, 4);
            s->ReadString(name, 260);
            s->ReadString(args, 260);
            AddTransition(state, target, name, args, 0, prio);
            break;
        }
        case TAG_NAME:
            s->ReadString(name, 260);
            SetName(name);
            break;
        case TAG_INITIAL:
        {
            int n;
            s->Read(&n, 4);
            SetInitialState(n);
            break;
        }
        case TAG_STATENAME:
        {
            int n;
            STAB_DO(n = -1) s->Read(&n, 4);   // MIS-39
            s->ReadString(name, 260);
            STAB_DO(if (n < 0 || n >= (int)m_states.size()) break) m_states[n]->SetName(name);   // MIS-39: index checked
            break;
        }
        case TAG_STATES:
        {
            int n;
            STAB_DO(n = -1) s->Read(&n, 4);   // MIS-39/MIS-51
            AddStates(n);
            break;
        }
        case TAG_ACTION:
        {
            int state, mode;
            STAB_DO(state = -1) s->Read(&state, 4);   // MIS-39
            s->Read(&mode, 4);
            s->ReadString(name, 260);
            s->ReadString(args, 260);
            AddAction(state, mode, name, args);
            break;
        }
        }
    }
    s->Release();
    return false;
}

// FUNCTION: STATEMACHINE 0x10002270
void CStateMachineClass::SetStateData(int state, void *data)
{
    if (state >= 0 && state < (int)m_states.size())
        m_states[state]->m_pData = data;
}

// FUNCTION: STATEMACHINE 0x100022b0
void *CStateMachineClass::GetStateData(int state)
{
    if (state >= 0 && state < (int)m_states.size())
        return m_states[state]->m_pData;
    return NULL;
}

// FUNCTION: STATEMACHINE 0x100024e0
SActionCall::~SActionCall()
{
    if (m_pArgs)
        delete[] m_pArgs;
}

// FUNCTION: STATEMACHINE 0x10003b30
CTransition::CTransition(CState *target, int action, char *args, char *name, int priority)
    : m_cond(action, args, std::string(name)), m_pTarget(target), m_nPriority(priority)
{
}

// FUNCTION: STATEMACHINE 0x10003be0
CState::CState()
{
    m_pData = NULL;
}

// FUNCTION: STATEMACHINE 0x100027d0
CTransition::~CTransition()
{
    for (std::vector<SActionCall *>::iterator it = m_actions.begin(); it != m_actions.end(); ++it)
        delete *it;
}

// FUNCTION: STATEMACHINE 0x10002840
CState::~CState()
{
    for (std::vector<CTransition *>::iterator it = m_transitions.begin(); it != m_transitions.end(); ++it)
        (*it)->DeleteMe();
}

// FUNCTION: STATEMACHINE 0x10003ff0
IStateMachineClass *IStateMachineClass::NewStateMachineClass()
{
    return new CStateMachineClass;
}

// FUNCTION: STATEMACHINE 0x10003c20
CStateMachineClass::CStateMachineClass()
{
    m_pInitial = NULL;
    m_nInitial = -1;
    m_ppHandle = new CStateMachineClass *;
    *m_ppHandle = this;
    m_nID = s_nNextClassID++;
}

// FUNCTION: STATEMACHINE 0x10002520
CStateMachineClass::~CStateMachineClass()
{
    STAB_DO(if (m_ppHandle) *m_ppHandle = NULL; m_ppHandle = NULL) if (m_ppHandle)   // MIS-47: instances keep the cell and see no class
        delete m_ppHandle;
    for (std::vector<CState *>::iterator it = m_states.begin(); it != m_states.end(); ++it)
        (*it)->DeleteMe();
}

// FUNCTION: STATEMACHINE 0x10002c80
SActionCall::SActionCall(int action, char *args, std::string name)
    : m_nAction(action), m_pArgs(NULL)
{
    m_name = name;
    if (args)
    {
        m_pArgs = new char[strlen(args) + 1];
        strcpy(m_pArgs, args);
    }
}

// One step of instance `sm`: if the class was replaced under it (ID mismatch) the instance is
// reset to the initial state first.  The transitions of the current state are tried in their
// stored order; m_pNext is set to each candidate's target before its condition runs, so a
// condition action can read where the transition would go.  The first condition returning true
// runs that transition's actions (owner = the instance) and moves to the target (NULL target:
// the machine has no current state any more and stops updating).  Returns whether one fired.
// FUNCTION: STATEMACHINE 0x10002d40
bool CStateMachineClass::Process(CStateMachine *sm)
{
    if (sm->m_nID != m_nID)
    {
        sm->Reset();
        sm->m_nID = m_nID;
    }
    CState *state = sm->m_pState;
    bool fired = false;
    if (!state)
        return false;
    for (std::vector<CTransition *>::iterator it = state->m_transitions.begin();
         it != state->m_transitions.end(); ++it)
    {
        CTransition *stabTr = *it; CTransition **stabBegin = &state->m_transitions[0];     // MIS-46 / A2-CPK-12: the transition itself and the vector's storage, taken before the condition runs (no member-offset arithmetic)
        SActionCall *cond = &(*it)->m_cond;
        CAction *a = cond->m_nAction >= 0 ? s_condActions_0[cond->m_nAction].first : FindAction(cond, 0);
        if (!a && cond->m_nAction >= 0)
            a = FindAction(cond, 0);
        sm->m_pNext = (*it)->m_pTarget;
        if (a && a->Execute(sm, cond->m_pArgs))
        {
            std::vector<SActionCall *> &acts = STAB_SEL(&state->m_transitions[0] != stabBegin ? stabTr->m_actions : (*it)->m_actions, (*it)->m_actions);   // MIS-46: 1.4b re-reads *it (0x10002de8); the saved transition only when the condition reallocated the vector (it dangles)
            for (std::vector<SActionCall *>::iterator ai = acts.begin(); ai != acts.end(); ++ai)
            {
                SActionCall *c = *ai;
                CAction *x = c->m_nAction >= 0 ? s_execActions_3[c->m_nAction].first : FindAction(c, 1);
                if (x || (c->m_nAction >= 0 && (x = FindAction(c, 1)) != NULL))
                    x->Execute(sm, c->m_pArgs);
            }
            sm->m_pState = sm->m_pNext;
            fired = true;
            break;
        }
    }
    return fired;
}

// Resolves the action of a call by name (type 0: conditions, 1: actions).
// FUNCTION: STATEMACHINE 0x10002a30
CAction *FindAction(SActionCall *call, int type)
{
    ActionNames &names = type == 0 ? s_condNames_0 : s_execNames;
    ActionList &actions = type == 0 ? s_condActions_0 : s_execActions_3;
    ActionNames::iterator it;
    if ((it = names.find(call->m_name)) == names.end())
    {
        call->m_nAction = -1;
        s_dwInfoFlags |= 1;
    }
    else
        call->m_nAction = it->second;
    if (call->m_nAction >= 0)
        return actions[call->m_nAction].first;
    return NULL;
}

// Removes the name that maps to action index `id`.
// FUNCTION: STATEMACHINE 0x100036f0
void EraseActionName(ActionNames &names, int id)
{
    for (ActionNames::iterator it = names.begin(); it != names.end(); ++it)
        if (it->second == id)
        {
            names.erase(it);
            return;
        }
}

// FUNCTION: STATEMACHINE 0x10003740
bool CAction::UnRegisterAction(CAction *action)
{
    if (!action)
        return false;
    ActionList::iterator it;
    for (it = s_condActions_0.begin(); it != s_condActions_0.end(); ++it)
        if (it->first == action)
        {
            EraseActionName(s_condNames_0, it->first->m_nID);
            it->first->DeleteMe();
            it->first = NULL;
            return true;
        }
    for (it = s_execActions_3.begin(); it != s_execActions_3.end(); ++it)
        if (it->first == action)
        {
            EraseActionName(s_execNames, it->first->m_nID);
            it->first->DeleteMe();
            it->first = NULL;
            return true;
        }
    return false;
}

// FUNCTION: STATEMACHINE 0x100037c0
bool CAction::UnRegisterActions(int reg)
{
    bool done = false;
    if (reg > 0)
    {
        ActionList::iterator it;
        for (it = s_condActions_0.begin(); it != s_condActions_0.end(); ++it)
            if (it->second == reg && it->first)
            {
                EraseActionName(s_condNames_0, it->first->m_nID);
                it->first->DeleteMe();
                it->first = NULL;
                done = true;
            }
        for (it = s_execActions_3.begin(); it != s_execActions_3.end(); ++it)
            if (it->second == reg && it->first)
            {
                EraseActionName(s_execNames, it->first->m_nID);
                it->first->DeleteMe();
                it->first = NULL;
                done = true;
            }
    }
    return done;
}

// FUNCTION: STATEMACHINE 0x10003ca0
int CStateMachineClass::AddStates(int count)
{
    if (STAB_SEL(count < 1 || count > 65536, count < 1))   // MIS-51
        return -1;
    m_states.reserve(m_states.size() + count);
    CState *s;
    for (int i = 0; i < count; i++)
    {
        s = new CState;
        s->m_nID = m_states.size();
        m_states.push_back(s);
    }
    return s->m_nID;
}

// Adds a transition from `state` to `target` (-1: none) with condition action `cond`.  `mode`
// is the transition's sort key (m_nPriority): with prio 0 it goes before the first transition of
// a higher key, with prio 1 before the first of an equal or higher key; mode 1000 with prio 0
// simply appends.  Returns the new transition's index (its m_nID; the IDs of the transitions
// after an insertion point are not renumbered), -1 on bad arguments.  An unknown condition name
// is kept by name and resolved when the transition is first tried.
// FUNCTION: STATEMACHINE 0x10004050
int CStateMachineClass::AddTransition(int state, int target, char *cond, char *args, int prio, int mode)
{
    if (!cond)
        return -1;
    if (state < 0 || state >= (int)m_states.size())
        return -1;
    CState *s = m_states[state];
    CState *t;
    if (target == -1)
        t = NULL;
    else if (target < 0 || target >= (int)m_states.size())
        return -1;
    else
        t = m_states[target];
    int action;
    ActionNames::iterator it;
    it = s_condNames_0.find(cond);
    if (it == s_condNames_0.end())
    {
        action = -1;
        s_dwInfoFlags |= 1;
    }
    else
        action = it->second;
    CTransition *tr = new CTransition(t, action, args, cond, mode);
    if (mode == 1000 && prio == 0)
    {
        tr->m_nID = s->m_transitions.size();
        s->m_transitions.push_back(tr);
        return tr->m_nID;
    }
    int i = 0;
    std::vector<CTransition *>::iterator ti;
    for (ti = s->m_transitions.begin(); ti != s->m_transitions.end(); ++ti, ++i)
        if (prio == 1 ? (*ti)->m_nPriority >= (unsigned int)mode : (unsigned int)mode < (*ti)->m_nPriority)
        {
            tr->m_nID = i;
            s->m_transitions.insert(ti, tr);
            return tr->m_nID;
        }
    tr->m_nID = i;
    s->m_transitions.push_back(tr);
    return tr->m_nID;
}

// FUNCTION: STATEMACHINE 0x10004250
bool CStateMachineClass::AddAction(int state, int transition, char *action, char *args)
{
    if (!action)
        return false;
    if (STAB_SEL(state < 0 || state >= (int)m_states.size(), state >= (int)m_states.size()))   // MIS-40
        return false;
    CState *s = m_states[state];
    if (STAB_SEL(transition < 0 || transition >= (int)s->m_transitions.size(), transition >= (int)s->m_transitions.size()))   // MIS-40
        return false;
    int index;
    ActionNames::iterator it;
    it = s_execNames.find(action);
    if (it == s_execNames.end())
    {
        index = -1;
        s_dwInfoFlags |= 1;
    }
    else
        index = it->second;
    CTransition *tr = s->m_transitions[transition];
    SActionCall *call = new SActionCall(index, args, action);
    tr->m_actions.push_back(call);
    return true;
}

} // namespace SME

// Compiler-generated members of the exported classes:
// FUNCTION: STATEMACHINE 0x10001120
// ?DeleteMe@CGraphElem@SME@@UAEXXZ
// FUNCTION: STATEMACHINE 0x10001130
// ??0CGraphElem@SME@@QAE@ABV01@@Z
// FUNCTION: STATEMACHINE 0x10001150
// ??4CGraphElem@SME@@QAEAAV01@ABV01@@Z
// FUNCTION: STATEMACHINE 0x10001170
// ??4CActionRegister@SME@@QAEAAV01@ABV01@@Z
// FUNCTION: STATEMACHINE 0x10001180
// ??4CArgsParser@SME@@QAEAAV01@ABV01@@Z
// FUNCTION: STATEMACHINE 0x10001b00
// ??_FCArgsParser@SME@@QAEXXZ
