// PageUZO.cpp -- the "Page UZO" menu page (id 0x28000000): the surface target bearing
// sight; its overlay fades out as the view gets wet.
// TU name reconstructed; code 0x475580-0x475870, .rdata 0x524488-0x52453c (vtables only).
// Part of sh3.exe.  A periscope page without the raise / lower handle (m_keys deleted); the
// view's m_tickScale is set to 7.0 (meaning not identified; a zoom or field-of-view value of the
// shared periscope view).  The overlay's alpha is (1 - wetness) times its designed alpha,
// clamped to 0..1, with the wetness read from the selected UZO object's data (+0xdac; 1.0
// when there is none).  Like the binoculars it sweeps message 0xb858fe17 on open / close.
#include "PagesF_ext.h"
#include "PeriscopePage.h"
#include "../../Stability/Stability.h"
class CPageUZO : public CPeriscopePage {
public:
    CPageUZO(MenuItem* parent, const char* name);
    virtual void Action(float dt);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();

    MenuItem* m_overlay;            // +0x11c  0x28ff0000
    float m_alpha0;                 // +0x120  the overlay's full alpha
    float m_wet;                    // +0x124  last wetness (0..1)
    float* m_wetness;               // +0x128
};

// FUNCTION: SH3 0x00475580
void CPageUZO::SaveScrollOrigin()
{
    m_overlay = FindByID(0x28ff0000, 0, true);
    if (m_overlay) {
        for (MenuItem* c = m_overlay->m_children; c; c = (MenuItem*)c->next) {
            m_alpha0 = m_alpha0 > c->m_tint[3] ? m_alpha0 : c->m_tint[3];
            c->m_tint[3] = (1.0f - m_wet) * m_alpha0;
        }
    }
    CPeriscopePage::SaveScrollOrigin();
}

// FUNCTION: SH3 0x004755f0
void CPageUZO::ResetAlpha()
{
    CPeriscopePage::ResetAlpha();
    ISelection* sel = STAB_SEL(g_pSubWeapon ? (ISelection*)g_pSubWeapon->GetSelectionB() : 0, (ISelection*)g_pSubWeapon->GetSelectionB());   // GB-17
    m_wetness = sel && sel->GetData() ? &((_SimMan*)sel->GetData())->m_fLight : 0;   // x64: was GetData() + 0xdac, _SimMan::m_fLight's x86 offset (x64 +0x1B58; X64_VIEW_STRUCTS.tsv)
    CMessageFinder finder(0xb858fe17, 1, 0);
    utl::FullHSweep::Sweep(g_pGame->m_sim->m_player, &finder, 0, 0x11);
}

// FUNCTION: SH3 0x004756a0
void CPageUZO::Refresh()
{
    CPeriscopePage::Refresh();
    CMessageFinder finder(0xb858fe17, 0, 0);
    utl::FullHSweep::Sweep(g_pGame->m_sim->m_player, &finder, 0, 0x11);
}

// FUNCTION: SH3 0x00475700
void CPageUZO::Action(float dt)
{
    if (m_state != 1)
        return;
    float wet; STAB_DO(ISelection* sel = g_pSubWeapon ? (ISelection*)g_pSubWeapon->GetSelectionB() : 0; m_wetness = sel && sel->GetData() ? &((_SimMan*)sel->GetData())->m_fLight : 0) wet = m_wetness ? *m_wetness : 1.0f;   // GB-17: the selection re-read every frame before the read (the cached object may be gone)
    if (wet != m_wet) {
        m_wet = wet;
        float alpha = __max(0.0f, __min(1.0f, 1.0f - wet)) * m_alpha0;
        if (m_overlay) {
            for (MenuItem* c = m_overlay->m_children; c; c = (MenuItem*)c->next)
                c->m_tint[3] = alpha;
        }
    }
    CPeriscopePage::Action(dt);
}

// FUNCTION: SH3 0x004757d0
CPageUZO::CPageUZO(MenuItem* parent, const char* name)
    : CPeriscopePage(parent, name, 0x28000000)
{
    delete m_keys;
    m_keys = 0;
    if (m_view)
        m_view->m_tickScale = 7.0f;
    m_overlay = 0;
    m_alpha0 = 0;
    m_wet = 0;
    m_wetness = 0;
}

// Scalar deleting destructor of the implicit destructor; ICF-folded with the attack and
// obs periscope pages' copies:
// FUNCTION: SH3 0x00475850 CPageUZO::`scalar deleting destructor'
ENG_X64(MenuItem* CPageUZO_New(MenuItem* parent, const char* name) { return new(__FILE__, __LINE__) CPageUZO(parent, name); })   // D11: the x64 factory (MenuPages.h)
