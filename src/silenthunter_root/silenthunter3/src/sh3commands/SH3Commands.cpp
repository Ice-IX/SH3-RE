// SH3Commands.cpp -- command dispatcher: command names, input contexts and the
// command queue shared by all command handlers (InOutCmd\*.cpp).
// Reconstructed; addresses refer to the vanilla 1.4b sh3.exe.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../ModApi/ModHooks.h"   // the mod API events (MOD_API_STEP1_WORKPLAN.md WP2): empty macros unless SH3MOD_ENABLED
#include <ctype.h>
#include "SH3Commands.h"
#include "CommandList.h"
#include "../Stability/Stability.h"
#include "../Stability/StateDump.h"   // [Debug] CommandLog
// One symbol of each handler module, so that linking SH3Commands pulls every
// handler out of the static library (they register themselves at run time).
extern int g_AI_SM_ActionsLink, g_KeyCmdLink, g_VoiceCmdLink, g_CameraCmdLink,
           g_SubCmdLink, g_SoundCmdLink, g_MenuCmdLink, g_MisCmdLink;
int *g_CmdModules[] = {
    &g_AI_SM_ActionsLink, &g_KeyCmdLink, &g_VoiceCmdLink, &g_CameraCmdLink,
    &g_SubCmdLink, &g_SoundCmdLink, &g_MenuCmdLink, &g_MisCmdLink,
};

static int s_language = -1;

// The command enumeration as text; split in place by InitCommandNames().
static char s_commandList[] = SH3_COMMAND_LIST;

static const char *s_crewGroups[6] = {
    "AnyManeuver", "AnyNavigation", "AnyWeapons", "AnyWatch", "AnyRadio", "AnySonar",
};

SH3Commands *SH3Commands::s_pSH3Commands;
InOutCmd *SH3Commands::s_pCmdList;
static char *s_cmdNames[CMD_COUNT];
bool s_bInputLocked;

// FUNCTION: SH3 0x0050ed50
int GetCrewGroup(const char *name)
{
    char buf[128];
    STAB_DO(StabCopy(buf, name, sizeof(buf))) STAB_ORIG(strcpy(buf, name))   // UI-46: buf[128]
    for (char *p = buf; *p; p++)
        if (*p == '_')
            *p = ' ';
    for (int i = 0; i < 6; i++)
        if (!strcmpi(buf, s_crewGroups[i]))
            return i;
    return -1;
}

// FUNCTION: SH3 0x0050edd0
int GetCrewMemberOfCommand(unsigned int cmd)
{
    cmd = CMD_ID(cmd);
    if (cmd >= CMD_Maneuver_officer && cmd <= CMD_Maneuver_officer_end)
        return 0;
    if (cmd >= CMD_Navigation_officer && cmd <= CMD_Navigation_officer_end)
        return 1;
    if (cmd >= CMD_Weapons_officer && cmd <= CMD_Weapons_officer_end)
        return 2;
    if (cmd >= CMD_Watch_officer && cmd <= CMD_Watch_officer_end)
        return 3;
    if (cmd >= CMD_Radio_operator && cmd <= CMD_Radio_operator_end)
        return 4;
    if (cmd >= CMD_Sonar_operator && cmd <= CMD_Sonar_operator_end)
        return 5;
    return -1;
}

// FUNCTION: SH3 0x0050ee60
InOutCmd *SH3Commands::FindCmdHandler(unsigned int classID)
{
    for (InOutCmd *h = s_pCmdList; h; h = (InOutCmd *)h->next)
        if (h->IsKindOf(classID))
            return h;
    return 0;
}

// FUNCTION: SH3 0x0050eea0
void SH3Commands::Reset()
{
    for (int i = 0; i < 2 * MAX_QUEUED_COMMANDS; i++) {
        m_cmdBuf[i] = 0;
        for (int k = 0; k < 3; k++)
            m_paramBuf[k][i] = 0;
    }
    for (InOutCmd *h = s_pCmdList; h; h = (InOutCmd *)h->next)
        h->Reset();
    m_lastVoiceCmd = 0;
    sController::Reset();
    m_voiceCmdTimer = 0;
}

