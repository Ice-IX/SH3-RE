// IReplayConverter.h - the replay file converter (Replay.cpp's CReplayConverter, g_ReplayConverter; .CRT$XCU
// slot 13) as the pages hand it out (IPage::GetConverter).  Shared by Multiplayer.act and sh3.exe (PageReplay,
// PageLoadInMission: the replay of the last mission converted to a mission file).  Reconstruction; the names
// are ours.
#ifndef MULTIPLAYER_IREPLAYCONVERTER_H
#define MULTIPLAYER_IREPLAYCONVERTER_H

#include <stdio.h>

class IReplayConverter
{
public:
    virtual ~IReplayConverter() {}
    virtual int Convert(FILE *in, FILE *out) = 0;           // 1
    virtual int ConvertFile(char *src, char *dst) = 0;      // 2  0: ok
};

#endif
