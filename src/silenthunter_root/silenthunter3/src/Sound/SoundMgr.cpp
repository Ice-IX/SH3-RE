// SoundMgr.cpp - the sound manager (Sound.act).  The TU has no __FILE__ of its own (its only
// EngAlloc is SoundMgr.h's New); it lies between SoundList.cpp and SSource.cpp in link order.
// re/archive/docs/sound.md.
#include "SoundMgr.h"
#include "SSource.h"

// Sound.cpp (names not attested)
void SoundSystemInit();                                     // 0x10004a80
void SoundSystemClean();                                    // 0x10004ba0
void SoundSystemMessage(unsigned int p1, unsigned int p2);  // 0x10005720
// SdPlaylist.cpp: the list of the playlist controllers (name not attested)
extern sHolderList *g_pPlaylists;                           // 0x100324f4
// SoundFile.cpp: the memory file cache (name not attested)
extern MemoryFileCache g_FileCache;                         // 0x10027058

// The one manager (SoundMgr::Instance()); the game reaches it through the exported members
SoundMgr SoundMgr::mgr;

// Every category starts at volume 100 %, fade 1, not muted
// FUNCTION: SOUND 0x10006e90
SoundMgr::SoundMgr() : sRuntimeClass("SoundMgr", 0, (RuntimeCategory)0)
{
    for (int i = 0; i < SOUND_TYPES; i++) {
        m_nVolume[i] = 100;
        m_fFade[i] = 1.0f;
        m_bMute[i] = false;
    }
    m_bInit = false;
}

// FUNCTION: SOUND 0x10006ef0
void SoundMgr::Init()
{
    m_bInit = true;
    SoundSystemInit();
}

// Frees the sound library and releases the DirectSound device
// FUNCTION: SOUND 0x10006f00
void SoundMgr::Clean()
{
    SoundDataLib::Serialize(0, false);
    if (m_bInit)
        SoundSystemClean();
}

// Only acts on dt == 0: every sound source and playlist gets Action(-1), which completes a pending
// creation without advancing anything (when the engine sends dt == 0 is not established).
// FUNCTION: SOUND 0x10006f20
void SoundMgr::Action(float dt)
{
    if (dt == 0) {
        sHolderList *h;
        for (h = SoundSourceCtl::sndlist; h; h = (sHolderList *)h->next)
            if (h->obj)
                ((SoundSourceCtl *)h->obj)->Action(-1.0f);
        for (h = g_pPlaylists; h; h = (sHolderList *)h->next)
            if (h->obj)
                ((sRefTarget *)h->obj)->Action(-1.0f);
    }
}

// FUNCTION: SOUND 0x10006f90
int SoundMgr::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == 0)
        SoundSystemMessage(p1, p2);
    return 0;
}

// FUNCTION: SOUND 0x10006fb0
void SoundMgr::SetVolume(int type, int volume)
{
    if (IsValidType(type))
        m_nVolume[type] = volume;
}

// FUNCTION: SOUND 0x10006fd0
int SoundMgr::GetVolume(int type)
{
    if (IsValidType(type))
        return m_nVolume[type];
    return 0;
}

// The level of a category as a factor 0..1: (vol% * fade) * (master vol% * master fade) / 10000;
// 0 when the category or the master is muted
// FUNCTION: SOUND 0x10006ff0
float SoundMgr::GetCatVolume(int type)
{
    if (IsValidType(type) && !m_bMute[SOUND_MASTER] && !m_bMute[type])
        return m_nVolume[type] * m_fFade[type] * m_nVolume[SOUND_MASTER] * m_fFade[SOUND_MASTER] * 0.0001f;
    return 0.0f;
}

// FUNCTION: SOUND 0x10007040
void SoundMgr::SetFade(int type, float fade)
{
    if (IsValidType(type))
        m_fFade[type] = fade;
}

// FUNCTION: SOUND 0x10007060
void SoundMgr::LoadSoundData(const char *file)
{
    SoundDataLib::Serialize(file, true);
}

// Counts the sound controllers (see SoundStats); nMemory sums the buffers of the sounds that own
// their data (the first loader of a file; duplicates share its buffer)
// FUNCTION: SOUND 0x10007080
void SoundMgr::GetStats(SoundStats *stats)
{
    memset(stats, 0, sizeof(SoundStats));
    for (sHolderList *h = SoundSourceCtl::sndlist; h; h = (sHolderList *)h->next) {
        SoundSourceCtl *s = (SoundSourceCtl *)h->obj;
        if (s) {
            CSSource *snd = s->m_pSound;
            if (snd && snd->m_bValid && snd->m_pData)
                stats->nMemory += snd->m_nSize;
            if (s->is3D) {
                stats->n3D++;
                if (s->m_bUpdated)
                    stats->n3DPlaying++;
                if (s->m_bPlaying)
                    stats->n3DLooped++;
            } else {
                stats->n2D++;
                if (s->m_bUpdated)
                    stats->n2DPlaying++;
                if (s->m_bPlaying)
                    stats->n2DLooped++;
            }
        }
    }
}

// FUNCTION: SOUND 0x10007130
MemoryFileCache *SoundMgr::GetFileCache()
{
    return &g_FileCache;
}

// FUNCTION: SOUND 0x10007140
void SoundMgr::SetMute(int type, bool mute)
{
    if (IsValidType(type))
        m_bMute[type] = mute;
}

// FUNCTION: SOUND 0x10007160
bool SoundMgr::GetMute(int type)
{
    return !IsValidType(type) || m_bMute[type];
}

// Header (SoundMgr.h) and compiler-generated functions:
// FUNCTION: SOUND 0x10006cb0
// SoundMgr::GetClassID
// FUNCTION: SOUND 0x10006cc0
// SoundMgr::IsKindOf
// FUNCTION: SOUND 0x10006cf0
// SoundMgr::New
// FUNCTION: SOUND 0x10006d30
// SoundMgr::Instance
// FUNCTION: SOUND 0x10006d40
// SoundMgr::IsValidType
// FUNCTION: SOUND 0x10006d60
// SoundMgr::~SoundMgr
// FUNCTION: SOUND 0x10006d70
// SoundMgr::SoundMgr(const SoundMgr &)
// FUNCTION: SOUND 0x10006dd0
// SoundMgr::operator=
// FUNCTION: SOUND 0x10007190
// SoundMgr::`vector deleting destructor'
// FUNCTION: SOUND 0x10007210
// SoundMgrCtl::`scalar deleting destructor'
