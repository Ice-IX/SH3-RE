// SSource.cpp - the sound source controller "SoundSource" (Sound.act, __FILE__ .\SSource.cpp;
// EngAlloc lines 56, 64-65, 74-89, 152, 198, 397 and 650 must stay).  Action (0x100084d0) is
// written at the end of the TU; SoundDataLib::Serialize (0x10008bf0) is a DIFF (block layout).  re/docs/sound.md.
#include "SoundMgr.h"
#include "SSource.h"
#include "../Stability/Stability.h"     // (replaces a comment line: the statics below share one line to keep the EngAlloc line numbers)
extern bool g_bSoundOK;             /* Sound.cpp (0x10032544, name not attested) */ sHolderList *SoundSourceCtl::sndlist = 0; SSourceData *SoundDataLib::pData = 0; char SoundDataLib::szFolder[0x100] = { 0 };   // 0x10032ee8.. (definition order: explicit zero initialisers)

// FUNCTION: SOUND 0x10007230
char *GetTargetName(sController *ctl)
{
    if (ctl->target && ((sRefTarget *)ctl->target)->name)
        return ((sRefTarget *)ctl->target)->name;
    return "unassigned";
}
// The defaults of a sound description (overridden by the library entry or the controller's properties)
// FUNCTION: SOUND 0x10007250
SoundInfo::SoundInfo()
{
    strcpy(name, "default");
    strcpy(waveName, "sample.wav");
    isFolder = false; is3D = true; loop = false; play = false;
    delay = 0; volume = 100.0f; pitch = 1.0f; doppler = 0;
    minRadius = 10.0f; maxRadius = 100.0f; pitchVar = 0; volumeVar = 0;
    category = 4; priority = 1;
}
// Copies the fields selected by mask, one bit per field (name and isFolder are never copied, bit 0x2000 is unused)
// FUNCTION: SOUND 0x10007300
void SoundInfo::Copy(SoundInfo *src, unsigned int mask)
{
    if (mask & 1) strcpy(waveName, src->waveName);
    if (mask & 2) is3D = src->is3D;
    if (mask & 4) loop = src->loop;
    if (mask & 8) play = src->play;
    if (mask & 0x10) delay = src->delay;
    if (mask & 0x20) volume = src->volume;
    if (mask & 0x40) pitch = src->pitch;
    if (mask & 0x80) doppler = src->doppler;
    if (mask & 0x100) minRadius = src->minRadius;
    if (mask & 0x200) maxRadius = src->maxRadius;
    if (mask & 0x400) pitchVar = src->pitchVar;
    if (mask & 0x800) volumeVar = src->volumeVar;
    if (mask & 0x1000) category = src->category;
    if (mask & 0x4000) priority = src->priority;
}
// The runtime class "SoundSource": the controller's own properties are only Name and Identifier
class SoundSourceClass : public CRuntimeProps
{
public:
    virtual unsigned int GetClassID() { return SOUNDSOURCE_CLASSID; }
    virtual sRuntimeInstance *New(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
//
//
//
        return new(__FILE__, __LINE__) SoundSourceCtl(list, (sObject *)id0);
    }
    SoundSourceClass()
    {
        ExportClass("SoundSource", "Sound controller", (RuntimeCategory)1000,
//
//
//
            new(__FILE__, __LINE__) CStrProp("Name", "The name of the sound controller (reference to a name)", (void *)0x40, 0x100,
            new(__FILE__, __LINE__) CStrProp("Identifier", "The identifier of the sound controller (label)", (void *)offsetof(SoundSourceCtl, m_sz270), 0x20, 0)));
    }
};
ENG_ASSERT_OFFSET(SoundSourceCtl, m_sz270, 0x270);
SoundSourceClass g_SourceClass;
SoundInfoProp g_SoundInfoProp;      // 0x1003300c (name is ours); the record layout of the sound library file
// FUNCTION: SOUND 0x100074c0
SoundInfoProp::SoundInfoProp()
{
// The property tree of one SoundInfo record: offsets are SoundInfo's, sizes in bytes
    m_pProp = new(__FILE__, __LINE__) CGroupProp("SoundInfo", "SoundInfo structure", (void *)0,
        new(__FILE__, __LINE__) CStrProp("Name", "", (void *)0x0, 0x100,
        new(__FILE__, __LINE__) CStrProp("WaveName", "", (void *)0x100, 0x100,
        new(__FILE__, __LINE__) CCopyProp("IsFolder", "bool", "", (void *)0x200, 1,
        new(__FILE__, __LINE__) CCopyProp("Loop", "bool", "", (void *)0x202, 1,
        new(__FILE__, __LINE__) CCopyProp("Play", "bool", "", (void *)0x203, 1,
        new(__FILE__, __LINE__) CCopyProp("Volume", "float", "", (void *)0x208, 4,
        new(__FILE__, __LINE__) CCopyProp("VolumeVar", "float", "", (void *)0x220, 4,
        new(__FILE__, __LINE__) CCopyProp("Pitch", "float", "", (void *)0x20C, 4,
        new(__FILE__, __LINE__) CCopyProp("PitchVar", "float", "", (void *)0x21C, 4,
        new(__FILE__, __LINE__) CCopyProp("Is3D", "bool", "", (void *)0x201, 1,
        new(__FILE__, __LINE__) CCopyProp("DopplerFactor", "float", "", (void *)0x210, 4,
        new(__FILE__, __LINE__) CCopyProp("MinRadius", "float", "", (void *)0x214, 4,
        new(__FILE__, __LINE__) CCopyProp("MaxRadius", "float", "", (void *)0x218, 4,
        new(__FILE__, __LINE__) CCopyProp("Category", "enum{MUSIC, MENU, AMBIENT, SPEECH, FXMAIN, FXSECONDARY, FX3, FX4, FX5, FX6}", "", (void *)0x224, 4,
        new(__FILE__, __LINE__) CCopyProp("Priority", "int", "", (void *)0x228, 4,
        new(__FILE__, __LINE__) CCopyProp("Delay", "float", "", (void *)0x204, 4,
        0)))))))))))))))), 0);
}

