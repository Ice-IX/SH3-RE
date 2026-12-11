#include "StdAfx.h"  // PageBinocular.cpp -- the "Page binocular" menu page (id 0x27000000): the bridge binocular
// view with the gun target markers and the bearing dial.
// TU name reconstructed; code 0x475870-0x475e00, .rdata 0x52453c-0x5245e8.
// Action is the ICF-folded copy at 0x476980 (PageMissionOrder.cpp).
// Part of sh3.exe.  Draws a marker (and a label) over the current deck gun and AA gun targets
// (g_pDeckTarget, g_pAAGunTarget), the centre cross (other colour while a contact is
// highlighted) and the bearing dial (camera bearing in radians mapped to a 0..1 dial turn).
// Opening / closing sweeps message 0xb858fe17 with 1 / 0 over the simulation's objects (the
// flag the particle generators use for ship-wake colouring, see Particles/).
#include "PagesF_ext.h"
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../../Modernization/Modernization.h"
#else                                       // the byte-identical build: nothing (no include)
#define MOD_VIEW_ENTER_LAYOUT(cam)
#define MOD_UI_REAPPLY(cam)
#endif
#include "../../Stability/Stability.h"   // (in front of #line 11: no line moves)
#line 11
extern const float g_binocularHead = 5.0f; inline void CopyVec3(float* d, const float* s);   // 5.0f: 0x524538, the TU's plain .rdata head (no reference; docs/sh3exe-link.md); CopyVec3 FITTED: defined after DrawTargetMark
class CPageBinocular : public MenuPage {
public:
    CPageBinocular(MenuItem* parent, const char* name);
    virtual ~CPageBinocular() {}
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    void DrawBearing(void* cam);
    void DrawTargetMark(sCamera* cam, sUnitContact* target, float size, unsigned int color,
                        int width, MenuItem* label);

    MenuItem* m_dial;               // +0x108  0x27000002
    MenuItem* m_cross;              // +0x10c  0x27000001
    MenuItem* m_deckGunLabel;       // +0x110  0x27000010
    MenuItem* m_aaGunLabel;         // +0x114  0x27000011
};

// FUNCTION: SH3 0x00475870
CPageBinocular::CPageBinocular(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x27000000)
{
    m_cross = 0;
    m_dial = 0;
    m_aaGunLabel = 0;
    m_deckGunLabel = 0;
}

// FUNCTION: SH3 0x004758c0
void CPageBinocular::SaveScrollOrigin()
{
    m_dial = FindByID(0x27000002, 0, false);
    m_cross = FindByID(0x27000001, 0, false);
    m_deckGunLabel = FindByID(0x27000010, 0, false);
    m_aaGunLabel = FindByID(0x27000011, 0, false);
}

// FUNCTION: SH3 0x00475920
void CPageBinocular::ResetAlpha()
{
    MenuPage::ResetAlpha();
    Show(true, 0, true);
    STAB_DO(if (m_dial) m_dial->m_alpha = 0) STAB_ORIG(m_dial->m_alpha = 0)   // GA-15
    STAB_DO(if (m_cross) m_cross->m_alpha = 0) STAB_ORIG(m_cross->m_alpha = 0)   // GA-15
    if (m_deckGunLabel)
        m_deckGunLabel->m_state = 0;
    if (m_aaGunLabel)
        m_aaGunLabel->m_state = 0;
    SendGameMessage(0x3f000000, 0xaaaa1001, 0xff, 0xff, 0);
    CMessageFinder finder(0xb858fe17, 1, 0);
    utl::FullHSweep::Sweep(g_pGame->m_sim->m_player, &finder, 0, 0x11);
}

// FUNCTION: SH3 0x004759f0
void CPageBinocular::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0, true);
    Back();
    CMessageFinder finder(0xb858fe17, 0, 0);
    utl::FullHSweep::Sweep(g_pGame->m_sim->m_player, &finder, 0, 0x11);
}

