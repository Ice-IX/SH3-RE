// SoundCmd.cpp -- sound command handler: hydrophone, sonar, gramophone and
// alarm sounds.  Reconstructed; addresses refer to the vanilla 1.4b sh3.exe.
#include "StdAfx.h"   // FITTED: /Yu (build.json "pch"): the inline fabs gets its IL at the TU end, so ExecuteCmd, Stop and Execute are end-phase functions as in sh3.exe
#define INOUTCMD_CLASS_NAME_ARG  // (opt-in of SH3Commands.h as KeyCmd.cpp / CameraCmd.cpp: SoundCmdClass takes its name from g_SoundCmdClass; fableL7.  Was `#include <math.h>`, which the precompiled header already holds)
#include "SoundCmd.h"
#include "../../Stability/Stability.h"
STAB_SWITCH(FixCrashDiveAlarm, 1)   // A3-G2-21
bool StabCrashDiveRefused();        // SubCmd.cpp: SubCmd's own test of the order
#line 7
// Referenced by SH3Commands.cpp (g_CmdModules) to link this module.
int g_SoundCmdLink;

// FUNCTION: SH3 0x0051bc10  dynamic initializer
// FUNCTION: SH3 0x0051cf10  atexit destructor
SoundCmdClass g_SoundCmdClass("SoundCmd");  // the name from here: its literal is the last of the object's .rdata (sh3.exe 0x532424), as in every command object

// Runtime class (DECLARE_INOUTCMD_CLASS in SoundCmd.h); its scalar deleting
// destructor is the ICF-folded 0x513a60 (annotated in MisCmd.cpp):
// FUNCTION: SH3 0x005145b0
// SoundCmdClass::GetClassID
// FUNCTION: SH3 0x005145c0
// SoundCmdClass::IsKindOf
// FUNCTION: SH3 0x00514790
// SoundCmdClass::CreateInstance

// Inline members (SoundCmd.h):
// FUNCTION: SH3 0x005145f0
// SoundCmd::IsKindOf
// FUNCTION: SH3 0x00514760
// SoundCmd::`scalar deleting destructor'
// FUNCTION: SH3 0x005147e0
// SoundCmd::Update

// The player's hydrophone (0 when there is no player submarine).
__forceinline CGunTargeting *PlayerHydrophone()
{
    return g_pSubWeapon ? g_pSubWeapon->m_hydrophone : 0;
}
SoundCmd::SoundCmd(sRuntimeInstance **list) : InOutCmd(list) { m_listener = 0; m_hydrophoneOn = true; }   // inlined into CreateInstance; FITTED: defined here it emits the vftable members before Reset, as in sh3.exe
// FUNCTION: SH3 0x00514620
void SoundCmd::Reset()
{
    m_listener = sCamera::camlist->FindSubObjectByID(0, 0x2e3ddbb1, 0);
}

// FUNCTION: SH3 0x00514640
bool SoundCmd::IsStationActive(int station)
{
    STAB_RETV(!g_pSubWeapon, false) sSensorStations *stations = (sSensorStations *)g_pSubWeapon->GetSelectionB();   // UI-26
    if (stations) {
        sSensorStation *s = stations->m_stations[station];
        if (s && s->m_enabled && s->m_targetBearing != s->m_bearing)
            return true;
    }
    return false;
}

// FUNCTION: SH3 0x00514690
void SoundCmd::UpdateHydrophoneSound()
{
    bool on = false;
    if (STAB_SEL(m_listener && m_listener->Message(0xce48e028, 0, 0) == 2, m_listener->Message(0xce48e028, 0, 0) == 2))   // UI-26: no listener object
        on = IsStationActive(0) || IsStationActive(1);
    if (m_hydrophoneOn != on) {
        sVirtual *sound = g_pGame->m_sound;
        if (sound)
            ((sVirtual *)sound->Message(SNDMSG_GET_CHANNEL, 0, 0))->Message(1000, 6, on);
        m_hydrophoneOn = on;
    }
}

// FUNCTION: SH3 0x00514730
void SoundCmd::SonarPing()
{
    if (g_pGame->m_sound)
        ((sVirtual *)g_pGame->m_sound->Message(SNDMSG_GET_CHANNEL, 0, 0))->Message(1000, 0x15, 1);
}

