// SSource.h - the sound source controller of Sound.act and its data (name attested by __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\sound\SSource.h").
// Class names, member offsets and the exported members come from the export table; member
// names are not attested.  re/archive/docs/sound.md.
#ifndef SOUND_SSOURCE_H
#define SOUND_SSOURCE_H
#include "SoundCommon.h"
#include "../property/property.h"
// (the property names below are those of the sound library records and of the controller)
// Parameters of one sound (0x22C bytes; ctor 0x10007250, Copy 0x10007300 in SSource.cpp)
struct SOUND_API SoundInfo
{ ENG_NO_IMPLICIT_MOVE(SoundInfo)
    char  name[0x100];              // +0x000  "Name" ("default"): the library key
    char  waveName[0x100];          // +0x100  "WaveName" ("sample.wav"): file, relative to the library folder
    bool  isFolder;                 // +0x200  "IsFolder" (not read by Sound.act's code)
    bool  is3D;                     // +0x201  "Is3D" (1): positioned sound, else plain stereo
    bool  loop, play;               // +0x202  "Loop", "Play" (play: start on the first update)
    float delay;                    // +0x204  "Delay": seconds before a requested start (0..1000)
    float volume;                   // +0x208  "Volume" (100): percent
    float pitch;                    // +0x20C  "Pitch" (1): frequency factor
    float doppler;                  // +0x210  "DopplerFactor": 0 = no velocity sent
    float minRadius;                // +0x214  "MinRadius" (10): DirectSound min distance (world units x10)
    float maxRadius;                // +0x218  "MaxRadius" (100): max distance; the sound stops beyond maxRadius/10 world units
    float pitchVar, volumeVar;      // +0x21C  "PitchVar" (random +- added to Pitch at each start), "VolumeVar" (copied, never applied in Sound.act)
    int   category;                 // +0x224  "Category" (4 = FXMAIN): SoundMgr volume category, enum MUSIC..FX6
    int   priority;                 // +0x228  "Priority" (1): an idle sound is updated every 2^priority frames

    SoundInfo();
    void Copy(SoundInfo *src, unsigned int mask);
};

// The property that loads/saves a SoundInfo (vftable 0x1001e28c)
struct SOUND_API SoundInfoProp
{
    CProperty *m_pProp;             // +0x04  the "SoundInfo" group

    SoundInfoProp();
    virtual ~SoundInfoProp();
    int Load(SoundInfo *info, char *data, int size);
    int Save(SoundInfo *info, char *data);
};

// One entry of the sound data library (an sAutoList of SoundInfo)
struct SOUND_API SSourceData : public sAutoList
{ ENG_NO_IMPLICIT_MOVE(SSourceData)
    SoundInfo info;                 // +0x0C

    SSourceData(sAutoList **list) : sAutoList(list) {}
    // (implicit destructor)
};

class SOUND_API SoundDataLib       // the sound library: all named SoundInfo records loaded from one file
{
public: ENG_NO_IMPLICIT_MOVE(SoundDataLib)
    static SSourceData *pData;      // the records
    static char szFolder[];         // the folder of the library file (with the trailing separator)
    static bool Serialize(const char *file, bool load);
    static SSourceData *FindData(const char *name);
};

// A list link that holds an object (vftable 0x1001e848)
struct sHolderList : public sAutoList
{
    void *obj;                      // +0x0C
    sHolderList(sAutoList **list, void *o) : sAutoList(list) { obj = o; }
};

#define SOUNDSOURCE_CLASSID 0xAB65A3D0
#define SOUNDCTL_CLASSID    0x334CE3DB

// The sound source controller ("SoundSource", exported): attached to a scene object, plays one sound at the object's position
class SOUND_API SoundSourceCtl : public sController, public SoundInfo
{
public:
    unsigned int m_nFlags;          // +0x26C  -1; low 28 bits: SoundInfo::Copy mask from the library entry (0x40000000: wave in SoundDataLib::szFolder)
    char  m_szIdentifier[0x20];     // +0x270  "Identifier" (label)
    bool  m_bPlaying, m_unused_291; // +0x290  m_bPlaying: the sound is playing (as of the last update); m_unused_291: set false by the ctor, copied, never read (all modules checked)
    float m_fFinalVolume;           // +0x294  100: the volume (percent) sent to the CSSource
    bool  m_bFarStopped, m_bTimeCompCancel, m_bPauseList; // +0x298  0, 1, 1: stopped for distance; one-shot time-compression check; CSSource joins the global pause list
    int   m_nRampSteps;             // +0x29C  30: Message 6 (remaining steps of the volume ramp)
    bool  m_unused_2A0, m_unused_2A1, m_bUpdated; // +0x2A0  the first two: set false by the ctor, copied, never read; m_bUpdated: updated at least once (counted as active in SoundStats)
    int   m_nSiblings, m_nEq, m_nFx; // +0x2A4  -1, 0, 0: number of sibling sound controllers on the target; CSSource eq; CSSource fx
    int   m_nPrefill, m_nState; float m_fDelay; // +0x2B0  1, 1, 0: CSSource prefill; play state (see Action); seconds left before the start
    CSSource *m_pSound;             // +0x2BC  the DirectSound sound
    float m_vPos[3]; int m_unused_2CC; // +0x2C0  the last position (Doppler velocity); +0x2CC: nothing reads or writes it
    bool  m_bPosValid;              // +0x2D0  m_vPos is valid
    float m_fPrevDt;                // +0x2D4  1: the previous dt (seconds, clamped 0.001..10)
    int   m_nUpdates;               // +0x2D8  update counter (priority throttling)
    float m_fVolume, m_fCatVolume, m_fFadeVol; // +0x2DC  100, 100, 1: controller volume (percent), category level, fade factor
    sHolderList *m_pHolder;         // +0x2E8  link in sndlist
    bool  m_bCreated;               // +0x2EC  created (the first Action has run)

    static sHolderList *sndlist;

    SoundSourceCtl(sRuntimeInstance **list, sObject *obj);
    SoundSourceCtl(SoundSourceCtl &other);
    virtual ~SoundSourceCtl();
    virtual unsigned int GetClassID() { return SOUNDSOURCE_CLASSID; }
    virtual bool IsKindOf(unsigned int id)
    { return id == SOUNDSOURCE_CLASSID || id == SOUNDCTL_CLASSID || sController::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) SoundSourceCtl(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual void Create(const char *name, bool reset);              // [14]
    virtual void Play(bool play, bool loop);                        // [15]
    virtual void ResetBuffer();                                     // [16]
    virtual void Resume();                                          // [17]
    virtual void SetVolume(float v);                                // [18]
    virtual void SetDefVolume(float v);                             // [19]
    virtual void SetFadeVol(float v);                               // [20]
    virtual void SetPitch(float p);                                 // [21]
    virtual void SetRange(float lo, float hi);                      // [22]
    virtual void Enable3D(bool on);                                 // [23]
    virtual void RemoveIt();                                        // [24]
    virtual float GetPlayPos();                                     // [25]
    virtual float GetPlaySize();                                    // [26]
    virtual bool IsEnded();                                         // [27]

    void CheckTimeCompression(bool a, bool b);
    void ApplyVolume();
};

#endif // SOUND_SSOURCE_H
