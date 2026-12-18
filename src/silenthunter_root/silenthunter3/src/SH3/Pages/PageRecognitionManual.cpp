// PageRecognitionManual.cpp -- the "Page recognition manual" menu page (id 0x25000000):
// the ship recognition manual (ship classes, silhouettes, data; selecting the target).
// TU name reconstructed; code 0x4793b0-0x47add0, .rdata 0x524aac-0x524c1b.
// See TU_MAP_473d00-47f800.md.
// Part of sh3.exe.  The manual pages through the unit classes of each nation (every side but
// "Environmental") plus a merchants page (unit types 100..104); warships are the types 0..13
// of a side's first list.  A class shows its title, the two-frame silhouette
// "<file>_sil.tga", the data of [Unit] in "<file>.cfg" (Length, Width, Draft, Mast in the
// length unit string 0x7eb, Displacement 0x7ec, MaxSpeed 0x7ed) and a length scale (50 m
// segments).  With the TDC locked on a contact, the check box 0x25040006 identifies the
// contact as the class shown (CContactsManager::SetDisplayInfo; again: clears it), and the
// compartment areas of [2DCompartments] become buttons that aim the guns / torpedoes at that
// part of the target (CMisSelection::SelectPart with the offset in metres).
#include "PagesF_ext.h"
#include "../../FileManager/FileManager.h"
#include "../../Stability/Stability.h"
#include "../../Mission/MisContacts.h"     // CContactsManager, g_pContactsMgr (SimData.h: EUnitType)
extern sUnitContact* g_pSourceContact;                      // 0x5547ec (MisSelection.cpp)
bool IsSubmarineType(int type);                             // 0x4672e0 (PageMuseum.cpp)
extern CMenuFontList* g_pMenuFonts;                         // 0x544998 (Game.cpp)
char* GetDisplayName(char* name, EUnitType type);
// The unit database is SimData's CSimData (CGameSim::m_simData): the merchants are the types 100..104 of
// m_platforms.m_sea (CPlatform), the nations its m_roster.m_countries (CCountry, their class lists m_rosters:
// CClassRoster m_eType / m_pPlatform).  The contact is Mission's sUnitContact (m_pDisplayInfo's m_pPlatform,
// m_pUnit's country), the target selection CSubTargeting::m_pSelection, m_pZonesProps SH3Collisions' CZonesProps
// (FindCompartment / GetCompartmentName).
#include "../../SH3Collisions/SH3ZonesProps.h"
#include "../../Mission/PlatformsInfo.h"
inline CSimData* RecSimData() { return g_pGame->m_sim->m_simData; }

#include "PageRecognitionManual.h"
// FUNCTION: SH3 0x004793b0
CPageRecognitionManual::CPageRecognitionManual(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x25000000)
{
    m_curSide = 0;
    m_nSides = 0;
    m_classes = 0;
    m_shown = 0;
    m_shownIdx = 0;
    m_silH = 0;
    m_silW = 0;
    m_silY = 0;
    m_silX = 0;
    m_pSideList = 0;
    m_pIdentifyBox = 0;
    m_pZonesProps = 0;
    m_pSilhouette = 0;
    m_pUnitPosBox = 0;
    m_pCompartments = 0;
    m_bActionRan = false;
    m_pageSize = 6;
    m_metresPerSegment = 0x32;
    for (int i = 0; i < 6; i++)
        strcpy(m_data[i], "0");

}

// FUNCTION: SH3 0x00479490
void CPageRecognitionManual::SaveScrollOrigin()
{
    MenuGroup::SaveScrollOrigin();
    m_pSideList = FindByID(0x25050000, 0, false);
    m_pIdentifyBox = FindByID(0x25040006, 0, false);
    m_pSilhouette = FindByID(0x25060003, 0, false);
    m_pCompartments = FindByID(0x25020000, 0, false);
    m_pUnitPosBox = FindByID(0x25020001, 0, false);
    MenuItem* box = FindByID(0x25060004, 0, false);
    if (box) {
        box->GetAbsPos(&m_silX, &m_silY);
        box->m_tint[3] = 0;
        m_silW = box->m_w;
        m_silH = box->m_h;
    }
    for (int i = 0; i < 6; i++) {
        MenuItem* t = FindByID(0x25030001 + i, 0, false);
        if (t)
            t->SetText(m_data[i]);
    }
}