// FUNCTION: SH3 0x0050ef10
void SH3Commands::Stop()
{
    sController::Stop();
    for (InOutCmd *h = s_pCmdList; h; h = (InOutCmd *)h->next)
        h->Stop();
}

// FUNCTION: SH3 0x0050ef40
bool SH3Commands::RegisterCmdHandler(InOutCmd *handler)
{
    if (!handler)
        return false;
    handler->Link((sAutoList **)&s_pCmdList);
    return true;
}
#ifdef CP_ENABLED                           // community-patch hooks (docs/community-patches/PLAN.md, WP5)
#include "../CommunityPatches/CPHsieSensors.h"
#else                                       // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_RELOAD_LOCKOUT(list, cmds, i)        list
#endif
STAB_SWITCH(IniParserFix, 1)                // INI-PARSER (docs/stability/GAMEPLAY_FIXES.md): GetCommandID's name
#ifdef STAB_ENABLED                         //   read from an ini value without its blanks ("Name=Rise_UZO\t;...")
#define CMD_INI_NAME_TRIM(buf)                  if (STAB_FIX(IniParserFix)) StabTrimBlanks(buf);
#else
#define CMD_INI_NAME_TRIM(buf)
#endif
// FUNCTION: SH3 0x0050ef60
void SH3Commands::Action(float dt)
{
    sController::Action(dt);

    InOutCmd *h;
    for (h = s_pCmdList; h; h = (InOutCmd *)h->next)
        h->Action(dt);
    for (h = s_pCmdList; h; h = (InOutCmd *)h->next)
        h->Update();

    // the commands posted since the last frame become the ones to execute
    int *tmp = m_cmds[0];
    m_cmds[0] = m_cmds[1];
    m_cmds[1] = tmp;
    for (int k = 0; k < 3; k++) {
        intptr_t *ptmp = m_params[0][k];
        m_params[0][k] = m_params[1][k];
        m_params[1][k] = ptmp;
    }

    int i;
    for (i = 0; i < MAX_QUEUED_COMMANDS; i++) {
        if (!m_cmds[1][i])
            break;
        if (CmdLogOn())
            CmdLog("exec cmd=%08x %s p=%x,%x,%x", m_cmds[1][i], GetCommandName(CMD_ID(m_cmds[1][i])), m_params[1][0][i],
                   m_params[1][1][i], m_params[1][2][i]);
        if (CmdLogOn() && (CMD_ID(m_cmds[1][i]) == 52 || CMD_ID(m_cmds[1][i]) == 12 || CMD_ID(m_cmds[1][i]) == 18))
            CmdTrace(90);   // Radio messages, Interior fore camera, Periscope camera
        for (h = CP_RELOAD_LOCKOUT(s_pCmdList, m_cmds[1], i); h; h = (InOutCmd *)h->next)
            h->Execute(m_cmds[1][i], m_params[1][0][i], m_params[1][1][i], m_params[1][2][i]);
        SH3MOD_EV_COMMAND(CMD_ID(m_cmds[1][i]), GetCommandName(CMD_ID(m_cmds[1][i])), m_params[1][0][i], m_params[1][1][i], m_params[1][2][i])
    }

    for (i = 0; i < MAX_QUEUED_COMMANDS; i++) {
        if (!m_cmds[1][i])
            break;
        m_cmds[1][i] = 0;
        for (int k = 0; k < 3; k++)
            m_params[1][k][i] = 0;
    }

    if (m_voiceCmdTimer > 0.0f)
        m_voiceCmdTimer -= dt;
    else {
        m_voiceCmdTimer = 0;
        m_lastVoiceCmd = 0;
    }
}

// Splits s_commandList: returns the name following the next "CMD_" prefix,
// after terminating the current one ('_' become blanks, "= value" is cut).
// FUNCTION: SH3 0x0050f100
char *NextCommandName(char *p, bool first)
{
    for (;;) {
        if (!first) {
            for (; *p; p++) {
                if (*p == ',')
                    break;
                if (*p == '_')
                    *p = ' ';
                else if (*p == '=')
                    *p = 0;
            }
            if (!*p)
                return 0;
            if (*p == ',')
                *p = 0;
        }
        do
            if (!*++p)
                return 0;
        while (*p == ' ' || *p == '\t');
        while (*p && *p != '_')
            p++;
        if (!*p)
            return 0;
        if (*++p != '_')
            return p;
        first = false;
    }
}

