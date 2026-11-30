// NetSettings.cpp -- the multiplayer settings (CGame::m_net) and the helpers the net pages
// share: network error texts, the session start and the multiplayer event listener.
// TU name reconstructed (no __FILE__).  Code 0x409760-0x40a637, .rdata 0x51f61c-0x51f69f,
// .bss 0x547000 (s_text); see TU_MAP_409430-41fe00.md.  Part of sh3.exe.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <io.h>
#include "../../Kernel/Kernel.h"
#include "../../FileManager/FileManager.h"
#include "../Game.h"
#include "menuruntime.h"
#include "NetSettings.h"
#include "NetSettings_ext.h"
#include "../../Stability/Stability.h"
#include "../../sh3commands/StabFmt.h"   // UI-12: the localised formats below are checked
// FITTED: a non-static inline (a `static inline` leaves an 11-byte local COMDAT in the object span).
inline CNetSettings& NetCfg()
{
    return g_pGame->m_net;
}

static char s_text[128];        // 0x547000  GetNetErrorText's buffer for the formatted messages
static char s_textFix[0x400];   // UI-12: the fixed path's buffer (the German 0xcba is 151 characters before the name)

// CNetText::Serialize 0x4093c0 and CNetSettings::Serialize 0x409590 are in-class virtuals
// (NetSettings.h): Game.cpp emits their vftables, so Game.obj emits them with their CNetStream
// callees (0x4093c0-0x40975f, annotated in Game.cpp).
inline void NS_RdataHead() { const char* volatile k = "Multiplayer"; k = "Ubi.Com"; } struct __declspec(novtable) CNetSinkStub : INetEventSink { CNetSinkStub() {} void OnNetEvent(int, int, int); }; inline void NS_Sink() { CNetSinkStub s; INetEventSink* volatile p = &s; }   // FITTED .rdata device (codegen-recipes items 99/107, no code): sh3.exe 0x51f61c "Ubi.Com", "Multiplayer", 0x51f630 ??_7INetEventSink before Save's keys; NS_RdataHead (dead call in OnEvent) emits the two keys, the implicit ??0INetEventSink (IL here, referenced through the novtable stub's ctor; NS_Sink's dead call is in StartNetGame, the last function, since the stub ctor is compiled late) emits the vftable; /OPT:REF drops the four unreferenced COMDATs
// The session's event callback: forwards the event to the top-level pages of the menu tree.
// FUNCTION: SH3 0x00409760
void CNetListener::OnEvent(int a, int b, int c)
{
    Broadcast(g_pGame, a, b, c); if (0) NS_RdataHead();
}

// Writes the persistent multiplayer options to main.cfg (the session options are not saved).
// FUNCTION: SH3 0x00409780
void CNetSettings::Save()
{
    g_MainCfg.SetPrivateProfileString("Ubi.Com", "ServerName", m_serverName, 0);
    g_MainCfg.SetPrivateProfileString("Multiplayer", "LANName", m_lanName, 0);
    g_MainCfg.SetPrivateProfileBool("Multiplayer", "ShowPlayersNames", m_showPlayersNames, 0);
    g_MainCfg.SetPrivateProfileBool("Multiplayer", "ShowNamesOnTorpedos", m_showNamesOnTorpedos, 0);
}

// [Ubi.Com] GamePort, default 18800.
// FUNCTION: SH3 0x00409800
void CNetSettings::LoadPort()
{
    m_port = g_MainCfg.GetPrivateProfileInt("Ubi.Com", "GamePort", 0x4970);
}

// Deletes the files <dir>\<name>.xxx (exactly a three-character extension: the set of files
// that make up one save).  False if none matched.
// FUNCTION: SH3 0x00409830
bool DeleteSaveFiles(const char* dir, const char* name)
{
    char path[1024];
    _finddata_t fd;
    sprintf(path, "%s\\%s.*", dir, name);
    long h = _findfirst(path, &fd);
    if (h == -1)
        return false;
    unsigned int len = strlen(name) + 4;
    do {
        if (fd.name[0] != '.' && strlen(fd.name) == len) {
            sprintf(path, "%s\\%s", dir, fd.name);
            remove(path);
        }
    } while (_findnext(h, &fd) == 0);
    _findclose(h);
    return true;
}

// The Ubi.com game object of `session` (the current session if NULL); NULL when there is none.
// FUNCTION: SH3 0x00409920
INetGame* GetNetGame(INetSession* session)
{
    if (!session) {
        session = GetNetSession();
        if (!session)
            return NULL;
    }
    return session->GetGame();
}

// FUNCTION: SH3 0x00409970
CNetListener::CNetListener()
{
    GetNetState()->SetListener(this);
}

