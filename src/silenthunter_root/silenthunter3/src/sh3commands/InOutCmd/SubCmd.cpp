// SubCmd.cpp -- submarine command handler (engine orders, depth, weapons,
// crew reports).  Reconstructed; addresses refer to the vanilla 1.4b sh3.exe.
#include <stdio.h>
#include <math.h>
#include "SubCmd.h"
extern const float g_sc5320ec = 0.0f; extern const float g_sc5320f0 = 20.0f; extern const float g_sc5320f4 = 0.78f; static const float s_fMaxFloor = 25.0f; extern const float g_sc5320fc = 5.0f; extern const float g_sc532100 = -1e10f;   // .rdata 0x5320ec-0x532104: s_fMaxFloor 0x5320f8 is read by ExecuteCmd (0x512a7c); no code reads the other five (names unknown)
int g_SubCmdLink;

// FUNCTION: SH3 0x0051bbb0
// dynamic initializer of g_SubCmdClass (.text$yc, compiler-generated `_$E1`)
// FUNCTION: SH3 0x0051cef0
// its atexit destructor (.text$yd, compiler-generated `_$E2`)
SubCmdClass g_SubCmdClass;

inline CGameSim *GetGame()
{
    return SH3Commands::s_pSH3Commands ? (CGameSim *)SH3Commands::s_pSH3Commands->target : 0;
}

inline CSubmarine *GetOwnSubmarine()      // the own boat's platform data (Data/Submarine/<class>.cfg)
{
    return g_pOwnContact && g_pOwnContact->m_pInfo ? (CSubmarine *)g_pOwnContact->m_pInfo->m_pPlatform : 0;
}

inline CSonarStation *GetTargetHolder()
{
    return g_pSubWeapon ? g_pSubWeapon->m_pSonarStation : 0;
}

inline float RandRange(float lo, float hi)
{
    if (lo >= hi)
        return hi;
    return (float)((Random32() * 2.3283064365386963e-10) * (hi - lo) + lo);
}

#include "../../Kernel/FastMath.h"   // FastSqrt

// FUNCTION: SH3 0x00510820
/* SubCmdClass::GetClassID() (DECLARE_INOUTCMD_CLASS in SubCmd.h) */

// FUNCTION: SH3 0x00510830
/* SubCmdClass::IsKindOf() (DECLARE_INOUTCMD_CLASS in SubCmd.h) */

// Map coordinates (sum of two positions, x10) wrapped around the globe.
// Returns 8/4 (east/west wrap) | 1/2 (north/south wrap).
// FUNCTION: SH3 0x00510860
int WrapMapPosition(float x1, float z1, float x2, float z2, double *x, double *z)
{
    int flags;
    double v = (x1 + x2) * 10.0;
    *x = v;
    if (v >= 21600000.0) {
        *x = v - 43200000.0;
        flags = 8;
    } else if (v < -21600000.0) {
        *x = v + 43200000.0;
        flags = 4;
    } else
        flags = 0;
    v = (z1 + z2) * 10.0;
    *z = v;
    int ns;
    if (v > 10800000.0) {
        *z = v - 21600000.0;
        ns = 1;
    } else if (v <= -10800000.0) {
        *z = v + 21600000.0;
        ns = 2;
    } else
        ns = 0;
    return ns | flags;
}

// Engine order of a speed setting index (0 = back emergency .. 9 = ahead flank).
// FUNCTION: SH3 0x00510910
int SpeedIndexToCommand(int index)
{
    if (index <= 9) {
        if (index < 0)
            index = 0;
    } else
        index = 9;
    switch (index) {
    case 0: return CMD_Back_emergency;
    case 1: return CMD_Back_full;
    case 2: return CMD_Back_standard;
    case 3: return CMD_Back_slow;
    case 5: return CMD_Ahead_slow;
    case 6: return CMD_Ahead_one_third;
    case 7: return CMD_Ahead_standard;
    case 8: return CMD_Ahead_full;
    case 9: return CMD_Ahead_flank;
    default: return CMD_All_stop;
    }
}

// FUNCTION: SH3 0x005109a0
float GetOrderSpeed(int cmd, bool silent)   // (silent: unused)
{
    CSubmarine *s = GetOwnSubmarine();
    if (s) {
        switch (cmd) {
        case CMD_Back_emergency:  return s->m_afEngine[0];
        case CMD_Back_full:       return s->m_afEngine[1];
        case CMD_Back_standard:   return s->m_afEngine[2];
        case CMD_Back_slow:       return s->m_afEngine[3];
        case CMD_All_stop:        return s->m_afEngine[4];
        case CMD_Ahead_slow:      return s->m_afEngine[5];
        case CMD_Ahead_one_third: return s->m_afEngine[6];
        case CMD_Ahead_standard:  return s->m_afEngine[7];
        case CMD_Ahead_full:      return s->m_afEngine[8];
        case CMD_Ahead_flank:     return s->m_afEngine[9];
        }
    }
    return 0.0f;
}

// FUNCTION: SH3 0x00510a50
void SubCmd::Stop()
{
    sController::Stop();
    if (!m_id.IsNil())
        MsgNet::GetDefaultIDManager()->ReleaseID(m_id);
    m_id.SetNil();
}
#ifdef CP_ENABLED                           // community-patch hooks (docs/community-patches/PLAN.md, WP5)
#include "../../CommunityPatches/CPHsieSensors.h"
#else                                       // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_SUBCMD_AIMTORPEDO(depth, tube)
#define CP_SUBCMD_SET_PISTOL(tdc, v)            tdc->SetTorpedoFlag(v)
#define CP_SUBCMD_SPEED_ORDER(call)             call
#endif
#include "../../Stability/Stability.h"
#include "../StabFmt.h"
#include "../../ModApi/ModFilterHooks.h"    // SH3F_CRASH_DIVE_DEPTH (the mod API; the plain value without it)
// FUNCTION: SH3 0x00510a90
int SubCmd::AimTorpedo(unit_Submarine *sub, int index, float speed, float depth, float gyro, float runTime, float spread)
{ CP_SUBCMD_AIMTORPEDO(depth, index)
    wpn_SubTorpedoSys *weapons = sub->m_pWeapons;
    if (weapons && index < weapons->m_nTubes) {
        STorpTube *entry = &weapons->m_pTubes[index];
        if (!entry->m_pTorpedo)
            return 3;
        ((amun_Torpedo *)entry->m_pTorpedo)->SetBC(depth);
        ((amun_Torpedo *)entry->m_pTorpedo)->m_vRun[0] = speed;
        ((amun_Torpedo *)entry->m_pTorpedo)->m_fGyroAngle = -gyro;
        ((amun_Torpedo *)entry->m_pTorpedo)->m_fRunTimeLeft = runTime;
        entry->m_fGyro = spread;
        return sub->m_pWeapons->FireTube(index, false);
    }
    return 1;
}

// FUNCTION: SH3 0x00510b30
void SubCmd::ReleaseSelection()
{
    wpn_Cannon *obj = (wpn_Cannon *)g_pSubWeapon->m_pTDC->m_target.Get();
    if (obj)
        obj->SetMode(obj->m_nMode & ~2);
    g_pSubWeapon->m_pTDC->m_target.Clear();
    m_gunCamera = -1;
}

// FUNCTION: SH3 0x00510b70
float SubCmd::ComputeSeaFloorDepth()
{
    CGameSim *game = GetGame();
    sObject *a = (sObject *)game->m_loader->root;
    sObject *b = (sObject *)game->m_player;
    double x, z;
    WrapMapPosition(b->local.t[0], b->local.t[2], a->local.t[0], a->local.t[2], &x, &z);
    return game->m_terrain->m_tiles->GetHeight(x, z);
}

