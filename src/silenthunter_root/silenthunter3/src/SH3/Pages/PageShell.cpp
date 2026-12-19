// PageShell.cpp -- the "Page shell" menu page (id 0x01000000): deck gun and flak ammunition.
// TU name reconstructed (no __FILE__ of its own).  Code 0x4107c0-0x41288f, .rdata
// 0x51fa70-0x51fb1b; see TU_MAP_409430-41fe00.md.
// Work in progress: functions not annotated below are not reconstructed yet.
// Part of sh3.exe.  The in-game ammunition store of the deck gun and the flak guns: one stock
// button per mount (the gun installed there) and one icon per box of shells left, per gun and
// ammunition kind (AP, HE, AA, SS).  At patrol start InitGuns fills each gun of the simulation's
// deck-gun room (sub-object 0x2e7a6593) with the per-gun allowance of [AMMO_TYPE%d].  Mount
// index of a gun = the value of its model's shell controller (FindShellValue): 0 the deck gun
// (M01), 1 / 2 the A01 / A02 mounts, 3..5 the S01..S03 mounts (career m_guns[mount]).
#include <stdio.h>
#include "PageShell.h"
#include "../Game.h"
#include "PageTorpedo_ext.h"
#include "../../Stability/Stability.h"
#include "../../sh3commands/StabFmt.h"   // UI-12: the localised formats below are checked
#include "../../SH3Controllers/ShellManager.h"   // CShellUserData (the gun model's GunPos)
#include "../../Sim/Submarine.h"   // unit_Submarine / unit_Ship: the player's boat and its guns
#include "../../Sim/Cannon.h"      // wpn_Cannon (m_AmmoStore: the ammo_storage, rounds in m_nRounds)
// The gun position (CShellUserData::m_nGunPos) of the first shell user data controller in a model tree, -1 if none.

// FUNCTION: SH3 0x004107c0
inline int FindShellValue(sObject* obj)
{
    if (!obj)
        return -1;
    for (sRuntimeInstance* s = obj->subObjects; s; s = (sRuntimeInstance*)s->next)
        if (((sRefTarget*)s)->IsKindOf(SHELLUSERDATA_CLASSID))
            return ((CShellUserData*)s)->m_nGunPos;
    for (sObject* c = obj->child; c; c = c->sibling) {
        int v = FindShellValue(c);
        if (v != -1)
            return v;
    }
    return -1;
}

// FUNCTION: SH3 0x00410820
CPageShell::CPageShell(MenuItem* parent, const char* name) : MenuPage(parent, name, 0x1000000)
{
}

// FUNCTION: SH3 0x00410860
void CPageShell::SaveScrollOrigin()
{
    int i;
    m_pTorpedoButton = FindByID(0x1000003, 0, false);
    m_pBoatImage = (MenuStatBmpArray*)FindByID(0x1000002, 0, false);
    for (i = 0; i < 7; i++) {
        m_pTowerAndGuns[i] = FindByID(0x1000005 + i, 0, false);
        m_pTowerAndGuns[i]->m_state = 0;
    }
    m_pInfoText = FindByID(0x1010003, 0, false);
    if (m_pInfoText)
        m_pInfoText->m_state = 0;
    m_pInfoPicture = (MenuStatBmpArray*)FindByID(0x1010002, 0, false);
    if (m_pInfoPicture)
        m_pInfoPicture->m_state = 0;
    m_pInfoBack = FindByID(0x1010001, 0, false);
    if (m_pInfoBack)
        m_pInfoBack->m_state = 0;
    m_pSelFrame = FindByID(0x1000004, 0, false);
    if (m_pSelFrame)
        m_pSelFrame->m_state = 0;
    for (i = 0; i < 16; i++)
        m_pShellIcons[i] = (MenuStatBmpArray*)FindByID(0x1020001 + i, 0, false);
    for (i = 0; i < 4; i++) {
        m_pStockButtons[i] = (MenuStatBmpArray*)FindByID(0x1030001 + i, 0, false);
        m_pStockBacks[i] = FindByID(0x1030005 + i, 0, false);
    }
    m_pBoat = 0;
}

// FUNCTION: SH3 0x004109a0
void CPageShell::ResetAlpha()
{
    MenuPage::ResetAlpha();
    Show(true, 0, true);
    if (g_pGame) {
        CPageLayout* page = (CPageLayout*)g_pGame->m_children->sRuntimeInstance::FindByID(0x3f000000, 0, 0);
        if (page && page->IsActive())
            page->m_pOpenCrewMenu = this;
    }
}

