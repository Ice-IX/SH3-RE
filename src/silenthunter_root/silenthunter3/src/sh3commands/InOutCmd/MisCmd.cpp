#define INOUTCMD_CLASS_NAME_ARG  // (opt-in of SH3Commands.h as KeyCmd.cpp / CameraCmd.cpp: MisCmdClass takes its name from g_MisCmdClass; fableL7)  MisCmd.cpp -- mission command handler (contact / radio reports, automatic
// weather and speed announcements).  Reconstructed; addresses refer to the
// vanilla 1.4b sh3.exe.
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <float.h>
#include "MisCmd.h"

// Referenced by SH3Commands.cpp (g_CmdModules) to link this module.
int g_MisCmdLink;

// FUNCTION: SH3 0x0051bbe0  dynamic initializer
// FUNCTION: SH3 0x0051cf00  atexit destructor
MisCmdClass g_MisCmdClass("MisCmd");  // the name from here: its literal is the last of the object's .rdata (sh3.exe 0x53235c), as in every command object

// Runtime class (DECLARE_INOUTCMD_CLASS in MisCmd.h):
// FUNCTION: SH3 0x005139a0
// MisCmdClass::GetClassID
// FUNCTION: SH3 0x005139b0
// MisCmdClass::IsKindOf
// FUNCTION: SH3 0x00514280
// MisCmdClass::CreateInstance
// FUNCTION: SH3 0x00513a60
/* MisCmdClass::`scalar deleting destructor' = ??_GMisCmdClass(unsigned int), ICF-folded: shared by all handler runtime classes */

// Inline members (MisCmd.h).  MisCmd's own scalar deleting destructor is the
// ICF-folded InOutCmd one (0x517570, annotated in AI_SM_Actions.cpp).
// FUNCTION: SH3 0x00513a80
// MisCmd::IsKindOf
// FUNCTION: SH3 0x00514590
// MisCmd::Execute

// FITTED (emission order): the inline helpers are declared here and defined at the end of the
// file, so their users (ReportContact .. SendPatrolReport) are end-phase functions behind
// `??_GMisCmdClass`, which heads the end phase: sh3.exe has Reset, CheckClosestContacts | ??_G,
// IsKindOf, ReportContact .. (helpers in a precompiled header give the same order).
inline CGameInterface *CmdInterface();
inline void ShowGameMessage(const char *text, int category);
inline double ContactDistance(const sContactPos &a, const sContactPos &b);
#ifdef CP_ENABLED                           // community-patch hooks (docs/community-patches/PLAN.md, WP5)
#include "../../CommunityPatches/CPHsieSensors.h"
#else                                       // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_MISCMD_REPORT_RANGE(vanilla, hundreds, inKm) vanilla
#define CP_MISCMD_SURRENDER_ARM()
#define CP_MISCMD_TC_MODE(category)             1
#endif
#include "../../Stability/Stability.h"
#include "../StabFmt.h"   // UI-12: the localised formats below are checked
#line 42
// FUNCTION: SH3 0x005139e0
void MisCmd::Reset()
{
    m_quietFrames = 300;
    sController::Reset();
}


// FUNCTION: SH3 0x005142e0
int MisCmd::ExecuteCmd(int cmd, int p1, int p2, int p3)
{
    if (!cmd)
        return -1;
    CGameInterface *gi = g_pGame->m_interface;
    switch (CMD_ID(cmd)) {
    case CMD_Repeat_last_report:
        {
            CLogText *last = 0;
            for (CLogText *e = gi->m_career->m_logbook.m_pFirst; e; e = e->next)
                if (e->m_nCateg == 4)
                    last = e;
            if (!last)
                break;
            gi->m_career->m_logbook.AddEntry((CLogEntry*)new(__FILE__, __LINE__) CLogText(last->m_pszText, last->m_pszTitle,
                last->m_nCateg, last->m_nDate, last->m_nTime, 0));
            return 0;
        }
    case CMD_Report_nearest_sound_contact:
        ReportContact(FindNearestContact(0x0C, 0), 4, 0x1330, 0x1331, false, false);
        break;
    case CMD_Report_nearest_warship_sound_contact:
        ReportContact(FindNearestContact(0x0C, IsSurfaceType), 4, 0x133a, 0x133b, false, false);
        break;
    case CMD_Report_nearest_radio_contact:
        ReportContact(FindNearestContact(0x40, 0), 3, 0x12c9, 0x12ca, true, true); CP_MISCMD_SURRENDER_ARM()
        break;
    case CMD_Send_contact_report:
        SendContactReport();
        return 0;
    case CMD_Send_patrol_report:
        SendPatrolReport();
        return 0;
    case CMD_Report_nearest_visual_contact:
        ReportContact(FindNearestContact(1, 0), 5, 0x1208, 0x1209, true, false);
        break;
    }
    return 0;
}

