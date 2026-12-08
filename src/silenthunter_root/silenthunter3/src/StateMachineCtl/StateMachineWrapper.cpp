// StateMachineWrapper.cpp - the render controller that runs an object's state machine, the
// loaded graphs ("StateMachineClass" instances) and the "reload" console command
// (StateMachineCtl.act, sixth object, 0x10003da0-0x100050af; name not attested).
#include "StdAfx.h"
#include <string.h>
#include <map>
#include <string>
#include "StateMachineCtl.h"
#include "../Kernel/EngOperators.h"
#include "../Stability/Stability.h"
#define MSG_GET_WRAPPER  0xA18916D4
#define MSG_GET_CONSOLE  0x3918B496
#define INIT_ID_CONSOLE  0x544533B4

int g_nDebugWrappers;               // wrappers that show their debug text

// A loaded graph: the global list holds one per state machine class (Load reads the graph).
class StateMachineClassInst : public sRuntimeInstance
{
public:
    SME::IStateMachineClass *m_pClass;  // +0x18

    StateMachineClassInst(sRuntimeInstance **list) : sRuntimeInstance(list) { m_pClass = 0; }
    StateMachineClassInst(StateMachineClassInst &other) : sRuntimeInstance(other) { m_pClass = 0; }
    virtual __forceinline ~StateMachineClassInst() { if (m_pClass) m_pClass->DeleteMe(); }
    virtual unsigned int GetClassID() { return STATEMACHINECLASS_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == STATEMACHINECLASS_CLASSID || sRuntimeInstance::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new StateMachineClassInst(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual int Load(char *data, int size);
};

class StateMachineClassClass : public sRuntimeClass
{
public:
    StateMachineClassClass(char *name) : sRuntimeClass(name, 0, (RuntimeCategory)0) {}
    virtual unsigned int GetClassID() { return STATEMACHINECLASS_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int) { return new StateMachineClassInst(list); }
};

// A dummy geometry for objects without one (the wrapper's object is rendered for its AfterRender).
class CDummyGeometry : public sGeometry
{
public:
    CDummyGeometry() : sGeometry(0) {}
};

// Console interfaces (GameConsole, Message(0x3918B496)); names reconstructed.
class IConsoleCmd;
class IConsole
{
public:
    virtual void vf00() = 0;
    virtual void vf01() = 0;
    virtual void Register(char *name, IConsoleCmd *cmd) = 0;
    virtual void Unregister(char *name, IConsoleCmd *cmd) = 0;
};
class IConsoleOut
{
public:
    virtual void vf00() = 0;
    virtual void Print(char *text) = 0;
};
class IConsoleCmd
{
public:
    virtual ~IConsoleCmd() {}
    virtual int Execute(int &argc, char **argv, IConsoleOut *out) = 0;
    virtual char *GetHelp() { return 0; }
};
class CConsoleCmd : public IConsoleCmd
{
public:
    utl::CString m_name;            // +0x04
    utl::CString m_help;            // +0x10
    IConsole    *m_pConsole;        // +0x1C

    __forceinline CConsoleCmd(char *name, char *help, IConsole *console)
    {
        m_name = name;
        m_help = help;
        m_pConsole = console;
        console->Register((char *)m_name.m_pBuf, this);
    }
    virtual ~CConsoleCmd()
    {
        if (m_pConsole)
            m_pConsole->Unregister((char *)m_name.m_pBuf, this);
    }
    virtual char *GetHelp() { return m_help.m_pBuf; }
};

// "reload <filename.grf> <graphName1_ToReplace> ...": reloads graphs and moves the running
// state machines of the replaced graphs to the new ones.
class CReloadCmd : public CConsoleCmd
{
public:
    __forceinline CReloadCmd(IConsole *console) : CConsoleCmd("reload", "Reload graphs.\n\tUsage:\n\treload <filename.grf> <graphName1_ToReplace> <graphName2_ToReplace> ...\n", console) {}
    virtual int Execute(int &argc, char **argv, IConsoleOut *out);
};

// Registers the console command once the game console exists (Utils.dll init manager).
class CConsoleInit : public IInit
{
public:
    CReloadCmd *m_pCmd;

    CConsoleInit() : m_pCmd(0) { IManagerInit::GetInitManager()->Register(this, INIT_ID_CONSOLE, 1); }
    ~CConsoleInit() { if (m_pCmd) delete m_pCmd; }
    virtual bool Init();
    virtual bool Uninit(int)
    {
        bool had = m_pCmd != 0;
        if (m_pCmd)
            delete m_pCmd;
        m_pCmd = 0;
        return had;
    }
};

// FUNCTION: STATEMACHINECTL 0x10003db0
// ??1CConsoleCmd (in-class; out of line for ??_GCReloadCmd)

// FUNCTION: STATEMACHINECTL 0x10003e00
StateMachineWrapper::StateMachineWrapper(sRuntimeInstance **list, sObject *owner) : sRenderController(list)
{
    m_bLoaded = false;
    m_bPaused = false;
    m_pMachine = 0;
    m_nDebugLines = 0;
    m_bDebugInit = false;
    m_pDebugObj = 0;
    m_nDebugKey = 0;
    m_bDebugDefault = false;
    m_bFinished = false;
    m_bShowDebug = false;
    m_szGraph[0] = 0;
    m_szState[0] = 0;
    m_nRetries = 4;
    m_bFirst = true;
}

// FUNCTION: STATEMACHINECTL 0x10003ea0
void StateMachineWrapper::SetParams(char *graph, int debugKey, bool debugDefault)
{
    if (graph)
        strcpy(m_szGraph, graph);
    m_nDebugKey = debugKey;
    m_bDebugDefault = debugDefault;
}

class StateMachineWrapperClass : public CRuntimeProps
{
public:
    StateMachineWrapperClass();
    virtual unsigned int GetClassID() { return STATEMACHINEWRAPPER_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int) { return new StateMachineWrapper(list, (sObject *)id0); }
};
extern StateMachineWrapperClass g_StateMachineWrapperClass;
StateMachineClassClass g_StateMachineClassClass("StateMachineClass");

// FUNCTION: STATEMACHINECTL 0x10003ee0
sRuntimeClass *StateMachineWrapper::GetRuntimeClass() { return &g_StateMachineWrapperClass; }

// FUNCTION: STATEMACHINECTL 0x10003f30
int StateMachineWrapper::Message(int msg, unsigned int p1, unsigned int p2) { return msg == (int)MSG_GET_WRAPPER ? (int)this : 0; }

// FUNCTION: STATEMACHINECTL 0x10003f50
void StateMachineWrapper::Reset()
{
    sController::Reset();
    if (m_pMachine)
        m_pMachine->Reset();
    m_bFinished = false;
    m_bLoaded = false;
    m_bPaused = false;
    m_bShowDebug = false;
}

// FUNCTION: STATEMACHINECTL 0x10003f80
bool StateMachineWrapper::Restart()
{
    if (m_pMachine)
        m_pMachine->Start();
    return m_pMachine ? true : false;
}

extern StateMachineClassClass g_StateMachineClassClass;

// FUNCTION: STATEMACHINECTL 0x10004010
sRuntimeClass *StateMachineClassInst::GetRuntimeClass() { return &g_StateMachineClassClass; }

// FUNCTION: STATEMACHINECTL 0x10004020
int StateMachineClassInst::Load(char *data, int size)
{
    if (!m_pClass)
        m_pClass = SME::IStateMachineClass::NewStateMachineClass();
    if (m_pClass)
        m_pClass->Load(data, size);
    return size;
}

// FUNCTION: STATEMACHINECTL 0x100041e0
StateMachineWrapperClass::StateMachineWrapperClass()
{
    ExportClass("StateMachineWrapper", "StateMachineCtl controller.", (RuntimeCategory)1001,
        new CStrProp("GraphName", "Name of the graph used by the state machine", (void *)offsetof(StateMachineWrapper, m_szGraph), 0x40,
        new CCopyProp("ShowDebug", "input", "Key code", (void *)offsetof(StateMachineWrapper, m_nDebugKey), 4,
        new CCopyProp("DebugDefault", "bool", "Initially show debug", (void *)offsetof(StateMachineWrapper, m_bDebugDefault), 1, 0))));
}
ENG_ASSERT_OFFSET(StateMachineWrapper, m_szGraph, 0x4a);
ENG_ASSERT_OFFSET(StateMachineWrapper, m_nDebugKey, 0xdc);
ENG_ASSERT_OFFSET(StateMachineWrapper, m_bDebugDefault, 0xe0);
StateMachineWrapperClass g_StateMachineWrapperClass;

// FUNCTION: STATEMACHINECTL 0x10004330
__forceinline StateMachineWrapper::~StateMachineWrapper()
{
    if (m_pMachine)
        m_pMachine->DeleteMe();
    if (m_bShowDebug) {
        if (--g_nDebugWrappers < 0)
            g_nDebugWrappers = 0;
    }
}

// FUNCTION: STATEMACHINECTL 0x10004390
StateMachineWrapper::StateMachineWrapper(StateMachineWrapper &other) : sRenderController(other)
{
    m_bLoaded = false;
    m_nRetries = 4;
    m_bFirst = true;
    m_bPaused = false;
    m_pMachine = 0;
    m_nDebugLines = 0;
    m_bDebugInit = false;
    m_pDebugObj = 0;
    m_nDebugKey = 0;
    m_bDebugDefault = false;
    m_bFinished = false;
    m_bShowDebug = false;
    strcpy(m_szGraph, other.m_szGraph);
    m_szState[0] = 0;
}

// Per-frame update (dt: frame time).  Until the graph is found, each frame retries Load; after 4
// failed attempts the wrapper goes idle for good (it then no longer updates its own child
// controllers either).  Once loaded, the state machine gets one Update per frame (m_bFinished:
// no transition fired this frame), and the ShowDebug key toggles the debug display on its press edge.
// FUNCTION: STATEMACHINECTL 0x10004410
void StateMachineWrapper::Action(float dt)
{
    if (m_nRetries <= 0) {
        if (m_bFirst)
            m_bFirst = false;
        return;
    }
    for (sController *c = controllers; c; ) {
        sController *next = (sController *)c->next;
        c->Action(dt);
        c = next;
    }
    if (m_bPaused)
        return;
    if (!m_bLoaded) {
        Load();
        return;
    }
    if (m_pMachine)
        m_bFinished = !m_pMachine->Update();
    STAB_RET((unsigned)m_nDebugKey >= 256) if (sInput::Input->keys[m_nDebugKey] != 0.0f && sInput::Input->prevKeys[m_nDebugKey] == 0.0f)   // MIS-50: keys[256]
        ToggleDebug();
}

// FUNCTION: STATEMACHINECTL 0x10003ef0
inline void StateMachineWrapper::ToggleDebug()
{
    m_bShowDebug = !m_bShowDebug;
    if (m_bShowDebug)
        g_nDebugWrappers++;
    else
        g_nDebugWrappers--;
}

// Finds the loaded graph whose class name equals GraphName among the global "StateMachineClass"
// instances (created when the engine loads a graph file), creates a running instance of it with
// the controlled object as user data and starts it.  An object without geometry gets an empty
// one so that it takes part in rendering (see CDummyGeometry).
// FUNCTION: STATEMACHINECTL 0x100044d0
bool StateMachineWrapper::Load()
{
    sObject *obj = (sObject *)target;
    if (m_bDebugDefault)
        ToggleDebug();
    if (!m_pMachine) {
        StateMachineClassInst *found = 0;
        for (sRuntimeInstance *inst = sRuntimeInstance::globallist; inst; inst = (sRuntimeInstance *)found->next) {
            found = (StateMachineClassInst *)inst->FindByID(0, STATEMACHINECLASS_CLASSID, 0);
            if (!found)
                break;
            if (found->m_pClass) {
                char *name = found->m_pClass->GetName();
                if (name && !strcmp(name, m_szGraph))
                    goto have;
            }
        }
notfound:
        m_nRetries--;
        return false;
have:
        SME::IStateMachineClass *cls = found->m_pClass;
        if (!cls)
            goto notfound;
        m_pMachine = cls->CreateInstance();
        m_pMachine->SetUserData(target);
        m_pMachine->Start();
    }
    if (obj && !obj->geometry) {
        CDummyGeometry *geom = new CDummyGeometry;
        obj->geometry = geom;
        geom->refcount++;
    }
    m_bLoaded = m_pMachine != 0;
    return m_bLoaded;
}

// FUNCTION: STATEMACHINECTL 0x100046a0
bool CConsoleInit::Init()
{
    sRuntimeInstance *gc = sRuntimeClass::Create("GameConsole", 0, 0, 0);
    if (gc) {
        IConsole *console = (IConsole *)gc->Message(MSG_GET_CONSOLE, 0, 0);
        if (console) {
            m_pCmd = new CReloadCmd(console);
            return true;
        }
    }
    return false;
}

// FUNCTION: STATEMACHINECTL 0x10004830
sRuntimeInstance *StateMachineWrapper::Clone() { return new StateMachineWrapper(*this); }

typedef std::map<std::string, SME::IInstanceHandle *> HandleMap;

// The console's "reload": for every graph name given, detaches the running instances from the
// loaded class (SME DetachInstances) and deletes the class; then asks the game object (global
// repository key 'emag') with message 'grem' to load argv[0] (by the usage text, the .grf file);
// finally re-attaches each saved instance set to the newly loaded class of the same name, so the
// running characters continue on the new graph.
// FUNCTION: STATEMACHINECTL 0x10004d90
int CReloadCmd::Execute(int &argc, char **argv, IConsoleOut *out)
{
    sVirtual *game = sAssocTable::GlobalRepository.GetPtr('emag');
    if (!game)
        return 0;
    if (argc <= 1) {
        out->Print(GetHelp());
        return 0;
    }
    HandleMap handles;
    for (int i = 1; i < argc; i++) {
        if (!argv[i])
            continue;
        StateMachineClassInst *found = 0;
        for (sRuntimeInstance *inst = sRuntimeInstance::globallist; inst; inst = (sRuntimeInstance *)found->next) {
            found = (StateMachineClassInst *)inst->FindByID(0, STATEMACHINECLASS_CLASSID, 0);
            if (!found)
                break;
            char *name;
            SME::IInstanceHandle *handle;
            if (found->m_pClass && (name = found->m_pClass->GetName()) != 0 && !strcmp(name, argv[i]) &&
                (handle = found->m_pClass->DetachInstances()) != 0) {
                found->Remove();
                delete found;
                HandleMap::iterator it = handles.find(STAB_SEL(argv[i], name));   // MIS-43: name was freed with the class; argv[i] is the same string
                if (it == handles.end())
                    handles.insert(HandleMap::value_type(STAB_SEL(argv[i], name), handle));   // MIS-43
                break;
            }
        }
    }
    game->Message('grem', (unsigned int)argv[0], 0);
    for (HandleMap::iterator it = handles.begin(); it != handles.end(); ++it) {
        StateMachineClassInst *found = 0;
        for (sRuntimeInstance *inst = sRuntimeInstance::globallist; inst; inst = (sRuntimeInstance *)found->next) {
            found = (StateMachineClassInst *)inst->FindByID(0, STATEMACHINECLASS_CLASSID, 0);
            if (!found)
                break;
            char *name;
            if (found->m_pClass && (name = found->m_pClass->GetName()) != 0 &&
                !strcmp(name, ((SME::CGraphElem *)it->second)->GetName())) {
                found->m_pClass->AttachInstances(it->second);
                it->second = 0;
                break;
            }
        }
    }
    return 1;
}

CConsoleInit g_ConsoleInit;

// Compiler-generated and inline members of this object (bound by sh3match):
// FUNCTION: STATEMACHINECTL 0x10003da0
// ?GetHelp@IConsoleCmd
// FUNCTION: STATEMACHINECTL 0x10003df0
// ?GetHelp@CConsoleCmd
// FUNCTION: STATEMACHINECTL 0x10003e70
// ?IsKindOf@StateMachineWrapper
// FUNCTION: STATEMACHINECTL 0x10003f20
// ?BeforeRender@StateMachineWrapper
// FUNCTION: STATEMACHINECTL 0x10003fb0
// ?Pause@StateMachineWrapper
// FUNCTION: STATEMACHINECTL 0x10003fc0
// ?GetMachine@StateMachineWrapper
// FUNCTION: STATEMACHINECTL 0x10003fd0
// ?GetClassID@StateMachineClassInst
// FUNCTION: STATEMACHINECTL 0x10003fe0
// ?IsKindOf@StateMachineClassInst
// FUNCTION: STATEMACHINECTL 0x10004060
// ?vf01@IInit
// FUNCTION: STATEMACHINECTL 0x10004070
// ?vf02@IInit
// FUNCTION: STATEMACHINECTL 0x10004080
// ?Uninit@CConsoleInit
// FUNCTION: STATEMACHINECTL 0x100040b0
// _Tree::_Min
// FUNCTION: STATEMACHINECTL 0x100040d0
// _Tree::_Max
// FUNCTION: STATEMACHINECTL 0x100040f0
// ??_GIConsoleCmd
// FUNCTION: STATEMACHINECTL 0x10004110
// ??_GCConsoleCmd
// FUNCTION: STATEMACHINECTL 0x10004160
// ?Clone@StateMachineClassInst
// FUNCTION: STATEMACHINECTL 0x100041a0
// ?CreateInstance@StateMachineClassClass
// FUNCTION: STATEMACHINECTL 0x100042d0
// ?GetClassID@StateMachineWrapper
// FUNCTION: STATEMACHINECTL 0x100042e0
// ?CreateInstance@StateMachineWrapperClass
// FUNCTION: STATEMACHINECTL 0x10004310
// ??_GStateMachineWrapperClass
// FUNCTION: STATEMACHINECTL 0x10004620
// ??_GCDummyGeometry
// FUNCTION: STATEMACHINECTL 0x10004640
// ??_GStateMachineClassInst
// FUNCTION: STATEMACHINECTL 0x10004680
// ??_GCReloadCmd
// FUNCTION: STATEMACHINECTL 0x10004770
// _Tree::_Lrotate
// FUNCTION: STATEMACHINECTL 0x100047d0
// _Tree::_Rrotate
// FUNCTION: STATEMACHINECTL 0x10004860
// _Tree::_Buynode(value)
// FUNCTION: STATEMACHINECTL 0x10004900
// _Tree::find
// FUNCTION: STATEMACHINECTL 0x10004960
// _Tree::_Insert
// FUNCTION: STATEMACHINECTL 0x10004af0
// _Tree::_Buynode() (head)
// FUNCTION: STATEMACHINECTL 0x10004ba0
// _Tree::insert(value)
// FUNCTION: STATEMACHINECTL 0x10004c80
// _Tree::_Erase
// FUNCTION: STATEMACHINECTL 0x10004cd0
// _Tree::erase(first, last)
