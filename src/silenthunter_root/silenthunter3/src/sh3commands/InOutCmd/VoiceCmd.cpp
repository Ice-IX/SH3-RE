#define INOUTCMD_CLASS_NAME_ARG  // (opt-in of SH3Commands.h as KeyCmd.cpp / CameraCmd.cpp: VoiceCmdClass takes its name from g_VoiceCmdClass; fableL7)  VoiceCmd.cpp -- voice command handler: VoiceCommand.dll recognizes the
// phrases below and posts the matching commands.
// Reconstructed; addresses refer to the vanilla 1.4b sh3.exe.
#include "VoiceCmd.h"

// Referenced by SH3Commands.cpp (g_CmdModules) to link this module.
int g_VoiceCmdLink;

static HMODULE s_hVoiceDll;
static CreateObjectImpFn s_pfnCreateObject;

// FUNCTION: SH3 0x0051bc70  dynamic initializer
// FUNCTION: SH3 0x0051cf30  atexit destructor
VoiceCmdClass g_VoiceCmdClass("VoiceCmd");  // the name from here: its literal is the last of the object's .rdata (sh3.exe 0x5329dc), as in every command object

struct VoicePhrase
{
    int         cmd;
    const char *phrase;   // '?' / '+' mark optional / emphasized words for the recognizer
};

static VoicePhrase s_voicePhrases[] = {
    { CMD_User_free_camera, "Free view" },
    { CMD_Interior_fore_camera, "Helm view" },
    { CMD_Interior_aft_camera, "Aft view" },
    { CMD_Interior_radio_camera, "Radio room" },
    { CMD_Conning_tower_camera, "Conning tower" },
    { CMD_Conning_tower_periscope, "Attack periscope" },
    { CMD_Conning_deck_camera, "Conning deck" },
    { CMD_Periscope_camera, "Periscope view" },
    { CMD_Binocular_camera, "Binoculars" },
    { CMD_UZO_camera, "UZO" },
    { CMD_Deckgun_camera, "Gundeck" },
    { CMD_Flakgun_camera, "Main flak" },
    { CMD_A01gun_camera, "Port machinegun" },
    { CMD_A02gun_camera, "Starboard machinegun" },
    { CMD_Focus_on_event_cam, "Toggle event" },
    { CMD_Attack_2D_map, "Attack map" },
    { CMD_Navigation_2D_map, "Plot map" },
    { CMD_Crew_control, "Crew status" },
    { CMD_Captain_log, "Captains log" },
    { CMD_Mission_order, "Mission orders" },
    { CMD_Radio_messages, "Radio messages" },
    { CMD_Recognition_manual, "Recognition manual" },
    { CMD_Gramophone_play, "Gramophone" },
    { CMD_Lock_target, "Lock on target" },
    { CMD_Unlock_target, "Unlock target" },
    { CMD_Cam_zoom_cycle, "Change zoom" },
    { CMD_Help, "Help" },
    { CMD_Pause_game, "Pause" },
    { CMD_Ahead_slow | CMDF_VOICE | CMDF_CREW, "?All ahead slow" },
    { CMD_Ahead_one_third | CMDF_VOICE | CMDF_CREW, "?All ahead one third" },
    { CMD_Ahead_standard | CMDF_VOICE | CMDF_CREW, "?All ahead standard" },
    { CMD_Ahead_full | CMDF_VOICE | CMDF_CREW, "?All ahead full" },
    { CMD_Ahead_flank | CMDF_VOICE | CMDF_CREW, "?All ahead flank" },
    { CMD_Back_slow | CMDF_VOICE | CMDF_CREW, "?All back slow" },
    { CMD_Back_standard | CMDF_VOICE | CMDF_CREW, "?All back standard" },
    { CMD_Back_full | CMDF_VOICE | CMDF_CREW, "?All back full" },
    { CMD_Back_emergency | CMDF_VOICE | CMDF_CREW, "?All back emergency" },
    { CMD_All_stop | CMDF_VOICE | CMDF_CREW, "All ?engines stop" },
    { CMD_Rudder_hard_to_port | CMDF_VOICE | CMDF_CREW, "Rudder hard to port" },
    { CMD_Rudder_hard_to_starboard | CMDF_VOICE | CMDF_CREW, "Rudder hard to starboard" },
    { CMD_Rudder_amidship | CMDF_VOICE | CMDF_CREW, "Rudder amidships" },
    { CMD_Surface | CMDF_VOICE | CMDF_CREW, "Surface the boat" },
    { CMD_Periscope_depth | CMDF_VOICE | CMDF_CREW, "?Set periscope depth" },
    { CMD_Snorkel_depth | CMDF_VOICE | CMDF_CREW, "?Set snorkel depth" },
    { CMD_Maintain_current_depth | CMDF_VOICE | CMDF_CREW, "Maintain current depth" },
    { CMD_Dive | CMDF_VOICE | CMDF_CREW, "+Dive" },
    { CMD_Emergency_surface | CMDF_VOICE | CMDF_CREW, "Emergency surface" },
    { CMD_Emergency_surface | CMDF_VOICE | CMDF_CREW, "Blow ballast" },
    { CMD_Crash_dive | CMDF_VOICE | CMDF_CREW, "Crash dive" },
    { CMD_Crash_dive | CMDF_VOICE | CMDF_CREW, "Dive dive dive" },
    { CMD_Rise_whole_periscope | CMDF_VOICE | CMDF_CREW, "Up periscope" },
    { CMD_Lower_whole_periscope | CMDF_VOICE | CMDF_CREW, "Down periscope" },
    { CMD_Open_torpedo_tube | CMDF_VOICE | CMDF_CREW, "Open torpedo tube" },
    { CMD_Close_torpedo_tube | CMDF_VOICE | CMDF_CREW, "Close torpedo tube" },
    { CMD_Select_tube_1 | CMDF_VOICE | CMDF_CREW, "Prepare tube one" },
    { CMD_Select_tube_2 | CMDF_VOICE | CMDF_CREW, "Prepare tube two" },
    { CMD_Select_tube_3 | CMDF_VOICE | CMDF_CREW, "Prepare tube three" },
    { CMD_Select_tube_4 | CMDF_VOICE | CMDF_CREW, "Prepare tube four" },
    { CMD_Select_tube_5 | CMDF_VOICE | CMDF_CREW, "Prepare tube five" },
    { CMD_Select_tube_6 | CMDF_VOICE | CMDF_CREW, "Prepare tube six" },
    { CMD_Fire_torpedo | CMDF_VOICE, "Fire torpedo" },
    { CMD_Fire_gun | CMDF_VOICE, "Fire gun" },
};