// FUNCTION: SH3 0x004099e0
CNetListener::~CNetListener()
{
    GetNetState()->SetListener(NULL);
}
inline void SendNetEvent(MenuItem* item, int a, int b, int c) { if (!item) return; INetEventSink* sink = (INetEventSink*)item->Message(0x1a463f73, 0, 0); if (sink) sink->OnNetEvent(a, b, c); }
// Asks `root` and each of its direct children for the net event sink interface (menu message
// 0x1a463f73 returns it, or NULL) and passes the event to every sink found.
// FUNCTION: SH3 0x00409a40
void CNetListener::Broadcast(MenuItem* root, int a, int b, int c)
{
    if (!root)
        return;
    SendNetEvent(root, a, b, c);
    // FITTED: SendNetEvent (line 114) is an invented helper. Its null test is redundant in the loop;
    // cl threads it into the loop test, and the child loop then gets no alignment padding, as in sh3.exe.
    for (MenuItem* item = root->m_children; item; item = (MenuItem*)item->next) {
        SendNetEvent(item, a, b, c);
        // (cl pads a plain for/while/do/goto loop here to 16 bytes; codegen-recipes item 47 "Not this item")

    }
}

// Copies the settings into the session description the host announces (see CNetSessionDesc);
// also draws the session's random seed.
// FUNCTION: SH3 0x00409ab0
void CNetSettings::FillSession(CNetSessionDesc* desc)
{
    desc->m_198 = m_40[0];
    desc->m_194 = m_3c;
    STAB_DO(StabCopy(desc->m_133, g_LastMission, sizeof(desc->m_133))) STAB_ORIG(strcpy(desc->m_133, g_LastMission))   // SH3A-04: the mission path cut to its 0x40 field (it ran over m_194 / m_198 and past the description)
    STAB_DO(StabCopy(desc->m_173, !GetSessionGame() ? m_lanName : GetSessionGame()->GetLocalPlayer()->m_name, sizeof(desc->m_173))) STAB_ORIG(strcpy(desc->m_173, !GetSessionGame() ? m_lanName : GetSessionGame()->GetLocalPlayer()->m_name))   // SH3A-04
    strcpy(desc->name, m_serverName);
    STAB_DO(StabCopy(desc->m_122, m_25, sizeof(desc->m_122))) STAB_ORIG(strcpy(desc->m_122, m_25))   // SH3A-04: m_25 holds up to 18 characters, m_122 17 bytes
    desc->m_maxPlayers = atoi(m_maxPlayers) < 1 ? 1 : atoi(m_maxPlayers);
    desc->m_184 = 0;
    desc->m_port = m_port;
    desc->m_seed = Random32();
}

// Reads the persistent options from main.cfg; the LAN name defaults to menu string 0x60.
// FUNCTION: SH3 0x00409c10
void CNetSettings::Load()
{
    g_MainCfg.GetPrivateProfileString("Ubi.Com", "ServerName", "SH3 Game", m_serverName, 0x21);
    g_MainCfg.GetPrivateProfileString("Multiplayer", "LANName",
                                      g_MenuStrings.GetString(0x60) ? g_MenuStrings.GetString(0x60) : "",
                                      m_lanName, 0x10);
    m_showPlayersNames = g_MainCfg.GetPrivateProfileBool("Multiplayer", "ShowPlayersNames", m_showPlayersNames);
    m_showNamesOnTorpedos =
        g_MainCfg.GetPrivateProfileBool("Multiplayer", "ShowNamesOnTorpedos", m_showNamesOnTorpedos);
}