// FUNCTION: SH3 0x005147f0
int SoundCmd::ExecuteCmd(int cmd, float value)
{
    sVirtual *sound = g_pGame->m_sound;
    switch (CMD_ID(cmd)) {
    case CMD_Crash_dive:
        // A3-G2-21 (B, FixCrashDiveAlarm): SubCmd ignores the order when the boat is already below the crash depth
        // (no depth order, no flank speed); the alarm rang all the same.  Fixed: no alarm for an ignored order.
        if (STAB_FIX(FixCrashDiveAlarm) && StabCrashDiveRefused())
            return 0;
        sound->Message(SNDMSG_DIVE_ALARM, 1, 0);
        return 0;
    case CMD_Depth_changing:
        {
            float limit;
            if (g_pOwnContact && g_pOwnContact->m_depthInfo && *g_pOwnContact->m_depthInfo)
                limit = (*g_pOwnContact->m_depthInfo)->m_alarmDepthRate;
            else
                limit = 4.0f;
            if (fabs(value) >= limit) {
                sound->Message(SNDMSG_DIVE_ALARM, 0, 0);
                return 0;
            }
        }
        break;
    case CMD_Activate_hydrophone:
        if (g_pSubWeapon && g_pSubWeapon->m_hydrophone) {
            if (!(char)g_pSubWeapon->m_hydrophone->IsReloaded() && sound)
                sound->Message(SNDMSG_HYDROPHONE_VOLUME, *(unsigned int *)&PlayerHydrophone()->m_volume, 0);
            if (!PlayerHydrophone()->IsActive()) {
                PlayerHydrophone()->SetActive(true);
                return 0;
            }
        }
        break;
    case CMD_Deactivate_hydrophone:
        if (g_pSubWeapon && g_pSubWeapon->m_hydrophone) {
            if (sound)
                sound->Message(SNDMSG_HYDROPHONE_OFF, 0, 0);
            if (PlayerHydrophone()->IsActive()) {
                PlayerHydrophone()->SetActive(false);
                return 0;
            }
        }
        break;
    case CMD_Toggle_hydrophone:
        if (g_pSubWeapon && g_pSubWeapon->m_hydrophone) {
            ExecuteCmd(g_pSubWeapon->m_hydrophone->IsActive() ? CMD_Deactivate_hydrophone : CMD_Activate_hydrophone,
                       value);
            return 0;
        }
        break;
    case CMD_Rotate_hydrophone:
        if (g_pSubWeapon && g_pSubWeapon->m_hydrophone) {
            g_pSubWeapon->m_hydrophone->Order(value);
            return 0;
        }
        break;
    case CMD_Sonar_rotate:
        if (g_pSubWeapon && g_pSubWeapon->m_hydrophone) {
            g_pSubWeapon->m_hydrophone->SetElevate(value);
            return 0;
        }
        break;
    case CMD_Change_hydrophone_volume:
        if (g_pSubWeapon && g_pSubWeapon->m_hydrophone) {
            int dir = value >= 0.0f ? 1 : -1;
            g_pSubWeapon->m_hydrophone->m_volume =
                __max(0.8f, __min(1.0f, dir * 0.01f + g_pSubWeapon->m_hydrophone->m_volume));
            if (!(char)PlayerHydrophone()->IsReloaded() && sound) {
                sound->Message(SNDMSG_HYDROPHONE_VOLUME, *(unsigned int *)&PlayerHydrophone()->m_volume, 0);
                return 0;
            }
        }
        break;
    case CMD_Get_depth_under_sub_keel:
    case CMD_Sonar_ping:
        SonarPing();
        return 0;
    case CMD_Gramophone_toggle:
        if (sound) {
            sound->Message(SNDMSG_GRAMOPHONE_TOGGLE, 0, 0);
            return 0;
        }
        break;
    case CMD_Gramophone_play:
        if (sound) {
            sound->Message(SNDMSG_GRAMOPHONE_PLAY, 0, 0);
            return 0;
        }
        break;
    case CMD_Gramophone_stop:
        if (sound) {
            sound->Message(SNDMSG_GRAMOPHONE_STOP, 0, 0);
            return 0;
        }
        break;
    case CMD_Gramophone_next:
        if (sound) {
            sound->Message(SNDMSG_GRAMOPHONE_NEXT, 0, 0);
            return 0;
        }
        break;
    case CMD_Gramophone_prev:
        if (sound)
            sound->Message(SNDMSG_GRAMOPHONE_PREV, 0, 0);
        break;
    }
    return 0;
}

// FUNCTION: SH3 0x00514cb0
void SoundCmd::Stop()
{
    sController::Stop();
    ExecuteCmd(CMD_Deactivate_hydrophone, 0);
}

// FUNCTION: SH3 0x00514cd0
void SoundCmd::Execute(int cmd, int p1, int p2, int p3)
{
    if (g_pGame->m_sound && !(cmd & CMDF_CREW))
        ExecuteCmd(cmd, *(float *)&p1);
}
