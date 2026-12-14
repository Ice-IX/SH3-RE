// GunSight.cpp -- sh3.exe 0x4aed40-0x4af1ff (TU boundaries: Menu/TU_MAP.md).
// CGunSight: the ammo selector and reload bar of the gun pages (deck gun, 37mm, 20mm).
// Class declared in SH3/Pages/GunSight.h (used by the gun pages).
#include <stdio.h>
#include "../SH3/Game.h"
#include "../SH3/Pages/GunSight.h"
#include "../Stability/Stability.h"
// ---- other TUs
extern bool g_b5449a8_y9;                       // 0x5449a8 (Game.cpp)
extern CMenuFontList* g_pMenuFonts;             // 0x544998

// Mission: the player's weapon.
#include "../Mission/SubTargeting.h"

#include "../Sim/Cannon.h"   // wpn_Cannon: the selected gun (m_nAmmoStore ammo pairs, m_nClipSize / m_nClipLeft clip, m_fReloadTime / m_fReloadLeft reload, m_nAmmoType the ammo type)

#include "../game/font.h"   // CFont / CFontBase (font.cpp)
static const float s_fFive = 5.0f;   // our name: GunSight's own .rdata 5.0f (0x529974, before the shell names; 0x51fcec is the pooled copy)
// g_szShellNames (0x53d078) is GunSightNames.cpp: a data-only object after this one (its strings follow this TU's 5.0f)

// The gun the player currently mans (the selection of the sub's weapon targeting object), or 0.
// FUNCTION: SH3 0x004aed40
void* CGunSight::GetGun()
{
    if (g_pSubWeapon && g_pSubWeapon->m_pTDC)
        return g_pSubWeapon->m_pTDC->m_target.Get();
    return 0;
}

// Binds the m_count ammo buttons (menu items firstID, firstID+1, ...), sums their widths plus 4 px
// spacing into m_size (the bar width) and anchors the reload bar above the right end of the first button.
// FUNCTION: SH3 0x004aed60
void CGunSight::Init(unsigned int firstID)
{
    m_size = -4.0f;
    for (int i = 0; i < m_count; i++) {
        m_items[i] = g_pGame->FindByID(firstID + i, 0, 0);
        ((MenuStatBmpArray*)m_items[i])->m_current = 0;
        m_size = m_items[i]->m_w + m_size + 4.0f;
    }
    m_items[0]->GetAbsPos(&m_x, &m_y);
    m_x += m_items[0]->m_w;
    m_y -= m_gap * s_fFive + m_items[0]->m_h;
}

// Selects ammo type `ammo` (-1: keep the gun's current one) if rounds of it are left.  Button states
// (MenuStatBmpArray frame): 0 = none left, 1 = available, 2 = selected.
// FUNCTION: SH3 0x004aee10
bool CGunSight::Select(void* p, int ammo)
{
    wpn_Cannon* gun = (wpn_Cannon*)p;
    if (!gun || ammo >= m_count)
        return false;
    if (ammo < 0)
        { ammo = gun->m_nAmmoType; STAB_RETV(ammo < 0, false) }   // UI-41: no current ammo
    if (gun->m_nAmmoStore[ammo * 2 + 1] <= 0)
        return false;
    for (int i = 0; i < m_count; i++)
        ((MenuStatBmpArray*)m_items[i])->m_current = gun->m_nAmmoStore[i * 2 + 1] != 0;
    gun->SelectAmmo(ammo);
    int cur = gun->m_nAmmoType;
    if (STAB_SEL(cur >= 0 && cur < m_count && m_items[cur], m_items[cur]))   // UI-41: a gun with more ammo types than buttons (m_items holds m_count)
        ((MenuStatBmpArray*)m_items[cur])->m_current = 2;
    return true;
}

// FUNCTION: SH3 0x004aeeb0
CGunSight::CGunSight()
{
    m_y = 0;
    m_x = 0;
    m_size = 64.0f;
    m_gap = 8.0f;
    m_count = 4;
    m_items = new MenuItem*[4];
    m_items[0] = 0;
    m_items[1] = 0;
    m_items[2] = 0;
    m_items[3] = 0;
}

// FUNCTION: SH3 0x004aef00
CGunSight::~CGunSight()
{
    delete[] m_items;
    m_items = 0;
}

// Draws the reload bar (shadow, grey background, white fill) and two numbers under it: the gun's
// m_17c count and the rounds left of the selected ammo type.  The fill is 1 - m_184/m_180 while
// m_184 (a countdown, presumably the reload time left) runs, else m_17c/m_178 (meaning of the
// counters inferred, not attested).  Hidden while the 0x5449a8 flag of Game.cpp is set.
// FUNCTION: SH3 0x004aef20
void CGunSight::Draw(void* c, void* p)
{
    sCamera* cam = (sCamera*)c;
    wpn_Cannon* gun = (wpn_Cannon*)p;
    for (int i = 0; i < m_count; i++)
        m_items[i]->m_alpha = g_b5449a8_y9 ? 0.0f : 1.0f;
    if (!gun || g_b5449a8_y9)
        return;
    static sMaterial s_mat(0xfffffffe, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0);
    float frac;
    if (gun->m_fReloadLeft != 0.0f)
        frac = 1.0f - gun->m_fReloadLeft / gun->m_fReloadTime;
    else
        frac = (float)gun->m_nClipLeft / gun->m_nClipSize;
    float x = m_x - m_size;
    float y = m_gap * s_fFive + m_y - 4.0f;
    cam->BeginDrawPrimitive(&s_mat, 4, false);
    cam->DrawBitmap(x + 2.0f, y - 2.0f, m_size, m_gap, -1.0f, 0.1f, 0.1f, 0.1f, 0.4f, 0.0f, 0.0f, 1.0f, 1.0f);
    cam->DrawBitmap(x, y, m_size, m_gap, -1.0f, 0.5f, 0.5f, 0.5f, 0.9f, 0.0f, 0.0f, 1.0f, 1.0f);
    cam->DrawBitmap(x, y, frac * m_size, m_gap, -1.0f, 0.9f, 0.9f, 0.9f, 0.9f, 0.0f, 0.0f, 1.0f, 1.0f);
    cam->EndDrawPrimitive();
    char buf[64];
    y = m_gap * 4.0f + m_y;
    sprintf(buf, "%d", gun->m_nClipLeft);
    g_pMenuFonts->GetFont(11)->Render(cam, x, y, m_size, m_gap * 4.0f, buf, 4, 0xeeeeeeee,
                                                       1.0f, 1.0f, 0, 0, 0, 0);
    sprintf(buf, "%d", gun->m_nAmmoStore[gun->m_nAmmoType * 2 + 1]);
    g_pMenuFonts->GetFont(11)->Render(cam, x, y, m_size, m_gap * 4.0f, buf, 6, 0x777777ee,
                                                       1.0f, 1.0f, 0, 0, 0, 0);
}

// FUNCTION: SH3 0x0051ca10
//   = atexit destructor of the function-local static s_mat in CGunSight::Draw
