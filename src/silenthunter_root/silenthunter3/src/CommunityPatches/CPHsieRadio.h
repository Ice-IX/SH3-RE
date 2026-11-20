// CPHsieRadio.h -- H.sie V16B1 radio / BdU / wolfpack features (work package WP6, docs/community-patches/
// PLAN.md section 2; owned by WP6): the pure computations (CPHsieRadioCalc.cpp, CPWolfpackCalc.cpp; unit-
// tested in src/tests/CommunityPatches/test_cp_radio.cpp) and the hook entry points Menu/RadioReports.cpp
// calls (CPHsieRadio.cpp, CPWolfpack.cpp).  Compiled only into the community-patch build; include it only
// under `#ifdef CP_ENABLED` (an #include changes cl's $L numbering of the host TU).
#ifndef CPHSIERADIO_H
#define CPHSIERADIO_H

#ifdef CP_ENABLED
namespace cp
{
// The random generators the patches use, injectable for the tests.
struct RadioRng {
    unsigned (*raw)(void* ctx);             // Kernel Random32 (the BdU answers use it directly)
    unsigned (*below)(void* ctx, int n);    // H.sie Random(n): 0..n-1 (cp::core::Random)
    void* ctx;
};

namespace radio
{
// hsie.bdu_messages: the tonnage category, t < 1000 ? 0 : 1 + clamp(t / 20000, 0, 5).
int  BdUCategoryOf(int tonnage);
// The inputs of one BdU answer to a patrol report.
struct BdUInput {
    int  id;                                // the vanilla answer's string id (0x1065 + m_54)
    int  neutral, allied, axis;             // the mission state's tonnage per category (+0x2800 / +0x2804 / +0x2808)
    bool hullLow;                           // hull integrity < 50 % (NaN counts as low)
    bool fuelLow;                           // fuel < 1/3 (NaN counts as low)
    bool stiebler;                          // stiebler.bdu_message_improvement
    int  hullMessageId;                     // Stiebler's damaged-hull answer (BdUHullMessageId, 4834)
};
// The string id to show; *lastTonnage is H.sie's tonnage memory (saved crew record 1 "Grad").  Only the
// answers 0x1065 / 0x1066 change; 0x1067 ("return to base") and every other id are returned unchanged.
int  BdUReplyOf(const BdUInput& in, int* lastTonnage, const RadioRng& rng);
// Game accessor (CPHsieRadio.cpp): the menu string exists (GetString(id) != 0; ids at or beyond the last
// string of the language's _menu.txt give 0, which ShowRadioMessage would dereference).
bool MenuStringExists(int id);
} // namespace radio

namespace wolfpack
{
// The availability of a pack (H.sie Available, 0x633e21) without its Chance roll: the percentage, 0 = none.
int  AvailablePercentOf(int packUnits, int playerX, int playerZ, int day);
// PackFails (0x633ea5): the chance in percent that the contact to the pack is lost.
int  PackFailPercentOf(int day);
// The abort chance while shadowing: 2 + wind terms + 20 per report-gap threshold.
int  AbortPercentOf(int wind, int gapMinutes);
// The pack positions: the four bearings (convoy course +-12, +-37 deg) and one unit's new position.
void PackBearingsOf(float course, float out[4]);
void PlaceOneOf(float bearingDeg, float dist, double playerX, double playerZ, double* x, double* z);

// One contact report of the episode state machine (WolfpackStep, 0x633a3d).
struct StepInput {
    bool  launchNow;                        // g_cps.hsie.wolfpackLaunchNow (never set by H.sie)
    float convoySpeed;                      // the TDC target speed dial (kn)
    float maxConvoySpeed;                   // 13.0
    int   day;                              // cp::core::DayNumber()
    int   gap;                              // minutes since the previous contact report (0 = none known)
    int   wind;                             // CP_SHARED.windSpeed (m/s)
    int   fog;                              // CP_SHARED.missionFog (0..3)
    bool  sunUp;                            // the game's IsPeriscopeRaised (sun above the horizon)
    int   packUnits;                        // registered, not yet placed pack units
    int   playerX, playerZ;                 // the player's position, rounded (m)
    bool  lessReports;                      // hsie.wolfpack_less_reports
    bool  fixForcedLaunch;                  // FixWolfpackForcedLaunch
    bool  fixFirstReportAbort;              // FixWolfpackFirstReportAbort
    int (*placePack)(void* ctx);            // moves the pack units; returns how many were moved
    void* placeCtx;
};
// Returns the pending BdU answer id; *episode and *lastEpisodeDay are H.sie's saved words (crew record 1
// "HealthStatus" / "Rank").
int  StepOf(int* episode, int* lastEpisodeDay, const StepInput& in, const RadioRng& rng);
} // namespace wolfpack

namespace hooks
{
// ---- Menu/RadioReports.cpp (WP6's own host; macros CP_RADIO_* there)
// CRadioReports::Update: the patrol-report answer's string id (hsie.bdu_messages).
int  BdUReply(int id, void* sim, int neutral, int allied, int axis);
// CRadioReports::Update, the contact-report answer of the "RandomInt(100) <= 2" branch: the pending BdU
// answer of the wolfpack (cleared), or id.
int  WolfpackContactReply(int id);
// CRadioReports::SendContactReport: true = too soon for another report (vanilla: minutes < 720).
bool WolfpackReportTooSoon(long minutes);
// The contact filter: true = the contact is reportable without the "seen in the last 5 minutes" test.
bool WolfpackKeepAllContacts();
// Before the report text: one step of the episode state machine.
void WolfpackStep(void* sim);
// A convoy line's speed / course: the TDC dials, or the vanilla value.
int  WolfpackConvoySpeed(int speed);
int  WolfpackConvoyCourse(int course);
} // namespace hooks
} // namespace cp
#endif

#endif
