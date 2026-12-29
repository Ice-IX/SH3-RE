// CameraCmd.cpp -- camera / view command handler.
// Reconstructed; addresses refer to the vanilla 1.4b sh3.exe.
#include "CameraCmd.h"
#include "../../Stability/Stability.h"
#include "../../Stability/StateDump.h"   // [Debug] CommandLog
#include "../../ModApi/ModHooks.h"             // SH3MOD_TC_CAUSE (5H H2): the game's call without the mod API
// Referenced by SH3Commands.cpp (g_CmdModules) to link this module.
int g_CameraCmdLink;

// FUNCTION: SH3 0x0051bc40  dynamic initializer
// FUNCTION: SH3 0x0051cf20  atexit destructor
CameraCmdClass g_CameraCmdClass;

// CGameInfo::m_bSurfaced (the boat is surfaced); set while the outside views stay on the current view.
// FUNCTION: SH3 0x00514d40
inline bool IsViewLocked()
{
    CGameSim *sim;
    CGameInfo *info;
    if (SH3Commands::s_pSH3Commands
        && (sim = (CGameSim *)SH3Commands::s_pSH3Commands->target) != 0
        && (info = sim->m_gameInfo) != 0)
        return info->m_bSurfaced;
    return false;
}

// Inlined into CameraCmdClass::CreateInstance; the out-of-line copy was dropped by the linker.
CameraCmd::CameraCmd(sRuntimeInstance **list)
    : InOutCmd(list), m_camera(0), m_moveSpeed(5.0f), m_rotSpeed(0.2f), m_slowFactor(0.1f),
      m_lockedView(false), m_noAutoView(false), m_cycleTarget(0), m_lastCamera(-1)
{
}

// FUNCTION: SH3 0x00514da0
void CameraCmd::Reset()
{
    m_camera = sCamera::camlist->FindSubObjectByID(0, 0x2e3ddbb1, 0);
    sController::Reset();
    m_lockedView = false;
    m_noAutoView = false;
    m_cycleTarget = 0;
}

// FUNCTION: SH3 0x00514de0
void CameraCmd::Update()
{
    STAB_RET(!m_camera) int camera = m_camera->Message(CAMMSG_GET_CAMERA, 0, 0);   // UI-26: no camera object (Execute tests it too)
    if (!m_noAutoView && camera != -1 && camera != 0x1a
        && !m_camera->Message(CAMMSG_IS_EXTERNAL, 0, 0)) {
        SH3Commands::PostCommand(CMD_Interior_fore_camera, 0, 0, 0);
    } else {
        switch (camera) {
        case 5: case 6: case 7:
        case 9: case 10: case 11:
        case 17: case 18:
            if (m_lockedView && !IsViewLocked())
                SH3Commands::PostCommand(CMD_Interior_fore_camera, 0, 0, 0);
            m_lockedView = IsViewLocked();
            break;
        default:
            m_lockedView = false;
            break;
        }
        if (m_lastCamera != camera) {
            SH3Commands::PostCommand(camera == 0x16 ? CMD_Activate_hydrophone : CMD_Deactivate_hydrophone, 0, 0, 0);
            SH3Commands::PostCommand(camera == 0x17 ? CMD_Activate_radar : CMD_Deactivate_radar, 0, 0, 0);
            if (camera != -1)
                SH3MOD_TC_CAUSE(1, SH3TC_CAMERA, 0);
        }
    }
    m_lastCamera = camera;
    if (!g_pAimedContact)
        m_camera->Message(CAMMSG_SET_AIMED_OBJECT, 0, 0);
}

// Sends a camera message whose value (raw float bits) is scaled by the current zoom.
// FUNCTION: SH3 0x00514f40
int CameraCmd::SendZoomed(unsigned int msg, unsigned int value, unsigned int p2)
{
    int zoomBits = m_camera->Message(CAMMSG_GET_ZOOM, 0, 0);
    float zoom = *(float *)&zoomBits;
    if (zoom != 0.0f)
        *(float *)&value /= zoom;
    return m_camera->Message(msg, value, p2);
}

