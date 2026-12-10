// MPSerialize.h -- SerializeBytes: a byte block in or out of a stream, shared by Multiplayer/FileTransfer.cpp,
// Multiplayer/Replay.cpp.  Each file includes it where its own first copy stood (every call follows).  Needs CMPStream
// first.
#ifndef MULTIPLAYER_MPSERIALIZE_H
#define MULTIPLAYER_MPSERIALIZE_H

inline void SerializeBytes(CMPStream *s, char *p, unsigned int n)
{
    if (s->writing)
        s->WriteBytes(p, n);
    else
        s->ReadBytes(p, n);
}

#endif
