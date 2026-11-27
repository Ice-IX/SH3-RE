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
extern sUnitContact* g_pSourceContact;                      // 0x5547ec (MisSelection.cpp)
bool IsSubmarineType(int type);                             // 0x4672e0 (PageMuseum.cpp)
extern CMenuFontList* g_pMenuFonts;                         // 0x544998 (Game.cpp)
enum EUnitType { EUnitType_0 };                             // SimData.dll (called through its thunk)
char* GetDisplayName(char* name, EUnitType type);
inline void RM_Late(); inline void RM_Late2();   // FITTED (emission order), defined on the last line
// ---- the unit database under CGameSim::m_7e8 (views; see PagesI_ext.h's museum views)
struct SUnitDesc {                  // Mission/MisContacts.cpp (a unit class)
    char _pad_0[8];
    char* m_name;                   // +0x08  class name
    int m_type;                     // +0x0c  EUnitType
    char* m_file;                   // +0x10  base name of the class files
    int _14;
    float m_length;                 // +0x18
};
struct SRecUnit {                   // an entry of a side's unit lists
    char _pad_0[0xc];
    int m_type;                     // +0x0c
    char _pad_10[0x1c - 0x10];
    SUnitDesc* m_desc;              // +0x1c
};
struct SRecList {
    int _0;
    SRecUnit** m_items;             // +0x04
    int m_count;                    // +0x08
    int _c;
};
struct SRecSide {                   // a nation ("side"; the museum's SMuseumSide)
    char _pad_0[8];
    char* m_name;                   // +0x08
    int _c;
    SRecList m_lists[4];            // +0x10
};
struct SRecDescList {
    int _0;
    SUnitDesc** m_items;            // +0x04
    int m_count;                    // +0x08
};
struct CRecSides {                  // CGameSim::m_7e8
    char _pad_0[0x44];
    SRecDescList m_44;              // +0x44  the unit classes (merchants: types 100..104)
    char _pad_50[0x9c - 0x50];
    SRecSide** m_items;             // +0x9c
    int m_count;                    // +0xa0
};
inline CRecSides* RecSides() { return (CRecSides*)g_pGame->m_sim->m_7e8; }

// The contact's view (Mission sUnitContact).
struct SRecContactUnit { SUnitDesc* m_desc; };
struct SRecContactSide { char _pad_0[0x50]; char* m_name; };    // +0x50
struct SRecContact {
    char _pad_0[0xf4];
    SRecContactSide* m_f4;          // +0xf4
    char _pad_f8[0x118 - 0xf8];
    SRecContactUnit* m_118;         // +0x118
    int m_11c;                      // +0x11c
};

// g_pSubWeapon's member 0x4b4750 (Mission, MisContacts.cpp; name invented).
// The selection (Mission/MisSelection.h): GetPart 0x4b8880 returns the selected part.
class CMisSelection { public:      // Mission/MisSelection.cpp
    int GetPart();                  // 0x4b8880
    void SelectPart(int part, float x, float y);    // 0x4b8d40
};

struct CSubTargetingR {
    void* m_0;
    CMisSelection* m_4;             // +0x04
    // (0x4b4750: CSubTargeting::LockTDC, PagesF_ext.h)
};
struct CContactsManager {           // Mission/MisContacts.h
    void SetDisplayInfo(sUnitContact* c, SUnitDesc* desc);  // 0x4b2a70
};
extern CContactsManager* g_pContactsMgr;                    // 0x5546a0 (MisContacts.cpp)
// m_148's interface (the object answering 0x1b58; slot 13 names a target).
struct IRecogNamesR {
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07();
    virtual void _v08(); virtual void _v09(); virtual void _v10(); virtual void _v11();
    virtual int FindName(char* name);   // slot 12 (+0x30)  index of a compartment name, -1
    virtual char* GetName(int target);  // slot 13 (+0x34)
};