// FUNCTION: SOUND 0x100079c0
SoundInfoProp::~SoundInfoProp()
{
    if (m_pProp)
        delete m_pProp;
}
// Fills info from one serialized record of the library file
// FUNCTION: SOUND 0x100079e0
int SoundInfoProp::Load(SoundInfo *info, char *data, int size)
{
    if (size && data && info)
        m_pProp->Load((sRuntimeInstance *)info, info, data, size);
    return 0;
}
// Serializes info into data (data 0: only returns the record size in bytes)
// FUNCTION: SOUND 0x10007a10
int SoundInfoProp::Save(SoundInfo *info, char *data)
{
    int n = m_pProp->Store((sRuntimeInstance *)info, info, 0);
    if (data && info)
        m_pProp->Store((sRuntimeInstance *)info, info, data);
    return n;
}
// A new sound controller: m_nFlags -1 = take every field from the library entry of the same name
// FUNCTION: SOUND 0x10007a50
SoundSourceCtl::SoundSourceCtl(sRuntimeInstance **list, sObject *obj) : sController(list)
{
    m_nFlags = 0xFFFFFFFF;
    m_n2D8 = 0;
    m_b2D0 = false;
    m_f2D4 = 1.0f;
    m_vPos[2] = 0;
    m_vPos[1] = 0;
    m_vPos[0] = 0;
    m_fVolume = 100.0f;
    m_fCatVolume = 100.0f;
    m_fFinalVolume = 100.0f;
    m_fFadeVol = 1.0f;
    m_pSound = 0;
    m_nState = 1;
    m_b290 = false;
    m_b291 = false;
    m_fDelay = 0;
    m_b298 = false;
    m_n29C = 0;
    m_b2A0 = false;
    m_b2A1 = false;
    m_b2A2 = false;
    m_n2A4 = -1;
    m_sz270[0] = 0;
    sRefTarget::name = (char *)(SoundInfo *)this;
// The controller's name is its SoundInfo name (the "Name" property at +0x40 is SoundInfo::name).
// Every controller registers in SoundSourceCtl::sndlist, which SoundMgr walks for the
// statistics and the global refresh.
//
// (these comment-only lines are layout padding: they keep the EngAlloc below on its original
// line number, re/tools/snd3_pad.py)
//
    m_pHolder = new(__FILE__, __LINE__) sHolderList((sAutoList **)&sndlist, this);
    m_b2EC = false;
    m_n2A8 = 0;
    m_n2AC = 0;
    m_n2B0 = 1;
    m_b29A = true;
    m_b299 = true;
}
// Copy (Clone): the settings are copied, the CSSource is not (it is created again on the first Action)
// FUNCTION: SOUND 0x10007b80
SoundSourceCtl::SoundSourceCtl(SoundSourceCtl &o) : sController(o), SoundInfo(o)
{
    m_nFlags = o.m_nFlags;
    m_n2D8 = 0;
    m_b2D0 = false;
    m_f2D4 = 1.0f;
    m_vPos[0] = o.m_vPos[0];
    m_vPos[1] = o.m_vPos[1];
    m_vPos[2] = o.m_vPos[2];
    m_fFinalVolume = o.m_fFinalVolume;
    m_fCatVolume = o.m_fCatVolume;
    m_fVolume = o.m_fVolume;
    m_fFadeVol = o.m_fFadeVol;
    m_pSound = 0;
    m_nState = o.m_nState;
    m_b290 = o.m_b290;
    m_b291 = o.m_b291;
    m_fDelay = o.m_fDelay;
    m_b298 = o.m_b298;
    m_n29C = o.m_n29C;
    m_b2A0 = o.m_b2A0;
    m_b2A1 = o.m_b2A1;
    m_b2A2 = false;
    m_n2A4 = o.m_n2A4;
    strcpy(m_sz270, o.m_sz270);
    EngFree(sRefTarget::name);
    sRefTarget::name = (char *)(SoundInfo *)this;
//
//
//
//
//
//
//
//
//
    m_pHolder = new(__FILE__, __LINE__) sHolderList((sAutoList **)&sndlist, this);
    m_b2EC = false;
    m_n2A8 = o.m_n2A8;
    m_n2AC = o.m_n2AC;
    m_n2B0 = o.m_n2B0;
    m_b29A = o.m_b29A;
    m_b299 = o.m_b299;
}

