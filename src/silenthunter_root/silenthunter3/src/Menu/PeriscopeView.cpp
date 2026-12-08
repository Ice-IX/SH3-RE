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
#line 20
// Mission (MisEvTrigObj.h): the torpedo data computer (this TU's view; PagesF_ext.h has a
// smaller one, so this TU does not include it).
class CTDC {
public:
    bool IsTubeSelected(int t);                                                 // 0x4b60a0
    bool IsTubeReady(int t);                                                    // 0x4b61e0
    bool IsTubeBusy(int t);                                                     // 0x4b6230
    int IsSternTube(int t);                                                     // 0x4b62a0
    int GetTubeCount();                                                         // 0x4b6350
};
// Mission (MisContacts.cpp): the player's weapon/targeting object.
struct CSubTargeting {
    CTDC* m_pTDC;                   // +0x00
    void SetObservedBearing(float v);   // 0x4b4510 (MisContacts: m_pTDC->SetObservedBearing)
    bool SetObsBearing(float v);        // 0x4b4520 (MisContacts: m_pTDC->SetObsBearing)
};
extern CSubTargeting* g_pSubWeapon;                                             // 0x5546c4
extern bool g_bRealismRecognition;                                              // 0x5546c8 (MisContacts.cpp)

struct sUnitContact;
// Mission (MisSelection.cpp)
void Selection_Set(sUnitContact* contact, int a, int b);                       // 0x4b8bf0

// game/GameInfoSensor.h (view: the torpedo list)
class CGameInfoTorpedo {
public:
    char _pad_00[0x68];
    CGameInfoTorpedo* m_next;           // +0x68
    static CGameInfoTorpedo* s_head;    // 0x5fefc4
    static CGameInfoTorpedo* s_current; // 0x5fefc8
};

class CPeriscopePage;

// The periscope / UZO view helper owned by CPeriscopePage (0x204 bytes).  Same decorated
// names as Menu/Periscope.h; the layout is this TU's (Periscope.h only pads it).
struct CPeriscopeView {
    MenuItem* m_page;                   // +0x00  the CPeriscopePage
    float m_cx, m_hw, m_cy, m_hh;       // +0x04  viewport centre / half size
    int* m_14;                          // +0x14  &MenuStatBmpArray::m_current
    int* m_tubeState[6];                // +0x18
    MenuItem* m_lampA[6];               // +0x30
    MenuItem* m_lampB[6];               // +0x48
    bool m_zoomDrag;                    // +0x60  dragging the zoom handle
    bool m_raiseDrag;                   // +0x61  dragging the raise/lower handle
    MenuItem* m_zoomHandle;             // +0x64
    MenuItem* m_raiseHandle;            // +0x68
    MenuItem* m_6c;                     // +0x6c
    MenuItem* m_70;                     // +0x70
    float m_dragY;                      // +0x74  mouse y at the previous drag step
    float m_dragStart;                  // +0x78  stadimeter line offset from the centre [px]
    float m_7c;                         // +0x7c  stadimeter angle [deg] (-1e10: none)
    float m_80;                         // +0x80  speed measurement: stopwatch time [s] (-1e10: none)
    float m_84;                         // +0x84  speed measurement: bearing at its start [deg]
    float m_88;                         // +0x88  scale factor of the tick table
    int m_ticks[20];                    // +0x8c  pixel offsets of 1..20 degrees from the centre (m_ticks[4] = 5 deg, start of the stadimeter drag)
    char m_texts[7][0x20];              // +0xdc  the data texts: 0 target name, 1 range, 2 AoB, 3 speed, 4 mast height, 5 stadimeter angle, 6 stopwatch
    char m_digits[3][2];                // +0x1bc the three bearing digits
    int m_1c4;                          // +0x1c4 value being edited: 0 none, 1 range, 2 AoB, 3 speed
    MenuItem* m_tubes[6];               // +0x1c8
    MenuItem* m_compass;                // +0x1e0
    bool m_raisedColor;                     // +0x1e4
    MenuItem* m_1e8;                    // +0x1e8
    MenuItem* m_1ec;                    // +0x1ec
    bool m_recogShown;                  // +0x1f0
    MenuItem* m_1f4;                    // +0x1f4
    MenuItem* m_recog;                  // +0x1f8
    bool m_dialsLocked;                 // +0x1fc
    MenuItem* m_200;                    // +0x200