// FUNCTION: SH3 0x0050f180
void SH3Commands::InitCommandNames()
{
    if (s_cmdNames[0])
        return;
    char *name = NextCommandName(s_commandList, true);
    for (int i = 0; name && i < CMD_COUNT; i++) {
        s_cmdNames[i] = name;
        name = NextCommandName(name, false);
    }
}

// FUNCTION: SH3 0x0050f1c0
int SH3Commands::GetCommandID(const char *name)
{
    if (!s_cmdNames[0] || !name || !*name)
        return 0;

    char buf[128] = "";
    char *p = buf;
    for (const char *s = name; *s; s++, p++) {
        STAB_DO(if (p >= buf + sizeof(buf) - 1) break) char c = *s;   // UI-46: buf[128] (buf is zero-filled)
        if (c == '_')
            c = ' ';
        *p = c;
        if (!isalnum(STAB_SEL((unsigned char)*p, *p)) && !isspace(STAB_SEL((unsigned char)*p, *p))) {   // UI-46: no negative index into the ctype table
            *p = 0;
            break;
        }
    }
    CMD_INI_NAME_TRIM(buf) for (unsigned int cmd = 0; cmd < CMD_COUNT; cmd++)   // [Stability] IniParserFix: "Rise_UZO\t"
        if (!strcmpi(buf, s_cmdNames[cmd]))
            return cmd;
    return strcmpi(buf, "Crew") == 0 ? CMDF_CREW : 0;
}

// FUNCTION: SH3 0x0050f2b0
int SH3Commands::GetCommandMask(const char *names, char separator)
{
    int mask = 0;
    while (names && *names) {
        mask |= GetCommandID(names);
        while (*names && *names++ != separator)
            ;
    }
    return mask;
}

// FUNCTION: SH3 0x0050f2f0
const char *SH3Commands::GetCommandName(int cmd)
{
    return STAB_SEL((unsigned)CMD_ID(cmd) < (unsigned)CMD_COUNT ? s_cmdNames[CMD_ID(cmd)] : 0, s_cmdNames[CMD_ID(cmd)]);   // SH3B-48: an id outside the table (modded Maps.cfg) reads past s_cmdNames; NULL as for an unnamed id
}

// The command configuration, data/cfg/Commands_<language>.cfg (read again on each language
// change by SetLanguage, passed to LoadContexts and to every handler's LoadConfig):
//   [Contexts]  ContextsNb = n, Context0 .. Context<n-1> = context names.  Contexts are the
//               input modes of the game (which screen or station is active); the game enters
//               and leaves them by name (EnterContext / PopContext: a stack of at most 8).
//   [Commands]  CommandsNb = number of [CmdN] sections, MaxKeyCommandsNb = size of the key
//               binding table (KeyCmd).
//   [CmdN]      Name  = the command's name (CommandList.h's CMD_ name without the prefix,
//                       '_' or ' ' between words, case-insensitive; "Crew" is the crew-order
//                       flag);
//               Ctxt  = comma-separated 1-based context numbers in which it is accepted;
//               Key0, Key1, ... = key bindings "0xKK,flags,text" (KeyCmd.cpp: KK = input
//                       key code; flags C crew order, R repeat while held, c Ctrl, s Shift,
//                       m only with the mouse cursor shown, n only without it; text = the
//                       label shown in the game's key list);
//               Str   = the confirmation message of a crew order (AI_SM_Actions.cpp).
//
// PostCommand drops a command that is not valid in the current context (the context on top
// of the stack); accepted commands are queued (at most 32 per frame) and executed in the next
// SH3Commands::Action by every registered handler.  Voice commands (CMDF_VOICE) are
// remembered for 0.6 s (m_lastVoiceCmd).

// FUNCTION: SH3 0x0050f850
void SH3Commands::SetLanguage(int language)
{
    char path[260];
    if (s_language == language)
        return;
    s_language = language;
    sprintf(path, "data/cfg/Commands_%s.cfg", GetLanguageStr(language));
    CIniFile *ini = new(__FILE__, __LINE__) CIniFile(path, false);
    if (s_pSH3Commands)
        s_pSH3Commands->LoadContexts(ini);
    for (InOutCmd *h = s_pCmdList; h; h = (InOutCmd *)h->next)
        h->LoadConfig(ini);
    delete ini;
}

