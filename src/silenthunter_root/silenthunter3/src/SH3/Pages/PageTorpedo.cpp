// PageTorpedo.cpp -- the "Page torpedo" menu page (id 0x40000000): torpedo tubes, reloads
// and the stored torpedoes.  TU name reconstructed (no __FILE__ of its own).  Code
// 0x40a640-0x4107bf, .rdata 0x51f6a0-0x51fa6f; see TU_MAP_409430-41fe00.md.
// Work in progress: functions not annotated below are not reconstructed yet.
// Part of sh3.exe.  The same page serves two purposes: in port (embedded in the U-boat page,
// tab 3) the player rearranges the loadout by drag and drop, which only swaps the configured
// types (m_slotType) that InitRoom later copies into the simulation's torpedo room (CTorpRoom,
// sub-object 0x372026e5 of the player's boat); at sea (the game page active) a drop issues
// the real commands (LoadTube, UnloadTube, LoadFromRack), and Action shows the reload
// progress of every slot.  The room layout per boat comes from g_subAmmoCfg.  The page is also
// a MessageNet object (CTorpedoNet) so the room configuration can be sent to other players.
// See docs/mechanics/stations.md.
#include "PageTorpedo.h"
#include "../Game.h"
#include "PageTorpedo_ext.h"
#include <stdio.h>
#include "../../Stability/Stability.h"
#include "../../sh3commands/StabFmt.h"   // UI-12: the localised formats below are checked
STAB_SWITCH(AftReloadDragSlot, 1)       // GA-03
STAB_SWITCH(DamagedRoomTubeIcons, 0)    // GA-04 (default 0 since the second audit, A2-B-04)
STAB_SWITCH(ExtraReservesCaption, 1)    // SH3B-37
STAB_SWITCH(PortTorpedoSwapRecord, 1)   // GA-02
STAB_SWITCH(FixPortDropSelection, 1)    // A3-G1-40
STAB_SWITCH(FixPortTorpedoLoadout, 0)   // A3-G1-39 (changes the career file: default 0)

// A3-G1-39 (B, FixPortTorpedoLoadout, default 0: it adds a key to the career file).  The loadout arranged (and
// paid for) in port lives only in this page (m_slotType and the slot controls): UpdateRoom rebuilds it from the year's
// default table after a program start, a visit to the museum and a change of the year, and nothing ever reads it
// back from the career file, whose ForeTube%d ... keys hold other data (the defaults, or the last patrol's start
// loadout).  With the switch on:
//   - CGameInfo::SaveCareerSection (game/gameinfo.cpp) writes the port arrangement of the current patrol's record
//     as one more key, "PortTorpedoLoadout" (StabPortLoadoutGet below gives it the values);
//   - CGameInfo::LoadCareer reads the key back and hands it over (StabPortLoadoutLoaded); the next UpdateRoom in
//     port (the torpedo tab, or InitRoom at the start of the patrol) rebuilds the room and puts it in;
//   - a rebuild in port for another reason (the year changed) keeps the arrangement the page had.
// The arrangement is bound to the patrol it was made for: after a patrol the room starts with the year's default
// loadout, as it always did.  It is taken only for the same boat (type, version, the six slot counts) and only
// in a career in port (g_gameMode 1); in every other case UpdateRoom builds the defaults as before.  The keys the
// original game writes (ForeTube%d ...) and the career arrays behind them are not touched.
// Off: none of this runs.
#define STAB_PORT_N 47                  // boat type, version, six slot counts, the 39 slot types (m_slotType)
static int  s_portSnap[STAB_PORT_N];    // the port arrangement of patrol s_portSnapPatrol
static bool s_portSnapValid = false;
static int  s_portSnapPatrol = -1;
static bool s_portSnapApply = false;    // ... which the next rebuild in port has to put into the room
static bool s_portForce = false;        // a career was loaded: the next UpdateRoom in port rebuilds the room
static int  s_portLivePatrol = -1;      // the page shows the port arrangement of this patrol (-1: at sea, or not built)
static CPageTorpedo* s_portPage = 0;

// The six slot counts of room configuration cfg, in the order of the m_slotType ranges (aft external 0.., fore external
// 4.., fore room 12.., fore tubes 29.., aft tubes 35.., aft room 37..); 0 when the configuration cannot be used.
static int StabPortCounts(int cfg, int* c)
{
    if (cfg < 0 || cfg >= 12)
        return 0;
    c[0] = g_subAmmoCfg[cfg].m_aftResExtern;
    c[1] = g_subAmmoCfg[cfg].m_foreResExtern;
    c[2] = g_subAmmoCfg[cfg].m_foreResIntern + g_subAmmoCfg[cfg].m_foreResExtra;
    c[3] = g_subAmmoCfg[cfg].m_foreTubes;
    c[4] = g_subAmmoCfg[cfg].m_aftTubes;
    c[5] = g_subAmmoCfg[cfg].m_aftResIntern;
    return c[0] >= 0 && c[0] <= 4 && c[1] >= 0 && c[1] <= 8 && c[2] >= 0 && c[2] <= 17 && c[3] >= 0 && c[3] <= 6
           && c[4] >= 0 && c[4] <= 2 && c[5] >= 0 && c[5] <= 2;
}

// True when m_slotType[k] is a slot the boat has
static bool StabPortSlotUsed(const int* c, int k)
{
    if (k < 4)
        return k < c[0];
    if (k < 12)
        return k - 4 < c[1];
    if (k < 29)
        return k - 12 < c[2];
    if (k < 35)
        return k - 29 < c[3];
    if (k < 37)
        return k - 35 < c[4];
    return k - 37 < c[5];
}

// The page's arrangement (built for configuration m_builtCfgIdx) becomes the port arrangement of the patrol.  Left as it
// was when the page has no usable configuration; not valid when a slot holds something that is no torpedo type.
static void StabPortCapture(CPageTorpedo* p, int patrol)
{
    int c[6];
    int cfg = p->m_builtCfgIdx;
    if (patrol < 0 || !StabPortCounts(cfg, c))
        return;
    s_portSnapPatrol = patrol;
    s_portSnapValid = true;
    s_portSnap[0] = g_subAmmoCfg[cfg].m_type;
    s_portSnap[1] = g_subAmmoCfg[cfg].m_version;
    for (int j = 0; j < 6; j++)
        s_portSnap[2 + j] = c[j];
    for (int k = 0; k < 39; k++) {
        int v = StabPortSlotUsed(c, k) ? p->m_slotType[k] : -1;
        if (StabPortSlotUsed(c, k) && (v < 0 || v > 10))
            s_portSnapValid = false;
        s_portSnap[8 + k] = v;
    }
}

// Puts the port arrangement into the freshly built room when it was made for this boat: the slot controls and
// m_slotType, as a drop or a purchase in port sets them.
static void StabPortApply(CPageTorpedo* p)
{
    int c[6];
    int k;
    int cfg = p->m_boatCfgIdx;
    if (!StabPortCounts(cfg, c) || s_portSnap[0] != g_subAmmoCfg[cfg].m_type || s_portSnap[1] != g_subAmmoCfg[cfg].m_version)
        return;
    for (k = 0; k < 6; k++)
        if (s_portSnap[2 + k] != c[k])
            return;
    for (k = 0; k < 39; k++)
        if (StabPortSlotUsed(c, k) && (s_portSnap[8 + k] < 0 || s_portSnap[8 + k] > 10))
            return;
    for (k = 0; k < 39; k++) {
        if (!StabPortSlotUsed(c, k))
            continue;
        MenuStatBmpArray* b = k < 12 ? p->m_pExtTorp[k] : k < 35 ? p->m_pForeTorp[k - 12] : p->m_pAftTorp[k - 35];
        if (b)
            b->m_current = s_portSnap[8 + k];
        p->m_slotType[k] = s_portSnap[8 + k];
    }
}

// For CGameInfo::SaveCareerSection: the port arrangement of patrol `patrol` (STAB_PORT_N values); 0 = there is none.
int StabPortLoadoutGet(int patrol, int* out)
{
    if (!STAB_FIX(FixPortTorpedoLoadout))
        return 0;
    if (s_portPage && patrol >= 0 && s_portLivePatrol == patrol && g_gameMode == 1 && !s_portPage->m_pTorpSys)
        StabPortCapture(s_portPage, patrol);    // the page is in port: what it shows now
    if (!s_portSnapValid || s_portSnapPatrol != patrol)
        return 0;
    for (int k = 0; k < STAB_PORT_N; k++)
        out[k] = s_portSnap[k];
    return 1;
}

// For CGameInfo::LoadCareer: the career record of patrol `patrol` was loaded, with this arrangement (0: none).
void StabPortLoadoutLoaded(int patrol, const int* vals)
{
    s_portSnapPatrol = patrol;
    s_portSnapValid = vals != 0;
    for (int k = 0; vals && k < STAB_PORT_N; k++)
        s_portSnap[k] = vals[k];
    s_portSnapApply = s_portSnapValid;
    s_portLivePatrol = -1;
    s_portForce = true;
}

// For CGameInfo::SetCrewConfig / DeleteCurrentCareer (a new career, a single mission, a deleted career): what the
// page remembers belongs to no career any more.
void StabPortLoadoutReset()
{
    s_portSnapValid = false;
    s_portSnapApply = false;
    s_portLivePatrol = -1;
}
// FUNCTION: SH3 0x0040a640 CTorpedoNet::GetObjectType
// FUNCTION: SH3 0x0040a650 CTorpedoNet::GetID
// FUNCTION: SH3 0x0040a660 CTorpedoNet::InstantSave
// FUNCTION: SH3 0x0040a690 CTorpedoNet::GetInterface

// FUNCTION: SH3 0x0040a6c0
CPageTorpedo::CPageTorpedo(MenuItem* parent, const char* name) : MenuPage(parent, name, 0x40000000)
{
}

// FUNCTION: SH3 0x0040a750
CPageTorpedo::~CPageTorpedo()
{
    if (s_portPage == this)     // A3-G1-39
        s_portPage = 0;
}

// Finds the page's controls.
// FUNCTION: SH3 0x0040a7b0
void CPageTorpedo::SaveScrollOrigin()
{
    int i;
    m_pGoButton = FindByID(0x40000003, 0, false);
    m_pBoatImage = (MenuStatBmpArray*)FindByID(0x40000002, 0, false);
    for (i = 0; i < 5; i++) {
        m_pTowerAndGuns[i] = FindByID(0x40000015 + i, 0, false);
        m_pTowerAndGuns[i]->m_state = 0;
    }
    for (i = 5; i < 7; i++) {
        m_pTowerAndGuns[i] = FindByID(0x4000001b + i, 0, false);
        m_pTowerAndGuns[i]->m_state = 0;
    }
    m_pBackground = FindByID(0x40000001, 0, false);
    m_pInfoText = (MenuScrollText*)FindByID(0x40010001, 0, false);
    if (m_pInfoText) {
        m_pInfoText->m_state = 0;
        ColorToQuat(0xff, *(Quat*)m_pInfoText->m_tint, true);
        m_pInfoText->m_noArrows = false;
        m_pInfoText->m_format = 0x10;
    }
    m_pInfoPicture = (MenuStatBmpArray*)FindByID(0x40010003, 0, false);
    if (m_pInfoPicture)
        m_pInfoPicture->m_state = 0;
    m_pInfoCaption = FindByID(0x40010002, 0, false);
    if (m_pInfoCaption)
        m_pInfoCaption->m_state = 0;
    m_pForeGroup = FindByID(0x40040000, 0, false);
    {
        unsigned int ids[6] = { 0x40020001, 0x40050005, 0x4004001e, 0x40020004, 0x4004001f, 0x40040020 };
        for (i = 0; i < 6; i++)
            m_pGroupCaptions[i] = FindByID(ids[i], 0, false);
    }
    for (i = 0; i < 12; i++) {
        m_pExtFrame[i] = FindByID(0x40030001 + i, 0, false);
        m_pExtTorp[i] = (MenuStatBmpArray*)FindByID(0x40030011 + i, 0, false);
        m_pos1[i][0] = m_pExtTorp[i]->m_x;
        m_pos1[i][1] = m_pExtTorp[i]->m_y;
    }
    for (i = 0; i < 23; i++) {
        m_pForeFrame[i] = FindByID(0x40040001 + i, 0, false);
        m_pForeTorp[i] = (MenuStatBmpArray*)FindByID(0x40040031 + i, 0, false);
        m_pos2[i][0] = m_pForeTorp[i]->m_x;
        m_pos2[i][1] = m_pForeTorp[i]->m_y;
    }
    for (i = 0; i < 4; i++) {
        m_pAftFrame[i] = FindByID(0x40050001 + i, 0, false);
        m_pAftTorp[i] = (MenuStatBmpArray*)FindByID(0x40050011 + i, 0, false);
        m_pos3[i][0] = m_pAftTorp[i]->m_x;
        m_pos3[i][1] = m_pAftTorp[i]->m_y;
    }
    m_pSelFrame = FindByID(0x40000004, 0, false);
    if (m_pSelFrame)
        m_pSelFrame->m_state = 0;
    m_pDragImage = FindByID(0x40000005, 0, false);
    m_pDragImage->m_state = 0;
    m_pFocusFrame = FindByID(0x40000006, 0, false);
    if (m_pFocusFrame)
        m_pFocusFrame->m_state = 0;
    m_pAutoReloadBox = (MenuCheckBox*)FindByID(0x40000007, 0, false);
    m_pAutoReloadBox->m_checked = true;
    m_bAutoReload = true;
    m_bDragging = false;
    m_pTorpSys = 0;
    m_boatCfgIdx = -1;
    m_builtCfgIdx = -1;
    m_builtYearIdx = -1;
    {
        unsigned int ids[8] = { 0x40040018, 0x40040019, 0x4004001a, 0x4004001b, 0x4004001c, 0x4004001d,
                                0x40050018, 0x40050019 };
        for (i = 0; i < 8; i++)
            m_pTubeLamps[i] = (MenuStatBmpArray*)FindByID(ids[i], this, true);
    }
    m_pUboatPage = g_pGame->m_children->sRuntimeInstance::FindByID(0x7000000, 0, 0);
}

// Finishes a drag in progress (as if the mouse button had been released).
// FUNCTION: SH3 0x0040ab90
void CPageTorpedo::Notify()
{
    if (m_bDragging)
        Message(0xaaaa001d, 0, 0);
}

// Forgets the simulation room and the configuration it was built for (rebound next time).
// FUNCTION: SH3 0x0040abb0
void CPageTorpedo::ResetDrag()
{
    m_pTorpSys = 0;
    m_builtCfgIdx = -1;
}

