// SdMusic.cpp - "Music": the dynamic soundtrack of SH3 (SH3Sound.act, __FILE__ .\SdMusic.cpp; EngAlloc lines 116, 124 and 464 must stay).  data/sound/music/music.cfg lists the music states ([STATES] States=n, [State<i>] Id/Tracks/Track<j>); the game state (owner+0x83C) picks the state, a track of the state is loaded by a worker thread and cross-faded with the previous one.  Also the gramophone (a "SoundPlaylist2" of Sound.act) and its noise.  (Above the last EngAlloc, line 464, the line count is fixed: comments sit at the ends of lines.)
#include <stdio.h>
#include <windows.h>
#include "SdCommon.h"
#include "../FileManager/FileManager.h"
#include "../Utils/Utils.h"
#include "../Stability/Stability.h"
// One music state of music.cfg
struct MusicState
{
    char  m_szName[0x40];           // "State<i>" value
    int   m_nId;                    // +0x40
    int   m_nTracks;                // +0x44
    char (*m_pTracks)[0x100];       // +0x48  file names
};

// The track being loaded by the worker thread
struct MusicLoad
{
    void *m_pData;                  // +0x00 (+0x98)
    int   m_nSize;                  // +0x04
    int   _unk08;                   // +0x08
    char  m_szFile[0x100];          // +0x0C (+0xA4)
    bool  m_bOwned;                 // +0x10C (+0x1A4)
};

struct IMusicStream { virtual void Load(MusicLoad *load) = 0; };
struct ISoundMgrClass : public sRuntimeClass
{
    virtual void vf09(); virtual void vf10(); virtual void vf11(); virtual void vf12(); virtual void vf13();
    virtual void vf14(); virtual void vf15(); virtual void vf16(); virtual void vf17(); virtual void vf18();
    virtual void vf19();
    virtual IMusicStream *GetStream();                       // [20]
};

class SdMusic : public TRuntime<SdMusic, 971083613, sRenderController, CRuntimeProps>
{
public:
    float        m_fCertainityTime; // +0x48  5: [GENERAL] CertainityTime (read, not used by this code)
    float        m_fMinDuration;    // +0x4C  10: [GENERAL] MinDuration, seconds a track plays before a state change may replace it (>= FadeTime + 4)
    float        m_fFadeTime;       // +0x50  3: [GENERAL] FadeTime, cross-fade seconds
    bool         m_bMusicOn;        // +0x54  the "Music" option
    int          m_nStates;         // +0x58
    MusicState  *m_pStates;         // +0x5C
    SoundSource *m_pTrack;          // +0x60  the playing track ("Music.AudioTrack01" with the track's file)
    SoundSource *m_pOldTrack;       // +0x64  the track fading out
    SoundSource *m_pGramophone;     // +0x68  a Sound.act "SoundPlaylist2" over data\sound\Gramophone
    SoundSource *m_pNoise;          // +0x6C  "Music.GramophoneNoise"
    bool         m_bChange;         // +0x70  toggle soundtrack / gramophone on the next update
    bool         m_bGramophone;     // +0x71  the gramophone plays instead of the soundtrack
    bool         m_bGramophoneNext; // +0x72
    int          m_nTrack;          // +0x74  track index within the state
    bool         m_bKeepOld;        // +0x78  cross-fade: keep the old track while the new one starts
    bool         m_bNewTrack;       // +0x79  the next track replaces the current one outright
    float        m_fFadeOut;        // +0x7C  seconds of fade left (old track)
    float        m_fFadeIn;         // +0x80  seconds of fade left (new track)
    float        m_fFadeGramophone; // +0x84
    float        m_fStartTimer;     // +0x88  seconds until the loaded track starts
    bool         m_bFade;           // +0x8C  volumes to resend
    bool         m_bFadeGramophone; // +0x8D
    float        m_fDuration;       // +0x90  counts down from MinDuration after each start
    int          _unk94;            // +0x94
    MusicLoad    m_Load;            // +0x98
    bool         m_bLoaded;         // +0x1A8 the worker thread is done
    int          m_nState;          // +0x1AC music state (index into m_pStates)
    int          m_nOldState;       // +0x1B0 state of the playing track (-1 before the first)
    int          m_nNewState;       // +0x1B4 state the game situation asks for (GetState)
    ISoundMgrClass *m_pMgr;         // +0x1B8
    bool         _unk1bc;           // +0x1BC
    int          m_nFrame;          // +0x1C0
    // A2-CPK-07 / A3-FIX-03 (stage-2 member): the handle of this object's last loader thread (0: none).  A copy
    // (TRuntime::Clone) starts without one: the thread writes to the object it was started for.
    struct StabLoadHandle { HANDLE h; StabLoadHandle() : h(0) {} StabLoadHandle(const StabLoadHandle &) : h(0) {} };
    StabLoadHandle m_StabLoad;