// FUNCTION: SOUND 0x10007d50
void SoundSourceCtl::RemoveIt()
{
    if (m_pHolder) {
        delete m_pHolder;
        m_pHolder = 0;
    }
}

// FUNCTION: SOUND 0x10007d70
sRuntimeClass *SoundSourceCtl::GetRuntimeClass()
{
    return &g_SourceClass;
}
// Creates the low-level sound for a wave file (relative to the library's folder when flag 0x40000000 is set)
// FUNCTION: SOUND 0x10007d80
void SoundSourceCtl::Create(const char *file, bool reset)
{
    char path[256] = "";
    if (m_nFlags & 0x40000000)
        strcpy(path, SoundDataLib::szFolder);
    if (StabOn()) { unsigned int n = strlen(path); StabCopy(path + n, file ? file : "", sizeof(path) - n); } else strcat(path, file);   // GE-05: folder + a 245+ character WaveName overran path (cut: the cut name fails to open like a missing file); the folder copy is bounded by szFolder[0x100]
    m_fCatVolume = SoundMgr::Instance()->GetCatVolume(category);
    { double v = (double)m_fVolume * volume; v = v * m_fCatVolume; v = v * m_fFadeVol; m_fFinalVolume = (float)(v * 0.01f); }   // FITTED (eosB): the original's product order (cl re-associated the one-line chain); the double slots hold the x87 value exactly only at 24- or 53-bit precision (the game's and the CRT's)
// Final volume (percent) = controller volume (percent) * the "Volume" property (percent) *
// category level (0..1) * fade factor / 100.  "reset" is passed as the 3D flag of the CSSource.
// (comment-only padding: the EngAlloc below keeps its original line number)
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
//
    m_pSound = new(__FILE__, __LINE__) CSSource(reset, path, m_b29A, m_n2AC, m_n2A8, m_n2B0);
    if (!g_bSoundOK) {
        if (m_pSound)
            delete m_pSound;
        m_pSound = 0;
    }
}
// A one-shot sound (not looping, m_b299 set) is cancelled when time-compression value 2 lies in (0, value 18] (indices' meaning not established)
// FUNCTION: SOUND 0x10007ec0
void SoundSourceCtl::CheckTimeCompression(bool play, bool loop)
{
    if (play && !loop && m_b299) {
        float limit = GetTimeCompr((E_TimeCompr)18);
        float tc = GetTimeCompr((E_TimeCompr)2);
        if (limit >= tc && tc > 0) {
            m_nState = 0;
            if (m_pSound)
                m_pSound->m_nStop = 1;
            m_b298 = false;
        }
    }
}
// Continue a stopped sound from its current position (state 4: Action calls Play, not Restart)
// FUNCTION: SOUND 0x10007f40
void SoundSourceCtl::Resume()
{
    m_nState = 4;
    CheckTimeCompression(true, loop);
    m_b298 = false;
}
// Back to the start: a sound held entirely in its buffer just moves the play cursor, a streamed one refills
// FUNCTION: SOUND 0x10007fd0
void SoundSourceCtl::ResetBuffer()
{
    if (m_pSound) {
        if (m_pSound->m_bStreamed) {
            if (m_pSound->m_pBuffer)
                m_pSound->m_pBuffer->SetCurrentPosition(0);
        } else
            m_pSound->Rewind(1, 1);
    }
}
// on: normal 3D positioning; off: head-relative (the sound follows the listener)
// FUNCTION: SOUND 0x10008010
void SoundSourceCtl::Enable3D(bool on)
{
    if (m_pSound)
        m_pSound->Set3D(!on);
}