// FUNCTION: SH3 0x0040abd0  (ends with a call of the empty, out-of-line MenuGroup::OnClose, ICF 0x4c4d80)
void CPageTorpedo::OnClose()
{
    Unregister();   // CTorpedoNet's in-class inline (PageTorpedo.h): GetDefaultIDManager()->ReleaseID(m_id); m_id.SetNil();
    m_pTorpSys = 0;
    m_builtCfgIdx = -1;
    MenuPage::OnClose();
}

// FUNCTION: SH3 0x0040ac20
// Rebuilds the room when the boat configuration (m_builtCfgIdx) or the year (m_builtYearIdx) changed: slot
// counts from g_subAmmoCfg, then the configured torpedo of every slot for the current year.
// The year index is g_startYear - 1939.  The counts per boat: fore / aft tubes, fore internal
// reloads (+ "extra" fore positions, tinted differently), aft internal reloads, fore / aft
// external containers; they are also written to the career (m_tubeCounts[0..6]: fore tubes,
// aft tubes, fore internal, fore external, fore extra, aft internal, aft external).
// m_slotType index ranges: 0..3 aft external, 4..11 fore external, 12..28 fore internal + extra,
// 29..34 fore tubes, 35..36 aft tubes, 37..38 aft internal.
void CPageTorpedo::UpdateRoom()
{
    int i;
    m_dragIdx = -1;
    m_dragGroup = -1;
    m_infoSlot = -1;
    m_infoGroup = -1;
    m_bDragTube = true;
    m_unused_70c = true;
    for (i = 0; i < 12; i++) {
        int ver = g_subVersion;     // a loop-body local
        if (g_subAmmoCfg[i].m_type == g_CampaignMode && g_subAmmoCfg[i].m_version == ver)
            break;
    }
    if (i >= 12)   // C9b: no [SUBMARINE_AMMO] entry for the boat: no room is built
        return;
    g_pGame->m_sim->m_gameInfo->m_yearIdx = g_startYear - 1939;
    // A3-G1-39 (B, FixPortTorpedoLoadout): in a career in port.  A loaded career rebuilds the room once; before a
    // rebuild the arrangement the page shows for this patrol is kept, to be put back in below.
    bool stabPort = STAB_FIX(FixPortTorpedoLoadout) && g_gameMode == 1;
    int stabPatrol = stabPort ? g_pGame->m_sim->m_gameInfo->m_curPatrol : -1;
    if (stabPort) {
        s_portPage = this;
        if (s_portForce) {
            s_portForce = false;
            m_builtCfgIdx = -1;
        }
        if ((m_builtCfgIdx != i || m_builtYearIdx != g_pGame->m_sim->m_gameInfo->m_yearIdx) && stabPatrol >= 0 && s_portLivePatrol == stabPatrol) {
            StabPortCapture(this, stabPatrol);
            s_portSnapApply = s_portSnapValid && s_portSnapPatrol == stabPatrol;
        }
    }
    if (m_builtCfgIdx != i) {
        m_boatCfgIdx = i;
        m_builtCfgIdx = i;
        if (m_builtYearIdx != g_pGame->m_sim->m_gameInfo->m_yearIdx)
            m_builtYearIdx = g_pGame->m_sim->m_gameInfo->m_yearIdx;
    } else {
        if (m_builtYearIdx == g_pGame->m_sim->m_gameInfo->m_yearIdx) {
            if (stabPort && !m_pTorpSys)
                s_portLivePatrol = stabPatrol;      // A3-G1-39: the page as it stands is this patrol's arrangement
            return;
        }
        m_builtYearIdx = g_pGame->m_sim->m_gameInfo->m_yearIdx;
    }

    int k = g_pGame->m_sim->m_gameInfo->m_yearIdx - g_subAmmoCfg[m_boatCfgIdx].m_year[0] + 1939;
    m_roomCounts[0] = g_subAmmoCfg[m_boatCfgIdx].m_foreResExtern + g_subAmmoCfg[m_boatCfgIdx].m_aftResExtern;
    m_roomCounts[1] = g_subAmmoCfg[m_boatCfgIdx].m_foreResIntern + g_subAmmoCfg[m_boatCfgIdx].m_foreResExtra + g_subAmmoCfg[m_boatCfgIdx].m_foreTubes;
    m_roomCounts[2] = g_subAmmoCfg[m_boatCfgIdx].m_aftResIntern + g_subAmmoCfg[m_boatCfgIdx].m_aftTubes;
    m_nForeInternal = g_subAmmoCfg[m_boatCfgIdx].m_foreResExtra + g_subAmmoCfg[m_boatCfgIdx].m_foreResIntern;
    m_nAftInternal = g_subAmmoCfg[m_boatCfgIdx].m_aftResIntern;
    m_nAftExternal = g_subAmmoCfg[m_boatCfgIdx].m_aftResExtern;
    m_nAftTubes = g_subAmmoCfg[m_boatCfgIdx].m_aftTubes;
    m_nForeTubes = g_subAmmoCfg[m_boatCfgIdx].m_foreTubes;
    g_pGame->m_sim->m_gameInfo->m_tubeCounts[2] = g_subAmmoCfg[m_boatCfgIdx].m_foreResIntern;
    g_pGame->m_sim->m_gameInfo->m_tubeCounts[4] = g_subAmmoCfg[m_boatCfgIdx].m_foreResExtra;
    g_pGame->m_sim->m_gameInfo->m_tubeCounts[0] = g_subAmmoCfg[m_boatCfgIdx].m_foreTubes;
    g_pGame->m_sim->m_gameInfo->m_tubeCounts[1] = g_subAmmoCfg[m_boatCfgIdx].m_aftTubes;
    g_pGame->m_sim->m_gameInfo->m_tubeCounts[5] = g_subAmmoCfg[m_boatCfgIdx].m_aftResIntern;
    g_pGame->m_sim->m_gameInfo->m_tubeCounts[3] = g_subAmmoCfg[m_boatCfgIdx].m_foreResExtern;
    g_pGame->m_sim->m_gameInfo->m_tubeCounts[6] = g_subAmmoCfg[m_boatCfgIdx].m_aftResExtern;
    if (m_nAftTubes == 0)
        m_pGroupCaptions[1]->m_state = 0;
    else
        m_pGroupCaptions[1]->m_state = 1;
    if (m_nForeTubes == 0)
        m_pGroupCaptions[2]->m_state = 0;
    else
        m_pGroupCaptions[2]->m_state = 1;
    if (m_roomCounts[0] == 0)
        m_pGroupCaptions[0]->m_state = 0;
    else
        m_pGroupCaptions[0]->m_state = 1;
    if (m_nAftExternal == 0)
        m_pGroupCaptions[3]->m_state = 0;
    else
        m_pGroupCaptions[3]->m_state = 1;
    if (g_subAmmoCfg[m_boatCfgIdx].m_foreResIntern == 0)
        m_pGroupCaptions[4]->m_state = 0;
    else
        m_pGroupCaptions[4]->m_state = 1;
    if (g_subAmmoCfg[m_boatCfgIdx].m_foreResExtra == 0)
        m_pGroupCaptions[5]->m_state = 0;
    else if (STAB_FIX(ExtraReservesCaption))
        m_pGroupCaptions[5]->m_state = 1;      // SH3B-37 (B, ExtraReservesCaption): show the "extra reserves" caption again
    else
        m_pGroupCaptions[6]->m_state = 0;      // sic: the original writes m_pExtFrame[0]
    int y = g_subAmmoCfg[m_boatCfgIdx].m_year[k] - g_subAmmoCfg[m_boatCfgIdx].m_year[0];

    // aft external reserve: m_pExtTorp[0..3]
    for (i = 0; i < g_subAmmoCfg[m_boatCfgIdx].m_aftResExtern; i++) {
        m_pExtTorp[i]->m_current = g_subAmmoCfg[m_boatCfgIdx].m_aftResExternSlot[y][i];
        m_slotType[i] = m_pExtTorp[i]->m_current;
        m_pExtFrame[i]->m_state = 1;
        m_pExtTorp[i]->m_state = 1;
        m_pExtTorp[i]->m_barFill = 0;
        g_pGame->m_sim->m_gameInfo->m_aftResExtern[i] = m_slotType[i];
    }
    for (i = g_subAmmoCfg[m_boatCfgIdx].m_aftResExtern; i < 4; i++) {
        m_pExtFrame[i]->m_state = 0;
        m_pExtTorp[i]->m_state = 0;
        m_pExtTorp[i]->m_barFill = 0;
    }
    // fore external reserve: m_pExtTorp[4..11]
    for (i = 4; i < g_subAmmoCfg[m_boatCfgIdx].m_foreResExtern + 4; i++) {
        m_pExtTorp[i]->m_current = g_subAmmoCfg[m_boatCfgIdx].m_foreResExternSlot[y][i - 4];
        m_slotType[i] = m_pExtTorp[i]->m_current;
        m_pExtFrame[i]->m_state = 1;
        m_pExtTorp[i]->m_state = 1;
        m_pExtTorp[i]->m_barFill = 0;
        g_pGame->m_sim->m_gameInfo->m_foreResExtern[i - 4] = m_slotType[i];
    }
    for (i = g_subAmmoCfg[m_boatCfgIdx].m_foreResExtern + 4; i < 12; i++) {
        m_pExtFrame[i]->m_state = 0;
        m_pExtTorp[i]->m_state = 0;
        m_pExtTorp[i]->m_barFill = 0;
    }
    for (i = 0; i < 17; i++)
        ColorToQuat(0x585858ff, *(Quat*)m_pForeFrame[i]->m_tint, true);
    for (i = g_subAmmoCfg[m_boatCfgIdx].m_foreResIntern; i < m_nForeInternal; i++)
        ColorToQuat(0x8e5743ff, *(Quat*)m_pForeFrame[i]->m_tint, true);
    // fore room: m_pForeTorp[0..16] (internal, then extra)
    for (i = 0; i < g_subAmmoCfg[m_boatCfgIdx].m_foreResIntern; i++) {
        m_pForeTorp[i]->m_current = g_subAmmoCfg[m_boatCfgIdx].m_foreResInternSlot[y][i];
        m_slotType[12 + i] = m_pForeTorp[i]->m_current;
        m_pForeFrame[i]->m_state = 1;
        m_pForeTorp[i]->m_state = 1;
        m_pForeTorp[i]->m_barFill = 0;
        g_pGame->m_sim->m_gameInfo->m_foreResIntern[i] = m_slotType[12 + i];
    }
    for (i = g_subAmmoCfg[m_boatCfgIdx].m_foreResIntern; i < m_nForeInternal; i++) {
        m_pForeTorp[i]->m_current = g_subAmmoCfg[m_boatCfgIdx].m_foreResExtraSlot[y][i - g_subAmmoCfg[m_boatCfgIdx].m_foreResIntern];
        m_slotType[12 + i] = m_pForeTorp[i]->m_current;
        m_pForeFrame[i]->m_state = 1;
        m_pForeTorp[i]->m_state = 1;
        m_pForeTorp[i]->m_barFill = 0;
        g_pGame->m_sim->m_gameInfo->m_foreResExtra[i - g_subAmmoCfg[m_boatCfgIdx].m_foreResIntern] = m_slotType[12 + i];
    }
    for (i = m_nForeInternal; i < 17; i++) {
        m_pForeFrame[i]->m_state = 0;
        m_pForeTorp[i]->m_state = 0;
        m_pForeTorp[i]->m_barFill = 0;
    }
    // fore tubes: m_pForeTorp[17..22]
    for (i = 17; i < m_nForeTubes + 17; i++) {
        m_pForeTorp[i]->m_current = g_subAmmoCfg[m_boatCfgIdx].m_foreTubeSlot[y][i - 17];
        m_slotType[12 + i] = m_pForeTorp[i]->m_current;
        m_pForeFrame[i]->m_state = 1;
        m_pForeTorp[i]->m_state = 1;
        m_pForeTorp[i]->m_barFill = 0;
        g_pGame->m_sim->m_gameInfo->m_foreTube[i - 17] = m_slotType[12 + i];
    }
    for (i = m_nForeTubes + 17; i < 23; i++) {
        m_pForeFrame[i]->m_state = 0;
        m_pForeTorp[i]->m_state = 0;
        m_pForeTorp[i]->m_barFill = 0;
    }
    // aft tubes: m_pAftTorp[0..1]
    for (i = 0; i < g_subAmmoCfg[m_boatCfgIdx].m_aftTubes; i++) {
        m_pAftTorp[i]->m_current = g_subAmmoCfg[m_boatCfgIdx].m_aftTubesSlot[y][i];
        m_slotType[35 + i] = m_pAftTorp[i]->m_current;
        m_pAftFrame[i]->m_state = 1;
        m_pAftTorp[i]->m_state = 1;
        m_pAftTorp[i]->m_barFill = 0;
        g_pGame->m_sim->m_gameInfo->m_aftTubes[i] = m_slotType[35 + i];
    }
    for (i = g_subAmmoCfg[m_boatCfgIdx].m_aftTubes; i < 2; i++) {
        m_pAftFrame[i]->m_state = 0;
        m_pAftTorp[i]->m_state = 0;
        m_pAftTorp[i]->m_barFill = 0;
    }
    // aft room: m_pAftTorp[2..3]
    for (i = 2; i < g_subAmmoCfg[m_boatCfgIdx].m_aftResIntern + 2; i++) {
        m_pAftTorp[i]->m_current = g_subAmmoCfg[m_boatCfgIdx].m_aftResInternSlot[y][i - 2];
        m_slotType[35 + i] = m_pAftTorp[i]->m_current;
        m_pAftFrame[i]->m_state = 1;
        m_pAftTorp[i]->m_state = 1;
        m_pAftTorp[i]->m_barFill = 0;
        g_pGame->m_sim->m_gameInfo->m_aftResIntern[i - 2] = m_slotType[35 + i];
    }
    for (i = g_subAmmoCfg[m_boatCfgIdx].m_aftResIntern + 2; i < 4; i++) {
        m_pAftFrame[i]->m_state = 0;
        m_pAftTorp[i]->m_state = 0;
        m_pAftTorp[i]->m_barFill = 0;
    }
    if (stabPort) {     // A3-G1-39 (B, FixPortTorpedoLoadout): the arrangement made in port for this patrol, if any
        if (s_portSnapApply && s_portSnapValid && s_portSnapPatrol == stabPatrol)
            StabPortApply(this);
        s_portSnapApply = false;
        if (!m_pTorpSys)
            s_portLivePatrol = stabPatrol;
    }
}