// The mod API's crash-dive depth (SH3F_CRASH_DIVE_DEPTH, step 2), for ExecuteCmd's CMD_Crash_dive and its copy in
// StabCrashDiveRefused (the dive alarm): the context is the keel depth and the sea floor's depth under the boat (as
// ComputeSeaFloorDepth finds it).  Called only while a mod has the filter.
static float ModCrashDepth(unit_Submarine *sub, float depth)
{
    CGameSim *game = GetGame();
    sObject *a = (sObject *)game->m_loader->root;
    sObject *b = (sObject *)game->m_player;
    double x, z;
    WrapMapPosition(b->local.t[0], b->local.t[2], a->local.t[0], a->local.t[2], &x, &z);
    CSubmarine *settings = GetOwnSubmarine(); SH3CtxCrashDive ctx = { sizeof(ctx), sub->m_fGCHeight - sub->m_Frame.t[1], -game->m_terrain->m_tiles->GetHeight(x, z), settings ? settings->m_fPeriscopeDepth : 12.0f };
    return SH3MOD_FILTER_F32(SH3F_CRASH_DIVE_DEPTH, &ctx, depth);
}

// The sounding ("depth under keel"): the sea floor depth at the boat's position minus the
// keel depth, with a random error of up to +-5% of the value, limited to 1000; the result is
// also handed to the weapon system (SetDepthOffset).
// FUNCTION: SH3 0x00510be0
float SubCmd::ReportDepthUnderKeel()
{
    float depth = ComputeSeaFloorDepth();
    sObject *b = (sObject *)GetGame()->m_player;
    depth -= (b->geometry->bboxMin[1] + b->world.t[1]) * 10.0f;
    float error = fabsf(depth) * 0.05f;
    depth += RandRange(-error, error);
    if (depth < -1000.0f)
        depth = -1000.0f;
    g_pSubWeapon->SetDepthOffset(depth);
    return fabsf(depth);
}

// "Engage this target": a unit of type 300..306 (the aircraft types) is given to the flak
// crew, anything else to the deck gun crew, followed by the matching standing orders (man the
// gun, fire at will, long range, aim, any target) as posted commands.
// FUNCTION: SH3 0x00510ca0
void SubCmd::ManGun(sUnitContact *contact)
{
    if (!contact)
        return;
    if (contact->m_type >= 300 && contact->m_type <= 306) {
        TargetWithAAGun(contact);
        SendCommand(CMD_Man_the_flak_gun, 0, 0, 0);
        SendCommand(CMD_AAGuns_Fire_at_will, 0, 0, 0);
        SendCommand(CMD_AAGuns_Long_range, 0, 0, 0);
        SendCommand(CMD_AAGuns_Aim_any, 0, 0, 0);
        SendCommand(CMD_AAGuns_Any_targets, 0, 0, 0);
    } else {
        TargetWithDeckGun(contact);
        SendCommand(CMD_Man_the_deck_gun, 0, 0, 0);
        SendCommand(CMD_DGuns_Fire_at_will, 0, 0, 0);
        SendCommand(CMD_DGuns_Long_range, 0, 0, 0);
        SendCommand(CMD_DGuns_Aim_hull, 0, 0, 0);
    }
}

// FUNCTION: SH3 0x00510d70
int SubCmd::InstantSave(MsgNet::IMessenger *messenger, char const *const file, char const *const name)
{
    for (CGameInfoTorpedo *obj = CGameInfoTorpedo::s_head; obj; obj = obj->m_next) {
        obj->m_To = m_id;
        messenger->Post(obj, 0, 0);
    }
    return 1;
}

// FUNCTION: SH3 0x00510dc0
bool SubCmd::HandleMessage(MsgNet::IBaseObject *sender)
{
    if (sender->GetObjectType() != 0x8ca0)
        return false;
    ((CGameInfoTorpedo *)sender->GetInterface(0x8ca0, 0))->AttachToTarget();
    return true;
}

// FUNCTION: SH3 0x00510e00
void *SubCmd::GetInterface(unsigned int iid, unsigned short role)
{
    if (iid == 0xdc4d7b64)
        return static_cast<MsgNet::ISaveLoad *>(this);
    if (iid == 0xef92d140)
        return static_cast<MsgNet::IMessage *>(this);
    if (iid == NET_TYPE)
        return this;
    return 0;
}

// FUNCTION: SH3 0x00510e40
int SubCmd::GetCrewMask()
{
    CTDC *sel = g_pSubWeapon->m_pTDC;
    int mask = 0;
    for (int i = 0; i < sel->GetTubeCount(); i++)
        if (sel->IsTubeReady(i))
            mask |= 1 << i;
    return mask;
}

// FUNCTION: SH3 0x00510e90
SubCmd::SubCmd(sRuntimeInstance **list)
    : InOutCmd(list), MsgNet::CMessage(true)
{
    m_lastTextID = m_lastValue = m_lastValueText = 0;
    m_sub = 0; STAB_DO(m_gunCamera = -1)   // UI-25
    m_bSilentRunning = false;
    m_crewMask = 0;
    m_repeatTimer = m_crewTimer = 0;
}

// FUNCTION: SH3 0x00510f10
/* SubCmd::IsKindOf() (INOUTCMD_ISKINDOF in SubCmd.h) */

// FUNCTION: SH3 0x00510f40
/* SubCmd::GetObjectType() (SubCmd.h) */

// FUNCTION: SH3 0x00510f50
// [thunk] SubCmd::`vector deleting destructor'`adjustor{68}' (IBaseObject vtable, compiler-generated)
// FUNCTION: SH3 0x00510f60
// [thunk] SubCmd::`vector deleting destructor'`adjustor{72}' (IMessage vtable, compiler-generated)
// FUNCTION: SH3 0x00510f70
// [thunk] SubCmd::`vector deleting destructor'`adjustor{104}' (ISaveLoad vtable, compiler-generated)

// FUNCTION: SH3 0x00510f80
// SubCmd::`scalar deleting destructor' (compiler-generated)

// FUNCTION: SH3 0x00510fa0
/* SubCmd::~SubCmd() (implicit) */

// FUNCTION: SH3 0x00510fd0
void SubCmd::Reset()
{
    sController::Reset();
    m_lastTextID = m_lastValue = m_lastValueText = 0;
    m_gunCamera = -1;
    m_sub = 0;
    m_crewMask = 0;
    m_bSilentRunning = GetGame()->m_gameInfo->m_bSilentRunning;
    m_repeatTimer = m_crewTimer = 0;

    sRuntimeClass *rc = sRuntimeClass::GetRuntimeClass("Multiplayer.Master");
    sRuntimeInstance *inst = rc ? rc->CreateInstance(0, 0, 0) : 0;
    IMaster *mp = !inst ? 0 : (IMaster *)inst->Message(0xab0220ba, 0, 0);
    int mode = STAB_SEL(mp ? mp->GetMode() : 0, mp->GetMode());   // UI-26: no multiplayer master = mode 0
    if (mode == 0 || (mode > 1 && mode <= 3)) {
        unsigned char world = MsgNet::GetDefaultIDManager()->SetCrtWorldAsLocalMachine();
        MsgNet::IBaseObject *obj = this;
        MsgNet::SIDNet id = MsgNet::GetDefaultIDManager()->RegisterObject(obj);
        m_id = id;
        MsgNet::GetDefaultIDManager()->SetCrtWorld(world);
    }
}

