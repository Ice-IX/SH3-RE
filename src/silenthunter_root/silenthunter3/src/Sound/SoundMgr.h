// SoundMgr.h - the sound manager (sRuntimeClass "SoundMgr") of Sound.act.  Original name and
// directory: __FILE__ "e:\ubi_projects\...\src\sound\SoundMgr.h" (EngAlloc line 29, New).
// Exported members from the export table; member names and SoundMgrCtl are not attested.
#ifndef SOUND_SOUNDMGR_H
#define SOUND_SOUNDMGR_H
#include "SoundCommon.h"

#define SOUNDMGR_CLASSID 0x16675822
#define SOUND_TYPES      256
#define SOUND_MASTER     (SOUND_TYPES - 1)

struct SoundStats;
class MemoryFileCache;

// The (empty) controller SoundMgr::New creates
struct SoundMgrCtl : public sController
{
    SoundMgrCtl(sRuntimeInstance **list) : sController(list) {}
};

// The manager: per sound type volume (0..100), fade factor and mute; type 255 is the master
class SOUND_API SoundMgr : public sRuntimeClass
{
public: ENG_NO_IMPLICIT_MOVE(SoundMgr)
    virtual unsigned int GetClassID() { return SOUNDMGR_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SOUNDMGR_CLASSID || sRuntimeClass::IsKindOf(id); }
    virtual sRuntimeInstance *New(sRuntimeInstance **list, unsigned int, unsigned int)
    {
        return new(__FILE__, __LINE__) SoundMgrCtl(list);
    }
    static SoundMgr *Instance() { return &mgr; }
protected:
    bool IsValidType(int type) { return type >= 0 && type < SOUND_TYPES; }
public:
    // (no declared destructor: the exported ??1SoundMgr is compiler-generated)

    // The "type" of all these is a sound category (SoundInfo's "Category", 0..254; 255 = master).
    // Volumes are percent (0..100), fades are factors (1 = unchanged); the effective level of a
    // category, GetCatVolume, is vol * fade * master vol * master fade / 10000, i.e. 0..1.
    virtual void Action(float dt);      // dt == 0: refreshes every source and playlist (Action(-1))
    virtual void Init();
    virtual void Clean();
    virtual int  Message(int msg, unsigned int p1, unsigned int p2);   // msg 0: forwarded to the DirectSound layer
    virtual void SetVolume(int type, int volume);
    virtual int  GetVolume(int type);
    virtual float GetCatVolume(int type);
    virtual void SetFade(int type, float fade);
    virtual void SetMute(int type, bool mute);
    virtual bool GetMute(int type);
    virtual void LoadSoundData(const char *file);  // loads the sound library (SoundDataLib::Serialize)
    virtual void GetStats(SoundStats *stats);      // counts the SoundSourceCtl instances (debug display)
    virtual MemoryFileCache *GetFileCache();       // the shared cache of sound files kept in memory

protected:
    int   m_nVolume[SOUND_TYPES];   // +0x014  100
    float m_fFade[SOUND_TYPES];     // +0x414  1
    bool  m_bMute[SOUND_TYPES];     // +0x814
    bool  m_bInit;                  // +0x914

    SoundMgr();
    static SoundMgr mgr;
};

// Sound statistics filled by SoundMgr::GetStats: sound controllers by kind (2D/3D); "Playing"
// counts those updated at least once (m_b2A2), "Looped" those whose sound is playing (m_b290):
// the field names are guesses.  nMemory = bytes of the sound buffers that own their data.
struct SoundStats
{
    int n2D;                        // +0x00
    int n2DPlaying;                 // +0x04
    int n2DLooped;                  // +0x08
    int n3D;                        // +0x0C
    int n3DPlaying;                 // +0x10
    int n3DLooped;                  // +0x14
    int n18;                        // +0x18  (not written by GetStats; meaning unknown)
    int nMemory;                    // +0x1C
};

#endif // SOUND_SOUNDMGR_H
