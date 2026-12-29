// PeriscopeView.cpp -- sh3.exe 0x4b0050-0x4b26af (TU boundaries: Menu/TU_MAP.md).
// The overlay logic of the periscope / UZO pages (sh3.exe): the target data texts (range, AoB, speed,
// bearing), the manual targeting tools -- stadimeter range from the handle drag, speed from a
// stopwatch-timed bearing change -- the tube lamps, the bearing scale and compass, the target
// marker, and CPeriscopeKeys (the height gauge and bar at the side of the view).  All functions have
// complete bodies (MenuStub.h is still included, unused).  Several method names were given before
// their behaviour was understood (ZoomIn / ZoomOut / CanRaise / CanZoomOut ...); the comments
// above each function say what it does.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../SH3/Game.h"
#include "../SH3/GameShared.h"
#include "../SH3/_pending_game_decls.h"
#include "../Utils/Utils.h"
#include "../SH3/Pages/MenuUtils.h"
#include "MenuStub.h"
#ifdef CP_ENABLED                           // community-patch options (docs/community-patches/PLAN.md, WP2)
#include "../CommunityPatches/CPTycho.h"
#else                                       // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_TYCHO(field, vanilla)            vanilla
#endif
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../Modernization/Modernization.h"
#else                                       // the byte-identical build: nothing (no include)
#define MOD_VIEW_ENTER_LAYOUT(cam)
#define MOD_UI_REAPPLY(cam)
#endif
#include "../Stability/Stability.h"
STAB_SWITCH(PeriscopeNameLength, 1)   // UI-34
STAB_SWITCH(FixScopeTargetPointer, 1) // A3-G2-14
#include "Periscope.h"                   // CPeriscopeView, CPeriscopeKeys (and CPeriscopePage)
#include "../Mission/TDC.h"
// Mission (MisContacts.cpp): the player's weapon/targeting object.
#include "../Mission/SubTargeting.h"
extern bool g_bRealismRecognition;                                              // 0x5546c8 (MisContacts.cpp)

struct sUnitContact;
// Mission (MisSelection.cpp)
void Selection_Set(sUnitContact* contact, int a, int b);                       // 0x4b8bf0

#include "../game/GameInfoSensor.h"     // CGameInfoTorpedo: the torpedo list (s_head, s_current)

class CPeriscopePage;

static const char s_dash[] = "-"; extern const float g_periscopeHead5 = 5.0f;   // our names: the head of the TU's .rdata, 0x529be4 / 0x529be8 (no code reads the 5.0f)
static const Quat s_colorDay = { 0.0f, 0.0f, 0.0f, 0.5f };      // 0x529bec
static const Quat s_colorNight = { 0.4f, 0.7f, 0.4f, 0.5f };    // 0x529bfc

inline bool IsSunUp()           // PeriscopeState.cpp's 0x473850, inlined
{
    CGameSim* sim = g_pGame->m_sim;
    return sim && sim->m_sun && sim->m_sun->world.t[1] >= 0.0f;   // the sun's height
}


// Mission: the targeting object's weapon state (g_pSubWeapon +4 -> +4 -> tubes).
#include "../Mission/MisSelection.h"   // CMisSelection::m_pView: the player's unit_Submarine
#include "../Sim/Submarine.h"          // unit_Submarine::m_pParts: the masts (obj_Extensible)
#include "../Sim/Extensible.h"
// (were the CTubeState / CWeaponsView / CSubWeaponView views)

extern sUnitContact* g_pHighlighted;                                           // 0x5547e8 (MisSelection.cpp)
extern sUnitContact* g_pOwnContact;                                            // 0x554698 (MisContacts.cpp)
extern sUnitContact* g_pAimedContact;                                          // 0x5547f0 (MisSelection.cpp)
bool IsTimeStopped();                                                           // 0x4028d0 (Game.cpp)
extern sUnitContact* g_pSourceContact;                                         // 0x5547ec (MisSelection.cpp)
#include "Gui\GuiDials.h"                                                      // g_pGuiDials 0x5543dc

// FUNCTION: SH3 0x004b0050
CPeriscopeView::CPeriscopeView(CPeriscopePage* page)
{
    m_page = (MenuItem*)page;
    int i;
    for (i = 0; i < 7; i++)
        m_texts[i][0] = 0;
    m_lockState = 0;
    for (i = 0; i < 6; i++)
        m_tubeState[i] = 0;
    for (i = 0; i < 6; i++) {
        m_lampB[i] = 0;
        m_lampA[i] = 0;
    }
    m_raiseDrag = false;
    m_raiseHandle = 0;
    m_zoomHandle = 0;
    m_watchButton = 0;
    m_stadiButton = 0;
    m_dragY = 0;
    m_watchBearing = 0;
    m_watchTime = 0;
    m_dragStart = 0;
    m_stadiAngle = 0;
    for (i = 0; i < 20; i++)
        m_ticks[i] = 0;
    m_cy = 0;
    m_cx = 0;
    m_hh = 0;
    m_hw = 0;
    m_compass = 0;
    m_bDayColor = true;
    m_nightOverlayB = 0;
    m_nightOverlayA = 0;
    m_recogOff = 0;
    m_recog = 0;
    m_recogShown = false;
    m_dialsLocked = false;
    m_recogModeText = 0;
    m_tickScale = 1.0f;
}