    CPeriscopeView(CPeriscopePage* page);                       // 0x4b0050
    void SaveScrollOrigin();                                    // 0x4b01a0
    void Refresh();                                             // 0x4b05f0
    void OnOpen();                                              // 0x4b0630
    void OnClose();                                             // 0x4b0790
    void UpdateTorpedoStates(float dt);
    void UpdateTubeLamps(float dt);
    void SelectTube(int tube);
    bool ZoomOut();                                             // 0x4b0940
    void UpdateTubeFocus();
    void SetRecognition(bool on);                               // 0x4b0a80
    void UpdateViewport(void* cam);
    void DrawCompass(void* cam, float angle, Quat* color);
    void SetColor(Quat* color);
    MenuItem* GetRecognitionItem();                             // 0x4b0c90
    void ResetAlpha();                                          // 0x4b0eb0
    void DrawTargetMarker(void* cam);
    void UpdateDisplay(float dt, bool active);
    bool ZoomIn();                                              // 0x4b1690
    bool CanZoomIn();                                           // 0x4b16e0
    bool CanRaise();                                            // 0x4b1710
    bool CanLower();                                            // 0x4b1930
    bool CanZoomOut();                                          // 0x4b1970
    void UpdateTicks(void* cam, float scale);
    void DrawScale(void* cam, Quat* color);
    void Draw(void* cam, float zoom, bool active);              // 0x4b1ff0
    void Action(float dt, bool active);                         // 0x4b2430
    void Update(void* cam);
    void DrawZoom(void* cam, float zoom);                       // 0x4b2630
};
static const char s_dash[] = "-"; extern const float g_periscopeHead5 = 5.0f;   // FITTED names: the head of the TU's .rdata, 0x529be4 / 0x529be8 (no code reads the 5.0f)
static const Quat s_colorUp = { 0.0f, 0.0f, 0.0f, 0.5f };      // 0x529bec
static const Quat s_colorDown = { 0.4f, 0.7f, 0.4f, 0.5f };    // 0x529bfc

inline bool IsPeriscopeRaised()
{
    CGameSim* sim = g_pGame->m_sim;
    return sim && sim->m_80c && *(float*)((char*)sim->m_80c + 0x94) >= 0.0f;
}

// The torpedo tube keys / tube readiness bar (0x34 bytes).  As the code uses it: a gauge whose scale is
// the quadratic m_14 x^2 + m_18 x + m_1c (fitted in SaveScrollOrigin from three points written in the
// gauge item's name), with two marks (m_0c: bottom depth under the object, m_10: the object's height)
// and a bar driven by the selected object's +0xb8 value; that fits a periscope mast's height gauge
// better than the tube names given here (inferred).
struct CPeriscopeKeys {
    MenuItem* m_page;                   // +0x00
    int m_mode;                         // +0x04  tube index
    int m_08, m_0c, m_10;               // +0x08
    int m_14, m_18, m_1c;               // +0x14
    int m_keys[3];                      // +0x20  string ids
    float m_barY;                       // +0x2c
    MenuItem* m_bar;                    // +0x30

    CPeriscopeKeys(CPeriscopePage* page);                       // 0x4b20e0
    void SaveScrollOrigin();                                    // 0x4b0ca0
    void Action(float dt);                                      // 0x4b2120
    void Draw(void* cam);                                       // 0x4b2340
    bool IsActive();                                            // 0x4b23e0
};

// Mission: the targeting object's weapon state (g_pSubWeapon +4 -> +4 -> tubes).
struct CTubeState { char _pad_00[0xb8]; float m_reload; };          // +0xb8
struct CWeaponsView { char _pad_00[4]; CTubeState* m_tubes_unused; char _pad_08[0x4a0 - 8]; CTubeState* m_tubes[8]; };
struct CSubWeaponView { CTDC* m_pTDC; struct { char _pad_00[4]; CWeaponsView* m_weapons; }* m_4; };
#define SUBWEAPON ((CSubWeaponView*)g_pSubWeapon)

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
    m_14 = 0;
    for (i = 0; i < 6; i++)
        m_tubeState[i] = 0;
    for (i = 0; i < 6; i++) {
        m_lampB[i] = 0;
        m_lampA[i] = 0;
    }
    m_raiseDrag = false;
    m_raiseHandle = 0;
    m_zoomHandle = 0;
    m_70 = 0;
    m_6c = 0;
    m_dragY = 0;
    m_84 = 0;
    m_80 = 0;
    m_dragStart = 0;
    m_7c = 0;
    for (i = 0; i < 20; i++)
        m_ticks[i] = 0;
    m_cy = 0;
    m_cx = 0;
    m_hh = 0;
    m_hw = 0;
    m_compass = 0;
    m_raisedColor = true;
    m_1ec = 0;
    m_1e8 = 0;
    m_1f4 = 0;
    m_recog = 0;
    m_recogShown = false;
    m_dialsLocked = false;
    m_200 = 0;
    m_88 = 1.0f;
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
    m_1c4 = 0;
    m_tubes[0] = m_page->FindByID(id + 0x40000, 0, false);
    m_tubes[1] = m_page->FindByID(id + 0xb0000, 0, false);
    m_tubes[2] = m_page->FindByID(id + 0xc0000, 0, false);
    m_tubes[3] = m_page->FindByID(id + 0xd0000, 0, false);
    m_tubes[4] = m_page->FindByID(id + 0xa0001, 0, false);
    m_tubes[5] = m_page->FindByID(id + 0xa0002, 0, false);
    if ((it = m_page->FindByID(id + 0x80006, 0, false)) != 0)
        m_14 = &((MenuStatBmpArray*)it)->m_current;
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
    m_6c = m_page->FindByID(id + 0xb0004, 0, false);
    m_70 = m_page->FindByID(id + 0xd0004, 0, false);
    m_compass = m_page->FindByID(id + 4, 0, false);
    m_1e8 = m_page->FindByID(id + 0x120000, m_page, true);
    m_1ec = m_page->FindByID(id + 0x130000, m_page, true);
    m_1f4 = m_page->FindByID(id + 7, 0, false);
    m_recog = g_pGame ? (MenuItem*)((sRuntimeInstance*)g_pGame->m_children)->FindByID(0x25000000, 0, false) : 0;
}

