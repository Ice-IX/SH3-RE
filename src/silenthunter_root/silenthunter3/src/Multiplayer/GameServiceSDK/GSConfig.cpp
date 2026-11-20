// GSConfig.cpp - the game-service SDK's server list (Multiplayer.act, 0x100100e0-0x1001034b, the first
// SDK object): the "Servers" section of the downloaded configuration file (GSDownload.ini: RouterIP%d,
// CDKeyServerIP%d, ProxyIP%d, NATServerIP%d, IRCIP%d and their ports).  No __FILE__: the file name and
// every name are FITTED.  /GS (GSGetServer has a cookie), no /EHsc (docs/multiplayer.md, ninth pass).
#include <stdio.h>
#include <string.h>
#include "GSSdk.h"

static CGSIniFile *s_pConfig;   // .bss 0x1005f988

// FUNCTION: MULTIPLAYER 0x100100e0
bool __stdcall GSLoadConfig(char *file)
{
    if (s_pConfig)
        delete s_pConfig;
    CGSIniFile *p = new CGSIniFile(file, true);
    s_pConfig = p;
    return p != 0;
}

// Server `index` of a kind from [Servers]: 0 router, 1 CD-key server, 2 proxy, 3 NAT server,
// 4 IRC server (keys <Kind>IP<n> / <Kind>Port<n>).  SH3's remote lobby reads routers 0..2.
// FUNCTION: MULTIPLAYER 0x10010130
bool __stdcall GSGetServer(int type, int index, char *ip, unsigned short *port)
{
    if (!s_pConfig)
        return false;
    char ipKey[0x81];
    char portKey[0x81];
    memset(ipKey, 0, sizeof(ipKey));
    memset(portKey, 0, sizeof(portKey));
    *port = 0;
    switch (type) {
    case 0:
        _snprintf(ipKey, 0x80, "RouterIP%d", index);
        _snprintf(portKey, 0x80, "RouterPort%d", index);
        break;
    case 1:
        _snprintf(ipKey, 0x80, "CDKeyServerIP%d", index);
        _snprintf(portKey, 0x80, "CDKeyServerPort%d", index);
        break;
    case 2:
        _snprintf(ipKey, 0x80, "ProxyIP%d", index);
        _snprintf(portKey, 0x80, "ProxyPort%d", index);
        break;
    case 3:
        _snprintf(ipKey, 0x80, "NATServerIP%d", index);
        _snprintf(portKey, 0x80, "NATServerPort%d", index);
        break;
    case 4:
        _snprintf(ipKey, 0x80, "IRCIP%d", index);
        _snprintf(portKey, 0x80, "IRCPort%d", index);
        break;
    default:
        return false;
    }
    if (!s_pConfig->GetString("Servers", ipKey, "", ip, 0x81))
        return false;
    *port = (unsigned short)s_pConfig->GetInt("Servers", portKey, 0);
    return true;
}

// FUNCTION: MULTIPLAYER 0x10010310
int __stdcall GSGetConfigInt(char *section, char *key, int def)
{
    if (!s_pConfig)
        return 0;
    return s_pConfig->GetInt(section, key, def);
}

// FUNCTION: MULTIPLAYER 0x10010330
void __stdcall GSUnloadConfig()
{
    if (s_pConfig) {
        delete s_pConfig;
        s_pConfig = 0;
    }
}