// Places the conning tower picture and its guns (data/menu/cfg/game/conning_barracks_<type>.cfg).
// The coordinates of the file are the barracks page's; they are moved relative to the
// barracks' tower control and scaled by 0.7 to fit this page.
// FUNCTION: SH3 0x0040bba0
void CPageTorpedo::LoadLayout()
{
    CIniFile ini;
    CIniFile* cfg = &ini;
    char key[12];
    char section[11];
    char file[100];
    char buf[256];
    float pos[4];
    float uv[4];
    float x, y, bx, by;
    sprintf(file, "data/menu/cfg/game/conning_barracks_%d.cfg", g_pGame->m_sim->m_gameInfo->m_coningTower);
    cfg->CreateIniData(file);
    sprintf(section, "CT");
    sprintf(key, "Pos");
    char* str = cfg->GetPrivateProfileStringPtr(section, key, "");
    sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
    CPageBarracks* barracks =
        g_pGame ? (CPageBarracks*)g_pGame->m_children->sRuntimeInstance::FindByID(0x67000000, 0, 0) : 0;
    m_pBoatImage->GetAbsPos(&x, &y);
    barracks->m_pBoatPicture->GetAbsPos(&bx, &by);
    pos[0] = (pos[0] - bx) * 0.7f + x;
    pos[1] = (pos[1] - by) * 0.7f + y;
    pos[2] = pos[2] * 0.7f;
    pos[3] = pos[3] * 0.7f;
    m_pTowerAndGuns[0]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
    m_pTowerAndGuns[0]->Free();
    m_pTowerAndGuns[0]->Alloc(1);
    for (int m = 0; m < 1; m++) {
        sprintf(key, "Mat %d", m);
        cfg->GetPrivateProfileString(section, key, "", buf, 0xff);
        sprintf(key, "Crop %d", m);
        str = cfg->GetPrivateProfileStringPtr(section, key, "");
        if (*str == 0) {
            uv[0] = 0;
            uv[1] = 0;
            uv[2] = 1.0f;
            uv[3] = 1.0f;
        } else {
            sscanf(str, "%g,%g,%g,%g", &uv[0], &uv[1], &uv[2], &uv[3]);
        }
        m_pTowerAndGuns[0]->SetBitmap(m, buf, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
    }
    m_pTowerAndGuns[0]->m_state = 1;
    for (int s = 1; s < 7; s++)   // the gun slots stay hidden until the loop below finds them
        m_pTowerAndGuns[s]->m_state = 0;
    char names[7][5] = { "", "M01", "A01", "A02", "S01", "S02", "S03" };
    for (int k = 0; k < 6; k++) {
        sprintf(section, names[k + 1]);
        sprintf(key, "Nb");
        int n = cfg->GetPrivateProfileInt(section, key, -1);
        for (int j = 0; j < n; j++) {
            sprintf(key, "GunIdx%d", j);
            if (!cfg->EntryExists(section, key))
                continue;
            if (cfg->GetPrivateProfileInt(section, key, -1) != g_pGame->m_sim->m_gameInfo->m_guns[k + 1])
                continue;
            float gpos[4];
            float guv[4];
            sprintf(key, "Pos%d", j);
            str = cfg->GetPrivateProfileStringPtr(section, key, "");
            sscanf(str, "%g,%g,%g,%g", &gpos[0], &gpos[1], &gpos[2], &gpos[3]);
            gpos[0] = (gpos[0] - bx) * 0.7f + x;
            gpos[1] = (gpos[1] - by) * 0.7f + y;
            gpos[2] = gpos[2] * 0.7f;
            gpos[3] = gpos[3] * 0.7f;
            m_pTowerAndGuns[k + 1]->MoveTo(gpos[0], gpos[1], gpos[2], gpos[3], 0);
            m_pTowerAndGuns[k + 1]->Free();
            m_pTowerAndGuns[k + 1]->Alloc(1);
            for (int m = 0; m < 1; m++) {
                sprintf(key, "Mat%d %d", j, m);
                cfg->GetPrivateProfileString(section, key, "", buf, 0xff);
                sprintf(key, "Crop%d %d", j, m);
                str = cfg->GetPrivateProfileStringPtr(section, key, "");
                if (*str == 0) {
                    guv[0] = 0;
                    guv[1] = 0;
                    guv[2] = 1.0f;
                    guv[3] = 1.0f;
                } else {
                    sscanf(str, "%g,%g,%g,%g", &guv[0], &guv[1], &guv[2], &guv[3]);
                }
                m_pTowerAndGuns[k + 1]->SetBitmap(m, buf, 1, 5, 0xfffffffe, guv[0], guv[1], guv[2], guv[3]);
            }
            m_pTowerAndGuns[k + 1]->m_state = 1;
        }
    }
}

// Shows the tube status lamps m_pTubeLamps: six fore tubes and two aft tubes; a lamp is visible when
// the career has that many tubes (m_tubeCounts[0] / [1]), frame 2 = ready.
// FUNCTION: SH3 0x0040c1e0
void CPageTorpedo::UpdateUpgrades()
{
    if (m_pTubeLamps[0]) {
        m_pTubeLamps[0]->m_state = g_pGame->m_sim->m_gameInfo->m_tubeCounts[0] > 0;
        m_pTubeLamps[0]->m_current = 2;
    }
    if (m_pTubeLamps[1]) {
        m_pTubeLamps[1]->m_state = g_pGame->m_sim->m_gameInfo->m_tubeCounts[0] > 1;
        m_pTubeLamps[1]->m_current = 2;
    }
    if (m_pTubeLamps[2]) {
        m_pTubeLamps[2]->m_state = g_pGame->m_sim->m_gameInfo->m_tubeCounts[0] > 2;
        m_pTubeLamps[2]->m_current = 2;
    }
    if (m_pTubeLamps[3]) {
        m_pTubeLamps[3]->m_state = g_pGame->m_sim->m_gameInfo->m_tubeCounts[0] > 3;
        m_pTubeLamps[3]->m_current = 2;
    }
    if (m_pTubeLamps[4]) {
        m_pTubeLamps[4]->m_state = g_pGame->m_sim->m_gameInfo->m_tubeCounts[0] > 4;
        m_pTubeLamps[4]->m_current = 2;
    }
    if (m_pTubeLamps[5]) {
        m_pTubeLamps[5]->m_state = g_pGame->m_sim->m_gameInfo->m_tubeCounts[0] > 5;
        m_pTubeLamps[5]->m_current = 2;
    }
    if (m_pTubeLamps[6]) {
        m_pTubeLamps[6]->m_state = g_pGame->m_sim->m_gameInfo->m_tubeCounts[1] > 0;
        m_pTubeLamps[6]->m_current = 2;
    }
    if (m_pTubeLamps[7]) {
        m_pTubeLamps[7]->m_state = g_pGame->m_sim->m_gameInfo->m_tubeCounts[1] > 1;
        m_pTubeLamps[7]->m_current = 2;
    }
}

// Tube lamps from the TDC: frame 2 ready, 1 busy, 0 otherwise.  On boat
// families 1 and 2 (types VII, IX) tubes 4.. are aft tubes and use lamps 6.. .
// FUNCTION: SH3 0x0040c400
void CPageTorpedo::UpdateTubes(float dt)
{
    CTDC* tdc = g_pSubWeapon->m_pTDC;
    for (int i = 0; i < tdc->GetTubeCount(); i++) {
        if (i >= 4 && (g_CampaignMode == 1 || g_CampaignMode == 2)) {
            m_pTubeLamps[i + 2]->m_current = tdc->IsTubeReady(i) ? 2 : tdc->IsTubeBusy(i) != 0;
        } else {
            m_pTubeLamps[i]->m_current = tdc->IsTubeReady(i) ? 2 : tdc->IsTubeBusy(i) != 0;
        }
    }
}

// FUNCTION: SH3 0x0040c4b0
// Binds the simulation's torpedo room once: finds the room configuration of the boat, then
// copies the configured slot contents (page m_slotType) into the room and the career, with a fatal
// error box for an out-of-range torpedo type.  Called through Game.cpp 0x402a70.
// Torpedo types are 0..10 in this table (11.. are picture frames, not types).  In game mode 2
// with academy course 0, 1 or 2 every slot starts empty (-1).
void CPageTorpedo::InitRoom()
{
    char buf[100];
    int i;
    if (m_pTorpSys)
        return;
    m_pTorpSys = (wpn_SubTorpedoSys*)g_pGame->m_sim->m_player->FindSubObjectByID(0, SUBTORPEDOSYS_CLASSID, 0);
    int ver = g_subVersion;     // read before the loop
    for (i = 0; i < 12; i++)
        if (g_subAmmoCfg[i].m_type == g_CampaignMode && g_subAmmoCfg[i].m_version == ver)
            break;
    if (i >= 12) {   // C9b: no [SUBMARINE_AMMO] entry for the boat: no torpedo room (as GA-06 in a network game)
        m_pTorpSys = 0;
        return;
    }
    m_boatCfgIdx = i;
    UpdateRoom();
    if (STAB_FIX(FixPortTorpedoLoadout)) {      // A3-G1-39: the port arrangement goes to sea; from here the page shows the boat's room
        if (g_gameMode == 1)
            StabPortCapture(this, g_pGame->m_sim->m_gameInfo->m_curPatrol);
        s_portLivePatrol = -1;
        s_portSnapApply = false;
    }
    UpdateUpgrades();
    if (!m_pTorpSys) {
        sprintf(buf, "No CSubTorpedoCtrl*: cmihalache");
        MessageBoxA(0, buf, "Engine Message", 0);
        exit(0);
    }
    int course = g_pGame->m_sim->m_gameInfo->m_examIdx;
    if (g_gameMode == 2 && (course == 2 || course == 1 || course == 0))
        for (i = 0; i < 39; i++)
            m_slotType[i] = -1;

    m_pTorpSys->m_Banks[0].m_nSlots = g_subAmmoCfg[m_boatCfgIdx].m_foreResIntern + g_subAmmoCfg[m_boatCfgIdx].m_foreResExtra;
    g_pGame->m_sim->m_gameInfo->m_tubeCounts[2] = g_subAmmoCfg[m_boatCfgIdx].m_foreResIntern;
    g_pGame->m_sim->m_gameInfo->m_tubeCounts[4] = g_subAmmoCfg[m_boatCfgIdx].m_foreResExtra;
    for (i = 0; i < m_pTorpSys->m_Banks[0].m_nSlots; i++) {
        if (m_slotType[12 + i] >= 11) {
            sprintf(buf, "Wrong torpedo configuration fore room: %d %d %d, i=%d", g_CampaignMode, g_subVersion, g_startYear, i);
            MessageBoxA(0, buf, "Engine Message", 0);
            STAB_DO(m_slotType[12 + i] = -1) STAB_ORIG(exit(0))   // SH3B-21: the slot left empty instead of quitting the game (the message stays)
        }
        m_pTorpSys->m_Banks[0].m_ppSlots[i] = TorpTypeSlot(m_slotType[12 + i]);   // a type until the room's Init (TorpTypeOf)
        if (i < g_pGame->m_sim->m_gameInfo->m_tubeCounts[2])
            g_pGame->m_sim->m_gameInfo->m_foreResIntern[i] = m_slotType[12 + i];
        else
            if (STAB_SEL(i < 2, 1)) g_pGame->m_sim->m_gameInfo->m_foreResExtra[i] = m_slotType[12 + i];   // SH3B-36: 1.4b's index i (the overall one) is past m_foreResExtra[2] from i = 2 (0x40c6fa: m_aftResIntern, m_aftResExtern, m_flotillaIdx..): that store is dropped, an in-bounds one stays
    }

    m_pTorpSys->m_Banks[1].m_nSlots = g_subAmmoCfg[m_boatCfgIdx].m_aftResIntern;
    g_pGame->m_sim->m_gameInfo->m_tubeCounts[5] = g_subAmmoCfg[m_boatCfgIdx].m_aftResIntern;
    for (i = 0; i < m_pTorpSys->m_Banks[1].m_nSlots; i++) {
        if (m_slotType[37 + i] >= 11) {
            sprintf(buf, "Wrong torpedo configuration aft room: %d %d %d, i=%d", g_CampaignMode, g_subVersion, g_startYear, i);
            MessageBoxA(0, buf, "Engine Message", 0);
            STAB_DO(m_slotType[37 + i] = -1) STAB_ORIG(exit(0))   // SH3B-21
        }
        m_pTorpSys->m_Banks[1].m_ppSlots[i] = TorpTypeSlot(m_slotType[37 + i]);
        g_pGame->m_sim->m_gameInfo->m_aftResIntern[i] = m_slotType[37 + i];
    }

    m_pTorpSys->m_Pairs[0].m_nPlaces = g_subAmmoCfg[m_boatCfgIdx].m_foreResExtern;
    g_pGame->m_sim->m_gameInfo->m_tubeCounts[3] = g_subAmmoCfg[m_boatCfgIdx].m_foreResExtern;
    for (i = 0; i < m_pTorpSys->m_Pairs[0].m_nPlaces; i++) {
        if (m_slotType[4 + i] >= 11) {
            sprintf(buf, "Wrong torpedo configuration external 0: %d %d %d, i=%d", g_CampaignMode, g_subVersion, g_startYear, i);
            MessageBoxA(0, buf, "Engine Message", 0);
            STAB_DO(m_slotType[4 + i] = -1) STAB_ORIG(exit(0))   // SH3B-21
        }
        m_pTorpSys->m_Pairs[0].m_ppTypes[i] = TorpTypeSlot(m_slotType[4 + i]);
        g_pGame->m_sim->m_gameInfo->m_foreResExtern[i] = m_slotType[4 + i];
    }

    m_pTorpSys->m_Pairs[1].m_nPlaces = g_subAmmoCfg[m_boatCfgIdx].m_aftResExtern;
    g_pGame->m_sim->m_gameInfo->m_tubeCounts[6] = g_subAmmoCfg[m_boatCfgIdx].m_aftResExtern;
    for (i = 0; i < m_pTorpSys->m_Pairs[1].m_nPlaces; i++) {
        if (m_slotType[i] >= 11) {
            sprintf(buf, "Wrong torpedo configuration external 1: %d %d %d, i=%d", g_CampaignMode, g_subVersion, g_startYear, i);
            MessageBoxA(0, buf, "Engine Message", 0);
            STAB_DO(m_slotType[i] = -1) STAB_ORIG(exit(0))   // SH3B-21
        }
        m_pTorpSys->m_Pairs[1].m_ppTypes[i] = TorpTypeSlot(m_slotType[i]);
        g_pGame->m_sim->m_gameInfo->m_aftResExtern[i] = m_slotType[i];
    }

    g_pGame->m_sim->m_gameInfo->m_tubeCounts[0] = g_subAmmoCfg[m_boatCfgIdx].m_foreTubes;
    g_pGame->m_sim->m_gameInfo->m_tubeCounts[1] = g_subAmmoCfg[m_boatCfgIdx].m_aftTubes;
    m_pTorpSys->m_nTubes = g_subAmmoCfg[m_boatCfgIdx].m_foreTubes + g_subAmmoCfg[m_boatCfgIdx].m_aftTubes;
    int fore = 0, aft = 0;
    for (i = 0; i < m_pTorpSys->m_nTubes; i++) {
        if (i < g_subAmmoCfg[m_boatCfgIdx].m_foreTubes) {
            if (m_slotType[29 + fore] >= 11) {
                sprintf(buf, "Wrong torpedo configuration tube fore: %d %d %d, i=%d", g_CampaignMode, g_subVersion, g_startYear, i);
                MessageBoxA(0, buf, "Engine Message", 0);
                STAB_DO(m_slotType[29 + fore] = -1) STAB_ORIG(exit(0))   // SH3B-21
            }
            m_pTorpSys->m_pTubes[i].m_pTorpedo = (CSimController*)(intptr_t)m_slotType[29 + fore];   // (x64: the whole slot)
            g_pGame->m_sim->m_gameInfo->m_foreTube[i] = m_slotType[29 + fore];
            fore++;
        } else {
            if (m_slotType[35 + aft] >= 11) {
                sprintf(buf, "Wrong torpedo configuration tube aft: %d %d %d, i=%d", g_CampaignMode, g_subVersion, g_startYear, i);
                MessageBoxA(0, buf, "Engine Message", 0);
                STAB_DO(m_slotType[35 + aft] = -1) STAB_ORIG(exit(0))   // SH3B-21
            }
            m_pTorpSys->m_pTubes[i].m_pTorpedo = (CSimController*)(intptr_t)m_slotType[35 + aft];   // (x64: the whole slot)
            // A3-G1-43 (A): the aft tube's own number (i is the overall tube number: with 4 fore tubes the store
            // landed in m_foreResIntern[2..3], which the fore-room loop above had just filled; m_aftTubes has 2 entries)
            if (!StabOn())
                g_pGame->m_sim->m_gameInfo->m_aftTubes[i] = m_slotType[35 + aft];
            else if (aft < 2)
                g_pGame->m_sim->m_gameInfo->m_aftTubes[aft] = m_slotType[35 + aft];
            aft++;
        }
    }
}

// FUNCTION: SH3 0x0040cc30
void CPageTorpedo::Draw(void* cam)
{
    if (m_state != 1)
        return;
    MenuGroup::Draw(cam);
    if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(MCID_STAT_BMP_ARR) && m_bDragging)
        g_MenuFocus_p3->Draw(cam);
}