// FUNCTION: SH3 0x005110c0
void SubCmd::ShowMessage(int type, int textID, int category, int value, bool once)
{
    bool same = textID == m_lastTextID && value == m_lastValue;
    m_lastTextID = textID;
    m_lastValue = value;
    if (once) {
        if (same && m_repeatTimer != 0.0f)
            return;
        m_repeatTimer = 5.0f;
    }
    char text[512];
    MsgParams params;
    STAB_DO(char *fmt_ = g_MenuStrings.GetString(textID); if (StabFmtOk(fmt_, "d", sizeof(text), 0)) sprintf(text, fmt_, value); else StabFmtPlain(text, fmt_, sizeof(text))) STAB_ORIG(sprintf(text, g_MenuStrings.GetString(textID), value))   // UI-12
    params.extra[0] = -1;
    params.extra[1] = -1;
    params.extra[2] = -1;
    params.extra[3] = -1;
    params.extra[4] = -1;
    params.extra[5] = -1;
    params.value = value;
    GetGame()->m_gameInfo->PostLogMessage(text, type, GetGame(), category, true, (int *)&params);
}

// FUNCTION: SH3 0x005111a0
void SubCmd::ShowMessageText(int type, int textID, int category, int valueTextID, bool once)
{
    bool same = textID == m_lastTextID && valueTextID == m_lastValueText;
    m_lastTextID = textID;
    m_lastValueText = valueTextID;
    if (once) {
        if (same && m_repeatTimer != 0.0f)
            return;
        m_repeatTimer = 5.0f;
    }
    char text[512];
    char *format = g_MenuStrings.GetString(textID);
    STAB_DO(char *v_ = g_MenuStrings.GetString(valueTextID); if (StabFmtOk(format, "s", sizeof(text), strlen(v_ ? v_ : "(null)"))) sprintf(text, format, v_); else StabFmtPlain(text, format, sizeof(text))) STAB_ORIG(sprintf(text, format, g_MenuStrings.GetString(valueTextID)))   // UI-12
    GetGame()->m_gameInfo->PostLogMessage(text, type, GetGame(), category, false, 0);
}

// FUNCTION: SH3 0x00511270
void SubCmd::ShowMessage2f(int type, int textID, int category, float a, float b)
{
    char text[512];
    STAB_DO(char *fmt_ = g_MenuStrings.GetString(textID); if (StabFmtOk(fmt_, "ff", sizeof(text), 0)) sprintf(text, fmt_, (double)(int)a, (double)(int)b); else StabFmtPlain(text, fmt_, sizeof(text))) STAB_ORIG(sprintf(text, g_MenuStrings.GetString(textID), (double)(int)a, (double)(int)b))   // UI-12
    GetGame()->m_gameInfo->PostLogMessage(text, type, GetGame(), category, false, 0);
}

// FUNCTION: SH3 0x00511310
void SubCmd::ShowMessageValue(int type, int textID, int category, int value)
{
    char text[512];
    STAB_DO(char *fmt_ = g_MenuStrings.GetString(textID); if (StabFmtOk(fmt_, "d", sizeof(text), 0)) sprintf(text, fmt_, value); else StabFmtPlain(text, fmt_, sizeof(text))) STAB_ORIG(sprintf(text, g_MenuStrings.GetString(textID), value))   // UI-12
    GetGame()->m_gameInfo->PostLogMessage(text, type, GetGame(), category, false, 0);
}

// FUNCTION: SH3 0x00511380
wpn_Cannon *SubCmd::SelectGunCompartment(unit_Submarine *sub, int index)
{
    wpn_Cannon *obj = (wpn_Cannon *)g_pSubWeapon->m_pTDC->m_target.Set((sRuntimeInstance *)FindTaggedObject((sObject *)sub->target, index));
    if (obj) {
        obj->SetMode(obj->m_nMode | 2);
        obj->m_Yaw.m_fRest = 0;     // +0xD4
        obj->m_Pitch.m_fRest = 0;   // +0xF0
        m_gunCamera = index;
    }
    return obj;
}

// CMD_Fire_gun: asks the TDC's selected gun whether it can fire (Fire) and either raises the
// interface's launch request or shows the reason it cannot (crew message strings 0x285..0x295,
// deck gun or AA gun by m_nGunType; the exact mapping is in the text table).
// FUNCTION: SH3 0x005113f0
bool SubCmd::FireGun()
{
    wpn_Cannon *tube = (wpn_Cannon *)g_pSubWeapon->m_pTDC->m_target.Get();
    if (tube && *(float *)&tube->m_nRecoilBits == 0.0f) {   // the recoil countdown (a float in an int slot, as in SH3Sim)
        switch (tube->Fire(-1, 1, 0, 0)) {
        case 0:
            if (tube->m_fReloadLeft == 0.0f) {
                GetCommandsSim()->m_gameInfo->m_bLaunchRequest = true;
                return true;
            }
            ShowMessage(2, 0x292, -1, 0, true);
            return false;
        case 1:
            ShowMessageText(2, 0x28f, -1, tube->m_nGunType == 1 ? 0x286 : 0x285, true);
            return false;
        case 2:
            ShowMessageText(2, 0x290, -1, tube->m_nGunType == 1 ? 0x286 : 0x285, true);
            return false;
        case 3:
            ShowMessageText(2, 0x291, -1, tube->m_nGunType == 1 ? 0x286 : 0x285, true);
            return false;
        case 4:
            ShowMessageText(2, tube->m_nGunType == 1 ? 0x295 : 0x287, -1, tube->m_nGunType == 1 ? 0 : 0x285, true);
            return false;
        case 5:
            ShowMessage(2, 0x28d, -1, 0, true);
            return false;
        case 6:
            ShowMessage(2, 0x28e, -1, 0, true);
            return false;
        case 7:
            ShowMessageText(2, 0x28c, -1, tube->m_nGunType == 1 ? 0x286 : 0x285, true);
            return false;
        }
    }
    return false;
}

// Length of the unit's remaining plotted course (sum of the waypoint legs from its position,
// world units, presumably metres) and the time to run it at the current speed (knots; 0.515
// converts to m/s), -1 below 0.1 kn.  The navigator reports these as hours and km
// (ReportTimeToCourseEnd / ReportRangeToCourseEnd).
// FUNCTION: SH3 0x005115c0
bool SubCmd::GetRouteInfo(sUnitContact *unit, double *time, double *distance)
{
    CUnitInstance *holder;
    if (!unit || !(holder = unit->m_pSubObj) || !holder->m_unit || holder->m_unit->m_waypoints.m_size <= 0)
        return false;
    *distance = 0.0;
    *time = -1.0;
    CEarthCoords *prev = &unit->m_samples[0].m_pos;
    for (int i = 0; i < holder->m_unit->m_waypoints.m_size; i++) {
        CWaypoint *wp = holder->m_unit->m_waypoints.m_data[i];
        double dx = wp->m_dX - prev->m_dX;
        double dy = wp->m_dZ - prev->m_dZ;
        float dz = wp->m_fY - prev->m_fY;
        *distance += FastSqrt((float)(dz * dz + dy * dy + dx * dx));
        prev = wp;
    }
    if (unit->m_samples[0].m_fSpeed > 0.1f)
        *time = *distance / fabsf(unit->m_samples[0].m_fSpeed * 0.51499933f);
    return true;
}

