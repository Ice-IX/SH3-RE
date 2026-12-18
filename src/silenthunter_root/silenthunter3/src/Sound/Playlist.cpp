// Playlist.cpp - the playlist controller "SoundPlaylist2" (Sound.act).  re/archive/docs/sound.md.
#include <windows.h>
#include <io.h>
#include "Playlist.h"
#include "../Utils/UtilsMisc.h"
// The "SoundPlaylist2" class and its properties
// FUNCTION: SOUND 0x10001670
CPlaylistClass::CPlaylistClass(const char *)
{

    ExportClass("SoundPlaylist2", "Playlist Controller", (RuntimeCategory)1000,
        new(__FILE__, __LINE__) CStrProp("Name", "Playlist name (also used to find properties in the library)", (void *)offsetof(CPlaylist, m_szName), 0x100,
        new(__FILE__, __LINE__) CStrProp("Identifier", "Playlist identifier", (void *)offsetof(CPlaylist, m_szIdent), 0x100,
        new(__FILE__, __LINE__) CStrProp("Directory", "Will load the sound files in the specified directory (leave it blank to be ignored) (insert a path without the trailing '\\')", (void *)offsetof(CPlaylist, m_szDir), 0x100,
        new(__FILE__, __LINE__) CCopyProp("PlayMode", "enum { CPL_SINGLE, CPL_SEQUENCE, CPL_SHUFFLE }", "Play mode", (void *)offsetof(CPlaylist, m_nPlayMode), 4,
        new(__FILE__, __LINE__) CCopyProp("Preload", "enum { CPL_NO_PRELOAD, CPL_FULL_PRELOAD }", "Preload files when playlist created", (void *)offsetof(CPlaylist, m_nPreload), 4,
        new(__FILE__, __LINE__) CCopyProp("PreloadMode", "enum { CPL_IMMEDIATELY, CPL_THREAD, CPL_UPDATE }", "How the files will be preloaded", (void *)offsetof(CPlaylist, m_nPreloadMode), 4,
        new(__FILE__, __LINE__) CCopyProp("WaitMode", "enum { CPL_FORCE_LOAD, CPL_WAIT_FOR_SONG }", "What to do when song is needed, but it is not avaiable (not loaded yet)", (void *)offsetof(CPlaylist, m_nWaitMode), 4,
        new(__FILE__, __LINE__) CCopyProp("DelayMin", "float", "Delay between playing items - min time", (void *)offsetof(CPlaylist, m_fDelayMin), 4,
        new(__FILE__, __LINE__) CCopyProp("DelayMax", "float", "Delay between playing items - max time", (void *)offsetof(CPlaylist, m_fDelayMax), 4,
        new(__FILE__, __LINE__) CCopyProp("CanUseEqualizer", "bool", "Set this to 0 if the sounds will never use the equalizer", (void *)offsetof(CPlaylist, m_bCanUseEq), 4,
        new(__FILE__, __LINE__) CCopyProp("UseEqualizer", "bool", "Set this to 1 if the sounds will use, by default, the equalizer", (void *)offsetof(CPlaylist, m_bUseEq), 4,
        new(__FILE__, __LINE__) CListProp("Sounds", "Sound list", (void *)offsetof(CPlaylist, m_pFiles), (void *)offsetof(CPlaylist, m_nFiles), 0x100,
        new(__FILE__, __LINE__) CStrProp("File", "Sound file", (void *)0, 0x100, 0), 0)))))))))))));
}
ENG_ASSERT_OFFSET(CPlaylist, m_szName, 0x40);
ENG_ASSERT_OFFSET(CPlaylist, m_szIdent, 0x140);
ENG_ASSERT_OFFSET(CPlaylist, m_szDir, 0x240);
ENG_ASSERT_OFFSET(CPlaylist, m_nPlayMode, 0x340);
ENG_ASSERT_OFFSET(CPlaylist, m_nPreload, 0x344);
ENG_ASSERT_OFFSET(CPlaylist, m_nPreloadMode, 0x348);
ENG_ASSERT_OFFSET(CPlaylist, m_nWaitMode, 0x34c);
ENG_ASSERT_OFFSET(CPlaylist, m_fDelayMin, 0x350);
ENG_ASSERT_OFFSET(CPlaylist, m_fDelayMax, 0x354);
ENG_ASSERT_OFFSET(CPlaylist, m_bCanUseEq, 0x390);
ENG_ASSERT_OFFSET(CPlaylist, m_bUseEq, 0x38c);
ENG_ASSERT_OFFSET(CPlaylist, m_pFiles, 0x360);
ENG_ASSERT_OFFSET(CPlaylist, m_nFiles, 0x364);
CPlaylistClass g_PlaylistClass("Playlist");
#include "../Stability/Stability.h"
// A random value in [lo, hi)
// FUNCTION: SOUND 0x10001a90
float RandRange(float lo, float hi)
{
    if (lo >= hi)
        return hi;
    return (float)((hi - lo) * (Random32() * 2.3283064365386963e-10) + lo);
}
// Creates the SoundSource of track i (marked -1 meanwhile: the preload thread may run this), named like the playlist so the library entry supplies its parameters (all but the wave name); the file is relative to data\sound
// FUNCTION: SOUND 0x10001ae0
void CPlaylist::PrepareSound(int i, int prefill)
{
    SoundSourceCtl *s;
    if (!m_ppSounds || (s = m_ppSounds[i]) == (SoundSourceCtl *)-1)
        return;
    if (s)
        s->DeleteMe();
    if (!m_pSoundClass)
        return;
    m_ppSounds[i] = (SoundSourceCtl *)-1;
    SSourceData *data = 0;
    if (SoundDataLib::pData && (data = SoundDataLib::FindData(m_szName)) != 0) {
        m_bPlay = data->info.play;
        m_bLoop = data->info.loop;
    }
    s = (SoundSourceCtl *)m_pSoundClass->New(0, 0, 0);
    if (s) {
        s->category = m_nCategory;
        s->Assign(target, 0, 0);
        strcpy(s->SoundInfo::name, m_szName);
        strcpy(s->waveName, m_pFiles[i]);
        if (data)
            s->Copy(&data->info, 0xFFFFFFF2);
        s->m_nFlags = 0x40000000;
        s->SetVolume(m_fVolume);
        s->m_nEq = m_bUseEq;
        s->m_nPrefill = prefill;            // A3-KES-01: the original stores its second argument here (0x10001bf7 mov eax,[esp+0x18] / 0x10001c07 mov [esi+0x2b0],eax), not the track index: CSSource's prefill flag for files longer than 16 s
        s->m_nFx = m_bCanUseEq;
        s->m_bTimeCompCancel = m_bTrackTimeCompCancel;
        s->m_bPauseList = m_bTrackPauseList;
        s->Action(-1.0f);
        s->Play(false, false);
        s->Action(1e-5f);
        m_ppSounds[i] = s;
        return;
    }
    Trace("CPlaylist:PrepareSound(): Cannot create sound.");
    m_ppSounds[i] = 0;
}
// Track i can be played: created, and with CPL_UPDATE preloading decoded far enough (93 % of the buffered amount or 1.95 s)
// FUNCTION: SOUND 0x10001cb0
int CPlaylist::IsLoaded(int i)
{
    if (!m_ppSounds)
        return 0;
    SoundSourceCtl *s = m_ppSounds[i];
    if (!s)
        return 0;
    if (s == (SoundSourceCtl *)-1)
        return 0;
    if (m_nPreloadMode != 2)
        return 1;
    CSSource *snd = s->m_pSound;
    STAB_RETV(!snd, 1) if (snd->m_nFilled != 0 || snd->m_bStreamed)     // KRN-42: no CSSource with the sound system off
        return 1;
    CSoundFile *st = snd->m_pStream;
    STAB_RETV(!st, 1) float total = st->GetDecoded();     // KRN-42: a track whose file could not be opened
    if (total == 0.0f)
        return 1;
    float pos = st->GetPlayed();
    if (pos / total >= 0.93f || pos >= 1.95f)
        return 1;
    return 0;
}
// As IsLoaded, but CPL_FORCE_LOAD (WaitMode 0) blocks until the preload thread has created the sound
// FUNCTION: SOUND 0x10001d60
int CPlaylist::WaitLoaded(int i)
{
    if (!m_ppSounds)
        return 0;
    SoundSourceCtl *s = m_ppSounds[i];
    if (!s)
        return 0;
    if (s == (SoundSourceCtl *)-1) {
        if (m_nWaitMode)
            return 0;
        do
            Sleep(5);
        while (m_ppSounds[i] == (SoundSourceCtl *)-1);
        return 1;
    }
    CSSource *snd = s->m_pSound;
    STAB_RETV(!snd, 1) if (snd->m_nFilled == 0 && m_nPreloadMode == 2 && !snd->m_bStreamed && m_nWaitMode) {     // KRN-42
        CSoundFile *st = snd->m_pStream;
        STAB_RETV(!st, 1) float total = st->GetDecoded();     // KRN-42
        if (total != 0.0f) {
            float pos = st->GetPlayed();
            if (pos / total < 0.93f && pos < 1.95f)
                return 0;
        }
    }
    return 1;
}

