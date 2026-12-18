// SdPlaylist.cpp - the playlist render controller "SoundPlaylist" (Sound.act).  re/archive/docs/sound.md.
#include "SdPlaylist.h"
#include "../Utils/UtilsMisc.h"

class SdPlaylistClass : public CRuntimeProps
{
public:
    virtual unsigned int GetClassID() { return SDPLAYLIST_CLASSID; }
    virtual sRuntimeInstance *New(sRuntimeInstance **list, uintptr_t id0, uintptr_t)
    {

        return new(__FILE__, __LINE__) SdPlaylist(list, (sObject *)id0);
    }
    SdPlaylistClass();
};
#include "../Stability/Stability.h"
// FUNCTION: SOUND 0x100033d0
SdPlaylistClass::SdPlaylistClass()
{
    ExportClass("SoundPlaylist", "Playlist Render Controller.", (RuntimeCategory)1000,
        new(__FILE__, __LINE__) CStrProp("Name", "Playlist name (used also find properties in the library)", (void *)offsetof(SdPlaylist, m_szName), 0x100,
        new(__FILE__, __LINE__) CStrProp("Identifier", "Identifier", (void *)offsetof(SdPlaylist, m_szIdent), 0x20,
        new(__FILE__, __LINE__) CCopyProp("PlayMode", "enum { SINGLE, SEQUENCE, SHUFFLE }", "Play mode", (void *)offsetof(SdPlaylist, m_nPlayMode), 4,
        new(__FILE__, __LINE__) CCopyProp("Preload", "bool", "Preload all", (void *)offsetof(SdPlaylist, m_bPreload), 1,
        new(__FILE__, __LINE__) CCopyProp("Delay", "float", "Delay between items", (void *)offsetof(SdPlaylist, m_fDelay), 4,
        new(__FILE__, __LINE__) CCopyProp("RandomDelay", "float", "A random delay is added", (void *)offsetof(SdPlaylist, m_fRandomDelay), 4,
        new(__FILE__, __LINE__) CListProp("Sounds", "Sound list", (void *)offsetof(SdPlaylist, m_pFiles), (void *)offsetof(SdPlaylist, m_nFiles), 0x100,
        new(__FILE__, __LINE__) CStrProp("File", "Sound file", (void *)0, 0x100, 0), 0))))))));
}
ENG_ASSERT_OFFSET(SdPlaylist, m_szIdent, 0x14c);
ENG_ASSERT_OFFSET(SdPlaylist, m_nPlayMode, 0x16c);
ENG_ASSERT_OFFSET(SdPlaylist, m_bPreload, 0x44);
ENG_ASSERT_OFFSET(SdPlaylist, m_fDelay, 0x170);
ENG_ASSERT_OFFSET(SdPlaylist, m_fRandomDelay, 0x174);
ENG_ASSERT_OFFSET(SdPlaylist, m_pFiles, 0x184);
ENG_ASSERT_OFFSET(SdPlaylist, m_nFiles, 0x178);
ENG_ASSERT_OFFSET(SdPlaylist, m_szName, 0x4c);
SdPlaylistClass g_SdPlaylistClass;
sHolderList *g_pPlaylists = 0;
int SdPlaylist::count = 0;

// FUNCTION: SOUND 0x10003640
SdPlaylist::SdPlaylist(sRuntimeInstance **l, sObject *) : sRenderController(l)
{
    m_szIdent[0] = 0;
    m_szName[0] = 0;
    m_nPlayMode = 1;
    m_bPreload = true;
    m_fDelay = 0;
    m_fRandomDelay = 0;
    m_fVolume = 100.0f;
    m_nFiles = 0;
    m_nCurrent = 0;
    m_nNext = 0;
    m_pFiles = 0;
    m_ppSounds = 0;
    m_fTime = 0;
    m_bPlay = false;
    m_bLoop = true;
    m_bWait = true;
    m_nId = count++;
    m_bInit = false;

    m_pHolder = new(__FILE__, __LINE__) sHolderList((sAutoList **)&g_pPlaylists, this);
}

// FUNCTION: SOUND 0x10003770
SdPlaylist::SdPlaylist(SdPlaylist &o) : sRenderController(o)
{
    strcpy(m_szName, o.m_szName);
    strcpy(m_szIdent, o.m_szIdent);
    m_nPlayMode = o.m_nPlayMode;
    m_fDelay = o.m_fDelay;
    m_fRandomDelay = o.m_fRandomDelay;
    m_fVolume = o.m_fVolume;
    m_nFiles = o.m_nFiles;
    m_nCurrent = o.m_nCurrent;
    m_nNext = o.m_nNext;


    m_pFiles = m_nFiles ? (char (*)[0x100])EngAlloc(m_nFiles << 8, __FILE__, __LINE__) : 0;
    if (m_pFiles)
        memcpy(m_pFiles, o.m_pFiles, m_nFiles << 8);
    m_ppSounds = 0;
    m_fTime = o.m_fTime;
    m_bPlay = o.m_bPlay;
    m_bLoop = o.m_bLoop;
    m_bWait = o.m_bWait;
    m_nId = count++;
    m_bInit = false;

    m_pHolder = new(__FILE__, __LINE__) sHolderList((sAutoList **)&g_pPlaylists, this);
}

// FUNCTION: SOUND 0x100038f0
SdPlaylist::~SdPlaylist()
{
    if (m_pHolder)
        delete m_pHolder;
    EngFree(m_pFiles);
    if (m_ppSounds) {
        for (int i = 0; i < m_nFiles; i++)
            if (m_ppSounds[i])
                delete m_ppSounds[i];
        EngFree(m_ppSounds);
    }
}