    SdMusic(sRuntimeInstance **list, sObject *owner);
    virtual ~SdMusic();
    virtual unsigned int GetClassID() { return 971083613; }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool);
    int GetState();
    void UpdateFades();
    void Switch(bool newTrack);
    void StartLoad();
    void Load();
};

template <> inline TRuntime<SdMusic, 971083613, sRenderController, CRuntimeProps>::RuntimeClass::RuntimeClass()
    { ExportClass("Music", "SH3 Music Render Controller.", (RuntimeCategory)0, 0); }
// Action: the first update reads music.cfg and creates the gramophone; then the track logic (summary before SdMusic::Load below)
//@@PAD 116
//
//
//
//
//
//
//
//
// FUNCTION: SH3SOUND 0x10004850
void SdMusic::Action(float dt)
{
    if (!m_bFlag) {
        m_pMgr = (ISoundMgrClass *)sRuntimeClass::GetRuntimeClass("SoundMgr");
        char key[0x100] = "";
        CIniFile ini("data/sound/music/music.cfg", false);
        m_fCertainityTime = ini.GetPrivateProfileFloat("GENERAL", "CertainityTime", m_fCertainityTime);
        m_fMinDuration = ini.GetPrivateProfileFloat("GENERAL", "MinDuration", m_fMinDuration);
        m_fFadeTime = ini.GetPrivateProfileFloat("GENERAL", "FadeTime", m_fFadeTime);
        if (m_fFadeTime + 4.0f > m_fMinDuration)
            m_fMinDuration = m_fFadeTime + 4.0f;
        m_nStates = ini.GetPrivateProfileInt("STATES", "States", 0);
        if (m_nStates > 0) {
            m_pStates = (MusicState *)EngAlloc(m_nStates * sizeof(MusicState), __FILE__, __LINE__);
            if (m_pStates) {
                for (int i = 0; i < m_nStates; i++) {
                    // (key: the function's buffer above)
                    sprintf(key, "State%d", i + 1);
                    ini.GetPrivateProfileString("STATES", key, "not_found", m_pStates[i].m_szName, 0x40);
                    m_pStates[i].m_nId = ini.GetPrivateProfileInt(m_pStates[i].m_szName, "Id", 0);
                    m_pStates[i].m_nTracks = ini.GetPrivateProfileInt(m_pStates[i].m_szName, "Tracks", 0);
                    m_pStates[i].m_pTracks = m_pStates[i].m_nTracks > 0 ? (char (*)[0x100])EngAlloc(m_pStates[i].m_nTracks << 8, __FILE__, __LINE__) : 0;
                    if (m_pStates[i].m_pTracks != 0 && 0 < m_pStates[i].m_nTracks) {   // operand order FITTED (ss5): gives the original's ecx for the count
                        for (int j = 0; j < m_pStates[i].m_nTracks; j++) {
                            char *track = m_pStates[i].m_pTracks[j];
                            char file[0x100];
                            sprintf(key, "Track%d", j + 1);
                            sprintf(file, "Music.%s.%d.wav", m_pStates[i].m_szName, j + 1);
                            strcpy(track, "data/sound/music/");
                            int n = strlen(track);
                            ini.GetPrivateProfileString(m_pStates[i].m_szName, key, file, track + n, 0x100 - n);
                        }
                    }
                }
            }
        }
        SoundSource *g = (SoundSource *)sRuntimeClass::Create("SoundPlaylist2", (sRuntimeInstance **)&controllers, 0, 0);
        if (g)
            g->Reset();
        m_pGramophone = g;
        if (g) {
            FLD(int, g, 0x3B0) = 0;
            strcpy(m_pGramophone->m_szName, "Music.Gramophone");
            strcpy((char *)m_pGramophone + 0x140, "TheGramophone");
            strcpy((char *)m_pGramophone + 0x240, "Gramophone");
            FLD(int, m_pGramophone, 0x340) = 1;
            FLD(int, m_pGramophone, 0x344) = 0;
            FLD(int, m_pGramophone, 0x348) = 2;
            FLD(int, m_pGramophone, 0x34C) = 1;
            FLD(int, m_pGramophone, 0x390) = 0;
            FLD(int, m_pGramophone, 0x38C) = 0;
            FLD(bool, m_pGramophone, 0x3AC) = false;
            FLD(bool, m_pGramophone, 0x3AD) = false;
        } else
            Trace("Cannot create Gramophone.\n");
        SoundSource *n = (SoundSource *)sRuntimeClass::Create("SoundSource", (sRuntimeInstance **)&controllers, 0, 0);
        if (n)
            n->Reset();
        m_pNoise = n;
        if (n) {
            strcpy(n->m_szName, "Music.GramophoneNoise");
            m_pNoise->m_nPriority = 0;
            m_pNoise->m_nFlags = -1;
            FLD(bool, m_pNoise, 0x299) = false;
            FLD(bool, m_pNoise, 0x29A) = false;
        } else
            Trace("Cannot create the gramophone noise.\n");
        m_bFlag = true;
        return;
    }
    if (!m_pMgr)
        return;
    GetState();
    if (m_fDuration > 0.0f)
        m_fDuration -= dt;
    m_nState = m_nNewState;
    if (m_fFadeIn > 0.0f) { m_bFade = true; m_fFadeIn -= dt; }
    if (m_fFadeOut > 0.0f) { m_bFade = true; m_fFadeOut -= dt; }
    if (m_fFadeGramophone > 0.0f) { m_bFadeGramophone = true; m_fFadeGramophone -= dt; }
    if (m_nOldState < 0) {
        m_nState = 0;
        m_nOldState = 0;
        m_fStartTimer = 3.0f;
        m_bNewTrack = true;
        StartLoad();
    }
    float limit = 0.0f;
    if (m_fStartTimer <= 0.0f && (m_nState == 5 || m_nState == 6))
        limit = m_fMinDuration - 3.0f - 1.0f;
    if (limit >= m_fDuration && m_nState != m_nOldState && m_bLoaded && (m_nOldState != 0 || m_nState != 1)) {
        m_bKeepOld = true; m_nOldState = m_nState;
        m_bNewTrack = false; m_fStartTimer = m_fFadeTime + 3.0f;
        StartLoad();
    }
    if (m_fStartTimer <= 0.0f && m_pTrack && m_bLoaded) {
        if (m_pTrack->GetLength() - m_pTrack->GetPosition() <= 3.0f) {
            m_nOldState = m_nState;
            m_fStartTimer = 3.0f;
            m_bNewTrack = true;
            StartLoad();
        }
    }
    if (m_fStartTimer > 0.0f) {
        m_fStartTimer -= dt;
        if (m_bKeepOld) {
            if (m_fStartTimer <= m_fFadeTime) {
                Switch(true);
                m_fFadeOut = m_fFadeTime; m_bFade = true;
                m_bKeepOld = false;
            }
        }
        if (m_fStartTimer <= 0.0f)
            Switch(true);
    }
    if (m_nFrame != g_nSoundFrame) {
        Switch(false);
        m_nFrame = g_nSoundFrame;
    }
    if (m_bChange) {
        m_bGramophone = !m_bGramophone;
        m_bChange = false;
        Switch(false);
    }
    UpdateFades();
    sRefTarget::Action(dt);
}