// FUNCTION: SH3 0x00479590
void CPageRecognitionManual::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0, true);
    g_MenuInput.ShowSystemCursor(false);
    Back();
}

// True when the class shown is the class of the current target contact (g_pSourceContact).
// FUNCTION: SH3 0x004795c0
bool CPageRecognitionManual::IsTargetShown()
{
    return m_shown && g_pSourceContact && g_pSourceContact->m_pDisplayInfo &&
           g_pSourceContact->m_pDisplayInfo->m_pPlatform == m_shown;
}

// Places the silhouette (UnitPos) and the compartment buttons (Name%d / Area%d) of the
// class's "2DCompartments" section.
// FUNCTION: SH3 0x004795f0
void CPageRecognitionManual::LayoutCompartments(CIniFile* ini)
{
    if (m_pZonesProps && m_pCompartments && ini) {
        char section[] = "2DCompartments";
        char key[32];
        if (m_pUnitPosBox) {
            float x, y, w, h;
            sscanf(ini->GetPrivateProfileStringPtr(section, "UnitPos", ""), "%f,%f,%f,%f", &x, &y, &w, &h);
            m_pUnitPosBox->MoveTo(x, y - m_pCompartments->m_h + h, w, h, 0);
        }
        for (MenuItem* c = m_pCompartments->m_children; c; c = (MenuItem*)c->next)
            c->m_state = 0;
        for (int i = 1; i <= 14; i++) {
            sprintf(key, "Name%d", i);
            int idx = m_pZonesProps->FindCompartment(ini->GetPrivateProfileStringPtr(section, key, ""));
            if (idx != -1) {
                for (MenuItem* c = m_pCompartments->m_children; c; c = (MenuItem*)c->next) {
                    if (m_pZonesProps->FindCompartment(c->name) == idx) {
                        float x, y, w, h;
                        sprintf(key, "Area%d", i);
                        sscanf(ini->GetPrivateProfileStringPtr(section, key, ""), "%f,%f,%f,%f", &x, &y, &w, &h);
                        c->MoveTo(x, y - m_pCompartments->m_h + h, w, h, 0);
                        c->m_state = 1;
                        break;
                    }
                }
            }
        }
    }
}

// The game's object tree under the simulation (CGameSim+0x20).
inline sRuntimeInstance* SimRootR()
{
    return g_pGame->m_sim->subObjects;
}

// Checks the class button of the locked target.
// FUNCTION: SH3 0x00479820
void CPageRecognitionManual::UpdateSelection()
{
    CMisSelection* lock = g_pSubWeapon->m_pSelection;
    if (m_pZonesProps && m_pCompartments && m_pCompartments->m_state) {
        char* name = m_pZonesProps->GetCompartmentName(lock->GetPart());
        for (MenuItem* c = m_pCompartments->m_children; c; c = (MenuItem*)c->next) {
            if (c->m_state && c->IsKindOf(0x407))
                ((MenuStatBmpArray*)c)->m_current = name && !strcmpi(c->name, name) ? 1 : 0;
        }
    }
}

