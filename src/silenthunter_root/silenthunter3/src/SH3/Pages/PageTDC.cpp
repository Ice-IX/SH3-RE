// PageTDC.cpp -- the "Page TDC" menu page (id 0x3b000000).
// TU name reconstructed; code 0x47f8b0-0x4804df, .rdata ..0x524e87.
// Part of sh3.exe.  The in-game torpedo fire panel: tube lamps and tube selection, the fire
// button, the salvo presets, the TDC lock and auto / manual speed indicator, and the check box
// per tube that switches the dials to the pattern settings of a programmable torpedo.  The
// dials themselves are g_pGuiDials (Menu/Gui/Dials.cpp, page id 0x3b000000); the TDC is
// CTDC (Mission/MisTDC.cpp).
#include "PagesG_ext.h"
#include "PageTDC.h"
#include "../../game/GameSim.h"        // CGameSim::m_simData
#include "../../game/UnitInstance.h"   // CUnitInstance (the player unit's sub-object)
#include "../../Stability/Stability.h"
// FUNCTION: SH3 0x0047f8b0
CPageTDC::CPageTDC(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x3b000000)
{
    for (int i = 0; i < 6; i++) {
        m_tubeSel[i] = 0;
        m_tubeLight[i] = 0;
        m_tubeCheck[i] = 0;
    }
    m_lock = 0;
    m_lockLight[2] = 0;
    m_lockLight[1] = 0;
    m_lockLight[0] = 0;
    m_auto = 0;
    m_modeItem[1] = 0;
    m_modeItem[0] = 0;
    m_mode = 0;
    for (int j = 1; j <= 8; j++)
        m_salvo[j][0] = 0;
}