class CPageRecognitionManual : public MenuPage {
public:
    CPageRecognitionManual(MenuItem* parent, const char* name);
    virtual ~CPageRecognitionManual();




    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    bool IsTargetShown();
    void LayoutCompartments(CIniFile* ini);     // 0x4795f0
    bool LoadClasses();             // 0x4798d0
    void UpdateSelection();         // 0x479820
    void DrawScale(sCamera* cam, float x, float y, float w, float h, int n, int step);    // 0x479bc0
    bool ShowClass(SUnitDesc* desc);            // 0x479eb0
    bool StepClass(int dir);                    // 0x47a7e0
    void ShowContact(sUnitContact* c);  // 0x47a880 (name from Menu/PeriscopePage.cpp; invented)

    int m_108;                      // +0x108  number of sides
    int m_10c;                      // +0x10c  current side (m_108: merchants)
    SRecSide** m_classes;           // +0x110  (EngAlloc'ed)
    SUnitDesc* m_shown;             // +0x114  class shown
    int m_118;                      // +0x118  its index in the current list
    int m_pageSize;                 // +0x11c  6  (despite the name: segments of the length scale)
    int m_120;                      // +0x120  0x32  metres per scale segment
    float m_124, m_128, m_12c, m_130;   // +0x124  silhouette box (x, y, w, h)
    MenuItem* m_134;                // +0x134  0x25050000
    MenuItem* m_138;                // +0x138  0x25040006
    MenuItem* m_13c;                // +0x13c  0x25020000
    MenuItem* m_140;                // +0x140  0x25020001
    MenuItem* m_144;                // +0x144  0x25060003
    int m_148; char m_data[6][16];  // +0x148; +0x14c "0"
    bool m_1ac;                     // +0x1ac
};

// FUNCTION: SH3 0x004793b0 (the "0" strings are a strcpy loop; written as six short stores, cl scheduled them before the vptr)
CPageRecognitionManual::CPageRecognitionManual(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x25000000)
{
    m_10c = 0;
    m_108 = 0;
    m_classes = 0;
    m_shown = 0;
    m_118 = 0;
    m_130 = 0;
    m_12c = 0;
    m_128 = 0;
    m_124 = 0;
    m_134 = 0;
    m_138 = 0;
    m_148 = 0;
    m_144 = 0;
    m_140 = 0;
    m_13c = 0;
    m_1ac = false;
    m_pageSize = 6;
    m_120 = 0x32;
    for (int i = 0; i < 6; i++)
        strcpy(m_data[i], "0");




}