// Collects the sides (all but "Environmental") and sets the side list's cover bitmaps.
// FUNCTION: SH3 0x004798d0
bool CPageRecognitionManual::LoadClasses()
{
    if (m_nSides)
        return false;
    TVector<void*>* sides = &RecSimData()->m_roster.m_countries;
    int n = sides->m_size; m_classes = (CCountry**)EngAlloc(n * sizeof(CCountry*), 0, 0);
    for (int i = 0; i < sides->m_size; i++) {
        CCountry* side = (CCountry*)sides->m_data[i];
        if (strcmpi(side->m_szName, "Environmental")) {
            m_classes[m_nSides] = side;
            m_nSides++;
        }
    }
    MenuStatBmpArray* list = (MenuStatBmpArray*)FindByID(0x25050002, 0, false);
    if (list) {
        list->m_focusable = 0;
        for (int j = 0; j <= m_nSides; j++) {
            char file[64];
            sprintf(file, "data/menu/gui/RecManual/Cov%s.tga", j < m_nSides ? m_classes[j]->m_szName : "Merchants");
            list->SetBitmap(j, file, 1, 8, 0xfffffffe, 0, 0, 1.0f, 1.0f);
        }
    }
    return true;
}

// Shown: first side, no class, and m_pZonesProps = the compartment-name service (the answer of
// message 0x1b58 to the object 0x346f3cd1 of the simulation tree).
// FUNCTION: SH3 0x00479a00
void CPageRecognitionManual::ResetAlpha()
{
    LoadClasses();
    MenuStatBmpArray* list = (MenuStatBmpArray*)FindByID(0x25050002, m_pSideList, true);
    if (list) {
        m_curSide = 0;
        list->m_current = 0;
    }
    m_shown = 0;
    MenuPage::ResetAlpha();
    g_MenuInput.ShowSystemCursor(false);
    Show(true, 0, true);
    m_bActionRan = false;
    m_pZonesProps = SimRootR()->FindByID(0, 0x346f3cd1, 0)
                ? (CZonesProps*)SimRootR()->FindByID(0, 0x346f3cd1, 0)->Message(0x1b58, 0, 0)
                : 0;
    if (m_pUnitPosBox)
        m_pUnitPosBox->m_state = 0;
    if (m_pCompartments)
        m_pCompartments->m_state = 0;
}

// Per frame: the identify check box shows whether the class shown is the target's; the
// compartment buttons are active only when it is, the TDC is locked and the silhouette shows
// its first frame.
// FUNCTION: SH3 0x00479ad0
void CPageRecognitionManual::Action(float dt)
{
    if (m_state != 1) {
        m_bActionRan = false;
        return;
    }
    m_bActionRan = true;
    MenuPage::Action(dt);
    if (m_pIdentifyBox)
        ((MenuCheckBox*)m_pIdentifyBox)->m_checked = m_shown && g_pSourceContact && g_pSourceContact->m_pDisplayInfo &&
                                   g_pSourceContact->m_pDisplayInfo->m_pPlatform == m_shown;
    bool sel = m_shown && g_pSourceContact && g_pSourceContact->m_pDisplayInfo &&
               g_pSourceContact->m_pDisplayInfo->m_pPlatform == m_shown &&
               g_pSubWeapon->LockTDC() && m_pSilhouette && !((MenuStatBmpArray*)m_pSilhouette)->m_current;
    if (m_pUnitPosBox)
        m_pUnitPosBox->m_state = 0;
    if (m_pCompartments)
        m_pCompartments->m_state = sel != 0;
    UpdateSelection();
}