// Binds the page's items (ids relative to the page id) to the texts and fields above: the data text
// items of the different page layouts (0x4005x, 0xb005x, 0xc005x, 0xd005x), the bearing digits
// (0x90002..), the edit groups, the lock lamp (0x80006), the tube lamps (0x10001.. / 0x10011..), the
// torpedo-follow buttons (0x50001..), the scale group (0x60000), the two drag handles and the compass.
// FUNCTION: SH3 0x004b01a0
void CPeriscopeView::SaveScrollOrigin()
{
    unsigned int id = m_page->ID[0];
    MenuItem* it;
    if ((it = m_page->FindByID(id + 0x40051, 0, false)) != 0)
        it->SetText(m_texts[0]);
    if ((it = m_page->FindByID(id + 0x40052, 0, false)) != 0)
        it->SetText(m_texts[1]);
    if ((it = m_page->FindByID(id + 0x40053, 0, false)) != 0)
        it->SetText(m_texts[2]);
    if ((it = m_page->FindByID(id + 0x40054, 0, false)) != 0)
        it->SetText(m_texts[3]);
    if ((it = m_page->FindByID(id + 0xb0051, 0, false)) != 0)
        it->SetText(m_texts[0]);
    if ((it = m_page->FindByID(id + 0xb0052, 0, false)) != 0)
        it->SetText(m_texts[1]);
    if ((it = m_page->FindByID(id + 0xb0055, 0, false)) != 0)
        it->SetText(m_texts[4]);
    if ((it = m_page->FindByID(id + 0xb0056, 0, false)) != 0)
        it->SetText(m_texts[5]);
    if ((it = m_page->FindByID(id + 0xc0053, 0, false)) != 0)
        it->SetText(m_texts[2]);
    if ((it = m_page->FindByID(id + 0xd0051, 0, false)) != 0)
        it->SetText(m_texts[0]);
    if ((it = m_page->FindByID(id + 0xd0054, 0, false)) != 0)
        it->SetText(m_texts[3]);
    if ((it = m_page->FindByID(id + 0xd0057, 0, false)) != 0)
        it->SetText(m_texts[6]);
    int i;
    for (i = 0; i < 3; i++) {
        m_digits[i][0] = '0';
        m_digits[i][1] = 0;
        if ((it = m_page->FindByID(id + i + 0x90002, 0, false)) != 0)
            it->MenuText::SetText(m_digits[i]);
    }
    m_editing = 0;
    m_tubes[0] = m_page->FindByID(id + 0x40000, 0, false);
    m_tubes[1] = m_page->FindByID(id + 0xb0000, 0, false);
    m_tubes[2] = m_page->FindByID(id + 0xc0000, 0, false);
    m_tubes[3] = m_page->FindByID(id + 0xd0000, 0, false);
    m_tubes[4] = m_page->FindByID(id + 0xa0001, 0, false);
    m_tubes[5] = m_page->FindByID(id + 0xa0002, 0, false);
    if ((it = m_page->FindByID(id + 0x80006, 0, false)) != 0)
        m_lockState = &((MenuStatBmpArray*)it)->m_current;
    for (i = 0; i < 6; i++) {
        m_lampA[i] = m_page->FindByID(id + 0x10001 + i, 0, true);
        m_lampB[i] = m_page->FindByID(id + 0x10011 + i, 0, true);
        if (m_lampB[i])
            ((MenuControl*)m_lampB[i])->m_focusable = 0;
    }
    for (i = 0; i < 6; i++) {
        it = m_page->FindByID(id + i + 0x50001, 0, true);
        m_tubeState[i] = it ? &((MenuStatBmpArray*)it)->m_current : 0;
    }
    MenuItem* group = m_page->FindByID(id + 0x60000, 0, true);
    if (group)
        for (it = group->m_children; it; it = (MenuItem*)it->next)
            if (it->IsKindOf(MCID_CONTROL))
                ((MenuControl*)it)->m_focusable = 0;
    m_zoomHandle = m_page->FindByID(id + 0xb0055, 0, false);
    m_raiseHandle = m_page->FindByID(id + 0xd0057, 0, false);
    m_stadiButton = m_page->FindByID(id + 0xb0004, 0, false);
    m_watchButton = m_page->FindByID(id + 0xd0004, 0, false);
    m_compass = m_page->FindByID(id + 4, 0, false);
    m_nightOverlayA = m_page->FindByID(id + 0x120000, m_page, true);
    m_nightOverlayB = m_page->FindByID(id + 0x130000, m_page, true);
    m_recogOff = m_page->FindByID(id + 7, 0, false);
    m_recog = g_pGame ? (MenuItem*)((sRuntimeInstance*)g_pGame->m_children)->FindByID(0x25000000, 0, false) : 0;
}

// FUNCTION: SH3 0x004b05f0
void CPeriscopeView::Refresh()
{
    m_recogShown = STAB_SEL(m_recog && m_recog->m_state == 1, m_recog->m_state == 1);   // UI-33: no recognition page
    STAB_DO(if (!m_recog) { m_editing = 0; return; }) m_recog->m_state = 0;   // UI-33
    m_editing = 0;
    Selection_Set(0, 1, 0);
}

// Shows as many tube lamps as the boat has tubes, and the stern-tube group if the last tube is a stern tube.
// FUNCTION: SH3 0x004b0630
void CPeriscopeView::OnOpen()
{
    unsigned int id = m_page->ID[0];
    CTDC* tdc = g_pSubWeapon->m_pTDC;
    int n = tdc ? tdc->GetTubeCount() : 0;
    for (int i = 0; i < 6; i++) {
        int on = n > i;
        if (m_lampA[i])
            m_lampA[i]->m_state = on;
        if (m_lampB[i])
            m_lampB[i]->m_state = on;
    }
    int stern;
    if (n > 0 && tdc->IsSternTube(n - 1) == 1)
        stern = 1;
    else
        stern = 0;
    MenuItem* group = m_page->FindByID(id + 0x110000, 0, false);
    for (MenuItem* it = STAB_SEL(group ? group->m_children : 0, group->m_children); it; it = (MenuItem*)it->next)   // UI-33: no stern lamp group
        it->m_state = stern;
    STAB_DO(if (!m_recog) { m_recogShown = false; return; }) m_recog->ResetAlpha();   // UI-33
    m_recog->m_state = 0;
    m_recogShown = false;
}

// FUNCTION: SH3 0x004b0790
void CPeriscopeView::OnClose()
{
    STAB_RET(!m_recog) m_recog->Refresh();   // UI-33
}

// Torpedo-follow buttons: 1 for the torpedo being followed, 0 for other running torpedoes, -1 = none.
// FUNCTION: SH3 0x004b07a0
void CPeriscopeView::UpdateTorpedoStates(float dt)
{
    CGameInfoTorpedo* t = CGameInfoTorpedo::s_head;
    for (int i = 0; i < 6; i++) {
        if (!m_tubeState[i])
            return;
        if (t) {
            *m_tubeState[i] = t == CGameInfoTorpedo::s_current;
            t = t->m_next;
        } else
            *m_tubeState[i] = -1;
    }
}