// FUNCTION: SH3 0x00514f90
// Whether target is the active camera object or one of its ancestors (the sObject parent chain); beyond: some
// object on the way up to it (or to the root) has render flag 4, the matrix Action does not update.
bool CameraCmd::IsTargetInList(sRefTarget *target, bool *beyond)
{
    if (beyond)
        *beyond = false;
    if (target) {
        for (sObject *t = (sObject *)m_camera->Message(CAMMSG_GET_ACTIVE, 0, 0); t; t = t->parent) {
            if (t == target)
                return true;
            if (beyond)
                *beyond = *beyond || (t->renderFlags & 4);
        }
    }
    return false;
}

// Functions generated from CameraCmd.h (inline class members / DECLARE_INOUTCMD_CLASS):
// FUNCTION: SH3 0x00514d00
 // CameraCmdClass::GetClassID()
// FUNCTION: SH3 0x00514d10
 // CameraCmdClass::IsKindOf()
// FUNCTION: SH3 0x005150c0
 // CameraCmdClass::CreateInstance()
// FUNCTION: SH3 0x00514d70
 // CameraCmd::IsKindOf()
// FUNCTION: SH3 0x00515000
// CameraCmd::`scalar deleting destructor'

// FUNCTION: SH3 0x00515030
// CameraCmd::SelectTarget (inline in CameraCmd.h)

// SelectTarget (CameraCmd.h) reaches FindTaggedObject through this inline.
inline sObject *CamFindTaggedObject(sObject *obj, int id)
{
    return FindTaggedObject(obj, id);
}