// Draws the length scale under the silhouette: n segments, labelled every step metres.
// FUNCTION: SH3 0x00479bc0
void CPageRecognitionManual::DrawScale(sCamera* cam, float x, float y, float w, float h, int n, int step)
{
    static sMaterial s_mat(0x111111fe, 0, 0, 0, 0, 0, NULL, NULL);
    float seg = w / (float)n;
    cam->BeginDrawPrimitive(&s_mat, 4, false);
    float right = x + w;
    float px = right;
    if (x + 2.0f < px) do {
        cam->DrawBitmap(px - seg, y - 2.0f, seg, 2.0f, -1.0f, 0.2f, 0.2f, 0.2f, 0.9f, 0, 0, 1.0f, 1.0f);
        px -= seg + seg;
    } while (px > x + 2.0f);
    cam->DrawBitmap(x, y - 2.0f, w, 1.0f, -1.0f, 0.2f, 0.2f, 0.2f, 0.9f, 0, 0, 1.0f, 1.0f);
    cam->DrawBitmap(x, y - 4.0f, w, 1.0f, -1.0f, 0.2f, 0.2f, 0.2f, 0.9f, 0, 0, 1.0f, 1.0f);
    cam->DrawBitmap(x, y, 1.0f, 4.0f, -1.0f, 0.2f, 0.2f, 0.2f, 0.9f, 0, 0, 1.0f, 1.0f);
    cam->DrawBitmap(right - 0.5f, y, 1.0f, 4.0f, -1.0f, 0.2f, 0.2f, 0.2f, 0.9f, 0, 0, 1.0f, 1.0f);
    cam->EndDrawPrimitive();
    float lim = x - 2.0f;
    int label = 0;
    float p = right; if (lim <= p) do {
        CFont* font = g_pMenuFonts->GetFont(4);
        char buf[32];
        sprintf(buf, "%d", label);
        font->Render(cam, p - 16.0f, y, 32.0f, h, buf, 9, 0x50505f0, 1.0f, 1.0f, 0, 0, 0, 0);
        label += step;
    } while ((p -= seg) >= lim);
}

// Shows a unit class: title, silhouette, data and compartments.
// FUNCTION: SH3 0x00479eb0
bool CPageRecognitionManual::ShowClass(CPlatform* desc)
{
    if (!desc)
        return false;
    char section[] = "Unit";
    char file[256] = "";
    sprintf(file, "%s_sil.tga", desc->m_szFile);
    MenuItem* title = FindByID(0x25060002, 0, false);
    if (title)
        title->MenuText::SetText(GetDisplayName(desc->m_szClassName, (EUnitType)desc->m_eType));
    MenuStatBmpArray* sil = (MenuStatBmpArray*)FindByID(0x25060003, 0, false);
    if (sil) {
        if (ExistFile(file)) {
            sil->SetBitmap(0, file, 1, 8, 0xfffffffe, 0, 0, 1.0f, 1.0f);
            sil->SetUV(0, 0, 0, 1.0f, 0.5f);
            sil->SetBitmap(1, file, 1, 8, 0xfffffffe, 0, 0, 1.0f, 1.0f);
            sil->SetUV(1, 0, 0.5f, 1.0f, 0.5f);
        } else
            sil->MenuMaterials::Free();
        sil->m_current = 0;
        sil->m_focusable = 0;
    }
    m_pageSize = (int)(desc->m_fLength / m_metresPerSegment) + 1;    // scale segments: length / 50 m, + 1
    sprintf(file, "%s.cfg", desc->m_szFile);
    CIniFile ini(file, false);
    sprintf(m_data[0], "%.1f %s", ini.GetPrivateProfileFloat(section, "Length", 0), g_MenuStrings.GetString(0x7eb));
    sprintf(m_data[1], "%.1f %s", ini.GetPrivateProfileFloat(section, "Width", 0), g_MenuStrings.GetString(0x7eb));
    sprintf(m_data[2], "%.0f %s", ini.GetPrivateProfileFloat(section, "Displacement", 0), g_MenuStrings.GetString(0x7ec));
    sprintf(m_data[3], "%.0f %s", ini.GetPrivateProfileFloat(section, "MaxSpeed", 0), g_MenuStrings.GetString(0x7ed));
    sprintf(m_data[4], "%.1f %s", ini.GetPrivateProfileFloat(section, "Draft", 0), g_MenuStrings.GetString(0x7eb));
    sprintf(m_data[5], "%.1f %s", ini.GetPrivateProfileFloat(section, "Mast", 0), g_MenuStrings.GetString(0x7eb));
    LayoutCompartments(&ini);
    return true;
}