// FUNCTION: SOUND 0x10003970
sRuntimeClass *SdPlaylist::GetRuntimeClass()
{
    return &g_SdPlaylistClass;
}
// First update: one SoundSource per file, all created up front (parameters from the library entry named like the playlist); then, while enabled, the next track starts every "Delay" seconds ("RandomDelay" is never read)
// FUNCTION: SOUND 0x10003980
void SdPlaylist::Action(float dt)
{
    if (!m_bInit) {
        sRuntimeClass *cls;
        if (m_nFiles && (cls = sRuntimeClass::GetRuntimeClass("SoundSource")) != 0 && m_pFiles && m_nFiles > 0) {
            SSourceData *data = 0;
            if (SoundDataLib::pData) {
                data = SoundDataLib::FindData(m_szName);
                if (data) {
                    m_bPlay = data->info.play;
                    m_bLoop = data->info.loop;
                } else
                    Trace("SND: Warning: [%s] not found in the library (playlist)\n", m_szName);
            }

            m_ppSounds = (SoundSourceCtl **)EngAlloc(m_nFiles * sizeof(SoundSourceCtl *), __FILE__, __LINE__);
            if (m_ppSounds) {
                for (int i = 0; i < m_nFiles; i++) {
                    m_ppSounds[i] = (SoundSourceCtl *)cls->New(0, 0, 0);
                    SoundSourceCtl *s = m_ppSounds[i];
                    if (s) {
                        s->Assign(target, 0, 0);
                        strcpy(s->SoundInfo::name, m_szName);
                        strcpy(s->waveName, m_pFiles[i]);
                        if (data)
                            s->Copy(&data->info, 0xFFFFFFF2);
                        s->m_nFlags = 0x40000000;
                        s->Action(-1.0f);
                    }
                }
                if (m_nPlayMode == 2)
                    Select(-4);
            }
        }
        m_bInit = true;
    } else if (!(dt <= 0) && m_ppSounds && m_bPlay) {
        if (m_bWait) {
            m_fTime += dt;
            if (m_fTime > m_fDelay) {
                m_nCurrent = m_nNext;
                m_fTime -= m_fDelay;
                if (m_ppSounds[m_nCurrent]) {
                    m_ppSounds[m_nCurrent]->SetVolume(m_fVolume);
                    m_ppSounds[m_nCurrent]->Play(true, false);
                    m_bWait = m_bLoop;
                }
                if (m_nPlayMode == 1)
                    Select(-1);
                if (m_nPlayMode == 2)
                    Select(-4);
            }
        }
        if (m_bPlay && m_ppSounds[m_nCurrent])
            m_ppSounds[m_nCurrent]->Action(dt);
    }
}
// Starts / stops the playlist (stop: the current track is stopped at once)
// FUNCTION: SOUND 0x10003c40
void SdPlaylist::Enable(bool play)
{
    m_bPlay = play;
    m_bWait = play;
    if (!play && STAB_SEL(m_ppSounds && m_ppSounds[m_nCurrent], m_ppSounds[m_nCurrent])) {     // GE-03: no tracks built (yet / ever: empty playlist)
        m_ppSounds[m_nCurrent]->SetVolume(m_fVolume);
        m_ppSounds[m_nCurrent]->Play(false, false);
        m_ppSounds[m_nCurrent]->Action(0.001f);
    }
}
// Only message 2 (volume, *p1 percent) is handled
// FUNCTION: SOUND 0x10003cc0
intptr_t SdPlaylist::Message(int msg, uintptr_t p1, uintptr_t)
{
    switch (msg) {
    case 2: {
        float v = *(float *)p1;
        m_fVolume = v;
        if (m_bPlay && m_ppSounds && m_ppSounds[m_nCurrent])
            m_ppSounds[m_nCurrent]->SetVolume(v);
        break;
    }
    }
    return 0;
}

int RandInt(int n);     // defined after Select

// FUNCTION: SOUND 0x10003e10
void SdPlaylist::Select(int i)
{
    int n = m_nFiles;
    if (n <= 0)
        return;
    if (i >= 0 && i < n)
        m_nNext = i;
    switch (i) {
    case -1:
        m_nNext = (m_nNext + 1) % n;
        return;
    case -2:                        // (as in the original: -1 when m_nNext is 0)
        m_nNext = STAB_SEL((m_nNext - 1 + n) % n, (m_nNext - 1) % n);     // GE-03: -1 was read as m_ppSounds[-1]
        return;
    case -3:
        m_nNext = n - 1;
        return;
    case -4:
        m_nNext = RandInt(n * 251) % m_nFiles;
        return;
    }
}

// FUNCTION: SOUND 0x10003d10
int RandInt(int n)
{
    return (int)((Random32() * (1.0 / 4294967296.0)) * n);
}

// Header (SdPlaylist.h, SSource.h), class and compiler-generated functions:
// FUNCTION: SOUND 0x10003730
// SdPlaylist::GetClassID
// FUNCTION: SOUND 0x10003740
// SdPlaylist::IsKindOf
// FUNCTION: SOUND 0x10003cb0
// SdPlaylist::BeforeRender
// FUNCTION: SOUND 0x10003d40
// sHolderList::`scalar deleting destructor'
// FUNCTION: SOUND 0x10003d60
// SdPlaylist::Clone
// FUNCTION: SOUND 0x10003d90
// SdPlaylistClass::New
// FUNCTION: SOUND 0x10003df0
// SdPlaylist::`scalar deleting destructor'
// FUNCTION: SOUND 0x100033a0
//   sHolderList::sHolderList (Kernel.h inline; first copy in link order)
