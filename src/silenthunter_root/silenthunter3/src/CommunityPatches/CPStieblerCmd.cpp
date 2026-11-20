// CPStieblerCmd.cpp -- Stiebler 4C commands / UI (work package WP7, docs/community-patches/PLAN.md section 2):
// the Shift+M / Shift+N hot keys, the "Request new patrol orders" button, stiebler.minimum_tc,
// stiebler.surrender, the OK-dialog / BdU-radio helpers, stiebler.helper.mission_reset; and, because their
// hooks sit in WP7's files, tycho.mouse_sensitivity and gwx.stopwatch_activation.
//
// Credits: Stiebler (4C: hot keys, Minimum TC, Surrender option, mission reset), Tycho (Sh3 Patch v3: the
// mouse sensitivity group), the GWX team (stopwatch activation).  Re-implemented from the documented logic
// (docs/community-patches/INVENTORY.md, "Stiebler A", "Tycho v3 and GWX"); no patch code is copied.  The
// pure parts are in CPStieblerCmdCalc.cpp.
#ifdef CP_ENABLED
#include <windows.h>
#include <string.h>
#include <stddef.h>
#include "../Kernel/Kernel.h"               // Random32
#include "../Utils/Utils.h"                 // GetTimeComprManager
#include "../Menu/Gui/GuiDials.h"
#include "CommunityPatches.h"
#include "CPHooks.h"
#include "CPHsieCore.h"
#include "CPStieblerCmd.h"

// ---- game objects (declared as in the game's own headers, reduced to the members used here)
class CGameSim;
extern CGameSim* g_pSim;                    // 0x554a88 (Mission/MisUnitsConfig.h)
class CPageMessage                          // SH3/Pages/PageMessage.h
{
public:
    void ShowOK(char* title, char* text);   // 0x43dd20
};
extern CPageMessage* g_pExitPrompt_r3;      // 0x54499c (SH3/Game.cpp)
char* GetMenuString(int id);                // 0x403ed0 (SH3/Game.cpp)
class CLogbook;
class CRadioReports                         // Menu/RadioReports.cpp
{
public:
    void ShowRadioMessage(CGameSim* sim, CLogbook* log, char* text, bool sound, char* from, char* title);   // 0x4917d0
};
extern CRadioReports* g_pRadioReports;      // 0x55408c
class CGameInfoTorpedo                      // game/GameInfoSensor.h
{
public:
    static CGameInfoTorpedo* s_current;     // 0x5fefc8 the torpedo the stopwatch follows
};
class CMenuInput;
extern CMenuInput g_MenuInput;              // 0x565560 (menubase/menuruntime.h; m_modal +0xae4)
struct SCrewRec;
extern SCrewRec g_crew[];                   // 0x5f6238 (121 records of 0xe4 bytes)