// FUNCTION: SOUND 0x10008040
void SoundSourceCtl::SetPitch(float p)
{
    pitch = p;
    if (m_pSound)
        m_pSound->SetPitch(p);
}
// Min/max distance of the 3D attenuation; 0 keeps the current value
// FUNCTION: SOUND 0x10008060
void SoundSourceCtl::SetRange(float lo, float hi)
{
    if (lo != 0)
        minRadius = lo;
    if (hi != 0)
        maxRadius = hi;
    if (m_pSound)
        m_pSound->SetRange(minRadius, maxRadius);
}
// Recomputes the final volume with the current category level (see Create) and sends it to DirectSound
// FUNCTION: SOUND 0x100080d0
void SoundSourceCtl::ApplyVolume()
{
    if (m_pSound) {
        float cat = SoundMgr::Instance()->GetCatVolume(category);
        m_fCatVolume = cat;
        double v = (double)m_fVolume * volume; v = v * cat; v = v * m_fFadeVol; m_fFinalVolume = (float)(v * 0.01f);   // FITTED (eosB): as Create (the original's product order; double slots exact only at 24- / 53-bit x87 precision)
        m_pSound->SetVolume(m_fFinalVolume);
    }
}

// FUNCTION: SOUND 0x10008130
float SoundSourceCtl::GetPlayPos()
{
    if (!m_pSound)
        return 0;
    return m_pSound->GetPlayPos();
}

