// Playlist.h - the playlist controller "SoundPlaylist2" of Sound.act.  Original name and directory:
// __FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\sound\Playlist.h", included
// relative to the TU (EngAlloc lines 124 (Clone) and 160 (New) must stay).  "CPlaylist" is
// attested by its Trace messages; the member names and CPlaylistClass are not.  re/docs/sound.md.
#ifndef SOUND_PLAYLIST_H
#define SOUND_PLAYLIST_H
#include "SSource.h"

#define PLAYLIST_CLASSID 0x382A769F

// One file name found by LoadDirectory (0x104 bytes, a singly linked list)
struct PlaylistFile
{
    char name[0x100];
    PlaylistFile *next;             // +0x100

    PlaylistFile() { next = 0; }
    ~PlaylistFile() { if (next) delete next; }
};

class CPlaylist : public sController  // plays a list of sound files one after another (music, radio)
{
public:
    char  m_szName[0x100];          // +0x040  "Name"
    char  m_szIdent[0x100];         // +0x140  "Identifier"
    char  m_szDir[0x100];           // +0x240  "Directory"
    int   m_nPlayMode;              // +0x340  CPL_SINGLE, CPL_SEQUENCE, CPL_SHUFFLE
    int   m_nPreload;               // +0x344  CPL_NO_PRELOAD, CPL_FULL_PRELOAD
    int   m_nPreloadMode;           // +0x348  CPL_IMMEDIATELY, CPL_THREAD, CPL_UPDATE
    int   m_nWaitMode;              // +0x34C  CPL_FORCE_LOAD, CPL_WAIT_FOR_SONG
    float m_fDelayMin;              // +0x350  pause between tracks, seconds (random in min..max)
    float m_fDelayMax;              // +0x354
    float m_fDelay;                 // +0x358  the current pause, seconds
    float m_fTime;                  // +0x35C  time spent in it
    char (*m_pFiles)[0x100];        // +0x360  "Sounds": file names relative to data\sound
    int   m_nFiles;                 // +0x364
    sRuntimeClass *m_pSoundClass;   // +0x368  "SoundSource"
    int   m_bInit;                  // +0x36C  Setup done (first Action)
    int   m_nStatus;                // +0x370  1 stopped, 2 playing, 4 delay; 0x80 waiting
    SoundSourceCtl **m_ppSounds;    // +0x374  -1: being loaded by a thread
    int   m_nCurrent;               // +0x378  track index
    int   m_nNext;                  // +0x37C
    float m_fVolume;                // +0x380  100 (percent)
    int   m_bPlay;                  // +0x384  start on creation (from the library entry's "Play")
    int   m_bLoop;                  // +0x388  repeat the current track (library "Loop")
    int   m_bUseEq;                 // +0x38C  "UseEqualizer"
    int   m_bCanUseEq;              // +0x390  "CanUseEqualizer"
    int   m_bMsg6;                  // +0x394  Message 6 received while loading
    unsigned int m_nMsg6P1, m_nMsg6P2;
    int   m_bMsg8;                  // +0x3A0  Message 8 received while loading
    unsigned int m_nMsg8P1, m_nMsg8P2;
    bool  m_b3AC, m_b3AD;           // +0x3AC  passed to the tracks' SoundSourceCtl m_b299 / m_b29A
    int   m_nCategory;              // +0x3B0  4 (FXMAIN): the tracks' volume category

    CPlaylist(sRuntimeInstance **list, sObject *obj);
    CPlaylist(CPlaylist &other);
    virtual ~CPlaylist();
    virtual unsigned int GetClassID() { return PLAYLIST_CLASSID; }
    virtual bool IsKindOf(unsigned int id)
    { return id == PLAYLIST_CLASSID || id == SOUNDCTL_CLASSID || sController::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);





























































    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) CPlaylist(*this); } //@L124
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);

    void PrepareSound(int i, int prefill);    // A3-KES-01: the second argument goes to the sound's m_n2B0 = CSSource's prefill flag (1 = decode the first buffer now, 0 = CPL_UPDATE decodes per frame)
    int  IsLoaded(int i);
    int  WaitLoaded(int i);
    void Prepare(int i);
    void Play(unsigned int p1, unsigned int p2);
    void Stop(unsigned int p1, unsigned int p2);
    int  NextIndex();
    void Switch(int i);
    void PlayNext(float delay);
    void Decode(int i);
    int  LoadDirectory(char *dir);
    void Setup();
    void Update(float dt);
};

class CPlaylistClass : public CRuntimeProps
{
public:
    CPlaylistClass(const char *);
    virtual unsigned int GetClassID() { return PLAYLIST_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == PLAYLIST_CLASSID || sAutoList::IsKindOf(id); }
    virtual sRuntimeInstance *New(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {









        return new(__FILE__, __LINE__) CPlaylist(list, (sObject *)id0); //@L160
    }
};

#endif // SOUND_PLAYLIST_H
