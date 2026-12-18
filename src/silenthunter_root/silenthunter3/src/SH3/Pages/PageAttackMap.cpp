#include "StdAfx.h"  // PageAttackMap.cpp -- the "Page attack map" menu page (id 0x32000000): the attack map with
// the range read-out and the torpedo tube states.
// TU name reconstructed; code 0x473fc0-0x474680, .rdata 0x524110-0x5241c3.
// Part of sh3.exe.  The attack map station: the map view (CMapView 0x25, shared map code in
// Menu/), opened together with the TDC panel (page 0x3b000000), the distance read-out of the
// map ruler, the torpedo type loaded in each bow / stern tube, and an optional own-boat marker
// that follows the cursor, rotated to the boat's heading.
#include "PagesF_ext.h"
#include "../../Stability/Stability.h"
class CPageAttackMap : public MenuPage {
public:
    CPageAttackMap(MenuItem* parent, const char* name);
    virtual ~CPageAttackMap() {}
    virtual intptr_t Message(int msg, uintptr_t a, uintptr_t b);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    virtual void OnOpen();
    void UpdateMarker();
    void UpdateTubeNames();

    bool m_resetMap;                // +0x108
    CMapView* m_map;                // +0x10c
    char m_rangeText[0x40];         // +0x110
    char m_tubeNames[6][0x40];      // +0x150
    MenuItem* m_marker;             // +0x2d0  0x32000003
};

// FUNCTION: SH3 0x00473fc0
CPageAttackMap::CPageAttackMap(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x32000000)
{
    m_resetMap = true;
    m_map = 0;
    m_rangeText[0] = 0;
    for (int i = 0; i < 6; i++)
        m_tubeNames[i][0] = 0;
    m_marker = 0;
}

// Shown: opens the TDC page beside it, resets the map once per opening, and sends the HUD
// layout mask 0xef (every part but bit 4, the orders bar per PageLayout.cpp).
// FUNCTION: SH3 0x00474030
void CPageAttackMap::ResetAlpha()
{
    MenuPage::ResetAlpha();
    ShowGamePage(0x3b000000, true, 0);
    Show(true, 0, true);
    m_map = GetMapView(0x25); STAB_RET(!m_map)   // GB-10: Maps.cfg without the attack map view
    if (m_resetMap) {
        m_map->Reset();
        m_resetMap = false;
    }
    m_map->Recenter();
    SendGameMessage(0x3f000000, 0xaaaa1001, 0xef, 0xff, 0);
    MenuItem* group = FindByID(0x32010000, 0, false);
    if (group) {
        for (MenuItem* c = group->m_children; c; c = (MenuItem*)c->next)
            c->m_w = (float)m_map->m_width;
    }
}

// FUNCTION: SH3 0x004740f0
void CPageAttackMap::Refresh()
{
    ShowGamePage(0x3b000000, false, 0);
    MenuPage::Refresh();
    m_map = 0;
    Back();
}

// Opened: binds the range text, hides the marker, and shows one tube label per tube in the
// bow group (0x32020001..) or the stern group (0x32030001..).
// FUNCTION: SH3 0x00474120
void CPageAttackMap::OnOpen()
{
    m_resetMap = true;
    MenuItem* range = FindByID(0x32000002, 0, false);
    if (range)
        range->SetText(m_rangeText);
    m_marker = FindByID(0x32000003, 0, true);
    if (m_marker)
        m_marker->m_state = 0;
    m_marker = 0;
    CTDC* tdc = g_pSubWeapon->m_pTDC;
    if (!tdc)
        return;
    for (int i = 0; i < 6; i++) {
        int state;
        if (i < tdc->GetTubeCount() && !tdc->IsSternTube(i))
            state = 1;
        else
            state = 0;
        MenuItem* item = FindByID(0x32020001 + i, 0, true);
        if (item)
            item->m_state = state;
        item = FindByID(0x32020011 + i, 0, true);
        if (item) {
            item->m_state = state;
            item->SetText(m_tubeNames[i]);
        }
        if (i < tdc->GetTubeCount() && tdc->IsSternTube(i) == 1)
            state = 1;
        else
            state = 0;
        item = FindByID(0x32030001 + i, 0, true);
        if (item)
            item->m_state = state;
        item = FindByID(0x32030011 + i, 0, true);
        if (item) {
            item->m_state = state;
            item->SetText(m_tubeNames[i]);
        }
    }
}