// Tube lamps: 2 ready, 1 busy (loading / flooding), 0 empty; the second row lights only for selected tubes.
// FUNCTION: SH3 0x004b07f0
void CPeriscopeView::UpdateTubeLamps(float dt)
{
    CTDC* tdc = g_pSubWeapon->m_pTDC;
    for (int i = 0; i < tdc->GetTubeCount(); i++) {
        if (m_lampA[i] && m_lampB[i]) {
            tdc->IsTubeSelected(i);
            ((MenuStatBmpArray*)m_lampA[i])->m_current = tdc->IsTubeReady(i) ? 2 : tdc->IsTubeBusy(i) != 0;
            ((MenuStatBmpArray*)m_lampB[i])->m_current =
                tdc->IsTubeSelected(i) ? ((MenuStatBmpArray*)m_lampA[i])->m_current : -1;
        }
    }
}

// FUNCTION: SH3 0x004b0890
void CPeriscopeView::SelectTube(int tube)
{
    for (int i = 0; i < 6; i++)
        if (m_tubes[i])
            m_tubes[i]->m_state = 0;
    if (m_tubes[tube])
        m_tubes[tube]->m_state = 1;
    if (m_tubes[4])
        m_tubes[4]->m_state = 1;
    if (m_tubes[5])
        m_tubes[5]->m_state = 1;
}

// Starts a speed measurement on the selected contact: grabs the second handle, starts the gui dials'
// stopwatch from 0 and remembers the current bearing (TDC +0x60).
// FUNCTION: SH3 0x004b0940
bool CPeriscopeView::ZoomOut()
{
    if (m_raiseDrag || !g_pSourceContact)
        return false;
    m_raiseDrag = true;
    g_pGuiDials->m_stopwatchOn = true;
    g_pGuiDials->m_stopwatch = 0;
    m_watchTime = -1e10f;
    m_watchBearing = g_pSubWeapon->m_pTDC->m_fObsBearing;
    CGameInfoTorpedo::s_current = 0;
    g_MenuInput.SetModal(m_raiseHandle);
    m_dialsLocked = true;
    return true;
}

// The confirm / cancel buttons are only clickable with manual targeting; otherwise they show as lit
// or dim depending on whether a contact is selected.
// FUNCTION: SH3 0x004b09b0
void CPeriscopeView::UpdateTubeFocus()
{
    if (m_tubes[4] && m_tubes[5]) {
        ((MenuControl*)m_tubes[5])->m_focusable = 1;
        ((MenuControl*)m_tubes[4])->m_focusable = 1;
        if (!g_bRealismRecognition) {
            ((MenuControl*)m_tubes[5])->m_focusable = 0;
            ((MenuControl*)m_tubes[4])->m_focusable = 0;
            *(Quat*)m_tubes[4]->m_uv[0] = *(Quat*)m_tubes[4]->m_uv[g_pSourceContact ? 3 : 1];
            *(Quat*)m_tubes[5]->m_uv[0] = *(Quat*)m_tubes[5]->m_uv[g_pSourceContact ? 1 : 3];
        }
    }
}

// FUNCTION: SH3 0x004b0a80
void CPeriscopeView::SetRecognition(bool on)
{
    int focus = on ? 1 : 0;
    unsigned int ids[3] = { 0x40042, 0x40043, 0x40044 };
    for (int i = 0; i < 3; i++) {
        MenuControl* c = (MenuControl*)m_page->FindByID(m_page->ID[0] + ids[i], 0, false);
        if (c)
            c->m_focusable = focus;
    }
}

// Caches the centre and half size of the scope viewport (camera query 0xce48e02a 1 / 0 switches the
// camera to the scope view and back around the read).
// FUNCTION: SH3 0x004b0ae0
void CPeriscopeView::UpdateViewport(void* cam)
{
    g_pGame->m_cameraManager->Message(0xce48e02a, 1, 0); MOD_VIEW_ENTER_LAYOUT(cam)   // (modernization build: the scope view in UI layout pixels)

    m_cx = (((sCamera*)cam)->viewportRight + ((sCamera*)cam)->viewportLeft) * 0.5f;
    m_cy = (((sCamera*)cam)->viewportBottom + ((sCamera*)cam)->viewportTop) * 0.5f;
    m_hw = (((sCamera*)cam)->viewportRight - ((sCamera*)cam)->viewportLeft) * 0.5f;
    m_hh = (((sCamera*)cam)->viewportBottom - ((sCamera*)cam)->viewportTop) * 0.5f;
    g_pGame->m_cameraManager->Message(0xce48e02a, 0, 0); MOD_UI_REAPPLY(cam)
}

inline float WrapAngle2Pi(float a)      // 0 .. 2 pi (NavMap's WrapAngle 0x4a3530 is the -pi .. pi one: the two names clashed in a link from the objects)
{
    if (a >= 6.283185f)
        return a - 6.283185f;
    if (a < 0.0f)
        return a + 6.283185f;
    return a;
}

// The bearing ring: `angle' in radians, drawn as a dial turned by angle / 2 pi.
// FUNCTION: SH3 0x004b0ba0
void CPeriscopeView::DrawCompass(void* cam, float angle, Quat* color)
{
    if (m_compass) {
        *(Quat*)m_compass->m_tint = *color;
        DrawDial((sCamera*)cam, m_compass, 1.0f - WrapAngle2Pi(angle) * 0.15915495f, 1.0f, 0.2f);
    }
}

// FUNCTION: SH3 0x004b0c40
void CPeriscopeView::SetColor(Quat* color)
{
    MenuItem* group = m_page->FindByID(m_page->ID[0] + 0x60000, 0, true);
    if (group)
        for (MenuItem* it = group->m_children; it; it = (MenuItem*)it->next)
            *(Quat*)it->m_tint = *color;
}

// FUNCTION: SH3 0x004b0c90
MenuItem* CPeriscopeView::GetRecognitionItem()
{
    return m_recog;
}