// FUNCTION: SH3 0x005116b0
void SubCmd::ReportTimeToCourseEnd()
{
    double time, distance;
    if (m_sub && GetRouteInfo(g_pOwnContact, &time, &distance) && !(time <= 0.0))
        ShowMessage2f(1, 0x126e, -1, (float)(time * (1.0 / 3600.0)), 0);
    else
        ShowMessage2f(1, 0x126f, -1, 0, 0);
}

// FUNCTION: SH3 0x00511730
void SubCmd::ReportRangeToCourseEnd()
{
    double time, distance;
    if (m_sub && GetRouteInfo(g_pOwnContact, &time, &distance) && !(distance <= 0.0))
        ShowMessage2f(1, 0x1270, -1, (float)(distance * 0.001), 0);
    else
        ShowMessage2f(1, 0x1271, -1, 0, 0);
}

// FUNCTION: SH3 0x005117b0 (range defaults to 0, one `range <= 0` test: a NaN range reports 0x126c, as in sh3.exe)
void SubCmd::ReportTimeToTurn()
{
    unit_Submarine *sub = m_sub;
    float range = 0;
    if (sub && sub->m_Fuel.m_dCapacity != 0.0 && sub->m_Fuel.m_fUse > 0.1f)
        range = (float)(fabsf(m_sub->m_vBodyVel.v[2]) * (m_sub->m_Fuel.m_dLeft / m_sub->m_Fuel.m_fUse) * 0.001);
    if (range <= 0.0f)
        ShowMessage2f(1, 0x126d, -1, 0, 0);
    else
        ShowMessage2f(1, 0x126c, -1, range, 0);

}

// Range to the locked (or, unless useSelectedOnly, the highlighted) target.  Without the
// realistic-recognition option the exact range is stored in the TDC; with it, the first
// estimate is off by up to 10% (1% when precise, e.g. the stadimeter/radar orders) and every
// later report moves the stored estimate 10% (50% when precise) towards the true range.  The
// report rounds down to 10 units.
// FUNCTION: SH3 0x00511840
void SubCmd::ReportTargetRange(bool precise, bool useSelectedOnly)
{
    GetTargetHolder()->ReportTarget();
    sUnitContact *target = GetTargetHolder()->m_pContact ? GetTargetHolder()->m_pContact
                                                         : (useSelectedOnly ? 0 : g_pHighlighted);
    if (!target) {
        ShowMessage(4, 0x1332, -1, 0, false);
        return;
    }
    double dx = target->m_samples[0].m_pos.m_dX - g_pOwnContact->m_samples[0].m_pos.m_dX;
    double dy = target->m_samples[0].m_pos.m_dZ - g_pOwnContact->m_samples[0].m_pos.m_dZ;
    float dz = target->m_samples[0].m_pos.m_fY - g_pOwnContact->m_samples[0].m_pos.m_fY;
    float range = (float)sqrt(dz * dz + dy * dy + dx * dx);
    float *estimate = &g_pSubWeapon->m_pTDC->m_fObsRange;
    if (!g_bRealismRecognition)
        *estimate = range;
    else if (*(unsigned int *)estimate == 0xd01502f9)
        *estimate = (float)(((x87float)(precise ? RandomFloat(-0.01f, 0.01f) : RandomFloat(-0.1f, 0.1f)) + 1.0f) * range);
    else
        *estimate = (range - *estimate) * (precise ? 0.5f : 0.1f) + *estimate;
    ShowMessage(4, 0x1333, -1, (int)*estimate / 10 * 10, false);
}

// FUNCTION: SH3 0x00511990
void SubCmd::SelectTubes(bool on, int tube)
{
    float clearance = m_sub->m_fGCHeight - m_sub->m_Frame.t[1];
    if (clearance >= GetOwnSubmarine()->m_fTorpLaunchMaxDepth) {
        ShowMessage(2, 0x11af, -1, 0, false);
        return;
    }
    CTDC *sel = g_pSubWeapon->m_pTDC;
    sel->SetTubeDoors(on, tube);
    if (on) {
        if (tube != -1) {
            ShowMessage(2, 0x11b0, -1, tube + 1, false);
            return;
        }
        for (int i = 0; i < sel->GetTubeCount(); i++)
            if (sel->IsTubeSelected(i) && sel->IsTubeOpen(i))
                ShowMessage(2, 0x11b0, -1, i + 1, false);
    }
}

// Per frame (game time): counts down the order-repeat timer and every 0.78 s compares the
// torpedo crew assignment (GetCrewMask: one bit per tube) with the last one, announcing the
// first tube that became manned.
// FUNCTION: SH3 0x00511b40
void SubCmd::Update()
{
    float dt = GetTimeComprManager()->GetFrameTime();
    if (m_repeatTimer > 0.0f) {
        m_repeatTimer -= dt;
        if (m_repeatTimer < 0.0f)
            m_repeatTimer = 0.0f;
    }
    m_crewTimer -= dt;
    if (m_crewTimer <= 0.0f) {
        m_crewTimer = 0.78f;
        CheckCrewChanges();
    }
}

// FUNCTION: SH3 0x00511a80
void SubCmd::CheckCrewChanges()
{
    if (!m_sub)
        return;
    int mask = GetCrewMask();
    if (m_sub && mask != m_crewMask) {
        CTDC *sel = g_pSubWeapon->m_pTDC;
        for (int i = 0; i < sel->GetTubeCount(); i++) {
            if (!(m_crewMask & (1 << i)) && (mask & (1 << i))) {
                ShowMessage(2, 0x293, 5, i + 1, false);
                break;
            }
        }
        m_crewMask = mask;
    }
}

// FUNCTION: SH3 0x00511b10
/* SubCmdClass::CreateInstance() (DECLARE_INOUTCMD_CLASS in SubCmd.h) */