struct PrepareArgs
{
    CPlaylist *pl;
    int i;
};
// CPL_THREAD preloading: one below-normal-priority thread per track
// FUNCTION: SOUND 0x10001e50
static DWORD WINAPI PrepareThread(LPVOID p)
{
    PrepareArgs *a = (PrepareArgs *)p;
    a->pl->PrepareSound(a->i, 1);
    EngFree(a);
    return 0;
}
// Defaults: sequence play mode, full preload, immediately, force load, volume 100 %, category FXMAIN
// FUNCTION: SOUND 0x10002010
CPlaylist::CPlaylist(sRuntimeInstance **list, sObject *) : sController(list)
{
    m_szName[0] = 0;
    m_szIdent[0] = 0;
    m_szDir[0] = 0;
    m_nPlayMode = 1;
    m_nPreload = 1;
    m_nPreloadMode = 0;
    m_nWaitMode = 0;
    m_fDelayMin = 0;
    m_fDelayMax = 0;
    m_fDelay = 0;
    m_fTime = 0;
    m_pFiles = 0;
    m_nFiles = 0;
    m_pSoundClass = sRuntimeClass::GetRuntimeClass("SoundSource");
    m_bInit = 0;
    m_ppSounds = 0;
    m_nCurrent = 0;
    m_nNext = 0;
    m_bPlay = 0;
    m_bLoop = 0;
    m_bUseEq = 0;
    m_bCanUseEq = 0;
    m_bMsg6 = 0;
    m_nMsg6P1 = 0;
    m_nMsg6P2 = 0;
    m_bMsg8 = 0;
    m_nMsg8P1 = 0;
    m_nMsg8P2 = 0;
    m_nStatus = 1;
    m_fVolume = 100.0f;
    m_bTrackTimeCompCancel = true;
    m_bTrackPauseList = true;
    m_nCategory = 4;
}

