// Master.h - the master's interface (ID 0xAB0220BA), IMaster (reconstruction; the original header is not
// attested).  FITTED: the names (P12: "CreateWriter" makes the replay reader, "CreateReaderA/B" the writers;
// NewConfig makes the download manager, DeleteObject releases it; DisconnectClient returns the client's
// network callback).  Master.cpp implements it; the pages reach it through the runtime class
// "Multiplayer.Master" (Pages.h QueryMaster).
#ifndef MULTIPLAYER_MASTER_H
#define MULTIPLAYER_MASTER_H

#include "ServerInfo.h"         // SServerInfo

class CLobby;
class CGameServer;
class CClient;
class CLobbyRemote;
class CReplayMux;
class CReplayReader;
class CReplayWriter;
class CGSConfig;
struct sVirtual;

class IMaster
{
public:
    virtual ~IMaster() {}
    virtual short CreateLobby(void *owner) = 0;              // 1
    virtual short ReleaseLobby() = 0;
    virtual CLobby *GetLobby() = 0;
    virtual short CreateServer(SServerInfo *info, int arg) = 0;   // 4
    virtual short ReleaseServer() = 0;
    virtual CGameServer *GetServer() = 0;
    virtual short CreateClient() = 0;                        // 7
    virtual short ReleaseClient() = 0;
    virtual CClient *GetClient() = 0;
    virtual short CreateRemoteLobby(void *arg) = 0;          // 10
    virtual short ReleaseRemoteLobby() = 0;
    virtual CLobbyRemote *GetRemoteLobby() = 0;
    virtual void StartThread() = 0;                          // 13
    virtual void StopThread() = 0;
    virtual void *GetCurrentPage() = 0;                      // 15
    virtual int DisconnectClient() = 0;
    virtual CReplayMux *CreateRecorder() = 0;                       // 17
    virtual CReplayReader *CreateWriter() = 0;
    virtual CReplayWriter *CreateReaderA() = 0;
    virtual CReplayWriter *CreateReaderB() = 0;
    virtual bool HasRecorder() = 0;                          // 21
    virtual bool HasWriter() = 0;
    virtual bool HasReaderA() = 0;
    virtual bool HasReaderB() = 0;
    virtual bool ReleaseRecorder() = 0;                      // 25
    virtual bool ReleaseWriter() = 0;
    virtual bool ReleaseReaderA() = 0;
    virtual bool ReleaseReaderB() = 0;
    virtual CGSConfig *NewConfig() = 0;                      // 29
    virtual void DeleteObject(sVirtual *p) = 0;
    virtual int GetMode() = 0;                               // 31
    virtual void SetMode(int mode) = 0;
    virtual SServerInfo *NewSessionInfo() = 0;              // 33
    virtual bool DeleteSessionInfo(SServerInfo *p) = 0;
};

#endif
