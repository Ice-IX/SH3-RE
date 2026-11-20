// SdPlaylist.h - the playlist render controller "SoundPlaylist" of Sound.act.  Original name and
// directory: __FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\sound\SdPlaylist.h",
// included relative to the TU (EngAlloc line 29, Clone, must stay).  Class and member names are
// not attested.  re/docs/sound.md.
#ifndef SOUND_SDPLAYLIST_H
#define SOUND_SDPLAYLIST_H
#include "SSource.h"

#define SDPLAYLIST_CLASSID 0x382A769E

class SdPlaylist : public sRenderController  // the older, simpler playlist: tracks at fixed intervals
{
public:
    SdPlaylist(sRuntimeInstance **list, sObject *obj);
    SdPlaylist(SdPlaylist &other);
    virtual ~SdPlaylist();
    virtual unsigned int GetClassID() { return SDPLAYLIST_CLASSID; }
    virtual bool IsKindOf(unsigned int id)
    { return id == SDPLAYLIST_CLASSID || id == SOUNDCTL_CLASSID || sRenderController::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);







    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) SdPlaylist(*this); } //@L29
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *, Transform3D *, bool) { return true; }
    virtual void Enable(bool play);                             // [16]
    virtual void Select(int i);                                 // [17] -1 next, -2 prev, -3 last, -4 random

    float m_fVolume;                // +0x040  100 (percent)
    bool  m_bPreload;               // +0x044  "Preload" (1; not read: every track is created on the first update)
    char  _pad45[7];
    char  m_szName[0x100];          // +0x04C  "Name"
    char  m_szIdent[0x20];          // +0x14C  "Identifier"
    int   m_nPlayMode;              // +0x16C  SINGLE, SEQUENCE, SHUFFLE
    float m_fDelay;                 // +0x170  "Delay": seconds between track starts
    float m_fRandomDelay;           // +0x174  "RandomDelay" (not read)
    int   m_nFiles;                 // +0x178
    int   m_nCurrent;               // +0x17C
    int   m_nNext;                  // +0x180
    char (*m_pFiles)[0x100];        // +0x184  "Sounds"
    SoundSourceCtl **m_ppSounds;    // +0x188
    bool  m_bPlay, m_bLoop, m_bWait; // +0x18C  enabled; keep going after a track (library "Loop"); counting down to the next start
    float m_fTime;                  // +0x190  seconds since the last start
    bool  m_bInit;                  // +0x194
    int   m_nId;                    // +0x198  creation number (count++)
    sHolderList *m_pHolder;         // +0x19C

    static int count;               // 0x100324f8

};

// The playlist controllers (0x100324f4; name not attested, SoundMgr.cpp walks it)
extern sHolderList *g_pPlaylists;

#endif // SOUND_SDPLAYLIST_H