// FUNCTION: SOUND 0x10002160
sRuntimeClass *CPlaylist::GetRuntimeClass()
{
    return &g_PlaylistClass;
}

// FUNCTION: SOUND 0x100021a0
CPlaylist::CPlaylist(CPlaylist &o) : sController(o)
{
    strcpy(m_szName, o.m_szName);
    strcpy(m_szIdent, o.m_szIdent);
    strcpy(m_szDir, o.m_szDir);
    m_nPlayMode = o.m_nPlayMode;
    m_nPreload = o.m_nPreload;
    m_nPreloadMode = o.m_nPreloadMode;
    m_nWaitMode = o.m_nWaitMode;
    m_fDelayMin = o.m_fDelayMin;
    m_fDelayMax = o.m_fDelayMax;
    m_nStatus = 1;
    m_bInit = 0;
    m_nCurrent = o.m_nCurrent;
    m_fTime = o.m_fTime;
    m_fDelay = o.m_fDelay;
    m_fVolume = o.m_fVolume;
    m_bPlay = o.m_bPlay;
    m_bLoop = o.m_bLoop;
    m_pSoundClass = o.m_pSoundClass;
    m_nNext = o.m_nNext;
    m_bUseEq = o.m_bUseEq;
    m_bCanUseEq = o.m_bCanUseEq;
    m_bMsg6 = o.m_bMsg6;
    m_nMsg6P1 = o.m_nMsg6P1;
    m_nMsg6P2 = o.m_nMsg6P2;
    m_bMsg8 = o.m_bMsg8;
    m_nMsg8P1 = o.m_nMsg8P1;
    m_nMsg8P2 = o.m_nMsg8P2;
    m_nFiles = o.m_nFiles;
    if (m_nFiles) {
        m_pFiles = (char (*)[0x100])EngAlloc(m_nFiles << 8, __FILE__, __LINE__);
        for (int i = 0; i < m_nFiles; i++)
            strcpy(m_pFiles[i], o.m_pFiles[i]);
    } else
        m_pFiles = 0;
    m_ppSounds = 0;
    m_bTrackTimeCompCancel = o.m_bTrackTimeCompCancel;
    m_bTrackPauseList = o.m_bTrackPauseList;
    m_nCategory = 4;
}