// Shows the info box (text, torpedo picture frame `frame', its caption).
// FUNCTION: SH3 0x0040cc80
void CPageTorpedo::ShowButtons(int frame)
{
    m_pInfoText->m_state = 1;
    m_pInfoPicture->m_state = 1;
    m_pInfoCaption->m_state = 1;
    m_pInfoPicture->m_current = frame;
}

// Hit tests for drops, in page pixels (y grows downwards; a control's m_y is its bottom edge).
// HitTube: inside the fore room's area (internal reload positions 0 .. m_nForeInternal-1);
// HitReserve: inside the aft room's column; the Hit*/HomeHit* functions return the index of
// the control under (x, y) in a range, at its current or at its home (layout) position, and
// some only accept empty slots (frame 13).
// FUNCTION: SH3 0x0040ccc0
bool CPageTorpedo::HitTube(float x, float y)
{
    float x1, y1, x2, y2;
    m_pForeTorp[0]->GetAbsPos(&x1, &y1);
    m_pForeTorp[m_nForeInternal - 1]->GetAbsPos(&x2, &y2);
    if (x > x2 && x1 + m_pForeTorp[0]->m_w > x && y < y1 && m_pForeTorp[0]->m_parent->m_y - m_pForeTorp[0]->m_parent->m_h < y)
        return true;
    return false;
}

// FUNCTION: SH3 0x0040cd60
bool CPageTorpedo::HitReserve(float x, float y)
{
    float x1, y1;
    m_pAftTorp[2]->GetAbsPos(&x1, &y1);
    if (x > x1 && x1 + m_pAftTorp[2]->m_w > x && y1 - m_nAftInternal * m_pAftTorp[2]->m_h < y && y < y1)
        return true;
    return false;
}

// FUNCTION: SH3 0x0040cdf0
int CPageTorpedo::HitSlot(float x, float y, int first, int last, bool home)
{
    for (int i = first; i < last; i++) {
        float ix, iy;
        if (home) {
            ix = m_pForeTorp[i]->m_parent->m_x + m_pos2[i][0];
            iy = m_pForeTorp[i]->m_parent->m_y + m_pos2[i][1];
        } else {
            m_pForeTorp[i]->GetAbsPos(&ix, &iy);
        }
        if (x > ix && ix + m_pForeTorp[i]->m_w > x && iy - m_pForeTorp[i]->m_h < y && y < iy &&
            (home || m_pForeTorp[i]->m_current == 13))
            return i;
    }
    return -1;
}

// FUNCTION: SH3 0x0040ced0
int CPageTorpedo::HitSlotAt(float x, float y, int first, int last)
{
    for (int i = first; i < last; i++) {
        float ix, iy;
        m_pForeTorp[i]->GetAbsPos(&ix, &iy);
        if (x > ix && ix + m_pForeTorp[i]->m_w > x && iy - m_pForeTorp[i]->m_h < y && y < iy)
            return i;
    }
    return -1;
}

// FUNCTION: SH3 0x0040cf60
int CPageTorpedo::HomeHitSlot(float x, float y, int first, int last)
{
    for (int i = first; i < last; i++) {
        float hx = m_pForeTorp[i]->m_parent->m_parent->m_x + m_pForeTorp[i]->m_parent->m_x + m_pos2[i][0];
        float hy = m_pForeTorp[i]->m_parent->m_parent->m_y + m_pForeTorp[i]->m_parent->m_y + m_pos2[i][1];
        if (x > hx && hx + m_pForeTorp[i]->m_w > x && hy - m_pForeTorp[i]->m_h < y && y < hy)
            return i;
    }
    return -1;
}

// FUNCTION: SH3 0x0040d000
int CPageTorpedo::HomeHitTubeAft(float x, float y, int first, int last)
{
    for (int i = first; i < last; i++) {
        float hx = m_pExtTorp[i]->m_parent->m_parent->m_x + m_pExtTorp[i]->m_parent->m_x + m_pos1[i + 4][0];
        float hy = m_pExtTorp[i]->m_parent->m_parent->m_y + m_pExtTorp[i]->m_parent->m_y + m_pos1[i + 4][1];
        if (x > hx && hx + m_pExtTorp[i]->m_w > x && hy - m_pExtTorp[i]->m_h < y && y < hy)
            return i;
    }
    return -1;
}

// FUNCTION: SH3 0x0040d0a0
int CPageTorpedo::HomeHitReserve(float x, float y, int first, int last)
{
    for (int i = first; i < last; i++) {
        float hx = m_pAftTorp[i]->m_parent->m_parent->m_x + m_pAftTorp[i]->m_parent->m_x + m_pos3[i][0];
        float hy = m_pAftTorp[i]->m_parent->m_parent->m_y + m_pAftTorp[i]->m_parent->m_y + m_pos3[i][1];
        if (x > hx && hx + m_pAftTorp[i]->m_w > x && hy - m_pAftTorp[i]->m_h < y && y < hy)
            return i;
    }
    return -1;
}

// FUNCTION: SH3 0x0040d140
int CPageTorpedo::HomeHitTube(float x, float y, int first, int last)
{
    for (int i = first; i < last; i++) {
        float hx = m_pExtTorp[i]->m_parent->m_parent->m_x + m_pExtTorp[i]->m_parent->m_x + m_pos1[i][0];
        float hy = m_pExtTorp[i]->m_parent->m_parent->m_y + m_pExtTorp[i]->m_parent->m_y + m_pos1[i][1];
        if (x > hx && hx + m_pExtTorp[i]->m_w > x && hy - m_pExtTorp[i]->m_h < y && y < hy)
            return i;
    }
    return -1;
}

// FUNCTION: SH3 0x0040d1e0
int CPageTorpedo::HitReserveAt(float x, float y, int first, int last)
{
    for (int i = first; i < last; i++) {
        float ix, iy;
        m_pAftTorp[i]->GetAbsPos(&ix, &iy);
        if (x > ix && ix + m_pAftTorp[i]->m_w > x && iy - m_pAftTorp[i]->m_h < y && y < iy && m_pAftTorp[i]->m_current == 13)
            return i;
    }
    return -1;
}

// Shows the dragged torpedo over tube idx.
// FUNCTION: SH3 0x0040d280
void CPageTorpedo::ShowDragAt(int idx, MenuItem* item)
{
    m_pDragImage->MoveTo(item->m_parent->m_x + m_pos1[idx][0], item->m_parent->m_y + m_pos1[idx][1], item->m_w,
                  item->m_h, 0);
    m_pDragImage->m_state = 1;
    if ((m_dragGroup == 0 && m_dragIdx >= 4 && m_dragIdx < 12) || m_dragGroup == 1) {
        m_pDragImage->m_uv[0][0] += m_pDragImage->m_uv[0][2];
        m_pDragImage->m_uv[0][2] = -m_pDragImage->m_uv[0][2];
    }
}

// Despite the name: true when the slot is EMPTY (frame 13), which cannot be dragged; enables
// dragging otherwise.
// FUNCTION: SH3 0x0040d320
bool CPageTorpedo::IsFull(MenuStatBmpArray* item)
{
    if (item->m_current == 13) {
        item->SetDragMoves(false);
        return true;
    }
    item->SetDragMoves(true);
    return false;
}

// Return*: an invalid drop; the dragged control goes back to its home position.
// FUNCTION: SH3 0x0040d350
void CPageTorpedo::ReturnTube()
{
    m_pExtTorp[m_dragIdx]->MoveTo(m_pos1[m_dragIdx][0], m_pos1[m_dragIdx][1], m_pExtTorp[m_dragIdx]->m_w, m_pExtTorp[m_dragIdx]->m_h, 0);
    m_pDragImage->m_state = 0;
}

// FUNCTION: SH3 0x0040d3a0
void CPageTorpedo::ReturnSlot()
{
    m_pForeTorp[m_dragIdx]->MoveTo(m_pos2[m_dragIdx][0], m_pos2[m_dragIdx][1], m_pForeTorp[m_dragIdx]->m_w, m_pForeTorp[m_dragIdx]->m_h, 0);
    m_pDragImage->m_state = 0;
    m_pDragImage->m_uv[0][0] += m_pDragImage->m_uv[0][2];
    m_pDragImage->m_uv[0][2] = -m_pDragImage->m_uv[0][2];
}

// FUNCTION: SH3 0x0040d410
void CPageTorpedo::ReturnReserve()
{
    m_pAftTorp[m_dragIdx]->MoveTo(m_pos3[m_dragIdx][0], m_pos3[m_dragIdx][1], m_pAftTorp[m_dragIdx]->m_w, m_pAftTorp[m_dragIdx]->m_h, 0);
    m_pDragImage->m_state = 0;
}

// Adjustor thunks of the scalar deleting destructors (compiler generated):
// FUNCTION: SH3 0x0040d460 CPageTorpedo::`vector deleting destructor'`adjustor{264}'
// FUNCTION: SH3 0x0040d470 CPageTorpedo::`vector deleting destructor'`adjustor{268}'
// FUNCTION: SH3 0x0040d480 CPageTorpedo::`vector deleting destructor'`adjustor{300}'
// FUNCTION: SH3 0x0040d490 CTorpedoNet::`vector deleting destructor'`adjustor{4}'
// FUNCTION: SH3 0x0040d4a0 CTorpedoNet::`vector deleting destructor'`adjustor{36}'
// FUNCTION: SH3 0x0040d4b0 MenuPage::CloneItem (menucontrols.h)
// FUNCTION: SH3 0x0040d4f0 MenuPage::GetClassID (menucontrols.h)
// FUNCTION: SH3 0x0040d500 MenuPage::IsKindOf (menucontrols.h)

// Registers the page as a network object (ID in world 0) when it opens; OnClose releases it.
// FUNCTION: SH3 0x0040d540
void CTorpedoNet::Register()
{
    SetFlags(0x104);
    if (m_id.IsNil()) {
        unsigned char world = MsgNet::GetDefaultIDManager()->SetCrtWorld(0);
        MsgNet::SIDNet id = MsgNet::GetDefaultIDManager()->RegisterObject(this);
        m_id = id;
        MsgNet::GetDefaultIDManager()->SetCrtWorld(world);
    }
}

// The page is shown.  At sea only the auto-reload check box is synchronised; in port the room
// is rebuilt from the configuration and the in-game-only controls are hidden.
// FUNCTION: SH3 0x0040d610
void CPageTorpedo::ResetAlpha()
{
    int i;
    MenuPage::ResetAlpha();
    Show(true, 0, true);
    if (g_pGame) {
        CPageLayout* page = (CPageLayout*)g_pGame->m_children->sRuntimeInstance::FindByID(0x3f000000, 0, 0);
        if (page && page->IsActive())
            page->m_pOpenCrewMenu = this;
    }
    if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
        STAB_DO(if (m_pAutoReloadBox) m_pAutoReloadBox->m_checked = m_bAutoReload) STAB_ORIG(m_pAutoReloadBox->m_checked = m_bAutoReload)   // GA-15
        return;
    }
    STAB_DO(if (m_pAutoReloadBox) m_pAutoReloadBox->m_state = 0) STAB_ORIG(m_pAutoReloadBox->m_state = 0)   // GA-15
    STAB_DO(if (m_pGoButton) m_pGoButton->m_state = 0) STAB_ORIG(m_pGoButton->m_state = 0)   // GA-15
    STAB_DO(if (m_pBoatImage) m_pBoatImage->m_state = 0) STAB_ORIG(m_pBoatImage->m_state = 0)   // GA-15
    STAB_DO(if (m_pBackground) m_pBackground->m_state = 0) STAB_ORIG(m_pBackground->m_state = 0)   // GA-15
    UpdateRoom();
    UpdateUpgrades();
    if ((unsigned)m_boatCfgIdx >= 12)   // C9b: no room (no [SUBMARINE_AMMO] entry for the boat)
        return;
    STAB_DO(if (m_pTowerAndGuns[0]) m_pTowerAndGuns[0]->m_state = 0) STAB_ORIG(m_pTowerAndGuns[0]->m_state = 0)   // GA-15
    STAB_DO(if (m_pTowerAndGuns[1]) m_pTowerAndGuns[1]->m_state = 0) STAB_ORIG(m_pTowerAndGuns[1]->m_state = 0)
    STAB_DO(if (m_pTowerAndGuns[2]) m_pTowerAndGuns[2]->m_state = 0) STAB_ORIG(m_pTowerAndGuns[2]->m_state = 0)
    STAB_DO(if (m_pTowerAndGuns[3]) m_pTowerAndGuns[3]->m_state = 0) STAB_ORIG(m_pTowerAndGuns[3]->m_state = 0)
    STAB_DO(if (m_pTowerAndGuns[4]) m_pTowerAndGuns[4]->m_state = 0) STAB_ORIG(m_pTowerAndGuns[4]->m_state = 0)
    STAB_DO(if (m_pTowerAndGuns[5]) m_pTowerAndGuns[5]->m_state = 0) STAB_ORIG(m_pTowerAndGuns[5]->m_state = 0)
    STAB_DO(if (m_pTowerAndGuns[6]) m_pTowerAndGuns[6]->m_state = 0) STAB_ORIG(m_pTowerAndGuns[6]->m_state = 0)
    for (i = 0; i < g_subAmmoCfg[m_boatCfgIdx].m_aftResExtern; i++)
        if (m_pExtTorp[i]->m_current != 13)
            m_pExtTorp[i]->m_current = m_slotType[i];
    for (i = 4; i < g_subAmmoCfg[m_boatCfgIdx].m_foreResExtern + 4; i++)
        if (m_pExtTorp[i]->m_current != 13)
            m_pExtTorp[i]->m_current = m_slotType[i];
}

