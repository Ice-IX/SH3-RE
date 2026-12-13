// GSClient.h - the game-service library's client interface IGSClient (GameClient.cpp's CGameClient implements it,
// the multiplayer controller's CClient uses it) and the client's callback IGSClientCallback (CClient implements it).
// ours: the header and every name in it except the OnReceive_* callbacks (CClient's Trace texts).
#ifndef GSCLIENT_H
#define GSCLIENT_H

struct SGameResult;

// The client's callback.
class IGSClientCallback
{
public:
    virtual void OnRegister(unsigned short id, char *key, unsigned int a, unsigned int b, char *name, bool c,
                            bool direct) = 0;                                                   // 0
    virtual void OnReceive_NewPlayer(unsigned short id, char *name, bool flag) = 0;             // 1
    virtual void OnReceive_PlayerLeft(unsigned short id) = 0;                                   // 2
    virtual void OnReceive_NewMaster(unsigned short id) = 0;                                    // 3
    virtual void OnDisconnected() = 0;                                                          // 4
    virtual void OnReceive_UserMessage(unsigned short from, unsigned char type, char *data, unsigned short size) = 0;
    virtual void OnKick(unsigned short id) = 0;                                                 // 6
    virtual void OnReceive_SessionInfo(unsigned short ev, unsigned int a, char *text) = 0;      // 7
    virtual void OnLockSession(bool locked) = 0;                                                // 8
    virtual void OnDisconnectReason(unsigned int reason) = 0;                                   // 9
    virtual void OnPlayerData(unsigned short id, char *a, char *b) = 0;                         // 10
    virtual void OnEnableMaster(bool a, bool b, unsigned short c) = 0;                          // 11
    virtual void OnText(char *text) = 0;                                                        // 12
    virtual void OnReceive_PlayerPing(unsigned short id, unsigned int ping, unsigned int loss) = 0;    // 13
    virtual void OnGameStarted() = 0;                                                           // 14
    virtual void OnGameStopped() = 0;                                                           // 15
    virtual void OnMsgCB(bool b) = 0;                                                           // 16
    virtual void OnTestResult(unsigned short id, unsigned int rate, bool ok) = 0;               // 17
};

class IGSClient
{
public:
    virtual short Init() = 0;
    virtual short Close() = 0;
    virtual short Process() = 0;
    virtual short SetLocalAddress(const char *addr) = 0;
    virtual short Connect(char *name, const char *addr, unsigned short port, char *key, bool flag, char *game) = 0;
    virtual short Disconnect() = 0;
    virtual short IsConnected() = 0;
    virtual short IsPlayerReady(unsigned short id) = 0;
    virtual short SetTimeout(unsigned int ms) = 0;
    virtual short SetCallback(IGSClientCallback *cb) = 0;
    virtual short SendToServer(unsigned char type, char *data, short size, int mode) = 0;
    virtual short SendToPlayer(unsigned short to, unsigned char type, char *data, short size, int mode, bool direct) = 0;
    virtual short SendToOthers(unsigned char type, char *data, short size, int mode, bool direct) = 0;
    virtual short SendToAll(unsigned char type, char *data, short size, int mode, bool direct) = 0;
    virtual short SendToWaiting(unsigned char type, char *data, short size, int mode, bool direct) = 0;
    virtual short SendToNew(unsigned char type, char *data, short size, int mode, bool direct) = 0;
    virtual short SendToReady(unsigned char type, char *data, short size, int mode, bool direct) = 0;
    virtual short StartTime() = 0;
    virtual short StopTime() = 0;
    virtual short IsTimeValid() = 0;
    virtual short GetServerTime(unsigned int *t) = 0;
    virtual short LockSession(bool lock) = 0;
    virtual short SetSessionInfo(char *info) = 0;
    virtual short Kick(unsigned short id) = 0;
    virtual short SetPlayerData(void *a, void *b) = 0;
    virtual short StartGame() = 0;
    virtual short StopGame() = 0;
    virtual short SendGameResult(SGameResult *r) = 0;
    virtual short BeginTest(unsigned short id, int rate, int size, int time) = 0;
};

short CreateGameClient(IGSClient **client);                 // 0x10037e90 (GameClient.cpp)
short ReleaseGameClient(IGSClient *client);                 // 0x100366d0

#endif