// FUNCTION: SH3 0x00511ba0
// AimTorpedo's float arguments: the TDC's run speed and depth setting, the gyro angle, the run time, the spread
// (sh3.exe copies them as raw dwords).
bool SubCmd::FireTorpedo()
{
    UpdateSub();
    if (!m_sub)
        return false;
    CTDC *tdc = g_pSubWeapon->m_pTDC;
    int first = tdc->GetNextTube(-1);
    STorpedoTarget target;
    target.part = -1;
    target.id[0] = 0;
    target.id[1] = 0;
    target.tube = 0;
    if (g_pSourceContact) {
        target.part = g_pSubWeapon->LockTDC() ? g_nSelPart : -1;
        target.id[0] = g_pSourceContact && g_pSourceContact->m_pSubObj ? g_pSourceContact->m_pSubObj->m_selTarget->m_pObject->ID[0] : 0;
        target.id[1] = g_pSourceContact && g_pSourceContact->m_pSubObj ? g_pSourceContact->m_pSubObj->m_selTarget->m_pObject->ID[1] : 0;
    } else {
        bool wrongSide = false;
        for (int t = tdc->GetNextTube(-1); t != -1; t = tdc->GetNextTube(t)) {
            int stern = tdc->IsSternTube(t);
            if (tdc->m_nSolution == 0 || tdc->m_nSolution == 1 && stern != 0 || tdc->m_nSolution == 2 && stern != 1) {
                ShowMessage(2, 0x294, -1, t + 1, false);
                wrongSide = true;
            }
        }
        if (wrongSide)
            return false;
    }
    float clearance = m_sub->m_fGCHeight - m_sub->m_Frame.t[1];
    if (clearance >= GetOwnSubmarine()->m_fTorpLaunchMaxDepth) {
        ShowMessage(2, 0x11af, -1, 0, false);
        return false;
    }
    int counts[2];
    counts[0] = 0;
    counts[1] = 0;
    bool launched = false;
    tdc->CountTorpedoes(counts);
    if (!tdc->m_bManualSpeed) {
        // single shot: the first selected tube
        STorpTube *tube = tdc->GetTube(first);
        int stern = tdc->IsSternTube(first);
        if (!tube)
            return false;
        if (!tdc->IsTubeReady(first)) {
            if (tube->m_fLaunch != 0.0f)
                ShowMessage(2, 0x299, -1, first + 1, false);
            else if (tube->m_fLoad != 0.0f)
                ShowMessage(2, tube->m_bLoading ? 0x289 : 0x298, 2, first + 1, false);
            else if (counts[0] + counts[1] == 0)
                ShowMessage(2, 0x296, -1, 0, false);
            else if (counts[stern] == 0)
                ShowMessage(2, 0x297, -1, first + 1, false);
            else
                ShowMessage(2, 0x288, 4, first + 1, false);
            return false;
        }
        amun_Torpedo *torp = (amun_Torpedo *)tube->m_pTorpedo;
        delete (STorpedoTarget *)torp->m_pTargetInfo;
        torp->m_pTargetInfo = new STorpedoTarget;
        target.tube = first;
        *(STorpedoTarget *)torp->m_pTargetInfo = target;
        float runTime = tdc->m_fParams[stern ? 12 : 11];
        float angle = (float)(tdc->m_fFireAngle * 0.017453292f);
        switch (AimTorpedo(m_sub, first, tdc->m_fTorpRunSpeed, tdc->m_fTorpDepth,
                       angle - (angle <= 3.1415925f ? 0.0f : 6.283185f), runTime, 0.0f)) {
        case 0:
            sRuntimeClass::Create("GameInfoTorpedo", (sRuntimeInstance **)&torp->controllers,
                                  (uintptr_t)SH3Commands::s_pSH3Commands->target, 0);
            if (torp->controllers)
                torp->controllers->Assign(torp, 0, 0);
            ShowMessage(2, 0x28a, 3, first + 1, false);
            launched = true;
            break;
        case 3:
            ShowMessage(2, 0x288, 4, first + 1, false);
            break;
        case 4:
            ShowMessage(2, 0x289, 2, first + 1, false);
            break;
        case 5:
            ShowMessage(2, 0x28a, 3, first + 1, false);
            break;
        case 8:
            ShowMessageText(2, 0x28b, -1, stern ? 0x284 : 0x281, false);
            break;
        case 9:
            ShowMessageText(2, 0x28c, -1, stern ? 0x284 : 0x281, false);
            break;
        case 10:
            ShowMessageText(2, 0x287, -1, stern ? 0x284 : 0x281, false);
            break;
        }
    } else {
        // salvo: every selected tube on the side of the first one, fanned out over GetF5c()
        int n = tdc->CountSelected();
        float step = tdc->GetF5c() / (n - 1);
        float spread;
        if (n & 1)
            spread = 0.0f;
        else
            spread = step * 0.5f;
        int fired = 0;
        int stern = tdc->IsSternTube(tdc->GetNextTube(-1));
        for (int i = 0; i < tdc->GetTubeCount(); i++) {
            STorpTube *tube;
            if (tdc->IsSternTube(i) != stern || !(tube = tdc->GetTube(i)) || !tdc->IsTubeSelected(i))
                continue;
            if (!tdc->IsTubeReady(i)) {
                if (tube->m_fLaunch != 0.0f)
                    ShowMessage(2, 0x299, -1, i + 1, false);
                else if (tube->m_fLoad != 0.0f)
                    ShowMessage(2, tube->m_bLoading ? 0x289 : 0x298, 2, i + 1, false);
                else if (counts[0] + counts[1] == 0)
                    ShowMessage(2, 0x296, -1, 0, false);
                else if (counts[stern] == 0)
                    ShowMessage(2, 0x297, -1, i + 1, false);
                else
                    ShowMessage(2, 0x288, 4, i + 1, false);
                continue;
            }
            amun_Torpedo *torp = (amun_Torpedo *)tube->m_pTorpedo;
            delete (STorpedoTarget *)torp->m_pTargetInfo;
            torp->m_pTargetInfo = new STorpedoTarget;
            *(STorpedoTarget *)torp->m_pTargetInfo = target;
            ((STorpedoTarget *)torp->m_pTargetInfo)->tube = i;
            float runTime = tdc->m_fParams[stern ? 12 : 11];
            float angle = (float)(tdc->m_fFireAngle * 0.017453292f);
            switch (AimTorpedo(m_sub, i, tdc->m_fTorpRunSpeed, tdc->m_fTorpDepth,
                           angle - (angle <= 3.1415925f ? 0.0f : 6.283185f), runTime, spread)) {
            case 0:
                sRuntimeClass::Create("GameInfoTorpedo", (sRuntimeInstance **)&torp->controllers,
                                      (uintptr_t)SH3Commands::s_pSH3Commands->target, 0);
                if (torp->controllers)
                    torp->controllers->Assign(torp, 0, 0);
                ShowMessage(2, 0x28a, 3, i + 1, false);
                fired++;
                if (spread <= 0.0f)
                    spread = step - spread;
                else
                    spread = -spread;
                break;
            case 3:
                ShowMessage(2, 0x288, 4, i + 1, false);
                break;
            case 4:
                ShowMessage(2, 0x289, 2, i + 1, false);
                break;
            case 5:
                ShowMessage(2, 0x28a, 3, i + 1, false);
                break;
            case 8:
                ShowMessageText(2, 0x28b, -1, stern ? 0x284 : 0x281, false);
                break;
            case 9:     // 9 and 10 end the salvo
                ShowMessageText(2, 0x28c, -1, stern ? 0x284 : 0x281, false);
                i = tdc->GetTubeCount();
                break;
            case 10:
                ShowMessageText(2, 0x287, -1, stern ? 0x284 : 0x281, false);
                i = tdc->GetTubeCount();
                break;
            }
        }
        launched = fired > 0;
    }
    return launched;
}

// FUNCTION: SH3 0x00512470
void SubCmd::NextGunCamera()
{
    UpdateSub();
    if (!m_sub)
        return;
    int gun;
    switch (m_gunCamera) {
    case 9:  gun = 10; break;
    case 10: gun = 11; break;
    default: gun = 9;  break;
    }
    if (m_gunCamera == -1 || m_gunCamera == 7)
        m_gunCamera = gun;
    do {
        if (FindTubeSystem((sRuntimeInstance *)FindTaggedObject((sObject *)m_sub->target, gun)))
            break;
        switch (gun) {
        case 9:  gun = 10; break;
        case 10: gun = 11; break;
        case 11: gun = 9;  break;
        default: gun = 9;  break;
        }
    } while (STAB_SEL(gun != m_gunCamera && ((m_gunCamera >= 9 && m_gunCamera <= 11) || gun != 9), gun != m_gunCamera));   // UI-25: a start value outside the 9-10-11 cycle ends after one round
    switch (gun) {
    case 9:  SH3Commands::PostCommand(CMD_Flakgun_camera, 0, 0, 0); break;
    case 10: SH3Commands::PostCommand(CMD_A01gun_camera, 0, 0, 0); break;
    case 11: SH3Commands::PostCommand(CMD_A02gun_camera, 0, 0, 0); break;
    }
}