// Opened as an in-game station: network registration, auto reload on, the boat picture and
// guns, tube lamps per the career's tube counts.
// FUNCTION: SH3 0x0040d7d0
void CPageTorpedo::OnOpen()
{
    Register();
    STAB_DO(if (m_pAutoReloadBox) m_pAutoReloadBox->m_checked = true) STAB_ORIG(m_pAutoReloadBox->m_checked = true)   // GA-15
    m_bAutoReload = true;
    STAB_DO(if (m_pAutoReloadBox) m_pAutoReloadBox->m_state = 1) STAB_ORIG(m_pAutoReloadBox->m_state = 1)   // GA-15
    STAB_DO(if (m_pGoButton) m_pGoButton->m_state = 1) STAB_ORIG(m_pGoButton->m_state = 1)   // GA-15
    STAB_DO(if (m_pBoatImage) m_pBoatImage->m_state = 1) STAB_ORIG(m_pBoatImage->m_state = 1)   // GA-15
    STAB_DO(if (m_pBackground) m_pBackground->m_state = 1) STAB_ORIG(m_pBackground->m_state = 1)   // GA-15
    STAB_DO(if (m_pBoatImage) m_pBoatImage->m_current = g_CampaignMode) STAB_ORIG(m_pBoatImage->m_current = g_CampaignMode)   // GA-15
    LoadLayout();
    m_pFocusFrame->m_state = 0;
    if (m_pTubeLamps[0])
        m_pTubeLamps[0]->m_state = g_pGame->m_sim->m_gameInfo->m_tubeCounts[0] > 0;
    if (m_pTubeLamps[1])
        m_pTubeLamps[1]->m_state = g_pGame->m_sim->m_gameInfo->m_tubeCounts[0] > 1;
    if (m_pTubeLamps[2])
        m_pTubeLamps[2]->m_state = g_pGame->m_sim->m_gameInfo->m_tubeCounts[0] > 2;
    if (m_pTubeLamps[3])
        m_pTubeLamps[3]->m_state = g_pGame->m_sim->m_gameInfo->m_tubeCounts[0] > 3;
    if (m_pTubeLamps[4])
        m_pTubeLamps[4]->m_state = g_pGame->m_sim->m_gameInfo->m_tubeCounts[0] > 4;
    if (m_pTubeLamps[5])
        m_pTubeLamps[5]->m_state = g_pGame->m_sim->m_gameInfo->m_tubeCounts[0] > 5;
    if (m_pTubeLamps[6])
        m_pTubeLamps[6]->m_state = g_pGame->m_sim->m_gameInfo->m_tubeCounts[1] > 0;
    if (m_pTubeLamps[7])
        m_pTubeLamps[7]->m_state = g_pGame->m_sim->m_gameInfo->m_tubeCounts[1] > 1;
    MenuPage::OnOpen();
}

// The remaining reload time of a slot as "mm:ss": t * scale (the remaining fraction times the
// group's reload duration) divided by the career's factor m_compState[type] for compartment `type'
// (5 / 8: the compartments the slots belong to; apparently the crew efficiency there).  With a
// factor of 0 the text is a message naming the compartment (string 0x27c + type) instead,
// presumably "no crew".
// FUNCTION: SH3 0x0040d9e0
void CPageTorpedo::FormatReloadTime(float t, float scale, int type, int slot)
{
    if (g_pGame->m_sim->m_gameInfo->m_compState[type] != 0.0f) {
        int secs = (int)((t * scale) / g_pGame->m_sim->m_gameInfo->m_compState[type]);
        int mins = (int)(secs * 0.016666668f);
        sprintf(STAB_SEL(SlotRowFixed(slot), m_slotText[slot]), "%02d:%02d", mins, secs - mins * 60);   // GA-05 part 2: rows 18/19 in m_rowX
        return;
    }
    char buf[256];
    char* fmt = g_MenuStrings.GetString(0x94);
    STAB_DO(char* s_ = g_MenuStrings.GetString(type + 0x27c); StabFmtCut(buf, sizeof(buf), fmt, "s", StabSLen(s_), s_)) STAB_ORIG(sprintf(buf, fmt, g_MenuStrings.GetString(type + 0x27c)))   // UI-12
    STAB_DO(char t[0x200]; sprintf(t, "%s %s", g_MenuStrings.GetString(0x224), buf); StabCopy(SlotRowFixed(slot), t, sizeof(m_slotText[0]))) STAB_ORIG(sprintf(m_slotText[slot], "%s %s", g_MenuStrings.GetString(0x224), buf))   // GA-05: the "no crew" text cut to its 50-byte row
}

// Slot frames: 0..10 a torpedo of that type, 11 / 12 two placeholder pictures (12 for types
// >= 3), 13 empty.  While a transfer runs the progress bar (m_barFrame, m_barFill) shows the
// torpedo and the slot the placeholder, or the other way round for a loaded tube.
// FUNCTION: SH3 0x0040daf0
void CPageTorpedo::SetSlotText(MenuStatBmpArray* item, int slot, int textId, int unused, bool loaded, bool empty,
                               bool hasTorp, amun_Torpedo* info)
{
    char buf[256];
    STAB_DO(StabFmtCut(buf, sizeof(buf), g_MenuStrings.GetString(textId), "s", StabSLen(SlotRowFixed(slot)), SlotRowFixed(slot))) STAB_ORIG(sprintf(buf, g_MenuStrings.GetString(textId), m_slotText[slot]))   // UI-12
    STAB_DO(StabCopy(SlotRowFixed(slot), buf, sizeof(m_slotText[0]))) STAB_ORIG(strcpy(m_slotText[slot], buf))   // GA-05 (part 2: rows 18/19 in m_rowX)
    if (item->m_barFill == 0.0f)
        strcpy(STAB_SEL(SlotRowFixed(slot), m_slotText[slot]), g_MenuStrings.GetString(9));   // GA-05 part 2
    if (g_MenuFocus_p3 == item)
        item->SetLabelText(STAB_SEL(SlotRowFixed(slot), m_slotText[slot]), true);   // GA-05 part 2
    int frame = hasTorp ? info->m_nType : 13;
    item->m_barFrame = loaded ? frame : (frame >= 3) + 11;
    item->m_current = loaded ? (frame >= 3) + 11 : frame;
    if (empty)
        item->m_barFrame = 13;
}

// One slot per frame: while a transfer runs (t != 0, t = remaining fraction) the label shows
// the time left and the bar fills to 1 - t; otherwise the slot shows its torpedo or empty.
// FUNCTION: SH3 0x0040dc00
void CPageTorpedo::UpdateSlot(int first, int last, int slot, int idx, bool loaded, float t, float scale, int type,
                              int textId, MenuStatBmpArray* item, bool reloading, bool hasTorp,
                              amun_Torpedo* info)
{
    if (t == 0.0f && idx >= first && idx < last && g_MenuFocus_p3 == item)
        item->SetLabelText("", true);
    if (last == first)
        return;
    if (t != 0.0f) {
        FormatReloadTime(t, scale, type, slot);
        if (!reloading)
            SetSlotText(item, slot, loaded ? 0x1b : 0x1c, textId, loaded, false, hasTorp, info);
        else
            SetSlotText(item, slot, 0x1a, textId, loaded, true, hasTorp, info);
        item->m_barFill = 1.0f - t;
        return;
    }
    item->m_current = hasTorp ? info->m_nType : 13;
    item->m_barFill = 0;
}

// FUNCTION: SH3 0x0040dd10
inline void CPageTorpedo::UpdateGroupSlot(amun_Torpedo* info, int group, int idx, bool hasTorp, bool loaded, float t,
                                   float scale, bool reloading)
{
    switch (group) {
    case 0:
        UpdateSlot(0, 12, idx + 8, idx, loaded, t, scale, idx ? 5 : 8, idx, m_pExtTorp[idx], reloading, hasTorp,
                   info);
        break;
    case 1:
        UpdateSlot(0x11, 0x17, idx - 0x11, idx, loaded, t, scale, 5, idx + 12, m_pForeTorp[idx], false, hasTorp, info);
        break;
    case 2:
        UpdateSlot(0, 2, idx + 6, idx, loaded, t, scale, 8, idx + 0x23, m_pAftTorp[idx], false, hasTorp, info);
        break;
    }
}

// FUNCTION: SH3 0x0040ddf0
void CPageTorpedo::HideButtons()
{
    m_pInfoText->m_state = 0;
    m_pInfoPicture->m_state = 0;
    m_pInfoCaption->m_state = 0;
    m_infoSlot = -1;
    m_infoGroup = -1;
    m_pSelFrame->m_state = 0;
}
inline void TorpFoldPin(bool b) { if (b) g_subVersion = 0; } inline bool TorpInGame() { return g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive(); } inline bool TorpNetMode() { return g_gameMode == 6 || g_gameMode == 7 || g_gameMode == 4 || g_gameMode == 5; }  // TorpFoldPin(false): no code.  TorpInGame / TorpNetMode: predicates used only by Action
// Per frame at sea: binds the room in network games, updates the tube lamps, every internal
// position, every external container (with its transfer timer) and every tube (fore tubes
// while m_vPos[2] > 0, else aft), lets the room run its auto reload (unless the career flag
// m_bSurfaced is set), and puts the fore / aft tubes on their placeholder frames while the room's
// m_bMaster is set and the bank's *m_pDamage value is above 0.6.
// The menu animation is frozen while game time is stopped.
// FUNCTION: SH3 0x0040de40
void CPageTorpedo::Action(float dt)
{
    int i, j;
    if (TorpInGame()) {
        if (!m_pTorpSys && TorpNetMode()) {
            m_pTorpSys = (wpn_SubTorpedoSys*)g_pGame->m_sim->m_player->FindSubObjectByID(0, SUBTORPEDOSYS_CLASSID, 0);
            int flag = g_subVersion;
            int mode = g_CampaignMode;
            for (i = 0; i < 12; i++)
                if (g_subAmmoCfg[i].m_type == mode && g_subAmmoCfg[i].m_version == flag)
                    break;
            TorpFoldPin(false);  // no code
            m_boatCfgIdx = i;
            if (i < 12) UpdateRoom(); else m_pTorpSys = 0;   // GA-06: no g_subAmmoCfg entry for the boat (i = 12, 0x40dee6): 1.4b reads g_subAmmoCfg[12] (the crew tables after it) here and below; as no torpedo room yet (tried again next frame) (C9b: always)
            UpdateUpgrades();
        }
        if (m_state == 1 && m_pTorpSys) {   // GA-06: no torpedo room yet in a network game (InitRoom exits instead) (C9b: always)
            UpdateTubes(dt);
            for (i = 0; i < 2; i++) {
                for (j = 0; j < m_pTorpSys->m_Banks[i].m_nSlots; j++) {
                    UpdateGroupSlot(m_pTorpSys->m_Banks[i].m_ppSlots[j], i + 1, i == 0 ? j : j + 2,
                                    m_pTorpSys->m_Banks[i].m_ppSlots[j] != 0, false, 0, 0, false);
                }
                for (j = 0; j < m_pTorpSys->m_Pairs[i].m_nPlaces; j++) {
                    amun_Torpedo* torp = m_pTorpSys->m_Pairs[i].m_ppTypes[j];
                    UpdateGroupSlot(m_pTorpSys->m_Pairs[i].m_ppTypes[j], 0, (1 - i) * 4 + j, torp != 0, true,
                                    m_pTorpSys->m_Pairs[i].m_pfProgress[j], m_pTorpSys->m_Banks[i].m_fTransferTime, true);
                }
            }
            for (i = 0; i < m_pTorpSys->m_nTubes; i++) {
                if (m_pTorpSys->m_pTubes[i].m_vPos[2] > 0.0f) {
                    UpdateGroupSlot((amun_Torpedo*)m_pTorpSys->m_pTubes[i].m_pTorpedo, 1, i + 0x11, m_pTorpSys->m_pTubes[i].m_pTorpedo != 0,
                                    m_pTorpSys->m_pTubes[i].m_bLoading, m_pTorpSys->m_pTubes[i].m_fLoad, m_pTorpSys->m_Banks[0].m_fLoadTime, false);
                } else {
                    UpdateGroupSlot((amun_Torpedo*)m_pTorpSys->m_pTubes[i].m_pTorpedo, 2, i - m_nForeTubes, m_pTorpSys->m_pTubes[i].m_pTorpedo != 0,
                                    m_pTorpSys->m_pTubes[i].m_bLoading, m_pTorpSys->m_pTubes[i].m_fLoad, m_pTorpSys->m_Banks[1].m_fLoadTime, false);
                }
            }
            if (!g_pGame->m_sim->m_gameInfo->m_bSurfaced) {
                m_pTorpSys->StopTransfer(-1, -1);
                for (i = 0; i < g_subAmmoCfg[m_boatCfgIdx].m_aftResExtern; i++)
                    if (m_pExtTorp[i]->m_current != 13)
                        m_pExtTorp[i]->m_current = (m_slotType[i] >= 3) + 11;
                for (i = 4; i < g_subAmmoCfg[m_boatCfgIdx].m_foreResExtern + 4; i++)
                    if (m_pExtTorp[i]->m_current != 13)
                        m_pExtTorp[i]->m_current = (m_slotType[i] >= 3) + 11;
            }
            if (m_pTorpSys->m_bMaster && *m_pTorpSys->m_Banks[0].m_pDamage > 0.6f) {
                // GA-04 (B, DamagedRoomTubeIcons): the original bounds the fore tubes (m_pForeTorp[0x11..]) by m_roomCounts[1]
                // (fore room + fore tubes: 10 on VII/IX, so the loop never runs; 23 = 0x11 + 6 only on the XXI);
                // the fix runs over the boat's fore tubes.
                for (i = 0x11; i < STAB_FIX_SEL(DamagedRoomTubeIcons, 0x11 + m_nForeTubes, m_roomCounts[1]); i++)
                    m_pForeTorp[i]->m_current = (m_slotType[i + 12] >= 3) + 11;
            }
            if (m_pTorpSys->m_bMaster && *m_pTorpSys->m_Banks[1].m_pDamage > 0.6f) {
                // GA-04 (B, DamagedRoomTubeIcons): aft tube i's torpedo is m_slotType[35 + i] (UpdateRoom); the original
                // reads m_slotType[m_roomCounts[1] + i + 12], which is that only on the XXI (m_roomCounts[1] = 23, no aft tubes).
                for (i = 0; i < m_nAftTubes; i++)
                    m_pAftTorp[i]->m_current = (m_slotType[STAB_FIX_SEL(DamagedRoomTubeIcons, 35, m_roomCounts[1] + 12) + i] >= 3) + 11;
            }
            if (m_pInfoText->m_state == 1 && m_infoSlot != -1) {
                switch (m_infoGroup) { case 0:   // sh3.exe 0x40e3a2: a switch on m_infoGroup
                    if (m_pExtTorp[m_infoSlot]->m_current == 13) {
                        m_pInfoText->m_state = 0;
                        m_pInfoPicture->m_state = 0;
                        m_pInfoCaption->m_state = 0;
                        m_infoSlot = -1;
                        m_infoGroup = -1;
                        m_pSelFrame->m_state = 0;
                    }
                    break; case 1:
                    if (m_pForeTorp[m_infoSlot]->m_current == 13) {
                        m_pInfoText->m_state = 0;
                        m_pInfoPicture->m_state = 0;
                        m_pInfoCaption->m_state = 0;
                        m_infoSlot = -1;
                        m_infoGroup = -1;
                        m_pSelFrame->m_state = 0;
                    }
                    break; case 2:
                    if (m_pAftTorp[m_infoSlot]->m_current == 13) {
                        m_pInfoText->m_state = 0;
                        m_pInfoPicture->m_state = 0;
                        m_pInfoCaption->m_state = 0;
                        m_infoGroup = -1;
                        m_infoSlot = -1;
                        m_pSelFrame->m_state = 0;
                    }
                }
            }
        }
    }
    if (m_state == 1 && !(g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive() && IsTimeStopped()))
        MenuPage::Action(dt);
}