// Binds the gauge items and fits its scale: the gauge item's name ends in "(x,y)(x,y)(x,y)", three
// value / pixel pairs, and the quadratic through them (m_quadA, m_quadB, m_quadC) maps a value to pixels.
// FUNCTION: SH3 0x004b0ca0
void CPeriscopeKeys::SaveScrollOrigin()
{
    unsigned int id = m_page->ID[0];
    m_scale = (intptr_t)m_page->FindByID(id + 0x70001, 0, false);
    MenuItem* scale = (MenuItem*)m_scale;
    if (scale && scale->name) {
        float m[3][3] = { { 1, 1, 1 }, { 1, 1, 1 }, { 1, 1, 1 } };
        float y[3];
        sscanf(((MenuItem*)m_scale)->name, "%*[^(](%f,%f)(%f,%f)(%f,%f)", &m[0][1], &y[0], &m[1][1], &y[1], &m[2][1], &y[2]);
        m[0][0] = m[0][1] * m[0][1];
        m[1][0] = m[1][1] * m[1][1];
        m[2][0] = m[2][1] * m[2][1];
        utl::Solve3x3System(m, y, *(float(*)[3])&m_quadA);
    }
    m_bottomMark = m_scale ? (intptr_t)m_page->FindByID(id + 0x70002, 0, false) : 0;
    m_heightMark = m_scale ? (intptr_t)m_page->FindByID(id + 0x70004, 0, false) : 0;
    MenuItem* it = m_page->FindByID(id + 0x70003, 0, false);
    if (it && it->IsKindOf(MCID_STAT_BMP_ARR)) {
        ((MenuStatBmpArray*)it)->m_angle = 1.5707963f;
        ((MenuControl*)it)->m_focusable = 0;
    }
    it = m_page->FindByID(id + 0x80008, 0, false);
    if (it && it->IsKindOf(MCID_STAT_BMP_ARR)) {
        ((MenuStatBmpArray*)it)->m_current = 0;
        ((MenuControl*)it)->m_focusable = 0;
    }
    m_bar = m_page->FindByID(id + 0x140000, 0, false);
    m_barY = m_bar ? m_bar->m_y : 0;

}

// FUNCTION: SH3 0x004b0e70
int Sign(float f)
{
    if (f == 0.0f)
        return 0;
    return f < 0.0f ? -1 : 1;
}

// Page shown again: cancels drags and edits, selects the first edit group, labels the manual /
// automatic targeting button (strings 0x7fc / 0x7fd).
// FUNCTION: SH3 0x004b0eb0
void CPeriscopeView::ResetAlpha()
{
    m_raiseDrag = false;
    m_zoomDrag = false;
    m_editing = 0;
    SelectTube(0);
    for (int i = 0; i < 6; i++)
        if (m_lampB[i])
            ((MenuControl*)m_lampB[i])->m_focusable = 0;
    m_recogModeText = m_page->FindByID(m_page->ID[0] + 0x400ff, 0, true);
    if (m_recogModeText) {
        m_recogModeText->m_state = 0;
        m_recogModeText->SetTextID(g_bRealismRecognition ? 0x7fc : 0x7fd);
    }
    SetRecognition(g_bRealismRecognition);
    STAB_DO(if (m_compass) m_compass->m_alpha = 0) STAB_ORIG(m_compass->m_alpha = 0)   // UI-33: as DrawCompass tests it
    m_bDayColor = !IsSunUp();
    if (m_nightOverlayA)
        m_nightOverlayA->m_state = 0;
    if (m_nightOverlayB)
        m_nightOverlayB->m_state = 0;
    STAB_DO(if (m_recog) m_recog->m_state = m_recogShown != 0) STAB_ORIG(m_recog->m_state = m_recogShown != 0)   // UI-33
    m_dialsLocked = false;
}

// SimData.h (EUnitType)
char* GetDisplayName(char* name, EUnitType type);
char* GetClassCatName(EUnitType type);
// The TDC's observed values (CTDC, TDC_UNSET 0xd01502f9: not set); the source contact's platform (SimData CPlatform,
// through its SPlatformInfo).
#include "../Mission/MisContacts.h"                                          // sUnitContact::m_pInfo / m_pDisplayInfo
#include "../Mission/PlatformsInfo.h"                                        // SPlatformInfo::m_pPlatform
#define TDC_IS_UNSET(f) (*(unsigned int*)&(f) == 0xd01502f9)

// The "-" literal (0x529be4, the first .rdata item of the TU) reaches strcpy through a local pointer `dash'.
// Per frame: sends the view's bearing (camera query 0xce48e025, radians, turned into degrees) to the
// targeting object and fills the data texts: the selected contact's name (or its class when not
// identified), then by edit mode the value being edited or the TDC's range / AoB (port or starboard
// string) / speed; "-" where the TDC value is unset (0xd01502f9).  The units come from the localised
// strings (0xa8b..0xa95).
// FUNCTION: SH3 0x004b1000
void CPeriscopeView::UpdateDisplay(float dt, bool active)
{
    if (!g_pSubWeapon)
        return;
    CTDC* tdc = g_pSubWeapon->m_pTDC;
    if (!tdc)
        return;
    float heading; const char* dash = s_dash;
    if (g_pGame->m_cameraManager) {
        int r = g_pGame->m_cameraManager->Message(0xce48e025, 2, 0);
        heading = -(*(float*)&r * 57.295784f);
    } else
        heading = 0.0f;
    sUnitContact* c = active ? g_pSourceContact : 0;
    if (c) {
        g_pSubWeapon->SetObsBearing(heading);
        char* name;
        if (c->m_pDisplayInfo && c->m_pDisplayInfo->m_pPlatform) {
            CPlatform* u = c->m_pDisplayInfo->m_pPlatform;
            name = GetDisplayName(u->m_szClassName, (EUnitType)u->m_eType);
        } else
            name = GetClassCatName((EUnitType)c->m_pInfo->m_pPlatform->m_eType);
        if (STAB_FIX(PeriscopeNameLength))   // UI-34 (B, PeriscopeNameLength): cut at 31 characters, no spill into m_texts[1..]
            sprintf(m_texts[0], "%.*s", (int)sizeof(m_texts[0]) - 1, name ? name : "");
        else
        sprintf(m_texts[0], "%s", name);
    } else {
        if (g_bRealismRecognition)
            g_pSubWeapon->SetObsBearing(heading);
        else
            g_pSubWeapon->SetObservedBearing(heading);
        strcpy(m_texts[0], dash);
    }
    switch (m_editing) {
    case 1:
        if (c && c->m_pDisplayInfo) {
            int n = (int)c->m_pDisplayInfo->m_pPlatform->m_fMast;
            sprintf(m_texts[4], "%d\t%s", n, g_MenuStrings.GetString(0xa8d));
        } else
            strcpy(m_texts[4], dash);
        if (TDC_IS_UNSET(m_stadiAngle))
            strcpy(m_texts[5], dash);
        else
            sprintf(m_texts[5], "%.1f\t%s", m_stadiAngle - 0.049f, g_MenuStrings.GetString(0xa95));
        if (TDC_IS_UNSET(tdc->m_fEditValue))
            strcpy(m_texts[1], dash);
        else {
            int n = (int)tdc->m_fEditValue;
            sprintf(m_texts[1], "%d\t%s", n, g_MenuStrings.GetString(0xa8d));
        }
        break;
    case 2:
        if (TDC_IS_UNSET(tdc->m_fEditValue))
            strcpy(m_texts[2], dash);
        else
            sprintf(m_texts[2], "%d\t%s", (int)(float)fabs(tdc->m_fEditValue),
                    g_MenuStrings.GetString(tdc->m_fEditValue < 0.0f ? 0xa90 : 0xa91));
        break;
    case 3:
        if (TDC_IS_UNSET(tdc->m_fEditValue))
            strcpy(m_texts[3], dash);
        else
            sprintf(m_texts[3], "%d\t%s", (int)(float)fabs(tdc->m_fEditValue), g_MenuStrings.GetString(0xa8c));
        if (TDC_IS_UNSET(m_watchTime))
            strcpy(m_texts[6], dash);
        else
            sprintf(m_texts[6], "%.0f\t%s", m_watchTime, g_MenuStrings.GetString(0xa8b));
        break;
    default:
        if (TDC_IS_UNSET(tdc->m_fObsRange))
            strcpy(m_texts[1], dash);
        else {
            int n = (int)tdc->m_fObsRange;
            sprintf(m_texts[1], "%d\t%s", n, g_MenuStrings.GetString(0xa8d));
        }
        if (TDC_IS_UNSET(tdc->m_fObsAoB))
            strcpy(m_texts[2], dash);
        else
            sprintf(m_texts[2], "%d\t%s", (int)(float)fabs(tdc->m_fObsAoB),
                    g_MenuStrings.GetString(tdc->m_fObsAoB < 0.0f ? 0xa90 : 0xa91));
        if (TDC_IS_UNSET(tdc->m_fObsSpeed))
            strcpy(m_texts[3], dash);
        else
            sprintf(m_texts[3], "%d\t%s", (int)(float)fabs(tdc->m_fObsSpeed), g_MenuStrings.GetString(0xa8c));
        break;
    }
    char buf[8];
    sprintf(buf, "%03d", (int)(float)fabs(tdc->m_fFireAngle));
    m_digits[0][0] = buf[0];
    m_digits[1][0] = buf[1];
    m_digits[2][0] = buf[2];
}

