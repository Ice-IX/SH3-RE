// FileTransfer.h - the download manager of the multiplayer controllers, as the master and the session page use
// it (reconstruction; the original header is not attested).  FITTED: the names.  FileTransfer.cpp defines it.
#ifndef MULTIPLAYER_FILETRANSFER_H
#define MULTIPLAYER_FILETRANSFER_H

struct SPlayerId;
class IClientPlayers;

// The download path of a file for a player (BuildPath).
typedef char *(*PathBuilder)(char *name, SPlayerId *player, unsigned char slot);

// The download manager's interface.
class IGSDownload
{
public:
    virtual ~IGSDownload() {}
    virtual void Update(int) = 0;                                   // 1
    virtual short Load(char *file, char *name) = 0;                 // 2
    virtual short Send(char *name, PathBuilder fn) = 0;             // 3
    virtual short AddFile(char *name) = 0;                          // 4
    virtual bool IsComplete() = 0;                                  // 5
};

IGSDownload *CreateGSDownload(IClientPlayers *players);     // 0x10005320 (the master's CreateDownload)
void ReleaseDownload(IGSDownload *d);                       // 0x10002f80 (the master's ReleaseDownload)

#endif