// FUNCTION: SH3 0x004b05f0
void CPeriscopeView::Refresh()
{
    m_recogShown = STAB_SEL(m_recog && m_recog->m_state == 1, m_recog->m_state == 1);   // UI-33: no recognition page
    STAB_DO(if (!m_recog) { m_1c4 = 0; return; }) m_recog->m_state = 0;   // UI-33
    m_1c4 = 0;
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
    g_pGuiDials->m_144 = true;
    g_pGuiDials->m_140 = 0;
    m_80 = -1e10f;
    m_84 = *(float*)((char*)g_pSubWeapon->m_pTDC + 0x60);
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
    g_pGame->m_cameraManager->Query(0xce48e02a, 1, 0); MOD_VIEW_ENTER_LAYOUT(cam)   // (modernization build: the scope view in UI layout pixels)

    m_cx = (((sCamera*)cam)->viewportRight + ((sCamera*)cam)->viewportLeft) * 0.5f;
    m_cy = (((sCamera*)cam)->viewportBottom + ((sCamera*)cam)->viewportTop) * 0.5f;
    m_hw = (((sCamera*)cam)->viewportRight - ((sCamera*)cam)->viewportLeft) * 0.5f;
    m_hh = (((sCamera*)cam)->viewportBottom - ((sCamera*)cam)->viewportTop) * 0.5f;
    g_pGame->m_cameraManager->Query(0xce48e02a, 0, 0); MOD_UI_REAPPLY(cam)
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
// value / pixel pairs, and the quadratic through them (m_14, m_18, m_1c) maps a value to pixels.
// FUNCTION: SH3 0x004b0ca0
//   (worker BK: the conditional m_barY store keeps the zero count below cl's constant-register threshold, the
//   if/else form cached 0 in ebp; sscanf re-reads the name through m_08, recipe 5)
void CPeriscopeKeys::SaveScrollOrigin()
{
    unsigned int id = m_page->ID[0];
    m_08 = (int)m_page->FindByID(id + 0x70001, 0, false);
    MenuItem* scale = (MenuItem*)m_08;
    if (scale && scale->name) {
        float m[3][3] = { { 1, 1, 1 }, { 1, 1, 1 }, { 1, 1, 1 } };
        float y[3];
        sscanf(((MenuItem*)m_08)->name, "%*[^(](%f,%f)(%f,%f)(%f,%f)", &m[0][1], &y[0], &m[1][1], &y[1], &m[2][1], &y[2]);
        m[0][0] = m[0][1] * m[0][1];
        m[1][0] = m[1][1] * m[1][1];
        m[2][0] = m[2][1] * m[2][1];
        utl::Solve3x3System(m, y, *(float(*)[3])&m_14);
    }
    m_0c = m_08 ? (int)m_page->FindByID(id + 0x70002, 0, false) : 0;
    m_10 = m_08 ? (int)m_page->FindByID(id + 0x70004, 0, false) : 0;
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
    m_1c4 = 0;
    SelectTube(0);
    for (int i = 0; i < 6; i++)
        if (m_lampB[i])
            ((MenuControl*)m_lampB[i])->m_focusable = 0;
    m_200 = m_page->FindByID(m_page->ID[0] + 0x400ff, 0, true);
    if (m_200) {
        m_200->m_state = 0;
        m_200->SetTextID(g_bRealismRecognition ? 0x7fc : 0x7fd);
    }
    SetRecognition(g_bRealismRecognition);
    STAB_DO(if (m_compass) m_compass->m_alpha = 0) STAB_ORIG(m_compass->m_alpha = 0)   // UI-33: as DrawCompass tests it
    m_raisedColor = !IsPeriscopeRaised();
    if (m_1e8)
        m_1e8->m_state = 0;
    if (m_1ec)
        m_1ec->m_state = 0;
    STAB_DO(if (m_recog) m_recog->m_state = m_recogShown != 0) STAB_ORIG(m_recog->m_state = m_recogShown != 0)   // UI-33
    m_dialsLocked = false;
}

// SimData.h
enum EUnitType { EUnitType_None };
char* GetDisplayName(char* name, EUnitType type);
char* GetClassCatName(EUnitType type);
// Mission CTDC's solution fields (TDC_UNSET 0xd01502f9: not set) and the source contact's unit.
struct STDCValuesV {
    char _pad_00[0x64];
    float m_range;                      // +0x64
    float m_aob;                        // +0x68
    float m_speed;                      // +0x6c
    float m_70;                         // +0x70
    char _pad_74[0x9c - 0x74];
    float m_bearing;                    // +0x9c
};
struct SUnitClassV {
    char _pad_00[8];
    char* m_name;                       // +0x08
    EUnitType m_type;                   // +0x0c
    char _pad_10[0x20 - 0x10];
    float m_20;                         // +0x20
};
#define TDC_IS_UNSET(f) (*(unsigned int*)&(f) == 0xd01502f9)
#define CONTACT_CLASS(c, off) (*(SUnitClassV***)((char*)(c) + (off)))

// sh3.exe copies "-" from 0x529be4 (first .rdata item of the TU) with the generic strcpy byte loop:
// the literal reaches strcpy through a local pointer (strcpy(text, "-") is folded into a word store).
// (the intrinsic is expanded before the pointer value is propagated; `dash` is FITTED as a name)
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
    STDCValuesV* tdc = (STDCValuesV*)g_pSubWeapon->m_pTDC;
    if (!tdc)
        return;
    float heading; const char* dash = s_dash;
    if (g_pGame->m_cameraManager) {
        int r = g_pGame->m_cameraManager->Query(0xce48e025, 2, 0);
        heading = -(*(float*)&r * 57.295784f);
    } else
        heading = 0.0f;
    sUnitContact* c = active ? g_pSourceContact : 0;
    if (c) {
        g_pSubWeapon->SetObsBearing(heading);
        char* name;
        if (CONTACT_CLASS(c, 0x118) && *CONTACT_CLASS(c, 0x118)) {
            SUnitClassV* u = *CONTACT_CLASS(c, 0x118);
            name = GetDisplayName(u->m_name, u->m_type);
        } else
            name = GetClassCatName((*CONTACT_CLASS(c, 0x114))->m_type);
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
    switch (m_1c4) {
    case 1:
        if (c && CONTACT_CLASS(c, 0x118)) {
            int n = (int)(*CONTACT_CLASS(c, 0x118))->m_20;
            sprintf(m_texts[4], "%d\t%s", n, g_MenuStrings.GetString(0xa8d));
        } else
            strcpy(m_texts[4], dash);
        if (TDC_IS_UNSET(m_7c))
            strcpy(m_texts[5], dash);
        else
            sprintf(m_texts[5], "%.1f\t%s", m_7c - 0.049f, g_MenuStrings.GetString(0xa95));
        if (TDC_IS_UNSET(tdc->m_70))
            strcpy(m_texts[1], dash);
        else {
            int n = (int)tdc->m_70;
            sprintf(m_texts[1], "%d\t%s", n, g_MenuStrings.GetString(0xa8d));
        }
        break;
    case 2:
        if (TDC_IS_UNSET(tdc->m_70))
            strcpy(m_texts[2], dash);
        else
            sprintf(m_texts[2], "%d\t%s", (int)(float)fabs(tdc->m_70),
                    g_MenuStrings.GetString(tdc->m_70 < 0.0f ? 0xa90 : 0xa91));
        break;
    case 3:
        if (TDC_IS_UNSET(tdc->m_70))
            strcpy(m_texts[3], dash);
        else
            sprintf(m_texts[3], "%d\t%s", (int)(float)fabs(tdc->m_70), g_MenuStrings.GetString(0xa8c));
        if (TDC_IS_UNSET(m_80))
            strcpy(m_texts[6], dash);
        else
            sprintf(m_texts[6], "%.0f\t%s", m_80, g_MenuStrings.GetString(0xa8b));
        break;
    default:
        if (TDC_IS_UNSET(tdc->m_range))
            strcpy(m_texts[1], dash);
        else {
            int n = (int)tdc->m_range;
            sprintf(m_texts[1], "%d\t%s", n, g_MenuStrings.GetString(0xa8d));
        }
        if (TDC_IS_UNSET(tdc->m_aob))
            strcpy(m_texts[2], dash);
        else
            sprintf(m_texts[2], "%d\t%s", (int)(float)fabs(tdc->m_aob),
                    g_MenuStrings.GetString(tdc->m_aob < 0.0f ? 0xa90 : 0xa91));
        if (TDC_IS_UNSET(tdc->m_speed))
            strcpy(m_texts[3], dash);
        else
            sprintf(m_texts[3], "%d\t%s", (int)(float)fabs(tdc->m_speed), g_MenuStrings.GetString(0xa8c));
        break;
    }
    char buf[8];
    sprintf(buf, "%03d", (int)(float)fabs(tdc->m_bearing));
    m_digits[0][0] = buf[0];
    m_digits[1][0] = buf[1];
    m_digits[2][0] = buf[2];
}

struct SBearingColor { float limit; unsigned int color; };
static const SBearingColor s_bearingColors[4] = {                // 0x529c0c
    { 5.0f, 0x44aa00ee }, { 45.0f, 0xcccc00ee }, { 135.0f, 0xcc8800ee }, { 180.0f, 0xaa2200ee }
};
extern const float g_periscopeColorsEnd = -1e10f;   // FITTED name: 0x529c2c, right after s_bearingColors; no code reads it (0x4b1611 is the table's end pointer), external linkage keeps it emitted
// Automatic targeting only: a marker on the selected contact (or at the viewport edge, pointing to it
// when it is outside).  Colour by the TDC angle at +0x9c folded to 0..180 degrees: below 5 green, 45
// yellow, 135 orange, else red (s_bearingColors).
// FUNCTION: SH3 0x004b14c0
void CPeriscopeView::DrawTargetMarker(void* cam)
{
    if (g_pSubWeapon && !g_bRealismRecognition && g_pSourceContact
        && *(char**)((char*)g_pSourceContact + 0xf8)) {
        char* view = *(char**)((char*)g_pSourceContact + 0xf8);
        sCamera* c = (sCamera*)cam;
        g_pGame->m_cameraManager->Query(0xce48e02a, 1, 0); MOD_VIEW_ENTER_LAYOUT(c)
        float out[2];
        float v[3];
        VectorInverseTransform(v, *(Transform3D*)((char*)c + 0x6c),
                               *(float(*)[3])(*(char**)(*(char**)(view + 0x2c) + 0x28) + 0x90));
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
        g_pGame->m_cameraManager->Query(0xce48e02a, 0, 0); MOD_UI_REAPPLY(c)
        float x = out[0] + m_cx - m_hw;
        if (fixPtr && offView && !(out[0] < 0.0f))
            x = m_cx + m_hw + 1.0f;
        float y = m_cy;
        float bearing = *(float*)((char*)g_pSubWeapon->m_pTDC + 0x9c);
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
    *(float*)((char*)g_pSubWeapon->m_pTDC + 0x70) = -1e10f;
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
// the viewport) and its angle above the horizon is m_7c = atan(y) in degrees.  On release the range
// is mast height / tan(angle) -- the contact class's height field +0x20 -- at most 9000, written to the
// TDC's edit value (+0x70) for confirmation.
// FUNCTION: SH3 0x004b1710
bool CPeriscopeView::CanRaise()
{
    if (!m_zoomDrag) {
        if (STAB_SEL(m_6c != 0, 1)) ((MenuStatBmpArray*)m_6c)->m_current = 0;   // UI-33: NULL when the menu ini lacks the item (page id + 0xb0004)
        return !CanZoomIn();
    }
    if (STAB_SEL(m_6c != 0, 1)) ((MenuStatBmpArray*)m_6c)->m_current = 1;   // UI-33: NULL when the menu ini lacks the item (page id + 0xb0004)
    if (g_MenuInput.HasEvent(3))
        m_zoomDrag = false;
    else {
        m_dragStart += g_MenuInput.m_mouseY - m_dragY;
        m_dragStart = __max(__min(m_dragStart, __max(m_hw, m_hh)), 0.0f);
        m_dragY = (float)g_MenuInput.m_mouseY;
        sCamera* c = sCamera::camlist;
        g_pGame->m_cameraManager->Query(0xce48e02a, 1, 0); MOD_VIEW_ENTER_LAYOUT(c)
        float v[3];
        v[0] = m_cx - c->viewportLeft;
        v[1] = m_cy - c->viewportTop + m_dragStart;
        v[2] = 1.0f;
        c->ViewportTo3D(v, v);
        m_7c = (float)(atan(v[1]) * 57.295784f);
        g_pGame->m_cameraManager->Query(0xce48e02a, 0, 0); MOD_UI_REAPPLY(c)
    }
    if (!m_zoomDrag) {
        *(float*)((char*)g_pSubWeapon->m_pTDC + 0x70) = -1e10f;
        if (g_pSourceContact) {
            char* target = *(char**)((char*)g_pSourceContact + 0x118);
            if (target) {
                float t = (float)tan(m_7c * 0.017453292f);
                t = __max(t, 0.0001f);
                float range = *(float*)(*(char**)target + 0x20) / t;
                range = __min(range, 9000.0f);
                *(float*)((char*)g_pSubWeapon->m_pTDC + 0x70) = range;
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
        g_pGuiDials->m_144 = false;
        m_dialsLocked = false;
        return true;
    }
    return false;
}

// The speed measurement, per frame while held: m_80 = stopwatch time.  On release, if at least 5 s
// passed and the TDC has a range r and AoB: with b = the bearing change since the start and
// c = 180 deg - AoB, the target moved dist = sqrt(e^2 + r^2 - 2 e r cos b), e = r sin c / sin(c - b)
// (triangle of own boat and the two target positions); the speed is dist / time * 1.94175 (m/s to
// knots) minus the own boat's speed component (own contact +0x68 * cos(start bearing - AoB)).  The
// result goes to the TDC's edit value.
// FUNCTION: SH3 0x004b1970 (worker BN: PI is 3.1415925f (0x528e9c, behaviour fix); the negated speed term is a float local `v' (fchs+faddp, no fsubrp fold))
bool CPeriscopeView::CanZoomOut()
{
    if (!m_raiseDrag) {
        if (STAB_SEL(m_70 != 0, 1)) ((MenuStatBmpArray*)m_70)->m_current = 0;   // UI-33: NULL when the menu ini lacks the item (page id + 0xd0004)
        return !CanLower();
    }
    if (STAB_SEL(m_70 != 0, 1)) ((MenuStatBmpArray*)m_70)->m_current = 1;   // UI-33: NULL when the menu ini lacks the item (page id + 0xd0004)
    if (g_MenuInput.HasEvent(3))
        m_raiseDrag = false;
    else
        m_80 = g_pGuiDials->m_140;
    if (!m_raiseDrag && g_pSourceContact) {
        char* tdc = (char*)g_pSubWeapon->m_pTDC;
        *(float*)(tdc + 0x70) = -1e10f;
        if (m_80 >= 5.0f && *(int*)(tdc + 0x64) != 0xd01502f9 && *(int*)(tdc + 0x68) != 0xd01502f9) {
            float aob = *(float*)(tdc + 0x68) * 0.017453292f;
            *(float*)(tdc + 0x70) = 0;
            float b = (*(float*)(tdc + 0x60) - m_84) * 0.017453292f;
            if (b > 3.1415925f)
                b -= 6.283185f;
            float c = 3.1415925f - aob;
            float d = c - b;
            if (fabs(d) > 0.0001f) {
                float r = *(float*)(tdc + 0x64);
                float e = (float)(sin(c) / sin(d) * r);
                float dist = (float)sqrt(fabs(e * e + r * r - cos(b) * e * r * 2));
                float v = (float)-((g_pOwnContact ? *(float*)((char*)g_pOwnContact + 0x68) : 0.0f)
                    * cos(m_84 * 0.017453292f - aob)); *(float*)(tdc + 0x70) = v + dist / m_80 * 1.94175f;
            }
        }
    }
    return true;
}
inline void PV_Late();   // FITTED (emission order), defined on the last line
// Projects 1..20 degrees above the view axis to pixels (divided by `scale') for the bearing scale.
// FUNCTION: SH3 0x004b1b50
void CPeriscopeView::UpdateTicks(void* cam, float scale)
{
    sCamera* c = (sCamera*)cam;
    g_pGame->m_cameraManager->Query(0xce48e02a, 1, 0); MOD_VIEW_ENTER_LAYOUT(c)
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
    g_pGame->m_cameraManager->Query(0xce48e02a, 0, 0); MOD_UI_REAPPLY(c)
}

// The reticle: centre cross, the stadimeter line, and degree ticks along both axes (every 5th tick
// thicker, every 10th longer).
// FUNCTION: SH3 0x004b1c20
//   (`n - n / 10 * 10 == 0`: `n % 10` compiles to idiv, `n / 10 * 10 == n` to a cmp)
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

// Target marker, the two overlays shown while the scope is lowered, and the compass (dark when the
// scope is up, green when it is down; IsPeriscopeRaised tests the player's +0x94 height >= 0).
// FUNCTION: SH3 0x004b1ff0
void CPeriscopeView::Draw(void* cam, float zoom, bool active)
{ PV_Late();   // FITTED: emission order (an empty inline defined at the end: end phase, as sh3.exe)
    if (active)
        DrawTargetMarker(cam);
    if (!m_raisedColor) {
        if (m_1e8) {
            sCamera::SetBlendFunction((BlendFunc)7, (BlendFunc)8);
            m_1e8->m_state = 1;
            m_1e8->Draw(cam);
            m_1e8->m_state = 0;
            sCamera::SetBlendFunction((BlendFunc)0, (BlendFunc)0);
        }
        if (m_1ec) {
            m_1ec->m_state = 1;
            m_1ec->Draw(cam);
            m_1ec->m_state = 0;
        }
    }
    DrawCompass(cam, zoom, (Quat*)(IsPeriscopeRaised() ? &s_colorUp : &s_colorDown));
}

// FUNCTION: SH3 0x004b20e0
CPeriscopeKeys::CPeriscopeKeys(CPeriscopePage* page)
{ PV_Late();   // FITTED: emission order (an empty inline defined at the end: end phase, as sh3.exe)
    m_page = (MenuItem*)page;
    m_mode = 0;
    m_10 = 0;
    m_0c = 0;
    m_08 = 0;
    m_1c = 0;
    m_18 = 0;
    m_14 = 0;
    m_keys[0] = 0;
    m_keys[1] = 0;
    m_keys[2] = 0;
    m_bar = 0;
    m_barY = 0;
}

// The terrain of the scene (CGameSim +0x2a8), slot 17: the height at (x, z).
struct ITerrainHeightV {
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03(); virtual void _v04();
    virtual void _v05(); virtual void _v06(); virtual void _v07(); virtual void _v08(); virtual void _v09();
    virtual void _v10(); virtual void _v11(); virtual void _v12(); virtual void _v13(); virtual void _v14();
    virtual void _v15(); virtual void _v16();
    virtual float GetHeight(float x, float z);                  // +0x44
};
// The tube's torpedo object (CTubeState +0x2c) and the boat (CWeaponsView +0x2c) as Action reads them.
struct SKeysObjV {
    char _pad_00[0x28];
    char* m_28;                         // +0x28 node (+0x74 / +0x80 heights)
    char _pad_2c[0x90 - 0x2c];
    float m_pos[3];                     // +0x90
};
#define KEYS_F(o) (*(float*)&(o))
#define KEYS_ITEM(o) ((MenuItem*)(o))
#define min(a, b) (((a) > (b)) ? (b) : (a))
#define max(a, b) (((a) > (b)) ? (a) : (b))

// Moves the gauge marks: m_0c spans from the scale origin to the sea bottom under the object (terrain
// height * 4 minus the boat's depth), m_10 marks the object's height relative to the boat (* 10); both
// through the fitted quadratic, clamped to the gauge.
// FUNCTION: SH3 0x004b2120
void CPeriscopeKeys::Action(float dt)
{ PV_Late();   // FITTED: emission order (an empty inline defined at the end: end phase, as sh3.exe)
    ITerrainHeightV* terrain = (ITerrainHeightV*)((char*)g_pGame->m_sim + 0x2a8);
    char* w = (char*)SUBWEAPON->m_4->m_weapons;
    CTubeState* tube = ((CWeaponsView*)w)->m_tubes[m_mode];
    SKeysObjV* obj = tube ? *(SKeysObjV**)((char*)tube + 0x2c) : 0;
    float depth = *(float*)(w + 0xb4) - *(float*)(w + 0x180);
    float lim = -(KEYS_F(m_18) / (KEYS_F(m_14) + KEYS_F(m_14)));
    if (m_0c) {
        KEYS_ITEM(m_0c)->m_y -= KEYS_ITEM(m_0c)->m_h;
        float x = (obj ? terrain->GetHeight(obj->m_pos[0], obj->m_pos[2]) * 4.0f
                       : 0.0f) - depth;
        x = min(x, lim);
        float v = (x * KEYS_F(m_14) + KEYS_F(m_18)) * x + KEYS_F(m_1c);
        v = max(0.0f, min(v, KEYS_ITEM(m_08)->m_h));
        KEYS_ITEM(m_0c)->m_y += v;
        KEYS_ITEM(m_0c)->m_h = v;
    }
    if (m_10 && obj) {
        float p[3];
        p[0] = obj->m_pos[0];
        p[1] = obj->m_pos[1];
        p[2] = obj->m_pos[2];
        SKeysObjV* boat = *(SKeysObjV**)(w + 0x2c);
        p[1] = *(float*)(obj->m_28 + 0x80) - *(float*)(boat->m_28 + 0x74) + p[1];
        VectorInverseTransform(p, *(Transform3D*)((char*)boat + 0x6c), p);
        float x = min(p[1] * 10.0f, lim);
        float v = (x * KEYS_F(m_14) + KEYS_F(m_18)) * x + KEYS_F(m_1c);
        v = max(0.0f, min(v, KEYS_ITEM(m_08)->m_h));
        KEYS_ITEM(m_10)->m_y = KEYS_ITEM(m_08)->m_y - KEYS_ITEM(m_08)->m_h + KEYS_ITEM(m_10)->m_h * 0.5f + v;
    }
}
#undef min
#undef max

// Draws the bar shifted by the object's +0xb8 value * 5 (hidden once that reaches 1).
// FUNCTION: SH3 0x004b2340
//   (`m_bar->m_state = 0' once after the if: cl duplicates it into both paths)
void CPeriscopeKeys::Draw(void* cam)
{ PV_Late();   // FITTED: emission order (an empty inline defined at the end: end phase, as sh3.exe)
    float f;
    CTubeState* tube;
    if (m_bar && g_pSubWeapon && SUBWEAPON->m_4 && SUBWEAPON->m_4->m_weapons
        && (tube = SUBWEAPON->m_4->m_weapons->m_tubes[m_mode]) != 0)
        f = tube->m_reload * 5.0f;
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
//   (one bool expression: cl returns its 0/1 through eax)
bool CPeriscopeKeys::IsActive()
{ PV_Late();   // FITTED: emission order (an empty inline defined at the end: end phase, as sh3.exe)
    CTubeState* tube;
    return m_bar && g_pSubWeapon && SUBWEAPON->m_4 && SUBWEAPON->m_4->m_weapons
        && (tube = SUBWEAPON->m_4->m_weapons->m_tubes[m_mode]) != 0
        && tube->m_reload * 5.0f > 0.5f;


}

// Per frame: buttons, texts, lamps, the gui dials of this page, contact selection from the highlighted
// contact, the lock lamp, the camera's aim at the aimed contact (query 0xce48e026), and the "dials
// locked" event 7 while the stopwatch runs or a torpedo is followed.
// FUNCTION: SH3 0x004b2430
void CPeriscopeView::Action(float dt, bool active)
{ PV_Late();   // FITTED: emission order (an empty inline defined at the end: end phase, as sh3.exe)
    SelectTube(m_1c4);
    UpdateTubeFocus();
    UpdateDisplay(dt, active);
    UpdateTubeLamps(dt);
    UpdateTorpedoStates(dt);
    g_pGuiDials->Update(dt, m_page->ID[0], !IsTimeStopped());
    if (!active)
        g_pHighlighted = 0;
    else if (g_pSubWeapon && g_pSourceContact != g_pHighlighted)
        Selection_Set(g_pHighlighted, 1, 0);
    if (m_14)
        *m_14 = g_pAimedContact != 0;
    if (g_pGame->m_cameraManager) {
        if (!active)
            g_pGame->m_cameraManager->Query(0xce48e026, 0, 0);
        else if (g_pAimedContact) {
            char* a = *(char**)((char*)g_pAimedContact + 0xf8);
            if (a) {
                char* b = *(char**)(a + 0x2c);
                if (b)
                    g_pGame->m_cameraManager->Query(0xce48e026, *(int*)(b + 0x28), 0);
            }
        }
    }
    if (!g_bRealismRecognition && m_1c4)
        m_1c4 = 0;
    STAB_DO(if (m_1f4 && m_recog) m_1f4->m_state = m_recog->m_state != 1) STAB_ORIG(m_1f4->m_state = m_recog->m_state != 1)   // UI-33
    bool locked = g_pGuiDials && g_pGuiDials->m_144 || CGameInfoTorpedo::s_current;
    if (m_dialsLocked != locked)
        ((MenuGroup*)m_page)->PostEvent(1000, 7, locked ? 1 : 0);
    m_dialsLocked = locked;
}

// FUNCTION: SH3 0x004b25b0
void CPeriscopeView::Update(void* cam)
{ PV_Late();   // FITTED: emission order (an empty inline defined at the end: end phase, as sh3.exe)
    if ((m_hw == 0.0f || m_hh == 0.0f) && g_pGame->m_cameraManager)
        UpdateViewport(cam);
    if (!m_ticks[0] && g_pGame->m_cameraManager)
        UpdateTicks(cam, m_88);
}

// Recolours the scale when the scope goes up or down, then draws the reticle.
// FUNCTION: SH3 0x004b2630
void CPeriscopeView::DrawZoom(void* cam, float zoom)
{
    bool raised;
    Quat* color;
    if (IsPeriscopeRaised()) {
        raised = true;
        color = (Quat*)&s_colorUp;
    } else {
        raised = false;
        color = (Quat*)&s_colorDown;
    }
    if (m_raisedColor != raised) {
        m_raisedColor = raised;
        SetColor(color);
    }
    Update(cam);
    DrawScale(cam, color);
} inline void PV_Late() {}   // FITTED: no code