// Index of a float order parameter (the 2^23 trick: the low mantissa bits of x + 8388608).
inline int FloatToIndex(float x)
{
    x += 8388608.0f;
    return *(int *)&x & 0x7fffff;
}

// FUNCTION: SH3 0x00512570  (switch on CMD_ID(cmd) - 0x16, byte table 0x513864 -> jump table 0x5136c8)
// Every order is first offered to the crew AI (Game +0x7f0).  p1..p3 carry float bits for the
// float orders.  Derived orders recurse into ExecuteCmd or are posted with SendCommand.
int SubCmd::ExecuteCmd(int cmd, intptr_t p1, intptr_t p2, intptr_t p3)
{
    if (cmd) {
        UpdateSub();
        if (m_sub) {
            if (GetGame()->m_crewAI)
                GetGame()->m_crewAI->Dispatch(cmd, p1, p2, p3, this);
            CTDC *tdc = g_pSubWeapon->m_pTDC;
            CSubmarine *settings = GetOwnSubmarine();
            switch (CMD_ID(cmd)) {
            case CMD_Propulsion_standard:
                m_sub->SetChargeMode(false);
                break;
            case CMD_Propulsion_recharge:
                if (m_sub->m_Battery.m_dLeft / m_sub->m_Battery.m_dCapacity < 0.99) {
                    ShowMessageValue(0, 0x1150, -1, 0);
                    m_sub->SetChargeMode(true);
                } else
                    ShowMessageValue(0, 0x114d, -1, 100);
                break;
            case CMD_Set_speed:
                if (CP_SUBCMD_SPEED_ORDER(m_sub->OrderPropeller(*(float *)&p1 / m_sub->m_pRecs->m_pOwner->m_fMaxSpeed, -1)))
                    ShowMessage(0, 0x10ff, -1, 0, false);
                break;
            case CMD_Set_throttle:
                if (CP_SUBCMD_SPEED_ORDER(m_sub->OrderPropeller(*(float *)&p1, -1)))
                    ShowMessage(0, 0x10ff, -1, 0, false);
                break;
            case CMD_Ahead_slow:
            case CMD_Ahead_one_third:
            case CMD_Ahead_standard:
            case CMD_Ahead_full:
            case CMD_Ahead_flank:
            case CMD_Back_slow:
            case CMD_Back_standard:
            case CMD_Back_full:
            case CMD_Back_emergency:
            case CMD_All_stop: {
                float speed = ((void)0, GetOrderSpeed(CMD_ID(cmd), m_bSilentRunning));
                ExecuteCmd(CMD_Set_throttle, *(int *)&speed, 0, 0);
                break;
            }
            case CMD_Set_telegraph_by_off:
                SendCommand(SpeedIndexToCommand((int)*(float *)&p1) | CMDF_CREW | CMDF_VOICE, 0, 0, 0);
                break;
            case CMD_Set_telegraph:
                SendCommand(SpeedIndexToCommand((int)*(float *)&p1) | CMDF_VOICE, 0, 0, 0);
                break;
            case CMD_Set_rudder:
                *(float *)&p1 *= 0.017453292f;
                m_sub->Message(0, p1, 0);
                break;
            case CMD_Rudder_hard_to_port:
                *(float *)&p1 = 180.0f;
                ExecuteCmd(CMD_Set_rudder, p1, p2, p3);
                break;
            case CMD_Rudder_hard_to_starboard:
                *(float *)&p1 = -180.0f;
                ExecuteCmd(CMD_Set_rudder, p1, p2, p3);
                break;
            case CMD_Rudder_amidship:
                *(float *)&p1 = 0.0f;
                ExecuteCmd(CMD_Set_rudder, p1, p2, p3);
                break;
            case CMD_Set_depth:
                m_sub->Message(2, p1, p2);
                SendCommand(CMD_Depth_changing, p1, 0, 0);
                break;
            case CMD_Order_maintain_depth: {
                float depth = m_sub->m_fGCHeight - m_sub->m_Frame.t[1];
                SendCommand(CMD_Maintain_current_depth | CMDF_CREW, *(int *)&depth, 0, 0);
                break;
            }
            case CMD_Maintain_current_depth:
                ExecuteCmd(CMD_Set_depth, p1, 0, p3);
                break;
            case CMD_Dive:
                *(float *)&p1 = settings ? settings->m_fMaxDepth : 300.0f;
                ExecuteCmd(CMD_Set_depth, p1, 0, p3);
                break;
            case CMD_Periscope_depth:
                *(float *)&p1 = settings ? settings->m_fPeriscopeDepth : 12.0f;
                ExecuteCmd(CMD_Set_depth, p1, 0, p3);
                break;
            case CMD_Snorkel_depth:
                *(float *)&p1 = settings ? settings->m_fSnorkelDepth : 10.0f;
                ExecuteCmd(CMD_Set_depth, p1, 0, p3);
                break;
            case CMD_Crash_dive:
                *(float *)&p1 = settings ? settings->m_fCrashDepth : 70.0f;
                if (SH3MOD_FILTERING(SH3F_CRASH_DIVE_DEPTH))
                    *(float *)&p1 = ModCrashDepth(m_sub, *(float *)&p1);
                if (*(float *)&p1 > m_sub->m_fGCHeight - m_sub->m_Frame.t[1]) {
                    ExecuteCmd(CMD_Set_depth, p1, 1, p3);
                    ExecuteCmd(CMD_Ahead_flank, 0, 0, p3);
                }
                break;
            case CMD_Surface:
                *(float *)&p1 = 0.0f;
                ExecuteCmd(CMD_Set_depth, p1, 0, p3);
                break;
            case CMD_Emergency_surface:
                ExecuteCmd(CMD_Set_depth, 0, 1, p3);
                break;
            case CMD_Depth_changing:
                if (*(float *)&p1 >= 20.0f && fabs(ComputeSeaFloorDepth()) <= s_fMaxFloor)
                    ShowMessage(0, 0x11ae, -1, 0, false);
                break;
            case CMD_Open_torpedo_tube:
                SelectTubes(true, p1);
                break;
            case CMD_Close_torpedo_tube:
                SelectTubes(false, p1);
                break;
            case CMD_Open_sel_torpedo_tube:
                SelectTubes(true, -1);
                break;
            case CMD_Close_sel_torpedo_tube:
                SelectTubes(false, -1);
                break;
            case CMD_Toggle_open_close_torpedo_tube:
                ExecuteCmd(tdc->IsTubeOpen(p1) ? CMD_Close_torpedo_tube : CMD_Open_torpedo_tube, p1, 0, 0);
                break;
            case CMD_Fire_torpedo:
                if (FireTorpedo())
                    GetCommandsSim()->m_gameInfo->m_bTorpedoFired = true;
                break;
            case CMD_Activate_deckgun:
                if (SelectGunCompartment(m_sub, 7))
                    return 1;
                break;
            case CMD_Activate_flakgun:
                if (SelectGunCompartment(m_sub, 9))
                    return 1;
                break;
            case CMD_Activate_A01gun:
                if (SelectGunCompartment(m_sub, 10))
                    return 1;
                break;
            case CMD_Activate_A02gun:
                if (SelectGunCompartment(m_sub, 11))
                    return 1;
                break;
            case CMD_Deactivate_gun:
                ReleaseSelection();
                break;
            case CMD_Fire_gun:
                FireGun();
                break;
            case CMD_Select_torpedo_tube:
                tdc->SelectTube(p1, true);
                break;
            case CMD_Select_tube_1:
                ExecuteCmd(CMD_Select_torpedo_tube, 1, 0, 0);
                break;
            case CMD_Select_tube_2:
                ExecuteCmd(CMD_Select_torpedo_tube, 2, 0, 0);
                break;
            case CMD_Select_tube_3:
                ExecuteCmd(CMD_Select_torpedo_tube, 3, 0, 0);
                break;
            case CMD_Select_tube_4:
                ExecuteCmd(CMD_Select_torpedo_tube, 4, 0, 0);
                break;
            case CMD_Select_tube_5:
                ExecuteCmd(CMD_Select_torpedo_tube, 5, 0, 0);
                break;
            case CMD_Select_tube_6:
                ExecuteCmd(CMD_Select_torpedo_tube, 6, 0, 0);
                break;
            case CMD_Cycle_torp_tube:
                tdc->CycleTube(-1);
                break;
            case CMD_Cycle_fore_torp_tube:
                tdc->CycleTube(0);
                break;
            case CMD_Cycle_aft_torp_tube:
                tdc->CycleTube(1);
                break;
            case CMD_Set_TDC_bearing:
                tdc->SetBearing(*(float *)&p1, true, false);
                break;
            case CMD_Set_TDC_target_range:
                tdc->SetRange(*(float *)&p1, true, false);
                break;
            case CMD_Set_TDC_angle_on_bow:
                tdc->SetAoB(*(float *)&p1, true, false);
                break;
            case CMD_Set_TDC_target_speed:
                tdc->SetSpeed(*(float *)&p1, true, false);
                break;
            case CMD_Set_tgt_sel_value:
                tdc->SetF70(*(float *)&p1);
                break;
            case CMD_Set_salvo_mode:
                tdc->SetManualMode(*(float *)&p1 >= 0.5f);
                break;
            case CMD_Set_spread_angle:
                tdc->SetF5c(*(float *)&p1 * 0.017453292f);
                break;
            case CMD_Select_single_tube_index:
                tdc->SelectTubeKey(FloatToIndex(*(float *)&p1));
                break;
            case CMD_Select_salvo_tube_index:
                tdc->SelectSalvo(FloatToIndex(*(float *)&p1));
                break;
            case CMD_Set_torpedo_depth:
                tdc->SetTorpDepth(*(float *)&p1, true);
                break;
            case CMD_Set_torpedo_speed:
                tdc->SetTorpRunSpeed(tdc->GetSpeedTableEntry(FloatToIndex(*(float *)&p1)), true);
                break;
            case CMD_Set_torpedo_pistol:
                CP_SUBCMD_SET_PISTOL(tdc, FloatToIndex(*(float *)&p1));
                break;
            case CMD_Set_torpedo_straight_run:
                tdc->SetStraightRun(*(float *)&p1);
                break;
            case CMD_Set_torpedo_2nd_gyroangle:
                tdc->SetTorpedoSpread(*(float *)&p1);
                break;
            case CMD_Set_torpedo_leg_length:
                tdc->SetTorpedoParam8c(*(float *)&p1);
                break;
            case CMD_Set_torpedo_pattern_angle:
                tdc->SetTorpedoParam94(*(float *)&p1);
                break;
            case CMD_Rise_whole_periscope:
                if (m_sub->m_pParts[0])
                    m_sub->Message(3, 0, 0x41a00000);   // 20.0f
                break;
            case CMD_Lower_whole_periscope:
                if (m_sub->m_pParts[0])
                    m_sub->Message(3, 0, 0);
                break;
            case CMD_Stop_periscope:
                if (m_sub->m_pParts[0]) {
                    float h = ((void)0, m_sub->m_pParts[0]->GetHeight(false));
                    m_sub->Message(3, 0, *(unsigned int *)&h);
                }
                break;
            case CMD_Rise_periscope:
                ExecuteCmd(CMD_Rise_whole_periscope, 0, 0, 0);
                SendCommand(CMD_Stop_periscope, 0, 0, 0);
                break;
            case CMD_Lower_periscope:
                ExecuteCmd(CMD_Lower_whole_periscope, 0, 0, 0);
                SendCommand(CMD_Stop_periscope, 0, 0, 0);
                break;
            case CMD_Rise_whole_obs_periscope:
                if (m_sub->m_pParts[1])
                    m_sub->Message(3, 1, 0x41a00000);   // 20.0f
                break;
            case CMD_Lower_whole_obs_periscope:
                if (m_sub->m_pParts[1])
                    m_sub->Message(3, 1, 0);
                break;
            case CMD_Stop_obs_periscope:
                if (m_sub->m_pParts[1]) {
                    float h = ((void)0, m_sub->m_pParts[1]->GetHeight(false));
                    m_sub->Message(3, 1, *(unsigned int *)&h);
                }
                break;
            case CMD_Rise_obs_periscope:
                ExecuteCmd(CMD_Rise_whole_obs_periscope, 0, 0, 0);
                SendCommand(CMD_Stop_obs_periscope, 0, 0, 0);
                break;
            case CMD_Lower_obs_periscope:
                ExecuteCmd(CMD_Lower_whole_obs_periscope, 0, 0, 0);
                SendCommand(CMD_Stop_obs_periscope, 0, 0, 0);
                break;
            case CMD_Rise_snorkel:
                if (m_sub->m_pParts[5]) {
                    m_sub->m_pParts[5]->SetHeight(m_sub->m_pParts[5]->m_fExtendedHeight, false);
                    ShowMessage(0, 0x113f, -1, 0, false);
                } else
                    ShowMessage(0, 0x1141, -1, 0, false);
                break;
            case CMD_Lower_snorkel:
                if (m_sub->m_pParts[5]) {
                    m_sub->m_pParts[5]->SetHeight(0.0f, false);
                    ShowMessage(0, 0x1140, -1, 0, false);
                } else
                    ShowMessage(0, 0x1141, -1, 0, false);
                break;
            case CMD_Toggle_snorkel: {
                obj_Extensible *snorkel = m_sub->m_pParts[5];
                SendCommand((snorkel && snorkel->m_fCurrent != 0.0f && !(snorkel->m_fWanted < snorkel->m_fCurrent)
                             ? CMD_Lower_snorkel : CMD_Rise_snorkel) | CMDF_CREW, 0, 0, 0);
                break;
            }
            case CMD_Deckgun_camera:
                SendCommand(CMD_Activate_deckgun, 0, 0, 0);
                break;
            case CMD_Flakgun_camera:
                SendCommand(CMD_Activate_flakgun, 0, 0, 0);
                break;
            case CMD_A01gun_camera:
                SendCommand(CMD_Activate_A01gun, 0, 0, 0);
                break;
            case CMD_A02gun_camera:
                SendCommand(CMD_Activate_A02gun, 0, 0, 0);
                break;
            case CMD_Cycle_flak_cam:
                NextGunCamera();
                break;
            case CMD_WP_Identify_target:
                if (!GetGameplaySettings()->m_bSwitch[16])
                    ResetContactDisplayInfo(g_pSourceContact);
                break;
            case CMD_WP_Solution_to_target:
                if (!GetGameplaySettings()->m_bSwitch[16]) {
                    g_pSubWeapon->UpdateTDC(true);
                    g_pSubWeapon->m_pTDC->ApplyObservation(false, false);
                }
                break;
            case CMD_WP_Fire_torpedo:
                ExecuteCmd(CMD_Fire_torpedo, p1, p2, p3);
                break;
            case CMD_Toggle_TDC_autoupdate:
                tdc->SetLock(2);
                break;
            case CMD_Rig_for_silent_running: {
                m_bSilentRunning = true;
                if (m_sub->m_pRecs->m_fOrder > 0.0f)
                    ExecuteCmd(CMD_Ahead_slow, 0, 0, 0);
                if (m_sub->m_pRecs->m_fOrder < 0.0f)
                    ExecuteCmd(CMD_Back_slow, 0, 0, 0);
                CMessageFinder finder(0x900fde93, 1, 0);
                utl::FullHSweep::Sweep((sObject *)m_sub->target, &finder, 0, 0x1d);
                break;
            }
            case CMD_Secure_from_silent_running: {
                m_bSilentRunning = false;
                CMessageFinder finder(0x900fde93, 0, 0);
                utl::FullHSweep::Sweep((sObject *)m_sub->target, &finder, 0, 0x1d);
                break;
            }
            case CMD_Toggle_silent_running:
                SendCommand(m_bSilentRunning ? CMD_Secure_from_silent_running | CMDF_CREW : CMD_Rig_for_silent_running | CMDF_CREW, 0, 0, 0);
                break;
            case CMD_Report_time_to_turn:
                ReportTimeToTurn();
                break;
            case CMD_Report_time_to_course_end:
                ReportTimeToCourseEnd();
                break;
            case CMD_Report_range_to_course_end:
                ReportRangeToCourseEnd();
                break;
            case CMD_Report_depth_under_keel:
                if (*(float *)&p1 < 1000.0f)
                    ShowMessage2f(1, 0x1261, -1, *(float *)&p1, 0);
                else
                    ShowMessage2f(1, 0x1262, -1, 1000.0f, 0);
                break;
            case CMD_Get_depth_under_sub_keel: {
                float depth = ReportDepthUnderKeel();
                if (!p1) {
                    *(float *)&p1 = (float)fabs(depth);
                    SendCommand(CMD_Report_depth_under_keel | CMDF_CREW, p1, 0, 0);
                }
                break;
            }
            case CMD_Return_to_course:
                if (m_sub->m_pRecs->m_fOrder == 0.0f)
                    ExecuteCmd(CMD_Ahead_standard, 0, 0, 0);
                ShowMessage(1, 0x1272, -1, 0, false);
                break;
            case CMD_Deploy_decoys:
                if (m_sub->m_pDecoys && m_sub->m_pDecoys->Fire() == 0)
                    ShowMessage(0, 0x113d, -1, 0, false);
                else
                    ShowMessage(0, 0x113e, -1, 0, false);
                break;
            case CMD_WA_Engage_target:
                ManGun((sUnitContact *)p1);
                break;
            case CMD_Radar_one_sweep:
            case CMD_Radar_continuous_sweep:
                if (g_pSubWeapon->m_pRadarStation && !g_pSubWeapon->m_pRadarStation->IsRadarOn())
                    (g_pSubWeapon ? g_pSubWeapon->m_pRadarStation : 0)->ToggleRadar();
                break;
            case CMD_Radar_turn_off:
                if (g_pSubWeapon->m_pRadarStation && g_pSubWeapon->m_pRadarStation->IsRadarOn())
                    (g_pSubWeapon ? g_pSubWeapon->m_pRadarStation : 0)->ToggleRadar();
                break;
            case CMD_Activate_radar:
                if (g_pSubWeapon->m_pRadarStation)
                    g_pSubWeapon->m_pRadarStation->SetRadarActive(true);
                break;
            case CMD_Deactivate_radar:
                if (g_pSubWeapon->m_pRadarStation)
                    g_pSubWeapon->m_pRadarStation->SetRadarActive(false);
                break;
            case CMD_Radar_toggle_on_off:
                STAB_DO(if (!g_pSubWeapon->m_pRadarStation) break) g_pSubWeapon->m_pRadarStation->ToggleRadar();   // UI-26: as the radar cases above
                break;
            case CMD_Radar_toggle_sweep_focus:
                STAB_DO(if (!g_pSubWeapon->m_pRadarStation) break) g_pSubWeapon->m_pRadarStation->ToggleAutoSweep();   // UI-26: as the radar cases above
                break;
            case CMD_Radar_toggle_range:
                STAB_DO(if (!g_pSubWeapon->m_pRadarStation) break) g_pSubWeapon->m_pRadarStation->NextRadarRange();   // UI-26: as the radar cases above
                break;
            case CMD_Radar_rotate:
                STAB_DO(if (!g_pSubWeapon->m_pRadarStation) break) g_pSubWeapon->m_pRadarStation->SetDirection(*(float *)&p1);   // UI-26: as the radar cases above
                break;
            case CMD_Precise_range_to_contact:
                ReportTargetRange(true, true);
                break;
            case CMD_Sonar_ping:
            case CMD_Estimate_range_to_contact:
                ReportTargetRange(false, true);
                break;
            }
            return 0;
        }
    }
    return -1;
}