// FUNCTION: SOUND 0x100023e0
CPlaylist::~CPlaylist()
{
    if (m_pFiles) {
        EngFree(m_pFiles);
        m_pFiles = 0;
    }
    if (m_ppSounds) {
        for (int i = 0; i < m_nFiles; i++) {
            if (m_ppSounds[i]) {
                while (m_ppSounds[i] == (SoundSourceCtl *)-1)
                    Sleep(5);
                m_ppSounds[i]->DeleteMe();
            }
        }
        EngFree(m_ppSounds);
        m_ppSounds = 0;
    }
}
// First update: picks the first track (random in shuffle mode) and prepares it and the next one, or every track with full preload
// FUNCTION: SOUND 0x100031b0
void CPlaylist::Setup()
{
    if (!m_nFiles)
        return;

    m_ppSounds = (SoundSourceCtl **)EngAlloc(m_nFiles * sizeof(SoundSourceCtl *), __FILE__, __LINE__);
    memset(m_ppSounds, 0, m_nFiles * sizeof(SoundSourceCtl *));
    if (m_nPlayMode == 2)
        m_nCurrent = !m_nFiles ? 0 : Random32() * 251 % (unsigned int)m_nFiles;
    else
        m_nCurrent = 0;
    m_nNext = NextIndex();
    if (!m_nPreload) {
        Prepare(m_nCurrent);
        if (m_nNext != m_nCurrent)
            Prepare(m_nNext);
    } else {
        for (int i = 0; i < m_nFiles; i++)
            Prepare(i);
    }
    m_nStatus = (m_nPreloadMode ? 0x80 : 0) + 1;
}
// While playing: when the current track ends (or was culled), CPL_SINGLE stops, the other modes go on to the next track
// FUNCTION: SOUND 0x100032c0
void CPlaylist::Update(float dt)
{
    if (!m_ppSounds)
        return;
    m_ppSounds[m_nCurrent]->Action(dt);
    if (!m_ppSounds[m_nCurrent]->IsEnded()) {
        SoundSourceCtl *s = m_ppSounds[m_nCurrent];
        if (s->m_pSound && (!s->m_bFarStopped || !s->m_pSound->m_bStreamed))
            return;
    }
    if (!m_nPlayMode) {
        Stop(0, 0);
        PlayNext(0.0f);
        m_nStatus = 1;
        return;
    }
    PlayNext(m_ppSounds[m_nCurrent]->GetPlaySize() - m_ppSounds[m_nCurrent]->GetPlayPos());
}
// Prepares track i per PreloadMode: CPL_IMMEDIATELY now, CPL_THREAD on a worker thread, CPL_UPDATE now but decoded a little each update
// FUNCTION: SOUND 0x10002490
void CPlaylist::Prepare(int i)
{
    if (STAB_SEL(m_nPreloadMode == 0 || m_nPreloadMode == 1, m_nPreloadMode == 0)) {     // KRN-41 / KRN-43: CPL_THREAD prepares synchronously (no untracked thread racing the destructor and the sound lists)
        PrepareSound(i, 1);            // 1.4b passes 1 here and 0 below (A3-KES-01: PrepareSound stores it as the sound's prefill flag)
        return;
    }
    if (m_nPreloadMode == 1) {

        PrepareArgs *a = (PrepareArgs *)EngAlloc(sizeof(PrepareArgs), __FILE__, __LINE__);
        a->i = i;
        a->pl = this;
        DWORD id = 0;
        HANDLE h = CreateThread(0, 0, PrepareThread, a, 0, &id);
        if (!h) {
            EngFree(a);
            if (m_ppSounds[i]) {
                delete m_ppSounds[i];
                m_ppSounds[i] = 0;
            }
            return;
        }
        SetThreadPriority(h, THREAD_PRIORITY_BELOW_NORMAL);
        CloseHandle(h);
        if (i == m_nCurrent) {
            if (m_nWaitMode)
                m_nStatus |= 0x80;
            else
                m_nStatus &= ~0x80;
        }
    } else if (m_nPreloadMode == 2) {
        PrepareSound(i, 0);
        if (i == m_nCurrent) {
            if (m_nWaitMode)
                m_nStatus |= 0x80;
            else
                m_nStatus &= ~0x80;
        }
    }
}
// Starts the current track (or waits for it: status 0x82); volume/pitch messages that arrived while it was loading are replayed
// FUNCTION: SOUND 0x100025d0
void CPlaylist::Play(uintptr_t, uintptr_t)
{
    if (!m_ppSounds)
        return;
    if (!WaitLoaded(m_nCurrent)) {
        m_nStatus = 0x82;
        return;
    }
    m_nStatus = 2;
    if (m_bMsg6) {
        m_ppSounds[m_nCurrent]->Message(6, m_nMsg6P1, m_nMsg6P2);
        m_bMsg6 = 0;
    }
    if (m_bMsg8) {
        m_ppSounds[m_nCurrent]->Message(8, m_nMsg8P1, m_nMsg8P2);
        m_bMsg8 = 0;
    }
    m_ppSounds[m_nCurrent]->SetVolume(m_fVolume);
    m_ppSounds[m_nCurrent]->Play(true, m_bLoop != 0);
}