// FUNCTION: SH3 0x00479490
void CPageRecognitionManual::SaveScrollOrigin()
{
    MenuGroup::SaveScrollOrigin();
    m_134 = FindByID(0x25050000, 0, false);
    m_138 = FindByID(0x25040006, 0, false);
    m_144 = FindByID(0x25060003, 0, false);
    m_13c = FindByID(0x25020000, 0, false);
    m_140 = FindByID(0x25020001, 0, false);
    MenuItem* box = FindByID(0x25060004, 0, false);
    if (box) {
        box->GetAbsPos(&m_124, &m_128);
        box->m_tint[3] = 0;
        m_12c = box->m_w;
        m_130 = box->m_h;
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
    return m_shown && g_pSourceContact && *(void***)((char*)g_pSourceContact + 0x118) &&
           **(void***)((char*)g_pSourceContact + 0x118) == m_shown;
}

// Places the silhouette (UnitPos) and the compartment buttons (Name%d / Area%d) of the
// class's "2DCompartments" section.
// FUNCTION: SH3 0x004795f0
void CPageRecognitionManual::LayoutCompartments(CIniFile* ini)
{
    if (m_148 && m_13c && ini) {
        char section[] = "2DCompartments";
        char key[32];
        if (m_140) {
            float x, y, w, h;
            sscanf(ini->GetPrivateProfileStringPtr(section, "UnitPos", ""), "%f,%f,%f,%f", &x, &y, &w, &h);
            m_140->MoveTo(x, y - m_13c->m_h + h, w, h, 0);
        }
        for (MenuItem* c = m_13c->m_children; c; c = (MenuItem*)c->next)
            c->m_state = 0;
        for (int i = 1; i <= 14; i++) {
            sprintf(key, "Name%d", i);
            int idx = ((IRecogNamesR*)m_148)->FindName(ini->GetPrivateProfileStringPtr(section, key, ""));
            if (idx != -1) {
                for (MenuItem* c = m_13c->m_children; c; c = (MenuItem*)c->next) {
                    if (((IRecogNamesR*)m_148)->FindName(c->name) == idx) {
                        float x, y, w, h;
                        sprintf(key, "Area%d", i);
                        sscanf(ini->GetPrivateProfileStringPtr(section, key, ""), "%f,%f,%f,%f", &x, &y, &w, &h);
                        c->MoveTo(x, y - m_13c->m_h + h, w, h, 0);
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
    return *(sRuntimeInstance**)((char*)g_pGame->m_sim + 0x20);
}

// Checks the class button of the locked target.
// FUNCTION: SH3 0x00479820
void CPageRecognitionManual::UpdateSelection()
{
    CMisSelection* lock = ((CSubTargetingR*)g_pSubWeapon)->m_4;
    if (m_148 && m_13c && m_13c->m_state) {
        char* name = ((IRecogNamesR*)m_148)->GetName(lock->GetPart());
        for (MenuItem* c = m_13c->m_children; c; c = (MenuItem*)c->next) {
            if (c->m_state && c->IsKindOf(0x407))
                *(int*)((char*)c + 0x100) = name && !strcmpi(*(char**)((char*)c + 0x1c), name) ? 1 : 0;
        }
    }
}

// Collects the sides (all but "Environmental") and sets the side list's cover bitmaps.
// FUNCTION: SH3 0x004798d0 -- the count goes through an int local (lea edx,[eax*4]; FITTED, codegen-recipes item 21), which also gives sides esi / side ebx
bool CPageRecognitionManual::LoadClasses()
{
    if (m_108)
        return false;
    CRecSides* sides = RecSides();
    int n = sides->m_count; m_classes = (SRecSide**)EngAlloc(n * sizeof(SRecSide*), 0, 0);
    for (int i = 0; i < sides->m_count; i++) {
        SRecSide* side = sides->m_items[i];
        if (strcmpi(side->m_name, "Environmental")) {
            m_classes[m_108] = side;
            m_108++;
        }
    }
    MenuItem* list = FindByID(0x25050002, 0, false);
    if (list) {
        *(int*)((char*)list + 0xd8) = 0;
        for (int j = 0; j <= m_108; j++) {
            char file[64];
            sprintf(file, "data/menu/gui/RecManual/Cov%s.tga", j < m_108 ? m_classes[j]->m_name : "Merchants");
            list->SetBitmap(j, file, 1, 8, 0xfffffffe, 0, 0, 1.0f, 1.0f);
        }
    }
    return true;
}

// Shown: first side, no class, and m_148 = the compartment-name service (the answer of
// message 0x1b58 to the object 0x346f3cd1 of the simulation tree).
// FUNCTION: SH3 0x00479a00
void CPageRecognitionManual::ResetAlpha()
{
    LoadClasses();
    MenuItem* list = FindByID(0x25050002, m_134, true);
    if (list) {
        m_10c = 0;
        *(int*)((char*)list + 0x100) = 0;
    }
    m_shown = 0;
    MenuPage::ResetAlpha();
    g_MenuInput.ShowSystemCursor(false);
    Show(true, 0, true);
    m_1ac = false;
    m_148 = SimRootR()->FindByID(0, 0x346f3cd1, 0)
                ? (int)SimRootR()->FindByID(0, 0x346f3cd1, 0)->Message(0x1b58, 0, 0)
                : 0;
    if (m_140)
        m_140->m_state = 0;
    if (m_13c)
        m_13c->m_state = 0;
}

// Per frame: the identify check box shows whether the class shown is the target's; the
// compartment buttons are active only when it is, the TDC is locked and the silhouette shows
// its first frame.
// FUNCTION: SH3 0x00479ad0
void CPageRecognitionManual::Action(float dt)
{
    if (m_state != 1) {
        m_1ac = false;
        return;
    }
    m_1ac = true;
    MenuPage::Action(dt);
    if (m_138)
        *((bool*)m_138 + 0x100) = m_shown && g_pSourceContact && *(void***)((char*)g_pSourceContact + 0x118) &&
                                   **(void***)((char*)g_pSourceContact + 0x118) == m_shown;
    bool sel = m_shown && g_pSourceContact && *(void***)((char*)g_pSourceContact + 0x118) &&
               **(void***)((char*)g_pSourceContact + 0x118) == m_shown &&
               g_pSubWeapon->LockTDC() && m_144 && !*(int*)((char*)m_144 + 0x100);
    if (m_140)
        m_140->m_state = 0;
    if (m_13c)
        m_13c->m_state = sel != 0;
    UpdateSelection();
}

// Draws the length scale under the silhouette: n segments, labelled every step metres.
// FUNCTION: SH3 0x00479bc0 -- both loops are guarded do/whiles, the label loop with its own p (FITTED, codegen-recipes item 68; same behaviour)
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
        MenuFontMetrics* font = (MenuFontMetrics*)g_pMenuFonts->GetFont(4);
        char buf[32];
        sprintf(buf, "%d", label);
        font->DrawText(cam, p - 16.0f, y, 32.0f, h, buf, 9, 0x50505f0, 1.0f, 1.0f, 0, 0, 0, 0);
        label += step;
    } while ((p -= seg) >= lim);
}

// Shows a unit class: title, silhouette, data and compartments.
// FUNCTION: SH3 0x00479eb0
bool CPageRecognitionManual::ShowClass(SUnitDesc* desc)
{ RM_Late();   // FITTED: emission order (an empty inline defined at the end: end phase, as sh3.exe)
    if (!desc)
        return false;
    char section[] = "Unit";
    char file[256] = "";
    sprintf(file, "%s_sil.tga", desc->m_file);
    MenuItem* title = FindByID(0x25060002, 0, false);
    if (title)
        title->MenuText::SetText(GetDisplayName(desc->m_name, (EUnitType)desc->m_type));
    MenuItem* sil = FindByID(0x25060003, 0, false);
    if (sil) {
        if (ExistFile(file)) {
            sil->SetBitmap(0, file, 1, 8, 0xfffffffe, 0, 0, 1.0f, 1.0f);
            sil->SetUV(0, 0, 0, 1.0f, 0.5f);
            sil->SetBitmap(1, file, 1, 8, 0xfffffffe, 0, 0, 1.0f, 1.0f);
            sil->SetUV(1, 0, 0.5f, 1.0f, 0.5f);
        } else
            sil->MenuMaterials::Free();
        *(int*)((char*)sil + 0x100) = 0;
        *(int*)((char*)sil + 0xd8) = 0;
    }
    m_pageSize = (int)(desc->m_length / m_120) + 1;    // scale segments: length / 50 m, + 1
    sprintf(file, "%s.cfg", desc->m_file);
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
int FirstUnit(int mode, SRecSide* side, SUnitDesc** desc)
{ RM_Late();   // FITTED: emission order (an empty inline defined at the end: end phase, as sh3.exe)
    *desc = 0;
    switch (mode) {
    case 1: {
        SRecDescList* list = &RecSides()->m_44;
        for (int i = 0; i < list->m_count; i++) {
            SUnitDesc* d = list->m_items[i];
            *desc = d;
            if (d->m_type >= 100 && d->m_type <= 104)
                return i;
        }
        *desc = 0;
        break;
    }
    case 0:
        if (side->m_lists[0].m_count) {
            SRecUnit* u = side->m_lists[0].m_items[0];
            if (u->m_type >= 0 && u->m_type <= 13) {
                *desc = u->m_desc;
                return 0;
            }
        }
        break;
    case 2:
        if (side->m_lists[1].m_count) {
            *desc = side->m_lists[1].m_items[0]->m_desc;
            return 0;
        }
        break;
    case 3:
        if (side->m_lists[2].m_count) {
            *desc = side->m_lists[2].m_items[0]->m_desc;
            return 0;
        }
        break;
    case 4:
        if (side->m_lists[3].m_count) {
            *desc = side->m_lists[3].m_items[0]->m_desc;
            return 0;
        }
        break;
    }
    return -1;
}

// FUNCTION: SH3 0x0047a2e0
int LastUnit(int mode, SRecSide* side, SUnitDesc** desc)
{ RM_Late();   // FITTED: emission order (an empty inline defined at the end: end phase, as sh3.exe)
    *desc = 0;
    switch (mode) {
    case 1: {
        SRecDescList* list = &RecSides()->m_44;
        int i = FirstUnit(1, side, desc);
        if (i != -1) {
            for (; i < list->m_count; i++) {
                SUnitDesc* d = list->m_items[i];
                *desc = d;
                if (d->m_type < 100 || d->m_type > 104)
                    break;
            }
            *desc = list->m_items[i - 1];
            return i - 1;
        }
        break;
    }
    case 0: {
        int n = side->m_lists[0].m_count;
        if (!n)
            return -1;
        int i;
        for (i = 0; i < n; i++) {
            int t = side->m_lists[0].m_items[i]->m_type;
            if (t < 0 || t > 13)
                break;
        }
        STAB_RETV(i == 0, -1) *desc = side->m_lists[0].m_items[i - 1]->m_desc;   // GA-08: no warship first: m_items[-1]
        return i - 1;
    }
    case 2:
        if (side->m_lists[1].m_count) {
            *desc = side->m_lists[1].m_items[side->m_lists[1].m_count - 1]->m_desc;
            return side->m_lists[1].m_count - 1;
        }
        break;
    case 3:
        if (side->m_lists[2].m_count) {
            *desc = side->m_lists[2].m_items[side->m_lists[2].m_count - 1]->m_desc;
            return side->m_lists[2].m_count - 1;
        }
        break;
    case 4:
        if (side->m_lists[3].m_count) {
            *desc = side->m_lists[3].m_items[side->m_lists[3].m_count - 1]->m_desc;
            return side->m_lists[3].m_count - 1;
        }
        break;
    }
    return -1;
}

// FUNCTION: SH3 0x0047a420
int NextUnit(int mode, SRecSide* side, int i, SUnitDesc** desc)
{ RM_Late();   // FITTED: emission order (an empty inline defined at the end: end phase, as sh3.exe)
    *desc = 0;
    switch (mode) {
    case 1: {
        SRecDescList* list = &RecSides()->m_44;
        i++;
        if (i < list->m_count) {
            SUnitDesc* d = list->m_items[i];
            if (d->m_type >= 100 && d->m_type <= 104) {
                *desc = d;
                return i;
            }
        }
        return FirstUnit(1, side, desc);
    }
    case 0:
        i++;
        if (i < side->m_lists[0].m_count) {
            SRecUnit* u = side->m_lists[0].m_items[i];
            if (u->m_type >= 0 && u->m_type <= 13) {
                *desc = u->m_desc;
                return i;
            }
        }
        return FirstUnit(0, side, desc);
    case 2: {
        SRecList* l = &side->m_lists[1];
        i++;
        if (i >= l->m_count)
            return FirstUnit(2, side, desc);
        *desc = l->m_items[i]->m_desc;
        return i;
    }
    case 3: {
        SRecList* l = &side->m_lists[2];
        i++;
        if (i >= l->m_count)
            return FirstUnit(3, side, desc);
        *desc = l->m_items[i]->m_desc;
        return i;
    }
    case 4: {
        SRecList* l = &side->m_lists[3];
        i++;
        if (i >= l->m_count)
            return FirstUnit(4, side, desc);
        *desc = l->m_items[i]->m_desc;
        return i;
    }
    }
    return -1;
}

// FUNCTION: SH3 0x0047a560
int PrevUnit(int mode, SRecSide* side, int i, SUnitDesc** desc)
{ RM_Late();   // FITTED: emission order (an empty inline defined at the end: end phase, as sh3.exe)
    *desc = 0;
    switch (mode) {
    case 1: {
        SRecDescList* list = &RecSides()->m_44;
        if (--i >= 0 && list->m_items[i]->m_type >= 100 && list->m_items[i]->m_type <= 104) {
            *desc = list->m_items[i];
            return i;
        }
        return LastUnit(1, side, desc);
    }
    case 0:
        i--;
        if (i >= 0) {
            SRecUnit* u = side->m_lists[0].m_items[i];
            if (u->m_type >= 0 && u->m_type <= 13) {
                *desc = u->m_desc;
                return i;
            }
        }
        return LastUnit(0, side, desc);
    case 2: {
        SRecList* l = &side->m_lists[1];
        i--;
        if (i < 0)
            return LastUnit(2, side, desc);
        *desc = l->m_items[i]->m_desc;
        return i;
    }
    case 3: {
        SRecList* l = &side->m_lists[2];
        i--;
        if (i < 0)
            return LastUnit(3, side, desc);
        *desc = l->m_items[i]->m_desc;
        return i;
    }
    case 4: {
        SRecList* l = &side->m_lists[3];
        i--;
        if (i < 0)
            return LastUnit(4, side, desc);
        *desc = l->m_items[i]->m_desc;
        return i;
    }
    }
    return -1;
}

// FUNCTION: SH3 0x0047a690 -- CPageRecognitionManual::`scalar deleting destructor' (FITTED: the in-class dtor is __forceinline, codegen-recipes item 3 fallback; the original TU's other use of the dtor is unknown)
__forceinline CPageRecognitionManual::~CPageRecognitionManual() { RM_Late(); if (m_classes) EngFree(m_classes); }   // FITTED (emission order)
// FUNCTION: SH3 0x0047a6e0 -- ColorToQuat's tint is read through g_MenuFocus_p3 (as the restore below): sh3.exe recomputes the address
void CPageRecognitionManual::Draw(void* cam)
{ RM_Late2();   // FITTED: emission order (an empty inline defined at the end, itself deferred: end sweep 2, as sh3.exe)
    if (m_state == 1 && m_134) {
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
        if (!m_134 || !m_134->m_state)
            DrawScale((sCamera*)cam, m_124, m_128, m_12c, m_130, m_pageSize, m_120);
    }
}

// Steps through the current side's classes (0: first, 2: next, 3: previous).
// FUNCTION: SH3 0x0047a7e0
bool CPageRecognitionManual::StepClass(int dir)
{ RM_Late2();   // FITTED: emission order (an empty inline defined at the end, itself deferred: end sweep 2, as sh3.exe)
    m_shown = 0;
    int mode = 1;
    SRecSide* side = NULL;
    if (m_10c < m_108) {
        mode = 0;
        side = m_classes[m_10c];
    }
    int prev = m_118;
    int i;
    switch (dir) {
    case 0:
        i = FirstUnit(mode, side, &m_shown);
        m_118 = i;
        if (i == -1)
            return false;
        break;
    case 3:
        i = PrevUnit(mode, side, prev, &m_shown);
        m_118 = i;
        if (prev == i)
            return false;
        break;
    case 2:
        i = NextUnit(mode, side, prev, &m_shown);
        m_118 = i;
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
{ RM_Late2();   // FITTED: emission order (an empty inline defined at the end, itself deferred: end sweep 2, as sh3.exe)
    SRecContact* c = (SRecContact*)contact;
    if (c && c->m_118 && c->m_11c && c->m_11c != 3) {
        SRecContactSide* cside = c->m_f4;
        if (!cside)
            return;
        if (IsSubmarineType(c->m_118->m_desc->m_type))
            m_10c = m_108;
        else {
            char* name = cside->m_name;
            for (m_10c = 0; m_10c < m_108; m_10c++)
                if (!strcmp(name, m_classes[m_10c]->m_name))
                    break;
            if (m_10c == m_108)
                m_10c = 0;
        }
        int mode = 1;
        SRecSide* side = NULL;
        if (m_10c < m_108) {
            mode = 0;
            side = m_classes[m_10c];
        }
        bool found = false;
        int first = m_118 = FirstUnit(mode, side, &m_shown);
        do {
            if (c->m_118->m_desc == m_shown) {
                found = true;
                break;
            }
            m_118 = NextUnit(mode, side, m_118, &m_shown);
        } while (m_118 != first);
        if (m_118 != -1) {
            m_state = 1;
            if (m_134) {
                m_134->m_state = !found;
                MenuItem* list = FindByID(0x25050002, m_134, true);
                if (list)
                    *(int*)((char*)list + 0x100) = m_10c;
            }
            if (m_144)
                *(int*)((char*)m_144 + 0x100) = 0;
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
int CPageRecognitionManual::Message(int msg, unsigned int a, unsigned int b)
{ RM_Late2();   // FITTED: emission order (an empty inline defined at the end, itself deferred: end sweep 2, as sh3.exe)
    switch (msg) {
    case 0xaaaa0003:
        if (g_MenuFocus_p3 && m_148) {
            int idx = ((IRecogNamesR*)m_148)->FindName(g_MenuFocus_p3->name);
            if (idx != -1) {
                if (((CSubTargetingR*)g_pSubWeapon)->m_4->GetPart() == idx)
                    ((CMisSelection*)((CSubTargetingR*)g_pSubWeapon)->m_4)->SelectPart(-1, 0, 0);
                else {
                    MenuItem* focus = g_MenuFocus_p3; STAB_DO(if (!m_140) break)   // GA-15
                    float dx = (focus->m_w * 0.5f + focus->m_x) - (m_140->m_w * 0.5f + m_140->m_x);
                    float dy = (focus->m_h * 0.5f + focus->m_y) - (m_140->m_h + m_140->m_y);
                    float scale = m_shown && m_140->m_w != 0.0f ? m_shown->m_length / m_140->m_w : 0.0f;
                    ((CMisSelection*)((CSubTargetingR*)g_pSubWeapon)->m_4)->SelectPart(idx, scale * dx, dy * scale);
                }
            }
        }
        break;
    case 0xaaaa0004:
        if (g_MenuFocus_p3) {
            switch (a) {
            case 0x25040005:
                if (m_134)
                    m_134->m_state = 1;
                break;
            case 0x25040002: {
                MenuItem* sil = FindByID(0x25060003, 0, false);
                if (sil && ++*(int*)((char*)sil + 0x100) >= sil->m_count)
                    *(int*)((char*)sil + 0x100) = 0;
                break;
            }
            case 0x25040003: {
                m_shown = 0;
                int mode = 1;
                SRecSide* side = NULL;
                if (m_10c < m_108) {
                    mode = 0;
                    side = m_classes[m_10c];
                }
                int prev = m_118;
                m_118 = PrevUnit(mode, side, prev, &m_shown);
                if (prev != m_118)
                    ShowClass(m_shown);
                break;
            }
            case 0x25040004:
                StepClass(2);
                break;
            case 0x25050001:
            case 0x25050002:
                if (StepClass(0)) {
                    if (m_134)
                        m_134->m_state = 0;
                    if (m_144)
                        *(int*)((char*)m_144 + 0x100) = 0;
                }
                break;
            case 0x25040001:
                m_state = 0;
                break;
            case 0x25050005:
                m_state = 0;
                break;
            case 0x25050004: {
                m_10c = m_10c == m_108 ? 0 : m_10c + 1;
                MenuItem* list = FindByID(0x25050002, m_134, true);
                if (list)
                    *(int*)((char*)list + 0x100) = m_10c;
                break;
            }
            case 0x25050003: {
                m_10c = m_10c == 0 ? m_108 : m_10c - 1;
                MenuItem* list = FindByID(0x25050002, m_134, true);
                if (list)
                    *(int*)((char*)list + 0x100) = m_10c;
                break;
            }
            }
        }
        break;
    case 0xaaaa0005:
        if (g_MenuFocus_p3 && a == 0x25040006) {
            g_pContactsMgr->SetDisplayInfo(g_pSourceContact, IsTargetShown() ? NULL : m_shown);
            ((CMisSelection*)((CSubTargetingR*)g_pSubWeapon)->m_4)->SelectPart(-1, 0, 0);
        }
        break;
    }
    return MenuGroup::Message(msg, a, b);
} inline void RM_Late() {} inline void RM_Late3(); inline void RM_Late2() { RM_Late3(); } inline void RM_Late3() {}   // FITTED: no code