// Iteration over the classes of a side (mode 0: warships, types 0..13 of the side's first
// list) or over the merchants (mode 1: types 100..104 of the class list).  Each returns the
// index and sets *desc, or returns -1.
// FUNCTION: SH3 0x0047a1f0
int FirstUnit(int mode, CCountry* side, CPlatform** desc)
{
    *desc = 0;
    switch (mode) {
    case 1: {
        TVector<void*>* list = &RecSimData()->m_platforms.m_sea;
        for (int i = 0; i < list->m_size; i++) {
            CPlatform* d = (CPlatform*)list->m_data[i];
            *desc = d;
            if (d->m_eType >= 100 && d->m_eType <= 104)
                return i;
        }
        *desc = 0;
        break;
    }
    case 0:
        if (side->m_rosters[0].m_size) {
            CClassRoster* u = ((CClassRoster*)side->m_rosters[0].m_data[0]);
            if (u->m_eType >= 0 && u->m_eType <= 13) {
                *desc = u->m_pPlatform;
                return 0;
            }
        }
        break;
    case 2:
        if (side->m_rosters[1].m_size) {
            *desc = ((CClassRoster*)side->m_rosters[1].m_data[0])->m_pPlatform;
            return 0;
        }
        break;
    case 3:
        if (side->m_rosters[2].m_size) {
            *desc = ((CClassRoster*)side->m_rosters[2].m_data[0])->m_pPlatform;
            return 0;
        }
        break;
    case 4:
        if (side->m_rosters[3].m_size) {
            *desc = ((CClassRoster*)side->m_rosters[3].m_data[0])->m_pPlatform;
            return 0;
        }
        break;
    }
    return -1;
}

// FUNCTION: SH3 0x0047a2e0
int LastUnit(int mode, CCountry* side, CPlatform** desc)
{
    *desc = 0;
    switch (mode) {
    case 1: {
        TVector<void*>* list = &RecSimData()->m_platforms.m_sea;
        int i = FirstUnit(1, side, desc);
        if (i != -1) {
            for (; i < list->m_size; i++) {
                CPlatform* d = (CPlatform*)list->m_data[i];
                *desc = d;
                if (d->m_eType < 100 || d->m_eType > 104)
                    break;
            }
            *desc = ((CPlatform*)list->m_data[i - 1]);
            return i - 1;
        }
        break;
    }
    case 0: {
        int n = side->m_rosters[0].m_size;
        if (!n)
            return -1;
        int i;
        for (i = 0; i < n; i++) {
            int t = ((CClassRoster*)side->m_rosters[0].m_data[i])->m_eType;
            if (t < 0 || t > 13)
                break;
        }
        STAB_RETV(i == 0, -1) *desc = ((CClassRoster*)side->m_rosters[0].m_data[i - 1])->m_pPlatform;   // GA-08: no warship first: m_items[-1]
        return i - 1;
    }
    case 2:
        if (side->m_rosters[1].m_size) {
            *desc = ((CClassRoster*)side->m_rosters[1].m_data[side->m_rosters[1].m_size - 1])->m_pPlatform;
            return side->m_rosters[1].m_size - 1;
        }
        break;
    case 3:
        if (side->m_rosters[2].m_size) {
            *desc = ((CClassRoster*)side->m_rosters[2].m_data[side->m_rosters[2].m_size - 1])->m_pPlatform;
            return side->m_rosters[2].m_size - 1;
        }
        break;
    case 4:
        if (side->m_rosters[3].m_size) {
            *desc = ((CClassRoster*)side->m_rosters[3].m_data[side->m_rosters[3].m_size - 1])->m_pPlatform;
            return side->m_rosters[3].m_size - 1;
        }
        break;
    }
    return -1;
}