// FUNCTION: SOUND 0x10008150
float SoundSourceCtl::GetPlaySize()
{
    if (!m_pSound)
        return 0;
    return m_pSound->GetPlaySize();
}
// Ended = play position (seconds) equals the length (seconds), or no sound at all
// FUNCTION: SOUND 0x10008170
bool SoundSourceCtl::IsEnded()
{
    if (!m_pSound)
        return true;
    // A3-KES-03: the original stores both results as floats and compares their bits
    // (0x1000818c fstp dword / 0x1000819b fstp dword / cmp ecx,edx / sete).  "pos == size" left the
    // length unrounded in st0, so at the game's 64-bit x87 precision the two were unequal at the
    // end of nearly every sound and playlists never advanced.  The byte copies force both stores.
    float pos = m_pSound->GetPlayPos();
    float size = m_pSound->GetPlaySize();
    unsigned int posBits, sizeBits;
    memcpy(&posBits, &pos, sizeof(posBits));
    memcpy(&sizeBits, &size, sizeof(sizeBits));
    return posBits == sizeBits;
}
// The messages other controllers send to a sound (float parameters are passed by pointer)
// FUNCTION: SOUND 0x100081c0
int SoundSourceCtl::Message(int msg, unsigned int p1, unsigned int p2)
{
    switch (msg) {
    case -1:                        // create from wave file p1, p2 = 3D
        Create((const char *)p1, p2 != 0);
        return 1;
    case -2:                        // leave the source list
        RemoveIt();
        return 1;
    case 1:                         // play (p1) or stop, p2 = loop
        Play(p1 != 0, p2 != 0);
        return 1;
    case 7:                         // the same, applied at once
        Play(p1 != 0, p2 != 0);
        Action(0.001f);
        return 1;
    case 5:                         // resume
        Resume();
        return 1;
    case 6:                         // dip the volume by 3 and ramp it back over 30 updates (see Action)
        if (m_pSound) {
            m_n29C = 30;
            m_pSound->SetVolume(m_fFinalVolume - 3.0f);
        }
        return 1;
    case 2:                         // controller volume (percent)
        SetVolume(*(float *)p1);
        return 1;
    case 3:                         // pitch factor
        SetPitch(*(float *)p1);
        return 1;
    case 8:                         // re-read the category volume (after SoundMgr volumes changed)
        ApplyVolume();
        return 1;
    case 4:                         // min/max distance
        SetRange(*(float *)p1, *(float *)p2);
        return 1;
    case 0x65:                      // the "Volume" property
        SetDefVolume(*(float *)p1);
        return 1;
    case 0x67:                      // fade factor
        SetFadeVol(*(float *)p1);
        return 1;
    case 0x4A342CBD:                // moves the remembered (Doppler) position by -p2 (apparently a world origin shift)
        m_vPos[0] -= ((float *)p2)[0];
        m_vPos[1] -= ((float *)p2)[1];
        m_vPos[2] -= ((float *)p2)[2];
        return 1;
    }
    return 0;
}
// Looks up a sound description of the library by its name
// FUNCTION: SOUND 0x100083c0
SSourceData *SoundDataLib::FindData(const char *name)
{
    for (SSourceData *d = pData; d; d = (SSourceData *)d->next)
        if (!strcmp(name, d->info.name))
            return d;
    return 0;
}

// FUNCTION: SOUND 0x10008480
SoundSourceCtl::~SoundSourceCtl()
{
    if (m_pHolder)
        delete m_pHolder;
    if (m_pSound)
        delete m_pSound;
    sRefTarget::name = 0;
}
// Requests a start (state 2, after "Delay" seconds, clamped to 0..1000) or a stop (state 3); Action executes it
// FUNCTION: SOUND 0x10008b10
void SoundSourceCtl::Play(bool play, bool loop)
{
    m_nState = play ? 2 : 3;
    if (play)
        this->loop = loop;
    CheckTimeCompression(play, loop);
    float d = delay;
    if (d < 0)
        d = 0;
    else if (d > 1000.0f)
        d = 1000.0f;
    m_fDelay = d;
    m_b298 = false;
}

// FUNCTION: SOUND 0x10008b90
void SoundSourceCtl::SetVolume(float v)
{
    m_fVolume = v;
    ApplyVolume();
}

// FUNCTION: SOUND 0x10008bb0
void SoundSourceCtl::SetDefVolume(float v)
{
    volume = v;
    ApplyVolume();
}

// FUNCTION: SOUND 0x10008bd0
void SoundSourceCtl::SetFadeVol(float v)
{
    m_fFadeVol = v;
    ApplyVolume();
}
#include "../Stability/Stability.h"
#undef far      // (windows.h's "far" would break the local in Action)
// Loads (load true) or saves the sound library: a binary file of records, each a 16-bit little-endian length followed by a SoundInfoProp record.  The folder of the file becomes szFolder, the base of the wave names of flagged controllers.  file 0: frees the library.
// FUNCTION: SOUND 0x10008bf0
bool SoundDataLib::Serialize(const char *file, bool load)
{
    unsigned int len;
    char buf[16000];
    if (!file)
    {
        while (pData)
            delete pData;
        return true;
    }
    FILE *f;
    if (load)
    {
        strcpy(szFolder, file);
        int i = strlen(file);
        while (i > 0 && szFolder[i] != '/' && szFolder[i] != '\\')
            i--;
        szFolder[i ? i + 1 : 0] = 0;
        f = fopen(file, "rb");
        bool ok = f != 0;
        if (!ok)
            goto fail;
        while (ok)
        {
            ok = fread(&len, 2, 1, f) == 1;
            if (ok)
            {
                int n = ((unsigned char *)&len)[1] * 256 + ((unsigned char *)&len)[0];
                ok = STAB_SEL(n <= (int)sizeof(buf) && fread(buf, n, 1, f) == 1, fread(buf, n, 1, f) == 1);     // GE-04: a record longer than buf[16000] ends the load
                if (ok)
                {
                    SSourceData *d = new(__FILE__, __LINE__) SSourceData((sAutoList **)&pData);
                    if (d)
                        g_SoundInfoProp.Load(&d->info, buf, n);
                }
            }
        }
    }
    else
    {
        f = fopen(file, "wb");
        if (!f)
            goto fail;
        for (SSourceData *d = pData; d; d = (SSourceData *)d->next)
        {
            len = g_SoundInfoProp.Save(&d->info, buf);
            fwrite(&len, 2, 1, f);
            fwrite(buf, len, 1, f);
        }
    }
    if (f)
        fclose(f);
    return true;
fail:
    return false;
}

