// ModSound.cpp -- PlaySoundFile's player (MOD_API_STEP1_WORKPLAN.md WP4): a .wav file (PCM) played once, through
// XAudio2 2.9 (xaudio2_9.dll, part of Windows 10 and later), loaded on the first call.
//
// Why not the game's own sound system: it plays the named sounds of its sound library (Sound.act's SoundDataLib,
// data/Sound/*.dat) and interface sounds by index (SH3Sound's "MenuSound"); it has no "play this file" entry that
// sh3.exe could call, so a mod's file would need new code in Sound.act.  A separate player is mixed with the game by
// Windows; ModGame.cpp scales its volume by the game's master and effects volumes.  Positional (3D) sounds come with
// the 3D drawing calls.
//
// sh3.exe only (the host test never plays a sound: its fake adapter records the call).
#include <windows.h>
#include <xaudio2.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include "sh3mod.h"

namespace sh3mod
{
namespace
{
typedef HRESULT (WINAPI *XAudio2CreateFn)(IXAudio2 **out, UINT32 flags, XAUDIO2_PROCESSOR processor);

IXAudio2 *s_xaudio = 0;
IXAudio2MasteringVoice *s_master = 0;
bool s_failed = false;                      // xaudio2_9.dll or the audio device is missing: don't retry

struct Voice {
    IXAudio2SourceVoice *voice;
    std::vector<BYTE> data;                 // the samples, kept until the voice has played them
};
std::vector<Voice *> s_voices;
const size_t kMaxVoices = 32;

bool Start()
{
    if (s_xaudio)
        return true;
    if (s_failed)
        return false;
    s_failed = true;
    HMODULE dll = LoadLibraryA("xaudio2_9.dll");
    XAudio2CreateFn create = dll ? (XAudio2CreateFn)GetProcAddress(dll, "XAudio2Create") : 0;
    if (!create)
        return false;
    IXAudio2 *x = 0;
    if (FAILED(create(&x, 0, XAUDIO2_DEFAULT_PROCESSOR)) || !x)
        return false;
    if (FAILED(x->CreateMasteringVoice(&s_master)) || !s_master) {
        x->Release();
        return false;
    }
    s_xaudio = x;
    s_failed = false;
    return true;
}

// Frees the voices that have played their buffer.
void Reap()
{
    for (size_t i = s_voices.size(); i > 0; i--) {
        Voice *v = s_voices[i - 1];
        XAUDIO2_VOICE_STATE st;
        v->voice->GetState(&st, XAUDIO2_VOICE_NOSAMPLESPLAYED);
        if (st.BuffersQueued == 0) {
            v->voice->DestroyVoice();
            delete v;
            s_voices.erase(s_voices.begin() + (i - 1));
        }
    }
}

// RIFF / WAVE with a PCM "fmt " chunk (WAVE_FORMAT_PCM, or WAVE_FORMAT_EXTENSIBLE with the PCM subformat) and a
// "data" chunk.  False for anything else.
bool ReadWav(const char *path, WAVEFORMATEXTENSIBLE *fmt, std::vector<BYTE> *data)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    std::vector<BYTE> file;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n > 12 && n < 64 * 1024 * 1024) {
        file.resize((size_t)n);
        if (fread(&file[0], 1, (size_t)n, f) != (size_t)n)
            file.clear();
    }
    fclose(f);
    if (file.size() < 12 || memcmp(&file[0], "RIFF", 4) || memcmp(&file[8], "WAVE", 4))
        return false;
    bool haveFmt = false, haveData = false;
    size_t p = 12;
    while (p + 8 <= file.size()) {
        DWORD size = *(DWORD *)&file[p + 4];
        size_t body = p + 8;
        if (size > file.size() - body)
            break;
        if (!memcmp(&file[p], "fmt ", 4) && size >= 16) {
            memset(fmt, 0, sizeof(*fmt));
            memcpy(fmt, &file[body], size < sizeof(*fmt) ? size : sizeof(*fmt));
            haveFmt = true;
        } else if (!memcmp(&file[p], "data", 4)) {
            data->assign(file.begin() + body, file.begin() + body + size);
            haveData = true;
        }
        p = body + size + (size & 1);
    }
    if (!haveFmt || !haveData || data->empty())
        return false;
    WORD tag = fmt->Format.wFormatTag;
    if (tag == WAVE_FORMAT_EXTENSIBLE) {
        static const GUID pcm = { 0x00000001, 0x0000, 0x0010, { 0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71 } };
        if (memcmp(&fmt->SubFormat, &pcm, sizeof(GUID)))
            return false;
    } else if (tag != WAVE_FORMAT_PCM)
        return false;
    else
        fmt->Format.cbSize = 0;
    return fmt->Format.nChannels >= 1 && fmt->Format.nChannels <= 8 && fmt->Format.nBlockAlign != 0;
}
} // namespace

int PlayWav(const char *path, float volume)
{
    if (!Start())
        return SH3MOD_E_UNSUPPORTED;
    Reap();
    if (s_voices.size() >= kMaxVoices)
        return SH3MOD_E_REFUSED;
    WAVEFORMATEXTENSIBLE fmt;
    Voice *v = new Voice;
    v->voice = 0;
    if (!ReadWav(path, &fmt, &v->data)) {
        delete v;
        return SH3MOD_E_INVALID;
    }
    if (FAILED(s_xaudio->CreateSourceVoice(&v->voice, &fmt.Format)) || !v->voice) {
        delete v;
        return SH3MOD_E_INVALID;
    }
    XAUDIO2_BUFFER buf;
    memset(&buf, 0, sizeof(buf));
    buf.AudioBytes = (UINT32)v->data.size();
    buf.pAudioData = &v->data[0];
    buf.Flags = XAUDIO2_END_OF_STREAM;
    v->voice->SetVolume(volume);
    if (FAILED(v->voice->SubmitSourceBuffer(&buf)) || FAILED(v->voice->Start(0))) {
        v->voice->DestroyVoice();
        delete v;
        return SH3MOD_E_INVALID;
    }
    s_voices.push_back(v);
    return SH3MOD_OK;
}
}