// FUNCTION: SH3 0x0047a420
int NextUnit(int mode, CCountry* side, int i, CPlatform** desc)
{
    *desc = 0;
    switch (mode) {
    case 1: {
        TVector<void*>* list = &RecSimData()->m_platforms.m_sea;
        i++;
        if (i < list->m_size) {
            CPlatform* d = (CPlatform*)list->m_data[i];
            if (d->m_eType >= 100 && d->m_eType <= 104) {
                *desc = d;
                return i;
            }
        }
        return FirstUnit(1, side, desc);
    }
    case 0:
        i++;
        if (i < side->m_rosters[0].m_size) {
            CClassRoster* u = ((CClassRoster*)side->m_rosters[0].m_data[i]);
            if (u->m_eType >= 0 && u->m_eType <= 13) {
                *desc = u->m_pPlatform;
                return i;
            }
        }
        return FirstUnit(0, side, desc);
    case 2: {
        TVector<void*>* l = &side->m_rosters[1];
        i++;
        if (i >= l->m_size)
            return FirstUnit(2, side, desc);
        *desc = ((CClassRoster*)l->m_data[i])->m_pPlatform;
        return i;
    }
    case 3: {
        TVector<void*>* l = &side->m_rosters[2];
        i++;
        if (i >= l->m_size)
            return FirstUnit(3, side, desc);
        *desc = ((CClassRoster*)l->m_data[i])->m_pPlatform;
        return i;
    }
    case 4: {
        TVector<void*>* l = &side->m_rosters[3];
        i++;
        if (i >= l->m_size)
            return FirstUnit(4, side, desc);
        *desc = ((CClassRoster*)l->m_data[i])->m_pPlatform;
        return i;
    }
    }
    return -1;
}

// FUNCTION: SH3 0x0047a560
int PrevUnit(int mode, CCountry* side, int i, CPlatform** desc)
{
    *desc = 0;
    switch (mode) {
    case 1: {
        TVector<void*>* list = &RecSimData()->m_platforms.m_sea;
        if (--i >= 0 && ((CPlatform*)list->m_data[i])->m_eType >= 100 && ((CPlatform*)list->m_data[i])->m_eType <= 104) {
            *desc = ((CPlatform*)list->m_data[i]);
            return i;
        }
        return LastUnit(1, side, desc);
    }
    case 0:
        i--;
        if (i >= 0) {
            CClassRoster* u = ((CClassRoster*)side->m_rosters[0].m_data[i]);
            if (u->m_eType >= 0 && u->m_eType <= 13) {
                *desc = u->m_pPlatform;
                return i;
            }
        }
        return LastUnit(0, side, desc);
    case 2: {
        TVector<void*>* l = &side->m_rosters[1];
        i--;
        if (i < 0)
            return LastUnit(2, side, desc);
        *desc = ((CClassRoster*)l->m_data[i])->m_pPlatform;
        return i;
    }
    case 3: {
        TVector<void*>* l = &side->m_rosters[2];
        i--;
        if (i < 0)
            return LastUnit(3, side, desc);
        *desc = ((CClassRoster*)l->m_data[i])->m_pPlatform;
        return i;
    }
    case 4: {
        TVector<void*>* l = &side->m_rosters[3];
        i--;
        if (i < 0)
            return LastUnit(4, side, desc);
        *desc = ((CClassRoster*)l->m_data[i])->m_pPlatform;
        return i;
    }
    }
    return -1;
}

// FUNCTION: SH3 0x0047a690 CPageRecognitionManual::`scalar deleting destructor'
inline CPageRecognitionManual::~CPageRecognitionManual() { if (m_classes) EngFree(m_classes); }
// FUNCTION: SH3 0x0047a6e0
void CPageRecognitionManual::Draw(void* cam)
{
    if (m_state == 1 && m_pSideList) {
        float saved[4];
        float* tint = saved;
        MenuItem* focus = g_MenuFocus_p3;
        if (focus && focus->ID[0] >= 0x25040001 && focus->ID[0] < 0x25040007) {
            *(Quat*)saved = *(Quat*)focus->m_tint;
            ColorToQuat(((MenuControl*)focus)->GetSound(((MenuControl*)focus)->m_focusable), *(Quat*)g_MenuFocus_p3->m_tint, true);
        } else
            tint = NULL;
        MenuGroup::Draw(cam);
        if (tint)
            *(Quat*)g_MenuFocus_p3->m_tint = *(Quat*)tint;
        if (!m_pSideList || !m_pSideList->m_state)
            DrawScale((sCamera*)cam, m_silX, m_silY, m_silW, m_silH, m_pageSize, m_metresPerSegment);
    }
}

