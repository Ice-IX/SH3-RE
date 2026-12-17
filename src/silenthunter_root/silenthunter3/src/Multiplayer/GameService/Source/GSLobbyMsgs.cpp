// GSLobbyMsgs.cpp - the game-service library's lobby message handler (Multiplayer.act, 0x10043bc0-0x10044297,
// after GSLinkMsg.cpp).  No __FILE__: the file name and every name are ours.  CGSLinkHandler (vftable
// 0x10054e68): the message names, the builders and readers of the lobby messages (LOBBYSESSIONREMOVED ..
// LOBBYAUTHREPLY; each checks the message and its type) and a trace dump; its only virtual is the deleting
// destructor 0x10043c90.  Declarations: GSLinkMsg.h.  No /GS (docs/multiplayer.md).
#include "../../../Kernel/Kernel.h"
#include "GSLinkMsg.h"
#include "GSItem.h"
#include "GSLobbyInfo.h"

void GSLog(const char *fmt, ...);                           // 0x10041430
long GSTime();                                              // 0x10042260

// FUNCTION: MULTIPLAYER 0x10043bc0
CGSLinkHandler::CGSLinkHandler()
{
}

// FUNCTION: MULTIPLAYER 0x10043bd0
CGSLinkHandler::~CGSLinkHandler()
{
}

// FUNCTION: MULTIPLAYER 0x10043be0
const char *CGSLinkHandler::GetName(unsigned short type)
{
    switch (type) {
    case 0x65: return "LOBBYSESSIONNEW";
    case 0x66: return "LOBBYSESSIONREMOVED";
    case 0x67: return "LOBBYPLAYERNEW";
    case 0x68: return "LOBBYPLAYERREMOVED";
    case 0x69: return "LOBBYACTIVATE";
    case 0x6a: return "LOBBYMASTERCHANGED";
    case 0x6b: return "LOBBYSESSIONINFOCHANGED";
    case 0x6c: return "LOBBYSESSIONLOCKED";
    case 0x6d: return "LOBBYPING";
    case 0x6e: return "LOBBYPINGREPLY";
    case 0x6f: return "LOBBYAUTHREQUEST";
    case 0x70: return "LOBBYAUTHREPLY";
    }
    return "<UNKNOWN>";
}

// FUNCTION: MULTIPLAYER 0x10043c90
// ??_GCGSLinkHandler