// FUNCTION: SH3SOUND 0x10003aa0
bool SdMusic::BeforeRender(sCamera *cam, Transform3D *, bool)
{
    if (m_pTrack && m_pGramophone && m_pNoise) {
        char text[0x200] = "";
        char line[0x100] = "";
        for (int i = 0; i < m_nStates; i++) {
            sprintf(line, "%d-%s\n", i + 1, m_pStates[i].m_szName);
            strcat(text, line);
        }
        cam->WriteText(0x20, 0x150, -1, text, -1, -1);
        if (m_pOldTrack) {
            sprintf(text, "OldSoundtrack: %s (p=%.2f/%.2f, v=%.2f)", (char *)m_pOldTrack + 0x140, (double)m_pOldTrack->GetPosition(),
                    (double)m_pOldTrack->GetLength(), (double)FLD(float, m_pOldTrack, 0x294));
            cam->WriteText(200, 0x48, -1, text, -1, -1);
        }
        sprintf(text, "Soundtrack: %s->%s/%s, %s (p=%.2f/%.2f, v=%.2f, t=%.1f)", m_pStates[m_nOldState].m_szName,
                m_pStates[m_nState].m_szName, m_pStates[m_nNewState].m_szName, (char *)m_pTrack + 0x140,
                (double)m_pTrack->GetPosition(), (double)m_pTrack->GetLength(), (double)FLD(float, m_pTrack, 0x294), (double)m_fDuration);
        cam->WriteText(200, 0x38, -1, text, -1, -1);
        cam->WriteText(200, 0x28, -1, text, -1, -1);
    }
    return true;
}
// Creates a controller by class name, assigns it to target and resets it
// FUNCTION: SH3SOUND 0x10003d10
sRuntimeInstance *CreateController(char *name, sRuntimeInstance **list, void *target, bool reset, unsigned int id0, unsigned int id1)
{
    sRuntimeInstance *r = sRuntimeClass::Create(name, list, id0, id1);
    if (r) {
        if (target)
            ((sController *)r)->Assign(target, 0, 0);
        if (reset)
            ((sController *)r)->Reset();
    }
    return r;
}
// Defaults: CertainityTime 5 s, MinDuration 10 s, FadeTime 3 s; m_nOldState -1 starts the first track
// FUNCTION: SH3SOUND 0x10003d60
SdMusic::SdMusic(sRuntimeInstance **list, sObject *owner) : TRuntime<SdMusic, 971083613, sRenderController, CRuntimeProps>(list, owner)
{
    m_bMusicOn = true;
    m_fCertainityTime = 5.0f; m_fMinDuration = 10.0f; m_fFadeTime = 3.0f;
    m_nStates = 0; m_pStates = 0; m_bChange = false; m_bGramophone = false;
    m_pTrack = 0; m_pOldTrack = 0; m_pGramophone = 0; m_pNoise = 0; m_nTrack = 0; m_bKeepOld = false; m_bNewTrack = false;
    m_fFadeOut = 0; m_fFadeIn = 0; m_fFadeGramophone = 0; m_fStartTimer = 0; m_bFade = false; m_bFadeGramophone = false;
    m_nState = 0; m_nOldState = -1; m_nNewState = 0; m_fDuration = 0; _unk94 = 0;
    memset(&m_Load, 0, sizeof(m_Load));
    m_bLoaded = true; m_pMgr = 0; _unk1bc = false; m_bGramophoneNext = false; m_nFrame = 0;
}