// Steps through the current side's classes (0: first, 2: next, 3: previous).
// FUNCTION: SH3 0x0047a7e0
bool CPageRecognitionManual::StepClass(int dir)
{
    m_shown = 0;
    int mode = 1;
    CCountry* side = NULL;
    if (m_curSide < m_nSides) {
        mode = 0;
        side = m_classes[m_curSide];
    }
    int prev = m_shownIdx;
    int i;
    switch (dir) {
    case 0:
        i = FirstUnit(mode, side, &m_shown);
        m_shownIdx = i;
        if (i == -1)
            return false;
        break;
    case 3:
        i = PrevUnit(mode, side, prev, &m_shown);
        m_shownIdx = i;
        if (prev == i)
            return false;
        break;
    case 2:
        i = NextUnit(mode, side, prev, &m_shown);
        m_shownIdx = i;
        if (prev == i)
            return false;
        break;
    default:
        return false;
    }
    ShowClass(m_shown);
    return true;
}

// Shows the class of a contact (its side, or the merchants).
// FUNCTION: SH3 0x0047a880
void CPageRecognitionManual::ShowContact(sUnitContact* contact)
{
    sUnitContact* c = contact;
    if (c && c->m_pDisplayInfo && c->m_kind && c->m_kind != 3) {
        CUnit* cside = (CUnit*)c->m_pUnit;
        if (!cside)
            return;
        if (IsSubmarineType(c->m_pDisplayInfo->m_pPlatform->m_eType))
            m_curSide = m_nSides;
        else {
            char* name = cside->m_pszCountry;
            for (m_curSide = 0; m_curSide < m_nSides; m_curSide++)
                if (!strcmp(name, m_classes[m_curSide]->m_szName))
                    break;
            if (m_curSide == m_nSides)
                m_curSide = 0;
        }
        int mode = 1;
        CCountry* side = NULL;
        if (m_curSide < m_nSides) {
            mode = 0;
            side = m_classes[m_curSide];
        }
        bool found = false;
        int first = m_shownIdx = FirstUnit(mode, side, &m_shown);
        do {
            if (c->m_pDisplayInfo->m_pPlatform == m_shown) {
                found = true;
                break;
            }
            m_shownIdx = NextUnit(mode, side, m_shownIdx, &m_shown);
        } while (m_shownIdx != first);
        if (m_shownIdx != -1) {
            m_state = 1;
            if (m_pSideList) {
                m_pSideList->m_state = !found;
                MenuStatBmpArray* list = (MenuStatBmpArray*)FindByID(0x25050002, m_pSideList, true);
                if (list)
                    list->m_current = m_curSide;
            }
            if (m_pSilhouette)
                ((MenuStatBmpArray*)m_pSilhouette)->m_current = 0;
            if (found)
                ShowClass(m_shown);
        }
    }
}

