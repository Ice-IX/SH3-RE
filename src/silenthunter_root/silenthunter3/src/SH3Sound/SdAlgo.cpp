// SdAlgo.cpp - small shared helpers of SH3Sound.act (file name not attested: no __FILE__).
// Evidence for a separate object between SdAirplane.obj and SdAmbient.obj (re/docs/sh3sound.md):
// the Rich header counts 15 C++ objects (13 TUs + one CRT object + one empty object) and these
// four functions sit between SdAirplane's and SdAmbient's code although SdAirplane uses none of
// them; their .data (the frame counter, the music volume and the cross-fade table) is the first
// object .data of the image.
#include "SdCommon.h"

int   g_nSoundFrame = 1;                // bumped on each ambient environment change (never 0): AmbientVolume resends its volumes
float g_fMusicVolume = 1.0f;
float g_afFade[6] = { 100.0f, 99.0f, 97.0f, 93.0f, 86.0f, 30.0f };  // cross-fade steps (percent): fading in reads [4]..[0], fading out [1]..[5]

// FUNCTION: SH3SOUND 0x100016d0
Gust::Gust()
{
    m_fTime = 1000.0f;
    for (int i = 0; i < 16; i++) {
        m_Keys[i].val = 0;
        m_Keys[i].dur = 0;
    }
    m_nKeys = 0;
    m_nKey = 0;
    m_fPitch = 1.0f;
    m_bActive = true;
}

// Advances the envelope time (seconds) until it is over (>= 999)
// FUNCTION: SH3SOUND 0x10001710
Gust *Gust::Update(float dt)
{
    if (m_fTime < 999.0f)
        m_fTime += dt;
    return this;
}

// FITTED (host class): the original's only caller, SdAmbient::Action, passes ecx = this (mov ecx, esi), so
// this is a member function; the class that declares it is not known.  SdAmbient's full definition is in
// SdAmbient.cpp; this TU only needs the member.
class SdAmbient { public: void NextSoundFrame(); };

// FUNCTION: SH3SOUND 0x10001730
void SdAmbient::NextSoundFrame()
{
    if (++g_nSoundFrame == 0)
        g_nSoundFrame = 1;
}

// FUNCTION: SH3SOUND 0x10001750
float RandomRange(float lo, float hi)
{
    if (lo >= hi)
        return hi;
    return (float)(Random01() * (double)(hi - lo)) + lo;
}