struct SBearingColor { float limit; unsigned int color; };
static const SBearingColor s_bearingColors[4] = {                // 0x529c0c
    { 5.0f, 0x44aa00ee }, { 45.0f, 0xcccc00ee }, { 135.0f, 0xcc8800ee }, { 180.0f, 0xaa2200ee }
};
extern const float g_periscopeColorsEnd = -1e10f;   // our name: 0x529c2c, right after s_bearingColors; no code reads it (0x4b1611 is the table's end pointer)
// Automatic targeting only: a marker on the selected contact (or at the viewport edge, pointing to it
// when it is outside).  Colour by the TDC angle at +0x9c folded to 0..180 degrees: below 5 green, 45
// yellow, 135 orange, else red (s_bearingColors).
// FUNCTION: SH3 0x004b14c0
void CPeriscopeView::DrawTargetMarker(void* cam)
{
    if (g_pSubWeapon && !g_bRealismRecognition && g_pSourceContact
        && g_pSourceContact->m_pSubObj) {
        CUnitInstance* view = g_pSourceContact->m_pSubObj;
        sCamera* c = (sCamera*)cam;
        g_pGame->m_cameraManager->Message(0xce48e02a, 1, 0); MOD_VIEW_ENTER_LAYOUT(c)
        float out[2];
        float v[3];
        VectorInverseTransform(v, c->world,
                               view->m_selTarget->m_pObject->world.t);
        // A3-G2-14 (B, FixScopeTargetPointer): the edge pointer for a selected contact outside the view.
        //  - a contact outside the depth range (behind the scope) took its side from the camera-space vertical
        //    component v[1]; ProjectToViewport's horizontal one is v[0];
        //  - out[0] is relative to the viewport (0 .. width) but was compared with the absolute edges
        //    m_cx -+ m_hw (the same only for a viewport that starts at x = 0);
        //  - the right-hand pointer (out[0] = 1, drawn tip at x, base to the left) was placed at the LEFT edge + 1.
        // Fixed: side from v[0], edges 0 / 2 * m_hw, the right pointer at the right edge + 1 (the mirror of the left).
        bool fixPtr = STAB_FIX(FixScopeTargetPointer), offView = false;
        if (!c->ProjectToViewport(out, v)) {
            out[0] = (float)Sign(fixPtr ? v[0] : v[1]);
            out[1] = 0; offView = true;
        } else if ((fixPtr ? 0.0f : m_cx - m_hw) > out[0]) {
            out[0] = -1.0f;
            out[1] = 0; offView = true;
        } else if ((fixPtr ? m_hw + m_hw : m_hw + m_cx) < out[0]) {
            out[0] = 1.0f;
            out[1] = 0; offView = true;
        }
        g_pGame->m_cameraManager->Message(0xce48e02a, 0, 0); MOD_UI_REAPPLY(c)
        float x = out[0] + m_cx - m_hw;
        if (fixPtr && offView && !(out[0] < 0.0f))
            x = m_cx + m_hw + 1.0f;
        float y = m_cy;
        float bearing = g_pSubWeapon->m_pTDC->m_fFireAngle;
        if (bearing > 180.0f)
            bearing = 360.0f - bearing;
        unsigned int color;
        for (int i = 0; i < 4; i++) {
            color = s_bearingColors[i].color;
            if (bearing < s_bearingColors[i].limit)
                break;
        }
        int dir;
        if (out[1] == 0.0f)
            dir = out[0] < 0.0f ? 0 : 1;
        else
            dir = out[1] < m_hh ? 3 : 2;
        DrawMarker(c, x, y, 5.0f, color, dir, true);
    }
}

// Starts a stadimeter range measurement on the selected contact: grabs the stadimeter handle, the line
// starts 5 degrees above the centre.
// FUNCTION: SH3 0x004b1690
bool CPeriscopeView::ZoomIn()
{
    if (m_zoomDrag || !g_pSourceContact)
        return false;
    m_zoomDrag = true;
    g_MenuInput.SetModal(m_zoomHandle);
    m_dragStart = (float)m_ticks[4];
    m_dragY = (float)g_MenuInput.m_mouseY;
    g_pSubWeapon->m_pTDC->m_fEditValue = -1e10f;
    return true;
}

