#include "StdAfx.h"  // PageInterior.cpp -- the "Page interior" menu page (id 0x33000000): the boat's interior
// view; the stations' screens (map, ...) are rendered into the textures of their 3D models,
// clicking a crew member selects him.
// TU name reconstructed; code 0x474680-0x4750c0, .rdata 0x5241c4-0x52427f.
// Part of sh3.exe.  The map views (CMapView, the navigation / attack maps) are drawn into a
// 1024 x 1024 render-target texture that replaces the texture of the matching
// "Focusable3DObj" of the interior model (found by the view's command name), so the chart
// tables show the live maps.  The gun group 0x33010000 shows the manned gun's elevation
// ("%03.0f") and its target class while a gun is active.  Mouse handling as on the exterior
// page (unit picker; right click: command 8 with the selected entry's command id).
#include "PagesF_ext.h"
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../../Modernization/Modernization.h"
#else                                       // the byte-identical build: nothing (no include)
#define MOD_UI_NATIVE(cam)
#define MOD_UI_REAPPLY(cam)
#endif
#include "../../Stability/Stability.h"   // (in front of #line 12: no line moves)
#line 12
Quat g_White = {1.0f, 1.0f, 1.0f, 1.0f};        // 0x53cbc0: the TU's whole .data (4 x 0x3f800000)
// sTexture seen through its vtable (slot 10).
struct ITextureF {
    virtual void _v0(); virtual void _v1(); virtual void _v2(); virtual void _v3(); virtual void _v4();
    virtual void _v5(); virtual void _v6(); virtual void _v7(); virtual void _v8(); virtual void _v9();
    virtual void Unload();                          // slot 10
};

class CPageInterior : public MenuPage {
public:
    CPageInterior(MenuItem* parent, const char* name);
    virtual ~CPageInterior() {}
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    virtual void OnOpen();
    virtual void OnClose();
    void ReleaseScreen();           // inline, defined before SetupScreen (0x474760)
    // (sweep 3: was an in-class body; its IL at the class end put the out-of-line copy before the ctor)






    void SetupScreen(CMapView* view, sObject* library);
    bool PickUnit(sCamera* cam, int x, int y);
    void SetupScreens(bool force);
    void OnDrag();
    void OnClick();
    void OnRightClick();
    void UpdateGunInfo();

    CMapView* m_screen;             // +0x108  the view drawn into the model's texture
    sObject* m_screenObj;           // +0x10c  "Focusable3DObj" of the model
    sTexture* m_screenTex;          // +0x110
    bool m_screensReady;            // +0x114
    bool m_cursorHidden;            // +0x115
    MenuItem* m_gunGroup;           // +0x118  0x33010000
    char m_elevation[16];           // +0x11c
};

// FUNCTION: SH3 0x00474680
CPageInterior::CPageInterior(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x33000000)
{
    m_screen = 0;
    m_screenObj = 0;
    m_screenTex = 0;
    m_screensReady = false;
    m_cursorHidden = false;
    m_gunGroup = 0;
    *(int*)m_elevation = 0x303030;      // "000"
}