// FUNCTION: SH3 0x00474290
void CPageAttackMap::Draw(void* cam)
{
    if (m_state != 1)
        return;
    if (m_map)
        m_map->Draw(cam);
    else
        ((sCamera*)cam)->ClearViewport(1, 0x111111ff, 0);
    MenuGroup::Draw(cam);
}

// Keys 0x46 / 0x47 zoom in / out, 0x48 a further zoom variant, 0x49 (wheel, b = float delta)
// sets the zoom direction; buttons 0x321a0001 / 2 zoom, 0x321a0003 toggles the marker.
// FUNCTION: SH3 0x004742e0
intptr_t CPageAttackMap::Message(int msg, uintptr_t a, uintptr_t b)
{
    STAB_RETV(!m_map && !(msg == 0xaaaa0003 && a == 0x321a0003), MenuGroup::Message(msg, a, b)) switch (msg) {   // GB-10
    case 0xaaaa0022:                    // key
        switch (a) {
        case 0x46:
            m_map->Zoom(true, false, true);
            break;
        case 0x47:
            m_map->Zoom(false, false, true);
            break;
        case 0x48:
            m_map->Zoom(true, true, true);
            break;
        case 0x49:
            m_map->SetZoom(*(float*)&b > 0.0f);
            break;
        }
        break;
    case 0xaaaa0003:                    // BUTTON_PRESSED
        if (!g_MenuFocus_p3)
            break;
        switch (a) {
        case 0x321a0001:
            m_map->Zoom(true, false, true);
            break;
        case 0x321a0002:
            m_map->Zoom(false, false, true);
            break;
        case 0x321a0003:
            if (m_marker) {
                m_marker->m_state = 0;
                m_marker = 0;
            } else
                m_marker = FindByID(0x32000003, 0, true);
            break;
        }
        break;
    }
    return MenuGroup::Message(msg, a, b);
}

// FUNCTION: SH3 0x00474450 CPageAttackMap::`scalar deleting destructor'

// Moves the marker to the map cursor and turns it to the own boat's heading (degrees ->
// radians, the control's rotation at +0x128).
// FUNCTION: SH3 0x00474490
void CPageAttackMap::UpdateMarker()
{
    if (!m_marker || !m_marker->IsKindOf(0x407))
        return;
    m_marker->m_state = 1; (void)&MenuStr;   // `(void)&MenuStr': no code
    m_marker->MoveTo(m_map->GetCursorX() - m_marker->m_w * 0.5f, m_map->GetCursorY() + m_marker->m_h * 0.5f,
                     m_marker->m_w, m_marker->m_h, 0);
    ((MenuStatBmpArray*)m_marker)->m_angle = g_pOwnContact->m_samples[0].m_fHeading * 0.017453292f;
}

// FUNCTION: SH3 0x00474550
void CPageAttackMap::UpdateTubeNames()
{
    CTDC* tdc = g_pSubWeapon->m_pTDC;
    if (!tdc)
        return;
    for (int i = 0; i < STAB_SEL(StabClamp(tdc->GetTubeCount(), 0, 6), tdc->GetTubeCount()); i++) {   // SH3A-27: m_tubeNames has 6 rows (a 7th overwrote m_marker)
        amun_Torpedo* torpedo = tdc->GetTorpedo(i);
        sprintf(m_tubeNames[i], "%s", !torpedo ? "-" : MenuStr(torpedo->m_nType + 0x3d4));
    }
}

// Per frame: input event 4 recentres the map; the map tracks the mouse; the range text is
// "<GetRange()> <unit string 0x7eb>" (presumably metres).
// FUNCTION: SH3 0x004745d0
void CPageAttackMap::Action(float dt)
{
    if (m_state != 1)
        return;
    STAB_DO(if (!m_map) { MenuPage::Action(dt); return; }) if (g_MenuInput.HasEvent(4))   // GB-10
        m_map->ResetView();
    m_map->Track((float)g_MenuInput.m_mouseX, (float)g_MenuInput.m_mouseY, 0);
    m_map->Action(dt);
    UpdateMarker();
    UpdateTubeNames();
    sprintf(m_rangeText, "%ld %s", m_map->GetRange(), MenuStr(0x7eb));
    MenuPage::Action(dt);
}

// ICF-folded into 0x473eb0 (annotated in PageNavigationMap.cpp).
void CPageAttackMap::SaveScrollOrigin()
{
    MenuGroup::SaveScrollOrigin();
}
ENG_X64(MenuItem* CPageAttackMap_New(MenuItem* parent, const char* name) { return new(__FILE__, __LINE__) CPageAttackMap(parent, name); })   // D11: the x64 factory (MenuPages.h)
