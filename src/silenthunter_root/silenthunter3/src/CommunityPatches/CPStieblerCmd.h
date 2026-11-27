// CPStieblerCmd.h -- work package WP7 (docs/community-patches/PLAN.md section 2): the entry points of the
// Stiebler 4C commands / UI features whose hooks sit in WP7's own source files (SH3/input.cpp, SH3/Game.cpp,
// menubase/menucontrols.cpp, game/gameinfo.cpp, Mission/MisEvTrigObj.cpp), the community-patch form of
// their hook macros, and the pure computations of CPStieblerCmdCalc.cpp / CPPatrolGridCalc.cpp.
// (The entry points other packages call are declared in CPHooks.h, WP3.)
//
// Include it only under `#ifdef CP_ENABLED` (CPHooks.h: an #include takes one of cl's $L numbers); each
// host's `#else` branch defines the vanilla form of the macros (exactly the vanilla tokens, or nothing).
// Credits: Stiebler (4C), Tycho (Sh3 Patch v3: mouse sensitivity), the GWX team (stopwatch activation).
#ifndef CPSTIEBLERCMD_H
#define CPSTIEBLERCMD_H

#include "CPHooks.h"

#ifdef CP_ENABLED
// ---------------------------------------------------------------- the hook macros of WP7's host files
#define CP_INPUT_PUTCHAR(c)                 cp::hooks::StieblerHotKey(c);           // CGameInput::PutChar
#define CP_INPUT_MOUSE_SCALE(v)             cp::hooks::MouseScale(v)                // CGameInput::Update
#define CP_MENU_BUTTON_RELEASED(id)         cp::hooks::MenuButtonReleased(id),      // MenuButton::Action
#define CP_STATBMP_RELEASED(id)             cp::hooks::StatBmpArrayReleased(id),    // MenuStatBmpArray::Action
#define CP_ENTER_GAME()                     cp::hooks::StieblerEnterGame();         // CGame::EnterGame
#define CP_PATROL_READ(endYear, flotilla)   cp::hooks::NullGridPatrolRead(endYear, flotilla);   // ReadPatrolsFile
#define CP_NULL_GRID_ORDER(grid)            cp::hooks::NullGridOrder(&grid)         // UpdatePatrolOrders
#define CP_DATED_REPORT_25B                 DatedCrewReportFido     // CheckHullReports' report 0x25b (gameinfo.cpp)
#define CP_FIDO_KIND(kind)                  cp::hooks::FidoDamageReportKind(kind),  // UpdateMonitoring
#define CP_FIDO_AFTER_CONTACTS()            cp::hooks::FidoAfterContactsInRange();  // UpdateMonitoring