// FUNCTION: SH3 0x005139f0
void MisCmd::CheckClosestContacts()
{
    for (int i = 0; i < 5; i++) {
        sUnitContact *c = g_pContactsMgr->GetClosest(i);
        if (c) {
            GetTimeComprManager()->SetTimeCompr(CP_MISCMD_TC_MODE(i), 1.0f);
            int sent; STAB_DO(sent = 0)   // SH3A-32: SendGameMessage leaves it unset when the panel page is missing
            SendGameMessage(0x3f000000, 0xaaaa1003, 0x200, (unsigned)c, &sent);
            if (sent)
                g_pContactsMgr->ClearClosest(i);
        }
    }
}

MisCmd::MisCmd(sRuntimeInstance **list) : InOutCmd(list)
{
    for (int i = 0; i < 4; i++) m_weather[i] = 1.0f;   // (a loop: keeps the vptr store first)
    m_lastSpeed = 0; m_refSpeed = 0; m_unk5c = false; m_quietFrames = 0;
}

// FUNCTION: SH3 0x00513ab0
void MisCmd::ReportContact(sUnitContact *c, int category, int msg, int msgNone, bool shortForm, bool inKm)
{
    char buf[512] = "";
    if (c) {
        sUnitContact *own = g_pOwnContact;
        float bearing = BearingTo((CEarthCoords *)&own->pos, own->heading, (CEarthCoords *)&c->pos);
        float dist = (float)ContactDistance(own->pos, c->pos);
        if (!shortForm) {
            int type = c->unitType;
            bool submarine = type >= 100 && type <= 104;
            int typeMsg = 0x335 + (submarine ? 1 : 0);
            int speedMsg = g_ContactSettings.GetSpeedClass(fabs(c->speed), c->category, type) + 0x1090;
            int rangeMsg = g_ContactSettings.GetRangeClass(dist) + 0x1334;
            sContactPos *ownPos = &g_pOwnContact->pos;
            int aspectMsg = 0x348;
            if (IsBowAspect((CEarthCoords *)&c->pos, &c->heading, (CEarthCoords *)ownPos, 120.0f))
                aspectMsg = 0x349;
            else if (IsSternAspect((CEarthCoords *)&c->pos, &c->heading, (CEarthCoords *)ownPos, 120.0f))
                aspectMsg = 0x34a;
            char *aspect = g_MenuStrings.GetString(aspectMsg);
            char *speedName = g_MenuStrings.GetString(speedMsg);
            char *typeName = g_MenuStrings.GetString(typeMsg);
            char *fmt = g_MenuStrings.GetString(msg);
            if (StabOn()) {   // UI-12
                char *range_ = g_MenuStrings.GetString(rangeMsg);
                StabFmt(buf, sizeof(buf), fmt, "sssfs", StabSLen(typeName, speedName, aspect, range_), typeName, speedName, aspect, (double)bearing, range_);
            } else
            sprintf(buf, fmt, typeName, speedName, aspect, bearing, g_MenuStrings.GetString(rangeMsg));
        } else {
            float hundreds = (int)(dist * 0.01f);
            STAB_DO(StabFmt(buf, sizeof(buf), g_MenuStrings.GetString(msg), "ff", 0, (double)bearing, (double)CP_MISCMD_REPORT_RANGE(inKm ? hundreds * 0.1f : hundreds * 100.0f, hundreds, inKm))) STAB_ORIG(sprintf(buf, g_MenuStrings.GetString(msg), bearing, CP_MISCMD_REPORT_RANGE(inKm ? hundreds * 0.1f : hundreds * 100.0f, hundreds, inKm)))   // UI-12
        }
    } else {
        STAB_DO(StabFmtPlain(buf, g_MenuStrings.GetString(msgNone), sizeof(buf))) STAB_ORIG(strcpy(buf, g_MenuStrings.GetString(msgNone)))   // UI-12: NULL / longer than buf[512]
    }
    CGameInterface *gi = g_pGame->m_interface;
    gi->m_msgBox->PostLogMessage(buf, category, (CGameSimView *)gi, -1, false, 0);
}

