// GunSight.cpp -- sh3.exe 0x4aed40-0x4af1ff (TU boundaries: Menu/TU_MAP.md).
// CGunSight: the ammo selector and reload bar of the gun pages (deck gun, 37mm, 20mm).
// Class declared in SH3/Pages/GunSight.h (used by the gun pages).
#include <stdio.h>
#include "../SH3/Game.h"
#include "../SH3/Pages/GunSight.h"
#ifdef STAB_ENABLED                         // stage-2 fixes (Stability/Stability.h)
#include "../Stability/Stability.h"
#else                                       // the byte-identical build: the original tokens (no include: it takes a $L number)
#define STAB_RET(cond)
#define STAB_RETV(cond, v)
#define STAB_DO(stmt)
#define STAB_ORIG(stmt)         stmt;
#define STAB_SEL(fixed, orig)   orig
#endif
#line 8
// ---- other TUs
extern bool g_b5449a8_y9;                       // 0x5449a8 (Game.cpp)
extern CMenuFontList* g_pMenuFonts;             // 0x544998

// Mission (MisContacts.cpp / MisEvTrigObj.cpp): the player's weapon.
class CTargetPtr {
public:
    sAutoPointer m_ptr;
    sRefTarget* Get();                          // 0x4b6080
};
struct CSubTargeting {
    CTargetPtr* m_pSel;                         // +0x00
};
extern CSubTargeting* g_pSubWeapon;             // 0x5546c4

// The selected gun (Mission's deck/AA gun object).
struct SGunAmmo {
    int m_count;
    int m_4;
};
class CGun {
public:
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07();
    virtual void _v08(); virtual void _v09(); virtual void _v10(); virtual void _v11();
    virtual void _v12(); virtual void _v13(); virtual void _v14(); virtual void _v15();
    virtual void _v16(); virtual void _v17(); virtual void _v18(); virtual void _v19();
    virtual void _v20(); virtual void _v21(); virtual void _v22(); virtual void _v23();
    virtual void _v24(); virtual void _v25(); virtual void _v26(); virtual void _v27();
    virtual void _v28(); virtual void _v29(); virtual void _v30(); virtual void _v31();
    virtual void _v32(); virtual void _v33(); virtual void _v34();
    virtual void SelectAmmo(int ammo);          // slot 35 (+0x8c)
    char _pad_004[0x13c - 4];
    SGunAmmo m_ammo[7];                         // +0x13c
    int m_174;                                  // +0x174
    int m_178;                                  // +0x178
    int m_17c;                                  // +0x17c
    float m_180;                                // +0x180
    float m_184;                                // +0x184
    char _pad_188[0x1a0 - 0x188];
    int m_curAmmo;                              // +0x1a0
};

// The font's text drawing slot (font.cpp).
class CSightFont {
public:
    virtual ~CSightFont();
    virtual void _v1();
    virtual int DrawText(void* cam, float x, float y, float w, float h, char* text,
                         unsigned short format, unsigned int color, float sx, float sy,
                         int a, int* totalLines, int* visibleLines, int firstLine);    // slot 2
};
static const float s_fFive = 5.0f;   // FITTED name: GunSight's own .rdata 5.0f (0x529974, before the shell names; 0x51fcec is the pooled copy)
// g_szShellNames (0x53d078) is GunSightNames.cpp: a data-only object after this one (its strings follow this TU's 5.0f)

// The gun the player currently mans (the selection of the sub's weapon targeting object), or 0.
// FUNCTION: SH3 0x004aed40
void* CGunSight::GetGun()
{
    if (g_pSubWeapon && g_pSubWeapon->m_pSel)
        return g_pSubWeapon->m_pSel->Get();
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
    CGun* gun = (CGun*)p;
    if (!gun || ammo >= m_count)
        return false;
    if (ammo < 0)
        { ammo = gun->m_curAmmo; STAB_RETV(ammo < 0, false) }   // UI-41: no current ammo
    if (gun->m_ammo[ammo].m_count <= 0)
        return false;
    for (int i = 0; i < m_count; i++)
        ((MenuStatBmpArray*)m_items[i])->m_current = gun->m_ammo[i].m_count != 0;
    gun->SelectAmmo(ammo);
    int cur = gun->m_curAmmo;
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
    CGun* gun = (CGun*)p;
    for (int i = 0; i < m_count; i++)
        m_items[i]->m_alpha = g_b5449a8_y9 ? 0.0f : 1.0f;
    if (!gun || g_b5449a8_y9)
        return;
    static sMaterial s_mat(0xfffffffe, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0);
    float frac;
    if (gun->m_184 != 0.0f)
        frac = 1.0f - gun->m_184 / gun->m_180;
    else
        frac = (float)gun->m_17c / gun->m_178;
    float x = m_x - m_size;
    float y = m_gap * s_fFive + m_y - 4.0f;
    cam->BeginDrawPrimitive(&s_mat, 4, false);
    cam->DrawBitmap(x + 2.0f, y - 2.0f, m_size, m_gap, -1.0f, 0.1f, 0.1f, 0.1f, 0.4f, 0.0f, 0.0f, 1.0f, 1.0f);
    cam->DrawBitmap(x, y, m_size, m_gap, -1.0f, 0.5f, 0.5f, 0.5f, 0.9f, 0.0f, 0.0f, 1.0f, 1.0f);
    cam->DrawBitmap(x, y, frac * m_size, m_gap, -1.0f, 0.9f, 0.9f, 0.9f, 0.9f, 0.0f, 0.0f, 1.0f, 1.0f);
    cam->EndDrawPrimitive();
    char buf[64];
    y = m_gap * 4.0f + m_y;
    sprintf(buf, "%d", gun->m_17c);
    ((CSightFont*)g_pMenuFonts->GetFont(11))->DrawText(cam, x, y, m_size, m_gap * 4.0f, buf, 4, 0xeeeeeeee,
                                                       1.0f, 1.0f, 0, 0, 0, 0);
    sprintf(buf, "%d", gun->m_ammo[gun->m_curAmmo].m_count);
    ((CSightFont*)g_pMenuFonts->GetFont(11))->DrawText(cam, x, y, m_size, m_gap * 4.0f, buf, 6, 0x777777ee,
                                                       1.0f, 1.0f, 0, 0, 0, 0);
}

// FUNCTION: SH3 0x0051ca10
//   = atexit destructor of the function-local static s_mat in CGunSight::Draw