// FUNCTION: MULTIPLAYER 0x10043cb0
short CGSLinkHandler::GetSessionNew(CGSLinkMsg *msg, CGSLobbyInfo *info)
{
    char name[0x100];
    if (!msg)
        return GSERR_NOARG;
    if (msg->m_nType != 0x65)
        return GSERR_TYPE;
    short r = msg->GetText(0, name, 0x21);
    if (r < 0)
        return r;
    info->SetName(name);
    r = msg->GetShort(1, &info->m_nPort);
    if (r < 0)
        return r;
    r = msg->GetText(2, info->m_Host, sizeof(info->m_Host));
    if (r < 0)
        return r;
    r = msg->GetInt(3, &info->m_nSessionNewArg3);
    if (r < 0)
        return r;
    r = msg->GetInt(4, &info->m_nSessionNewArg4);
    if (r < 0)
        return r;
    r = msg->GetInt(5, &info->m_nMaxPlayers);
    if (r < 0)
        return r;
    r = msg->GetInt(6, &info->m_nMaxSpectators);
    if (r < 0)
        return r;
    r = msg->GetBool(7, &info->m_bPassword);
    if (r < 0)
        return r;
    r = msg->GetBool(8, &info->m_bLocked);
    if (r < 0)
        return r;
    long now = GSTime();
    int t;
    r = msg->GetInt(9, &t);
    if (r < 0)
        return r;
    info->m_nStart = now - t;
    bool timed;
    r = msg->GetBool(10, &timed);
    if (r < 0)
        return r;
    if (timed) {
        r = msg->GetInt(11, &t);
        if (r < 0)
            return r;
        info->m_nEnd = now - t;
    } else
        info->m_nEnd = 0;
    r = msg->GetText(12, info->m_Game, sizeof(info->m_Game));
    if (r < 0)
        return r;
    r = msg->GetText(13, info->m_Info, sizeof(info->m_Info));
    if (r < 0)
        return r;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10043e70
short CGSLinkHandler::GetSessionRemoved(CGSLinkMsg *msg, char *name)
{
    if (!msg)
        return GSERR_NOARG;
    if (msg->m_nType != 0x66)
        return GSERR_TYPE;
    short r = msg->GetText(0, name, 0x21);
    if (r < 0)
        return r;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10043eb0
short CGSLinkHandler::GetPlayerNew(CGSLinkMsg *msg, char *player, char *session, bool *flag)
{
    if (!msg)
        return GSERR_NOARG;
    if (msg->m_nType != 0x67)
        return GSERR_TYPE;
    short r = msg->GetText(0, player, 0x10);
    if (r < 0)
        return r;
    r = msg->GetText(1, session, 0x21);
    if (r < 0)
        return r;
    r = msg->GetBool(2, flag);
    if (r < 0)
        return r;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10043f20
short CGSLinkHandler::GetPlayerRemoved(CGSLinkMsg *msg, char *player, char *session)
{
    if (!msg)
        return GSERR_NOARG;
    if (msg->m_nType != 0x68)
        return GSERR_TYPE;
    short r = msg->GetText(0, player, 0x10);
    if (r < 0)
        return r;
    r = msg->GetText(1, session, 0x21);
    if (r < 0)
        return r;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10043f80
short CGSLinkHandler::GetMasterChanged(CGSLinkMsg *msg, char *player, char *session)
{
    if (!msg)
        return GSERR_NOARG;
    if (msg->m_nType != 0x6a)
        return GSERR_TYPE;
    short r = msg->GetText(0, player, 0x10);
    if (r < 0)
        return r;
    r = msg->GetText(1, session, 0x21);
    if (r < 0)
        return r;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10043fe0
short CGSLinkHandler::MakeActivate(CGSLinkMsg *msg, unsigned short id, bool on)
{
    if (!msg)
        return GSERR_NOARG;
    short r = msg->Make(id, 0x69, 0);
    if (r < 0)
        return r;
    r = msg->AddBool(on);
    if (r < 0)
        return r;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10044030
short CGSLinkHandler::GetSessionInfo(CGSLinkMsg *msg, char *session, char *info)
{
    if (!msg)
        return GSERR_NOARG;
    if (msg->m_nType != 0x6b)
        return GSERR_TYPE;
    short r = msg->GetText(0, session, 0x21);
    if (r < 0)
        return r;
    r = msg->GetText(1, info, 0x80);
    if (r < 0)
        return r;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10044090
short CGSLinkHandler::GetSessionLocked(CGSLinkMsg *msg, char *session, bool *locked)
{
    if (!msg)
        return GSERR_NOARG;
    if (msg->m_nType != 0x6c)
        return GSERR_TYPE;
    short r = msg->GetText(0, session, 0x21);
    if (r < 0)
        return r;
    r = msg->GetBool(1, locked);
    if (r < 0)
        return r;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100440f0
short CGSLinkHandler::MakePing(CGSLinkMsg *msg, unsigned short id, int a, int b)
{
    if (!msg)
        return GSERR_NOARG;
    short r = msg->Make(id, 0x6d, 0);
    if (r < 0)
        return r;
    r = msg->AddInt(a);
    if (r < 0)
        return r;
    r = msg->AddInt(b);
    if (r < 0)
        return r;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10044150
short CGSLinkHandler::GetPingReply(CGSLinkMsg *msg, int *a, int *b)
{
    if (!msg)
        return GSERR_NOARG;
    if (msg->m_nType != 0x6e)
        return GSERR_TYPE;
    short r = msg->GetInt(0, a);
    if (r < 0)
        return r;
    r = msg->GetInt(1, b);
    if (r < 0)
        return r;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100441b0
short CGSLinkHandler::MakeAuthRequest(CGSLinkMsg *msg, unsigned short id, const char *user, const char *key)
{
    if (!msg)
        return GSERR_NOARG;
    short r = msg->Make(id, 0x6f, 0);
    if (r < 0)
        return r;
    r = msg->AddString(user, 0x10);
    if (r < 0)
        return r;
    r = msg->AddString(key, 0x11);
    if (r < 0)
        return r;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10044210
short CGSLinkHandler::GetAuthReply(CGSLinkMsg *msg, bool *ok, char *text, short *value)
{
    if (!msg)
        return GSERR_NOARG;
    if (msg->m_nType != 0x70)
        return GSERR_TYPE;
    *value = msg->m_nValue;
    short r = msg->GetBool(0, ok);
    if (r < 0)
        return r;
    r = msg->GetText(1, text, 0x10);
    if (r < 0)
        return r;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10044270
void CGSLinkHandler::Dump(CGSLinkMsg *msg)
{
    GSLog("[%s(%d)] [Params %d]\n", GetName(msg->m_nType), msg->m_nType, msg->m_nCount);
}
