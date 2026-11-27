#define INOUTCMD_CLASS_NAME_ARG  // (opt-in of SH3Commands.h as KeyCmd.cpp / CameraCmd.cpp: MenuCmdClass takes its name from g_MenuCmdClass; fableL7)  MenuCmd.cpp -- menu command handler: opens interface pages and camera views,
// drives the event camera and forwards camera movement commands to the page.
// Reconstructed; addresses refer to the vanilla 1.4b sh3.exe.
#include "MenuCmd.h"
#ifdef STAB_ENABLED                         // stage-2 fixes (Stability/Stability.h)
#include "../../Stability/Stability.h"
#else                                       // the byte-identical build: the original tokens (no include: it takes a $L number)
#define STAB_RET(cond)
#define STAB_RETV(cond, v)
#define STAB_DO(stmt)
#define STAB_ORIG(stmt)         stmt;
#define STAB_SEL(fixed, orig)   orig
#endif
#line 6
// Referenced by SH3Commands.cpp (g_CmdModules) to link this module.
int g_MenuCmdLink;

// FUNCTION: SH3 0x0051bb80  dynamic initializer
// FUNCTION: SH3 0x0051cee0  atexit destructor
MenuCmdClass g_MenuCmdClass("MenuCmd");  // the name from here: its literal is the last of the object's .rdata, behind the header path (sh3.exe 0x5320e4), as in every command object

// Runtime class (DECLARE_INOUTCMD_CLASS in MenuCmd.h):
// FUNCTION: SH3 0x0050fbb0
// MenuCmdClass::GetClassID
// FUNCTION: SH3 0x0050fbc0
// MenuCmdClass::IsKindOf
// FUNCTION: SH3 0x0050fe90
// MenuCmdClass::CreateInstance

// Inline members (MenuCmd.h):
// FUNCTION: SH3 0x0050fc00
// MenuCmd::Update
// FUNCTION: SH3 0x0050fd50
// MenuCmd::IsKindOf
// FUNCTION: SH3 0x005107b0
// MenuCmd::`scalar deleting destructor'
// (Emission order, FITTED: Update and IsKindOf are out of line below; HandleCommand precedes
// OpenPage, which defers it, and the dtor and ctor follow it; both are inlined into ??_G and
// CreateInstance as in sh3.exe.  sh3commands TU_MAP.md, fifth sweep.)
// FUNCTION: SH3 0x00510800
// MenuCmd::Execute

// FUNCTION: SH3 0x0050fbf0
void MenuCmd::Stop()
{
    sController::Stop();
}
void MenuCmd::Update() { g_pMenu->Update(); }   // FITTED (emission order): out of line here, after Stop, as in sh3.exe
// FUNCTION: SH3 0x0050fc10
void MenuCmd::ClosePage()
{
    if (m_page)
        m_page->Close();
    m_page = 0;
    g_MenuInput.ShowSystemCursor(false);
}

// FUNCTION: SH3 0x0050fc40
void MenuCmd::ActivateEventCam()
{
    if (m_eventCam && !m_eventCam->m_active) {
        m_eventCam->m_active = true;
        SendCommand(CMD_Activate_event_cam, m_eventCam->m_unit, 0, 0);
    }
}

// FUNCTION: SH3 0x0050fc80
void MenuCmd::DeactivateEventCam()
{
    if (m_eventCam && m_eventCam->m_active) {
        m_eventCam->m_active = false;
        SendCommand(CMD_Deactivate_event_cam, m_eventCam->m_unit, 0, 0);
    }
}

// FUNCTION: SH3 0x0050fcc0
void MenuCmd::ToggleEventCam()
{
    if (m_eventCam && m_eventCam->m_enabled && !m_eventCam->m_active)
        ActivateEventCam();
    else
        DeactivateEventCam();
}

// FUNCTION: SH3 0x0050fd20
void MenuCmd::CloseEventCam()
{
    if (m_eventCam && m_eventCam->m_view)
        m_eventCam->m_view->Message(-97, 0, 0);
}
bool MenuCmd::IsKindOf(unsigned int classID) { return classID == MenuCmd::CLASS_ID || classID == InOutCmd::CLASS_ID || sController::IsKindOf(classID); }   // FITTED (emission order)
// FUNCTION: SH3 0x0050fd80
void MenuCmd::Reset()
{
    sController::Reset();
    m_curCmd = 0;
    m_prevCmd = 0;
    m_curParam = 0;
    m_prevParam = 0;
    m_page = 0;
    if (!m_interface)
        m_interface = (MenuPage *)(g_pGame ? g_pGame->m_root->FindByID(0x21000000, 0, 0) : 0);
    if (!m_eventCam)
        m_eventCam = (CEventCamPage *)(g_pGame ? g_pGame->m_root->FindByID(0x23000000, 0, 0) : 0);
    if (m_eventCam)
        m_eventCam->m_active = false;
}