namespace cp
{
namespace hooks
{
// ---- CPStieblerCmd.cpp
void  StieblerHotKey(int c);                // a WM_CHAR queued by PutChar: Shift+M (patrol grid), Shift+N (minimum TC)
float MouseScale(float vanilla);            // tycho.mouse_sensitivity: the mouse-look scale 1/600 / MouseSlowdown
void  MenuButtonReleased(unsigned id);      // a button released under the mouse (0x3F290006: request new grid)
void  StatBmpArrayReleased(unsigned id);    // a stat-bitmap array released under the mouse (gwx.stopwatch_activation)
void  StieblerEnterGame();                  // stiebler.helper.mission_reset (where ClearSlots runs, CGame::EnterGame)
// ---- CPPatrolGrid.cpp
void  RequestNewGrid();                     // stiebler.change_patrol_grid request (Shift+M / the RO button)
void  NullGridPatrolRead(int endYear, int flotilla);   // stiebler.null_grid_fix: a [PATROL nnn] section was read
char* NullGridOrder(const char** grid);     // UpdatePatrolOrders: may install the null grid; returns the old *grid
} // namespace hooks

namespace stiebler
{
// ---- game accessors shared by CPStieblerCmd.cpp / CPPatrolGrid.cpp (defined in CPStieblerCmd.cpp); each
// tolerates missing objects (0 / no effect)
void* MissionUnits();                       // g_pSim->m_7ec, the CMisUnitsConfig
void* Career();                             // g_pSim->m_career, the CGameInfo
int   GameYear();                           // g_pSim->m_time.wYear
const char* MenuString(int id);             // GetMenuString(id) (0 when the string does not exist)
// stiebler.helper.show_ok_dialog: g_pExitPrompt_r3->ShowOK(title, text); nothing when text is empty
void  ShowOK(const char* title, const char* text);
// stiebler.helper.bdu_radio_message: a radio message "From: BdU" (string 4193) without sound in the
// mission's radio log (CMisUnitsConfig m_log2); nothing when text is empty
void  BdURadio(const char* text);

// ---- pure computations (no game data; unit-tested in src/tests/CommunityPatches)
// CPStieblerCmdCalc.cpp -------------------------------------------------- stiebler.minimum_tc
// Stiebler 4C 0x6389c1: when the requested TC is below minTC, the requested TC, the limit and the previous
// limit are all set to minTC (fields as cp::core::TimeComprState); true = changed.
bool  MinimumTCOf(float* compr, float* prevMax, float* max, float minTC);
// stiebler.surrender
// The 10-minute test of the patch on the 16-bit minute of day: (int16)(now - minutes) > (int16)start.
bool  ScuttleDueByMinuteOf(unsigned nowMinute, unsigned startMinute, int minutes);
// The fixed test (FixSurrenderTimer): more than `minutes` game minutes elapsed.
bool  ScuttleDueByTimeOf(float elapsedSeconds, int minutes);
// "Saved by U-boat" unless (rnd & 0xff) * 100/256 > hullPercent.
bool  SavedByUboatOf(unsigned rnd, float hullPercent);
// The end-crew split: survivors = round((rnd & 0xff) / 256 * (total - excluded)), halves to even; dead = the
// rest.  total - excluded is taken as 0 when negative (the patch's guard is dead code; see CPStieblerCmd.cpp).
void  SurvivorSplitOf(int total, int excluded, unsigned rnd, int* survivors, int* dead);
// The crew record test of the excluded count.  fix (FixSurrenderCrewTest): a man already lost before the
// surrender, i.e. a used record (name, compartment != -1) with HealthStatus (+0x58) == 2 (0 fit, 1 wounded,
// 2 lost: CountCrewGrades), record 1 (H.sie's saved state) skipped; 0 = the patch's test, Morale (+0x50)
// == 0 read as an integer.
bool  SurrenderCrewExcludedOf(bool fix, int index, char name0, int compartment, int healthStatus, int moraleBits);
// The number excluded from the survivor draw: fix: the lost count, at most the end-crew dead count (those men
// are part of it); 0 = the patch's count as it is.
int   SurrenderExcludedOf(bool fix, int count, int endDead);

// CPPatrolGridCalc.cpp ---------------------------------------------------- stiebler.change_patrol_grid
// The area (0..16) of the current order's first two letters (signed char compares as in the patch).
int   GridAreaOf(char a, char b);
// The four grids of an area (4 chars each, no NUL); fixTypo: "CF98" instead of "Cf98" in area 11.
const char* GridAreaTableOf(int area, bool fixTypo);
// The new grid: entry (rnd & 3) of the area's table, the next one (wrapping) while it equals `current`.
// bounded (A2-CPK-09: KRN-62 behind [Stability] Enabled): the compare stops at current's terminator; false = the
// v1.3 memcmp of 4 bytes
const char* PickGridOf(const char* current, unsigned rnd, bool fixTypo, bool bounded = true);
// The request's outcome (menu string id): 2921 already used, 2920 not done, 2924 fuel, 2922 denied, 2923 granted.
int   GridRequestOf(bool used, bool done, double fuel, double capacity, float minFuel, bool denied);
// The denial roll: chance 0, 0.25, 0.5, 0.75, 1 use (rnd & 3) < 4 * chance as the patch (Random32() & 3) < 1;
// other chances compare the low 24 bits.
bool  GridDenyOf(unsigned rnd, float chance);
// The reply is due: exactly `hours` hour-keys after the request (patch), or at least (FixPatrolGridReplyTiming).
bool  GridReplyDueOf(unsigned nowKey, unsigned requestKey, int hours, bool fixTiming);
// Writes the 4 grid characters over the "XXXX" of the BdU text (copied to buf, size n): the first "XXXX"
// (languageIndependent) or the 4 characters at offset 0x10, as the patch did for string 2923.
void  GridTextOf(char* buf, int n, const char* text, const char* grid, bool languageIndependent);
// ---------------------------------------------------------------------- stiebler.null_grid_fix
// The patch's ReadPatrolsFile reads: year class of an EndYear (19x2 -> 1, 19x5 -> 2, else 0) and the
// flotilla digit of a flotilla menu id (902..909 -> 2..9, else 4).
int   NullGridYearClassOf(int endYear);
int   NullGridFlotillaOf(int flotillaId);
// MakeGrid (0x638f4d): the grid (4 chars, no NUL) for the year class, flotilla digit, boat type
// (g_CampaignMode 0 II, 1 VII, 2 IX, 3 XXI) and random value (rnd & 7 picks one of 8).
const char* NullGridPickOf(int yearClass, int flotilla, int boatType, unsigned rnd);
} // namespace stiebler
} // namespace cp
#endif

#endif