// FUNCTION: SH3SOUND 0x10003e30
SdMusic::~SdMusic()
{
    // KRN-44 / A2-CPK-07: with the fixes on, wait until the loader thread is done: the object is freed after this
    // destructor whatever it does, and the loader's last access to it is the m_bLoaded store (KRN-46: nothing
    // after it with the fixes on).  The load is one bounded file read; StartLoad and Switch wait the same way.
    // (Polling m_bLoaded rather than waiting on the handle alone: no wait for the thread's own exit, which needs
    // the loader lock.)
    // A3-FIX-03: the wait has a safety cut-off again, 2000 x 15 ms = 30 s (the original: 200 = 3 s), so a loader
    // stuck in its file read cannot hang the game's shutdown for ever; leaving with a live loader is the original's
    // behaviour (the thread then writes to the freed object), now only after 30 s instead of 3.  The handle is
    // the object's own (m_StabLoad), so every music object is covered, not only the last one that started a load.
    for (int n = 0; n < STAB_SEL(2000, 200) && !m_bLoaded; n++) {
        // A2-CPK-07: also stop once the loader thread has ended without setting m_bLoaded (at process exit Windows
        // terminates it before the DLLs' destructors run; a terminated thread's handle is signalled), or when
        // this object has no loader thread at all (a copy made during a load: nobody will set its m_bLoaded)
        if (StabOn() && (!m_StabLoad.h || WaitForSingleObject(m_StabLoad.h, 0) == WAIT_OBJECT_0))
            break;
        Sleep(15);
    }
    if (m_StabLoad.h) { CloseHandle(m_StabLoad.h); m_StabLoad.h = 0; }   // A2-CPK-07 / A3-FIX-03 (only set with the fixes on)
    for (int i = 0; i < m_nStates; i++) {
        MusicState *st = &m_pStates[i];
        EngFree(st->m_pTracks);
    }
    EngFree(m_pStates);
    if (m_Load.m_pData && m_Load.m_bOwned)
        EngFree(m_Load.m_pData);
}
// Maps the game's situation code (game +0x1FEA58; its meaning is sh3.exe's) to a music state index; "deep": player's world y < -15
// FUNCTION: SH3SOUND 0x10003ec0
int SdMusic::GetState()
{
    if (m_pOwner && m_pOwner->IsKindOf(0x775ABC28)) {
        char *game = (char *)SdScene(m_pOwner)->m_gameInfo;
        if (game) {
            sObject *player = SdScene(m_pOwner)->m_player;
            int s = FLD(int, game, 0x1FEA58);
            bool deep = player && player->world.t[1] < -15.0f;
            if (s >= 1 && s <= 3) { m_nNewState = 1; return 1; }
            if (s >= 4 && s <= 6) { m_nNewState = 1; return 1; }
            if (s >= 7 && s <= 11) return m_nNewState = 2;
            if (s >= 12 && s <= 16) return m_nNewState = 2;
            if (s >= 17 && s <= 21) return m_nNewState = 2;
            if (s >= 27 && s <= 31) return m_nNewState = 2;
            if (s >= 22 && s <= 26) { m_nNewState = 7; return 7; }
            if (s >= 57 && s <= 61)
                return m_nNewState = deep ? 4 : 3;
            if (s >= 62 && s <= 66) {
                if (s == 64 || s == 62 || s == 66)
                    return m_nNewState = 2;
                return m_nNewState = deep ? 4 : 3;
            }
            if (s == 77)
                return m_nNewState = 5;
            if (s >= 77 && s <= 85) { m_nNewState = 6; return 6; }
        }
    }
    return 1;
}
// Volume (percent) of a fade at t = 0..1: 100 - 40 t^2
// FUNCTION: SH3SOUND 0x10004010
float FadeCurve(float t)
{
    float c = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    return 100.0f - c * c * 40.0f;
}
// Sends the fade volumes: new track FadeCurve(fadeIn / FadeTime), old track FadeCurve(1 - fadeOut / FadeTime) scaled by the new one's; gramophone and noise alike
// FUNCTION: SH3SOUND 0x10004080
void SdMusic::UpdateFades()
{
    float v;
    if (m_bFade) {
        v = FadeCurve(m_fFadeIn / m_fFadeTime);
        if (m_pTrack)
            m_pTrack->Message(2, (unsigned int)&v, 0);
        v = (float)(FadeCurve(1.0f - m_fFadeOut / m_fFadeTime) * v * 0.01f);
        if (m_pOldTrack)
            m_pOldTrack->Message(2, (unsigned int)&v, 0);
        m_bFade = false;
    }
    if (m_bFadeGramophone) {
        v = FadeCurve(m_fFadeGramophone / m_fFadeTime);
        if (m_pGramophone)
            m_pGramophone->Message(2, (unsigned int)&v, 0);
        if (m_pNoise)
            m_pNoise->Message(2, (unsigned int)&v, 0);
        m_bFadeGramophone = false;
    }
}
// newTrack: start the loaded track (category MUSIC, exempt from pause/time-compression checks); always: play/pause soundtrack and gramophone for the environment (silent on the hydrophone)
// FUNCTION: SH3SOUND 0x10004160
void SdMusic::Switch(bool newTrack)
{
    int env = g_nAmbientEnv;
    if (newTrack) {
        m_fDuration = m_fMinDuration;
        if (m_bNewTrack && m_pTrack && STAB_SEL(m_pStates && m_nState >= 0 && m_nState < m_nStates && m_nTrack >= 0 && m_nTrack < m_pStates[m_nState].m_nTracks && !strcmp((char *)m_pTrack + 0x140, m_pStates[m_nState].m_pTracks[m_nTrack]), !strcmp((char *)m_pTrack + 0x140, m_pStates[m_nState].m_pTracks[m_nTrack]))) {     // KRN-45
            m_pTrack->Message(1, 0, 0);
            m_pTrack->Action(0.001f);
            m_pTrack->Message(1, m_bMusicOn, 0);
            m_pTrack->Action(0.001f);
            goto play;
        }
        if (m_bNewTrack) {
            if (m_pTrack)
                delete m_pTrack;
            m_pTrack = 0;
        }
        if (m_pOldTrack)
            m_pOldTrack->Message(1, 0, 0);
        if (m_pOldTrack)
            delete m_pOldTrack;
        m_pOldTrack = 0;
        if (m_bKeepOld) {
            m_pOldTrack = m_pTrack;
            m_pTrack = 0;
        }
        while (!m_bLoaded)
            Sleep(15);
        if (!m_Load.m_bOwned)
            return;
        MusicLoad load = m_Load;
        m_pMgr->GetStream()->Load(&m_Load);
        if (m_bMusicOn) {
            SoundSource *t = (SoundSource *)sRuntimeClass::Create("SoundSource", (sRuntimeInstance **)&controllers, 0, 0);
            if (t)
                t->Reset();
            m_pTrack = t;
        } else
            m_pTrack = 0;
        if (m_pTrack) {
            strcpy((char *)m_pTrack + 0x140, load.m_szFile);
            strcpy(m_pTrack->m_szName, "Music.AudioTrack01");
            m_pTrack->m_nPriority = 0;
            m_pTrack->m_nFlags = 0x20;
            FLD(bool, m_pTrack, 0x241) = false;
            FLD(bool, m_pTrack, 0x299) = false;
            FLD(bool, m_pTrack, 0x29A) = false;
            FLD(bool, m_pTrack, 0x243) = false;
        }
        if (m_nState == 0) {
            m_nState = 1;
            m_nNewState = 1;
        }
    }
play:
    bool music = env != 4 && !m_bGramophone && m_bMusicOn;
    bool gramophone = env != 4 && m_bGramophone;
    if (SoundSource *t = m_pTrack)
        t->Message(music ? 5 : 1, 0, 0);
    if (m_bGramophoneNext) {
        m_bGramophoneNext = false;
        if (m_pGramophone)
            m_pGramophone->Message(0x66FC3929, FLD(unsigned int, m_pGramophone, 0x378), 0);
    }
    if (SoundSource *g = m_pGramophone)
        g->Message(gramophone ? 5 : 1, 0, 0);
    if (SoundSource *n = m_pNoise)
        n->Message(gramophone ? 5 : 1, 0, 0);
    if (!music && m_pOldTrack)
        m_pOldTrack->Message(1, 0, 0);
    bool fade = !newTrack && (m_nFrame == g_nSoundFrame || g_nAmbientEnvOld == 4);
    if (music) {
        m_fFadeIn = !newTrack && fade ? m_fFadeTime : 0;
        m_bFade = true;
    }
    if (gramophone) {
        m_fFadeGramophone = !newTrack && fade ? m_fFadeTime : 0;
        m_bFadeGramophone = true;
    }
}
// Track logic of Action: 3 s before the end of a track a random track of the current state is loaded and started 3 s later; when the state changes after MinDuration (sooner in states 5 and 6) the new track cross-fades over FadeTime (the "//" lines below are ss_pad layout padding)
//@@PAD 464
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
// FUNCTION: SH3SOUND 0x100039d0
void SdMusic::Load()
{
    FILE *f = fopen(m_Load.m_szFile, "rb");
    if (f) {
        fseek(f, 0, SEEK_END);
        m_Load.m_nSize = ftell(f);
        m_Load.m_pData = EngAlloc(m_Load.m_nSize, __FILE__, __LINE__);
        if (m_Load.m_pData) {
            fseek(f, 0, SEEK_SET);
            if (fread(m_Load.m_pData, 1, m_Load.m_nSize, f) != (size_t)m_Load.m_nSize) {
                EngFree(m_Load.m_pData);
                m_Load.m_pData = 0;
            }
        }
        fclose(f);
    }
    STAB_DO(if (m_Load.m_pData) m_Load.m_bOwned = true) m_bLoaded = true;     // KRN-46: "owned" before "loaded" (the main thread reads them in that order)
    if (STAB_SEL(0, m_Load.m_pData))
        m_Load.m_bOwned = true;
}

