#include "StdAfx.h"  // Page20mmGun.cpp -- the "Page 20mm gun" menu page (id 0x3a000000).
// TU name reconstructed; code 0x478b70-0x478d20, .rdata 0x524948-0x5249f0.
// Refresh is the ICF-folded copy at 0x478a60 (Page37mmGun.cpp).  This TU's ResetAlpha copy
// is the one kept for the 37mm / 20mm pages.
// Part of sh3.exe.  The station of a 20mm flak gun: the gun sight overlay (CGunSight) with its
// ammunition buttons.  Opening sends 0xaaaa1001 (0xff, 0xff) to the layout page 0x3f000000
// (show every HUD part); closing posts command 0xc3 (CMD_Deactivate_gun).  Page 37mm gun is the
// same for the 37mm flak.
#include "PagesF_ext.h"
#include "GunSight.h"

class CPage20mmGun : public MenuPage {
public:
    CPage20mmGun(MenuItem* parent, const char* name);
    virtual ~CPage20mmGun() {}
    virtual intptr_t Message(int msg, uintptr_t a, uintptr_t b);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();

    CGunSight m_sight;              // +0x108
    int _pad_120;
};

// FUNCTION: SH3 0x00478b70
CPage20mmGun::CPage20mmGun(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x3a000000)
{
}

// FUNCTION: SH3 0x00478bb0
void CPage20mmGun::SaveScrollOrigin()
{
    m_sight.Init(0x3a000001);
}

// FUNCTION: SH3 0x00478bd0
void CPage20mmGun::ResetAlpha()
{
    MenuPage::ResetAlpha();
    Show(true, 0, true);
    m_sight.Select(CGunSight::GetGun(), -1);
    SendGameMessage(0x3f000000, 0xaaaa1001, 0xff, 0xff, 0);
}

// FUNCTION: SH3 0x00478c20
void CPage20mmGun::Action(float dt)
{
    if (m_state == 1 && !g_b5449a8_y9)
        MenuPage::Action(dt);
}

// FUNCTION: SH3 0x00478c40
void CPage20mmGun::Draw(void* cam)
{
    if (m_state != 1 || !g_pGame->m_cameraManager)
        return;
    void* gun = CGunSight::GetGun();
    if (gun)
        m_sight.Draw(cam, gun);
    if (!g_b5449a8_y9)
        MenuGroup::Draw(cam);
}

// A press on ammunition button i (0x3a000001 + i) loads that ammunition type.
// FUNCTION: SH3 0x00478c90
intptr_t CPage20mmGun::Message(int msg, uintptr_t a, uintptr_t b)
{
    switch (msg) {
    case 0xaaaa0003:                    // BUTTON_PRESSED
        if (!g_MenuFocus_p3)
            break;
        m_sight.Select(CGunSight::GetGun(), a - 0x3a000001);
        return 0;
    }
    return MenuGroup::Message(msg, a, b);
}

// FUNCTION: SH3 0x00478ce0 CPage20mmGun::`scalar deleting destructor'

// ICF-folded into 0x478a60 (annotated in Page37mmGun.cpp).
void CPage20mmGun::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0, true);
    Back();
    SendCommand(0xc3, 0, 0, 0);
}
ENG_X64(MenuItem* CPage20mmGun_New(MenuItem* parent, const char* name) { return new(__FILE__, __LINE__) CPage20mmGun(parent, name); })   // D11: the x64 factory (MenuPages.h)
