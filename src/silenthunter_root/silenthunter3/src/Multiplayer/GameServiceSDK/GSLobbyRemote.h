// GSLobbyRemote.h - the game-service SDK's remote (ubi.com) lobby as the controllers see it (our view,
// moved here from LobbyRemote.cpp by P12 so that the functional stub GSLobbyStub.cpp defines the members
// LobbyRemote.cpp calls; the SDK's own header is not attested).  Needs Lobbies.h (SRouter) first.
#ifndef GSLOBBYREMOTE_H
#define GSLOBBYREMOTE_H

// --- the game-service library's remote lobby (our view: 0x120 bytes, seven vptrs; ctor
// 0x10012440, dtor 0x10012780; the controller overrides the callbacks of the primary vftable) ---
class IGSRemoteCallbacks
{
public:
    // 0-3 and 5-8: the SDK's own handlers of the router's messages (they decode one and call the callbacks
    // below); not pure in the original.  The arguments: their stack sizes there.  GSLobbyStub.cpp: empty.
    virtual void vf00(int a, int b, int c, int d, int e, int f, int g, int h, int i);   // 0x10012820
    virtual void vf01(int a, int b, int c, int d);                                  // 0x10012880
    virtual void vf02(int a, int b);                                                // 0x100128e0
    virtual void vf03(int a, int b);                                                // 0x10012910
    virtual void vf04(int a, int b) {}
    virtual void vf05();                            // 0x10012940 (jumps to OnDisconnect)
    virtual void vf06(int a, int b);                                                // 0x10012950
    virtual void vf07(int a, int b);                // 0x10012970 (jumps to OnCreated)
    virtual void vf08(int a, int b, int c, int d);  // 0x10012980 (jumps to vf22)
    virtual ~IGSRemoteCallbacks() {}                                        // 9
    virtual void OnSession(int lobby, int id, short type, char *name, int e, char *host,
                           int g, int h, char *version, char *info, void *data, unsigned int size,
                           int maxPlayers, int c0, int players, int c4, char *addr,
                           char *altAddr, int s) = 0;                       // 10
    virtual void OnLogout(int err, int flag, int c) = 0;                    // 11
    virtual void OnLogin(char code, int err, int c) = 0;                    // 12
    virtual void OnDisconnect() = 0;                                        // 13
    virtual void OnLobbyLost() = 0;                                         // 14
    virtual void OnRefreshDone() = 0;                                       // 15
    virtual void OnJoined(int lobby, int id, int c, int d, int e, int f, int g) = 0; // 16
    virtual void vf17(int a, int b, int c, int d) = 0;
    virtual void OnLeft(char code, int err) = 0;                            // 18
    virtual void OnCreated(char code, int err) = 0;                         // 19
    virtual void vf20(int a, int b, int c) = 0;
    virtual void vf21(int a, int b, int c) = 0;
    virtual void vf22(int a, int b, int c, int d) = 0;
};

class IGSRemoteBase1
{
public:
    virtual void b1_13(int a, int b, int c, int d, int e, int f) {}
    virtual void b1_14(int a, int b, int c, int d, int e) {}
};

class IGSRemoteBase2
{
public:
    virtual void b2_12(int a0, int a1, int a2, int a3, int a4, int a5, int a6, int a7, int a8,
                       int a9, int a10, int a11) {}
};

class IGSRemoteBase3 { public: virtual void b3_00(int a, int b) {} };
class IGSRemoteBase4 { public: virtual void b4_00(int a, int b, int c) {} };
class IGSRemoteBase5 { public: virtual void b5_00(int a, int b, int c) {} };
class IGSRemoteBase6 { public: virtual void b6_00() {} };

class CGSLobbyRemote : public IGSRemoteCallbacks, public IGSRemoteBase1, public IGSRemoteBase2,
                       public IGSRemoteBase3, public IGSRemoteBase4, public IGSRemoteBase5,
                       public IGSRemoteBase6
{
public:
    CGSLobbyRemote();                                                       // 0x10012440
    virtual ~CGSLobbyRemote();                                              // 0x10012780
    bool Login(SRouter *routers, unsigned short port, char *user, char *password, char *version); // 0x10012560
    void Process(int a, int b);                                             // 0x10012650
    void Logout();                                                          // 0x100126f0
    bool Connect(SRouter *routers, unsigned short port, char *version, char *name, char *b,
                 char *c, char *d, char *e, char *f);                       // 0x100129d0
    bool JoinLobby(char *b, char *c, char *d, char *e, char *f);            // 0x10012a20
    void LeaveSession(int lobby, int id);                                   // 0x10012d00
    bool Refresh(char *game);                                               // 0x10012f80
    void JoinSession(int lobby, int id, char *password, char *info, char *game, char *x, int y); // 0x10013060

    char m_GSData[0x120 - 0x1c];
};

#endif
