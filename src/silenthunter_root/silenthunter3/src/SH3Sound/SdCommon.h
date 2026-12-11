// SdCommon.h - declarations shared by the SH3Sound.act translation units (name not attested: no
// __FILE__, no EngAlloc).  SH3Sound.act holds the game-side sound controllers of SH3; the sounds
// themselves are "SoundSource" controllers of Sound.act (found below a game object by their
// identifier, or created with sRuntimeClass "SoundSource") driven through sVirtual::Message:
//   Message(1, play, loop)        start (play != 0) / stop
//   Message(2, (uint)&volume, 0)  volume (0..100)
//   Message(3, (uint)&pitch, 0)   pitch factor
// re/docs/sh3sound.md.
#ifndef SH3SOUND_SDCOMMON_H
#define SH3SOUND_SDCOMMON_H
#include <string.h>
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "TRuntime.h"

#define SOUNDSOURCE_CLASSID   0xAB65A3D0      // Sound.act "SoundSource"
#define SOUNDCTL_CLASSID      0x334CE3DB      // IsKindOf marker of the SH3 sound controllers

#define FLD(type, p, ofs) (*(type *)((char *)(p) + (ofs)))

// Sound.act's sound source (an sController; only the members used here)
struct SoundSource : public sController     // (Sound.act's SoundSourceCtl, src/Sound/SSource.h; declared again here by its slots)
{
    // +0x40: Sound.act's SoundInfo (names as in Sound/SSource.h)
    char  m_szName[0x100];          // +0x40  SoundInfo::name, the library key
    char  waveName[0x100];          // +0x140 file, relative to the library folder
    bool  isFolder;                 // +0x240
    bool  is3D;                     // +0x241 positioned sound
    unsigned char m_b242;           // +0x242 SoundInfo::loop
    bool  play;                     // +0x243 start on the first update
    float delay, volume, pitch, doppler;   // +0x244
    float minRadius;                // +0x254 DirectSound min distance (world units x10)
    float maxRadius;                // +0x258 the sound stops beyond maxRadius / 10 world units
    float pitchVar, volumeVar;      // +0x25C
    int   m_nPriority;              // +0x264  in Sound.act's layout this is SoundInfo::category (volume category: 0 MUSIC, 3 SPEECH, 4 FXMAIN, ...)
    int   _unk268;                  // +0x268  SoundInfo::priority
    // +0x26C: SoundSourceCtl's own members (Sound/SSource.h)
    int   m_nFlags;                 // +0x26C  library copy mask (CreateSoundSource clears 0x1000: keep the category)
    char  m_szIdent[0x20];          // +0x270 identifier ("Ambient.Wind", ...)
    bool  m_b290, m_b291;           // +0x290 m_b290: playing (as of the last update)
    float m_fFinalVolume;           // +0x294 the volume (percent) sent to the sound
    bool  m_b298, m_b299, m_b29A;   // +0x298 stopped for distance; one-shot time-compression check; joins the global pause list

    virtual void vf14(void *a, int b, int c);          // [14]
    virtual void Play(bool play, unsigned char loop);  // [15]
    virtual void vf16(int on);                         // [16]
    virtual void vf17(int level);                      // [17]
    virtual void SetVolume(float volume);              // [18]
    virtual void vf19(); virtual void vf20(); virtual void vf21(float); virtual void vf22(); virtual void vf23(); virtual void vf24();
    virtual float GetPosition();                       // [25]
    virtual float GetLength();                         // [26]
};

// The sound manager of Sound.act (sRuntimeClass "SoundMgr"; only the slots used here)
struct ISoundMgr : public sVirtual
{
    virtual void vf04(); virtual void vf05(); virtual void vf06(); virtual void vf07(); virtual void vf08();
    virtual void Action(float dt);                           // [9]
    virtual void vf10();                                     //      (Sound.act: Init)
    virtual void Reset();                                    // [11] (Sound.act: Clean)
    virtual void SetVolume(int channel, int volume);         // [12] channel = volume category, 255 master
    virtual int  GetVolume(int channel);                     // [13]
    virtual void vf14();                                     //      (Sound.act: GetCatVolume)
    virtual void SetParam(int channel, float value);         // [15] (Sound.act: SetFade, a category's fade factor)
    virtual void vf16(); virtual void vf17();
    virtual void Load(char *file);                           // [18]
    virtual void GetStats(int *stats);                       // [19]
};

#define OFS(T, m) (&((T *)0)->m)

// A random gust envelope: a list of (duration, level) keys played once (SdAmbient's wind)
struct GustKey { float dur; float val; };  // seconds, level factor
struct Gust
{
    bool    m_bActive;              // +0x00  the wind loop is playing for this gust
    float   m_fTime;                // +0x04  1000 = over; negative = waiting before the gust
    GustKey m_Keys[16];             // +0x08
    float   m_fPitch;               // +0x88  1.0: pitch factor of the wind loop for this gust
    int     m_nKeys;                // +0x8C
    int     m_nKey;                 // +0x90