#define NB_VOICE_PHRASES ((int)(sizeof(s_voicePhrases) / sizeof(s_voicePhrases[0])))

// Inlined into the scalar deleting destructor.
VoiceCmd::~VoiceCmd()
{
    if (m_voice)
        delete m_voice;
    m_voice = 0;
    if (s_hVoiceDll)
        FreeLibrary(s_hVoiceDll);
}

// Runtime class (DECLARE_INOUTCMD_CLASS in VoiceCmd.h):
// FUNCTION: SH3 0x00515e60
 // VoiceCmdClass::GetClassID()
// FUNCTION: SH3 0x00515e70
 // VoiceCmdClass::IsKindOf()
// FUNCTION: SH3 0x00516060
 // VoiceCmdClass::CreateInstance()
// FUNCTION: SH3 0x00516030
 // VoiceCmd::IsKindOf()
// FUNCTION: SH3 0x005160b0
// VoiceCmd::`scalar deleting destructor'

// FUNCTION: SH3 0x00515ea0
void VoiceCmd::Reset()
{
    sController::Reset();
    m_enabled = g_MainCfg.GetPrivateProfileYesNo("SETTINGS", "VoiceCommand", false);
    if (m_voice)
        m_voice->Enable(false);
}

// FUNCTION: SH3 0x00515ee0
void VoiceCmd::Stop()
{
    sController::Stop();
    if (m_voice)
        m_voice->Enable(false);
}

// Push-to-talk: the recognizer listens while numpad 0 is held.
// FUNCTION: SH3 0x00515f00
void VoiceCmd::Update()
{
    if (m_voice && m_enabled) {
        sInput *input = sInput::Input;
        float delta = input->keys[VK_NUMPAD0] - input->prevKeys[VK_NUMPAD0];
        if (delta < 0.0f)
            m_voice->Enable(false);
        if (delta > 0.0f)
            m_voice->Enable(true);
        if (m_voice)
            m_voice->Process();
    }
}

// FUNCTION: SH3 0x00515f70
void VoiceCmd::OnVoiceCommand(int cmd)
{
    SH3Commands::PostCommand(cmd, 0, 0, 0);
}

// FUNCTION: SH3 0x00515f90
void VoiceCmd::Init()
{
    s_hVoiceDll = LoadLibraryA("VoiceCommand.dll");
    if (s_hVoiceDll)
        s_pfnCreateObject = (CreateObjectImpFn)GetProcAddress(s_hVoiceDll, "CreateObjectImp");
    if (g_MainCfg.GetPrivateProfileYesNo("SETTINGS", "VoiceCommand", false)) {
        m_voice = s_pfnCreateObject ? s_pfnCreateObject(1001) : 0;
        if (m_voice) {
            m_voice->SetSink(this);
            for (int i = 0; i < NB_VOICE_PHRASES; i++)
                m_voice->AddCommand(s_voicePhrases[i].cmd, s_voicePhrases[i].phrase);
            m_voice->Start();
        }
    } else {
        m_voice = 0;
    }
}

// Inlined into CreateInstance; the standalone copy is an unreferenced COMDAT (dropped by
// /OPT:REF).  FITTED (emission order, code unchanged): defined here, after Init, it is the
// first compiled user of VoiceCmd's vftable, so IsKindOf follows Init; ~VoiceCmd above (the
// first user of the implicit ~InOutCmd) is deferred behind CreateInstance, and ??_GVoiceCmd,
// which waits for it, comes last, as in sh3.exe.  Needs IVoiceCommandSink's inline ctor
// (VoiceCmd_decls.h): an implicit one would be generated after this ctor and defer it.
VoiceCmd::VoiceCmd(sRuntimeInstance **list) : InOutCmd(list)
{
    Init();
    m_enabled = false;
}