// FUNCTION: SH3 0x00513d20
sUnitContact *MisCmd::FindNearestContact(unsigned int classMask, bool (*filter)(int unitType))
{
    double best = DBL_MAX;
    sUnitContact *nearest = 0;
    for (sUnitContact *c = g_pContactList; c; c = c->next) {
        if (!c->removed && c->category && c->category != 3 && (c->classMask & classMask)
            && (!filter || filter(c->unitType))) {
            double d = ContactDistance(g_pOwnContact->pos, c->pos);
            if (d < best) {
                best = d;
                nearest = c;
            }
        }
    }
    return nearest;
}

// FUNCTION: SH3 0x00514470
void MisCmd::CheckWeather()
{
    CGuiDials *p = g_pGuiDials;
    float weather[4] = { p->m_values[34], p->m_values[36], 1.0f - p->m_values[39], p->m_values[35] * 0.005f };
    if (m_quietFrames > 0) {
        m_weather[0] = weather[0];
        m_weather[1] = weather[1];
        m_weather[2] = weather[2];
        m_weather[3] = weather[3];
        return;
    }
    AnnounceWeather(0, weather[0], 0x1142, 0x1143, 0, 0);
    AnnounceWeather(1, weather[1], 0x1144, 0x1145, 0x114d, 0x1150);
    AnnounceWeather(2, weather[2], 0x1146, 0x1147, 0x114e, 0);
    AnnounceWeather(3, weather[3], 0x1148, 0x1149, 0x114f, 0);
}

// FUNCTION: SH3 0x00513df0
void MisCmd::AnnounceWeather(int index, float value, int msgDown, int msgFirst, int msgRise, int msgUnused)
{
    float levels[4] = { 0.05f, 0.1f, 0.25f, 0.5f };
    int i;
    for (i = 0; i < 4; i++) {
        if (m_weather[index] > levels[i] && value <= levels[i]) {
            char buf[512] = "";
            char *fmt = g_MenuStrings.GetString(i == 0 ? msgFirst : msgDown);
            STAB_DO(StabFmt(buf, sizeof(buf), fmt, "d", 0, (int)(levels[i] * 100.0f))) STAB_ORIG(sprintf(buf, fmt, (int)(levels[i] * 100.0f)))   // UI-12
            CmdInterface()->m_msgBox->PostLogMessage(buf, 0, (CGameSimView *)CmdInterface(), -1, false, 0);
            break;
        }
    }
    if (i <= 1)
        GetTimeComprManager()->SetTimeCompr(1, 1.0f);
    levels[0] = 0.5f;
    levels[1] = 0.75f;
    levels[2] = 1.0f;
    if (msgRise) {
        for (i = 0; i < 3; i++) {
            if (m_weather[index] < levels[i] - 0.01f && value >= levels[i] - 0.01f) {
                char buf[512] = "";
                char *fmt = g_MenuStrings.GetString(msgRise);
                STAB_DO(StabFmt(buf, sizeof(buf), fmt, "d", 0, (int)(levels[i] * 100.0f))) STAB_ORIG(sprintf(buf, fmt, (int)(levels[i] * 100.0f)))   // UI-12
                CmdInterface()->m_msgBox->PostLogMessage(buf, 0, (CGameSimView *)CmdInterface(), -1, false, 0);
                m_weather[index] = value;
                return;
            }
        }
    }
    m_weather[index] = value;
}