// Ends the stadimeter drag (releases the modal handle); true if it was active.
// FUNCTION: SH3 0x004b16e0
bool CPeriscopeView::CanZoomIn()
{
    m_zoomDrag = false;
    if (g_MenuInput.m_modal == m_zoomHandle) {
        g_MenuInput.RestoreModal();
        return true;
    }
    m_dragStart = 0;
    m_dragY = 0;
    return false;
}

// The stadimeter, per frame while dragging: the line follows the mouse (0 .. the larger half size of
// the viewport) and its angle above the horizon is m_stadiAngle = atan(y) in degrees.  On release the range
// is mast height / tan(angle) -- the contact class's height field +0x20 -- at most 9000, written to the
// TDC's edit value (+0x70) for confirmation.
// FUNCTION: SH3 0x004b1710
bool CPeriscopeView::CanRaise()
{
    if (!m_zoomDrag) {
        if (STAB_SEL(m_stadiButton != 0, 1)) ((MenuStatBmpArray*)m_stadiButton)->m_current = 0;   // UI-33: NULL when the menu ini lacks the item (page id + 0xb0004)
        return !CanZoomIn();
    }
    if (STAB_SEL(m_stadiButton != 0, 1)) ((MenuStatBmpArray*)m_stadiButton)->m_current = 1;   // UI-33: NULL when the menu ini lacks the item (page id + 0xb0004)
    if (g_MenuInput.HasEvent(3))
        m_zoomDrag = false;
    else {
        m_dragStart += g_MenuInput.m_mouseY - m_dragY;
        m_dragStart = __max(__min(m_dragStart, __max(m_hw, m_hh)), 0.0f);
        m_dragY = (float)g_MenuInput.m_mouseY;
        sCamera* c = sCamera::camlist;
        g_pGame->m_cameraManager->Message(0xce48e02a, 1, 0); MOD_VIEW_ENTER_LAYOUT(c)
        float v[3];
        v[0] = m_cx - c->viewportLeft;
        v[1] = m_cy - c->viewportTop + m_dragStart;
        v[2] = 1.0f;
        c->ViewportTo3D(v, v);
        m_stadiAngle = (float)(atan(v[1]) * 57.295784f);
        g_pGame->m_cameraManager->Message(0xce48e02a, 0, 0); MOD_UI_REAPPLY(c)
    }
    if (!m_zoomDrag) {
        g_pSubWeapon->m_pTDC->m_fEditValue = -1e10f;
        if (g_pSourceContact) {
            SPlatformInfo* target = g_pSourceContact->m_pDisplayInfo;
            if (target) {
                float t = (float)tan(m_stadiAngle * 0.017453292f);
                t = __max(t, 0.0001f);
                float range = target->m_pPlatform->m_fMast / t;
                range = __min(range, 9000.0f);
                g_pSubWeapon->m_pTDC->m_fEditValue = range;
            }
        }
    }
    return true;
}

// Ends the speed measurement drag and stops the stopwatch; true if it was active.
// FUNCTION: SH3 0x004b1930
bool CPeriscopeView::CanLower()
{
    m_raiseDrag = false;
    if (g_MenuInput.m_modal == m_raiseHandle) {
        g_MenuInput.RestoreModal();
        g_pGuiDials->m_stopwatchOn = false;
        m_dialsLocked = false;
        return true;
    }
    return false;
}

// The speed measurement, per frame while held: m_watchTime = stopwatch time.  On release, if at least 5 s
// passed and the TDC has a range r and AoB: with b = the bearing change since the start and
// c = 180 deg - AoB, the target moved dist = sqrt(e^2 + r^2 - 2 e r cos b), e = r sin c / sin(c - b)
// (triangle of own boat and the two target positions); the speed is dist / time * 1.94175 (m/s to
// knots) minus the own boat's speed component (own contact +0x68 * cos(start bearing - AoB)).  The
// result goes to the TDC's edit value.
// FUNCTION: SH3 0x004b1970 (PI is 3.1415925f, 0x528e9c)
bool CPeriscopeView::CanZoomOut()
{
    if (!m_raiseDrag) {
        if (STAB_SEL(m_watchButton != 0, 1)) ((MenuStatBmpArray*)m_watchButton)->m_current = 0;   // UI-33: NULL when the menu ini lacks the item (page id + 0xd0004)
        return !CanLower();
    }
    if (STAB_SEL(m_watchButton != 0, 1)) ((MenuStatBmpArray*)m_watchButton)->m_current = 1;   // UI-33: NULL when the menu ini lacks the item (page id + 0xd0004)
    if (g_MenuInput.HasEvent(3))
        m_raiseDrag = false;
    else
        m_watchTime = g_pGuiDials->m_stopwatch;
    if (!m_raiseDrag && g_pSourceContact) {
        CTDC* tdc = g_pSubWeapon->m_pTDC;
        tdc->m_fEditValue = -1e10f;
        if (m_watchTime >= 5.0f && *(int*)&tdc->m_fObsRange != 0xd01502f9 && *(int*)&tdc->m_fObsAoB != 0xd01502f9) {
            float aob = tdc->m_fObsAoB * 0.017453292f;
            tdc->m_fEditValue = 0;
            float b = (tdc->m_fObsBearing - m_watchBearing) * 0.017453292f;
            if (b > 3.1415925f)
                b -= 6.283185f;
            float c = 3.1415925f - aob;
            float d = c - b;
            if (fabs(d) > 0.0001f) {
                float r = tdc->m_fObsRange;
                float e = (float)(sin(c) / sin(d) * r);
                float dist = (float)sqrt(fabs(e * e + r * r - cos(b) * e * r * 2));
                float v = (float)-((g_pOwnContact ? g_pOwnContact->m_samples[0].m_fSpeed : 0.0f)
                    * cos(m_watchBearing * 0.017453292f - aob)); tdc->m_fEditValue = v + dist / m_watchTime * 1.94175f;
            }
        }
    }
    return true;
}
// Projects 1..20 degrees above the view axis to pixels (divided by `scale') for the bearing scale.
// FUNCTION: SH3 0x004b1b50
void CPeriscopeView::UpdateTicks(void* cam, float scale)
{
    sCamera* c = (sCamera*)cam;
    g_pGame->m_cameraManager->Message(0xce48e02a, 1, 0); MOD_VIEW_ENTER_LAYOUT(c)
    scale = 1.0f / scale;
    float out[2];
    float v[3];
    v[0] = 0;
    v[2] = c->zNear;
    for (int i = 1; i <= 20; i++) {
        v[1] = (float)(tan(i * 0.017453292f) * c->zNear);
        c->ProjectToViewport(out, v);
        m_ticks[i - 1] = (int)((out[1] - m_hh) * scale);
    }
    g_pGame->m_cameraManager->Message(0xce48e02a, 0, 0); MOD_UI_REAPPLY(c)
}

