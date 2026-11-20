// SH3Commands.h -- the game command dispatcher.
//
// SH3Commands is a Kernel controller that owns a double-buffered queue of
// posted commands (command id + three parameters).  Every frame the queues are
// swapped and each queued command is offered to every registered command
// handler (InOutCmd subclasses: menu, submarine, mission, sound, camera, voice,
// key, AI orders).  Commands are only accepted when they belong to the current
// input context (data/cfg/Commands_<language>.cfg).
#ifndef SH3COMMANDS_SH3COMMANDS_H
#define SH3COMMANDS_SH3COMMANDS_H

#include "_pending_engine_decls.h"
#include "Commands.h"

// Bit of an input context in a command's context mask (contexts are 1-based).
#define CONTEXT_BIT(n) ((1 << (n)) >> 1)

// Flags or'ed into a command id.
// Command id of a posted command (the high bits carry flags).
#define CMD_ID(cmd) ((cmd) & 0xFFFF)

#define CMDF_CREW       0x20000     // the command is a crew order ("Crew")
#define CMDF_VOICE      0x40000     // the command was given by voice

#define MAX_QUEUED_COMMANDS 32
#define MAX_CONTEXT_STACK   8

// ---------------------------------------------------------------------------
// InOutCmd - base of all command handlers.  The first Action() call registers
// the handler with SH3Commands.
// ---------------------------------------------------------------------------
class InOutCmd : public sController
{
public:
    enum { CLASS_ID = 0x63dd6987 };

    InOutCmd(sRuntimeInstance **list);

    virtual bool IsKindOf(unsigned int classID);
    virtual void Action(float dt);

    virtual void OnContextChanged(unsigned short context) {}    // slot 14
    virtual void LoadConfig(CIniFile *ini) {}                   // slot 15
    virtual void Update() = 0;                                  // slot 16
    virtual void Execute(int cmd, int p1, int p2, int p3) = 0;  // slot 17

    bool m_registered;     // +0x40
};
// ---------------------------------------------------------------------------
#ifdef INOUTCMD_CLASS_NAME_ARG  // FITTED opt-in (KeyCmd.cpp; emission order, codegen-recipes item 109): the name comes from the global's definition, so its literal follows the TU's
#define INOUTCMD_CLASS_CTOR(Cmd) Cmd##Class(char *name) : sRuntimeClass(name, 0, RuntimeCategory_0) {}
#else  // Runtime class (factory) of a command handler.  SH3Commands creates one
#define INOUTCMD_CLASS_CTOR(Cmd) Cmd##Class() : sRuntimeClass(#Cmd, 0, RuntimeCategory_0) {}
#endif  // instance of every runtime class that IsKindOf(InOutCmd::CLASS_ID); `new` runs where the macro is expanded (the handler's header), which is what __FILE__/__LINE__ record.
#define DECLARE_INOUTCMD_CLASS(Cmd)                                             \
    class Cmd##Class : public sRuntimeClass                                     \
    {                                                                           \
    public:                                                                     \
        INOUTCMD_CLASS_CTOR(Cmd)                                                \
        virtual unsigned int GetClassID() { return Cmd::CLASS_ID; }             \
        virtual bool IsKindOf(unsigned int classID)                             \
        {                                                                       \
            return classID == Cmd::CLASS_ID || classID == InOutCmd::CLASS_ID    \
                || sRuntimeClass::IsKindOf(classID);                            \
        }                                                                       \
        virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int) \
        { return new(__FILE__, __LINE__) Cmd(list); }                          \
    };

// IsKindOf of a command handler class.
#define INOUTCMD_ISKINDOF(Cmd)                                                  \
    virtual bool IsKindOf(unsigned int classID)                                 \
    {                                                                           \
        return classID == Cmd::CLASS_ID || classID == InOutCmd::CLASS_ID        \
            || sController::IsKindOf(classID);                                  \
    }

// ---------------------------------------------------------------------------
class SH3Commands : public sController
{
public:
    SH3Commands(sRuntimeInstance **list);
    virtual ~SH3Commands();

    virtual void Action(float dt);
    virtual void Reset();
    virtual void Stop();
    virtual InOutCmd *FindCmdHandler(unsigned int classID);      // slot 14

    bool LoadContexts(CIniFile *ini);
    bool IsCommandInContext(int cmd);
    int FindContext(const char *name);
    unsigned short PushContext(const char *name);

    unsigned short Pop()
    {
        if (m_contextTop > 0)
            m_contextTop--;
        return m_contextStack[m_contextTop];
    }
    bool IsCurrentContext(const char *name)
    {
        int context = FindContext(name);
        return (m_contextStack[m_contextTop] & CONTEXT_BIT(context)) ? true : false;
    }

    static bool RegisterCmdHandler(InOutCmd *handler);
    static void InitCommandNames();
    static int GetCommandID(const char *name);
    static int GetCommandMask(const char *names, char separator);
    static const char *GetCommandName(int cmd);
    static void NotifyContextChanged(unsigned short context);
    static unsigned short PopContext();
    static bool IsContextActive(const char *name);
    static bool PostCommand(int cmd, int p1, int p2, int p3);
    static void SetLanguage(int language);

    int   m_cmdBuf[2 * MAX_QUEUED_COMMANDS];                     // +0x040
    int   m_paramBuf[3][2 * MAX_QUEUED_COMMANDS];                // +0x140
    int  *m_cmds[2];                                             // +0x440 [0] posting, [1] executing
    int  *m_params[2][3];                                        // +0x448
    int   m_nbContexts;                                          // +0x460
    char **m_contextNames;                                       // +0x464
    unsigned short m_cmdContexts[CMD_COUNT];                     // +0x468
    unsigned short m_contextStack[MAX_CONTEXT_STACK];            // +0x6BE
    int   m_contextTop;                                          // +0x6D0
    int   m_lastVoiceCmd;                                        // +0x6D4
    float m_voiceCmdTimer;                                       // +0x6D8

    static SH3Commands *s_pSH3Commands;
    static InOutCmd *s_pCmdList;
};

int GetCrewGroup(const char *name);
int GetCrewMemberOfCommand(unsigned int cmd);
bool SendCommand(int cmd, int p1, int p2, int p3);
unsigned short EnterContext(const char *name);

#endif