// Header (SSource.h), class and compiler-generated functions:
// FUNCTION: SOUND 0x10007410
// SoundSourceClass::SoundSourceClass
// FUNCTION: SOUND 0x10008420
// CGroupProp::`scalar deleting destructor'
// FUNCTION: SOUND 0x10008440
// SoundSourceClass::New
// FUNCTION: SOUND 0x10008e20
// SoundSourceCtl::`vector deleting destructor'

// The per-frame update (1,600 bytes): creation from the library data on the first call, then the
// play state, the nearest microphone, the 3D position/velocity, the volume and the delay.
// Written out of place (at the end of the TU) so that the EngAlloc lines above stay; only the
// creation part follows the original.
#include "../Utils/UtilsMisc.h"
#include "SMicrophone.h"           // (included here: the lines above keep their __LINE__)
float RandRange(float lo, float hi);                            // Playlist.cpp
void MulTransform(Transform3D *r, Transform3D *a, Transform3D *b);  // SMicrophone.cpp
float Clamp(float lo, float hi, float v);                       // Sound.cpp

// Per frame (dt in seconds; dt < 0 is the refresh SoundMgr sends, which only finishes creation):
//  * creation: the library entry named like the controller supplies the fields m_nFlags selects,
//    then the CSSource is created; a failure is retried on the next update;
//  * idle sounds (state 0) held entirely in their buffer and without Doppler are only updated every
//    2^priority frames;
//  * the play state: 1 = initial ("Play" property starts it), 2 = start (Restart, after the delay),
//    3 = stop, 4 = resume (Play), 0 = nothing pending;
//  * 3D: the nearest enabled microphone is searched for the target's world position; when it is
//    a secondary microphone the position is mapped through its transform (m_xform, towards the
//    primary microphone, which owns the DirectSound listener); beyond maxRadius / 10 from it the
//    sound is stopped (m_b298) and a looping sound restarts when it comes back into range;
//    DirectSound gets the position x10 and a velocity (position change / previous dt) * 10 *
//    "DopplerFactor";
//  * start: volume, pitch "Pitch" +- a random "PitchVar", the 3D range; then the streaming refill
//    (CSSource::Rewind) and the volume ramp of message 6.
// FUNCTION: SOUND 0x100084d0
void SoundSourceCtl::Action(float dt)
{
    if (dt == 0.0f)
        return;
    STAB_DO(if (m_b2EC && !m_pSound && g_bSoundOK) m_b2EC = false)     // A2-CPK-05: GE-06 marked it created without a device; the device has appeared since (SoundSystemInit retries): one more Create
    if (!m_b2EC) {
        if (m_n2A4 < 0 && target) {
            int n = 0;
            for (sController *c = ((sObject *)target)->controllers; c && c != this; c = (sController *)c->next)
                if (c->IsKindOf(SOUNDSOURCE_CLASSID))   // eosB: the controllers BEFORE this one (the original stops at this)
                    n++;
            m_n2A4 = n;
        }
        if (!m_pSound) {
            unsigned int mask = m_nFlags;
            if ((mask & 0xFFFFFFF) && SoundDataLib::pData) {
                SSourceData *d = SoundDataLib::FindData(SoundInfo::name);
                if (d)
                    Copy(&d->info, mask);
                else
                    Trace("SND: Warning: [%s] not found in the library (%s)\n", SoundInfo::name, GetTargetName(this));
            }
            Create(waveName, is3D);
            if (STAB_SEL((m_pSound && m_pSound->m_bValid) || (!g_bSoundOK && (m_b2EC = true)), m_pSound && m_pSound->m_bValid))     // GE-06: no sound device: no DirectSound retry (and no log line) every frame
                return;
            Trace("SND: ERROR: [%s] sound not created (%s)\n", SoundInfo::name,
                  target && ((sObject *)target)->name ? ((sObject *)target)->name : "unassigned");
            return;
        }
        m_b2EC = true;
    }
    if (dt < 0.0f)
        return;
    if (m_b298 && !loop)
        return;
    m_b2A2 = true;
    CSSource *s = m_pSound;
    if (!s || !g_bSoundOK || !s->m_bValid)
        return;
    int cnt = ++m_n2D8;
    if (m_nState == 0 && (cnt & ((1 << priority) - 1)) && doppler == 0.0f && s->m_bStreamed)
        return;
    if (m_nState != 0 || !(cnt & 3))
        m_b290 = s->IsPlaying();
    if (m_nState == 1 && play)
        Play(true, loop);
    if (m_fDelay > 0.0f)
        m_fDelay -= dt;
    bool start = (m_nState == 2 || m_nState == 4) && m_fDelay <= 0.0f;
    if (m_nState == 3) {
        m_pSound->Stop();
        m_b290 = false;
        m_b298 = false;
    }
    if (start || m_b290 || m_b298) {
        if (is3D && target) {
            Transform3D t = ((sObject *)target)->world;
            SMicrophone *best = 0;
            float bestd = 0.0f;
            for (sHolderList *h = (sHolderList *)SMicrophone::list; h; h = (sHolderList *)h->next) {
                SMicrophone *m = (SMicrophone *)h->obj;
                float dx = t.t[0] - m->m_vPos[0];
                float dy = t.t[1] - m->m_vPos[1];
                float dz = t.t[2] - m->m_vPos[2];
                float d = dz * dz + dy * dy + dx * dx;
                if (m->m_bEnabled && (!best || d < bestd)) {
                    bestd = d;
                    best = m;
                }
            }
            if (best && best->m_bSecondary && best->target && SMicrophone::primary->target)
                MulTransform(&t, &t, &best->m_xform);
            float r = maxRadius * 0.1f;
            bool far = bestd > r * r;
            if (m_b298 && !far && loop) {
                start = true;
                m_b290 = false;
                m_b298 = false;
            }
            if (!m_b298 && far) {
                m_pSound->Stop();
                start = false;
                m_b290 = false;
                m_b298 = true;
                m_nState = 0;
            }
            if (far)
                m_b2D0 = false;
            else {
                m_pSound->SetPosition(t.t[0] * 10.0f, t.t[1] * 10.0f, t.t[2] * 10.0f);
                if (doppler != 0.0f) {
                    float f = doppler / m_f2D4 * 10.0f;
                    if (m_b2D0)
                        m_pSound->SetVelocity((t.t[0] - m_vPos[0]) * f, (t.t[1] - m_vPos[1]) * f,
                                              (t.t[2] - m_vPos[2]) * f);
                    m_vPos[0] = t.t[0];
                    m_vPos[1] = t.t[1];
                    m_vPos[2] = t.t[2];
                    m_b2D0 = true;
                }
                if (!m_b2D0)
                    m_pSound->SetVelocity(0, 0, 0);
                m_f2D4 = Clamp(0.001f, 10.0f, dt);
            }
        }
        if (start && !m_b290) {
            ApplyVolume();
            m_pSound->SetPitch(pitchVar != 0.0f ? RandRange(-pitchVar, pitchVar) + pitch : pitch);
            if (is3D)
                m_pSound->SetRange(minRadius, maxRadius);
            if (m_nState == 4)
                m_pSound->Play(loop);
            else
                m_pSound->Restart(loop);
            m_b290 = true;
        }
    }
    if (m_nState != 2 || start)
        m_nState = 0;
    if (m_b290)
        m_pSound->Rewind(false, 1);
    if (m_n29C > 0) {
        m_n29C--;
        m_pSound->SetVolume(m_fFinalVolume - m_n29C * 0.1f);
    }
}
// FUNCTION: SOUND 0x1001dfe0
//   dynamic initializer ($E10)
