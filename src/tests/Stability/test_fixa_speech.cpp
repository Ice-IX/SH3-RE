// test_fixa_speech.cpp -- KRN-61 ([Stiebler] FixSpeechVoicePrefix, GAMEPLAY_FIXES.md#krn-61): SH3Sound.act's
// CPSnd_SpeechName (SH3Sound/CPSound.cpp, Stiebler's smoke-on-horizon / Fido speech substitution), built with the
// stability fixes on (STAB_ENABLED; this exe has no SH3_StabilityEnabled export, so StabOn() is 1).
//   off (FixSpeechVoicePrefix 0): Stiebler's test, a one-digit voice folder only ("4\WaO_K_Ship_spotted" is
//        replaced, "12\WaO_K_Ship_spotted" is spoken as requested);
//   on  (1): the role and the phrase after the first backslash, so voices 10..100 are replaced too;
//   both: a name shorter than the prefix is not read past its end (no substitution).
// Built and run by run_fixa_native.py.
// LINK: SH3Sound/CPSound.cpp
#include <stdio.h>
#include <string.h>
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CPInterface.h"

extern unsigned char g_cpSndFixRepeat, g_cpSndFixVoice, g_cpSndRepeat;
extern void *g_cpSndLive;
char *CPSnd_SpeechName(char *file);

static int s_failed, s_run;
static CPLiveState s_live;

static void Check(bool ok, const char *what)
{
    s_run++;
    if (!ok) {
        s_failed++;
        printf("FAILED: %s\n", what);
    }
}

// one call with a fresh state: the pending report (1 smoke, 2 fido), the switch; returns the spoken name
static const char *Say(const char *name, int pending, int fixVoice)
{
    static char buf[256];
    memset(&s_live, 0, sizeof s_live);
    if (pending == 1)
        s_live.smokeSpeechPending = 1;
    else if (pending == 2)
        s_live.fidoSpeechPending = 1;
    g_cpSndLive = &s_live;
    g_cpSndFixVoice = (unsigned char)fixVoice;
    g_cpSndFixRepeat = 0;
    g_cpSndRepeat = 0;
    strcpy(buf, name);
    return CPSnd_SpeechName(buf);
}

int main()
{
    // off: Stiebler's one-digit voice prefix
    Check(!strcmp(Say("4\\WaO_K_Ship_spotted", 1, 0), "WaO_K_SmokeHorizon"), "off: voice 4 smoke report replaced");
    Check(s_live.smokeSpeechPending == 0 && g_cpSndRepeat == 1, "off: the report is consumed");
    Check(!strcmp(CPSnd_SpeechName((char *)"4\\WaO_K_Next"), "WaO_K_Repeat"), "off: the next line is WaO_K_Repeat");
    Check(!strcmp(Say("12\\WaO_K_Ship_spotted", 1, 0), "12\\WaO_K_Ship_spotted"),
          "off: voice 12 not replaced (Stiebler's test, KRN-61)");
    Check(s_live.smokeSpeechPending == 1, "off: voice 12 leaves the report pending");
    Check(!strcmp(Say("37\\SoM_K_Depth_charges_in_the_water_sir", 2, 0), "37\\SoM_K_Depth_charges_in_the_water_sir"),
          "off: voice 37 torpedo report not replaced");
    // on: any voice number
    Check(!strcmp(Say("12\\WaO_K_Ship_spotted", 1, 1), "WaO_K_SmokeHorizon"), "on: voice 12 smoke report replaced");
    Check(!strcmp(Say("100\\SoM_K_Depth_charges_in_the_water_sir", 2, 1), "SoM_K_IncomingTorpedo"),
          "on: voice 100 torpedo report replaced");
    Check(!strcmp(Say("4\\WaO_K_Ship_spotted", 1, 1), "WaO_K_SmokeHorizon"), "on: voice 4 still replaced");
    Check(!strcmp(Say("12\\WaO_K_Engine_ahead", 1, 1), "12\\WaO_K_Engine_ahead"), "on: another phrase is kept");
    Check(!strcmp(Say("12\\SoM_K_Ship_spotted", 1, 1), "12\\SoM_K_Ship_spotted"), "on: another role is kept");
    // both: too short for the prefix
    Check(!strcmp(Say("4\\Wa", 1, 0), "4\\Wa"), "off: a short name is kept");
    Check(!strcmp(Say("12\\WaO", 1, 1), "12\\WaO"), "on: a short name is kept");
    Check(!strcmp(Say("", 1, 1), ""), "on: an empty name is kept");
    printf("test_fixa_speech: %d checks, %d failed\n", s_run, s_failed);
    return s_failed ? 1 : 0;
}