// The reticle: centre cross, the stadimeter line, and degree ticks along both axes (every 5th tick
// thicker, every 10th longer).
// FUNCTION: SH3 0x004b1c20
void CPeriscopeView::DrawScale(void* cam, Quat* color)
{
    static sMaterial s_material(0xfffffffe, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0);
    sCamera* c = (sCamera*)cam;
    c->BeginDrawPrimitive(&s_material, 4, false);
    c->DrawBitmap(m_cx, m_hh + m_cy, CP_TYCHO(scopeReticleWidths[0], 1.0f), m_hh + m_hh, -1.0f, color->x, color->y, color->z, color->w,
                  0.0f, 0.0f, 1.0f, 1.0f);
    c->DrawBitmap(m_cx - m_ticks[14] - 1.0f, m_hh + m_cy, CP_TYCHO(scopeReticleWidths[1], 1.0f), m_hh + m_hh, -1.0f, color->x, color->y,
                  color->z, color->w, 0.0f, 0.0f, 1.0f, 1.0f);
    c->DrawBitmap(m_cx - m_hw, m_cy, m_hw + m_hw, CP_TYCHO(scopeReticleWidths[2], 1.0f), -1.0f, color->x, color->y, color->z, color->w,
                  0.0f, 0.0f, 1.0f, 1.0f);
    c->DrawBitmap(m_cx - m_hw, m_ticks[14] + m_cy + 1.0f, m_hw + m_hw, CP_TYCHO(scopeReticleWidths[3], 1.0f), -1.0f, color->x, color->y,
                  color->z, color->w, 0.0f, 0.0f, 1.0f, 1.0f);
    c->DrawBitmap(m_cx - m_hw, m_dragStart + m_cy, m_hw + m_hw, CP_TYCHO(scopeReticleWidths[4], 1.0f), -1.0f, color->x, color->y, color->z,
                  color->w, 0.0f, 0.0f, 1.0f, 1.0f);
    int n = 1;
    for (int i = 0; i < 20; i++, n++) {
        float len = n - n / 10 * 10 == 0 ? 10.0f : 6.0f;
        float w = n - n / 5 * 5 == 0 ? CP_TYCHO(scopeReticleWidths[5], 2.0f) : CP_TYCHO(scopeReticleWidths[6], 1.0f);
        c->DrawBitmap(m_cx - m_ticks[14], m_ticks[i] + m_cy + 1.0f, len, w, -1.0f, color->x, color->y, color->z,
                      color->w, 0.0f, 0.0f, 1.0f, 1.0f);
        c->DrawBitmap(m_cx - m_ticks[14], m_cy - m_ticks[i], len, w, -1.0f, color->x, color->y, color->z,
                      color->w, 0.0f, 0.0f, 1.0f, 1.0f);
        c->DrawBitmap(m_cx - m_ticks[i] - 1.0f, m_ticks[14] + m_cy, w, len, -1.0f, color->x, color->y, color->z,
                      color->w, 0.0f, 0.0f, 1.0f, 1.0f);
        c->DrawBitmap(m_ticks[i] + m_cx, m_ticks[14] + m_cy, w, len, -1.0f, color->x, color->y, color->z,
                      color->w, 0.0f, 0.0f, 1.0f, 1.0f);
    }
    c->EndDrawPrimitive();
}

// Target marker, the two overlays shown at night, and the compass (dark by day, green at night;
// IsSunUp tests the Sun object's +0x94 height >= 0).
// FUNCTION: SH3 0x004b1ff0
void CPeriscopeView::Draw(void* cam, float zoom, bool active)
{
    if (active)
        DrawTargetMarker(cam);
    if (!m_bDayColor) {
        if (m_nightOverlayA) {
            sCamera::SetBlendFunction((BlendFunc)7, (BlendFunc)8);
            m_nightOverlayA->m_state = 1;
            m_nightOverlayA->Draw(cam);
            m_nightOverlayA->m_state = 0;
            sCamera::SetBlendFunction((BlendFunc)0, (BlendFunc)0);
        }
        if (m_nightOverlayB) {
            m_nightOverlayB->m_state = 1;
            m_nightOverlayB->Draw(cam);
            m_nightOverlayB->m_state = 0;
        }
    }
    DrawCompass(cam, zoom, (Quat*)(IsSunUp() ? &s_colorDay : &s_colorNight));
}

// FUNCTION: SH3 0x004b20e0
CPeriscopeKeys::CPeriscopeKeys(CPeriscopePage* page)
{
    m_page = (MenuItem*)page;
    m_mode = 0;
    m_heightMark = 0;
    m_bottomMark = 0;
    m_scale = 0;
    m_quadC = 0;
    m_quadB = 0;
    m_quadA = 0;
    m_keys[0] = 0;
    m_keys[1] = 0;
    m_keys[2] = 0;
    m_bar = 0;
    m_barY = 0;
}

#include "../game/GameSim.h"                   // the scene's water (CGameSim::m_water): the height at (x, z)
#define KEYS_F(o) (*(float*)&(o))
#define KEYS_ITEM(o) ((MenuItem*)(o))
#define PV_MIN(a, b) (((a) > (b)) ? (b) : (a))
#define max(a, b) (((a) > (b)) ? (a) : (b))

