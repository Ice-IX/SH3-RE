// CPSound.cpp -- community-patch features of SH3Sound.act (docs/community-patches/N4.md; the interface:
// ../CommunityPatches/CPInterface.h, docs/community-patches/NATIVE_DLLS.md).
//
// stiebler.smoke_on_horizon_speech and stiebler.fido_incoming_torpedo_speech (GWX's SH3Sound.act cave
// 0x1000a218 at SdSpeechCtl::Speak +0x9a, data 0x1000a300): when the exe has flagged a report
// (CPLiveState::smokeSpeechPending, GWX byte 0x63f002; fidoSpeechPending, 0x63f08a), the watch officer's
// "Ship_spotted" line becomes WaO_K_SmokeHorizon, the sonar man's "Depth_charges_in_the_water_sir" line
// SoM_K_IncomingTorpedo, and the line spoken after a substitution becomes "WaO_K_Repeat" (a file GWX does not
// ship, so that line is silent: Stiebler's behaviour, kept unless [Stiebler] FixSpeechRepeat is on, which plays
// that line as requested).  The exe sets the flags only with [Stiebler] SmokeOnHorizon / AirTorpedoFido on.
// The hook is in SdSpeechCtl.cpp (SH3SOUND_CP).
#include <string.h>
#include "../CommunityPatches/CPInterface.h"
#include "../Stability/Stability.h"

// The live state when the exe provides the interface and one of the two speech features is on, else 0 (the
// original).  Set once when the plugin loads (the .act plugins load after the exe's start-up).
// g_cpSndFixRepeat: [Stiebler] FixSpeechRepeat (user decision 2026-11-26), set by the same initialiser.
// g_cpSndFixVoice: [Stiebler] FixSpeechVoicePrefix (KRN-61), likewise.
unsigned char g_cpSndFixRepeat = 0;
unsigned char g_cpSndFixVoice = 0;
static void *CPSnd_Init()
{
    const CPInterface *cp = CPFindInterface();
    if (cp && (cp->options->smokeOnHorizonSpeech || cp->options->fidoSpeech)) {
        g_cpSndFixRepeat = cp->options->fixSpeechRepeat ? 1 : 0;
        g_cpSndFixVoice = cp->options->fixSpeechVoicePrefix ? 1 : 0;
        return cp->live;
    }
    return 0;
}
void *g_cpSndLive = CPSnd_Init();

// Stiebler's byte "R" (0x1000a322 in GWX's .text): 1 = the next spoken line is replaced by "WaO_K_Repeat".
unsigned char g_cpSndRepeat = 0;

// The name Speak plays for `file` ("<voice>\" + a 6-character role prefix + the phrase, e.g.
// "4\WaO_K_Ship_spotted").  The role letter (K / P / S) is not tested, as in the cave.  While a smoke report
// is pending the torpedo report is not looked at.
// KRN-61: Stiebler's test assumes a one-digit voice folder (role at file[2], phrase at file + 8), so voices
// 10..100 (LipsSync::Say's itoa(variant) + "\") never match.  [Stiebler] FixSpeechVoicePrefix: the role and
// the phrase are taken after the first backslash.  In both settings (with the stability fixes on) a name
// shorter than the prefix is not read past its end.
__declspec(noinline) char *CPSnd_SpeechName(char *file)
{
    CPLiveState *live = (CPLiveState *)g_cpSndLive;
    const char *role = file + 2;            // the original: "<digit>\" in front of the role
    if (g_cpSndFixVoice && StabOn()) {
        const char *bs = file;              // the first backslash (a loop: strchr is not among the plugin's imports)
        while (*bs && *bs != '\\')
            bs++;
        if (*bs)
            role = bs + 1;
    }
    if (StabOn() && strlen(file) < (size_t)(role - file) + 6)
        role = 0;                           // too short for a role prefix: no substitution (and no over-read)
    if (g_cpSndRepeat) {
        g_cpSndRepeat = 0;
        if (g_cpSndFixRepeat)
            return file;            // FixSpeechRepeat: the line after a substitution is spoken as requested
        return "WaO_K_Repeat";
    }
    if (live->smokeSpeechPending == 1) {
        if (role && role[0] == 'W' && strcmp(role + 6, "Ship_spotted") == 0) {
            live->smokeSpeechPending = 0;
            g_cpSndRepeat++;
            return "WaO_K_SmokeHorizon";
        }
    } else if (live->fidoSpeechPending == 1) {
        if (role && role[0] == 'S' && strcmp(role + 6, "Depth_charges_in_the_water_sir") == 0) {
            live->fidoSpeechPending = 0;
            g_cpSndRepeat++;
            return "SoM_K_IncomingTorpedo";
        }
    }
    return file;
}