// FUNCTION: SH3SOUND 0x10004530
DWORD WINAPI MusicLoadThread(LPVOID p)
{
    ((SdMusic *)p)->Load();
    return 0;
}

// Picks a random track of the current state and reads the whole file into memory on a
// highest-priority worker thread (Load); Switch hands the data to Sound.act's file cache
// FUNCTION: SH3SOUND 0x10004540
void SdMusic::StartLoad()
{
    while (!m_bLoaded)
        Sleep(15);
    EngFree(m_Load.m_pData);
    memset(&m_Load, 0, sizeof(m_Load));
    STAB_DO(if (!m_pStates || m_nState < 0 || m_nState >= m_nStates || m_pStates[m_nState].m_nTracks <= 0) return) int n = m_pStates[m_nState].m_nTracks;     // KRN-45: no / missing / empty state in music.cfg (m_bLoaded stays true, nothing owned: Switch returns)
    double r = Random32() * (1.0 / 4294967296.0);
    m_nTrack = (int)(r * n);
    if (m_pTrack && !strcmp((char *)m_pTrack + 0x140, m_pStates[m_nState].m_pTracks[m_nTrack])) {
        m_bLoaded = true;
        return;
    }
    strcpy(m_Load.m_szFile, m_pStates[m_nState].m_pTracks[m_nTrack]);
    m_bLoaded = false;
    DWORD id = 0;
    HANDLE h = CreateThread(0, 0, MusicLoadThread, this, 0, &id);
    STAB_DO(if (!h) m_bLoaded = true) SetThreadPriority(h, THREAD_PRIORITY_HIGHEST);     // KRN-46: no thread, nobody would set m_bLoaded (endless wait)
    if (StabOn() && h) {    // A2-CPK-07: keep the loader's handle for the destructor (the previous one, if any, is closed).  A3-FIX-03: in the object
        if (m_StabLoad.h)
            CloseHandle(m_StabLoad.h);
        m_StabLoad.h = h;
    } else
        CloseHandle(h);
}