    Gust();                         // SdAlgo.cpp
    Gust *Update(float dt);         // SdAlgo.cpp
    void Init(float wind);          // SdAmbient.cpp
    float Get();                    // SdAmbient.cpp
};

void NextSoundFrame();               // SdAlgo.cpp
float RandomRange(float lo, float hi);  // SdAlgo.cpp (out of line; SdAmbient inlines its own copy)
inline float Random01() { return (float)(Random32() * (1.0 / 4294967296.0)); }
inline float RandomRangeInl(float lo, float hi)
{
    if (lo >= hi)
        return hi;
    return (float)(Random01() * (double)(hi - lo)) + lo;
}

// Finds a sound source by identifier (Message: p1 = the candidate)
struct CSoundFinder : public sVirtual
{
    char *m_pszIdent;
    CSoundFinder(char *ident) { m_pszIdent = ident; }
    virtual int Message(int msg, unsigned int p1, unsigned int p2)
    {
        sRuntimeInstance *s = (sRuntimeInstance *)p1;
        if (s->IsKindOf(SOUNDSOURCE_CLASSID) && !strcmp(m_pszIdent, (char *)s + 0x270))
            return (int)s;
        if (s->IsKindOf(0x382A769E) && !strcmp(m_pszIdent, (char *)s + 0x14C))
            return (int)s;
        if (s->IsKindOf(0x382A769F) && !strcmp(m_pszIdent, (char *)s + 0x140))
            return (int)s;
        return 0;
    }
};

// Runs a finder on an object and on its sub-object/controller/... lists
struct CObjectSweep : public sVirtual
{
    sVirtual    *m_pFinder;         // +0x04
    unsigned int m_nParam;          // +0x08
    unsigned int m_nFlags;          // +0x0C  2 the object, 4 sub-objects, 8 controllers, 0x10 +0xA0
    CObjectSweep(sVirtual *finder, unsigned int param, unsigned int flags) { m_pFinder = finder; m_nParam = param; m_nFlags = flags; }
    virtual int Message(int msg, unsigned int p1, unsigned int p2)
    {
        sObject *obj = (sObject *)p1;
        int r;
        if ((m_nFlags & 2) && (r = m_pFinder->Message(m_nParam, p1, p2)) != 0)
            return r;
        if ((m_nFlags & 4) && (r = (int)((sAutoList *)obj->subObjects)->Sweep(m_pFinder, m_nParam)) != 0)
            return r;
        if ((m_nFlags & 8) && (r = (int)((sAutoList *)obj->controllers)->Sweep(m_pFinder, m_nParam)) != 0)
            return r;
        if ((m_nFlags & 0x10) && (r = (int)FLD(sAutoList *, obj, 0xA0)->Sweep(m_pFinder, m_nParam)) != 0)
            return r;
        return 0;
    }
};

static SoundSource *FindSoundSource(sObject *obj, char *ident);
// (defined at the end of SdAmbient.cpp and SdSubCtl.cpp, after its users: the callers are deferred,
// as in the original's function order; the blank lines keep the line count)




// Entry of a list of controllers (SdDetect's and SdProxyStop's registries)
struct CListLink : public sAutoList
{
    void *m_pOwner;                 // +0x0C
    CListLink(sAutoList **list, void *owner) : sAutoList(list) { m_pOwner = owner; }
};

// The environment shared by the controllers (defined in SdAmbient.cpp)
extern int   g_nAmbientEnv;         // 1 outside above water, 2 outside below, 3 interior (or periscope), 4 hydrophone
extern int   g_nAmbientEnvOld;
extern bool  g_bCameraAboveWater;   // camera type "periscope" (see SdAmbient.cpp)
extern bool  g_bCameraBelow;
extern float g_fWindSpeed;          // holds the submarine's depth value (SdSubCtl), see SdAmbient.cpp
extern bool  g_bUseHydrophone;
extern int   g_nShipCount;          // SdShipCtl.cpp
extern sController *g_pSubCtl;     // SdSubCtl.cpp: the player submarine's controller
extern int   g_nSoundFrame;         // .data, 1
extern float g_fMusicVolume;        // .data, 1.0; name is ours: the hydrophone gain (SonarCtl, SHSound message 0x6E)
extern float g_afFade[6];           // .data: cross-fade volumes 100, 99, 97, 93, 86, 30

// SdAirplane.cpp
float Clamp(float lo, float hi, float v);
float Map(float y0, float y1, float y2, float x0, float x1, float x2, float x);
// SdAmbient.cpp
void SoundPlay(SoundSource *s, bool play, bool loop);
void SoundVolume(SoundSource *s, float volume);
void SoundPitch(SoundSource *s, float pitch);
// SHSound.cpp
SoundSource *CreateSoundSource(sRuntimeInstance **list, void *target, unsigned int owner, char *file, char *ident,
                               int priority, bool reset, bool start);
// SonarCtl.cpp
SoundSource *FindSound(sObject *obj, char *ident);

#include "SdScene.h"   // SdScene (ours)

#endif // SH3SOUND_SDCOMMON_H