// The camera command switch (CMD_Free_camera..CMD_View_to_heading; byte table + jump table).
// Target lock (0x4b4f20/0x4b47a0/0x4b4f70 on sCamera::camlist), zoom (m_slowFactor) and
// look/move/strafe/rotate (SendZoomed; *_fast x m_moveSpeed, *_slow x m_rotSpeed), the station
// views (CAMMSG_SET_TARGET with the FindTaggedObject station or SelectTarget), event/final/
// remote/museum cameras, unit cycling, and View_to_heading / Heading_to_view (crew Set_course).
// p1: a float for the look commands; for the station views a target or 1 (flag off, Conning_deck: none).
// FUNCTION: SH3 0x00515130
int CameraCmd::DoCommand(int cmd, intptr_t p1)
{
    CGameSim *sim = (CGameSim *)SH3Commands::s_pSH3Commands->target;
    sActivateParams msg;
    msg.type = -1;
    msg.target = 0;
    msg.m_unused_a = false;
    msg.m_unused_9 = false;
    bool next = false;              // CycleTarget's `backwards` argument (set by Camera_on_next_unit)
    unsigned int fast = 0;          // SendZoomed p2 of the move / strafe commands
    float angles[3];
    switch (CMD_ID(cmd)) {
    case CMD_Lock_target:
        LockTargetInView(sCamera::camlist, true);
        break;
    case CMD_Unlock_target:
        LockTargetInView(sCamera::camlist, false);
        break;
    case CMD_Toggle_lock_target:
        LockTargetInView(sCamera::camlist, !IsTargetLocked());
        break;
    case CMD_Lock_guns_target:
        if (m_lastCamera == 6)
            FireGunsInView(sCamera::camlist);
        break;
    case CMD_Cam_wheel_zoom:
        m_camera->Message(CAMMSG_ZOOM_STEP, *(float *)&p1 > 0.0f ? 1 : 0, 0);
        break;
    case CMD_Cam_zoom_cycle:
        m_camera->Message(CAMMSG_ZOOM_STEP, 1, 1);
        break;
    case CMD_Cam_zoom_in:
        *(float *)&p1 *= m_slowFactor;
        m_camera->Message(CAMMSG_ZOOM_IN, p1, 0);
        break;
    case CMD_Cam_zoom_out:
        *(float *)&p1 *= m_slowFactor;
        m_camera->Message(CAMMSG_ZOOM_OUT, p1, 0);
        break;
    case CMD_Cam_tight_toggle:
        m_camera->Message(CAMMSG_TIGHT_TOGGLE, 0, 0);
        break;
    case CMD_To_left:
        SendZoomed(CAMMSG_TURN_LEFT, p1, 0);
        break;
    case CMD_To_right:
        SendZoomed(CAMMSG_TURN_RIGHT, p1, 0);
        break;
    case CMD_To_up:
        SendZoomed(CAMMSG_TURN_UP, p1, 0);
        break;
    case CMD_To_down:
        SendZoomed(CAMMSG_TURN_DOWN, p1, 0);
        break;
    case CMD_To_left_fast:
        *(float *)&p1 *= m_moveSpeed;
        SendZoomed(CAMMSG_TURN_LEFT, p1, 0);
        break;
    case CMD_To_right_fast:
        *(float *)&p1 *= m_moveSpeed;
        SendZoomed(CAMMSG_TURN_RIGHT, p1, 0);
        break;
    case CMD_To_up_fast:
        *(float *)&p1 *= m_moveSpeed;
        SendZoomed(CAMMSG_TURN_UP, p1, 0);
        break;
    case CMD_To_down_fast:
        *(float *)&p1 *= m_moveSpeed;
        SendZoomed(CAMMSG_TURN_DOWN, p1, 0);
        break;
    case CMD_To_left_slow:
        *(float *)&p1 *= m_rotSpeed;
        SendZoomed(CAMMSG_TURN_LEFT, p1, 0);
        break;
    case CMD_To_right_slow:
        *(float *)&p1 *= m_rotSpeed;
        SendZoomed(CAMMSG_TURN_RIGHT, p1, 0);
        break;
    case CMD_To_up_slow:
        *(float *)&p1 *= m_rotSpeed;
        SendZoomed(CAMMSG_TURN_UP, p1, 0);
        break;
    case CMD_To_down_slow:
        *(float *)&p1 *= m_rotSpeed;
        SendZoomed(CAMMSG_TURN_DOWN, p1, 0);
        break;
    case CMD_Move_forward_fast:
        fast = 1;
    case CMD_Move_forward:
        SendZoomed(CAMMSG_MOVE_FORWARD, p1, fast);
        break;
    case CMD_Move_backward_fast:
        fast = 1;
    case CMD_Move_backward:
        SendZoomed(CAMMSG_MOVE_BACKWARD, p1, fast);
        break;
    case CMD_Strafe_left_fast:
        fast = 1;
    case CMD_Strafe_left:
        SendZoomed(CAMMSG_STRAFE_LEFT, p1, fast);
        break;
    case CMD_Strafe_right_fast:
        fast = 1;
    case CMD_Strafe_right:
        SendZoomed(CAMMSG_STRAFE_RIGHT, p1, fast);
        break;
    case CMD_Strafe_up_fast:
        fast = 1;
    case CMD_Strafe_up:
        SendZoomed(CAMMSG_STRAFE_UP, p1, fast);
        break;
    case CMD_Strafe_down_fast:
        fast = 1;
    case CMD_Strafe_down:
        SendZoomed(CAMMSG_STRAFE_DOWN, p1, fast);
        break;
    case CMD_Rot_left:
        SendZoomed(CAMMSG_ROT_LEFT, p1, 0);
        break;
    case CMD_Rot_right:
        SendZoomed(CAMMSG_ROT_RIGHT, p1, 0);
        break;
    case CMD_Rot_up:
        SendZoomed(CAMMSG_ROT_UP, p1, 0);
        break;
    case CMD_Rot_down:
        SendZoomed(CAMMSG_ROT_DOWN, p1, 0);
        break;
    case CMD_Free_camera:
    case CMD_Replay_camera:
    case CMD_Net_Spectator_page:
        m_camera->Message(CAMMSG_LEAVE_VIEW, 0, 0);
        msg.Set(1, (sRefTarget *)sim->m_loader->root, true);
        m_camera->Message(CAMMSG_SET_TARGET, (uintptr_t)&msg, 0);
        break;
    case CMD_Command_room_free_camera:
        msg.Set(0, sim->m_controlRoom, p1 != 1);
        m_camera->Message(CAMMSG_SET_TARGET, (uintptr_t)&msg, 0);
        break;
    case CMD_Interior_fore_camera:
        msg.Set(3, FindTaggedObject(sim->m_controlRoom, 3), p1 != 1);
        m_camera->Message(CAMMSG_SET_TARGET, (uintptr_t)&msg, 0);
        break;
    case CMD_Interior_aft_camera:
        msg.Set(4, FindTaggedObject(sim->m_controlRoom, 4), p1 != 1);
        m_camera->Message(CAMMSG_SET_TARGET, (uintptr_t)&msg, 0);
        break;
    case CMD_Interior_radio_camera:
        msg.Set(8, FindTaggedObject(sim->m_radioRoom, 8), p1 != 1);
        m_camera->Message(CAMMSG_SET_TARGET, (uintptr_t)&msg, 0);
        break;
    case CMD_Helmsman_view:
        msg.Set(0x15, FindTaggedObject(sim->m_controlRoom, 0x15), p1 != 1);
        m_camera->Message(CAMMSG_SET_TARGET, (uintptr_t)&msg, 0);
        break;
    case CMD_Navigator_view:
        msg.Set(0xc, FindTaggedObject(sim->m_controlRoom, 0xc), p1 != 1);
        m_camera->Message(CAMMSG_SET_TARGET, (uintptr_t)&msg, 0);
        break;
    case CMD_Weapons_officer_view:
        msg.Set(0xd, FindTaggedObject(sim->m_controlRoom, 0xd), p1 != 1);
        m_camera->Message(CAMMSG_SET_TARGET, (uintptr_t)&msg, 0);
        break;
    case CMD_Hydrophone_view:
        msg.Set(0x16, FindTaggedObject(sim->m_radioRoom, 0x16), p1 != 1);
        m_camera->Message(CAMMSG_SET_TARGET, (uintptr_t)&msg, 0);
        break;
    case CMD_Radar_view:
        msg.Set(0x17, FindTaggedObject(sim->m_radioRoom, 0x17), p1 != 1);
        m_camera->Message(CAMMSG_SET_TARGET, (uintptr_t)&msg, 0);
        break;
    case CMD_Captains_bed_view:
        msg.Set(0x18, FindTaggedObject(sim->m_radioRoom, 0x18), p1 != 1);
        m_camera->Message(CAMMSG_SET_TARGET, (uintptr_t)&msg, 0);
        break;
    case CMD_Conning_tower_camera:
        msg.Set(0xf, FindTaggedObject(sim->m_conningTower, 0xf), p1 != 1);
        m_camera->Message(CAMMSG_SET_TARGET, (uintptr_t)&msg, 0);
        break;
    case CMD_Conning_tower_periscope:
        msg.Set(0x10, FindTaggedObject(sim->m_conningTower, 0x10), p1 != 1);
        m_camera->Message(CAMMSG_SET_TARGET, (uintptr_t)&msg, 0);
        break;
    case CMD_Conning_deck_camera:
        if (p1 == 1)
            p1 = 0;
        SelectTarget(CMD_Conning_deck_camera, (sRefTarget *)p1, 5, sim->m_player, IsViewLocked(), false);
        break;
    case CMD_Periscope_camera:
        if (SelectTarget(CMD_Periscope_camera, (sRefTarget *)p1, 2, sim->m_player, true, false))
            m_camera->Message(CAMMSG_SET_AIMED_OBJECT, (uintptr_t)GetSelectedTargetObject(), 0);
        break;
    case CMD_Obs_periscope_camera:
        SelectTarget(CMD_Obs_periscope_camera, (sRefTarget *)p1, 0x1b, sim->m_player, true, false);
        break;
    case CMD_Binocular_camera:
        SelectTarget(CMD_Binocular_camera, (sRefTarget *)p1, 6, sim->m_player, IsViewLocked(), false);
        break;
    case CMD_UZO_camera:
        if (SelectTarget(CMD_UZO_camera, (sRefTarget *)p1, 0x12, sim->m_player, IsViewLocked(), false))
            m_camera->Message(CAMMSG_SET_AIMED_OBJECT, (uintptr_t)GetSelectedTargetObject(), 0);
        break;
    case CMD_Deckgun_camera:
        SelectTarget(CMD_Deckgun_camera, (sRefTarget *)p1, 7, sim->m_player, IsViewLocked(), true);
        break;
    case CMD_Flakgun_camera:
        SelectTarget(CMD_Flakgun_camera, (sRefTarget *)p1, 9, sim->m_player, IsViewLocked(), true);
        break;
    case CMD_A01gun_camera:
        SelectTarget(CMD_A01gun_camera, (sRefTarget *)p1, 0xa, sim->m_player, IsViewLocked(), true);
        break;
    case CMD_A02gun_camera:
        SelectTarget(CMD_A02gun_camera, (sRefTarget *)p1, 0xb, sim->m_player, IsViewLocked(), true);
        break;
    case CMD_Final_page:
    case CMD_Net_Final_page:
        msg.Set(-1, utl::FindSubObjectByName(sim, "EventCamera"), true);
        m_camera->Message(CAMMSG_SET_TARGET, (uintptr_t)&msg, 0);
        break;
    case CMD_Activate_event_cam:
        m_noAutoView = true;
        msg.Set(-1, (sRefTarget *)p1, true);
        m_camera->Message(CAMMSG_SET_TARGET, (uintptr_t)&msg, 0);
        break;
    case CMD_Deactivate_event_cam:
        m_noAutoView = false;
        break;
    case CMD_Navigation_2D_map:
    case CMD_Attack_2D_map:
    case CMD_Crew_control:
    case CMD_Captain_log:
    case CMD_Mission_order:
    case CMD_Radio_messages:
        m_camera->Message(CAMMSG_LEAVE_VIEW, 0, 0);
        break;
    case CMD_Camera_on_next_unit:
        next = true;
    case CMD_Camera_on_prev_unit:
        if (m_camera->Message(CAMMSG_GET_CAMERA, 0, 0) != 0xe)
            m_cycleTarget = 0;
        if (!GPS_NO_EXTERNAL_CAMS(GetGameplaySettings())) {
            m_cycleTarget = (intptr_t)g_pSubWeapon->CycleTarget((void *)m_cycleTarget, next);
            msg.Set(0xe, (sRefTarget *)m_cycleTarget, true);
            m_camera->Message(CAMMSG_SET_TARGET, (uintptr_t)&msg, 0);
        }
        break;
    case CMD_Museum_camera:
        msg.Set(0x1a, (sRefTarget *)p1, true);
        m_camera->Message(CAMMSG_SET_TARGET, (uintptr_t)&msg, 0);
        break;
    case CMD_Remote_camera:
        if (g_pGame && g_pGame->m_multiplayer && g_pGame->m_multiplayer->Message(0, 0, 0)) {
            msg.Set(-1, (sRefTarget *)g_pGame->m_multiplayer->Message(0, 0, 0), true);
            m_camera->Message(CAMMSG_SET_TARGET, (uintptr_t)&msg, 0);
        }
        break;
    case CMD_User_free_camera:
        if (!GPS_NO_EXTERNAL_CAMS(GetGameplaySettings()))
            SendCommand(CMD_Free_camera, 0, 0, 0);
        break;
    case CMD_View_to_heading: {
        bool beyond;
        if (IsTargetInList(sim->m_player, &beyond) && !beyond)
            m_camera->Message(CAMMSG_VIEW_TO_HEADING, 0, 0);
        break;
    }
    case CMD_Heading_to_view: {
        sRefTarget *own = sim->m_player;
        if (own) {
            for (sObject *t = (sObject *)m_camera->Message(CAMMSG_GET_ACTIVE, 0, 0); t; t = t->parent) {
                if (t == own) {
                    sCamera::camlist->world.ToRadAngles(angles, (AxisMode)4);
                    float course = -CONTACT_HEADING(g_pOwnContact) - angles[1] * 57.295784f;   // degrees
                    SendCommand(CMD_Set_course | CMDF_CREW, *(int *)&course, 0, 0);
                    break;
                }
            }
        }
        break;
    }
    }
    return 0;
}

// FUNCTION: SH3 0x00515e40
void CameraCmd::Execute(int cmd, intptr_t p1, intptr_t, intptr_t)
{
    if (CmdLogOn())
        CmdLog("camera cmd=%08x p=%x camera=%p kind=%d", cmd, p1, m_camera, m_camera ? m_camera->Message(CAMMSG_GET_CAMERA, 0, 0) : -1);
    if (m_camera && !(cmd & CMDF_CREW))
        DoCommand(cmd, p1);
}