// Click on a slot with a torpedo: frames the slot and shows the torpedo's description (at sea
// in this page's own box, in port through the U-boat page's info box); a second click on the
// same slot hides it.
// FUNCTION: SH3 0x0040e490
void CPageTorpedo::ShowInfo(MenuItem* item, MenuStatBmpArray* bmp, int type)
{
    if (bmp->m_current >= 11)
        return;
    m_pInfoText->m_firstLine = 0;
    float x, y;
    item->GetAbsPos(&x, &y);
    float px, py;
    m_pSelFrame->GetAbsPos(&px, &py);
    if (m_pSelFrame->m_state == 1 && x == px + 2.0f && y == py - 2.0f) {
        HideButtons();
        return;
    }
    m_pSelFrame->m_state = 1;
    m_pSelFrame->MoveTo(x - m_pSelFrame->m_parent->m_x - 2.0f, y - m_pSelFrame->m_parent->m_y + 2.0f, item->m_w + 4.0f,
                  item->m_h + 4.0f, 0);
    if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
        m_pInfoText->MenuText::SetTextIDEx(type + 0x26e, g_pMenuFonts->GetFont(4), 0x10);
        ShowButtons(type);
        return;
    }
    if (m_pUboatPage)
        ((CPageUboat*)m_pUboatPage)->ShowTorpedo(type);
}