// Moves the gauge marks: m_bottomMark spans from the scale origin to the sea bottom under the object (terrain
// height * 4 minus the boat's depth), m_heightMark marks the object's height relative to the boat (* 10); both
// through the fitted quadratic, clamped to the gauge.
// FUNCTION: SH3 0x004b2120
void CPeriscopeKeys::Action(float dt)
{
    CWaterObject* terrain = &g_pGame->m_sim->m_water;
    unit_Submarine* w = g_pSubWeapon->m_pSelection->m_pView;
    obj_Extensible* mast = w->m_pParts[m_mode];
    sObject* obj = mast ? (sObject*)mast->target : 0;   // the mast's object
    float depth = w->m_Frame.t[1] - w->m_fGCHeight;
    float lim = -(KEYS_F(m_quadB) / (KEYS_F(m_quadA) + KEYS_F(m_quadA)));
    if (m_bottomMark) {
        KEYS_ITEM(m_bottomMark)->m_y -= KEYS_ITEM(m_bottomMark)->m_h;
        float x = (obj ? (float)(terrain->GetHeight(obj->world.t[0], obj->world.t[2]) * 4.0f)
                       : 0.0f) - depth;
        x = PV_MIN(x, lim);
        float v = (x * KEYS_F(m_quadA) + KEYS_F(m_quadB)) * x + KEYS_F(m_quadC);
        v = max(0.0f, PV_MIN(v, KEYS_ITEM(m_scale)->m_h));
        KEYS_ITEM(m_bottomMark)->m_y += v;
        KEYS_ITEM(m_bottomMark)->m_h = v;
    }
    if (m_heightMark && obj) {
        float p[3];
        p[0] = obj->world.t[0];
        p[1] = obj->world.t[1];
        p[2] = obj->world.t[2];
        sObject* boat = (sObject*)w->target;   // the boat's object
        p[1] = obj->geometry->bboxMax[1] - boat->geometry->bboxMin[1] + p[1];
        VectorInverseTransform(p, boat->world, p);
        float x = PV_MIN(p[1] * 10.0f, lim);
        float v = (x * KEYS_F(m_quadA) + KEYS_F(m_quadB)) * x + KEYS_F(m_quadC);
        v = max(0.0f, PV_MIN(v, KEYS_ITEM(m_scale)->m_h));
        KEYS_ITEM(m_heightMark)->m_y = KEYS_ITEM(m_scale)->m_y - KEYS_ITEM(m_scale)->m_h + KEYS_ITEM(m_heightMark)->m_h * 0.5f + v;
    }
}
#undef PV_MIN
#undef max

// Draws the bar shifted by the object's +0xb8 value * 5 (hidden once that reaches 1).
// FUNCTION: SH3 0x004b2340
void CPeriscopeKeys::Draw(void* cam)
{
    float f;
    obj_Extensible* mast;
    if (m_bar && g_pSubWeapon && g_pSubWeapon->m_pSelection && g_pSubWeapon->m_pSelection->m_pView
        && (mast = g_pSubWeapon->m_pSelection->m_pView->m_pParts[m_mode]) != 0)
        f = mast->m_fCurrent * 5.0f;
    else
        f = 0.0f;
    STAB_RET(!m_bar) if (f < 1.0f) {   // UI-33: no gauge bar item
        m_bar->m_state = 1;
        m_bar->m_y = m_barY - f * m_bar->m_h;
        m_bar->Draw(cam);
    }
    m_bar->m_state = 0;
}

// The view counts as active (target marker, contact picking, the drag tools) once that value * 5
// exceeds 0.5.
// FUNCTION: SH3 0x004b23e0
bool CPeriscopeKeys::IsActive()
{
    obj_Extensible* mast;
    return m_bar && g_pSubWeapon && g_pSubWeapon->m_pSelection && g_pSubWeapon->m_pSelection->m_pView
        && (mast = g_pSubWeapon->m_pSelection->m_pView->m_pParts[m_mode]) != 0
        && mast->m_fCurrent * 5.0f > 0.5f;


}

// Per frame: buttons, texts, lamps, the gui dials of this page, contact selection from the highlighted
// contact, the lock lamp, the camera's aim at the aimed contact (query 0xce48e026), and the "dials
// locked" event 7 while the stopwatch runs or a torpedo is followed.
// FUNCTION: SH3 0x004b2430
void CPeriscopeView::Action(float dt, bool active)
{
    SelectTube(m_editing);
    UpdateTubeFocus();
    UpdateDisplay(dt, active);
    UpdateTubeLamps(dt);
    UpdateTorpedoStates(dt);
    g_pGuiDials->Update(dt, m_page->ID[0], !IsTimeStopped());
    if (!active)
        g_pHighlighted = 0;
    else if (g_pSubWeapon && g_pSourceContact != g_pHighlighted)
        Selection_Set(g_pHighlighted, 1, 0);
    if (m_lockState)
        *m_lockState = g_pAimedContact != 0;
    if (g_pGame->m_cameraManager) {
        if (!active)
            g_pGame->m_cameraManager->Message(0xce48e026, 0, 0);
        else if (g_pAimedContact) {
            CUnitInstance* a = g_pAimedContact->m_pSubObj;
            if (a) {
                SelTarget* b = a->m_selTarget;
                if (b)
                    g_pGame->m_cameraManager->Message(0xce48e026, (intptr_t)b->m_pObject, 0);
            }
        }
    }
    if (!g_bRealismRecognition && m_editing)
        m_editing = 0;
    STAB_DO(if (m_recogOff && m_recog) m_recogOff->m_state = m_recog->m_state != 1) STAB_ORIG(m_recogOff->m_state = m_recog->m_state != 1)   // UI-33
    bool locked = g_pGuiDials && g_pGuiDials->m_stopwatchOn || CGameInfoTorpedo::s_current;
    if (m_dialsLocked != locked)
        ((MenuGroup*)m_page)->PostEvent(1000, 7, locked ? 1 : 0);
    m_dialsLocked = locked;
}

// FUNCTION: SH3 0x004b25b0
void CPeriscopeView::Update(void* cam)
{
    if ((m_hw == 0.0f || m_hh == 0.0f) && g_pGame->m_cameraManager)
        UpdateViewport(cam);
    if (!m_ticks[0] && g_pGame->m_cameraManager)
        UpdateTicks(cam, m_tickScale);
}

// Recolours the scale when the scope goes up or down, then draws the reticle.
// FUNCTION: SH3 0x004b2630
void CPeriscopeView::DrawZoom(void* cam, float zoom)
{
    bool day;
    Quat* color;
    if (IsSunUp()) {
        day = true;
        color = (Quat*)&s_colorDay;
    } else {
        day = false;
        color = (Quat*)&s_colorNight;
    }
    if (m_bDayColor != day) {
        m_bDayColor = day;
        SetColor(color);
    }
    Update(cam);
    DrawScale(cam, color);
}