// FUNCTION: SH3 0x00513980
/* SubCmd::Execute() (SubCmd.h) */

// A3-G2-21 (for SoundCmd.cpp's dive alarm): true when SubCmd::ExecuteCmd's CMD_Crash_dive case does nothing, i.e.
// the crash depth is not below the boat (the same sub, settings and test as there).  No boat: false (the original).
bool StabCrashDiveRefused()
{
    unit_Submarine *sub = g_pSubWeapon ? (unit_Submarine *)g_pSubWeapon->GetSelectionB() : 0;
    if (!sub)
        return false;
    CSubmarine *settings = GetOwnSubmarine();
    float depth = settings ? settings->m_fCrashDepth : 70.0f;
    if (SH3MOD_FILTERING(SH3F_CRASH_DIVE_DEPTH))
        depth = ModCrashDepth(sub, depth);
    return !(depth > sub->m_fGCHeight - sub->m_Frame.t[1]);
}

#if defined(SH3MOD_ENABLED)
#include "../../Menu/Gui/GuiDials.h"   // g_pGuiDials (the depth gauge)
// GetBoatState (the mod API, step 8 WP6): the player's submarine as ModCrashDepth and StabCrashDiveRefused see it.
bool SubCmdBoatState(SH3BoatState *out)
{
    unit_Submarine *sub = g_pSubWeapon ? (unit_Submarine *)g_pSubWeapon->GetSelectionB() : 0;
    CGameSim *game = GetGame();
    if (!sub || !game || !game->m_loader || !game->m_player || !game->m_terrain || !game->m_terrain->m_tiles)
        return false;
    sObject *a = (sObject *)game->m_loader->root;
    sObject *b = (sObject *)game->m_player;
    double x, z;
    WrapMapPosition(b->local.t[0], b->local.t[2], a->local.t[0], a->local.t[2], &x, &z);
    out->keelDepth = sub->m_fGCHeight - sub->m_Frame.t[1];
    out->seaFloorDepth = -game->m_terrain->m_tiles->GetHeight(x, z);
    out->gaugeDepth = g_pGuiDials ? g_pGuiDials->m_values[0] : 0.0f;
    if (CSubmarine *s = GetOwnSubmarine()) {
        out->periscopeDepth = s->m_fPeriscopeDepth;
        out->snorkelDepth = s->m_fSnorkelDepth;
        out->surfaceDepth = s->m_fSurfaceDepth;
        out->maxDepth = s->m_fMaxDepth;
        out->crashDepth = s->m_fCrashDepth;
        out->torpedoLaunchMaxDepth = s->m_fTorpLaunchMaxDepth;
    }
    return true;
}
#endif