// FUNCTION: SH3 0x004746f0
void CPageInterior::SaveScrollOrigin()
{
    m_gunGroup = FindByID(0x33010000, 0, false);
    MenuItem* text = FindByID(0x33010011, m_gunGroup, true);
    if (text)
        text->SetText(m_elevation);
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x00474740
void CPageInterior::OnOpen()
{
    m_screensReady = false;
    MenuPage::OnOpen();
}

// FUNCTION: SH3 0x00474750  (tail call of the empty, out-of-line MenuGroup::OnClose, ICF 0x4c4d80)
void CPageInterior::OnClose()
{
    m_screensReady = false; STAB_DO(m_screen = 0; m_screenTex = 0; m_screenObj = 0)   // GA-17: only the mission end (Game.cpp:501) closes the page; DestroyMapViews then deletes the views (zeroed, not released)
    MenuGroup::OnClose();
}

// Out-of-line copy of the inline ReleaseScreen (called from Message):
// FUNCTION: SH3 0x00474760 CPageInterior::ReleaseScreen
inline void CPageInterior::ReleaseScreen() { if (m_screen) m_screen->Release(); m_screen = 0; m_screenTex = 0; m_screenObj = 0; }
// Binds map view `view' to its screen object in model library `library' and renders it once.
// A texture of type 6 is taken to be a render target already; any other is unloaded and
// replaced by one named after the view (created on first use), with a white material at
// 0.5 (material +0x4c).
// FUNCTION: SH3 0x004747a0
void CPageInterior::SetupScreen(CMapView* view, sObject* library)
{
    if (!view || !library) {
        ReleaseScreen();
        return;
    }
    sRuntimeInstance* finder = sRuntimeClass::Create("Focusable3DObj", 0, 0, 0);
    STAB_DO(const char* cn = SH3Commands::GetCommandName(view->GetCommand()); if (!finder || !cn) { if (finder) delete finder; ReleaseScreen(); return; } strcpy((char*)finder + 0x44, cn)) STAB_ORIG(strcpy((char*)finder + 0x44, SH3Commands::GetCommandName(view->GetCommand())))   // SH3B-48: strcpy into the finder before its NULL test; a NULL command name
    m_screenObj = library->HierarchySweep((sVirtual*)finder, 0x4b2d5a27, 1);
    if (finder)
        delete finder;
    if (!m_screenObj)
        return;
    m_screen = view;
    char* geom = (char*)m_screenObj->geometry;
    sMaterial* mat = geom && **(sMaterial***)(geom + 0x5c) ? **(sMaterial***)(geom + 0x5c) : 0;
    m_screenTex = mat ? mat->textures[0] : 0;
    if (m_screenTex && *(int*)((char*)m_screenTex + 0x40) != 6) {
        ((ITextureF*)m_screenTex)->Unload();
        m_screenTex = Tex.GetTexture(m_screen->GetName());
        if (!m_screenTex)
            m_screenTex = Tex.AddTexture(m_screen->GetName(), 0, (MatFlag)8, (TexFormat)2, 0x400, 0x400,
                                         (DataFormat)6, (TexType)0, 1, true);
        if (m_screenTex)
            m_screenTex->refcount++;
        (**(sMaterial***)((char*)m_screenObj->geometry + 0x5c))->SetColor(&g_White);
        *(float*)((char*)**(sMaterial***)((char*)m_screenObj->geometry + 0x5c) + 0x4c) = 0.5f;
        (**(sMaterial***)((char*)m_screenObj->geometry + 0x5c))->textures[0] = m_screenTex;
    }
    if (m_screen)
        m_screen->Recenter();
    sCamera* cam = sCamera::camlist;
    if (cam && m_screen && m_screenTex) {
        MOD_UI_NATIVE(cam) cam->SetRenderTarget(m_screenTex, 0, 0, 0, 0, 1.0f, 1.0f, 1.0f);   // (modernization build: the engine's own mapping in the render target)
        m_screen->Draw(cam);
        cam->ReleaseRenderTarget(); MOD_UI_REAPPLY(cam)
    }
}

// Buttons: 0x33010003 reports the gun target, 0x33010022 cycles the target class.
// 0xaaaa1005 (a = the camera / station command just selected): 0x0f CMD_Conning_tower_camera
// and 0x29 CMD_Weapons_officer_view show the attack map (view 0x25), 0x28 CMD_Navigator_view
// the navigation map (view 0x23), on the screen of the matching model; anything else
// releases the screen.
// FUNCTION: SH3 0x004749a0 -- logic fix 2026-11-10: an unmatched BUTTON_PRESSED returns 1 (no MenuGroup::Message call); sweep 3: the 0xaaaa1005 cases break to one return
int CPageInterior::Message(int msg, unsigned int a, unsigned int b)
{
    switch (msg) {
    case 0xaaaa0003:                    // BUTTON_PRESSED
        switch (a) {
        case 0x33010003:
            SonarStation()->ReportTarget();
            return 1;
        case 0x33010022:
            SonarStation()->NextClass();
            return 1;
        }
        return 1;
    case 0xaaaa1005:
        switch (a) {
        case 0xf:
            SetupScreen(GetMapView(0x25), *(sObject**)((char*)g_pGame->m_sim + 0x804));
            break;
        case 0x28:
            SetupScreen(GetMapView(0x23), g_pGame->m_sim->m_controlRoom);
            break;
        case 0x29:
            SetupScreen(GetMapView(0x25), g_pGame->m_sim->m_controlRoom);
            break;
        default: ReleaseScreen();
        }
        return 1;           // sweep 3: one `return 1` after the switch (was a return per case), codegen-recipes item 49
    default:
        return MenuGroup::Message(msg, a, b);
    }
    return MenuGroup::Message(msg, a, b);
}

// FUNCTION: SH3 0x00474a90 CPageInterior::`scalar deleting destructor'
inline bool IsPickable(Focusable3DObj* u);    // FITTED (ordering only, sweep 3): defined at the end of the file
// FUNCTION: SH3 0x00474ad0
bool CPageInterior::PickUnit(sCamera* cam, int x, int y)
{
    Focusable3DObj* unit = g_pUnitPicker->Pick(cam, x, y, true);
    if (unit) {
        ReleaseScreen();
        if (IsPickable(unit))
            CUnitPicker::SetTarget((int)unit->target);
        return true;
    }
    CUnitPicker::SetTarget(0);
    return false;
}
inline CMapView* MapViewAt(int i);       // FITTED (ordering only, sweep 3): defined at the end of the file
// Binds every map view to both interior model libraries (sim m_controlRoom and m_conningTower), once per
// opening unless forced (Action forces it while g_bQuitGame is set).
// FUNCTION: SH3 0x00474b60
void CPageInterior::SetupScreens(bool force)
{
    if (m_screensReady && !force)
        return;
    m_screensReady = true;
    for (int i = 0; i < g_nMapViews; i++) {
        CMapView* station = MapViewAt(i);
        SetupScreen(station, g_pGame->m_sim->m_controlRoom);
        SetupScreen(station, *(sObject**)((char*)g_pGame->m_sim + 0x804));
    }
    ReleaseScreen();
}

// FUNCTION: SH3 0x00474c20
void CPageInterior::OnDrag()
{
    if (g_MenuFocus_p3 || g_MenuInput.m_modal)
        return;
    if (g_MenuInput.IsSystemCursorVisible())
        return;
    if (!g_MenuInput.IsDragging() || g_pUnitPicker->IsDragging()) {
        if (g_pUnitPicker->m_4 || g_pUnitPicker->m_selected)
            return;
    }
    m_cursorHidden = true;
    g_MenuInput.ShowSystemCursor(true);
}

// FUNCTION: SH3 0x00474c90
void CPageInterior::OnClick()
{
    if (g_MenuFocus_p3)
        return;
    if (!g_MenuInput.IsSystemCursorVisible()) {
        if (!IsTimeStopped())
            PickUnit(sCamera::camlist, g_MenuInput.m_mouseX, g_MenuInput.m_mouseY);
    } else if (!m_cursorHidden) {
        g_MenuInput.ShowSystemCursor(false);
    }
    m_cursorHidden = false;
}

// FUNCTION: SH3 0x00474d00
void CPageInterior::OnRightClick()
{
    if (g_pUnitPicker->m_4) {
        PickUnit(0, 0, 0);
        return;
    }
    if (g_MenuFocus_p3)
        return;
    int id = 0;
    Focusable3DObj* unit = g_pUnitPicker->m_selected;
    if (unit && unit->m_bAllowSelection && IsPickable(unit))
        id = SH3Commands::GetCommandID(g_pUnitPicker->m_selected->m_Command);
    SendCommand(8, id, 0, 0);
}
inline bool GunActive(CSonarStation* g); // FITTED (ordering only, sweep 3): defined at the end of the file
// Shows / hides the gun group with the gun's activity, the elevation in degrees, and the
// target class text (strings 0x334..0x336 for classes 0 / 2 / 1; "-" without a target).
// FUNCTION: SH3 0x00474d70
void CPageInterior::UpdateGunInfo()
{
    CSonarStation* gun = SonarStation();
    if (!m_gunGroup || !gun)
        return;
    if (m_gunGroup->m_state == 0 && GunActive(gun))
        m_gunGroup->ResetAlpha();
    if (m_gunGroup->m_state == 1 && !GunActive(gun))
        m_gunGroup->Refresh();
    bool busy = false;
    sprintf(m_elevation, "%03.0f", gun->GetHydrophoneBearing(&busy));
    MenuItem* text = FindByID(0x33010012, m_gunGroup, true);
    if (!text)
        return;
    if (!gun->m_pTarget) {
        text->SetText("-");
        return;
    }
    switch (gun->m_nClass) {
    case 1:
        text->SetTextID(0x336);
        break;
    case 2:
        text->SetTextID(0x335);
        break;
    default:
        text->SetTextID(0x334);
        break;
    }
}

// FUNCTION: SH3 0x00474e70
void CPageInterior::ResetAlpha()
{
    MenuPage::ResetAlpha();
    Show(true, 0, true);
    if (!m_screensReady) {
        m_screensReady = true;
        for (int i = 0; i < g_nMapViews; i++) {
            CMapView* station = MapViewAt(i);
            SetupScreen(station, g_pGame->m_sim->m_controlRoom);
            SetupScreen(station, *(sObject**)((char*)g_pGame->m_sim + 0x804));
        }
        ReleaseScreen();
    }
    SendGameMessage(0x3f000000, 0xaaaa1001, 0x2f, 0xff, 0);
    g_pUnitPicker->Reset();
    m_cursorHidden = false;
    STAB_DO(if (m_gunGroup) m_gunGroup->Refresh()) STAB_ORIG(m_gunGroup->Refresh())   // GA-15
}

// FUNCTION: SH3 0x00474f60
void CPageInterior::Refresh()
{
    MenuPage::Refresh();
    PickUnit(0, 0, 0);
    Show(false, 0, true);
    Back();
    g_MenuInput.SetCursor(0);
    m_cursorHidden = false;
}

// FUNCTION: SH3 0x00474fa0
void CPageInterior::Action(float dt)
{
    if (m_state != 1)
        return;
    if (g_bQuitGame)
        SetupScreens(true);
    UpdateGunInfo();
    g_pUnitPicker->Update(dt);
    MenuPage::Action(dt);
}

// FUNCTION: SH3 0x00474ff0
void CPageInterior::Draw(void* c)
{
    if (m_state != 1 || !SH3Commands::s_pSH3Commands)
        return;
    sCamera* cam = (sCamera*)c;
    MenuGroup::Draw(cam);
    if (m_screen && m_screenTex) {
        MOD_UI_NATIVE(cam) cam->SetRenderTarget(m_screenTex, 0, 0, 0, 0, 1.0f, 1.0f, 1.0f);   // (modernization build: the engine's own mapping in the render target)
        m_screen->Draw(cam);
        cam->ReleaseRenderTarget(); MOD_UI_REAPPLY(cam)
    }
    if (g_pUnitPicker)
        g_pUnitPicker->Draw(cam);
    if (g_MenuInput.m_lButton)
        OnDrag();
    else if (g_MenuInput.HasEvent(3))
        OnClick();
    else if (g_MenuInput.HasEvent(4))
        OnRightClick();
}

// FITTED (ordering only, sweep 3): late inlines.  sh3.exe compiled this TU /Yu and emits ??_G after Message
// and every later function in the end phase (cl-emission-order.md "??_G and late callees"); these helpers,
// defined after their users, defer PickUnit, SetupScreens, UpdateGunInfo and ResetAlpha the same way (code unchanged).
inline CMapView* MapViewAt(int i) { return g_mapViews ? g_mapViews[i] : 0; }
inline bool IsPickable(Focusable3DObj* u) { return g_pUnitPicker->IsSelectable(u); }
inline bool GunActive(CSonarStation* g) { return g->IsActive(); }
