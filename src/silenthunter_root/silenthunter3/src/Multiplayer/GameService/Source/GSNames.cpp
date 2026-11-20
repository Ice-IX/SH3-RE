// GSNames.cpp - the game-service library's debug names (Multiplayer.act, 0x10045c40-0x10045f20, after
// GSSelect.cpp): the system message names (REGISTER .. TESTCONNECTION, IDs 0xce-0xfa), the message
// destinations, the disconnect reasons and the bandwidth classes.  No __FILE__: the file name and the
// function names are FITTED; the case order is the order of the original's case blocks.  No /GS.
#include "GameService.h"

// FUNCTION: MULTIPLAYER 0x10045c40
const char *GSMessageName(unsigned char v)
{
    switch (v) {
    case 0xfa:
        return "REGISTER";
    case 0xf9:
        return "MYID";
    case 0xf8:
        return "CREATEGROUP";
    case 0xf7:
        return "DELETEGROUP";
    case 0xf6:
        return "EMPTYGROUP";
    case 0xf5:
        return "ADDINGROUP";
    case 0xf4:
        return "REMOVEFROMGROUP";
    case 0xf3:
        return "NEWPLAYER";
    case 0xf2:
        return "PLAYERLEFT";
    case 0xf1:
        return "NEWMASTER";
    case 0xf0:
        return "SERVERTIME";
    case 0xef:
        return "PLAYERINFOS";
    case 0xee:
        return "CANCELDATABASE";
    case 0xed:
        return "UDPCONNECT";
    case 0xdd:
        return "SERVERPING";
    case 0xdc:
        return "DISCONNECT";
    case 0xdb:
        return "LOCKSESSION";
    case 0xda:
        return "SESSIONINFO";
    case 0xd9:
        return "KICK";
    case 0xd8:
        return "PLAYERDATA";
    case 0xd5:
        return "ENABLEMASTER";
    case 0xd7:
        return "STARTGAME";
    case 0xd4:
        return "UDPADDRESS";
    case 0xd3:
        return "UDPCHECK";
    case 0xd2:
        return "UDPREPLY";
    case 0xd1:
        return "PLAYERPING";
    case 0xd0:
        return "PLAYERPINGREPLY";
    case 0xcf:
        return "GAMERESULT";
    case 0xce:
        return "TESTCONNECTION";
    }
    return "UNKNOWN";
}

// FUNCTION: MULTIPLAYER 0x10045dc0
const char *GSDestinationName(unsigned char v)
{
    switch (v) {
    case 1:
        return "OTHERS";
    case 8:
        return "OTHERPLAYERS";
    case 2:
        return "GROUP";
    case 3:
        return "ONE";
    case 4:
        return "SERVER";
    case 5:
        return "ALL";
    case 6:
        return "ALLPLAYERS";
    case 7:
        return "ALLSPECTATORS";
    case 9:
        return "GAMESYS";
    }
    return "INVALID";
}

// FUNCTION: MULTIPLAYER 0x10045e40
const char *GSDisconnectReason(int v)
{
    switch (v) {
    case 2:
        return "Session locked";
    case 3:
        return "Not allowed";
    case 4:
        return "Kicked";
    case 5:
        return "Server closed";
    case 6:
        return "No more players allowed";
    case 7:
        return "Incorrect password";
    case 8:
        return "Incorrect version";
    case 9:
        return "End of game";
    case 10:
        return "Invalid game result";
    }
    return "Unknown";
}

// FUNCTION: MULTIPLAYER 0x10045ec0
const char *GSBandwidthName(unsigned short v)
{
    switch (v) {
    case 0:
        return "NOLIMIT";
    case 1:
        return "33K";
    case 2:
        return "48K";
    case 3:
        return "56K";
    case 4:
        return "64K";
    case 5:
        return "128K";
    case 6:
        return "256K";
    }
    return "INVALID";
}