// FUNCTION: SH3SOUND 0x10004690
int SdMusic::Message(int msg, unsigned int p1, unsigned int p2)
{
    switch (msg) {
    case 0xB0B19459:                // the "Music" option on/off
        m_bMusicOn = p1 != 0;
        break;
    case 0:                         // toggle soundtrack / gramophone
        m_bChange = true;
        break;
    case 1:                         // forward sound message 6 / 8 (volume refresh) to every music sound
        if (m_pTrack) m_pTrack->Message(6, 0, 0);
        if (m_pOldTrack) m_pOldTrack->Message(6, 0, 0);
        if (m_pGramophone) m_pGramophone->Message(6, 0, 0);
        if (m_pNoise) m_pNoise->Message(6, 0, 0);
        break;
    case 2:
        if (m_pTrack) m_pTrack->Message(8, 0, 0);
        if (m_pOldTrack) m_pOldTrack->Message(8, 0, 0);
        if (m_pGramophone) m_pGramophone->Message(8, 0, 0);
        if (m_pNoise) m_pNoise->Message(8, 0, 0);
        break;
    case 3:                         // gramophone on
        if (!m_bGramophone)
            m_bChange = true;
        break;
    case 4:                         // gramophone off (its record is re-selected for the next time)
        if (m_bGramophone) {
            m_bGramophoneNext = true;
            m_bChange = true;
        }
        break;
    case 5:                         // previous / next record
        if (m_pGramophone) m_pGramophone->Message(0xE60B0C89, 0, 0);
        break;
    case 6:
        if (m_pGramophone) m_pGramophone->Message(0xBD5D22D9, 0, 0);
        break;
    }
    return 0;
}
template class TRuntime<SdMusic, 971083613, sRenderController, CRuntimeProps>;
template <> TRuntime<SdMusic, 971083613, sRenderController, CRuntimeProps>::RuntimeClass TRuntime<SdMusic, 971083613, sRenderController, CRuntimeProps>::rtClass;
#if _MSC_VER >= 1900    // C++: an explicit specialization of a static data member without an initializer only declares it
                        // (VC7.1 took the line(s) above as the definition): define it here, in the same place
template <> TRuntime<SdMusic, 971083613, sRenderController, CRuntimeProps>::RuntimeClass TRuntime<SdMusic, 971083613, sRenderController, CRuntimeProps>::rtClass{};
#endif
// FUNCTION: SH3SOUND 0x10003cc0
//   TRuntime<SdMusic>::IsKindOf
// FUNCTION: SH3SOUND 0x100047f0
//   TRuntime<SdMusic>::RuntimeClass::CreateInstance
// FUNCTION: SH3SOUND 0x10004830
//   SdMusic scalar deleting destructor (ICF: also SdMenu's, SHSound's)
// FUNCTION: SH3SOUND 0x10004fc0
//   TRuntime<SdMusic>::Clone
// FUNCTION: SH3SOUND 0x10004ff0
//   SdMusic copy constructor
// FUNCTION: SH3SOUND 0x10009f30
//   dynamic initializer ($E1)