// FUNCTION: SH3 0x00475a80
void CPageBinocular::DrawBearing(void* cam)
{
    float bearing = 0;
    if (g_pGame->m_cameraManager) {
        int r = ((ICameraManagerF*)g_pGame->m_cameraManager)->Query(0xce48e025, 6, 0);
        bearing = *(float*)&r;
        if (bearing >= 6.283185f)
            bearing -= 6.283185f;
        else if (bearing < 0.0f)
            bearing += 6.283185f;
    }
    DrawDial((sCamera*)cam, m_dial, 1.0f - bearing * 0.15915495f, 1.0f, 0);
}

// Zooming out (keys 0x47 / 0x48, or the wheel 0x49 with a non-positive delta) leaves the
// binoculars for the bridge view: command 0x11, CMD_Conning_deck_camera.
// FUNCTION: SH3 0x00475b10
int CPageBinocular::Message(int msg, unsigned int a, unsigned int b)
{
    if (msg == 0xaaaa0022) {
        switch (a) {
        case 0x49:
            if (*(float*)&b > 0.0f)
                break;
        case 0x47:
        case 0x48:
            SendCommand(0x11, 0, 0, 0);
            break;
        }
    }
    return MenuGroup::Message(msg, a, b);
}

// ICF-folded into 0x476980 (annotated in PageMissionOrder.cpp).
void CPageBinocular::Action(float dt)
{
    if (m_state == 1)
        MenuPage::Action(dt);
}

// FUNCTION: SH3 0x00475b70 CPageBinocular::`scalar deleting destructor'

// Projects the target unit's position into the view (camera query 0xce48e02a switched on
// around the projection) and draws the marker 3 px above it, the label 15 px above.
// FUNCTION: SH3 0x00475bb0
void CPageBinocular::DrawTargetMark(sCamera* cam, sUnitContact* target, float size, unsigned int color,
                                    int width, MenuItem* label)
{
    if (!target || !target->m_pSubObj || !target->m_pSubObj->m_selTarget)
        return;
    ((ICameraManagerF*)g_pGame->m_cameraManager)->Query(0xce48e02a, 1, 0); MOD_VIEW_ENTER_LAYOUT(cam)   // (modernization build: the view in UI layout pixels)
    float pos[3];
    float* src = target->m_pSubObj->m_selTarget->m_pObject->world.t;
    CopyVec3(pos, src);


    VectorInverseTransform(pos, cam->world, pos);
    float screen[2];
    bool visible = cam->ProjectToViewport(screen, pos);
    screen[0] += cam->viewportLeft;
    screen[1] += cam->viewportTop;
    ((ICameraManagerF*)g_pGame->m_cameraManager)->Query(0xce48e02a, 0, 0); MOD_UI_REAPPLY(cam)
    if (!visible)
        return;
    DrawMarker(cam, screen[0], screen[1] - 3.0f, size, color, width, true);
    if (label) {
        label->m_state = 1;
        label->m_x = screen[0] - label->m_w * 0.5f;
        label->m_y = screen[1] - 15.0f;
        label->Draw(cam);
        label->m_state = 0;
    }
}

// FUNCTION: SH3 0x00475d00
void CPageBinocular::Draw(void* cam)
{
    if (m_state != 1)
        return;
    DrawTargetMark((sCamera*)cam, g_pDeckTarget, 5.0f, 0xffff0077, 2, m_deckGunLabel);
    DrawTargetMark((sCamera*)cam, g_pAAGunTarget, 5.0f, 0xff0077, 2, m_aaGunLabel);
    MenuGroup::Draw(cam);
    if (g_pSubWeapon)
        g_pSubWeapon->FindContactInView((sCamera*)cam, false);
    if (m_cross) {
        float x, y;
        m_cross->GetAbsPos(&x, &y);
        DrawCross((sCamera*)cam, x + m_cross->m_w * 0.5f, y - m_cross->m_h * 0.5f, 20.0f, 8.0f,
                  g_pHighlighted ? 0xff000070 : 0xffff0070);
    }
    DrawBearing(cam);
}

// FITTED (ordering only): DrawTargetMark's position copy as an inline defined after it.  Its late IL
// defers DrawTargetMark (and Draw, which calls it) behind ??_G as in the original; same code.
inline void CopyVec3(float* d, const float* s)
{
    d[0] = s[0];
    d[1] = s[1];
    d[2] = s[2];
}