// 0xaaaa0003 on a compartment button: select that part of the target (again: deselect);
// the offset from the silhouette's centre / bottom is scaled by length / silhouette width.
// 0xaaaa0004: 0x25040005 open the side list, 0x25040002 next silhouette frame, 0x25040003 /
// 0x25040004 previous / next class, 0x25050001 / 2 open the side picked, 0x25050003 / 4 previous
// / next side (wrapping through the merchants), 0x25040001 / 0x25050005 close.
// 0xaaaa0005 on 0x25040006: identify the target as the class shown (or clear it).
// FUNCTION: SH3 0x0047aa80
intptr_t CPageRecognitionManual::Message(int msg, uintptr_t a, uintptr_t b)
{
    switch (msg) {
    case 0xaaaa0003:
        if (g_MenuFocus_p3 && m_pZonesProps) {
            int idx = m_pZonesProps->FindCompartment(g_MenuFocus_p3->name);
            if (idx != -1) {
                if (g_pSubWeapon->m_pSelection->GetPart() == idx)
                    g_pSubWeapon->m_pSelection->SelectPart(-1, 0, 0);
                else {
                    MenuItem* focus = g_MenuFocus_p3; STAB_DO(if (!m_pUnitPosBox) break)   // GA-15
                    float dx = (focus->m_w * 0.5f + focus->m_x) - (m_pUnitPosBox->m_w * 0.5f + m_pUnitPosBox->m_x);
                    float dy = (focus->m_h * 0.5f + focus->m_y) - (m_pUnitPosBox->m_h + m_pUnitPosBox->m_y);
                    float scale = m_shown && m_pUnitPosBox->m_w != 0.0f ? m_shown->m_fLength / m_pUnitPosBox->m_w : 0.0f;
                    g_pSubWeapon->m_pSelection->SelectPart(idx, scale * dx, dy * scale);
                }
            }
        }
        break;
    case 0xaaaa0004:
        if (g_MenuFocus_p3) {
            switch (a) {
            case 0x25040005:
                if (m_pSideList)
                    m_pSideList->m_state = 1;
                break;
            case 0x25040002: {
                MenuStatBmpArray* sil = (MenuStatBmpArray*)FindByID(0x25060003, 0, false);
                if (sil && ++sil->m_current >= sil->m_count)
                    sil->m_current = 0;
                break;
            }
            case 0x25040003: {
                m_shown = 0;
                int mode = 1;
                CCountry* side = NULL;
                if (m_curSide < m_nSides) {
                    mode = 0;
                    side = m_classes[m_curSide];
                }
                int prev = m_shownIdx;
                m_shownIdx = PrevUnit(mode, side, prev, &m_shown);
                if (prev != m_shownIdx)
                    ShowClass(m_shown);
                break;
            }
            case 0x25040004:
                StepClass(2);
                break;
            case 0x25050001:
            case 0x25050002:
                if (StepClass(0)) {
                    if (m_pSideList)
                        m_pSideList->m_state = 0;
                    if (m_pSilhouette)
                        ((MenuStatBmpArray*)m_pSilhouette)->m_current = 0;
                }
                break;
            case 0x25040001:
                m_state = 0;
                break;
            case 0x25050005:
                m_state = 0;
                break;
            case 0x25050004: {
                m_curSide = m_curSide == m_nSides ? 0 : m_curSide + 1;
                MenuStatBmpArray* list = (MenuStatBmpArray*)FindByID(0x25050002, m_pSideList, true);
                if (list)
                    list->m_current = m_curSide;
                break;
            }
            case 0x25050003: {
                m_curSide = m_curSide == 0 ? m_nSides : m_curSide - 1;
                MenuStatBmpArray* list = (MenuStatBmpArray*)FindByID(0x25050002, m_pSideList, true);
                if (list)
                    list->m_current = m_curSide;
                break;
            }
            }
        }
        break;
    case 0xaaaa0005:
        if (g_MenuFocus_p3 && a == 0x25040006) {
            g_pContactsMgr->SetDisplayInfo(g_pSourceContact, IsTargetShown() ? NULL : m_shown);
            g_pSubWeapon->m_pSelection->SelectPart(-1, 0, 0);
        }
        break;
    }
    return MenuGroup::Message(msg, a, b);
}
ENG_X64(MenuItem* CPageRecognitionManual_New(MenuItem* parent, const char* name) { return new(__FILE__, __LINE__) CPageRecognitionManual(parent, name); })   // D11: the x64 factory (MenuPages.h)