// FUNCTION: SOUND 0x100026c0
void CPlaylist::Stop(uintptr_t, uintptr_t)
{
    if (!m_ppSounds)
        return;
    if (!WaitLoaded(m_nCurrent)) {
        m_nStatus = 0x81;
        return;
    }
    m_nStatus = 1;
    m_ppSounds[m_nCurrent]->Play(false, false);
    m_ppSounds[m_nCurrent]->Action(1e-5f);
}
// The track after the current one: random in CPL_SHUFFLE (may repeat), else the following one, wrapping
// FUNCTION: SOUND 0x10002730
int CPlaylist::NextIndex()
{
    switch (m_nPlayMode) {
    case 2:
        if (!m_nFiles)
            return 0;
        return Random32() * 251 % (unsigned int)m_nFiles;
    default:
        if (!m_nFiles)
            return 0;
        return (m_nCurrent + 1) % m_nFiles;
    }
}
// Makes track i current; the old one is freed (no preload) or stopped and rewound (preloaded)
// FUNCTION: SOUND 0x10002780
void CPlaylist::Switch(int i)
{
    if (m_ppSounds[m_nCurrent]) {
        while (m_ppSounds[m_nCurrent] == (SoundSourceCtl *)-1)
            Sleep(5);
        if (!m_nPreload) {
            m_ppSounds[m_nCurrent]->DeleteMe();
            m_ppSounds[m_nCurrent] = 0;
        } else {
            m_ppSounds[m_nCurrent]->Play(false, false);
            m_ppSounds[m_nCurrent]->Action(1e-5f);
            m_ppSounds[m_nCurrent]->ResetBuffer();
            m_ppSounds[m_nCurrent]->Action(1e-5f);
        }
    }
    m_nCurrent = i;
    if (!m_ppSounds[i])
        Prepare(i);
}
// Goes to m_nNext after "delay" seconds (the rest of the current track) plus a random DelayMin..DelayMax pause; a looping playlist stays on its track
// FUNCTION: SOUND 0x10002870
void CPlaylist::PlayNext(float delay)
{
    if (m_bLoop)
        return;
    Switch(m_nNext);
    if (delay < 0)
        delay = 0;
    if (m_nPlayMode && delay + m_fDelayMax > 0) {
        m_fTime = 0;
        m_nStatus = (m_nWaitMode == 1 ? 0x80 : 0) | 4;
        m_fDelay = RandRange(m_fDelayMin, m_fDelayMax) + delay;
    }
    int st = m_nStatus & ~0x80;
    if (st == 1)
        Message(1, 0, 0);
    else if (st == 2)
        Message(5, 0, 0);
    m_nNext = NextIndex();
    if (!m_ppSounds[m_nNext])
        Prepare(m_nNext);
}
// Messages: the SoundSource ones (1 stop, 2 volume, 5 resume/play, 6, 8) apply to the current track; three hashed ids skip to the previous, the next or track p1
// FUNCTION: SOUND 0x10002970
intptr_t CPlaylist::Message(int msg, uintptr_t p1, uintptr_t p2)
{
    SoundSourceCtl **snd = m_ppSounds;
    if (!snd)
        return 0;
    switch (msg) {
    case 0xE60B0C89:                // previous track (falls through)
        m_nNext = m_nCurrent - 1;
        if (m_nNext < 0)
            m_nNext += m_nFiles;
    case 0xBD5D22D9:                // next track
        PlayNext(0);
        return 0;
    case 1:
        Stop(p1, p2);
        {
            int cur = m_nCurrent;
            if (IsLoaded(cur))
                m_ppSounds[cur]->Message(1, p1, p2);
        }
        return 0;
    case 2: {
        float v = *(float *)p1;
        m_fVolume = v;
        int cur = m_nCurrent;
        if (IsLoaded(cur))
            snd[cur]->SetVolume(v);
        return 0;
    }
    case 5:
        if (!(m_fTime < m_fDelay) && STAB_SEL(snd[m_nCurrent] && snd[m_nCurrent] != (SoundSourceCtl *)-1 && !snd[m_nCurrent]->IsEnded(), !snd[m_nCurrent]->IsEnded())) {     // KRN-42: slot 0 / -1
            Play(p1, p2);
            int cur = m_nCurrent;
            if (IsLoaded(cur))
                m_ppSounds[cur]->Message(5, p1, p2);
        }
        return 0;
    case 0x66FC3929:                // go to track p1
        m_nNext = p1;
        PlayNext(0);
        return 0;
    case 6:
    case 8:
        int cur = m_nCurrent;
        if (!IsLoaded(cur)) {
            if (msg == 6) {
                m_bMsg6 = 1;
                m_nMsg6P1 = p1;
                m_nMsg6P2 = p2;
                return 0;
            }
            m_nMsg8P1 = p1;
            m_bMsg8 = 1;
            m_nMsg8P2 = p2;
            return 0;
        }
        snd[cur]->Message(msg, p1, p2);
        return 0;
    }
    return 0;
}
// Status machine (m_nStatus): 1 stopped, 2 playing, 4 pause between tracks; +0x80 = waiting for the current track to load
// FUNCTION: SOUND 0x10002b90
void CPlaylist::Action(float dt)
{
    if (!m_bInit) {
        if (m_szDir[0])
            LoadDirectory(m_szDir);
        Setup();
        m_bInit = 1;
        if (m_bPlay)
            Play(0, 0);
        return;
    }
    switch (m_nStatus) {
    case 1:
        break;
    case 2:
        Update(dt);
        break;
    default:
        Trace("CPlaylist: Internal error. Status=%d.", m_nStatus);
        break;
    case 4:
        m_fTime += dt;
        if (m_fTime >= m_fDelay) {
            m_fDelay = 0;
            m_fTime = 0;
            Play(0, 0);
            Update(dt);
        }
        break;
    case 0x81:
        if (IsLoaded(m_nCurrent))
            Stop(0, 0);
        break;
    case 0x82:
        if (IsLoaded(m_nCurrent))
            Play(0, 0);
        break;
    case 0x84:
        m_fTime += dt;
        if (m_fTime < m_fDelay) {
            if (IsLoaded(m_nCurrent))
                m_nStatus = 4;
            break;
        }
        m_fDelay = 0;
        m_fTime = 0;
        m_nStatus = 0x82;
        if (IsLoaded(m_nCurrent))
            Play(0, 0);
        break;
    }
    if ((m_nStatus & 0x80) == 0x80) {
        int cur = m_nCurrent;
        SoundSourceCtl *s = m_ppSounds[cur];
        if (STAB_SEL(s && s != (SoundSourceCtl *)-1 && s->m_pSound && s->m_pSound->m_pStream && !s->m_pSound->m_bStreamed, s && s != (SoundSourceCtl *)-1 && !s->m_pSound->m_bStreamed)) {     // KRN-42
            float before = s->m_pSound->m_pStream->GetPlayed();
            Decode(cur);
            if (before == m_ppSounds[m_nCurrent]->m_pSound->m_pStream->GetPlayed())
                PlayNext(0);
        }
    }
    if (m_nCurrent != m_nNext)
        Decode(m_nNext);
}
// CPL_UPDATE preloading: decodes a little more of a streamed track
// FUNCTION: SOUND 0x10002e40
void CPlaylist::Decode(int i)
{
    if (m_nPreloadMode == 2 && m_ppSounds) {
        SoundSourceCtl *s = m_ppSounds[i];
        if (STAB_SEL(s && s != (SoundSourceCtl *)-1 && s->m_pSound && s->m_pSound->m_pStream && !s->m_pSound->m_bStreamed, s && s != (SoundSourceCtl *)-1 && !s->m_pSound->m_bStreamed))     // KRN-42
            m_ppSounds[i]->m_pSound->m_pStream->Decode();
    }
}
// "Directory": replaces the track list by every .mp3/.ogg/.wav file in data\sound\<dir> (file system order)
// FUNCTION: SOUND 0x10002e90
int CPlaylist::LoadDirectory(char *dir)
{
    if (m_pFiles) {
        EngFree(m_pFiles);
        m_pFiles = 0;
        m_nFiles = 0;
    }
    PlaylistFile *first = 0, *last = 0;
    char *path = (char *)EngAlloc(strlen(dir) + 16, __FILE__, __LINE__);
    strcpy(path, "data\\sound\\");
    strcat(path, dir);
    strcat(path, "\\*.*");
    struct _finddata_t fd;
    intptr_t h = _findfirst(path, &fd);     // X3: the handle is pointer-sized
    if (h == -1) {
        EngFree(path);
        return m_nFiles;
    }
    EngFree(path);

    do {
        char *ext = strrchr(fd.name, '.');
        if (ext && (!_stricmp(ext, ".mp3") || !_stricmp(ext, ".ogg") || !_stricmp(ext, ".wav"))) {
            m_nFiles++;
            if (!last) {

                first = last = new(__FILE__, __LINE__) PlaylistFile;
            } else {

                last->next = new(__FILE__, __LINE__) PlaylistFile;
                last = last->next;
            }
            last->next = 0;
            strncpy(last->name, fd.name, sizeof(last->name));
            last->name[0xff] = 0;
        }
    } while (!_findnext(h, &fd));
    _findclose(h);
    if (!m_nFiles)
        return 0;

    m_pFiles = (char (*)[0x100])EngAlloc(m_nFiles << 8, __FILE__, __LINE__);
    if (first) {
        int i = 0;
        for (PlaylistFile *f = first; f; f = f->next, i++) {
            strcpy(m_pFiles[i], dir);
            strcat(m_pFiles[i], "\\");
            strncat(m_pFiles[i], f->name, 0x100 - strlen(m_pFiles[i]));
            m_pFiles[i][0xff] = 0;
        }
        delete first;
    }
    return m_nFiles;
}
// FUNCTION: SOUND 0x10001a60
//   CPlaylistClass::IsKindOf
// FUNCTION: SOUND 0x10001c80
//   PlaylistFile scalar deleting destructor
// FUNCTION: SOUND 0x10001ee0
//   SoundInfoProp vector deleting destructor
// FUNCTION: SOUND 0x10001f50
//   SSourceData vector deleting destructor (SoundSourceCtl's, SSource.cpp)
// FUNCTION: SOUND 0x10001fd0
//   CPlaylistClass::New
// FUNCTION: SOUND 0x10002130
//   CPlaylist::IsKindOf
// FUNCTION: SOUND 0x10002170
//   CPlaylist::Clone
// FUNCTION: SOUND 0x100023c0
//   scalar deleting destructor (ICF: SoundInfoProp, CPlaylist, SdPlaylist, CSSource, CSListener)
// FUNCTION: SOUND 0x1001de20
//   dynamic initializer ($E3)