namespace
{
struct CpSimView                            // CGameSim (game/scene.h, SH3/GameShared.h)
{
    char _pad000[0xc4];
    char* m_loader;                         // +0x0c4 CSceneLoader
    char _pad0c8[0x7ec - 0xc8];
    void* m_units;                          // +0x7ec CMisUnitsConfig
    char _pad7f0[0x82c - 0x7f0];
    SYSTEMTIME m_time;                      // +0x82c game time
    void* m_career;                         // +0x83c CGameInfo
};
typedef char CpSimViewCareer[offsetof(CpSimView, m_career) == 0x83c ? 1 : -1];
inline CpSimView* Sim() { return (CpSimView*)g_pSim; }

// The player boat's CColisionableObject (SH3Collisions/ColisionableObject.h): +0xb4 the full hit points,
// +0xb8 the remaining ones (m_fMaxHitPoints), reached as the patches do: loader +0x2240 -> +0x24 -> +0x4c.
struct CpHullView
{
    char _pad[0xb4];
    float m_full;                           // +0xb4
    float m_remaining;                      // +0xb8
};
CpHullView* PlayerHull()
{
    if (!g_pSim || !Sim()->m_loader)
        return 0;
    char* a = *(char**)(Sim()->m_loader + 0x2240);
    if (!a)
        return 0;
    char* b = *(char**)(a + 0x24);
    return b ? *(CpHullView**)(b + 0x4c) : 0;
}

void* MenuModal()
{
    return *(void**)((char*)&g_MenuInput + 0xae4);
}

// stiebler.surrender: the final-page results, rolled once per sequence (POD; reset per scene / mission).
struct SurrenderPage
{
    float elapsed;                          // game seconds since the patrol report started the sequence
    bool  crewDone;
    int   survivors, dead;
    bool  headingRolled;
    bool  savedByUboat;
};
SurrenderPage s_page;

void ResetSurrenderPage()
{
    memset(&s_page, 0, sizeof(s_page));
}

const char kAbandoning[] = "Abandoning U-boat";         // Stiebler's texts (.pconst 0x63d03c..)
const char kDestroyed[] = "U-boat destroyed ";          // 17 characters
const char kSavedByAllies[] = "Saved by Allies";
const char kSavedByUboat[] = "Saved by U-boat";

// Stiebler 4C: CountCrew (0x63868a): crew records with a name, a compartment and Morale (+0x50) == 0 (as
// an integer).  FixSurrenderCrewTest: instead the men already lost before the surrender, HealthStatus (+0x58)
// == 2 (SCrewRec::kind, game/gameinfo_decls.h m_58; 0 fit, 1 wounded, 2 lost as in CountCrewGrades), so that
// only living crew (fit or wounded) can survive.  Counted when the sequence starts (the patrol report).
int CountSurrenderExcluded()
{
    int n = 0;
    for (int i = 0; i < 121; i++) {
        const char* r = (const char*)g_crew + i * 0xe4;
        if (cp::stiebler::SurrenderCrewExcludedOf(g_cp.stiebler.fixSurrenderCrewTest, i, r[0],
                *(const int*)(r + 0x38), *(const int*)(r + 0x58), *(const int*)(r + 0x50)))
            n++;
    }
    return n;
}

// Stiebler 4C: the Shift+N toggle (0x638abd)
void ToggleMinimumTC()
{
    if (!g_cp.stiebler.minimumTC)
        return;
    g_cps.stiebler.minimumTCOn ^= 1;
    cp::stiebler::ShowOK(0, cp::stiebler::MenuString(g_cps.stiebler.minimumTCOn == 1 ? 4997 : 4998));
}
} // namespace