// GA-02 (B, PortTorpedoSwapRecord): in port a swap is recorded in m_slotType at the index of the control it was
// made on: m_pExtTorp[x] (aft / fore external containers) is m_slotType[x], m_pForeTorp[x] m_slotType[x + 12], m_pAftTorp[x] m_slotType[x + 35].
// The original stored some container swaps at m_slotType[x + 12] (a fore-room slot), so the patrol started with
// another loadout than shown (docs/stability/GAMEPLAY_FIXES.md GA-02).
#define GA02_IDX(fixed, orig) (STAB_FIX(PortTorpedoSwapRecord) ? (fixed) : (orig))
// Drag and drop of the torpedoes.  The controls: m_pExtTorp[0..3] the aft rack, m_pExtTorp[4..11] the
// fore rack (external containers, ids 0x40030011..), m_pForeTorp[0..16] the stored torpedoes and
// [17..22] the fore tubes (0x40040031..), m_pAftTorp[0..1] the aft tubes and [2..3] the aft room's
// reserve (0x40050011..; see UpdateRoom; m_bDragTube is true while a tube is dragged).  A drop
// outside the game (career/museum page) swaps the frames of the dragged item `a` and the item
// under the cursor and records them in m_slotType.  The index ranges and the m_slotType indices are the
// original's, including its copy-paste slips (kept): see TU_MAP_409430-41fe00.md.
// At sea a drop is a command: external container -> fore room / aft room (LoadFromRack),
// stored torpedo -> empty tube (LoadTube), tube -> room (UnloadTube, only when no transfer is
// running), aft reserve -> empty aft tube.  Messages: 0xaaaa001e drag start, 0xaaaa001d drop,
// 0xaaaa0002 hover frame, 0xaaaa0004 click (info box; button 0x40000003 switches to the game
// page 0x01000000), 0xaaaa0005 the auto-reload check box, 0xaaaa0024 / 25 scroll the text.
// FUNCTION: SH3 0x0040e610
intptr_t CPageTorpedo::Message(int msg, uintptr_t a, uintptr_t b)
{
    int h, k, t;
    switch (msg) {
    case 0xaaaa0024:
        m_pInfoText->m_downPressed = true;
        if (m_pInfoText->m_firstLine < m_pInfoText->m_textLine - m_pInfoText->m_numLines)
            m_pInfoText->m_firstLine++;
        break;
    case 0xaaaa0025:
        m_pInfoText->m_upPressed = true;
        if (m_pInfoText->m_firstLine > 0)
            m_pInfoText->m_firstLine--;
        break;
    case 0xaaaa0002:
        if (!(g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) && g_MenuFocus_p3 &&
            g_MenuFocus_p3->IsKindOf(MCID_STAT_BMP_ARR)) {
            // The MoveTo is written in each branch.
            float x, y, px, py;
            MenuItem* item;
            int i = a - 0x40030011;
            if (i >= 0 && i < 12) {
                m_pExtTorp[i]->SetLabelText("", true);
                m_pExtFrame[i]->GetAbsPos(&x, &y);
                m_pFocusFrame->GetAbsPos(&px, &py);
                m_pFocusFrame->m_state = 1;
                item = m_pExtFrame[i];
                m_pFocusFrame->MoveTo(x - m_pFocusFrame->m_parent->m_x - 2.0f, y - m_pFocusFrame->m_parent->m_y + 2.0f, item->m_w + 4.0f,
                              item->m_h + 4.0f, 0);
            } else {
                i = a - 0x40040031;
                if (i >= 0 && i < 23) {
                    m_pForeTorp[i]->SetLabelText("", true);
                    m_pForeFrame[i]->GetAbsPos(&x, &y);
                    m_pFocusFrame->GetAbsPos(&px, &py);
                    m_pFocusFrame->m_state = 1;
                    item = m_pForeFrame[i];
                    m_pFocusFrame->MoveTo(x - m_pFocusFrame->m_parent->m_x - 2.0f, y - m_pFocusFrame->m_parent->m_y + 2.0f, item->m_w + 4.0f,
                                  item->m_h + 4.0f, 0);
                } else {
                    i = a - 0x40050011;
                    if (i >= 0 && i < 4) {
                        m_pAftTorp[i]->SetLabelText("", true);
                        m_pAftFrame[i]->GetAbsPos(&x, &y);
                        m_pFocusFrame->GetAbsPos(&px, &py);
                        m_pFocusFrame->m_state = 1;
                        item = m_pAftFrame[i];
                        m_pFocusFrame->MoveTo(x - m_pFocusFrame->m_parent->m_x - 2.0f, y - m_pFocusFrame->m_parent->m_y + 2.0f, item->m_w + 4.0f,
                                      item->m_h + 4.0f, 0);
                    } else {
                        if (a - 0x40000001 == 0)
                            m_pFocusFrame->m_state = 0;
                        break;
                    }
                }
            }
        }
        break;
    case 0xaaaa001e:
        if (!g_MenuFocus_p3 || !g_MenuFocus_p3->IsKindOf(MCID_STAT_BMP_ARR) || m_bDragging)
            break;
        h = a - 0x40030011;
        if (h >= 0 && h < 12) {
            if (!IsFull(m_pExtTorp[h])) {
                m_bDragging = true;
                m_dragIdx = h;
                m_dragGroup = 0;
                ShowDragAt(h, g_MenuFocus_p3);
            }
            break;
        }
        h = a - 0x40040031;
        if (h >= 0 && h < 0x11) {
            if (!IsFull(m_pForeTorp[h])) {
                m_dragIdx = h;
                m_bDragging = true;
                m_bDragTube = false;
                m_dragGroup = 1;
                ShowDragAt(h + 12, g_MenuFocus_p3);
            }
            break;
        }
        if (h >= 0x11 && h < 0x17) {
            if (!IsFull(m_pForeTorp[h])) {
                m_dragIdx = h;
                m_bDragging = true;
                m_bDragTube = true;
                m_dragGroup = 1;
                ShowDragAt(h + 12, g_MenuFocus_p3);
            }
            break;
        }
        h = a - 0x40050011;
        if (h >= 0 && h < 2) {
            if (!IsFull(m_pAftTorp[h])) {
                m_dragIdx = h;
                m_bDragging = true;
                m_bDragTube = true;
                m_dragGroup = 2;
                ShowDragAt(h + 0x23, g_MenuFocus_p3);
            }
            break;
        }
        if (h >= 2 && h < 4) {
            if (!IsFull(m_pAftTorp[h])) {
                m_dragIdx = h;
                m_bDragging = true;
                m_bDragTube = false;
                m_dragGroup = 2;
                ShowDragAt(h + 0x23, g_MenuFocus_p3);
            }
        }
        break;
    case 0xaaaa001d: {
        if (!g_MenuFocus_p3 || !g_MenuFocus_p3->IsKindOf(MCID_STAT_BMP_ARR))
            break;
        if (!m_bDragging)
            return MenuPage::Message(msg, a, b);
        m_bDragging = false;
        m_pInfoText->m_state = 0;
        m_pInfoPicture->m_state = 0;
        m_pInfoCaption->m_state = 0;
        m_pSelFrame->m_state = 0;
        float x = (float)g_MenuInput.m_mouseX;
        float y = (float)g_MenuInput.m_mouseY;
        switch (m_dragGroup) {
        case 0:
            // a rack torpedo
            if (m_dragIdx >= 4 && m_dragIdx < 12) {
                m_pDragImage->m_uv[0][0] += m_pDragImage->m_uv[0][2];
                m_pDragImage->m_uv[0][2] = -m_pDragImage->m_uv[0][2];
                if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
                    if (HitTube(x, y))
                        m_pTorpSys->StartTransfer(0, m_dragIdx - 4);
                } else if ((h = HomeHitSlot(x, y, 0, m_nForeInternal)) != -1) {
                    k = a - 0x40030011;
                    if (k >= 4 && k < 12) {
                        if (m_pForeTorp[h]->m_state && m_pExtTorp[k]->m_state) {
                            t = m_pForeTorp[h]->m_current;
                            m_pForeTorp[h]->m_current = m_pExtTorp[k]->m_current;
                            m_pExtTorp[k]->m_current = t;
                            m_slotType[k] = m_pExtTorp[k]->m_current;
                            m_slotType[h + 12] = m_pForeTorp[h]->m_current;
                        } else {
                            ReturnTube();
                            break;
                        }
                    }
                } else if ((h = HitSlotAt(x, y, 0x11, m_nForeTubes + 0x11)) != -1) {
                    k = a - 0x40030011;
                    if (k >= 4 && k < 12) {
                        if (m_pForeTorp[h]->m_state && m_pExtTorp[k]->m_state) {
                            t = m_pForeTorp[h]->m_current;
                            m_pForeTorp[h]->m_current = m_pExtTorp[k]->m_current;
                            m_pExtTorp[k]->m_current = t;
                            m_slotType[k] = m_pExtTorp[k]->m_current;
                            m_slotType[h + 12] = m_pForeTorp[h]->m_current;
                        } else {
                            ReturnTube();
                            break;
                        }
                    }
                } else if (((h = HomeHitTubeAft(x, y, 0x11, m_nForeTubes + 0x11)) != -1 ? h : (h = HomeHitTubeAft(x, y, 0, m_nForeInternal))) != -1) {
                    k = a - 0x40030011;
                    if (k >= 4 && k < 12) {
                        if (m_pExtTorp[h + 4]->m_state && m_pExtTorp[k]->m_state) {
                            t = m_pExtTorp[h + 4]->m_current;
                            m_pExtTorp[h + 4]->m_current = m_pExtTorp[k]->m_current;
                            m_pExtTorp[k]->m_current = t;
                            m_slotType[k] = m_pExtTorp[k]->m_current;
                            m_slotType[GA02_IDX(h + 4, h + 12)] = m_pExtTorp[h + 4]->m_current;   // GA-02
                        } else {
                            ReturnTube();
                            break;
                        }
                    }
                } else if (((h = HomeHitReserve(x, y, 2, m_nAftInternal + 2)) != -1 ? h : (h = HomeHitReserve(x, y, 0, m_nAftInternal))) != -1) {
                    k = a - 0x40030011;
                    if (k >= 4 && k < 12) {
                        if (m_pAftTorp[h]->m_state && m_pExtTorp[k]->m_state) {
                            t = m_pAftTorp[h]->m_current;
                            m_pAftTorp[h]->m_current = m_pExtTorp[k]->m_current;
                            m_pExtTorp[k]->m_current = t;
                            m_slotType[k] = m_pExtTorp[k]->m_current;
                            m_slotType[h + 35] = m_pAftTorp[h]->m_current;
                        } else {
                            ReturnTube();
                            break;
                        }
                    }
                } else if ((h = HomeHitTube(x, y, 0, m_nAftExternal)) != -1) {
                    k = a - 0x40030011;
                    if (k >= 4 && k < 12) {
                        if (m_pExtTorp[h]->m_state && m_pExtTorp[k]->m_state) {
                            t = m_pExtTorp[h]->m_current;
                            m_pExtTorp[h]->m_current = m_pExtTorp[k]->m_current;
                            m_pExtTorp[k]->m_current = t;
                            m_slotType[k] = m_pExtTorp[k]->m_current;
                            m_slotType[GA02_IDX(h, h + 12)] = m_pExtTorp[h]->m_current;   // GA-02
                        } else {
                            ReturnTube();
                            break;
                        }
                    }
                }
            } else if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
                if (m_dragIdx >= 0 && m_dragIdx < 4 && HitReserve(x, y))
                    m_pTorpSys->StartTransfer(1, m_dragIdx);
            } else if (((h = HomeHitReserve(x, y, 2, m_nAftInternal + 2)) != -1 ? h : (h = HomeHitReserve(x, y, 0, m_nAftInternal))) != -1) {
                k = a - 0x40030011;
                if (k >= 0 && k < 4) {
                    if (m_pAftTorp[h]->m_state && m_pExtTorp[k]->m_state) {
                        t = m_pAftTorp[h]->m_current;
                        m_pAftTorp[h]->m_current = m_pExtTorp[k]->m_current;
                        m_pExtTorp[k]->m_current = t;
                        m_slotType[k] = m_pExtTorp[k]->m_current;
                        m_slotType[h + 35] = m_pAftTorp[h]->m_current;
                    } else {
                        ReturnTube();
                        break;
                    }
                }
            } else if ((h = HomeHitTube(x, y, 0, m_nAftExternal)) != -1) {
                k = a - 0x40030011;
                if (k >= 0 && k < 4) {
                    if (m_pExtTorp[h]->m_state && m_pExtTorp[k]->m_state) {
                        t = m_pExtTorp[h]->m_current;
                        m_pExtTorp[h]->m_current = m_pExtTorp[k]->m_current;
                        m_pExtTorp[k]->m_current = t;
                        m_slotType[GA02_IDX(k, k + 12)] = m_pExtTorp[k]->m_current;   // GA-02
                        m_slotType[GA02_IDX(h, h + 12)] = m_pExtTorp[h]->m_current;   // GA-02
                    } else {
                        ReturnTube();
                        break;
                    }
                }
            } else if ((h = HomeHitTubeAft(x, y, 0, m_nForeTubes + 0x11)) != -1) {
                k = a - 0x40030011;
                if (k >= 0 && k < 4) {
                    if (m_pExtTorp[h + 4]->m_state && m_pExtTorp[k]->m_state) {
                        t = m_pExtTorp[h + 4]->m_current;
                        m_pExtTorp[h + 4]->m_current = m_pExtTorp[k]->m_current;
                        m_pExtTorp[k]->m_current = t;
                        m_slotType[GA02_IDX(k, k + 12)] = m_pExtTorp[k]->m_current;   // GA-02
                        m_slotType[GA02_IDX(h + 4, h + 12)] = m_pExtTorp[h + 4]->m_current;   // GA-02
                    } else {
                        ReturnTube();
                        break;
                    }
                }
            } else if ((h = HomeHitSlot(x, y, 0, m_nForeTubes + 0x11)) != -1) {
                k = a - 0x40030011;
                if (k >= 0 && k < 4) {
                    if (m_pForeTorp[h]->m_state && m_pExtTorp[k]->m_state) {
                        t = m_pForeTorp[h]->m_current;
                        m_pForeTorp[h]->m_current = m_pExtTorp[k]->m_current;
                        m_pExtTorp[k]->m_current = t;
                        m_slotType[h + 12] = m_pForeTorp[h]->m_current;
                        m_slotType[GA02_IDX(k, k + 12)] = m_pExtTorp[k]->m_current;   // GA-02
                    } else {
                        ReturnTube();
                        break;
                    }
                }
            }
            m_pExtTorp[m_dragIdx]->MoveTo(m_pos1[m_dragIdx][0], m_pos1[m_dragIdx][1], m_pExtTorp[m_dragIdx]->m_w, m_pExtTorp[m_dragIdx]->m_h, 0);
            m_pDragImage->m_state = 0;
            break;
        case 1:
            // a stored torpedo (m_bDragTube false) or a fore tube
            if (!m_bDragTube) {
                h = HitSlot(x, y, 0x11, m_nForeTubes + 0x11, false);
                if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
                    if (h != -1 && m_pForeTorp[h]->m_current == 13) {
                        m_pTorpSys->ReloadTube(h - 0x11, m_dragIdx);
                    } else {
                        h = HitSlot(x, y, 0, m_nForeInternal, true);
                        if (h != -1) {
                            amun_Torpedo* torp = m_pTorpSys->m_Banks[0].m_ppSlots[h];
                            m_pTorpSys->m_Banks[0].m_ppSlots[h] = m_pTorpSys->m_Banks[0].m_ppSlots[m_dragIdx];
                            m_pTorpSys->m_Banks[0].m_ppSlots[m_dragIdx] = torp;
                            t = m_pForeTorp[h]->m_current;
                            m_pForeTorp[h]->m_current = m_pForeTorp[m_dragIdx]->m_current;
                            m_pForeTorp[m_dragIdx]->m_current = t;
                            m_slotType[h + 12] = m_pForeTorp[h]->m_current;
                            m_slotType[m_dragIdx + 12] = m_pForeTorp[m_dragIdx]->m_current;
                        }
                    }
                } else if (((h = HomeHitSlot(x, y, 0x11, m_nForeTubes + 0x11)) != -1 ? h : (h = HomeHitSlot(x, y, 0, m_nForeInternal))) != -1) {
                    k = a - 0x40040031;
                    if (k >= 0 && k < m_nForeInternal) {
                        if (m_pForeTorp[h]->m_state && m_pForeTorp[k]->m_state) {
                            t = m_pForeTorp[h]->m_current;
                            m_pForeTorp[h]->m_current = m_pForeTorp[k]->m_current;
                            m_pForeTorp[k]->m_current = t;
                            m_slotType[h + 12] = m_pForeTorp[h]->m_current;
                            m_slotType[k + 12] = m_pForeTorp[k]->m_current;
                        } else {
                            ReturnSlot();
                            break;
                        }
                    }
                } else if ((h = HomeHitTubeAft(x, y, 0x11, m_nForeTubes + 0x11)) != -1) {
                    k = a - 0x40040031;
                    if (k >= 0 && k < 0x11) {
                        if (m_pExtTorp[h + 4]->m_state && m_pForeTorp[k]->m_state) {
                            t = m_pExtTorp[h + 4]->m_current;
                            m_pExtTorp[h + 4]->m_current = m_pForeTorp[k]->m_current;
                            m_pForeTorp[k]->m_current = t;
                            m_slotType[h + 4] = m_pExtTorp[h + 4]->m_current;
                            m_slotType[k + 12] = m_pForeTorp[k]->m_current;
                        } else {
                            ReturnSlot();
                            break;
                        }
                    }
                } else if (((h = HomeHitReserve(x, y, 0, m_nAftTubes)) != -1 ? h : (h = HomeHitReserve(x, y, 2, m_nAftInternal + 2))) != -1) {
                    k = a - 0x40040031;
                    if (k >= 0 && k < 0x11) {
                        if (m_pAftTorp[h]->m_state && m_pForeTorp[k]->m_state) {
                            t = m_pAftTorp[h]->m_current;
                            m_pAftTorp[h]->m_current = m_pForeTorp[k]->m_current;
                            m_pForeTorp[k]->m_current = t;
                            m_slotType[h + 35] = m_pAftTorp[h]->m_current;
                            m_slotType[k + 12] = m_pForeTorp[k]->m_current;
                        } else {
                            ReturnSlot();
                            break;
                        }
                    }
                } else if ((h = HomeHitTube(x, y, 2, m_nAftInternal + 2)) != -1) {
                    k = a - 0x40040031;
                    if (k >= 0 && k < 0x11) {
                        if (m_pExtTorp[h]->m_state && m_pForeTorp[k]->m_state) {
                            t = m_pExtTorp[h]->m_current;
                            m_pExtTorp[h]->m_current = m_pForeTorp[k]->m_current;
                            m_pForeTorp[k]->m_current = t;
                            m_slotType[h] = m_pExtTorp[h]->m_current;
                            m_slotType[k + 12] = m_pForeTorp[k]->m_current;
                        } else {
                            ReturnSlot();
                            break;
                        }
                    }
                } else if ((h = HomeHitTube(x, y, 0, m_nAftTubes)) != -1) {
                    k = a - 0x40040031;
                    if (k >= 0 && k < 0x11) {
                        if (m_pExtTorp[h]->m_state && m_pExtTorp[k]->m_state) {   // m_pExtTorp[k]: original slip
                            t = m_pExtTorp[h]->m_current;
                            m_pExtTorp[h]->m_current = m_pForeTorp[k]->m_current;
                            m_pForeTorp[k]->m_current = t;
                            m_slotType[h] = m_pExtTorp[h]->m_current;
                            m_slotType[k + 12] = m_pForeTorp[k]->m_current;
                        } else {
                            ReturnSlot();
                            break;
                        }
                    }
                }
                m_pForeTorp[m_dragIdx]->MoveTo(m_pos2[m_dragIdx][0], m_pos2[m_dragIdx][1], m_pForeTorp[m_dragIdx]->m_w, m_pForeTorp[m_dragIdx]->m_h, 0);
                m_pDragImage->m_state = 0;
                m_pDragImage->m_uv[0][0] += m_pDragImage->m_uv[0][2];
                m_pDragImage->m_uv[0][2] = -m_pDragImage->m_uv[0][2];    // case tail written in both m_bDragTube branches
            } else {
                if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
                    if (HitTube(x, y) && m_pForeTorp[m_dragIdx]->m_barFill == 0.0f)
                        m_pTorpSys->UnloadTube(m_dragIdx - 0x11);
                } else if ((h = HomeHitSlot(x, y, 0, m_nForeInternal)) != -1) {
                    k = a - 0x40040031;
                    if (k >= 0x11 && k < m_nForeTubes + 0x11) {
                        if (m_pForeTorp[h]->m_state && m_pForeTorp[k]->m_state) {
                            t = m_pForeTorp[h]->m_current;
                            m_pForeTorp[h]->m_current = m_pForeTorp[k]->m_current;
                            m_pForeTorp[k]->m_current = t;
                            m_slotType[h + 12] = m_pForeTorp[h]->m_current;
                            m_slotType[k + 12] = m_pForeTorp[k]->m_current;
                        } else {
                            ReturnSlot();
                            break;
                        }
                    }
                } else if ((h = HomeHitTubeAft(x, y, 0, m_nForeInternal)) != -1) {
                    k = a - 0x40040031;
                    if (k >= 0x11 && k < 0x17) {
                        if (m_pExtTorp[h + 4]->m_state && m_pForeTorp[k]->m_state) {
                            t = m_pExtTorp[h + 4]->m_current;
                            m_pExtTorp[h + 4]->m_current = m_pForeTorp[k]->m_current;
                            m_pForeTorp[k]->m_current = t;
                            m_slotType[h + 4] = m_pExtTorp[h + 4]->m_current;
                            m_slotType[k + 12] = m_pForeTorp[k]->m_current;
                        } else {
                            ReturnSlot();
                            break;
                        }
                    }
                } else if ((h = HomeHitSlot(x, y, 0, m_nForeTubes + 0x11)) != -1) {
                    k = a - 0x40040031;
                    if (k >= 0x11 && k < 0x17) {
                        if (m_pForeTorp[h]->m_state && m_pForeTorp[k]->m_state) {
                            t = m_pForeTorp[h]->m_current;
                            m_pForeTorp[h]->m_current = m_pForeTorp[k]->m_current;
                            m_pForeTorp[k]->m_current = t;
                            m_slotType[h + 12] = m_pForeTorp[h]->m_current;
                            m_slotType[k + 12] = m_pForeTorp[k]->m_current;
                        } else {
                            ReturnSlot();
                            break;
                        }
                    }
                } else if ((h = HomeHitTubeAft(x, y, 0, m_nForeInternal)) != -1) {
                    k = a - 0x40040031;
                    if (k >= 0x11 && k < 0x17) {
                        if (m_pExtTorp[h + 4]->m_state && m_pForeTorp[k]->m_state) {
                            t = m_pExtTorp[h + 4]->m_current;
                            m_pExtTorp[h + 4]->m_current = m_pForeTorp[k]->m_current;
                            m_pForeTorp[k]->m_current = t;
                            m_slotType[GA02_IDX(h + 4, h + 12)] = m_pExtTorp[h + 4]->m_current;   // GA-02
                            m_slotType[k + 12] = m_pForeTorp[k]->m_current;
                        } else {
                            ReturnSlot();
                            break;
                        }
                    }
                } else if (((h = HomeHitReserve(x, y, 0, m_nAftTubes)) != -1 ? h : (h = HomeHitReserve(x, y, 2, m_nAftInternal + 2))) != -1) {
                    k = a - 0x40040031;
                    if (k >= 0x11 && k < 0x17) {
                        if (m_pAftTorp[h]->m_state && m_pForeTorp[k]->m_state) {
                            t = m_pAftTorp[h]->m_current;
                            m_pAftTorp[h]->m_current = m_pForeTorp[k]->m_current;
                            m_pForeTorp[k]->m_current = t;
                            m_slotType[h + 35] = m_pAftTorp[h]->m_current;
                            m_slotType[k + 12] = m_pForeTorp[k]->m_current;
                        } else {
                            ReturnSlot();
                            break;
                        }
                    }
                } else if ((h = HomeHitTube(x, y, 0, m_nAftTubes)) != -1) {
                    k = a - 0x40040031;
                    if (k >= 0x11 && k < 0x17) {
                        if (m_pExtTorp[h]->m_state && m_pForeTorp[k]->m_state) {
                            t = m_pExtTorp[h]->m_current;
                            m_pExtTorp[h]->m_current = m_pForeTorp[k]->m_current;
                            m_pForeTorp[k]->m_current = t;
                            m_slotType[h] = m_pExtTorp[h]->m_current;
                            m_slotType[k + 12] = m_pForeTorp[k]->m_current;
                        } else {
                            ReturnSlot();
                            break;
                        }
                    }
                } else if ((h = HomeHitTube(x, y, 2, m_nAftInternal + 2)) != -1) {
                    k = a - 0x40040031;
                    if (k >= 0x11 && k < 0x17) {
                        if (m_pExtTorp[h]->m_state && m_pForeTorp[k]->m_state) {
                            t = m_pExtTorp[h]->m_current;
                            m_pExtTorp[h]->m_current = m_pForeTorp[k]->m_current;
                            m_pForeTorp[k]->m_current = t;
                            m_slotType[h] = m_pExtTorp[h]->m_current;
                            m_slotType[k + 12] = m_pForeTorp[k]->m_current;
                        } else {
                            ReturnSlot();
                            break;
                        }
                    }
                }
                m_pForeTorp[m_dragIdx]->MoveTo(m_pos2[m_dragIdx][0], m_pos2[m_dragIdx][1], m_pForeTorp[m_dragIdx]->m_w, m_pForeTorp[m_dragIdx]->m_h, 0);
                m_pDragImage->m_state = 0;
                m_pDragImage->m_uv[0][0] += m_pDragImage->m_uv[0][2];
                m_pDragImage->m_uv[0][2] = -m_pDragImage->m_uv[0][2];
            }
            break;
        case 2:
            // an aft tube (m_bDragTube) or an aft reserve torpedo
            if (!m_bDragTube) {
                // GA-03 (B, AftReloadDragSlot): the original loads the aft bank slot numbered like the target tube
                // (h) and bounds the tube hit test by the aft room's size (m_nAftInternal); the fix loads the dragged reserve
                // (m_pAftTorp[2..3] = aft bank slots 0..1, as UpdateGroupSlot shows them) and tests the aft tubes (m_nAftTubes).
                h = HitReserveAt(x, y, 0, STAB_FIX_SEL(AftReloadDragSlot, m_nAftTubes, m_nAftInternal));
                if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
                    if (h != -1 && m_pAftTorp[h]->m_current == 13)
                        m_pTorpSys->ReloadTube(m_nForeTubes + h, STAB_FIX_SEL(AftReloadDragSlot, m_dragIdx - 2, h));
                } else if (((h = HomeHitReserve(x, y, 0, m_nAftTubes)) != -1 ? h : (h = HomeHitReserve(x, y, 2, m_nAftTubes + 2))) != -1) {
                    k = a - 0x40050011;
                    if (k >= 2 && k < 4) {
                        if (m_pAftTorp[h]->m_state && m_pAftTorp[k]->m_state) {
                            t = m_pAftTorp[h]->m_current;
                            m_pAftTorp[h]->m_current = m_pAftTorp[k]->m_current;
                            m_pAftTorp[k]->m_current = t;
                            m_slotType[h + 35] = m_pAftTorp[h]->m_current;
                            m_slotType[k + 35] = m_pAftTorp[k]->m_current;
                        } else {
                            ReturnReserve();
                            break;
                        }
                    }
                } else if (((h = HomeHitTube(x, y, 0, m_nAftTubes)) != -1 ? h : (h = HomeHitTube(x, y, 2, m_nAftInternal + 2))) != -1) {
                    k = a - 0x40050011;
                    if (k >= 2 && k < 4) {
                        if (m_pExtTorp[h]->m_state && m_pAftTorp[k]->m_state) {
                            t = m_pExtTorp[h]->m_current;
                            m_pExtTorp[h]->m_current = m_pAftTorp[k]->m_current;
                            m_pAftTorp[k]->m_current = t;
                            m_slotType[h] = m_pExtTorp[h]->m_current;
                            m_slotType[k + 35] = m_pAftTorp[k]->m_current;
                        } else {
                            ReturnReserve();
                            break;
                        }
                    }
                } else if ((h = HomeHitTubeAft(x, y, 0, m_nForeInternal)) != -1) {
                    k = a - 0x40050011;
                    if (k >= 2 && k < 4) {
                        if (m_pExtTorp[h + 4]->m_state && m_pAftTorp[k]->m_state) {
                            t = m_pExtTorp[h + 4]->m_current;
                            m_pExtTorp[h + 4]->m_current = m_pAftTorp[k]->m_current;
                            m_pAftTorp[k]->m_current = t;
                            m_slotType[GA02_IDX(h + 4, h + 12)] = m_pExtTorp[h + 4]->m_current;   // GA-02
                            m_slotType[k + 35] = m_pAftTorp[k]->m_current;
                        } else {
                            ReturnReserve();
                            break;
                        }
                    }
                } else if ((h = HomeHitSlot(x, y, 0, m_nForeTubes + 0x11)) != -1) {
                    k = a - 0x40050011;
                    if (k >= 2 && k < 4) {
                        if (m_pForeTorp[h]->m_state && m_pAftTorp[k]->m_state) {
                            t = m_pForeTorp[h]->m_current;
                            m_pForeTorp[h]->m_current = m_pAftTorp[k]->m_current;
                            m_pAftTorp[k]->m_current = t;
                            m_slotType[h + 12] = m_pForeTorp[h]->m_current;
                            m_slotType[k + 35] = m_pAftTorp[k]->m_current;
                        } else {
                            ReturnReserve();
                            break;
                        }
                    }
                }
            } else if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
                if (HitReserve(x, y) && m_pAftTorp[m_dragIdx]->m_barFill == 0.0f)
                    m_pTorpSys->UnloadTube(m_nForeTubes + m_dragIdx);
            } else {
                // no `else` after the first test (original)
                if ((h = HomeHitReserve(x, y, 0, m_nAftTubes)) != -1) {
                    k = a - 0x40050011;
                    if (k >= 0 && k < 2) {
                        if (m_pAftTorp[h]->m_state && m_pAftTorp[k]->m_state) {
                            t = m_pAftTorp[k]->m_current;   // the swap read from the k side first (same values)
                            m_pAftTorp[k]->m_current = m_pAftTorp[h]->m_current;
                            m_pAftTorp[h]->m_current = t;
                            m_slotType[h + 35] = m_pAftTorp[h]->m_current;
                            m_slotType[k + 35] = m_pAftTorp[k]->m_current;
                        } else {
                            ReturnReserve();
                            break;
                        }
                    }
                }
                if ((h = HomeHitReserve(x, y, 2, m_nAftInternal + 2)) != -1) {
                    k = a - 0x40050011;
                    if (k >= 0 && k < 2) {
                        if (m_pAftTorp[h]->m_state && m_pAftTorp[k]->m_state) {
                            t = m_pAftTorp[h]->m_current;
                            m_pAftTorp[h]->m_current = m_pAftTorp[k]->m_current;
                            m_pAftTorp[k]->m_current = t;
                            m_slotType[h + 35] = m_pAftTorp[h]->m_current;
                            m_slotType[k + 35] = m_pAftTorp[k]->m_current;
                        } else {
                            ReturnReserve();
                            break;
                        }
                    }
                } else if ((h = HomeHitTube(x, y, 0, m_nAftExternal)) != -1) {
                    k = a - 0x40050011;
                    if (k >= 0 && k < 2) {
                        if (m_pExtTorp[h]->m_state && m_pAftTorp[k]->m_state) {
                            t = m_pExtTorp[h]->m_current;
                            m_pExtTorp[h]->m_current = m_pAftTorp[k]->m_current;
                            m_pAftTorp[k]->m_current = t;
                            m_slotType[h] = m_pExtTorp[h]->m_current;
                            m_slotType[k + 35] = m_pAftTorp[k]->m_current;
                        } else {
                            ReturnReserve();
                            break;
                        }
                    }
                } else if ((h = HomeHitReserve(x, y, 0, m_nAftExternal)) != -1) {
                    k = a - 0x40050011;
                    if (k >= 0 && k < 2) {
                        if (m_pAftTorp[h]->m_state && m_pAftTorp[k]->m_state) {
                            t = m_pAftTorp[h]->m_current;
                            m_pAftTorp[h]->m_current = m_pAftTorp[k]->m_current;
                            m_pAftTorp[k]->m_current = t;
                            m_slotType[h + 35] = m_pAftTorp[h]->m_current;
                            m_slotType[k + 35] = m_pAftTorp[k]->m_current;
                        } else {
                            ReturnReserve();
                            break;
                        }
                    }
                } else if ((h = HomeHitTubeAft(x, y, 0, 0x11)) != -1) {
                    k = a - 0x40050011;
                    if (k >= 0 && k < 2) {
                        if (m_pExtTorp[h + 4]->m_state && m_pAftTorp[k]->m_state) {
                            t = m_pExtTorp[h + 4]->m_current;
                            m_pExtTorp[h + 4]->m_current = m_pAftTorp[k]->m_current;
                            m_pAftTorp[k]->m_current = t;
                            m_slotType[GA02_IDX(h + 4, h + 12)] = m_pExtTorp[h + 4]->m_current;   // GA-02
                            m_slotType[k + 35] = m_pAftTorp[k]->m_current;
                        } else {
                            ReturnReserve();
                            break;
                        }
                    }
                } else if ((h = HomeHitSlot(x, y, 0, m_nForeTubes + 0x11)) != -1) {
                    k = a - 0x40050011;
                    if (k >= 0 && k < 2) {
                        if (m_pForeTorp[h]->m_state && m_pAftTorp[k]->m_state) {
                            t = m_pForeTorp[h]->m_current;
                            m_pForeTorp[h]->m_current = m_pAftTorp[k]->m_current;
                            m_pAftTorp[k]->m_current = t;
                            m_slotType[h + 12] = m_pForeTorp[h]->m_current;
                            m_slotType[k + 35] = m_pAftTorp[k]->m_current;
                        } else {
                            ReturnReserve();
                            break;
                        }
                    }
                }
            }
            m_pAftTorp[m_dragIdx]->MoveTo(m_pos3[m_dragIdx][0], m_pos3[m_dragIdx][1], m_pAftTorp[m_dragIdx]->m_w, m_pAftTorp[m_dragIdx]->m_h, 0);
            m_pDragImage->m_state = 0;
            break;
        }
        if (!(g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) && STAB_FIX(FixPortDropSelection)) {
            // A3-G1-40 (B, FixPortDropSelection): frame and info of the dragged slot in its own group, and that slot
            // becomes the selection a purchase loads (no click follows a drag: m_infoSlot / m_infoGroup kept the previous slot)
            int i40 = m_dragIdx;
            if (m_dragGroup == 0 && i40 >= 0 && i40 < 12)
                ShowInfo(m_pExtFrame[i40], m_pExtTorp[i40], m_pExtTorp[i40]->m_current);
            else if (m_dragGroup == 1 && i40 >= 0 && i40 < 23)
                ShowInfo(m_pForeFrame[i40], m_pForeTorp[i40], m_pForeTorp[i40]->m_current);
            else if (m_dragGroup == 2 && i40 >= 0 && i40 < 4)
                ShowInfo(m_pAftFrame[i40], m_pAftTorp[i40], m_pAftTorp[i40]->m_current);
            else
                i40 = -1;
            if (i40 >= 0) {
                m_infoSlot = i40;
                m_infoGroup = m_dragGroup;
            }
        } else
        if (!(g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()))
            ShowInfo(m_pForeFrame[m_dragIdx], m_pForeTorp[m_dragGroup], m_pForeTorp[m_dragGroup]->m_current);    // m_dragGroup: original slip
        m_dragIdx = -1;
        m_dragGroup = -1;
        m_bDragTube = true;
        break;
    }
    case 0xaaaa0004:
        if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(MCID_STAT_BMP_ARR)) {
            int i = a - 0x40030011;
            if (i >= 0 && i < 12) {
                ShowInfo(m_pExtFrame[i], m_pExtTorp[i], m_pExtTorp[i]->m_current);
                m_infoSlot = i;
                m_infoGroup = 0;
            } else {
                i = a - 0x40040031;
                if (i >= 0 && i < 23) {
                    ShowInfo(m_pForeFrame[i], m_pForeTorp[i], m_pForeTorp[i]->m_current);
                    m_infoSlot = i;
                    m_infoGroup = 1;
                } else {
                    i = a - 0x40050011;
                    if (i >= 0 && i < 4) {
                        ShowInfo(m_pAftFrame[i], m_pAftTorp[i], m_pAftTorp[i]->m_current);
                        m_infoSlot = i;
                        m_infoGroup = 2;
                    }
                }
            }
        } else if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(MCID_BUTTON) && a - 0x40000003 == 0) {
            ShowGamePage(0x1000000, true, 0);
            ShowGamePage(0x40000000, false, 0);
        }
        break;
    case 0xaaaa0005:
        if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(MCID_CHECK_BOX) && a - 0x40000007 == 0) {
            m_pTorpSys->SetAutoReload(m_pAutoReloadBox->m_checked);
            m_bAutoReload = m_pAutoReloadBox->m_checked;
        }
        break;
    }
    return MenuPage::Message(msg, a, b);
}