// Same as CPageTorpedo::LoadLayout (0x40bba0).
// FUNCTION: SH3 0x004109f0
void CPageShell::LoadLayout()
{
    CIniFile ini;
    CIniFile* cfg = &ini;
    char key[12];
    char section[11];
    char file[100];
    char buf[256];
    float pos[4];
    float uv[4];
    float x, y, bx, by;
    sprintf(file, "data/menu/cfg/game/conning_barracks_%d.cfg", g_pGame->m_sim->m_gameInfo->m_coningTower);
    cfg->CreateIniData(file);
    sprintf(section, "CT");
    sprintf(key, "Pos");
    char* str = cfg->GetPrivateProfileStringPtr(section, key, "");
    sscanf(str, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
    CPageBarracks* barracks =
        g_pGame ? (CPageBarracks*)g_pGame->m_children->sRuntimeInstance::FindByID(0x67000000, 0, 0) : 0;
    m_pBoatImage->GetAbsPos(&x, &y);
    barracks->m_pBoatPicture->GetAbsPos(&bx, &by);
    pos[0] = (pos[0] - bx) * 0.7f + x;
    pos[1] = (pos[1] - by) * 0.7f + y;
    pos[2] = pos[2] * 0.7f;
    pos[3] = pos[3] * 0.7f;
    m_pTowerAndGuns[0]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
    m_pTowerAndGuns[0]->Free();
    m_pTowerAndGuns[0]->Alloc(1);
    for (int m = 0; m < 1; m++) {
        sprintf(key, "Mat %d", m);
        cfg->GetPrivateProfileString(section, key, "", buf, 0xff);
        sprintf(key, "Crop %d", m);
        str = cfg->GetPrivateProfileStringPtr(section, key, "");
        if (*str == 0) {
            uv[0] = 0;
            uv[1] = 0;
            uv[2] = 1.0f;
            uv[3] = 1.0f;
        } else {
            sscanf(str, "%g,%g,%g,%g", &uv[0], &uv[1], &uv[2], &uv[3]);
        }
        m_pTowerAndGuns[0]->SetBitmap(m, buf, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
    }
    m_pTowerAndGuns[0]->m_state = 1;
    for (int s = 1; s < 7; s++)   // the gun slots stay hidden until the loop below finds them
        m_pTowerAndGuns[s]->m_state = 0;
    char names[7][5] = { "", "M01", "A01", "A02", "S01", "S02", "S03" };
    for (int k = 0; k < 6; k++) {
        sprintf(section, names[k + 1]);
        sprintf(key, "Nb");
        int n = cfg->GetPrivateProfileInt(section, key, -1);
        for (int j = 0; j < n; j++) {
            sprintf(key, "GunIdx%d", j);
            if (!cfg->EntryExists(section, key))
                continue;
            if (cfg->GetPrivateProfileInt(section, key, -1) != g_pGame->m_sim->m_gameInfo->m_guns[k + 1])
                continue;
            float gpos[4];
            float guv[4];
            sprintf(key, "Pos%d", j);
            str = cfg->GetPrivateProfileStringPtr(section, key, "");
            sscanf(str, "%g,%g,%g,%g", &gpos[0], &gpos[1], &gpos[2], &gpos[3]);
            gpos[0] = (gpos[0] - bx) * 0.7f + x;
            gpos[1] = (gpos[1] - by) * 0.7f + y;
            gpos[2] = gpos[2] * 0.7f;
            gpos[3] = gpos[3] * 0.7f;
            m_pTowerAndGuns[k + 1]->MoveTo(gpos[0], gpos[1], gpos[2], gpos[3], 0);
            m_pTowerAndGuns[k + 1]->Free();
            m_pTowerAndGuns[k + 1]->Alloc(1);
            for (int m = 0; m < 1; m++) {
                sprintf(key, "Mat%d %d", j, m);
                cfg->GetPrivateProfileString(section, key, "", buf, 0xff);
                sprintf(key, "Crop%d %d", j, m);
                str = cfg->GetPrivateProfileStringPtr(section, key, "");
                if (*str == 0) {
                    guv[0] = 0;
                    guv[1] = 0;
                    guv[2] = 1.0f;
                    guv[3] = 1.0f;
                } else {
                    sscanf(str, "%g,%g,%g,%g", &guv[0], &guv[1], &guv[2], &guv[3]);
                }
                m_pTowerAndGuns[k + 1]->SetBitmap(m, buf, 1, 5, 0xfffffffe, guv[0], guv[1], guv[2], guv[3]);
            }
            m_pTowerAndGuns[k + 1]->m_state = 1;
        }
    }
}

// Opened: finds the boat's ammunition configuration, hides the icons beyond the boat's
// ShellSlots count, clears the stocks and sets the box size per gun id from MaxAmmoPerSlot
// (gun 0: [0], gun 1: [1], guns 2..4: [2], guns 5..10: [3]).
// FUNCTION: SH3 0x00411030
void CPageShell::OnOpen()
{
    int i, j;
    m_pBoat = 0;
    int flag = g_subVersion;
    int mode = g_CampaignMode;
    for (i = 0; i < 11; i++)
        if (g_subAmmoCfg[i].m_type == mode && g_subAmmoCfg[i].m_version == flag)
            break;
    m_roomCfgIdx = i;
    for (i = g_shellSlots[m_roomCfgIdx]; i < 16; i++)
        m_pShellIcons[i]->m_state = 0;
    for (i = 0; i < 16; i++)
        m_iconSlots[i].m_type = -1;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            m_stocks[i].m_count[j] = 0;
    int max[11] = { g_maxAmmoPerSlot[0], g_maxAmmoPerSlot[1], g_maxAmmoPerSlot[2], g_maxAmmoPerSlot[2], g_maxAmmoPerSlot[2], g_maxAmmoPerSlot[3],
                    g_maxAmmoPerSlot[3], g_maxAmmoPerSlot[3], g_maxAmmoPerSlot[3], g_maxAmmoPerSlot[3], g_maxAmmoPerSlot[3] };
    for (i = 0; i < 11; i++) {
        for (j = 0; j < 4; j++) {
            m_gunTotals[i].m_count[j] = 0;
            m_gunTotals[i].m_max = max[i];
        }
    }
    m_infoText[0] = 0;
    m_pInfoText->m_text = m_infoText;
    m_pBoatImage->m_current = g_CampaignMode;
    LoadLayout();
    MenuPage::OnOpen();
}

// The deck-gun room is the player's boat (unit_Ship, SUBMARINE_CLASSID): its guns are the wpn_Cannon of
// m_pWeapons (the gun model: sController::target; the rounds per kind AP, HE, AA, SS: m_AmmoStore[k].m_nRounds).
#define SHELL_AMMO(t) (g_pGame->m_sim->m_gameInfo->m_ammoTypes[t])     // [AMMO_TYPE%d] (CGameInfo +0x1ff910)

// FUNCTION: SH3 0x00411190
// Binds the deck-gun room and fills the ammunition of each installed gun from [AMMO_TYPE%d]
// (the shell type of the gun model picks the equipment category; the gun's dummy name its id).
// Called through Game.cpp 0x402ad0.
// A gun only gets ammunition when the career has that gun id on its mount: deck guns 0 / 1:
// AP, HE and SS; guns 6..10 on mounts 1 / 2: AP only (gun 10 gets half the allowance on the
// boat of g_subAmmoCfg entry 8); guns 2..5 on mounts 3..5: AP and AA.
void CPageShell::InitGuns()
{
    unit_Ship* room = (unit_Ship*)g_pGame->m_sim->m_player->FindSubObjectByID(0, SUBMARINE_CLASSID, 0);
    m_pBoat = room;
    if (!room)
        return;
    for (SSimAutoList* node = room->m_pWeapons; node; node = (SSimAutoList*)node->next) {
        wpn_Cannon* gun = (wpn_Cannon*)node->m_pCtl;
        int id = -1;
        int type = FindShellValue(((sObject*)gun->target));
        for (int j = 0; j < g_pGame->m_sim->m_gameInfo->m_gunCfg[type + 1].m_nbGuns; j++)
            if (!stricmp(g_pGame->m_sim->m_gameInfo->m_gunCfg[type + 1].m_dummy[j], ((sObject*)gun->target)->name))
                id = g_pGame->m_sim->m_gameInfo->m_gunCfg[type + 1].m_idx[j];
        gun->m_AmmoStore[0].m_nRounds = 0;
        gun->m_AmmoStore[2].m_nRounds = 0;
        gun->m_AmmoStore[1].m_nRounds = 0;
        gun->m_AmmoStore[3].m_nRounds = 0;
        switch (type) {
        case 0:
            switch (id) {
            case 0:
                if (g_pGame->m_sim->m_gameInfo->m_guns[1] == 0) {
                    gun->m_AmmoStore[0].m_nRounds = SHELL_AMMO(0).m_ap;
                    gun->m_AmmoStore[1].m_nRounds = SHELL_AMMO(0).m_he;
                    gun->m_AmmoStore[3].m_nRounds = SHELL_AMMO(0).m_ss;
                }
                break;
            case 1:
                if (g_pGame->m_sim->m_gameInfo->m_guns[1] == 1) {
                    gun->m_AmmoStore[0].m_nRounds = SHELL_AMMO(1).m_ap;
                    gun->m_AmmoStore[1].m_nRounds = SHELL_AMMO(1).m_he;
                    gun->m_AmmoStore[3].m_nRounds = SHELL_AMMO(1).m_ss;
                }
                break;
            }
            break;
        case 1:
            switch (id) {
            case 6:
                if (g_pGame->m_sim->m_gameInfo->m_guns[2] == 6)
                    gun->m_AmmoStore[0].m_nRounds = SHELL_AMMO(6).m_ap;
                break;
            case 7:
                if (g_pGame->m_sim->m_gameInfo->m_guns[2] == 7)
                    gun->m_AmmoStore[0].m_nRounds = SHELL_AMMO(7).m_ap;
                break;
            case 8:
                if (g_pGame->m_sim->m_gameInfo->m_guns[2] == 8)
                    gun->m_AmmoStore[0].m_nRounds = SHELL_AMMO(8).m_ap;
                break;
            case 9:
                if (g_pGame->m_sim->m_gameInfo->m_guns[2] == 9)
                    gun->m_AmmoStore[0].m_nRounds = SHELL_AMMO(9).m_ap;
                break;
            case 10:
                if (g_pGame->m_sim->m_gameInfo->m_guns[2] == 10) {
                    gun->m_AmmoStore[0].m_nRounds = g_subAmmoCfg[8].m_type == g_CampaignMode
                                && g_subAmmoCfg[8].m_version == g_subVersion
                                ? SHELL_AMMO(10).m_ap / 2
                                : SHELL_AMMO(10).m_ap;
                }
                break;
            }
            break;
        case 2:
            switch (id) {
            case 6:
                if (g_pGame->m_sim->m_gameInfo->m_guns[3] == 6)
                    gun->m_AmmoStore[0].m_nRounds = SHELL_AMMO(6).m_ap;
                break;
            case 7:
                if (g_pGame->m_sim->m_gameInfo->m_guns[3] == 7)
                    gun->m_AmmoStore[0].m_nRounds = SHELL_AMMO(7).m_ap;
                break;
            case 8:
                if (g_pGame->m_sim->m_gameInfo->m_guns[3] == 8)
                    gun->m_AmmoStore[0].m_nRounds = SHELL_AMMO(8).m_ap;
                break;
            case 9:
                if (g_pGame->m_sim->m_gameInfo->m_guns[3] == 9)
                    gun->m_AmmoStore[0].m_nRounds = SHELL_AMMO(9).m_ap;
                break;
            case 10:
                if (g_pGame->m_sim->m_gameInfo->m_guns[3] == 10) {
                    gun->m_AmmoStore[0].m_nRounds = g_subAmmoCfg[8].m_type == g_CampaignMode
                                && g_subAmmoCfg[8].m_version == g_subVersion
                                ? SHELL_AMMO(10).m_ap / 2
                                : SHELL_AMMO(10).m_ap;
                }
                break;
            }
            break;
        case 3:
            switch (id) {
            case 2:
                if (g_pGame->m_sim->m_gameInfo->m_guns[4] == 2) {
                    gun->m_AmmoStore[0].m_nRounds = SHELL_AMMO(2).m_ap;
                    gun->m_AmmoStore[2].m_nRounds = SHELL_AMMO(2).m_aa;
                }
                break;
            case 3:
                if (g_pGame->m_sim->m_gameInfo->m_guns[4] == 3) {
                    gun->m_AmmoStore[0].m_nRounds = SHELL_AMMO(3).m_ap;
                    gun->m_AmmoStore[2].m_nRounds = SHELL_AMMO(3).m_aa;
                }
                break;
            case 4:
                if (g_pGame->m_sim->m_gameInfo->m_guns[4] == 4) {
                    gun->m_AmmoStore[0].m_nRounds = SHELL_AMMO(4).m_ap;
                    gun->m_AmmoStore[2].m_nRounds = SHELL_AMMO(4).m_aa;
                }
                break;
            case 5:
                if (g_pGame->m_sim->m_gameInfo->m_guns[4] == 5) {
                    gun->m_AmmoStore[0].m_nRounds = SHELL_AMMO(5).m_ap;
                    gun->m_AmmoStore[2].m_nRounds = SHELL_AMMO(5).m_aa;
                }
                break;
            }
            break;
        case 4:
            switch (id) {
            case 2:
                if (g_pGame->m_sim->m_gameInfo->m_guns[5] == 2) {
                    gun->m_AmmoStore[0].m_nRounds = SHELL_AMMO(2).m_ap;
                    gun->m_AmmoStore[2].m_nRounds = SHELL_AMMO(2).m_aa;
                }
                break;
            case 3:
                if (g_pGame->m_sim->m_gameInfo->m_guns[5] == 3) {
                    gun->m_AmmoStore[0].m_nRounds = SHELL_AMMO(3).m_ap;
                    gun->m_AmmoStore[2].m_nRounds = SHELL_AMMO(3).m_aa;
                }
                break;
            case 4:
                if (g_pGame->m_sim->m_gameInfo->m_guns[5] == 4) {
                    gun->m_AmmoStore[0].m_nRounds = SHELL_AMMO(4).m_ap;
                    gun->m_AmmoStore[2].m_nRounds = SHELL_AMMO(4).m_aa;
                }
                break;
            case 5:
                if (g_pGame->m_sim->m_gameInfo->m_guns[5] == 5) {
                    gun->m_AmmoStore[0].m_nRounds = SHELL_AMMO(5).m_ap;
                    gun->m_AmmoStore[2].m_nRounds = SHELL_AMMO(5).m_aa;
                }
                break;
            }
            break;
        case 5:
            switch (id) {
            case 2:
                if (g_pGame->m_sim->m_gameInfo->m_guns[6] == 2) {
                    gun->m_AmmoStore[0].m_nRounds = SHELL_AMMO(2).m_ap;
                    gun->m_AmmoStore[2].m_nRounds = SHELL_AMMO(2).m_aa;
                }
                break;
            case 3:
                if (g_pGame->m_sim->m_gameInfo->m_guns[6] == 3) {
                    gun->m_AmmoStore[0].m_nRounds = SHELL_AMMO(3).m_ap;
                    gun->m_AmmoStore[2].m_nRounds = SHELL_AMMO(3).m_aa;
                }
                break;
            case 4:
                if (g_pGame->m_sim->m_gameInfo->m_guns[6] == 4) {
                    gun->m_AmmoStore[0].m_nRounds = SHELL_AMMO(4).m_ap;
                    gun->m_AmmoStore[2].m_nRounds = SHELL_AMMO(4).m_aa;
                }
                break;
            case 5:
                if (g_pGame->m_sim->m_gameInfo->m_guns[6] == 5) {
                    gun->m_AmmoStore[0].m_nRounds = SHELL_AMMO(5).m_ap;
                    gun->m_AmmoStore[2].m_nRounds = SHELL_AMMO(5).m_aa;
                }
                break;
            }
            break;
        }
    }
}

// FUNCTION: SH3 0x004118d0
void CPageShell::HideInfo()
{
    m_pInfoText->m_state = 0;
    m_pInfoPicture->m_state = 0;
    m_pInfoBack->m_state = 0;
    m_pSelFrame->m_state = 0;
}

// FUNCTION: SH3 0x00411910 CPageShell::`scalar deleting destructor'

// FUNCTION: SH3 0x00411950
void CPageShell::Refresh()
{
    MenuPage::Refresh();
    m_pInfoText->m_state = 0;
    m_pInfoPicture->m_state = 0;
    m_pInfoBack->m_state = 0;
    m_pSelFrame->m_state = 0;
    Show(false, 0, true);
    Back();
}

// FUNCTION: SH3 0x004119a0
// Rebuilds the page from the deck-gun room: the ammunition stock of each mounted gun (m_stocks per
// mount type 0..5, +0x310 for the last stock button is m_stocks[6].m_type), the totals per shell type
// (m_gunTotals) and the shell icons (m_pShellIcons/m_iconSlots: one icon per full or partial box of m_max shells).
// Icon count = ceil(shells / box size) per gun id and ammo kind, up to the boat's ShellSlots;
// the icon picture is the gun group (0 deck gun 0, 1 deck gun 1, 2 guns 2..4, 3 guns 5..10).
// The stock buttons m_pStockButtons show the gun of mounts 0..3, falling back to mounts 4 / 5 for
// buttons 1 / 2 (frame offsets -6 / -2 map gun ids to the button pictures).
void CPageShell::Action(float dt)
{
    int i, j;
    if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
        if (!m_pBoat) {
            m_pBoat = (unit_Ship*)g_pGame->m_sim->m_player->FindSubObjectByID(0, SUBMARINE_CLASSID, 0);
            if (!m_pBoat)
                return;
        }
        if (m_state != 1)
            return;
        int slot = 0;
        for (i = 0; i < 11; i++)
            for (j = 0; j < 4; j++)
                m_gunTotals[i].m_count[j] = 0;
        for (i = 0; i < 16; i++)
            m_iconSlots[i].m_type = -1;
        for (i = 0; i < STAB_SEL(6, 4); i++)   // SH3B-39: mounts 4 and 5 reset too (they kept an earlier boat's or uninitialised types)
            m_stocks[i].m_type = -1;
        for (i = 0; i < g_shellSlots[m_roomCfgIdx]; i++) {
            if (m_pShellIcons[i]->m_state == 0) {
                float x, y;
                m_pShellIcons[i]->GetAbsPos(&x, &y);
                if (m_pSelFrame->m_state == 1 && x == m_pSelFrame->m_x + 2.0f && y == m_pSelFrame->m_y - 2.0f) {
                    m_pInfoText->m_state = 0;
                    m_pInfoPicture->m_state = 0;
                    m_pInfoBack->m_state = 0;
                    m_pSelFrame->m_state = 0;
                }
            }
            m_pShellIcons[i]->m_state = 0;
        }
        for (i = 0; i < 4; i++) {
            m_pStockButtons[i]->m_state = 0;
            m_pStockBacks[i]->m_state = 0;
        }
        for (SSimAutoList* node = m_pBoat->m_pWeapons; node; node = (SSimAutoList*)node->next) {
            wpn_Cannon* gun = (wpn_Cannon*)node->m_pCtl;
            int id = -1;
            int type = FindShellValue(((sObject*)gun->target));
            for (j = 0; j < g_pGame->m_sim->m_gameInfo->m_gunCfg[type + 1].m_nbGuns; j++)
                if (!stricmp(g_pGame->m_sim->m_gameInfo->m_gunCfg[type + 1].m_dummy[j], ((sObject*)gun->target)->name))
                    id = g_pGame->m_sim->m_gameInfo->m_gunCfg[type + 1].m_idx[j];
            switch (type) {
            case 0:
                m_stocks[0].m_type = id;
                for (j = 0; j < 4; j++) {     // a loop (unrolled by cl): the indexed store makes cl reload m_type
                    m_stocks[0].m_count[j] = gun->m_AmmoStore[j].m_nRounds;
                    STAB_DO(if ((unsigned)m_stocks[0].m_type < sizeof(m_gunTotals) / sizeof(m_gunTotals[0])) m_gunTotals[m_stocks[0].m_type].m_count[j] += gun->m_AmmoStore[j].m_nRounds) STAB_ORIG(m_gunTotals[m_stocks[0].m_type].m_count[j] += gun->m_AmmoStore[j].m_nRounds)   // SH3B-39: a gun model not in the categories (id -1) added into m_gunTotals[-1]; A2-EXE-13: and a mod id >= 11 past m_gunTotals[11]
                }
                break;
            case 1:
                m_stocks[1].m_type = id;
                for (j = 0; j < 4; j++) {
                    m_stocks[1].m_count[j] = gun->m_AmmoStore[j].m_nRounds;
                    STAB_DO(if ((unsigned)m_stocks[1].m_type < sizeof(m_gunTotals) / sizeof(m_gunTotals[0])) m_gunTotals[m_stocks[1].m_type].m_count[j] += gun->m_AmmoStore[j].m_nRounds) STAB_ORIG(m_gunTotals[m_stocks[1].m_type].m_count[j] += gun->m_AmmoStore[j].m_nRounds)   // SH3B-39: a gun model not in the categories (id -1) added into m_gunTotals[-1]; A2-EXE-13: and a mod id >= 11 past m_gunTotals[11]
                }
                break;
            case 2:
                m_stocks[2].m_type = id;
                for (j = 0; j < 4; j++) {
                    m_stocks[2].m_count[j] = gun->m_AmmoStore[j].m_nRounds;
                    STAB_DO(if ((unsigned)m_stocks[2].m_type < sizeof(m_gunTotals) / sizeof(m_gunTotals[0])) m_gunTotals[m_stocks[2].m_type].m_count[j] += gun->m_AmmoStore[j].m_nRounds) STAB_ORIG(m_gunTotals[m_stocks[2].m_type].m_count[j] += gun->m_AmmoStore[j].m_nRounds)   // SH3B-39: a gun model not in the categories (id -1) added into m_gunTotals[-1]; A2-EXE-13: and a mod id >= 11 past m_gunTotals[11]
                }
                break;
            case 3:
                m_stocks[3].m_type = id;
                for (j = 0; j < 4; j++) {
                    m_stocks[3].m_count[j] = gun->m_AmmoStore[j].m_nRounds;
                    STAB_DO(if ((unsigned)m_stocks[3].m_type < sizeof(m_gunTotals) / sizeof(m_gunTotals[0])) m_gunTotals[m_stocks[3].m_type].m_count[j] += gun->m_AmmoStore[j].m_nRounds) STAB_ORIG(m_gunTotals[m_stocks[3].m_type].m_count[j] += gun->m_AmmoStore[j].m_nRounds)   // SH3B-39: a gun model not in the categories (id -1) added into m_gunTotals[-1]; A2-EXE-13: and a mod id >= 11 past m_gunTotals[11]
                }
                break;
            case 4:
                m_stocks[4].m_type = id;
                for (j = 0; j < 4; j++) {
                    m_stocks[4].m_count[j] = gun->m_AmmoStore[j].m_nRounds;
                    STAB_DO(if ((unsigned)m_stocks[4].m_type < sizeof(m_gunTotals) / sizeof(m_gunTotals[0])) m_gunTotals[m_stocks[4].m_type].m_count[j] += gun->m_AmmoStore[j].m_nRounds) STAB_ORIG(m_gunTotals[m_stocks[4].m_type].m_count[j] += gun->m_AmmoStore[j].m_nRounds)   // SH3B-39: a gun model not in the categories (id -1) added into m_gunTotals[-1]; A2-EXE-13: and a mod id >= 11 past m_gunTotals[11]
                }
                break;
            case 5:
                m_stocks[5].m_type = id;
                for (j = 0; j < 4; j++) {
                    m_stocks[5].m_count[j] = gun->m_AmmoStore[j].m_nRounds;
                    STAB_DO(if ((unsigned)m_stocks[5].m_type < sizeof(m_gunTotals) / sizeof(m_gunTotals[0])) m_gunTotals[m_stocks[5].m_type].m_count[j] += gun->m_AmmoStore[j].m_nRounds) STAB_ORIG(m_gunTotals[m_stocks[5].m_type].m_count[j] += gun->m_AmmoStore[j].m_nRounds)   // SH3B-39: a gun model not in the categories (id -1) added into m_gunTotals[-1]; A2-EXE-13: and a mod id >= 11 past m_gunTotals[11]
                }
                break;
            }
        }
        for (i = 0; i < g_shellSlots[m_roomCfgIdx]; i++)
            m_pShellIcons[i]->m_current = 5;
        for (i = 0; i < 4; i++) {
            m_pStockButtons[i]->m_current = m_stocks[i].m_type;
            if (m_pStockButtons[i]->m_current >= 0) {
                m_pStockButtons[i]->m_state = 1;
                m_pStockBacks[i]->m_state = 1;
            } else {
                float x, y;
                m_pStockButtons[i]->GetAbsPos(&x, &y);
                if (m_pSelFrame->m_state == 1 && x == m_pSelFrame->m_x + 2.0f && y == m_pSelFrame->m_y - 2.0f) {
                    if (g_pGame->m_sim->m_gameInfo->m_coningTower != 8 || i != 1 && i != 2) {
                        m_pInfoText->m_state = 0;
                        m_pInfoPicture->m_state = 0;
                        m_pInfoBack->m_state = 0;
                        m_pSelFrame->m_state = 0;
                    }
                }
            }
        }
        for (i = 1; i < 3; i++) {
            if (m_pStockButtons[i]->m_current == -1) {
                m_pStockButtons[i]->m_current = m_stocks[i + 3].m_type - 2;
                if (m_pStockButtons[i]->m_current >= 0) {
                    m_pStockButtons[i]->m_state = 1;
                    m_pStockBacks[i]->m_state = 1;
                } else {
                    float x, y;
                    m_pStockButtons[i]->GetAbsPos(&x, &y);
                    if (m_pSelFrame->m_state == 1 && x == m_pSelFrame->m_x + 2.0f && y == m_pSelFrame->m_y - 2.0f) {
                        m_pInfoText->m_state = 0;
                        m_pInfoPicture->m_state = 0;
                        m_pInfoBack->m_state = 0;
                        m_pSelFrame->m_state = 0;
                    }
                }
            } else
                m_pStockButtons[i]->m_current -= 6;
        }
        if (m_pStockButtons[i]->m_current == -1) {
            m_pStockButtons[i]->m_current = STAB_SEL(-1, m_stocks[i + 3].m_type) - 2;   // SH3B-39: i == 3 here: m_stocks[6] is m_gunTotals[0], never written (no gun of its own: none)
            if (m_pStockButtons[i]->m_current >= 0) {
                m_pStockButtons[i]->m_state = 1;
                m_pStockBacks[i]->m_state = 1;
            } else {
                float x, y;
                m_pStockButtons[i]->GetAbsPos(&x, &y);
                if (m_pSelFrame->m_state == 1 && x == m_pSelFrame->m_x + 2.0f && y == m_pSelFrame->m_y - 2.0f) {
                    m_pInfoText->m_state = 0;
                    m_pInfoPicture->m_state = 0;
                    m_pInfoBack->m_state = 0;
                    m_pSelFrame->m_state = 0;
                }
            }
        } else
            m_pStockButtons[i]->m_current -= 2;
        int kind[11] = { 0, 1, 2, 2, 2, 3, 3, 3, 3, 3, 3 };
        for (i = 0; i < 11; i++) {
            for (j = 0; j < 4; j++) {
                int n = m_gunTotals[i].m_count[j] / m_gunTotals[i].m_max;
                int rem = m_gunTotals[i].m_count[j] % m_gunTotals[i].m_max;
                if (rem)
                    n++;
                for (int k = 0; k < n; k++) {
                    m_pShellIcons[slot]->m_current = kind[i];
                    m_pShellIcons[slot]->m_state = 1;
                    m_iconSlots[slot].m_type = j + kind[i] * 4;
                    m_iconSlots[slot].m_kind = j;
                    m_iconSlots[slot].m_group = kind[i];
                    m_iconSlots[slot].m_shells = (k < n - 1 || rem == 0) ? m_gunTotals[i].m_max : rem;
                    if (++slot == g_shellSlots[m_roomCfgIdx]) {
                        MenuPage::Action(dt);
                        return;
                    }
                }
            }
        }
    }
    if (m_state == 1 && !IsTimeStopped())
        MenuPage::Action(dt);
}

// Click on an icon: frames it and shows its text, for a shell box "<kind> of <gun group>: n"
// (strings 0x29b + group, 0x29f + kind, a6 = shells in the box), for a stock button the mount
// name and its gun.  A second click on the same control hides the box.
// FUNCTION: SH3 0x00412560
void CPageShell::ShowInfo(MenuStatBmpArray* item, int type, bool stock, int a4, int a5, int a6)
{
    if (item->m_current == 5)
        return;
    float x, y;
    item->GetAbsPos(&x, &y);
    if (m_pSelFrame->m_state == 1 && x == m_pSelFrame->m_x + 2.0f && y == m_pSelFrame->m_y - 2.0f) {
        HideInfo();
        return;
    }
    m_pSelFrame->m_state = 1;
    m_pSelFrame->MoveTo(x - 2.0f, y + 2.0f, item->m_w + 4.0f, item->m_h + 4.0f, 0);
    if (!stock) {
        char* fmt = g_MenuStrings.GetString(a5 + 0x29b);
        STAB_DO(char* s_ = g_MenuStrings.GetString(a4 + 0x29f); StabFmtCut(m_infoText, sizeof(m_infoText), fmt, "sd", StabSLen(s_), s_, a6)) STAB_ORIG(sprintf(m_infoText, fmt, g_MenuStrings.GetString(a4 + 0x29f), a6))   // UI-12
    } else {
        int idx = g_pGame->m_sim->m_gameInfo->m_coningTower == 8 && type < 3 ? type + 3 : type;
        int id = m_stocks[idx].m_type + 0x4b0;
        char* name = g_MenuStrings.GetString(type + 0x2a3);
        char* fmt = g_MenuStrings.GetString(0x2a7);
        STAB_DO(char* s_ = g_MenuStrings.GetString(id); StabFmtCut(m_infoText, sizeof(m_infoText), fmt, "sssss", StabSLen(name, s_), name, s_, " ", " ", " ")) STAB_ORIG(sprintf(m_infoText, fmt, name, g_MenuStrings.GetString(id), " ", " ", " "))   // UI-12
    }
    m_pInfoText->m_state = 1;
    m_pInfoPicture->m_state = 1;
    m_pInfoBack->m_state = 1;
    m_pInfoPicture->m_current = type;
    if (stock)
        m_pInfoPicture->m_state = 0;
}

// 0xaaaa0004 (click): an icon or stock button shows its info; button 0x01000003 switches to the
// torpedo page (0x40000000).
// FUNCTION: SH3 0x00412770
intptr_t CPageShell::Message(int msg, uintptr_t a, uintptr_t b)
{
    if (msg == 0xaaaa0004) {
        if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(MCID_STAT_BMP_ARR)) {
            if (a - 0x1020001 < 16) {
                unsigned int i = a - 0x1020001;
                ShowInfo(m_pShellIcons[i], m_iconSlots[i].m_type, false, m_iconSlots[i].m_kind, m_iconSlots[i].m_group, m_iconSlots[i].m_shells);
            } else if (a - 0x1030001 < 4) {
                unsigned int i = a - 0x1030001;
                ShowInfo(m_pStockButtons[i], i, true, -1, -1, -1);
            }
        } else if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(MCID_BUTTON)) {
            unsigned int i = a - 0x1000003;
            if (i == 0) {
                ShowGamePage(0x40000000, true, 0);
                ShowGamePage(0x1000000, false, 0);
            }
        }
    }
    return MenuPage::Message(msg, a, b);
}

// Folded (ICF) with CPageTDC::Draw (0x47fab0): the vftable slot points there.
void CPageShell::Draw(void* cam)
{
    if (m_state == 1)
        MenuGroup::Draw(cam);
}