// FUNCTION: SH3 0x0047f9a0
void CPageTDC::SaveScrollOrigin()
{
    for (int i = 0; i < 6; i++) {
        m_tubeLight[i] = (MenuStatBmpArray*)FindByID(0x3b010001 + i, 0, 0);
        m_tubeSel[i] = (MenuStatBmpArray*)FindByID(0x3b010011 + i, 0, 0);
        if (m_tubeSel[i])
            m_tubeSel[i]->m_focusable = 0;
        m_tubeCheck[i] = (MenuCheckBox*)FindByID(0x3b140001 + i, 0, 0);
        if (m_tubeCheck[i])
            m_tubeCheck[i]->m_state = 0;
    }
    m_lock = (MenuCheckBox*)FindByID(0x3b1b0001, 0, 0);
    m_lockLight[0] = (MenuStatBmpArray*)FindByID(0x3b0d0009, 0, 0);
    m_lockLight[1] = (MenuStatBmpArray*)FindByID(0x3b0f0009, 0, 0);
    m_lockLight[2] = (MenuStatBmpArray*)FindByID(0x3b100009, 0, 0);
    m_modeItem[0] = FindByID(0x3b020000, 0, 0);
    m_modeItem[1] = FindByID(0x3b030000, 0, 0);
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x0047faa0
void CPageTDC::Refresh()
{
    MenuPage::Refresh();
    Back();
}

// FUNCTION: SH3 0x0047fab0
void CPageTDC::Draw(void* cam)
{
    if (m_state == 1)
        MenuGroup::Draw(cam);
}

// Tube lamps per frame: 2 ready, 1 reloadable (torpedoes left for that end of the boat, bow
// or stern) or busy, 0 nothing; the selection frame copies the lamp of the selected tube.
// A tube holding a torpedo of class 0xb383d103 (CTDC::IsWireGuided; the class whose
// depth / spread the TDC can set) gets its check box, labelled by the torpedo kind (0x2f39ae76 or not).
// FUNCTION: SH3 0x0047fad0
void CPageTDC::UpdateTubes(float dt)
{
    CTDC* tdc = g_pSubWeapon->m_pTDC;
    int counts[2];
    counts[0] = 0;
    counts[1] = 0;
    tdc->CountTorpedoes(counts);
    for (int i = 0; i < tdc->GetTubeCount(); i++) {
        if (!m_tubeLight[i] || !m_tubeSel[i])
            continue;
        tdc->IsTubeSelected(i);
        int state;
        if (tdc->IsTubeReady(i))
            state = 2;
        else if (counts[tdc->IsSternTube(i)] || tdc->IsTubeBusy(i))
            state = 1;
        else
            state = 0;
        m_tubeLight[i]->m_current = state;
        m_tubeSel[i]->m_current = tdc->IsTubeSelected(i) ? m_tubeLight[i]->m_current : -1;
        if (!m_tubeCheck[i])
            continue;
        sRuntimeInstance* torp = (sRuntimeInstance*)tdc->GetTorpedo(i);
        if (torp && torp->IsKindOf(0xb383d103)) {
            m_tubeCheck[i]->m_state = 1;
            m_tubeCheck[i]->MenuText::SetTextID(torp->IsKindOf(0x2f39ae76) ? 0xa5a : 0xa5b);
            if (m_tubeCheck[i]->m_checked && !tdc->IsTubeSelected(i)) {
                m_tubeCheck[i]->m_checked = false;
                m_mode = 0;
            }
        } else {
            if (m_tubeCheck[i]->m_state == 1) {
                m_tubeCheck[i]->m_checked = false;
                m_mode = 0;
            }
            m_tubeCheck[i]->m_state = 0;
        }
    }
}

// Button 0x3b130001 fires (command 0xcb, CMD_Fire_torpedo, after PostEvent(1000, 8, 1)); tube buttons
// 0x3b010001..6 select a tube, but only with manual speed (m_auto 0).
// FUNCTION: SH3 0x0047fc60
bool CPageTDC::OnTubeButton(unsigned int id)
{
    if (id != 0x3b130001) {
        if (id >= 0x3b010001 && id < 0x3b010007 && !m_auto) {
            PostEvent(1000, 5, 1);
            g_pSubWeapon->m_pTDC->SelectTube(id - 0x3b010001, false);
            return true;
        }
        return false;
    }
    PostEvent(1000, 8, 1);
    SH3Commands::PostCommand(0xcb, 0, 0, 0);
    return true;
}

// The eight salvo presets: section [Salvo] of the player boat's platform file "<name>.cfg",
// keys "1".."8", each a list of tube numbers; becomes a tube bit mask for the TDC
// (SetTubeData) and a caption of tube names (max 31 characters) on controls 0x3b1d0001.. .
// FUNCTION: SH3 0x0047fce0
void CPageTDC::LoadSalvos()
{
    if (!g_pGame || !g_pGame->m_sim || !g_pGame->m_sim->m_player)
        return;
    sRuntimeInstance* sub = g_pGame->m_sim->m_player->subObjects->FindByID(0xa667529f, 0x7c5c6cff, 0);
    if (!sub || !((CUnitInstance*)sub)->m_unit)
        return;
    CSimData* lib = g_pGame->m_sim->m_simData;
    if (!lib)
        return;
    CPlatform* plat = lib->m_platforms.FindPlatform(((CUnitInstance*)sub)->m_unit);
    if (plat) {
        char path[0x200] = "";
        char key[16] = "";
        char* list = 0;
        sprintf(path, "%s.cfg", plat->m_szFile);
        CIniFile ini(path, false);
        for (int i = 1; i <= 8; i++) {
            m_salvo[i - 1][0] = 0;
            MenuItem* item = FindByID(0x3b1d0000 + i, 0, 0);
            if (item)
                item->SetText(m_salvo[i - 1]);
            int tubes = 0;
            sprintf(key, "%d", i);
            list = ini.GetPrivateProfileStringPtr("Salvo", key, "");
            while (list) {
                int tube = 0;
                list = ParseIntList(&list, &tube);
                if (!tube)
                    break;
                // A3-G1-07 (4) removed: any tube number is 1.4b's (shl masks the count, 0x47fe86; GetTorpedoName is a switch)
                tubes |= 1 << (tube - 1);
                int len = strlen(m_salvo[i - 1]);
                if (len + strlen(GetTorpedoName(tube)) + 1 < 0x1f)
                    sprintf(m_salvo[i - 1] + strlen(m_salvo[i - 1]), "%s, ", GetTorpedoName(tube));
            }
            if (!StabOn() || strlen(m_salvo[i - 1]) >= 2)   // A3-G1-07 (A): an empty caption (a missing key: II and VII boats) wrote at index -2
            m_salvo[i - 1][strlen(m_salvo[i - 1]) - 2] = 0;
            g_pSubWeapon->m_pTDC->SetTubeData(i, tubes);
        }
    }
}

// Shown: resets the dials, hides the controls of group 0x3b180000 for tubes the boat does not
// have (the low id nibble is the tube number), and reads the TDC's speed mode.
// FUNCTION: SH3 0x0047ff90
void CPageTDC::ResetAlpha()
{
    MenuPage::ResetAlpha();
    Show(true, 0.0f, true);
    g_pGuiDials->Reset(0x3b000000);
    MenuItem* group = FindByID(0x3b180000, 0, 0);
    int n = g_pSubWeapon->GetTubeCount();
    if (group)
        for (MenuItem* it = group->m_children; it; it = (MenuItem*)it->next)
            it->m_state = (int)(it->ID[0] & 0xf) <= n;
    m_auto = !g_pSubWeapon->m_pTDC->IsManualSpeed();
}

// FUNCTION: SH3 0x00480020
void CPageTDC::OnOpen()
{
    m_mode = 0;
    int n = g_pSubWeapon->GetTubeCount();
    for (int i = 0; i < 6; i++) {
        int on = i < n;
        if (m_tubeLight[i])
            m_tubeLight[i]->m_state = on;
        if (m_tubeSel[i])
            m_tubeSel[i]->m_state = on;
        if (m_tubeCheck[i]) {
            m_tubeCheck[i]->m_state = 0;
            m_tubeCheck[i]->m_checked = false;
        }
    }
    LoadSalvos();
    MenuPage::OnOpen();
}

// Follows the TDC: auto / manual speed light and the two control groups that go with it, the
// lock check box and its three lamps, and which of the two dial groups m_modeItem shows
// (m_mode 1: the pattern settings of a checked tube).
// FUNCTION: SH3 0x00480140
void CPageTDC::UpdateMode(float dt)
{
    STAB_RET(!g_pSubWeapon || !g_pSubWeapon->m_pTDC)   // GA-15; A2-EXE-15: before the first dereference (was below the speed light block)
    if ((m_auto == 1) != g_pSubWeapon->m_pTDC->IsManualSpeed()) {
        m_auto = 1 - m_auto;
        MenuStatBmpArray* light = (MenuStatBmpArray*)FindByID(0x3b170009, this, true);
        if (light)
            light->m_current = m_auto;
        MenuItem* a = FindByID(0x3b160000, this, true);
        MenuItem* b = FindByID(0x3b1c0000, this, true);
        if (a && b) {
            if (m_auto) {
                a->m_state = 0;
                b->m_state = 1;
            } else {
                a->m_state = 1;
                b->m_state = 0;
            }
        }
    }
    STAB_DO(if (m_lock) m_lock->m_checked = g_pSubWeapon->m_pTDC->IsLocked()) STAB_ORIG(m_lock->m_checked = g_pSubWeapon->m_pTDC->IsLocked())   // GA-15
    int unlocked = !g_pSubWeapon->m_pTDC->IsLocked();
    STAB_DO(if (m_lockLight[0]) m_lockLight[0]->m_current = unlocked) STAB_ORIG(m_lockLight[0]->m_current = unlocked)   // GA-15
    STAB_DO(if (m_lockLight[1]) m_lockLight[1]->m_current = unlocked) STAB_ORIG(m_lockLight[1]->m_current = unlocked)
    STAB_DO(if (m_lockLight[2]) m_lockLight[2]->m_current = unlocked) STAB_ORIG(m_lockLight[2]->m_current = unlocked)
    STAB_DO(if (m_modeItem[m_mode]) m_modeItem[m_mode]->m_state = 1) STAB_ORIG(m_modeItem[m_mode]->m_state = 1)
    STAB_DO(if (m_modeItem[1 - m_mode]) m_modeItem[1 - m_mode]->m_state = 0) STAB_ORIG(m_modeItem[1 - m_mode]->m_state = 0)
}

// Check boxes: the lock box toggles the TDC lock (SetLock(2)); a tube box unchecks the others,
// sets m_mode, leaves manual mode and selects that tube.
// FUNCTION: SH3 0x00480280
bool CPageTDC::OnTubeCheck(unsigned int id)
{
    if (id != 0x3b1b0001) {
        if (id < 0x3b140001 || id >= 0x3b140007)
            return false;
        int tube = id - 0x3b140001;
        for (int i = 0; i < 6; i++) {
            MenuCheckBox* c = m_tubeCheck[i];
            if (c && c->m_state) {
                if (tube != i)
                    c->m_checked = false;
                else
                    m_mode = c->m_checked != false;
            }
        }
        if (g_pSubWeapon->m_pTDC->IsManualSpeed())
            g_pSubWeapon->m_pTDC->SetManualMode(false);
        if (!g_pSubWeapon->m_pTDC->IsTubeSelected(tube))
            g_pSubWeapon->m_pTDC->SelectTube(tube, false);
        return true;
    }
    g_pSubWeapon->m_pTDC->SetLock(2);
    return true;
}

// FUNCTION: SH3 0x00480420
void CPageTDC::Action(float dt)
{
    if (m_state == 1) {
        MenuPage::Action(dt);
        UpdateTubes(dt);
        g_pGuiDials->Update(dt, 0x3b000000, !IsTimeStopped());
        UpdateMode(dt);
    }
}

// FUNCTION: SH3 0x00480470
int CPageTDC::Message(int msg, unsigned int a, unsigned int b)
{
    switch (msg) {
    case BUTTON_PRESSED:
        if (g_MenuFocus_p3 && OnTubeButton(a))
            return 0;
        break;
    case BUTTON_CHECKED:
        if (g_MenuFocus_p3 && OnTubeCheck(a))
            return 0;
        break;
    }
    return MenuGroup::Message(msg, a, b);
}

// FUNCTION: SH3 0x0047ff50 CPageTDC::`scalar deleting destructor'