// FUNCTION: SH3 0x0040d5b0 CTorpedoNet::`scalar deleting destructor'
// FUNCTION: SH3 0x0040d5f0 CPageTorpedo::`scalar deleting destructor'

// Page closed: ends a drag, hides the info box, resets the drag state, goes back.
// FUNCTION: SH3 0x00410000
void CPageTorpedo::Refresh()
{
    if (m_bDragging)
        { Message(0xaaaa001d, 0, 0); STAB_DO(m_bDragging = false) }   // GA-16: the drop handler can leave the drag flag set
    MenuPage::Refresh();
    m_pInfoText->m_state = 0;
    m_pInfoPicture->m_state = 0;
    m_pInfoCaption->m_state = 0;
    m_pSelFrame->m_state = 0;
    m_bDragTube = true;
    m_unused_70c = true;
    m_dragIdx = -1;
    m_dragGroup = -1;
    m_infoSlot = -1;
    m_infoGroup = -1;
    Show(false, 0, true);
    Back();
}

// FUNCTION: SH3 0x004100a0 CNetStream::SerializeUChar
//   (inline; cl inlines it into Serialize below and still emits the out-of-line copy)
inline bool CNetStream::SerializeUChar(unsigned char* v)
{
    if (writing)
        return WriteByteI(*v);
    return ReadByteI(v);
}

// Network form of the room configuration: the 39 slot types, the counts and the auto-reload
// flag, ints big-endian.
// FUNCTION: SH3 0x00410110
void CTorpedoNet::Serialize(MsgNet::CMsgStream* stream)
{
    CTorpStream* s = (CTorpStream*)stream;
    for (int i = 0; i < 39; i++)
        s->SerializeIntInl(&m_slotType[i]);
    s->SerializeIntInl(&m_roomCounts[0]);
    s->SerializeIntInl(&m_roomCounts[1]);
    s->SerializeIntInl(&m_roomCounts[2]);
    s->SerializeIntInl(&m_nForeInternal);
    s->SerializeIntInl(&m_nAftInternal);
    s->SerializeIntInl(&m_nAftExternal);
    s->SerializeIntInl(&m_nAftTubes);
    s->SerializeIntInl(&m_nForeTubes);
    s->SerializeUChar((unsigned char*)&m_bAutoReload); STAB_DO(for (int k = 0; k < 39; k++) if (m_slotType[k] < -1 || m_slotType[k] > 13) m_slotType[k] = -1; m_roomCounts[0] = StabClamp(m_roomCounts[0], 0, 12); m_roomCounts[1] = StabClamp(m_roomCounts[1], 0, 23); m_roomCounts[2] = StabClamp(m_roomCounts[2], 0, 4); m_nForeInternal = StabClamp(m_nForeInternal, 0, 17); m_nAftInternal = StabClamp(m_nAftInternal, 0, 2); m_nAftExternal = StabClamp(m_nAftExternal, 0, 4); m_nAftTubes = StabClamp(m_nAftTubes, 0, 2); m_nForeTubes = StabClamp(m_nForeTubes, 0, 6))   // GA-07: counts and types from the stream bounded by the page's tables
}