inline unsigned int RoundedBits(float x)
{
    float t = (x + 0.499f) + 8388608.0f;   // parentheses keep cl from folding the two constants (sh3.exe: fadd 0.499f, fadd 8388608.0f)
    return *(unsigned int *)&t & 0x7fffff;
}

// FUNCTION: SH3 0x00513fc0
void MisCmd::CheckSpeed()   // one `m_lastSpeed = speed` behind the inner if/else: c2 copies it into each arm, the else arm shares its load with the m_refSpeed store and `speed` stays in its frame slot (written once per arm it rides the x87 stack, 415 bytes)
{
    float speed = fabs(g_pGuiDials->m_values[0]);
    if (m_quietFrames > 0) {
        m_lastSpeed = speed;
        m_refSpeed = speed;
    } else {
        if (speed > m_lastSpeed) {
            if (speed - m_refSpeed > 3.0f && RoundedBits(speed * 0.1f) > RoundedBits(m_lastSpeed * 0.1f)) {
                int last = (int)(speed * 0.1f);
                for (int i = last; i <= last; i++) {
                    char buf[512] = "";
                    float knots = i * 10.0f;
                    STAB_DO(StabFmt(buf, sizeof(buf), g_MenuStrings.GetString(0x405), "f", 0, (double)knots)) STAB_ORIG(sprintf(buf, g_MenuStrings.GetString(0x405), knots))   // UI-12

                    sMessageData data;
                    data.type = -1;
                    data.value = (int)knots;
                    data.extra[0] = -1;
                    data.extra[1] = -1;
                    data.extra[2] = -1;
                    data.extra[3] = -1;
                    data.extra[4] = -1;
                    CmdInterface()->m_msgBox->PostLogMessage(buf, 0, (CGameSimView *)CmdInterface(), 9, i == last, (int *)&data);
                }
            }
        } else
            m_refSpeed = speed;
        m_lastSpeed = speed;
    }
}

// FUNCTION: SH3 0x00514180
void MisCmd::SendContactReport()
{
    if (g_pRadioReports->HasPendingReport()) {
        g_pRadioReports->SendContactReport((CGameSim *)g_pGame->m_interface);
        ShowGameMessage(g_MenuStrings.GetString(0x12cb), 3);
    } else {
        ShowGameMessage(g_MenuStrings.GetString(0x12cc), 3);
    }
}

// FUNCTION: SH3 0x00514200
void MisCmd::SendPatrolReport()
{
    if (g_pRadioReports->HasPendingReport()) {
        g_pRadioReports->SendPatrolReport((CGameSim *)g_pGame->m_interface);
        ShowGameMessage(g_MenuStrings.GetString(0x12cb), 3);
    } else {
        ShowGameMessage(g_MenuStrings.GetString(0x12cc), 3);
    }
}

// FUNCTION: SH3 0x00514560
void MisCmd::Update()
{
    if (g_pGuiDials) {
        CheckClosestContacts();
        CheckWeather();
        CheckSpeed();
    }
    if (m_quietFrames > 0)
        m_quietFrames--;
}

// The game interface the command messages are shown on (the SH3Commands
// controller's target).
inline CGameInterface *CmdInterface()
{
    return SH3Commands::s_pSH3Commands ? (CGameInterface *)SH3Commands::s_pSH3Commands->target : 0;
}

// Shows a message on the game interface.
inline void ShowGameMessage(const char *text, int category)
{
    CGameInterface *gi = g_pGame->m_interface;
    gi->m_msgBox->PostLogMessage(text, category, (CGameSimView *)gi, -1, false, 0);
}

// Distance between two contact positions.
inline double ContactDistance(const sContactPos &a, const sContactPos &b)
{
    double dx = a.x - b.x;
    double dy = a.y - b.y;
    double dz = a.z - b.z;
    return sqrt(dz * dz + dy * dy + dx * dx);
}
