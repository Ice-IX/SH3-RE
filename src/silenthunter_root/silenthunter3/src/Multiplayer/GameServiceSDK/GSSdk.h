// GSSdk.h - declarations shared by the reconstructed game-service SDK sources (Multiplayer.act, the
// /GS part of the ubi.com library).  FITTED: the header and every name in it.
#ifndef GSSDK_H
#define GSSDK_H

#include <stddef.h>

// The application's allocator callbacks (LobbyRemote.cpp, 0x10005350/0x10005370).
void *__stdcall GSAlloc(unsigned int size);
void __stdcall GSFree(void *p);

// The configuration file reader (ctor 0x10012230; FITTED view: the calls bind by address).
class CGSIniFile
{
public:
    static void *operator new(size_t size) { return GSAlloc(size); }
    static void operator delete(void *p) { GSFree(p); }
    CGSIniFile(char *file, bool load);                                              // 0x10012230
    virtual ~CGSIniFile();
    bool GetString(char *section, char *key, char *def, char *buf, int size);       // 0x10010f70
    int GetInt(char *section, char *key, int def);                                  // 0x10011030
    char m_Data[0x2c];
};

#endif
