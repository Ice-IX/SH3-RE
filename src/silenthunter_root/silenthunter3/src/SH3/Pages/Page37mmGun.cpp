#include "StdAfx.h"  // Page37mmGun.cpp -- the "Page 37mm gun" menu page (id 0x39000000).
// TU name reconstructed; code 0x478a00-0x478b70, .rdata 0x5248a0-0x524948.
// Action is the ICF-folded copy at 0x476980 (PageMissionOrder.cpp); ResetAlpha the one at
// 0x478bd0 (Page20mmGun.cpp).  This TU's Refresh copy is the one kept for the gun pages.
// Part of sh3.exe.  The station of a 37mm flak gun: gun sight and ammunition buttons, see
// Page20mmGun.cpp (closing posts command 0xc3, CMD_Deactivate_gun).
#include "PagesF_ext.h"
#include "GunSight.h"

class CPage37mmGun : public MenuPage {
public:
    CPage37mmGun(MenuItem* parent, const char* name);
    virtual ~CPage37mmGun() {}
    virtual intptr_t Message(int msg, uintptr_t a, uintptr_t b);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();

    CGunSight m_sight;              // +0x108
};

// FUNCTION: SH3 0x00478a00
CPage37mmGun::CPage37mmGun(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x39000000)
{
}

// FUNCTION: SH3 0x00478a40
void CPage37mmGun::SaveScrollOrigin()
{
    m_sight.Init(0x39000001);
}

// FUNCTION: SH3 0x00478a60
void CPage37mmGun::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0, true);
    Back();
    SendCommand(0xc3, 0, 0, 0);
}

// FUNCTION: SH3 0x00478aa0
void CPage37mmGun::Draw(void* cam)
{
    if (m_state != 1)
        return;
    void* gun = CGunSight::GetGun();
    if (gun)
        m_sight.Draw(cam, gun);
    if (!g_b5449a8_y9)
        MenuGroup::Draw(cam);
}

// FUNCTION: SH3 0x00478ae0
intptr_t CPage37mmGun::Message(int msg, uintptr_t a, uintptr_t b)
{
    switch (msg) {
    case 0xaaaa0003:                    // BUTTON_PRESSED
        if (!g_MenuFocus_p3)
            break;
        m_sight.Select(CGunSight::GetGun(), a - 0x39000001);
        return 0;
    }
    return MenuGroup::Message(msg, a, b);
}

// FUNCTION: SH3 0x00478b30 CPage37mmGun::`scalar deleting destructor'

// ICF-folded into 0x476980 (annotated in PageMissionOrder.cpp).
void CPage37mmGun::Action(float dt)
{
    if (m_state == 1)
        MenuPage::Action(dt);
}

// ICF-folded into 0x478bd0 (annotated in Page20mmGun.cpp).
void CPage37mmGun::ResetAlpha()
{
    MenuPage::ResetAlpha();
    Show(true, 0, true);
    m_sight.Select(CGunSight::GetGun(), -1);
    SendGameMessage(0x3f000000, 0xaaaa1001, 0xff, 0xff, 0);
}
ENG_X64(MenuItem* CPage37mmGun_New(MenuItem* parent, const char* name) { return new(__FILE__, __LINE__) CPage37mmGun(parent, name); })   // D11: the x64 factory (MenuPages.h)