// FUNCTION: SH3 0x0050f900
unsigned short SH3Commands::PushContext(const char *name)
{
    char msg[128];
    if (m_contextTop + 1 == MAX_CONTEXT_STACK) {
        if (WriteMessage)
            WriteMessage("No more space in contexts stack!");
        // drop the oldest half of the stack
        for (int i = 4; i >= 0; i--) {
            if (m_contextTop <= 4)
                break;
            m_contextStack[i] = m_contextStack[m_contextTop];
            m_contextTop--;
        }
    }
    int context = FindContext(name);
    if (context != -1) {
        m_contextStack[++m_contextTop] = CONTEXT_BIT(context);
        return m_contextStack[m_contextTop];
    }
    if (WriteMessage) {
        if (name && *name)
            sprintf(msg, "Context <%s> not found!", name);
        else
            sprintf(msg, "Context is NULL!");
        WriteMessage(msg);
    }
    return 0;
}

// FUNCTION: SH3 0x0050fa20
bool SendCommand(int cmd, intptr_t p1, intptr_t p2, intptr_t p3)
{
    return SH3Commands::PostCommand(cmd, p1, p2, p3);
}
// FUNCTION: SH3 0x0050fa30
unsigned short EnterContext(const char *name)
{
    return SH3Commands::s_pSH3Commands->PushContext(name);
}

// FUNCTION: SH3 0x0050fa50
SH3Commands::SH3Commands(sRuntimeInstance **list) : sController(list)
{
    s_pSH3Commands = this;
    s_bInputLocked = false;
    InitCommandNames();
    for (int i = 0; i < 2 * MAX_QUEUED_COMMANDS; i++) {
        m_cmdBuf[i] = 0;
        for (int k = 0; k < 3; k++)
            m_paramBuf[k][i] = 0;
    }
    m_cmds[0] = m_cmdBuf;
    m_cmds[1] = m_cmdBuf + MAX_QUEUED_COMMANDS;
    for (int k = 0; k < 3; k++) {
        m_params[0][k] = m_paramBuf[k];
        m_params[1][k] = m_paramBuf[k] + MAX_QUEUED_COMMANDS;
    }
    // create one instance of every command handler class
    for (sRuntimeClass *rc = sRuntimeClass::list; rc; rc = (sRuntimeClass *)rc->next)
        if (rc->IsKindOf(InOutCmd::CLASS_ID)) {
            InOutCmd *handler = (InOutCmd *)rc->CreateInstance(0, 0, 0);
            if (handler)
                handler->Action(0);
        }
    m_nbContexts = 0;
    m_contextNames = 0;
    for (int c = 0; c < CMD_COUNT; c++) m_cmdContexts[c] = 0;
    m_contextTop = 0;
    m_contextStack[m_contextTop] = 0;
    SetLanguage(GetLanguage(2));
    m_voiceCmdTimer = 0;
    m_lastVoiceCmd = 0;
}

// FUNCTION: SH3 0x0050f310
bool SH3Commands::LoadContexts(CIniFile *ini)
{
    if (m_nbContexts)
        return false;
    char section[9] = "Contexts";
    char key[32], msg[512];
    m_nbContexts = ini->GetPrivateProfileIntA(section, "ContextsNb", 0);
    if (m_nbContexts <= 0) {
        m_nbContexts = 0;
        return false;
    }
    m_contextNames = new(__FILE__, __LINE__) char *[m_nbContexts];
    for (int i = 0; i < m_nbContexts; i++)
    {
        sprintf(key, "Context%d", i);
        char *name = ini->GetPrivateProfileStringPtr(section, key, "");

        m_contextNames[i] = (char *)EngAlloc(strlen(name) + 1, __FILE__, __LINE__);
        strcpy(m_contextNames[i], name);
    }

    int nbCmds = ini->GetPrivateProfileIntA("Commands", "CommandsNb", 0);
    for (int c = 0; c < nbCmds; c++) {
        sprintf(key, "Cmd%d", c);
        char *name = ini->GetPrivateProfileStringPtr(key, "Name", "");
        int cmd = CMD_ID(GetCommandID(name));
        if (*name && !cmd) {
            if (WriteMessage) {
                sprintf(msg, "Command %d not found <%s>", c, name);
                WriteMessage(msg);
            }
        } else if (cmd) {
            char *ctx = ini->GetPrivateProfileStringPtr(key, "Ctxt", "");
            m_cmdContexts[cmd] = 0;
            while (*ctx) {
                int n = atoi(ctx);
                if (!n)
                    break;
                m_cmdContexts[cmd] |= CONTEXT_BIT(n);
                while (*ctx && *ctx++ != ',')
                    ;
            }
        }
    }
    return true;
}