// FUNCTION: SH3 0x0050fef0
int MenuCmd::HandleCommand(int cmd, int p1, int p2)
{
    cmd = CMD_ID(cmd);
    switch (cmd) {
    case CMD_Camera_on_next_unit:
    case CMD_Camera_on_prev_unit:
        if (GPS_NO_EXTERNAL_CAMS(GetGameplaySettings()))
            break;
    case CMD_Free_camera:
    case CMD_Interior_fore_camera:
    case CMD_Interior_aft_camera:
    case CMD_Interior_radio_camera:
    case CMD_Conning_tower_camera:
    case CMD_Conning_tower_periscope:
    case CMD_Navigation_2D_map:
    case CMD_Attack_2D_map:
    case CMD_Helmsman_view:
    case CMD_Navigator_view:
    case CMD_Weapons_officer_view:
    case CMD_Hydrophone_view:
    case CMD_Radar_view:
    case CMD_Watch_view:
    case CMD_Captains_bed_view:
    case CMD_Crew_control:
    case CMD_Captain_log:
    case CMD_Mission_order:
    case CMD_Radio_messages:
    case CMD_Command_room_free_camera:
    case CMD_Radio_room_free_camera:
    case CMD_Conning_tower_free_camera:
        if (m_curCmd != cmd) {
            if (m_curCmd) {
                m_prevCmd = m_curCmd;
                m_prevParam = m_curParam;
            }
            OpenPage(GetPageOfCommand(cmd, &p2));
            SendGameMessage(0x3f000000, 0xaaaa1003, 0x400, p2, 0);
            m_curParam = p1;
            m_curCmd = cmd;
            if (m_page)
                m_page->Message(0xaaaa1005, cmd, 0);
        }
    case CMD_Try_deactivate_event_cam:
        DeactivateEventCam();
        break;
    case CMD_Deckgun_camera:
        m_curCmd = 0;
    case CMD_Conning_deck_camera:
    case CMD_Periscope_camera:
    case CMD_Obs_periscope_camera:
    case CMD_UZO_camera:
    case CMD_Binocular_camera:
    case CMD_Flakgun_camera:
    case CMD_A01gun_camera:
    case CMD_A02gun_camera:
        if (!p1)
            break;
        if (m_curCmd != cmd) {
            if (m_curCmd) {
                m_prevCmd = m_curCmd;
                m_prevParam = m_curParam;
            }
            OpenPage(GetPageOfCommand(cmd, &p2));
            SendGameMessage(0x3f000000, 0xaaaa1003, 0x400, p2, 0);
            m_curCmd = cmd;
            m_curParam = 0;
            if (m_page)
                m_page->Message(0xaaaa1005, cmd, 0);
        }
        DeactivateEventCam();
        break;
    case CMD_Activate_event_cam:
        OpenPage(GetPageOfCommand(cmd, &p2));
        SendGameMessage(0x3f000000, 0xaaaa1003, 0x400, 0, 0);
        break;
    case CMD_Deactivate_event_cam:
        {
            int prev = m_curCmd, param = m_curParam;
            m_curParam = 0;
            m_curCmd = 0;
            SendCommand(prev, param, 0, 0);
        }
        return 0;
    case CMD_Final_page:
    case CMD_Net_Final_page:
    case CMD_Net_Spectator_page:
        m_curCmd = 0;
        m_curParam = 0;
        if (STAB_SEL(m_interface && m_interface->IsActive(), m_interface->IsActive()))   // UI-26: no interface page
            m_interface->Close();
        OpenPage(GetPageOfCommand(cmd, &p2));
        if (m_eventCam)
            m_eventCam->m_active = true;
        break;
    case CMD_Focus_on_event_cam:
        ToggleEventCam();
        return 0;
    case CMD_Close_event_cam:
        CloseEventCam();
        return 0;
    case CMD_Recognition_manual:
        if (IsPageActive(0x26000000) || IsPageActive(0x2b000000) || IsPageActive(0x28000000)) {
            CRecognitionManual *manual = (CRecognitionManual *)GetGameObject(0x25000000);
            if (manual)
                manual->m_open = manual->m_open != 1;
        }
        break;
    case CMD_Weapons_mng:
        SendGameMessage(0x3f000000, 0xaaaa1004, 0, 0, 0);
        break;
    case CMD_Cam_zoom_in:
    case CMD_Cam_zoom_out:
    case CMD_Cam_zoom_cycle:
    case CMD_Cam_wheel_zoom:
    case CMD_To_left:
    case CMD_To_right:
    case CMD_To_up:
    case CMD_To_down:
        if (m_page)
            m_page->Message(0xaaaa0022, cmd, p1);
        break;
    case CMD_To_left_fast:
        if (m_page) {
            *(float *)&p1 *= m_fastSpeed;
            m_page->Message(0xaaaa0022, CMD_To_left, p1);
        }
        break;
    case CMD_To_right_fast:
        if (m_page) {
            *(float *)&p1 *= m_fastSpeed;
            m_page->Message(0xaaaa0022, CMD_To_right, p1);
        }
        break;
    case CMD_To_up_fast:
        if (m_page) {
            *(float *)&p1 *= m_fastSpeed;
            m_page->Message(0xaaaa0022, CMD_To_up, p1);
        }
        break;
    case CMD_To_down_fast:
        if (m_page) {
            *(float *)&p1 *= m_fastSpeed;
            m_page->Message(0xaaaa0022, CMD_To_down, p1);
        }
        break;
    case CMD_To_left_slow:
        if (m_page) {
            *(float *)&p1 *= m_slowSpeed;
            m_page->Message(0xaaaa0022, CMD_To_left, p1);
        }
        break;
    case CMD_To_right_slow:
        if (m_page) {
            *(float *)&p1 *= m_slowSpeed;
            m_page->Message(0xaaaa0022, CMD_To_right, p1);
        }
        break;
    case CMD_To_up_slow:
        if (m_page) {
            *(float *)&p1 *= m_slowSpeed;
            m_page->Message(0xaaaa0022, CMD_To_up, p1);
        }
        break;
    case CMD_To_down_slow:
        if (m_page) {
            *(float *)&p1 *= m_slowSpeed;
            m_page->Message(0xaaaa0022, CMD_To_down, p1);
        }
        break;
    case CMD_Pause_game:
        StopTime(!IsTimeStopped(), false);
        break;
    case CMD_Time_compr_increase:
        IncreaseTimeCompression();
        break;
    case CMD_Time_compr_reduce:
        ReduceTimeCompression();
        break;
    case CMD_Time_compr_normal:
        NormalTimeCompression();
        break;
    case CMD_Depth_changing:
        {
            float step;
            if (g_pOwnContact && g_pOwnContact->m_dive && *g_pOwnContact->m_dive)
                step = (*g_pOwnContact->m_dive)->m_maxDepthStep;
            else
                step = 4.0f;
            g_pGame->m_depth->m_mode = *(float *)&p1 >= step ? 1 : 2;
        }
        break;
    case CMD_Man_the_deck_gun:
        g_pGame->ManStation(9, false);
        break;
    case CMD_Man_the_flak_gun:
        g_pGame->ManStation(10, false);
        break;
    case CMD_Man_the_deck_and_flak_guns:
        g_pGame->ManStation(9, true);
        g_pGame->ManStation(10, true);
        break;
    case CMD_Watch_crew:
        g_pGame->ManStation(0, true);
        break;
    case CMD_Maneuver_officer:
        SendGameMessage(0x3f000000, 0xaaaa1002, p2 == 1 ? 0 : -1, p2, 0);
        break;
    case CMD_Navigation_officer:
        SendGameMessage(0x3f000000, 0xaaaa1002, p2 == 1 ? 1 : -1, p2, 0);
        break;
    case CMD_Weapons_officer:
        SendGameMessage(0x3f000000, 0xaaaa1002, p2 == 1 ? 2 : -1, p2, 0);
        break;
    case CMD_Watch_officer:
        SendGameMessage(0x3f000000, 0xaaaa1002, p2 == 1 ? 5 : -1, p2, 0);
        break;
    case CMD_Radio_operator:
        SendGameMessage(0x3f000000, 0xaaaa1002, p2 == 1 ? 3 : -1, p2, 0);
        break;
    case CMD_Sonar_operator:
        SendGameMessage(0x3f000000, 0xaaaa1002, p2 == 1 ? 4 : -1, p2, 0);
        break;
    case CMD_Navigation_map:
    case CMD_Plot_course:
    case CMD_Return_to_course:
    case CMD_Search_pattern_1:
    case CMD_Search_pattern_2:
    case CMD_Search_pattern_3:
        SendCommand(CMD_Navigation_2D_map, 0, 0, 0);
        break;
    case CMD_Rig_for_silent_running:
        if (g_pGame && g_pGame->m_subSystems && g_pGame->m_subSystems->m_playerSub)
            g_pGame->m_subSystems->m_playerSub->m_silentRunning = true;
        SendGameMessage(0x3f000000, 0xaaaa1003, 0x800, 1, 0);
        break;
    case CMD_Secure_from_silent_running:
        if (g_pGame && g_pGame->m_subSystems && g_pGame->m_subSystems->m_playerSub)
            g_pGame->m_subSystems->m_playerSub->m_silentRunning = false;
        SendGameMessage(0x3f000000, 0xaaaa1003, 0x800, 0, 0);
        break;
    case CMD_Go_back_to_prev_cam:
        if (p1 && GetPrevCameraCommand(p1))
            SendCommand(GetPrevCameraCommand(p1), 1, 0, 0);
        else if (m_curCmd && GetPrevCameraCommand(m_curCmd))
            SendCommand(GetPrevCameraCommand(m_curCmd), 1, 0, 0);
        break;
    case CMD_Attack_map:
    case CMD_WP_Solution_on_map:
        SendCommand(CMD_Attack_2D_map, 0, 0, 0);
        break;
    case CMD_Report_weather:
        g_pRadioReports->Report();
        break;
    case CMD_Help:
        SendGameMessage(0x22000000, 0xaaaa0022, 2, 0, 0);
        break;
    case CMD_Toggle_hydrophone_view:
        if (m_curCmd == CMD_Hydrophone_view)
            SendCommand(m_prevCmd, m_prevParam, 0, 0);
        else
            SendCommand(CMD_Hydrophone_view, 0, 0, 0);
        break;
    case CMD_Toggle_radar_view:
        if (m_curCmd == CMD_Radar_view)
            SendCommand(m_prevCmd, m_prevParam, 0, 0);
        else
            SendCommand(CMD_Radar_view, 0, 0, 0);
        break;
    case CMD_Toggle_captain_log:
        if (m_curCmd == CMD_Captain_log)
            SendCommand(m_prevCmd, m_prevParam, 0, 0);
        else
            SendCommand(CMD_Captain_log, 0, 0, 0);
        break;
    case CMD_Toggle_radio_messages:
        if (m_curCmd == CMD_Radio_messages)
            SendCommand(m_prevCmd, m_prevParam, 0, 0);
        else
            SendCommand(CMD_Radio_messages, 0, 0, 0);
        break;
    case CMD_Console:
        {
            // Console handling was removed; the dead local keeps the case
            // (own jump table entry, same target as default).
            int unused = 0;
        }
        break;
    default:
        break;
    }
    BroadcastMenuCommand(0xaaaa0022, cmd);
    return 0;
}

MenuCmd::~MenuCmd() { delete g_pMenu; }   // inlined into ??_GMenuCmd; FITTED (emission order)
MenuCmd::MenuCmd(sRuntimeInstance **list) : InOutCmd(list) { m_page = 0; m_interface = 0; m_eventCam = 0; m_curCmd = 0; m_prevCmd = 0; m_curParam = 0; m_prevParam = 0; m_fastSpeed = 5.0f; m_slowSpeed = 0.2f; }   // inlined into CreateInstance; FITTED (emission order)























// FUNCTION: SH3 0x0050fe00
void MenuCmd::OpenPage(unsigned int id)
{
    ClosePage();
    m_page = (MenuPage *)ShowGamePage(id, true, 0);
}

// FUNCTION: SH3 0x0050fe40
void MenuCmd::LoadConfig(CIniFile *ini)
{
    delete g_pMenu;
    new(__FILE__, __LINE__) CMenu(ini);
}