// The text of a network error code (a menu string id; default 0xcc7).  Three code families:
// bit 28 set (low bits 0..22) and bit 31 set (1..12), two flagged families whose source layer
// is not identified; otherwise plain codes (negative -1000..-1106 and positive 1..5011, e.g.
// 5008, raised by sh3.exe itself for more than 8 players and formatted with that limit).  A few
// texts are formatted into s_text with the player's name.
// FUNCTION: SH3 0x00409cc0
char* GetNetErrorText(int code)
{
    int id = 0xcc7;
    if (code & 0x10000000) {
        switch (code & ~0x10000000) {
        case 0: id = 0xcfb; break;
        case 1: id = 0xce8; break;
        case 2: id = 0xce9; break;
        case 4: id = 0xcea; break;
        case 5: id = 0xc0e; break;
        case 6: id = 0xcec; break;
        case 7: id = 0xced; break;
        case 8: id = 0xcee; break;
        case 9: id = 0xcef; break;
        case 10: id = 0xc10; break;
        case 11: id = 0xc0f; break;
        case 12: id = 0xcf2; break;
        case 13: id = 0xcf3; break;
        case 14: id = 0xcf4; break;
        case 17: id = 0xcf6; break;
        case 18: id = 0xcf7; break;
        case 19: id = 0xcf8; break;
        case 20: id = 0xcf9; break;
        case 22: id = 0xcfa; break;
        default: id = 0xcfb; break;
        }
    } else if (code & 0x80000000) {
        switch (code & 0x7fffffff) {
        case 1: id = 0xc09; break;
        case 2: id = 0xc0a; break;
        case 3: id = 0xc0b; break;
        case 4: id = 0xc0c; break;
        case 5: id = 0xc0d; break;
        case 6: id = 0xc0e; break;
        case 7: id = 0xc0f; break;
        case 8: id = 0xc10; break;
        case 9: id = 0xc11; break;
        case 10: id = 0xc12; break;
        case 11: {
            char* fmt = g_MenuStrings.GetString(0xc04);
            STAB_RETV(true, StabFmtCut(s_textFix, sizeof(s_textFix), fmt, "sd", StabSLen(NetCfg().m_lanName), NetCfg().m_lanName, 3))   // UI-12
            sprintf(s_text, fmt, NetCfg().m_lanName, 3);
            return s_text;
        }
        case 12: id = 0xbcd; break;
        }
    } else {
        switch (code) {
        case -1100: id = 0xcd2; break;
        case -1101: id = 0xcd3; break;
        case -1102: id = 0xcd4; break;
        case -1103: id = 0xcd5; break;
        case -1104: id = 0xcd6; break;
        case -1105: id = 0xcd7; break;
        case -1106: id = 0xcd8; break;
        case -1013: id = 0xce6; break;
        case -1000: id = 0xcd9; break;
        case -1001: id = 0xcda; break;
        case -1002: id = 0xcdb; break;
        case -1003: id = 0xcdc; break;
        case -1004: id = 0xcdd; break;
        case -1005: id = 0xcde; break;
        case -1006: id = 0xcdf; break;
        case -1007: id = 0xce0; break;
        case -1008: id = 0xce1; break;
        case -1009: id = 0xce2; break;
        case -1010: id = 0xce3; break;
        case -1011: id = 0xce4; break;
        case -1012: id = 0xce5; break;
        case 1: id = 0xcbd; break;
        case 2: id = 0xcb2; break;
        case 3: id = 0xcbe; break;
        case 4: id = 0xcbf; break;
        case 5: id = 0xcc0; break;
        case 11: id = 0xcb3; break;
        case 13: id = 0xcc1; break;
        case 15: id = 0xc0f; break;
        case 30: id = 0xcc2; break;
        case 502: id = 0xcc5; break;
        case 501: id = 0xcc4; break;
        case 100: id = 0xcc3; break;
        case 512: id = 0xcc6; break;
        case 5003: id = 0xccc; break;
        case 5002:
            if (StabOn()) {   // UI-12
                char* n_ = GetNetGame(NULL) ? GetNetGame(NULL)->GetLocalPlayer()->GetName() : (char*)"";
                return StabFmtCut(s_textFix, sizeof(s_textFix), g_MenuStrings.GetString(0xcba), "s", StabSLen(n_), n_);
            }
            sprintf(s_text, g_MenuStrings.GetString(0xcba),
                    GetNetGame(NULL) ? GetNetGame(NULL)->GetLocalPlayer()->GetName() : "");
            return s_text;
        case 5001: id = 0xcbb; break;
        case 5004: id = 0xccd; break;
        case 5010: id = 0xc03; break;
        case 5005: id = 0xcce; break;
        case 5006: id = 0xccf; break;
        case 5007: id = 0xcd0; break;
        case 5008:
            STAB_RETV(true, StabFmtCut(s_textFix, sizeof(s_textFix), g_MenuStrings.GetString(0xc06), "d", 0, 8))   // UI-12
            sprintf(s_text, g_MenuStrings.GetString(0xc06), 8);
            return s_text;
        case 5009: id = 0xc05; break;
        case 5011: id = 0xcfc; break;
        }
    }
    return g_MenuStrings.GetString(id);
}

// Shows the error in the modal message box (title string 0xbc2), unless the code is the success
// value 0x29a or a box is already open.
// FUNCTION: SH3 0x0040a430
void ShowNetError(int code)
{
    if (code == 0x29a || g_pExitPrompt_r3->m_running)
        return;
    char* title = g_MenuStrings.GetString(0xbc2);
    g_pExitPrompt_r3->ShowOK(title, GetNetErrorText(code));
}
// Creates the session described by the settings; 0x29a on success.  More than 8 players is
// refused (5008).  The local machine becomes the host; the session is created as an Ubi.com
// game (Command 5) when logged in to Ubi.com, else as a LAN game on port 18800 (Command 4).
// On success the persistent options are saved.
// FUNCTION: SH3 0x0040a480
int StartNetGame()
{
    INetSession* session = GetNetSession();
    INetState* state = STAB_SEL(session ? session->GetState() : 0, session->GetState());   // SH3A-15: no Multiplayer.Master (act not loaded): as single player (0x29b, as without a state)
    if (!state)
        return 0x29b;
    if (atoi(NetCfg().m_maxPlayers) > 8) {
        if (!g_pExitPrompt_r3->m_running) {
            char* title = g_MenuStrings.GetString(0xbc2);
            g_pExitPrompt_r3->ShowOK(title, GetNetErrorText(5008));
        }
        return 5008;
    }
    session->SetHost(1);
    CNetSessionDesc* desc = state->GetDesc();
    NetCfg().FillSession(desc);
    int mode;
    if (GetSessionGame() && GetSessionGame()->GetStatus())
        mode = 5;
    else {
        mode = 4;
        desc->m_port = 0x4970;
    }
    if (!state->Command(mode, desc)) {     // SetDesc in each branch (codegen-recipes item 45: the extra IL reference puts state in edi)
        state->SetDesc(desc);
        return state->GetError();
    }
    state->SetDesc(desc);
    NetCfg().Save();
    if (0) NS_Sink(); return 0x29a;
}