// FUNCTION: SH3 0x0050f560
bool SH3Commands::IsCommandInContext(int cmd)
{
    char msg[128];
    if (!m_cmdContexts[CMD_ID(cmd)] && WriteMessage) {
        sprintf(msg, "Command <%s> has no context!", s_cmdNames[CMD_ID(cmd)]);
        WriteMessage(msg);
    }
    return (m_contextStack[m_contextTop] & m_cmdContexts[CMD_ID(cmd)]) != 0;
}

// FUNCTION: SH3 0x0050f5e0
int SH3Commands::FindContext(const char *name)
{
    for (int i = 0; name && i < m_nbContexts; i++)
        if (!strcmpi(name, m_contextNames[i]))
            return i;
    return -1;
}

// FUNCTION: SH3 0x0050f630
void SH3Commands::NotifyContextChanged(unsigned short context)
{
    for (InOutCmd *h = s_pCmdList; h; h = (InOutCmd *)h->next)
        h->OnContextChanged(context);
}

// FUNCTION: SH3 0x0050f660
unsigned short SH3Commands::PopContext()
{
    return s_pSH3Commands->Pop();
}
inline bool IsCurrentContextOf(SH3Commands *c, const char *name) { int context = c->FindContext(name); return (c->m_contextStack[c->m_contextTop] & CONTEXT_BIT(context)) ? true : false; }
// FUNCTION: SH3 0x0050f690
bool SH3Commands::IsContextActive(const char *name)
{
    return IsCurrentContextOf(s_pSH3Commands, name);
}

// FUNCTION: SH3 0x0050f6d0
SH3Commands::~SH3Commands()
{
    s_pSH3Commands = 0;
    s_bInputLocked = false;
    Stop();
    while (s_pCmdList)
        delete s_pCmdList;
    for (int i = 0; i < m_nbContexts; i++)
        delete[] m_contextNames[i];
    delete[] m_contextNames;
}

// FUNCTION: SH3 0x0050f780
bool SH3Commands::PostCommand(int cmd, intptr_t p1, intptr_t p2, intptr_t p3)
{
    if (CmdLogOn())
        CmdLog("post cmd=%08x %s p=%x,%x,%x incontext=%d", cmd, cmd ? GetCommandName(CMD_ID(cmd)) : "-", p1, p2, p3,
               s_pSH3Commands && cmd ? (int)s_pSH3Commands->IsCommandInContext(cmd) : -1);
    if (!s_pSH3Commands || !cmd || !s_pSH3Commands->IsCommandInContext(cmd))
        return false;

    for (int i = 0; i < MAX_QUEUED_COMMANDS; i++) {
        if (!s_pSH3Commands->m_cmds[0][i]) {
            s_pSH3Commands->m_cmds[0][i] = cmd;
            s_pSH3Commands->m_params[0][0][i] = p1;
            s_pSH3Commands->m_params[0][1][i] = p2;
            s_pSH3Commands->m_params[0][2][i] = p3;
            if ((cmd & CMDF_VOICE) && !(cmd & CMDF_CREW)) {
                s_pSH3Commands->m_lastVoiceCmd = cmd;
                s_pSH3Commands->m_voiceCmdTimer = 0.6f;
            }
            return true;
        }
    }
    return false;
}

// FUNCTION: SH3 0x0050fb90
// SH3Commands::`scalar deleting destructor' (compiler-generated)
