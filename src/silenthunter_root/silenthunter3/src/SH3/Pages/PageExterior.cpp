#include "StdAfx.h"  // PageExterior.cpp -- the "Page exterior" menu page (id 0x34000000): the external camera
// view, where clicking a unit makes it the camera target.
// TU name reconstructed; code 0x4750c0-0x4754a0, .rdata 0x524280-0x524328.
// Part of sh3.exe.  Mouse handling over the 3D view through the unit picker g_pUnitPicker:
// left click (cursor hidden) picks the unit under the mouse as camera target, right click
// sends command 8 (CMD_Go_back_to_prev_cam) with the command id named by the selected
// picker entry, dragging shows the system cursor; zooming in while the camera is in mode 5
// switches to the binoculars (command 0x15, CMD_Binocular_camera).  HUD layout mask 0x2f.
#include "PagesF_ext.h"

class CPageExterior : public MenuPage {
public:
    CPageExterior(MenuItem* parent, const char* name);
    virtual ~CPageExterior() {}
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void ResetAlpha();
    virtual void Refresh();
    bool PickTarget(sCamera* cam, int x, int y);
    void OnClick();
    void OnRightClick();
    void OnDrag();
    void PickCenter();              // FITTED: defined after Refresh (end of file)

    bool m_cursorHidden;            // +0x108
};
// FUNCTION: SH3 0x004750c0
CPageExterior::CPageExterior(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x34000000)
{
}

// FUNCTION: SH3 0x00475100
void CPageExterior::ResetAlpha()
{
    MenuPage::ResetAlpha();
    Show(true, 0, true);
    SendGameMessage(0x3f000000, 0xaaaa1001, 0x2f, 0xff, 0);
    g_pUnitPicker->Reset();
    m_cursorHidden = false;
}

// FUNCTION: SH3 0x00475150
void CPageExterior::Action(float dt)
{
    if (m_state == 1) {
        g_pUnitPicker->Update(dt);
        MenuPage::Action(dt);
    }
}

// FUNCTION: SH3 0x00475180
bool CPageExterior::PickTarget(sCamera* cam, int x, int y)
{
    Focusable3DObj* unit = g_pUnitPicker->Pick(cam, x, y, true);
    if (unit) {
        CUnitPicker::SetTarget((int)unit->target);
        return true;
    }
    CUnitPicker::SetTarget(0);
    return false;
}

// FUNCTION: SH3 0x004751c0
void CPageExterior::OnClick()
{
    if (g_MenuFocus_p3)
        return;
    if (!g_MenuInput.IsSystemCursorVisible()) {
        if (!IsTimeStopped())
            PickTarget(sCamera::camlist, g_MenuInput.m_mouseX, g_MenuInput.m_mouseY);
    } else if (!m_cursorHidden) {
        g_MenuInput.ShowSystemCursor(false);
    }
    m_cursorHidden = false;
}

// FUNCTION: SH3 0x00475230
void CPageExterior::OnRightClick()
{
    if (g_pUnitPicker->m_4) {
        Focusable3DObj* unit = g_pUnitPicker->Pick(0, 0, 0, true);
        if (unit)
            CUnitPicker::SetTarget((int)unit->target);
        else
            CUnitPicker::SetTarget(0);
        return;
    }
    if (g_MenuFocus_p3)
        return;
    int id = 0;
    Focusable3DObj* unit = g_pUnitPicker->m_selected;
    if (unit && unit->m_bAllowSelection && g_pUnitPicker->IsSelectable(unit))
        id = SH3Commands::GetCommandID(g_pUnitPicker->m_selected->m_Command);
    SendCommand(8, id, 0, 0);
}

// FUNCTION: SH3 0x004752b0
int CPageExterior::Message(int msg, unsigned int a, unsigned int b)
{
    if (msg == 0xaaaa0022) {
        switch (a) {
        case 0x49:
            if (*(float*)&b < 0.0f)
                break;
        case 0x46:
        case 0x48:
            if (g_pGame->m_cameraManager && ((ICameraManagerF*)g_pGame->m_cameraManager)->Query(0xce48e00a, 0, 0) == 5)
                SendCommand(0x15, 0, 0, 0);
            break;
        }
    }
    return MenuGroup::Message(msg, a, b);
}

// Scalar deleting destructor (inline empty destructor, emitted with the vtable):
// FUNCTION: SH3 0x00475330 CPageExterior::`scalar deleting destructor'

// FUNCTION: SH3 0x00475370
void CPageExterior::Refresh()
{
    MenuPage::Refresh();
    PickCenter();




    Show(false, 0, true);
    Back();
    m_cursorHidden = false;
}

// FUNCTION: SH3 0x004753c0
void CPageExterior::OnDrag()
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

// FUNCTION: SH3 0x00475430
void CPageExterior::Draw(void* cam)
{
    if (m_state != 1)
        return;
    MenuGroup::Draw(cam);
    if (g_pUnitPicker)
        g_pUnitPicker->Draw(cam);
    if (g_MenuInput.m_lButton)
        OnDrag();
    else if (g_MenuInput.HasEvent(3))
        OnClick();
    else if (g_MenuInput.HasEvent(4))
        OnRightClick();
}

// FITTED (ordering only): Refresh's centre pick as an inline member defined after it.  Its late IL defers
// Refresh behind ??_G as in the original (0x475370 after ??_G 0x475330); same code as the spelled-out form.
inline void CPageExterior::PickCenter()
{
    Focusable3DObj* unit = g_pUnitPicker->Pick(0, 0, 0, true);
    if (unit)
        CUnitPicker::SetTarget((int)unit->target);
    else
        CUnitPicker::SetTarget(0);
}