namespace cp
{
namespace stiebler
{
void* MissionUnits()
{
    return g_pSim ? Sim()->m_units : 0;
}

void* Career()
{
    return g_pSim ? Sim()->m_career : 0;
}

int GameYear()
{
    return g_pSim ? Sim()->m_time.wYear : 0;
}

const char* MenuString(int id)
{
    return GetMenuString(id);
}

// Stiebler 4C: stiebler.helper.show_ok_dialog (inline idiom of the caves)
void ShowOK(const char* title, const char* text)
{
    if (!g_pExitPrompt_r3 || !text || !text[0])
        return;
    g_pExitPrompt_r3->ShowOK((char*)title, (char*)text);
}

// Stiebler 4C: stiebler.helper.bdu_radio_message (0x638d6f).  The patch calls with a garbage `this`
// (ShowRadioMessage does not use it); here the game's g_pRadioReports.
void BdURadio(const char* text)
{
    char* units = (char*)MissionUnits();
    if (!units || !g_pRadioReports || !text || !text[0])
        return;
    g_pRadioReports->ShowRadioMessage(g_pSim, (CLogbook*)(units + 0x27d8), (char*)text, false,
                                      (char*)MenuString(0x1061), 0);
}
} // namespace stiebler

namespace hooks
{

// Stiebler 4C: the CGameInput::PutChar cave (0x638a91): a queued 'M' / 'N' in the 3D game.  The character
// stays queued (an edit box still gets it); FixHotKeysInTextEntry ignores it while a menu item holds the
// input (an edit box being edited, a pressed button).
void StieblerHotKey(int c)
{
    if (!g_cp.general.enabled || !g_pGuiDials)
        return;
    if (g_cp.stiebler.fixHotKeysInTextEntry && MenuModal())
        return;
    if (c == 'M')
        RequestNewGrid();
    else if (c == 'N')
        ToggleMinimumTC();
}

// Tycho v3: tycho.mouse_sensitivity (the .rdata constant 1/600 of CGameInput::Update divided by N; GWX 2)
float MouseScale(float vanilla)
{
    float n = g_cp.tycho.mouseSlowdown;
    return n > 1.0f ? vanilla / n : vanilla;
}

// Stiebler 4C: the MenuButton::Action cave (0x638af9), before the parent gets the release message.
void MenuButtonReleased(unsigned id)
{
    if (id == 0x3F290006)
        RequestNewGrid();
}

// GWX: gwx.stopwatch_activation (the MenuStatBmpArray::Action cave 0x51cf8c)
void StatBmpArrayReleased(unsigned id)
{
    if (g_cp.gwx.stopwatchActivationId == 0 || id != (unsigned)g_cp.gwx.stopwatchActivationId)
        return;
    if (g_pGuiDials) {
        g_pGuiDials->Toggle();
        CGameInfoTorpedo::s_current = 0;
    }
}

// Stiebler 4C: stiebler.helper.mission_reset (the CGame::ClearSlots cave 0x6382a1; ClearSlots runs only from
// SetupSlots in EnterGame): the surrender state here, the smoke timer and the CAM counter in WP8's part.
void StieblerEnterGame()
{
    if (!g_cp.general.enabled)
        return;
    g_cps.stiebler.surrenderState = 0;
    g_cps.stiebler.surrenderFinalPage = 0;
    g_cps.stiebler.surrenderArmed = 0;
    ResetSurrenderPage();
    StieblerSimOnEnterGame();
}

void StieblerCmdOnSceneLoad()
{
    ResetSurrenderPage();
}

// Stiebler 4C: stiebler.minimum_tc enforcement (0x6389c1, every exit of CGameSim::Action).  GWX gates it on
// the Reduce-'Ship Sighted' switch (FixMinimumTCGate = 0); fixed, the MinimumTC key alone.
void MinimumTCEnforce()
{
    bool gate = g_cp.stiebler.fixMinimumTCGate ? g_cp.stiebler.minimumTC : g_cp.stiebler.reduceShipSighted;
    if (!gate || g_cps.stiebler.minimumTCOn != 1 || !GetTimeComprManager())
        return;
    core::TimeComprState* t = core::TimeCompr();
    stiebler::MinimumTCOf(&t->compr, &t->prevMax, &t->max, g_cp.stiebler.minimumTCValue);
}

// Stiebler 4C: the abandon countdown (in the patch in the MenuStaticText::Draw cave 0x638428, on the minute
// of day; FixSurrenderTimer counts the game time of the frames instead).  When it runs out the hull is set
// to 2 hit points: the boat is lost.
void StieblerCmdSceneFrame(float gameSeconds)
{
    if (!g_cp.stiebler.surrenderOption || !g_cps.stiebler.surrenderState || !g_cps.stiebler.surrenderArmed)
        return;
    int minutes = g_cp.stiebler.surrenderScuttleMinutes;
    bool due;
    if (g_cp.stiebler.fixSurrenderTimer) {
        s_page.elapsed += gameSeconds;
        due = stiebler::ScuttleDueByTimeOf(s_page.elapsed, minutes);
    } else {
        due = stiebler::ScuttleDueByMinuteOf(core::MinuteOfDay(), g_cps.stiebler.surrenderStartMinute, minutes);
    }
    if (!due)
        return;
    CpHullView* h = PlayerHull();
    if (h)
        h->m_remaining = 2.0f;
    g_cps.stiebler.surrenderArmed = 0;
}

// Stiebler 4C: the arming (MisCmd::ReportContact caves 0x6386fa / 0x6386da, ExecuteCmd case index 1 =
// CMD_Report_nearest_radio_contact, GWX's "Abandon" button).
void SurrenderArm()
{
    if (g_cp.stiebler.surrenderOption)
        g_cps.stiebler.surrenderArmed = 1;
}

// Stiebler 4C: the SendPatrolReport cave (0x638300) before the torpedo line is appended.  The patch first
// restores the global menu strings it patched on the last final page; ours are copies (nothing to restore).
void SurrenderPatrolReport(char* line)
{
    if (!g_cp.stiebler.surrenderOption)
        return;
    g_cps.stiebler.surrenderState = 0;
    if (!g_cps.stiebler.surrenderArmed)
        return;
    CpHullView* h = PlayerHull();
    g_cps.stiebler.surrenderHullPercent = h && h->m_full != 0.0f ? h->m_remaining / h->m_full * 100.0f : 100.0f;
    g_cps.stiebler.surrenderState = 1;
    g_cps.stiebler.surrenderFinalPage = 0;
    g_cps.stiebler.surrenderStartMinute = (unsigned short)core::MinuteOfDay();
    ResetSurrenderPage();
    if (line)
        strcpy(line, kAbandoning);
    g_cps.stiebler.surrenderDead = (unsigned short)CountSurrenderExcluded();    // the patch's g_63f021 count
    stiebler::ShowOK(0, stiebler::MenuString(566));     // "Scuttling charges set! ..."
}

// Stiebler 4C: the final page (the MenuStaticText::Draw cave 0x638428 rewrote the drawn global strings; here
// CPageFinal asks for each text).  Title 561-563 "U-boat destroyed by ..." -> "Abandoning U-boat" (without
// FixLanguageIndependentText: recognised by the English "U-boat destroyed " prefix, as the patch); heading 584
// "Mission Summary" -> "Saved by U-boat" / "Saved by Allies" (rolled once, against the hull percent).
const char* SurrenderFinalText(int stringId, const char* text)
{
    if (!g_cp.stiebler.surrenderOption || !g_cps.stiebler.surrenderState)
        return text;
    bool title;
    if (g_cp.stiebler.fixLanguageIndependentText) {
        title = stringId >= 561 && stringId <= 563;
    } else {
        title = text != 0;
        for (int i = 0; title && i < 17; i++)
            title = text[i] == kDestroyed[i];
    }
    if (title) {
        if (g_cps.stiebler.surrenderState == 1) {
            g_cps.stiebler.surrenderState = 2;
            g_cps.stiebler.surrenderFinalPage = 1;
        }
        return g_cps.stiebler.surrenderState == 2 ? kAbandoning : text;
    }
    if (stringId == 584 && g_cps.stiebler.surrenderState == 2) {
        if (!s_page.headingRolled) {
            s_page.savedByUboat = stiebler::SavedByUboatOf(Random32(), g_cps.stiebler.surrenderHullPercent);
            s_page.headingRolled = true;
            g_cps.stiebler.surrenderArmed = 0;
        }
        return s_page.savedByUboat ? kSavedByUboat : kSavedByAllies;
    }
    return text;
}

// Stiebler 4C: RewriteCrewLine (0x638591): survivors = a random fraction of the crew, wounded 0, the rest
// dead.  The patch takes the start-crew total from the line's first triple; the end triple has the same
// total, which is what this hook gets.  It excludes the crew counted at the start (CountSurrenderExcluded):
// the patch's Morale (+0x50) test, or with FixSurrenderCrewTest the men already lost, who are part of the
// end-crew dead count (so at most that many are excluded).
void SurrenderFinalCrew(int* healthy, int* wounded, int* dead)
{
    if (!g_cp.stiebler.surrenderOption || g_cps.stiebler.surrenderState != 2 || !healthy || !wounded || !dead)
        return;
    if (!s_page.crewDone) {
        int total = *healthy + *wounded + *dead;
        int excluded = stiebler::SurrenderExcludedOf(g_cp.stiebler.fixSurrenderCrewTest,
                                                     g_cps.stiebler.surrenderDead, *dead);
        stiebler::SurvivorSplitOf(total, excluded, Random32(), &s_page.survivors, &s_page.dead);
        g_cps.stiebler.surrenderStartTotal = (unsigned short)total;
        g_cps.stiebler.surrenderSurvivors = (unsigned short)s_page.survivors;
        s_page.crewDone = true;
    }
    *healthy = s_page.survivors;
    *wounded = 0;
    *dead = s_page.dead;
}

} // namespace hooks
} // namespace cp
#endif
