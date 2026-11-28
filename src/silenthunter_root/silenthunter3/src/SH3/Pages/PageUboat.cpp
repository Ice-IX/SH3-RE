// PageUboat.cpp -- the "Page uboat" menu page (id 0x07000000, 0x456eb0-0x462340): the
// U-boat equipment screen (slots, torpedo loading, deck gun, flak).  Part of sh3.exe.
// Between patrols the player spends renown here: change boat class (tab 0), conning tower
// type (1), guns (2), torpedo loadout (3, the torpedo page embedded), equipment (4), hull
// coatings and emblem (5).  Every purchase costs renown and advances the career calendar.
// Data: the career tables of gameinfo (boat / gun / torpedo / equipment definitions, read from
// the campaign files elsewhere), g_subAmmoCfg (default loadout per boat and year), and the
// layout files data/menu/cfg/game/conning_barracks_<type>.cfg, damage_<family>.cfg and
// data/menu/cfg/menu/equip_<family>.cfg.  See docs/mechanics/uboat-upgrades-equipment.md.
// TU and class names reconstructed.  The TU starts with the inline members of its list node
// classes (0x456eb0-0x457024, vtables 0x522044.. at the start of its .rdata).
#include "PagesD_ext.h"
#include "PageUboat.h"
#include <io.h>
#include "../../SimData/SimData.h"
#include "PageBarracks.h"
#ifdef CP_ENABLED                           // community-patch options (docs/community-patches/PLAN.md, WP2)
#include "../../CommunityPatches/CPTycho.h"
#else                                       // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_TYCHO(field, vanilla)            vanilla
#define CP_TYCHO_STRING_ID(field, vanilla)  vanilla
#endif
#include "../../Stability/Stability.h"   // (in front of #line 18: no line moves)
#include "../../sh3commands/StabFmt.h"   // UI-12: the localised formats below are checked
STAB_SWITCH(TowerListHighlight, 1)      // SH3B-27
STAB_SWITCH(TowerDefaultGuns, 1)        // SH3B-28
STAB_SWITCH(FlakPairRenownCheck, 1)     // SH3B-29
STAB_SWITCH(EmblemRenownCheck, 1)       // SH3B-30
STAB_SWITCH(SnorkelRefitTime, 1)        // SH3B-32
STAB_SWITCH(BoatInfoVariant, 1)         // SH3B-33
// audit3 (docs/stability/audit3/fixes_sh3.md)
STAB_SWITCH(FixCoatingDisplay, 1)       // A3-G1-35, A3-G1-41
STAB_SWITCH(FixTorpedoStockReroll, 0)   // A3-G1-36 (user decision: default 0, a known exploit)
STAB_SWITCH(FixTorpedoStockLines, 1)    // A3-G1-37
STAB_SWITCH(KeepPrePatrolPurchases, 1)  // A3-G1-38
STAB_SWITCH(FixSnorkelPicture, 0)       // A3-G1-42 (B part)
// A3-G1-42 (A): a missing "Pos" key left pos[] unset: MoveTo with stack garbage on a shown control without bitmap
#define UB_NOPOS(ctl, v) if (StabOn() && !*(v)) { (ctl)->m_state = 0; return; }
// A3-G1-38: set while InitBoat runs behind a LoadCareer (InitBoatLoaded)
static bool s_stabBoatLoaded = false;
// A3-G1-36: what the torpedo stock in m_items was drawn for (patrol, flotilla, year * 12 + month)
static int s_stabStockKey[3] = { -1, -1, -1 };
void StabDoubleClickConsumed();         // A3-G1-10 (SH3/input.cpp)
#line 18
// ---- the career fields used here (view of CCareer, GameShared.h; owner gameinfo.cpp)
struct CUboatBoatDef {                      // 0xdc bytes
    int m_type;                             // +0x00
    int m_year;                             // +0x04
    int m_month;                            // +0x08
    int m_count;                            // +0x0c
    int m_cfg[20][2];                       // +0x10  campaign, version
    int m_b0;                               // +0xb0
    int m_guns[6];                          // +0xb4
    char _pad_cc[0xd8 - 0xcc];
    float m_cost;                           // +0xd8
};
struct CUboatCareer {
    // m_comps, m_curPatrol, m_1d9cf7 (equipment changed), m_flotSel, m_boatType, m_equip[1..6] (gun of
    // slot i, -1 none, -100 n/a), m_compCrew, m_flotList, m_flotillas: CCareer (GameShared.h)
    // (+0x1d9e90 m_upgrades, m_1d9eb8, +0x1d9ec8 m_e0 (emblem file or "NULL"), +0x236328 m_subClassName: CCareer)
    // (+0x1da380 m_lineColors: CCareer)
    char _pad_0[0x1fea04];
    int m_savedBoatType;                    // +0x1fea04
    int m_typeList[0x4d];                   // +0x1fea08  boat type per list line
    struct {
        int m_type;
        int m_year;
        int m_month;
        char _pad_c[0x14 - 0xc];
        float m_0;
    } m_torpInfo[10];                       // +0x1feb3c  0x18 bytes per torpedo type
    CUboatBoatDef m_boatDefs[13];           // +0x1fec2c
    char _pad_1ff758[0x1ff910 - 0x1ff758];
    union {
        struct {
            int m_id;                       // +0x00  0/1 deck guns, 2..5 flak, 6..10 (9: campaign 3 only)
            int m_year;                     // +0x04
            int m_month;                    // +0x08
            char _pad_c[0x1c - 0xc];
            float m_cost;                   // +0x1c
        } m_gunDefs[11];                    // +0x1ff910
        struct {
            char _pad_1ff910[0x1c];
            struct { float m_0; char _pad_4[0x1c]; } m_gunInfo[0x12f2];  // +0x1ff92c  0x20 bytes per gun
        };
    };
    char _pad_22576c[0x22c598 - 0x22576c];  // (+0x225000 m_special: CCareer)
    float m_emblemCost;                     // +0x22c598  (m_special[2].m_renown[0])
    // the flotilla table: CCareer::m_flotillas (GameShared.h)
};
#define UCareer() ((CUboatCareer*)g_pGame->m_sim->m_career)
#define GIU() (g_pGame->m_sim->m_career)
#define FLOT(c, i) ((c)->m_flotillas[i])
#define UFLOT(c) ((c)->m_flotillas[(c)->m_flotList[(c)->m_flotSel] - 0x386])
// String helpers: an inline call computes the name into a temporary before the other
// constructor arguments, so the original reloads the type after GetString.
inline char* GunName(int id) { return g_MenuStrings.GetString(id + 0x4b0); }
inline char* MenuString(int id) { return g_MenuStrings.GetString(id); }

// ---- simulation globals (owners unknown)
extern int g_CampaignMode;                  // 0x5f603c
extern float g_PlayerRenown;                // 0x5f5fac
extern char g_BoatNames[][5][0x100];        // 0x53d2d8 (campaign, version): "SSTypeIIA"...
void SaveCareer();                          // 0x4416c0 (career utilities TU)
void AdvanceCareerDays(int days);                 // 0x445a60 (CareerUtils.cpp)
sAutoList** GetListTail(sAutoList** pp);    // 0x4b7950 (Mission/Logging.cpp)
bool CheckCampaignDate(int side);           // 0x444720 (CareerUtils.cpp; shows the reason when not)
void ArrangeCrewForSide(int side);          // 0x4448b0 (CareerUtils.h)
// The torpedo page (PageTorpedo.h, worker A): only the member called here.
class CPageTorpedo { public:
    void ShowInfo(MenuItem* item, MenuStatBmpArray* bmp, int type);   // 0x40e490
};
__declspec(dllimport) unsigned int Random32();
// Inline copy of RandomFloat (0x417ee0, PageBarracks.cpp).
static inline float RandomRange(float lo, float hi)
{
    if (lo >= hi)
        return hi;
    return (hi - lo) * (Random32() * 2.3283064365386963e-10) + lo;
}
extern int g_subVersion;                    // 0x5f6040

// The boat configurations per campaign: SSubAmmoCfg g_subAmmoCfg (../GameShared.h).

// The torpedo page (PageTorpedo.h, worker A), viewed with the members used here.
struct CTorpPage {
    char _pad_0[0x130];
    int m_tubes[12];                        // +0x130
    int m_slots[23];                        // +0x160
    int m_reserve[4];                       // +0x1bc
    char _pad_1cc[0x258 - 0x1cc];
    MenuItem* m_slotItem[23];               // +0x258
    char _pad_2b4[0x2c4 - 0x2b4];
    MenuStatBmpArray* m_tubeBmp[12];        // +0x2c4
    MenuStatBmpArray* m_slotBmp[23];        // +0x2f4
    MenuStatBmpArray* m_reserveBmp[4];      // +0x350
    char _pad_360[0x368 - 0x360];
    MenuItem* m_368;                        // +0x368  0x40000006
    char _pad_36c[0x704 - 0x36c];
    int m_sel;                              // +0x704  selected slot
    int m_group;                            // +0x708  its group (0 tubes, 1 slots, 2 reserve, -1 none)
    char _pad_70c[0x8f0 - 0x70c];
    MenuItem* m_8f0;                        // +0x8f0  0x40040000
    char _pad_8f4[4];                       // (ShowInfo: CPageTorpedo, 0x40e490)
};
#define TORP() ((CTorpPage*)m_torpPage)
// The page behind an assertion that is `__assume` in the release build (LoadTorpedo).
// FITTED: the assertion's own text is not recoverable; `__assume` leaves an IL marker between the
// inline's parameter and its use, which keeps a pointer that is read once out of the scratch
// rotation (codegen-recipes item 160).
static inline CTorpPage* CheckedTorp(MenuPage* page)
{
    __assume(page);
    return (CTorpPage*)page;
}

// The boat types per campaign: this page's view of game/gameinfo.cpp's g_submarineCfg[4] (0x5fd330, 0xe0 bytes each) from "NbVersion" (+0x18) on.
struct SSubmarineCfg { char _raw[0xe0]; }; extern SSubmarineCfg g_submarineCfg[4]; struct CUboatTypes {
    int m_count;                            // +0x00
    int m_version[6];                       // +0x04
    char m_name[6][0x14];                   // +0x1c
    int m_year[6];                          // +0x94
    int m_month[6];                         // +0xac
    int m_days;                             // +0xc4  days spent switching to it
    char _pad_c8[0xe0 - 0xc8];
};
#define g_UboatTypes ((CUboatTypes *)((char *)g_submarineCfg + 0x18))   // 0x5fd348


// FUNCTION: SH3 0x00456ee0 CUboatItem::IsKindOf (folded with other `id == -1 || IsKindOf` copies)
// FUNCTION: SH3 0x00456ff0 CUboatEquip::CUboatEquip (emitted out of line for ScanEmblems)
// FUNCTION: SH3 0x00456eb0 CUboatItem::CUboatItem
// FUNCTION: SH3 0x00456f10 TNodeList<CUboatItem>::SetCount
// FUNCTION: SH3 0x00456f50 CUboatName::CUboatName
// FUNCTION: SH3 0x00456f80 TNodeList<>::Clear
// FUNCTION: SH3 0x00456fb0 TNodeList<>::Remove
// Not annotated yet (their out-of-line copies are only emitted once the callers that do not
// inline them are written: 0x45b2c0, 0x45c7f0, 0x45ccc0, 0x45d0a0, 0x45a320, Message):
//   0x00456eb0 CUboatItem::CUboatItem, 0x00456f10 TNodeList<CUboatItem>::SetCount,
//   0x00456f50 CUboatName::CUboatName, 0x00456f80 TNodeList<>::Clear (matched when emitted),
//   0x00456fb0 TNodeList<>::Remove, 0x00456ff0 CUboatEquip::CUboatEquip,
//   0x0045a040/0x0045a070 ??_G of CUboatName/CUboatEquip.

// Finds the page's controls.
// FUNCTION: SH3 0x00457030
void CPageUboat::SaveScrollOrigin()
{
    int i;
    for (i = 0; i < 6; i++)
        m_tabs[i] = (MenuRadio*)FindByID(0x7000002 + i, 0, false);
    m_60c = (MenuStatBmpArray*)FindByID(0x7000001, 0, false);
    for (i = 0; i < 2; i++) {
        m_c10[i] = FindByID(0x7000022 + i, 0, false);
        m_c10[i]->m_state = 0;
    }
    m_108 = FindByID(0x7000106, 0, false);
    m_108->m_state = 0;
    m_610 = FindByID(0x7000009, 0, false);
    m_610->m_state = 0;
    for (i = 0; i < 6; i++)
        m_groups[i] = FindByID(0x7010000 + (i << 16), 0, false);
    m_tabs[0]->Check();
    m_638 = 0;
    m_groups[0]->ResetAlpha();
    LinkMenuItemsH(6, true, m_tabs[0], m_tabs[1], m_tabs[2], m_tabs[3], m_tabs[4], m_tabs[5]);
    m_list = (MenuListBox*)FindByID(0x700000a, 0, false);
    m_list->Clear();
    m_list2 = (MenuListBox*)FindByID(0x700000c, 0, false);
    m_list2->Clear();
    m_list2->m_state = 0;
    m_torpPage = (MenuPage*)g_pGame->m_children->sRuntimeInstance::FindByID(0x40000000, 0, 0);
    m_644 = (MenuButton*)FindByID(0x700000b, 0, false);
    m_644->m_state = 0;
    m_644->m_stateFrame2[0] = 2;
    m_644->m_stateFrame2[1] = 2;
    m_644->m_stateFrame2[2] = 2;
    m_644->m_stateFrame2[3] = 2;
    m_658 = true;
    m_6b8 = FindByID(0x7000119, 0, false);
    m_6bc[0] = 0;
    m_6b8->m_text = m_6bc;
    m_a74 = FindByID(0x7000026, 0, false);
    m_9fc[0] = 0;
    m_a74->m_text = m_9fc;
    m_a7c = (MenuControl*)FindByID(0x7000024, 0, false);
    m_aa0 = FindByID(0x7000040, 0, false);
    m_aa0->m_state = 0;
    m_aa4 = FindByID(0x7000041, 0, false);
    m_aa4->m_state = 0;
    m_aa8 = FindByID(0x7000042, 0, false);
    m_aa8->m_state = 0;
    for (i = 0; i < 7; i++) {
        m_slots[i] = (MenuStatBmpArray*)FindByID(0x700000d + i, 0, false);
        m_equip[i] = (MenuStatBmpArray*)FindByID(0x7000014 + i, 0, false);
    }
    m_equip[7] = (MenuStatBmpArray*)FindByID(0x700001b, 0, false);
    for (i = 0; i < 8; i++) {
        m_a80[i] = FindByID(0x7000027 + i, 0, false);
        m_a80[i]->m_state = 0;
    }
    m_c18 = FindByID(0x7000025, 0, false);
    m_c1c[0] = 0;
    m_c18->m_text = m_c1c;
    m_6b0 = FindByID(0x700001c, 0, false);
    m_6b4 = FindByID(0x700001d, 0, false);
    m_6b4->m_state = 0;
    m_bfc = FindByID(0x700001f, 0, false);
    m_c00 = (MenuControl*)FindByID(0x700001e, 0, false);
    m_c04 = (MenuScrollText*)FindByID(0x7000021, 0, false);
    m_c04->m_format = 0x10;
    m_c08 = -1;
    m_c0c = false;
    m_a78 = FindByID(0x7000030, 0, false);
    LinkMenuItemsH(2, true, m_644, m_6b0);
    LinkMenuItemsV(2, true, m_tabs[0], m_6b0);
    MenuGroup::SaveScrollOrigin();
}

// The first enabled, selected slot button (1..6), or -1.
// FUNCTION: SH3 0x00457420
int CPageUboat::FindSelectedSlot()
{
    for (int i = 1; i < 7; i++) {
        if (m_slots[i]->m_state == 1 && m_slots[i]->m_current == 2)
            return i;
    }
    return -1;
}

// Highlights slot button `sel' (bitmap frame 2 = selected) and drops the highlight of the
// others back to frame 0.  Frame 3 marks a slot that cannot be used and is left alone.
// FUNCTION: SH3 0x00457460
void CPageUboat::SelectSlot(int sel)
{
    int i;
    for (i = 0; i < sel; i++) {
        if (m_slots[i]->m_current == 2)
            m_slots[i]->m_current = 0;
    }
    for (i = sel + 1; i < 7; i++) {
        if (m_slots[i]->m_current == 2)
            m_slots[i]->m_current = 0;
    }
    if (m_slots[sel]->m_current != 3)
        m_slots[sel]->m_current = 2;
}

// The same for the eight equipment buttons; a deselected button goes back to frame 0 when the
// career has something installed in that equipment group (m_upgrades[i] > 0), else to frame 3.
// FUNCTION: SH3 0x004574f0
void CPageUboat::SelectEquip(int sel)
{
    int i;
    for (i = 0; i < sel; i++) {
        if (m_equip[i]->m_current == 2)
            m_equip[i]->m_current = GIU()->m_upgrades[i] > 0 ? 0 : 3;
    }
    for (i = sel + 1; i < 8; i++) {
        if (m_equip[i]->m_current == 2)
            m_equip[i]->m_current = GIU()->m_upgrades[i] > 0 ? 0 : 3;
    }
    if (m_equip[sel]->m_current != 3)
        m_equip[sel]->m_current = 2;
}

// Drops the selections of both list boxes and empties / hides the second (item) list.
// FUNCTION: SH3 0x004575d0
void CPageUboat::ClearLists()
{
    m_list->m_sel = -1;
    m_list2->m_sel = -1;
    m_list2->Clear();
    m_list2->m_state = 0;
}

// Resets the page to its empty state when it is (re)opened: lists cleared, the equipment
// candidate lists freed, slot highlights and equipment buttons / graph markers hidden.
// FUNCTION: SH3 0x00457610
void CPageUboat::LoadState()
{
    int i;
    m_list->Clear();
    m_list2->Clear();
    m_list2->m_state = 0;
    m_610->m_state = 0;
    m_108->m_state = 0;
    for (i = 0; i < 3; i++) {
        m_678[i].Clear();
        m_be4[i].Clear();
    }
    for (i = 0; i < 8; i++)   // SH3B-35: m_bac[7] is its own list now (sh3.exe cleared it as m_be4[0] above)
        m_bac[i].Clear();
    for (i = 0; i < 7; i++) {
        if (m_slots[i]->m_current != 3)
            m_slots[i]->m_current = 0;
    }
    for (i = 0; i < 8; i++) {
        m_equip[i]->m_state = 0;
        m_a80[i]->m_state = 0;
    }
}

// The equipment table (0x3708 bytes per group, CGameInfo+0x2105d8): its first int is the
// first type id of the group.
#define EQFIRST(c, g) ((c)->m_equipCfg[4 + (g)].m_nameIdx[0])

// Shows the picture of equipment item i (4 radar, 5 radar warning receiver, 7 snorkel).
// FUNCTION: SH3 0x00457840
void CPageUboat::UpdateEquip(int i)
{
    if (i == 4) {
        m_aa0->Free();
        m_aa0->Alloc(1);
        CIniFile ini(NULL, false);
        CIniFile* cfg = &ini;
        char section[32];
        char key[20];
        char path[100];
        char file[0x100];
        float pos[4];
        float uv[4];
        sprintf(path, "data/menu/cfg/game/conning_barracks_%d.cfg", GIU()->m_boatType);
        cfg->CreateIniData(path);
        sprintf(section, "RadarAntenna");
        int k = GIU()->m_upgrades[4] - EQFIRST(GIU(), 0);
        sprintf(key, "Pos%d", k);
        char* v = cfg->GetPrivateProfileStringPtr(section, key, "");
        UB_NOPOS(m_aa0, v)   // A3-G1-42 (A)
        sscanf(v, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_aa0->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
        sprintf(key, "Mat%d %d", k, 0);
        cfg->GetPrivateProfileString(section, key, "", file, 0xff);
        sprintf(key, "Crop%d %d", k, 0);
        char* c = cfg->GetPrivateProfileStringPtr(section, key, "");
        if (*c == 0) {
            uv[0] = 0;
            uv[1] = 0;
            uv[2] = 1.0f;
            uv[3] = 1.0f;
        } else
            sscanf(c, "%g,%g,%g,%g", &uv[0], &uv[1], &uv[2], &uv[3]);
        ((MenuControl*)m_aa0)->SetBitmapChecked(0, file, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
        m_aa0->m_state = 1;
    } else if (i == 5) {
        m_aa4->Free();
        m_aa4->Alloc(1);
        m_aa4->m_state = 1;
        CIniFile ini(NULL, false);
        CIniFile* cfg = &ini;
        char section[32];
        char key[20];
        char path[100];
        char file[0x100];
        float pos[4];
        float uv[4];
        sprintf(path, "data/menu/cfg/game/conning_barracks_%d.cfg", GIU()->m_boatType);
        cfg->CreateIniData(path);
        sprintf(section, "RadarWarningReceiver");
        int k = GIU()->m_upgrades[5] - EQFIRST(GIU(), 1);
        sprintf(key, "Pos%d", k);
        char* v = cfg->GetPrivateProfileStringPtr(section, key, "");
        UB_NOPOS(m_aa4, v)   // A3-G1-42 (A)
        sscanf(v, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_aa4->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
        sprintf(key, "Mat%d %d", k, 0);
        cfg->GetPrivateProfileString(section, key, "", file, 0xff);
        sprintf(key, "Crop%d %d", k, 0);
        char* c = cfg->GetPrivateProfileStringPtr(section, key, "");
        if (*c == 0) {
            uv[0] = 0;
            uv[1] = 0;
            uv[2] = 1.0f;
            uv[3] = 1.0f;
        } else
            sscanf(c, "%g,%g,%g,%g", &uv[0], &uv[1], &uv[2], &uv[3]);
        ((MenuControl*)m_aa4)->SetBitmapChecked(0, file, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
    } else if (i == 7) {
        m_aa8->Free();
        m_aa8->Alloc(1);
        CIniFile ini(NULL, false);
        CIniFile* cfg = &ini;
        char section[32];
        char key[20];
        char path[100];
        char file[0x100];
        float pos[4];
        float uv[4];
        sprintf(path, "data/menu/cfg/game/damage_%d.cfg", g_CampaignMode);
        cfg->CreateIniData(path);
        sprintf(section, "Snorkel");
        int k = GIU()->m_upgrades[7] - EQFIRST(GIU(), 3);
        sprintf(key, "Pos%d", k);
        char* v = cfg->GetPrivateProfileStringPtr(section, key, "");
        // A3-G1-42 (B, FixSnorkelPicture): the stock [Snorkel] section has the keys "Pos", "Mat 0", "Crop 0" (no
        // item number), so the numbered keys never match and the picture never shows
        bool plain = false;
        if (!*v && STAB_FIX(FixSnorkelPicture)) {
            sprintf(key, "Pos");
            v = cfg->GetPrivateProfileStringPtr(section, key, "");
            plain = true;
        }
        UB_NOPOS(m_aa8, v)   // A3-G1-42 (A)
        sscanf(v, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_aa8->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
        sprintf(key, "Mat%d %d", k, 0);
        if (plain)
            sprintf(key, "Mat 0");
        cfg->GetPrivateProfileString(section, key, "", file, 0xff);
        sprintf(key, "Crop%d %d", k, 0);
        if (plain)
            sprintf(key, "Crop 0");
        char* c = cfg->GetPrivateProfileStringPtr(section, key, "");
        if (*c == 0) {
            uv[0] = 0;
            uv[1] = 0;
            uv[2] = 1.0f;
            uv[3] = 1.0f;
        } else
            sscanf(c, "%g,%g,%g,%g", &uv[0], &uv[1], &uv[2], &uv[3]);
        ((MenuControl*)m_aa8)->SetBitmapChecked(0, file, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
        m_aa8->m_state = 1;
    }
}

// Marks equipment button i selected and installs item e (its type id) in the career's
// equipment table (m_upgrades[i]), then refreshes its picture on the boat drawing.
// FUNCTION: SH3 0x00457e50
void CPageUboat::SetEquip(int i, CUboatEquip* e)
{
    m_equip[i]->m_current = 2;
    m_equip[i]->m_state = 1;
    m_equip[i]->m_focusable = 1;
    GIU()->m_upgrades[i] = e->m_type;
    UpdateEquip(i);
}

// Shows control group `sel' (one per tab, ids 0x07010000 + (sel << 16)) and hides the others.
// FUNCTION: SH3 0x00457eb0
void CPageUboat::ShowGroup(int sel)
{
    int i;
    for (i = 0; i < sel; i++)
        m_groups[i]->Refresh();
    for (i = sel + 1; i < 6; i++)
        m_groups[i]->Refresh();
    m_groups[sel]->ResetAlpha();
}

// Shows tab `sel' as pressed (focus mode 3) and the other five tabs as normal buttons.
// FUNCTION: SH3 0x00457f10
void CPageUboat::PressTab(int sel)
{
    int i;
    for (i = 0; i < sel; i++)
        m_tabs[i]->m_focusable = 1;
    for (i = sel + 1; i < 6; i++)
        m_tabs[i]->m_focusable = 1;
    m_tabs[sel]->m_focusable = 3;
}

// The context every list of this page is filtered by: the boat family (g_CampaignMode, the
// "campaign" index of the boat tables), its version, and the career's current date (year from
// g_startYear; the month is looked up in the flotilla's date table but always ends up as
// g_startMonth).
// FUNCTION: SH3 0x00457f90
void CPageUboat::GetStartInfo(int* campaign, int* version, int* year, int* month)
{
    *campaign = g_CampaignMode;
    *version = g_subVersion;
    *year = g_startYear;
    for (int i = 0; i < UFLOT(GIU()).m_nbDate; i++) {
        if (UFLOT(GIU()).m_date[i] == *year)
            *month = UFLOT(GIU()).m_month[i];
    }
    if (*month != g_startMonth)
        *month = g_startMonth;
}

// Fills the boat list with every boat type (family i, version j) that is in service at the
// current date and that the player's flotilla operates, and selects the boat the player has.
// m_c08 remembers the selected line.
// FUNCTION: SH3 0x00458090
void CPageUboat::FillBoatList()
{
    int campaign, version, year, month;
    GetStartInfo(&campaign, &version, &year, &month);
    int n = 0;
    int sel = -1;
    if (GIU()->m_flotList[GIU()->m_flotSel] != -1) {
        for (int i = 0; i < 4; i++) {
            for (int j = 0; j < g_UboatTypes[i].m_count; j++) {
                if (g_UboatTypes[i].m_year[j] < year
                    || g_UboatTypes[i].m_month[j] <= month && g_UboatTypes[i].m_year[j] == year) {
                    int f = GIU()->m_flotList[GIU()->m_flotSel] - 0x386;
                    for (int k = 0; k < FLOT(GIU(), f).m_nbUboats; k++) {
                        if (FLOT(GIU(), f).m_uboat[k] == i) {
                            m_list->AddItem(g_UboatTypes[i].m_name[j]);
                            if (campaign == i && version == g_UboatTypes[i].m_version[j])
                                sel = n;
                            n++;
                        }
                    }
                }
            }
        }
        if (m_list->m_numItems != 0) {
            m_list->SetSelection(sel);
            m_c08 = sel;
        }
        if (sel == -1)
            m_list->m_sel = -1;
    }
}

// Index of the current boat (family g_CampaignMode, version g_subVersion) in the per-boat
// default loadout table g_subAmmoCfg (12 entries), or -1.
// FUNCTION: SH3 0x00458280
int CPageUboat::FindRoomCfg()
{
    int version = g_subVersion;
    int campaign = g_CampaignMode;
    for (int i = 0; i < 12; i++) {
        if (g_subAmmoCfg[i].m_type == campaign && g_subAmmoCfg[i].m_version == version)
            return i;
    }
    return -1;
}

// The conning tower / deck layout type of the boat (m_boatType, the <type> of the
// conning_barracks_<type>.cfg files).  With `reset' it becomes the default of the boat for the
// current year (first entry of the year's row in g_subAmmoCfg); the value is also kept in
// m_savedBoatType so Refresh can restore it.
// FUNCTION: SH3 0x004582c0
void CPageUboat::UpdateBoatType(bool reset)
{
    int campaign, version, year, month;
    GetStartInfo(&campaign, &version, &year, &month);
    int cfg = FindRoomCfg(); STAB_RET(cfg < 0)   // SH3B-26: boat not in g_subAmmoCfg: keep the current values
    if (reset)
        GIU()->m_boatType = g_subAmmoCfg[cfg].m_guns[STAB_SEL(StabClamp(year - g_subAmmoCfg[cfg].m_year[0], 0, StabClamp(g_subAmmoCfg[cfg].m_nbYears, 1, 10) - 1), year - g_subAmmoCfg[cfg].m_year[0])][0];   // SH3B-26: year row clamped to the table
    UCareer()->m_savedBoatType = GIU()->m_boatType;
    m_boatType = GIU()->m_boatType;
}

// Fills the list with the conning tower types (m_boatDefs, 13 entries) available at the current
// date for this boat family / version.  The line to select: the installed type, or, at the
// very start of a career (m_658 set, no patrol yet), the default type of the type's own year.
// m_typeList maps list lines back to type ids.
// FUNCTION: SH3 0x00458370
void CPageUboat::FillTypeList()
{
    int campaign, version, year, month;
    GetStartInfo(&campaign, &version, &year, &month);
    int n = 0;
    int cfg = FindRoomCfg();
    for (int i = 0; i < 13; i++) {
        if (UCareer()->m_boatDefs[i].m_year < year
            || UCareer()->m_boatDefs[i].m_month <= month && UCareer()->m_boatDefs[i].m_year == year) {
            for (int k = 0; k < UCareer()->m_boatDefs[i].m_count; k++) {
                if (UCareer()->m_boatDefs[i].m_cfg[k][0] == campaign
                    && UCareer()->m_boatDefs[i].m_cfg[k][1] == version) {
                    m_list->AddItemID(UCareer()->m_boatDefs[i].m_type + 0x4c4);
                    if (!m_658) {
                        if (GIU()->m_boatType == UCareer()->m_boatDefs[i].m_type)
                            m_list->SetSelection(n);
                    } else if (GIU()->m_curPatrol != 0) {
                        if (GIU()->m_boatType == UCareer()->m_boatDefs[i].m_type)
                            m_list->SetSelection(n);
                    } else if (STAB_FIX(TowerListHighlight)) {
                        // SH3B-27 (B, TowerListHighlight): highlight the fitted tower (m_boatType, set to the year's
                        // default by SetCampaignDate); the original looked up each tower's own introduction year
                        if (GIU()->m_boatType == UCareer()->m_boatDefs[i].m_type)
                            m_list->SetSelection(n);
                    } else {
                        if (STAB_SEL(cfg >= 0 && (unsigned int)(UCareer()->m_boatDefs[i].m_year - 1939) < 10, true) && g_subAmmoCfg[cfg].m_guns[UCareer()->m_boatDefs[i].m_year - 1939][0] == UCareer()->m_boatDefs[i].m_type)   // SH3B-26
                            m_list->SetSelection(n);
                    }
                    UCareer()->m_typeList[n] = UCareer()->m_boatDefs[i].m_type;
                    n++;
                }
            }
        }
    }
}

// Finds the crew station `value' in the compartment table of the boat family (11 compartments,
// each a list of station ids): *a = the compartment's type, *b = the station's index in it;
// both -1 when the boat has no such station.  Guns and special equipment each have one (gun
// slot 1: 0x18, slots 2/6: 0x1a, 3/5: 0x1b, 4: 0x1c; ResetCrewSlots lists the equipment ones),
// which this page enables (the station id) or disables (-1 not installed, -100 not
// available on this boat) in the career's m_compCrew table.
// FUNCTION: SH3 0x00458570
void CPageUboat::FindCrewValue(int* a, int* b, int value)
{
    for (*a = 0; *a < 11; (*a)++) {
        for (*b = 0; *b < GIU()->m_comps[g_CampaignMode][*a].m_count; (*b)++) {
            if (GIU()->m_comps[g_CampaignMode][*a].m_slots[*b] == value) {
                *a = GIU()->m_comps[g_CampaignMode][*a].m_type;
                return;
            }
        }
    }
    *a = -1;
    *b = -1;
}

// Sets m_upgrades[10] / [11] (seen as m_1d9eb8[0..1]; GameShared.h names them ALB and TAR,
// presumably the Alberich / Tarnmatte hull coatings) to columns 8 and 9 of the year's default row in g_subAmmoCfg, -1 when
// the default is negative; m_1d9eb8[2..3] become -100.
// FUNCTION: SH3 0x00458670
void CPageUboat::ResetEquipDefaults()
{
    int cfg = FindRoomCfg(); STAB_RET(cfg < 0)   // SH3B-26
    int campaign, version, year, month;
    GetStartInfo(&campaign, &version, &year, &month);
    GIU()->m_1d9eb8[0] = -100;
    GIU()->m_1d9eb8[1] = -100;
    GIU()->m_1d9eb8[2] = -100;
    GIU()->m_1d9eb8[3] = -100;
    int y = STAB_SEL(StabClamp(year - g_subAmmoCfg[cfg].m_year[0], 0, StabClamp(g_subAmmoCfg[cfg].m_nbYears, 1, 10) - 1), year - g_subAmmoCfg[cfg].m_year[0]);   // SH3B-26
    if (g_subAmmoCfg[cfg].m_upgrades[y][8] >= 0)
        GIU()->m_1d9eb8[0] = g_subAmmoCfg[cfg].m_upgrades[y][8];
    else
        GIU()->m_1d9eb8[0] = -1;
    if (g_subAmmoCfg[cfg].m_upgrades[y][9] >= 0)
        GIU()->m_1d9eb8[1] = g_subAmmoCfg[cfg].m_upgrades[y][9];
    else
        GIU()->m_1d9eb8[1] = -1;
}

// Resets the crew slot table and the equipment of the boat to the defaults of the start year.
// Engine / hull levels (m_upgrades[0], [1]) come straight from the year's g_subAmmoCfg row;
// each special equipment group 2..7 also enables or disables its crew station (group 2:
// stations 4 and 0x2b, 3: 0x29, 4 (radar): 6 and 3, 5 (radar warning): 0x28, 6: 0x2a,
// 7 (snorkel): 0x19).  A negative default means "not fitted" (-1).
// FUNCTION: SH3 0x004587a0
void CPageUboat::ResetCrewSlots()
{
    int cfg = FindRoomCfg(); STAB_RET(cfg < 0)   // SH3B-26
    int campaign, version, year, month;
    GetStartInfo(&campaign, &version, &year, &month);
    int c, j;
    for (c = 0; c < 11; c++) {
        for (j = 0; j < 15; j++)
            GIU()->m_compCrew[c][j] = -100;
        for (j = 0; j < GIU()->m_comps[campaign][c].m_count; j++)
            GIU()->m_compCrew[c][j] = GIU()->m_comps[campaign][GIU()->m_comps[campaign][c].m_type].m_slots[j];
    }
    int y = STAB_SEL(StabClamp(year - g_subAmmoCfg[cfg].m_year[0], 0, StabClamp(g_subAmmoCfg[cfg].m_nbYears, 1, 10) - 1), year - g_subAmmoCfg[cfg].m_year[0]);   // SH3B-26
    if (g_subAmmoCfg[cfg].m_upgrades[y][0] >= 0)
        GIU()->m_upgrades[0] = g_subAmmoCfg[cfg].m_upgrades[y][0];
    else
        GIU()->m_upgrades[0] = -1;
    if (g_subAmmoCfg[cfg].m_upgrades[y][1] >= 0)
        GIU()->m_upgrades[1] = g_subAmmoCfg[cfg].m_upgrades[y][1];
    else
        GIU()->m_upgrades[1] = -1;
    int a, b;
    b = -1;
    a = -1;
    FindCrewValue(&a, &b, 4);
    if (a != -1 && b != -1) {
        if (g_subAmmoCfg[cfg].m_upgrades[y][2] >= 0) {
            GIU()->m_compCrew[a][b] = 4;
            GIU()->m_upgrades[2] = g_subAmmoCfg[cfg].m_upgrades[y][2];
        } else {
            GIU()->m_compCrew[a][b] = -1;
            GIU()->m_upgrades[2] = -1;
        }
        FindCrewValue(&a, &b, 0x2b);
        STAB_DO(if (a != -1 && b != -1) GIU()->m_compCrew[a][b] = (g_subAmmoCfg[cfg].m_upgrades[y][2] < 0 ? g_subAmmoCfg[cfg].m_upgrades[y][2] : 0x2b)) STAB_ORIG(GIU()->m_compCrew[a][b] = g_subAmmoCfg[cfg].m_upgrades[y][2] < 0 ? g_subAmmoCfg[cfg].m_upgrades[y][2] : 0x2b)   // SH3B-25: station 0x2b missing: m_compCrew[-1][-1]
    } else if (g_subAmmoCfg[cfg].m_upgrades[y][2] < 0)
        GIU()->m_upgrades[2] = -1;
    FindCrewValue(&a, &b, 0x29);
    if (a != -1 && b != -1) {
        if (g_subAmmoCfg[cfg].m_upgrades[y][3] < 0) {
            GIU()->m_compCrew[a][b] = -1;
            GIU()->m_upgrades[3] = -1;
        } else {
            GIU()->m_compCrew[a][b] = 0x29;
            GIU()->m_upgrades[3] = g_subAmmoCfg[cfg].m_upgrades[y][3];
        }
    } else if (g_subAmmoCfg[cfg].m_upgrades[y][3] < 0)
        GIU()->m_upgrades[3] = -1;
    FindCrewValue(&a, &b, 6);
    if (a != -1 && b != -1) {
        if (g_subAmmoCfg[cfg].m_upgrades[y][4] < 0) {
            GIU()->m_compCrew[a][b] = -1;
            GIU()->m_upgrades[4] = -1;
        } else {
            GIU()->m_compCrew[a][b] = 6;
            GIU()->m_upgrades[4] = g_subAmmoCfg[cfg].m_upgrades[y][4];
        }
        FindCrewValue(&a, &b, 3);
        STAB_DO(if (a != -1 && b != -1) GIU()->m_compCrew[a][b] = (g_subAmmoCfg[cfg].m_upgrades[y][4] < 0 ? g_subAmmoCfg[cfg].m_upgrades[y][4] : 3)) STAB_ORIG(GIU()->m_compCrew[a][b] = g_subAmmoCfg[cfg].m_upgrades[y][4] < 0 ? g_subAmmoCfg[cfg].m_upgrades[y][4] : 3)   // SH3B-25: station 3 missing
    } else if (g_subAmmoCfg[cfg].m_upgrades[y][4] < 0)
        GIU()->m_upgrades[4] = -1;
    FindCrewValue(&a, &b, 0x28);
    if (a != -1 && b != -1) {
        if (g_subAmmoCfg[cfg].m_upgrades[y][5] < 0) {
            GIU()->m_compCrew[a][b] = -1;
            GIU()->m_upgrades[5] = -1;
        } else {
            GIU()->m_compCrew[a][b] = 0x28;
            GIU()->m_upgrades[5] = g_subAmmoCfg[cfg].m_upgrades[y][5];
        }
    } else if (g_subAmmoCfg[cfg].m_upgrades[y][5] < 0)
        GIU()->m_upgrades[5] = -1;
    FindCrewValue(&a, &b, 0x2a);
    if (a != -1 && b != -1) {
        if (g_subAmmoCfg[cfg].m_upgrades[y][6] < 0) {
            GIU()->m_compCrew[a][b] = -1;
            GIU()->m_upgrades[6] = -1;
        } else {
            GIU()->m_compCrew[a][b] = 0x2a;
            GIU()->m_upgrades[6] = g_subAmmoCfg[cfg].m_upgrades[y][6];
        }
    } else if (g_subAmmoCfg[cfg].m_upgrades[y][6] < 0)
        GIU()->m_upgrades[6] = -1;
    FindCrewValue(&a, &b, 0x19);
    if (a != -1 && b != -1) {
        if (g_subAmmoCfg[cfg].m_upgrades[y][7] < 0) {
            GIU()->m_compCrew[a][b] = -1;
            GIU()->m_upgrades[7] = -1;
        } else {
            GIU()->m_compCrew[a][b] = 0x19;
            GIU()->m_upgrades[7] = g_subAmmoCfg[cfg].m_upgrades[y][7];
        }
    } else if (g_subAmmoCfg[cfg].m_upgrades[y][7] < 0)
        GIU()->m_upgrades[7] = -1;
}

// Enables slot button i and books its crew position.  m_equip[i] >= 0: a gun is mounted, its
// station is enabled; -1: the slot exists but is empty (button frame 3), the station is freed
// unless the paired slot (2/6, 3/5 share one station) still has a gun; -100: the boat has no
// such slot, button hidden and the station marked unavailable.
// a/b declared first and m_slots[i] read per branch (no slot local) give the original's 8-byte frame and registers;
// FUNCTION: SH3 0x00458ec0 (fableA3: the six arms of the -100 switch written out per case as in the -1 switch; c2 merges the
// equal arms 3 / 5 and 2 / 6 again, but the -100 constant is counted in each: it is coloured before `a' and takes eax as in
// sh3.exe (codegen-recipes item 153's per-arm count; with `case 3: case 5:' labels sharing one arm a had eax, 235 bytes).)
void CPageUboat::UpdateGun(int i)
{
    int a = -1;
    int b = -1;
    int gun = GIU()->m_equip[i];
    if (gun >= 0) {
        m_slots[i]->m_state = 1;
        switch (i) {
        case 1:
            FindCrewValue(&a, &b, 0x18);
            if (a != -1 && b != -1)
                GIU()->m_compCrew[a][b] = 0x18;
            return;
        case 2:
        case 6:
            FindCrewValue(&a, &b, 0x1a);
            if (a != -1 && b != -1)
                GIU()->m_compCrew[a][b] = 0x1a;
            return;
        case 3:
        case 5:
            FindCrewValue(&a, &b, 0x1b);
            if (a != -1 && b != -1)
                GIU()->m_compCrew[a][b] = 0x1b;
            return;
        case 4:
            FindCrewValue(&a, &b, 0x1c);
            if (a != -1 && b != -1)
                GIU()->m_compCrew[a][b] = 0x1c;
            return;
        }
    } else if (gun == -1) {
        m_slots[i]->m_state = 1;
        m_slots[i]->m_current = 3;
        switch (i) {
        case 1:
            FindCrewValue(&a, &b, 0x18);
            if (a != -1 && b != -1)
                GIU()->m_compCrew[a][b] = -1;
            return;
        case 2:
            FindCrewValue(&a, &b, 0x1a);
            if (a != -1 && b != -1 && GIU()->m_equip[2] == -1 && GIU()->m_equip[6] == -1)
                GIU()->m_compCrew[a][b] = -1;
            return;
        case 3:
            FindCrewValue(&a, &b, 0x1b);
            if (a != -1 && b != -1 && GIU()->m_equip[3] == -1 && GIU()->m_equip[5] == -1)
                GIU()->m_compCrew[a][b] = -1;
            return;
        case 4:
            FindCrewValue(&a, &b, 0x1c);
            if (a != -1 && b != -1)
                GIU()->m_compCrew[a][b] = -1;
            return;
        case 5:
            FindCrewValue(&a, &b, 0x1b);
            if (a != -1 && b != -1 && GIU()->m_equip[3] == -1 && GIU()->m_equip[5] == -1)
                GIU()->m_compCrew[a][b] = -1;
            return;
        case 6:
            FindCrewValue(&a, &b, 0x1a);
            if (a != -1 && b != -1 && GIU()->m_equip[2] == -1 && GIU()->m_equip[6] == -1)
                GIU()->m_compCrew[a][b] = -1;
            return;
        }
    } else {
        m_slots[i]->m_state = 0;
        switch (i) {
        case 1:
            FindCrewValue(&a, &b, 0x18);
            if (a != -1 && b != -1 && GIU()->m_equip[i] == -100)
                GIU()->m_compCrew[a][b] = -100;
            return;
        case 2:
            FindCrewValue(&a, &b, 0x1a);
            if (a != -1 && b != -1 && GIU()->m_equip[2] == -100 && GIU()->m_equip[6] == -100)
                GIU()->m_compCrew[a][b] = -100;
            return;
        case 3:
            FindCrewValue(&a, &b, 0x1b);
            if (a != -1 && b != -1 && GIU()->m_equip[3] == -100 && GIU()->m_equip[5] == -100)
                GIU()->m_compCrew[a][b] = -100;
            return;
        case 4:
            FindCrewValue(&a, &b, 0x1c);
            if (a != -1 && b != -1 && GIU()->m_equip[i] == -100)
                GIU()->m_compCrew[a][b] = -100;
            return;
        case 5:
            FindCrewValue(&a, &b, 0x1b);
            if (a != -1 && b != -1 && GIU()->m_equip[3] == -100 && GIU()->m_equip[5] == -100)
                GIU()->m_compCrew[a][b] = -100;
            return;
        case 6:
            FindCrewValue(&a, &b, 0x1a);
            if (a != -1 && b != -1 && GIU()->m_equip[2] == -100 && GIU()->m_equip[6] == -100)
                GIU()->m_compCrew[a][b] = -100;
            return;
        }
    }
}

// Loads the picture of the gun installed on slot i (conning_barracks_<type>.cfg).  The cfg
// section is the slot's mount name (M01 deck gun; A01/A02, S01..S03 the flak positions); each of
// its Nb entries has GunIdx<k> (the gun id it shows), Pos<k> (x, y, w, h on the page) and four
// Mat<k> <j> / Crop<k> <j> bitmaps (one per button state).  Not used for boat family 3.
// FUNCTION: SH3 0x00459410
void CPageUboat::LoadGunPicture(int i)
{
    char names[7][5] = {"", "M01", "A01", "A02", "S01", "S02", "S03"};
    CIniFile ini(NULL, false);
    CIniFile* cfg = &ini;
    char section[12];
    char key[12];
    char path[100];
    char file[0x100];
    float pos[4];
    float uv[4];
    sprintf(path, "data/menu/cfg/game/conning_barracks_%d.cfg", GIU()->m_boatType);
    cfg->CreateIniData(path);
    sprintf(section, names[i]);
    sprintf(key, "Nb");
    int n = cfg->GetPrivateProfileInt(section, key, -1);
    for (int k = 0; k < n; k++) {
        sprintf(key, "GunIdx%d", k);
        if (cfg->EntryExists(section, key)
            && cfg->GetPrivateProfileInt(section, key, -1) == GIU()->m_equip[i]
            && g_CampaignMode != 3) {
            sprintf(key, "Pos%d", k);
            char* v = cfg->GetPrivateProfileStringPtr(section, key, "");
            sscanf(v, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
            m_slots[i]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
            m_slots[i]->Free();
            if (i >= 0) m_slots[i]->Alloc(4); else m_slots[i]->Alloc(4); // FITTED: identical arms, +1 IL reference of i (codegen-recipes item 63)
            for (int j = 0; j < 4; j++) {
                sprintf(key, "Mat%d %d", k, j);
                cfg->GetPrivateProfileString(section, key, "", file, 0xff);
                sprintf(key, "Crop%d %d", k, j);
                char* c = cfg->GetPrivateProfileStringPtr(section, key, "");
                if (*c == 0) {
                    uv[0] = 0;
                    uv[1] = 0;
                    uv[2] = 1.0f;
                    uv[3] = 1.0f;
                } else
                    sscanf(c, "%g,%g,%g,%g", &uv[0], &uv[1], &uv[2], &uv[3]);
                m_slots[i]->SetBitmapChecked(j, file, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
            }
        }
    }
}

// Places the boat's emblem on the conning tower drawing: position "PozEmblem" of section [CT]
// in conning_barracks_<type>.cfg (type -1: the installed tower), bitmap = the career's emblem
// file (m_e0, "NULL" for none).
// FUNCTION: SH3 0x00459740
void CPageUboat::ShowEmblem(int type)
{
    CIniFile ini(NULL, false);
    CIniFile* cfg = &ini;
    char section[12];
    char key[12];
    char path[100];
    float pos[2];
    if (type == -1)
        sprintf(path, "data/menu/cfg/game/conning_barracks_%d.cfg", GIU()->m_boatType);
    else
        sprintf(path, "data/menu/cfg/game/conning_barracks_%d.cfg", type);
    cfg->CreateIniData(path);
    sprintf(section, "CT");
    sprintf(key, "PozEmblem");
    char* v = cfg->GetPrivateProfileStringPtr(section, key, "");
    sscanf(v, "%g,%g", &pos[0], &pos[1]);
    m_a7c->MoveTo(pos[0], pos[1], 10.0f, 10.0f, 0);
    m_a7c->Free();
    m_a7c->Alloc(1);
    if (strcmp(GIU()->m_e0[0], "NULL") != 0)
        m_a7c->SetBitmapChecked(0, GIU()->m_e0[0], 0x40, 5, 0xfffffffe, 0, 0, 1.0f, 1.0f);
}

// Shows equipment button i according to its crew station `value': normal when the station is
// enabled and something is installed; hidden when the boat cannot carry it (-100); otherwise
// greyed (frame 3), and visible only if there is something to buy (candidates in m_bac[i]) or
// installed.
// FUNCTION: SH3 0x004598b0
void CPageUboat::UpdateEquipButton(int value, int i)
{
    int a = -1;
    int b = -1;
    FindCrewValue(&a, &b, value);
    if (a != -1 && b != -1) {
        int v = GIU()->m_compCrew[a][b];
        if (v == value && GIU()->m_upgrades[i] >= 0) {
            m_equip[i]->m_current = 0;
            m_equip[i]->m_state = 1;
            m_equip[i]->m_focusable = 1;
            return;
        }
        if (v != -1 && (GIU()->m_upgrades[i] != -1 || v == -100)) {
            if (GIU()->m_compCrew[a][b] == -100)
                m_equip[i]->m_state = 0;
            return;
        }
        m_equip[i]->m_current = 3;
        if (m_bac[i].m_count <= 0 && GIU()->m_upgrades[i] <= 0)
            m_equip[i]->m_state = 0;
        else
            m_equip[i]->m_state = 1;
    } else
        m_equip[i]->m_state = 0;
}

// Places the torpedo page's picture next to this page.
// FUNCTION: SH3 0x00459a20
void CPageUboat::PlaceTorpedoPage()
{
    ((MenuItem**)((char*)m_torpPage + 0x8f0))[0]->MoveTo(430.0f, 550.0f, 410.0f, 400.0f, 0);
    m_torpPage->MoveTo(0, 0, 0, 0, 0);
}

// Page (re)opened: reset, re-attach the torpedo page (shown embedded at 430,550 when active),
// save the career, hide the gun info controls and restore the tower type if it was cleared.
// FUNCTION: SH3 0x00459a70
void CPageUboat::Refresh()
{
    MenuPage::Refresh();
    LoadState();
    m_torpPage = (MenuPage*)g_pGame->m_children->sRuntimeInstance::FindByID(0x40000000, 0, 0);
    if (m_torpPage->IsActive()) {
        ((MenuItem**)((char*)m_torpPage + 0x8f0))[0]->MoveTo(430.0f, 550.0f, 410.0f, 400.0f, 0);
        m_torpPage->MoveTo(0, 0, 0, 0, 0);
    }
    m_torpPage->Refresh();
    SaveCareer();
    m_c00->m_state = 0;
    m_bfc->m_state = 0;
    m_c04->m_state = 0;
    m_a78->m_state = 0;
    MenuItem** p = m_c10;
    for (int i = 2; i != 0; i--)
        (*p++)->m_state = 0;
    if (GIU()->m_boatType == -1)
        GIU()->m_boatType = UCareer()->m_savedBoatType;
    Show(false, 0.1f, true);
}

// Reads the equipment percentages of data/menu/cfg/menu/equip_<campaign>.cfg: per section
// EQUIP<i> (i = equipment button 0..7) NbPct points "Pct<j>" = x,y in page coordinates, the
// corners of the polyline DrawSlots draws for that button (despite the key name these are
// points, apparently a leader line to the boat drawing); -1 = unused.
// FUNCTION: SH3 0x00459b90
void CPageUboat::LoadEquipCfg()
{
    CIniFile ini(NULL, false);
    CIniFile* cfg = &ini;
    char section[12];
    char key[12];
    char path[100];
    int i, j;
    sprintf(path, "data/menu/cfg/menu/equip_%d.cfg", g_CampaignMode);
    cfg->CreateIniData(path);
    for (i = 0; i < 8; i++) {
        for (j = 0; j < 5; j++) {
            m_pctA[i][j] = -1.0f;
            m_pctB[i][j] = -1.0f;
        }
    }
    for (i = 0; i < 8; i++) {
        sprintf(section, "EQUIP%d", i);
        sprintf(key, "NbPct");
        int n = cfg->GetPrivateProfileInt(section, key, 0);
        STAB_DO(if (n > 5) n = 5)   // A3-G1-45 (A): m_pctA / m_pctB have 5 points per button
        for (j = 0; j < n; j++) {
            sprintf(key, "Pct%d", j);
            char* v = cfg->GetPrivateProfileStringPtr(section, key, "");
            sscanf(v, "%g,%g", &m_pctA[i][j], &m_pctB[i][j]);
        }
    }
}

// Draws the percentage graphs of the equipment buttons (tab 4).  Each graph is a polyline
// through the button's Pct points with a marker (m_a80[i]) at its last point; the line colour
// (career m_lineColors) says selected [0], installed [2] or not installed [1].
// FUNCTION: SH3 0x00459cd0
void CPageUboat::DrawSlots(void* cam)
{
    if (m_638 == 4) {
        for (int i = 0; i < 8; i++) {
            ((sCamera*)cam)->BeginLines(false);
            for (int j = 0; j < 5; j++) {
                if (m_pctA[i][j] > 0 && m_equip[i]->m_state != 0) {
                    if (m_equip[i]->m_current == 2 && m_equip[i]->m_state == 1) {
                        if (STAB_SEL(j == 4, false) || m_pctA[i][j + 1] < 0) {   // A3-G1-45 (A): point 4 is the last (the test read the next row)
                            m_a80[i]->m_state = 1;
                            m_a80[i]->MoveTo(m_pctA[i][j] - 1.0f, m_pctB[i][j] + 4.0f, 8.0f, 8.0f, 0);
                            ColorToQuat(0xffffffee, *(Quat*)m_a80[i]->m_tint, true);
                        }
                        if (j == 0)
                            ((sCamera*)cam)->MoveTo2D(m_pctA[i][j], m_pctB[i][j], GIU()->m_lineColors[0]);
                        else
                            ((sCamera*)cam)->LineTo2D(m_pctA[i][j], m_pctB[i][j], 0u);
                    } else if (GIU()->m_upgrades[i] >= 0) {
                        if (STAB_SEL(j == 4, false) || m_pctA[i][j + 1] < 0) {   // A3-G1-45 (A): point 4 is the last (the test read the next row)
                            m_a80[i]->m_state = 1;
                            m_a80[i]->MoveTo(m_pctA[i][j] - 1.0f, m_pctB[i][j] + 4.0f, 8.0f, 8.0f, 0);
                            ColorToQuat(0xffffffee, *(Quat*)m_a80[i]->m_tint, true);
                        }
                        if (j == 0)
                            ((sCamera*)cam)->MoveTo2D(m_pctA[i][j], m_pctB[i][j], GIU()->m_lineColors[2]);
                        else
                            ((sCamera*)cam)->LineTo2D(m_pctA[i][j], m_pctB[i][j], 0u);
                    } else {
                        if (STAB_SEL(j == 4, false) || m_pctA[i][j + 1] < 0) {   // A3-G1-45 (A): point 4 is the last (the test read the next row)
                            m_a80[i]->m_state = 1;
                            m_a80[i]->MoveTo(m_pctA[i][j] - 1.0f, m_pctB[i][j] + 4.0f, 8.0f, 8.0f, 0);
                            ColorToQuat(0x989898ee, *(Quat*)m_a80[i]->m_tint, true);
                        }
                        if (j == 0)
                            ((sCamera*)cam)->MoveTo2D(m_pctA[i][j], m_pctB[i][j], GIU()->m_lineColors[1]);
                        else
                            ((sCamera*)cam)->LineTo2D(m_pctA[i][j], m_pctB[i][j], 0u);
                    }
                } else if (m_equip[i]->m_current == 2 && m_equip[i]->m_state == 1)
                    m_a80[i]->m_state = 0;
            }
            ((sCamera*)cam)->EndLines();
        }
    }
}

// FUNCTION: SH3 0x00459fe0
void CPageUboat::Draw(void* cam)
{
    if (m_state == 1) {
        MenuGroup::Draw(cam);
        DrawSlots(cam);
    }
}

// Escape returns to the career menu (0x04000000).
// FUNCTION: SH3 0x0045a0a0
CPageUboat::CPageUboat(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x07000000)
{
    m_escPage = 0x04000000;
    m_closeOnFadeOut = true;
}

// Scalar deleting destructor:
// FUNCTION: SH3 0x0045a190 CPageUboat::`scalar deleting destructor'
// FUNCTION: SH3 0x0045a010 CUboatItem::`scalar deleting destructor'
// FUNCTION: SH3 0x0045a040 CUboatName::`scalar deleting destructor'
// FUNCTION: SH3 0x0045a070 CUboatEquip::`scalar deleting destructor'

// FUNCTION: SH3 0x0045a1b0
CPageUboat::~CPageUboat()
{
}

// MenuListBox::GetItem, written out (the game's out-of-line copy is 0x4529c0).
#define ListItem(l, i) ((l)->m_items && (l)->m_items[i] ? (l)->m_items[i] : "")
static inline char* ListItemF(MenuListBox* l, int i)
{
    return l->m_items && l->m_items[i] ? l->m_items[i] : "";
}

// The line of the boat list showing boat name i, or -1.
// FUNCTION: SH3 0x0045a2a0
int CPageUboat::FindUboatName(int i)
{
    for (int k = 0; k < 8; k++) {
        if (stricmp(ListItem(m_list, k), g_MenuStrings.GetString(i + 0x4e2)) == 0)
            return k;
    }
    return -1;
}

// (0x45a320, 0x45a5a0, 0x45a7d0, 0x45a960 below)

// The emblem file of the current flotilla.
#define FLOTEMBLEM(c) (UFLOT(c).m_emblem)

// Fills the emblem list (data/emblems/subemblems/*.tga, then the flotilla emblem).  The
// emblems are a reward of renown: nothing below the career's first rank threshold
// (m_firstRankRenown), only the flotilla emblem below the second (m_secondRankRenown).
// The flotilla emblem is always the last entry (ShowEquipInfo / InstallEquip rely on that).
// FUNCTION: SH3 0x0045a320
void CPageUboat::ScanEmblems()
{
    int n = 0;
    if (!(g_playerExperience < GIU()->m_firstRankRenown)) {
        char ext[5];
        if (g_playerExperience >= GIU()->m_secondRankRenown) {
            _finddata_t fd;
            long h = _findfirst("data/emblems/subemblems/*.tga", &fd);
            if (h == -1) {
                _findclose(h);
                return;
            }
            do {
                if (strcmp(fd.name, ".") != 0 && strcmp(fd.name, "..") != 0) {
                    STAB_DO(const char* d = strrchr(fd.name, '.'); if (!d || strlen(d) >= sizeof(ext) || strlen(fd.name) - strlen(d) >= 0x48) continue; strcpy(ext, d)) STAB_ORIG(strcpy(ext, strrchr(fd.name, '.')))   // SH3B-34: a 5+ character extension (8.3 alias match) or a name too long for CUboatEquip::m_name is skipped
                    fd.name[strlen(fd.name) - strlen(ext)] = 0;
                    CUboatEquip* e = new CUboatEquip(fd.name, n++, NULL);
                    e->Link(GetListTail((sAutoList**)&m_be4[2].m_head));
                    m_be4[2].m_count++;
                }
            } while (_findnext(h, &fd) == 0);
            STAB_DO(_findclose(h))   // A3-G1-44 (A): the search handle was never closed (one per tab-5 fill)
        }
        char name[52];
        STAB_DO(const char* s = strrchr(FLOTEMBLEM(GIU()), '/'); if (!s) s = strrchr(FLOTEMBLEM(GIU()), 0x5c); name[0] = '/'; StabCopy(name + 1, s ? s + 1 : FLOTEMBLEM(GIU()), sizeof(name) - 1); char* d = strrchr(name, '.'); if (d) *d = 0) STAB_ORIG(strcpy(name, strrchr(FLOTEMBLEM(GIU()), '/')))   // SH3B-34: a flotilla emblem path without '/' or '.'
        STAB_ORIG(strcpy(ext, strrchr(FLOTEMBLEM(GIU()), '.')))
        STAB_ORIG(name[strlen(name) - strlen(ext)] = 0)
        CUboatEquip* e = new CUboatEquip(name + 1, n, NULL);
        e->Link(GetListTail((sAutoList**)&m_be4[2].m_head));
        m_be4[2].m_count++;
    }
}

// Shows item i of equipment group `group` (2: the emblems) in the info box.  For the other
// groups (the two hull coatings of tab 5) the box gets the item's description and its renown
// cost from the career's special-equipment table (m_special[i].m_renown[group]).
// FUNCTION: SH3 0x0045a5a0
void CPageUboat::ShowEquipInfo(int group, int i)
{
    char path[100];
    if (group != 2)
        m_c00->m_state = 0;
    else if (i == m_be4[2].m_count || i < 0)
        m_c00->m_state = 0;
    else {
        m_c00->Free();
        m_c00->Alloc(1);
        m_c00->MoveTo(261.0f, 355.0f, 64.0f, 64.0f, 0);
        if (i == m_be4[2].m_count - 1)
            sprintf(path, "data/emblems/subemblems/flotillas/%s.tga", m_be4[2].GetAt(i)->m_name);
        else
            sprintf(path, "data/emblems/subemblems/%s.tga", m_be4[2].GetAt(i)->m_name);
        m_c00->SetBitmapChecked(0, path, 0x40, 8, 0xfffffffe, 0, 0, 1.0f, 1.0f);
        m_c00->m_state = 1;
    }
    m_bfc->SetText(g_MenuStrings.GetString(group + 0x514));
    m_bfc->m_state = 1;
    if (group != 2) {
        m_c04->SetText(g_MenuStrings.GetString((group == 1 ? i + 2 : i) + 0x5dc));
        m_c04->m_firstLine = 0;
        m_c04->m_state = 1;
        m_a78->m_state = 1;
        char* fmt = g_MenuStrings.GetString(0x777);
        STAB_DO(StabFmtCut(m_aac, sizeof(m_aac), fmt, "f", 0, (double)STAB_FIX_SEL(FixCoatingDisplay, GIU()->m_special[group].m_renown[i], GIU()->m_special[i].m_renown[group]))) STAB_ORIG(sprintf(m_aac, fmt, GIU()->m_special[i].m_renown[group]))   // UI-12
        m_a78->SetText(m_aac);   // A3-G1-35 (B, FixCoatingDisplay): the price InstallEquip charges, [group].m_renown[item] (the indices were swapped)
        return;
    }
    m_c04->m_state = 0;
    m_a78->m_state = 0;
}

// Shows torpedo type `type` in the info box (called by the torpedo page): its strip of the
// torpedo picture tmstor001.tga (each type is one row, 0.07421875 = 38/512 of the texture
// high), name, description and renown cost (m_torpInfo[type].m_0).
// FUNCTION: SH3 0x0045a7d0
void CPageUboat::ShowTorpedo(int type)
{
    char path[0x34];
    m_c00->Free();
    m_c00->Alloc(1);
    m_c00->MoveTo(261.0f, 340.0f, 256.0f, 38.0f, 0);
    sprintf(path, "%s", "data/menu/gui/layout/tmstor001.tga");
    m_c00->SetBitmapChecked(0, path, 1, 5, 0xfffffffe, 0, (float)type * 0.07421875f, 1.0f, 0.07421875f);
    m_c00->m_state = 1;
    m_bfc->SetText(g_MenuStrings.GetString(type + 0x3d4));
    m_bfc->m_state = 1;
    m_c04->SetText(g_MenuStrings.GetString(type + 0x26e));
    m_c04->m_state = 1;
    m_c04->m_firstLine = 0;
    char* fmt = g_MenuStrings.GetString(0x777);
    STAB_DO(StabFmtCut(m_aac, sizeof(m_aac), fmt, "f", 0, (double)UCareer()->m_torpInfo[type].m_0)) STAB_ORIG(sprintf(m_aac, fmt, UCareer()->m_torpInfo[type].m_0))   // UI-12
    m_a78->SetText(m_aac);
    m_a78->m_state = 1;
}

// The list shows localized names, so the selection is mapped back to an index by comparing
// the line's text with the menu strings (prefix match).
// Converts list line *i into a gun class index (0 deck guns, 1 and 2 the two flak classes;
// strings 0x4bb..0x4bd).
// FITTED: the first test computes strlen into `len` and *i into `n` first (the original loads *i before the m_items test)
// FUNCTION: SH3 0x0045a960
void CPageUboat::MatchClassName(int* i)
{
    char name[52];
    sprintf(name, "%s", g_MenuStrings.GetString(0x4bb));
    unsigned int len = strlen(name);
    int n = *i;
    if (strncmp(ListItem(m_list, n), name, len) == 0)
        *i = 0;
    sprintf(name, "%s", g_MenuStrings.GetString(0x4bc));
    if (strncmp(ListItemF(m_list, *i), name, strlen(name)) == 0)
        *i = 1;
    sprintf(name, "%s", g_MenuStrings.GetString(0x4bd));
    if (strncmp(ListItemF(m_list, *i), name, strlen(name)) == 0)
        *i = 2;
}

// Converts list line *i into a boat name index (0..7).
// FUNCTION: SH3 0x0045aab0
void CPageUboat::MatchUboatName(int* i)
{
    if (*i != -1) {
        char line[52];
        char name[52];
        sprintf(line, "%s", ListItem(m_list, *i));
        for (int k = 0; k < 8; k++) {
            sprintf(name, "%s", g_MenuStrings.GetString(k + 0x4e2));
            if (strncmp(line, name, strlen(name)) == 0)
                *i = k;
        }
    }
}

// Converts list line *i into a tab-5 group index (0..2, strings 0x514..: the two coatings and
// the emblems).
// FUNCTION: SH3 0x0045ab60
void CPageUboat::MatchTypeName(int* i)
{
    char line[32];
    char name[32];
    int n = *i; sprintf(line, "%s", ListItem(m_list, n));
    for (int k = 0; k < 3; k++) {
        sprintf(name, "%s", g_MenuStrings.GetString(k + 0x514));
        if (strncmp(line, name, strlen(name)) == 0)
            *i = k;
    }
}

// Gun purchase.  Not for boat family 3.  After a confirmation prompt: with no slot selected the
// gun class picks a free slot (class 0: slot 1; class 1: the last free of 4, 5, 6; class 2: the
// last free of 2, 3).  Refused when the same gun is already there or the renown
// (g_PlayerRenown) is below the gun's cost; otherwise the gun is mounted, the cost paid, the
// career clock advanced by the slot's refit days and the "equipment changed" flag set.  A gun
// bought for slot 2 is also mounted (and paid again) on slot 3 when that slot exists.
// Installs the selected gun on the selected (or the first free) slot.  The g_pGame chain is kept in a register across GetAt as in sh3.exe: c2 knows the callee since TNodeList<>::GetAt has its body in PageUboat.h (codegen-recipes items 101 / 208); the `game` local of the earlier passes is gone (fableS19).
// FUNCTION: SH3 0x0045ac10
void CPageUboat::InstallGun()
{
    if (g_CampaignMode == 3)
        return;
    int cls = m_list->m_sel;
    if (cls < 0)
        return;
    MatchClassName(&cls);
    int sel = m_list2->m_sel;
    TNodeList<CUboatEquip>* list = &m_678[cls];
    if (sel >= list->m_count)
        return;
    if (g_pExitPrompt_r3->Ask(NULL, g_MenuStrings.GetString(100), 1) == 1)
        return;
    int found = 0;
    int slot = FindSelectedSlot();

    if (slot == -1) {
        found = -1;
        switch (cls) {
        case 0:
            if (GIU()->m_equip[1] == -1)
                slot = 1;
            break;
        case 1:
            if (GIU()->m_equip[4] == -1)
                slot = 4;
            if (GIU()->m_equip[5] == -1)
                slot = 5;
            if (GIU()->m_equip[6] == -1)
                slot = 6;
            break;
        case 2:
            if (GIU()->m_equip[2] == -1)
                slot = 2;
            if (GIU()->m_equip[3] == -1)
                slot = 3;
            break;
        }
    }
    CUboatEquip* e = list->GetAt(sel);
    if (e && slot != -1) {
        if (GIU()->m_equip[slot] == e->m_type) {
            g_pExitPrompt_r3->ShowOK(NULL, g_MenuStrings.GetString(0x6f4));
            return;
        }
        if (g_PlayerRenown < UCareer()->m_gunInfo[e->m_type].m_0
            // SH3B-29 (B, FlakPairRenownCheck): a gun for slot 2 also goes on slot 3 and is paid twice (below):
            // refuse unless the player can pay for both
            || (STAB_FIX(FlakPairRenownCheck) && slot == 2 && GIU()->m_equip[3] >= -1
                && g_PlayerRenown < UCareer()->m_gunInfo[e->m_type].m_0 + UCareer()->m_gunInfo[e->m_type].m_0)) {
            g_pExitPrompt_r3->ShowOK(NULL, g_MenuStrings.GetString(0x30));
            return;
        }
        GIU()->m_equip[slot] = e->m_type;
        UpdateGun(slot);
        LoadGunPicture(slot);
        AdvanceCareerDays(*(int*)((char*)UCareer() + 0x1ffaf4 + slot * 0x440));
        GIU()->m_1d9cf7 = true;
        g_PlayerRenown -= UCareer()->m_gunInfo[e->m_type].m_0;
        if (slot == 2 && GIU()->m_equip[3] >= -1) {
            GIU()->m_equip[3] = e->m_type;
            g_PlayerRenown -= UCareer()->m_gunInfo[e->m_type].m_0;
            LoadGunPicture(3);
            UpdateGun(3);
        }
        if (found == -1) {
            m_slots[slot]->m_state = 1;
            m_slots[slot]->m_focusable = 1;
            m_slots[slot]->m_current = 2;
        }
    }
    for (int i = 0; i < 8; i++) {
        m_equip[i]->m_state = 0;
        m_a80[i]->m_state = 0;
    }
}

// Installs the selected equipment item.  Tab-5 groups only (stored in m_1d9eb8[g]): the two
// coatings (presumably; ALB / TAR) cost m_special[g].m_renown[sel], the emblem (g 2) m_emblemCost; the career clock
// advances by m_special[g].m_daysSpent.  Already-installed items and too little renown are
// refused with a message.  (The emblem path is written before the renown test, so the emblem
// shown changes even when the purchase is refused, as in sh3.exe.)
// FUNCTION: SH3 0x0045afb0
void CPageUboat::InstallEquip()
{
    int g = m_list->m_sel;
    if (g == -1)
        return;
    MatchTypeName(&g);
    int sel = m_list2->m_sel;
    if (sel == -1 || sel >= m_be4[g].m_count)
        return;
    CUboatEquip* e = m_be4[g].GetAt(sel);
    if (e->m_type == GIU()->m_1d9eb8[g]) {
        g_pExitPrompt_r3->ShowOK(NULL, g_MenuStrings.GetString(0x6f4));
        return;
    }
    if (g_pExitPrompt_r3->Ask(NULL, g_MenuStrings.GetString(100), 1) == 1)
        return;
    if (g == 2) {
        // SH3B-30 (B, EmblemRenownCheck): the renown test before the emblem is set (the original set and
        // showed the new emblem, then refused the purchase, so the emblem was free)
        if (STAB_FIX(EmblemRenownCheck) && g_PlayerRenown < UCareer()->m_emblemCost) {
            g_pExitPrompt_r3->ShowOK(NULL, g_MenuStrings.GetString(0x30));
            return;
        }
        if (e->m_type == m_be4[2].m_count - 1)
            sprintf(GIU()->m_e0[0], "data/emblems/subemblems/flotillas/%s.tga", e->m_name);
        else
            sprintf(GIU()->m_e0[0], "data/emblems/subemblems/%s.tga", e->m_name);
        ShowEmblem(GIU()->m_boatType);
        if (g_PlayerRenown < UCareer()->m_emblemCost) {
            g_pExitPrompt_r3->ShowOK(NULL, g_MenuStrings.GetString(0x30));
            return;
        }
        g_PlayerRenown -= UCareer()->m_emblemCost;
    } else {
        float* cost = &GIU()->m_special[g].m_renown[sel];
        if (g_PlayerRenown < *cost) {
            g_pExitPrompt_r3->ShowOK(NULL, g_MenuStrings.GetString(0x30));
            return;
        }
        g_PlayerRenown -= *cost;
    }
    GIU()->m_1d9eb8[g] = e->m_type;
    AdvanceCareerDays(GIU()->m_special[g].m_daysSpent);
    GIU()->m_1d9cf7 = true;
    for (int i = 0; i < 8; i++) {
        m_equip[i]->m_state = 0;
        m_a80[i]->m_state = 0;
    }
}

// Loads the torpedo selected in the stock list into the selected slot of the torpedo page.
// The slot is in one of the torpedo page's three control groups (0: the external containers,
// 1: the fore room and fore tubes, 2: the aft tubes and aft room; the view's member names
// m_tubes / m_slots / m_reserve are older guesses, see PageTorpedo.cpp UpdateRoom).  Costs m_torpInfo[type].m_0 renown; the stock line's count goes down by one
// and the torpedo that was in the slot goes back to the stock (a new line if needed).  Loading
// the same type again is refused.
// (fableA3: the new item appended through TNodeList::Add. fableA4: the selection test and the three
// reads of the loaded type take the page through CheckedTorp: sh3.exe has those four page pointers
// as colourer variables (eax in every arm), the bitmap temps rotate ecx / edx / eax.)
// FUNCTION: SH3 0x0045b2c0
void CPageUboat::LoadTorpedo()
{
    int sel = m_list->m_sel;
    if (CheckedTorp(m_torpPage)->m_group != -1 && sel != -1) {
        int old = -1;   // scoped to the block: sh3.exe keeps it in ebx (`or ebx,-1` in the prologue), &m_items is recomputed per call
        bool found = false;
        CUboatItem* e = m_items.GetAt(sel);
        int slot = TORP()->m_sel;
        switch (TORP()->m_group) {
        case 0:
            old = CheckedTorp(m_torpPage)->m_tubeBmp[slot]->m_current;
            break;
        case 1:
            old = CheckedTorp(m_torpPage)->m_slotBmp[slot]->m_current;
            break;
        case 2:
            old = CheckedTorp(m_torpPage)->m_reserveBmp[slot]->m_current;
            break;
        }
        if (old == e->m_str) {
            g_pExitPrompt_r3->ShowOK(NULL, g_MenuStrings.GetString(0x7b2));
            return;
        }
        if (g_pExitPrompt_r3->Ask(NULL, g_MenuStrings.GetString(100), 1) == 1)
            return;
        if (g_PlayerRenown < UCareer()->m_torpInfo[e->m_str].m_0) {
            g_pExitPrompt_r3->ShowOK(NULL, g_MenuStrings.GetString(0x30));
            return;
        }
        switch (TORP()->m_group) {
        case 0:
            TORP()->m_tubeBmp[slot]->m_current = e->m_str;
            TORP()->m_tubes[slot] = TORP()->m_tubeBmp[slot]->m_current;
            break;
        case 1:
            TORP()->m_slotBmp[slot]->m_current = e->m_str;
            TORP()->m_slots[slot] = TORP()->m_slotBmp[slot]->m_current;
            break;
        case 2:
            TORP()->m_reserveBmp[slot]->m_current = e->m_str;
            TORP()->m_reserve[slot] = TORP()->m_reserveBmp[slot]->m_current;
            break;
        }
        g_PlayerRenown -= UCareer()->m_torpInfo[e->m_str].m_0;
        m_items.SetCount(sel, --e->m_count);
        if (e->m_count != 0) {
            sprintf(m_itemLines[e->m_str], "%s`T120`%d", MenuString(e->m_str + 0x3d4), e->m_count);
            m_list->InsertItem(m_itemLines[e->m_str], sel);
            m_list->RemoveItem(sel + 1);
        } else {
            m_list->RemoveItem(sel);
            m_items.Remove(sel);
        }
        for (int i = 0; i < m_items.m_count; i++) {
            CUboatItem* t = m_items.GetAt(i);
            if (t->m_str == old) {
                t->m_count++;
                found = true;
                m_items.SetCount(i, t->m_count);
                sprintf(m_itemLines[t->m_str], "%s`T120`%d", MenuString(t->m_str + 0x3d4), t->m_count);
                m_list->SetItem(m_itemLines[t->m_str], i);
            }
        }
        if (STAB_SEL(!found && old >= 0 && old < 10, !found)) {   // SH3B-31: an empty (13) or missing (-1) slot frame is no torpedo type (m_torpInfo[10])
            sprintf(m_itemLines[old], "%s`T120`%d", MenuString(UCareer()->m_torpInfo[old].m_type + 0x3d4), 1);
            m_list->AddItem(m_itemLines[old]);
            CUboatItem* n = new CUboatItem(UCareer()->m_torpInfo[old].m_type, 1, NULL);
            m_items.Add(n);
        }
    }
    for (int i = 0; i < 8; i++) {
        m_equip[i]->m_state = 0;
        m_a80[i]->m_state = 0;
    }
}

// Shows boat configuration (campaign, version) in the info box: the family's picture
// (Typ2/Typ7/Typ9/Typ21), the boat name, its description and its renown price for the career
// year (g_subAmmoCfg[i].m_renown[year - first year]).
// FUNCTION: SH3 0x0045b780
void CPageUboat::SetCampaign(int campaign, int version)
{
    char path[0x34];
    m_c00->Free();
    m_c00->Alloc(1);
    m_c00->MoveTo(261.0f, 340.0f, 204.8f, 25.6f, 0);
    switch (campaign) {
    case 0:
        sprintf(path, "%s", "Data/Menu/Data/Typ2_2.tga");
        break;
    case 1:
        if (version == 0)
            sprintf(path, "%s", "Data/Menu/Data/Typ7_2.tga");
        else
            sprintf(path, "%s", "Data/Menu/Data/Typ7_3.tga");
        break;
    case 2:
        sprintf(path, "%s", "Data/Menu/Data/Typ9_2.tga");
        break;
    case 3:
        sprintf(path, "%s", "Data/Menu/Data/Typ21_2.tga");
        break;
    }
    m_c00->SetBitmapChecked(0, path, 1, 5, 0xfffffffe, 0, 0, 1.0f, 1.0f);
    sprintf(m_a60, "%s%s", g_MenuStrings.GetString(0x77f), g_BoatNames[campaign][version] + 6);
    m_bfc->SetText(m_a60);
    int i;
    for (i = 0; i < 12; i++) {
        if (g_subAmmoCfg[i].m_type == campaign && g_subAmmoCfg[i].m_version == version)
            break;
    }
    m_c04->SetText(g_MenuStrings.GetString(i + 0x352));
    m_c04->m_firstLine = 0;
    char* fmt = g_MenuStrings.GetString(0x777);
    STAB_DO(if (i < 12) StabFmtCut(m_aac, sizeof(m_aac), fmt, "f", 0, (double)g_subAmmoCfg[i].m_renown[StabClamp(g_startYear - g_subAmmoCfg[i].m_year[0], 0, StabClamp(g_subAmmoCfg[i].m_nbYears, 1, 10) - 1)]); else m_aac[0] = 0) STAB_ORIG(sprintf(m_aac, fmt, g_subAmmoCfg[i].m_renown[g_startYear - g_subAmmoCfg[i].m_year[0]]))   // SH3B-26, UI-12
    m_a78->SetText(m_aac);
}

// Shows boat type `type` (picture of conning_barracks_<type>.cfg and texts) in the info box.
// The [CT] picture is drawn at half its configured size; the price is m_boatDefs[type].m_cost.
// FUNCTION: SH3 0x0045b9d0
void CPageUboat::ShowBoatType(int campaign, int version, int type)
{
    m_c00->Free();
    m_c00->Alloc(1);
    CIniFile ini(NULL, false);
    CIniFile* cfg = &ini;
    char section[10];
    char key[12];
    char path[100];
    char file[0x100];
    float pos[4];
    float uv[4];
    sprintf(path, "data/menu/cfg/game/conning_barracks_%d.cfg", type);
    cfg->CreateIniData(path);
    sprintf(section, "CT");
    sprintf(key, "Pos");
    char* v = cfg->GetPrivateProfileStringPtr(section, key, "");
    sscanf(v, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
    m_c00->MoveTo(261.0f, 340.0f, pos[2] * 0.5f, pos[3] * 0.5f, 0);
    sprintf(key, "Mat %d", 0);
    cfg->GetPrivateProfileString(section, key, "", file, 0xff);
    sprintf(key, "Crop %d", 0);
    char* c = cfg->GetPrivateProfileStringPtr(section, key, "");
    if (*c == 0) {
        uv[0] = 0;
        uv[1] = 0;
        uv[2] = 1.0f;
        uv[3] = 1.0f;
    } else
        sscanf(c, "%g,%g,%g,%g", &uv[0], &uv[1], &uv[2], &uv[3]);
    m_c00->SetBitmapChecked(0, file, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
    m_bfc->SetText(g_MenuStrings.GetString(type + 0x4c4));
    m_c04->SetText(g_MenuStrings.GetString(type + 0x361));
    m_c04->m_firstLine = 0;
    char* fmt = g_MenuStrings.GetString(0x777);
    STAB_DO(StabFmtCut(m_aac, sizeof(m_aac), fmt, "f", 0, (double)UCareer()->m_boatDefs[type].m_cost)) STAB_ORIG(sprintf(m_aac, fmt, UCareer()->m_boatDefs[type].m_cost))   // UI-12
    m_a78->SetText(m_aac);
}

// Shows item k of gun list g in the info box: the picture of equip_<campaign>.cfg [EQUIP<g>]
// "Pos/Mat/Crop<k> 5", the texts and cost, the slot picture ("... 4") and, for the radar, RWR
// and snorkel groups, the picture of the installed item.
// FUNCTION: SH3 0x0045bc70
void CPageUboat::ShowEquipCfg(int campaign, int g, int k)
{
    m_c00->Free();
    m_c00->Alloc(1);
    CIniFile ini(NULL, false);
    CIniFile* cfg = &ini;
    char section[32];
    char key[20];
    char path[100];
    char file[0x100];
    float pos[4];
    float uv[4];
    sprintf(path, "data/menu/cfg/menu/equip_%d.cfg", campaign);
    cfg->CreateIniData(path);
    sprintf(section, "EQUIP%d", g);
    if (g == 1)
        k = 0;
    else if (g == 7 && k == 0)
        k = 2;
    sprintf(key, "Pos%d %d", k, 5);
    char* v = cfg->GetPrivateProfileStringPtr(section, key, "");
    sscanf(v, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
    m_c00->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
    sprintf(key, "Mat%d %d", k, 5);
    cfg->GetPrivateProfileString(section, key, "", file, 0xff);
    sprintf(key, "Crop%d %d", k, 5);
    char* c = cfg->GetPrivateProfileStringPtr(section, key, "");
    if (*c == 0) {
        uv[0] = 0;
        uv[1] = 0;
        uv[2] = 1.0f;
        uv[3] = 1.0f;
    } else
        sscanf(c, "%g,%g,%g,%g", &uv[0], &uv[1], &uv[2], &uv[3]);
    m_c00->SetBitmapChecked(0, file, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
    m_bfc->SetText(g_MenuStrings.GetString(g + 0x4e2));
    m_c00->m_state = 1;
    m_bfc->m_state = 1;
    m_c04->m_state = 1;
    m_a78->m_state = 1;
    int cur = GIU()->m_upgrades[g];
    if (!((cur <= 0 || k == m_bac[g].m_count) && GIU()->m_upgrades[g] >= 0)) {
        if (cur < 0)
            m_c04->SetText(g_MenuStrings.GetString(g == 0 && k == 2 ? 0xc92 : k + 0x618));
        else {
            m_c04->SetText(g_MenuStrings.GetString(cur + 0x12c));
            char* fmt = g_MenuStrings.GetString(0x777);
            STAB_DO(StabFmtCut(m_aac, sizeof(m_aac), fmt, "f", 0, (double)GIU()->m_equipCfg[g].m_renown[GIU()->m_upgrades[g] - GIU()->m_equipCfg[g].m_nameIdx[0]])) STAB_ORIG(sprintf(m_aac, fmt, GIU()->m_equipCfg[g].m_renown[GIU()->m_upgrades[g] - GIU()->m_equipCfg[g].m_nameIdx[0]]))   // UI-12
            m_a78->SetText(m_aac);
            m_a78->m_state = 1;
        }
        m_c04->m_state = 1;
        m_c00->m_state = 1;
        m_c04->m_firstLine = 0;
    } else {
        m_c04->m_state = 0;
        m_c00->m_state = 0;
        m_a78->m_state = 0;
    }
    m_c10[0]->m_state = 1;
    sprintf(key, "Pos%d %d", k, 4);
    v = cfg->GetPrivateProfileStringPtr(section, key, "");
    sscanf(v, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
    m_c10[0]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
    sprintf(key, "Mat%d %d", k, 4);
    cfg->GetPrivateProfileString(section, key, "", file, 0xff);
    sprintf(key, "Crop%d %d", k, 4);
    c = cfg->GetPrivateProfileStringPtr(section, key, "");
    if (*c == 0) {
        uv[0] = 0;
        uv[1] = 0;
        uv[2] = 1.0f;
        uv[3] = 1.0f;
    } else
        sscanf(c, "%g,%g,%g,%g", &uv[0], &uv[1], &uv[2], &uv[3]);
    ((MenuControl*)m_c10[0])->SetBitmapChecked(0, file, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
    if (g == 4) {
        m_c10[1]->m_state = 1;
        CIniFile ini2(NULL, false);
        CIniFile* cfg2 = &ini2;
        char path2[100];
        sprintf(path2, "data/menu/cfg/game/conning_barracks_%d.cfg", GIU()->m_boatType);
        cfg2->CreateIniData(path2);
        int n = GIU()->m_upgrades[4] - EQFIRST(GIU(), 0);
        sprintf(section, "RadarAntenna");
        sprintf(key, "Pos%d", n);
        v = cfg2->GetPrivateProfileStringPtr(section, key, "");
        sscanf(v, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_c10[1]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
        sprintf(key, "Mat%d %d", n, 1);
        cfg2->GetPrivateProfileString(section, key, "", file, 0xff);
        sprintf(key, "Crop%d %d", n, 1);
        c = cfg2->GetPrivateProfileStringPtr(section, key, "");
        if (*c == 0) {
            uv[0] = 0;
            uv[1] = 0;
            uv[2] = 1.0f;
            uv[3] = 1.0f;
        } else
            sscanf(c, "%g,%g,%g,%g", &uv[0], &uv[1], &uv[2], &uv[3]);
        ((MenuControl*)m_c10[1])->SetBitmapChecked(0, file, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
    } else if (g == 2) {
        m_c10[1]->m_state = 1;
        int n = GIU()->m_upgrades[2] - GIU()->m_equipCfg[2].m_nameIdx[0];
        sprintf(section, "SUBS43");
        CIniFile ini2(NULL, false);
        CIniFile* cfg2 = &ini2;
        char path2[100];
        sprintf(path2, "data/menu/cfg/game/damage_%d.cfg", campaign);
        cfg2->CreateIniData(path2);
        sprintf(key, "Pos%d %d", n, 1);
        v = cfg2->GetPrivateProfileStringPtr(section, key, "");
        sscanf(v, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_c10[1]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
        sprintf(key, "Mat%d %d", n, 1);
        cfg2->GetPrivateProfileString(section, key, "", file, 0xff);
        sprintf(key, "Crop%d %d", n, 1);
        c = cfg2->GetPrivateProfileStringPtr(section, key, "");
        if (*c == 0) {
            uv[0] = 0;
            uv[1] = 0;
            uv[2] = 1.0f;
            uv[3] = 1.0f;
        } else
            sscanf(c, "%g,%g,%g,%g", &uv[0], &uv[1], &uv[2], &uv[3]);
        ((MenuControl*)m_c10[1])->SetBitmapChecked(0, file, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
    } else if (g == 5) {
        m_c10[0]->m_state = 1;
        CIniFile ini2(NULL, false);
        CIniFile* cfg2 = &ini2;
        char path2[100];
        sprintf(path2, "data/menu/cfg/game/conning_barracks_%d.cfg", GIU()->m_boatType);
        cfg2->CreateIniData(path2);
        int n = GIU()->m_upgrades[5] - EQFIRST(GIU(), 1);
        sprintf(section, "RadarWarningReceiver");
        sprintf(key, "Pos%d %d", n, 1);
        v = cfg2->GetPrivateProfileStringPtr(section, key, "");
        sscanf(v, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_c10[0]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
        sprintf(key, "Mat%d %d", n, 1);
        cfg2->GetPrivateProfileString(section, key, "", file, 0xff);
        sprintf(key, "Crop%d %d", n, 1);
        c = cfg2->GetPrivateProfileStringPtr(section, key, "");
        if (*c == 0) {
            uv[0] = 0;
            uv[1] = 0;
            uv[2] = 1.0f;
            uv[3] = 1.0f;
        } else
            sscanf(c, "%g,%g,%g,%g", &uv[0], &uv[1], &uv[2], &uv[3]);
        ((MenuControl*)m_c10[0])->SetBitmapChecked(0, file, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
    }
}

// Shows gun `type' in the info box: its cell of the 4-column gun atlas guns00.tga (cells
// 0.25 x 0.3125 of the texture), name (0x4b0 + type), description (0x370 + type) and renown
// cost (m_gunInfo[type].m_0).
// FUNCTION: SH3 0x0045c630
void CPageUboat::ShowGun(int type)
{
    char path[0x100];
    m_c00->Free();
    m_c00->Alloc(1);
    m_c00->MoveTo(261.0f, 340.0f, 64.0f, 40.0f, 0);
    sprintf(path, "data/menu/gui/layout/guns00.tga");
    float uv[4];
    uv[0] = (float)(type % 4) * 0.25f;
    uv[1] = (float)(type / 4) * 0.3125f;
    uv[2] = 0.25f;
    uv[3] = 0.3125f;
    m_c00->SetBitmapChecked(0, path, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
    m_c00->m_state = 1;
    m_bfc->m_state = 1;
    m_c04->m_state = 1;
    m_a78->m_state = 1;
    m_bfc->SetText(g_MenuStrings.GetString(type + 0x4b0));
    m_c04->SetText(g_MenuStrings.GetString(type + 0x370));
    m_c04->m_firstLine = 0;
    char* fmt = g_MenuStrings.GetString(0x777);
    STAB_DO(StabFmtCut(m_aac, sizeof(m_aac), fmt, "f", 0, (double)UCareer()->m_gunInfo[type].m_0)) STAB_ORIG(sprintf(m_aac, fmt, UCareer()->m_gunInfo[type].m_0))   // UI-12
    m_a78->SetText(m_aac);
}

// Picks a random name for the boat among the German boats of its class in service at the
// start date.  The names come from the unit roster (country "German", class roster named by the
// career's m_subClassName; dates compared as YYYYMMDD against each name's commission /
// decommission date).  The chosen name is removed from the candidate list.
// FUNCTION: SH3 0x0045c7f0 (fableX3: the list tail in a local; the identical-arms device is gone)
void CPageUboat::PickBoatName()
{
    int campaign, version, year, month;
    GetStartInfo(&campaign, &version, &year, &month);
    int date = (year * 100 + month) * 100 + g_startDay;
    int n = 0;
    CClassRoster* roster;
    CCountry* country = ((CUnitsRoster*)(g_pGame->m_sim->m_7e8 + 0x94))->FindCountryByName("German");
    if (country != NULL && (roster = country->FindClassRosterByName(GIU()->m_subClassName)) != NULL) {
        TNodeList<CUboatName>* list = &m_names;
        list->Clear();
        for (int i = 0; i < roster->m_names.m_size; i++) {
            CName* name = (CName*)roster->m_names.m_data[i];
            if (name->m_nCommissionDate <= date && name->m_nDecommissionDate >= date) {
                CUboatName* e = new CUboatName(name->m_szName, NULL);
                sAutoList** tail = GetListTail((sAutoList**)&list->m_head);   // a local for the tail (fableX3, item 180): a 4th register value in this block,
                e->Link(tail);                                                // so list pops before i (ebp) and i's whole web keeps eax around the calls
                list->m_count++; n++;
            }
        }
        int r = (int)((Random32() * 2.3283064365386963e-10) * n); // parentheses: sh3.exe multiplies the scale before n
        if (m_names.m_head) {
            strcpy(GIU()->m_subName, list->Get(r)->m_name);
            list->Remove(r);
        }
    }
}

// Fills the list with the torpedo stock (m_items): "<name>`T120`<count>" per type (`T120` is a
// tab stop of the menu text markup).
// FUNCTION: SH3 0x0045c9b0
void CPageUboat::FillItemList()
{
    for (int i = 0; i < m_items.m_count; i++) {
        CUboatItem* e = m_items.Get(i);
        // A3-G1-37 (B, FixTorpedoStockLines): the line buffer of the torpedo type, as LoadTorpedo and FillTorpedoStock index it (the
        // list keeps the pointer; by row, another row's update rewrote this row's text)
        int b = STAB_FIX_SEL(FixTorpedoStockLines, (unsigned int)e->m_str < 0x10 ? e->m_str : i, i);
        sprintf(m_itemLines[b], "%s`T120`%d", MenuString(e->m_str + 0x3d4), e->m_count);
        m_list->AddItem(m_itemLines[b]);
    }
    m_list->m_sel = -1;
}

// The torpedo stock the base offers: for each of the 10 torpedo types already in service
// (m_torpInfo year / month <= current date), a random count in [min, max) of the flotilla's
// supply table for the year (m_subs[year].m_t[0 / 1][type]); types with count 0 are left out.
// Draws the torpedo stock of the flotilla for the start date.  The year row index is written
// inline in both arguments (a `y` local regroups the stock index: flotilla*0x1e00 + (year*0x16 + type)).
// FUNCTION: SH3 0x0045ca80
void CPageUboat::FillTorpedoStock()
{
    int campaign, version, year, month;
    GetStartInfo(&campaign, &version, &year, &month);
    m_items.Clear();
    s_stabStockKey[0] = GIU()->m_curPatrol;   // A3-G1-36
    s_stabStockKey[1] = GIU()->m_flotList[GIU()->m_flotSel];
    s_stabStockKey[2] = year * 12 + month;
    int date = (year * 100 + month) * 100 + 1;
    for (int i = 0; i < 10; i++) {
        if ((UCareer()->m_torpInfo[i].m_year * 100 + UCareer()->m_torpInfo[i].m_month) * 100 + 1 <= date
            && GIU()->m_flotList[GIU()->m_flotSel] >= 0) {
            int f = GIU()->m_flotList[GIU()->m_flotSel];
            int t = UCareer()->m_torpInfo[i].m_type;
            int n = (int)RandomRange((float)FLOT(GIU(), f - 0x386).m_subs[year - FLOT(GIU(), f - 0x386).m_date[0]].m_t[0][t],
                                     (float)FLOT(GIU(), f - 0x386).m_subs[year - FLOT(GIU(), f - 0x386).m_date[0]].m_t[1][t]);
            if (n > 0) {
                sprintf(m_itemLines[i], "%s`T120`%d", MenuString(UCareer()->m_torpInfo[i].m_type + 0x3d4), n);
                CUboatItem* e = new CUboatItem(UCareer()->m_torpInfo[i].m_type, n, NULL);
                e->Link(GetListTail((sAutoList**)&m_items.m_head));
                m_items.m_count++;
            }
        }
    }
}

// Fills the three gun lists m_678[] with the guns available at the start date and adds the
// class lines (0x4bb + g) to the boat list.  Gun ids (m_gunDefs[i].m_id): 0 and 1 are the deck
// guns (0 only for boat family 2, 1 only for family 1) -> class 0, needs slot 1; 2..5 -> class 1,
// needs slot 4; 6..10 -> class 2, needs slot 2 (id 9 is only offered to family 3 and only id 9
// to it).  A class line is added once (n counts the lines that are not that class).
// The four arms append through TNodeList::Add: the `&m_head' argument is then a rotation temp
// (lea eax), which gives sh3.exe's ecx / edx / eax loads in the arms after the first (fableA3).
// With n forced into memory (a probe: volatile) the function is sh3.exe's but for n's own
// accesses; as a candidate n (priority -44) still takes ebp from `this' (-80).
// STUB: SH3 0x0045ccc0 -- arms and layout right; the original keeps this in ebp, zero / j in ebx and n in memory (frame slot 0x18, shared with version); ours gives n ebp and spills this (colourer priority, needs +36 on this)
void CPageUboat::FillGunLists()
{
    int g;
    int campaign, version, year, month;
    GetStartInfo(&campaign, &version, &year, &month);
    g = -1;
    for (int k = 0; k < 3; k++)
        m_678[k].Clear();
    for (int i = 0; i < 11; i++) {
        if (UCareer()->m_gunDefs[i].m_year < year
            || UCareer()->m_gunDefs[i].m_month <= month && UCareer()->m_gunDefs[i].m_year == year) {
            int n = 0; int id = UCareer()->m_gunDefs[i].m_id;   // FITTED: length device: n initialised before the switch (sh3.exe stores it after), so it stays in memory (`inc [esp+0x18]`): 983 = sh3.exe
            switch (id) {
            case 0:
                if (GIU()->m_equip[1] != -100 && campaign == 2) {
                    g = 0;
                    CUboatEquip* e = new CUboatEquip(GunName(UCareer()->m_gunDefs[i].m_id),
                                                     UCareer()->m_gunDefs[i].m_id, NULL);
                    m_678[0].Add(e);
                }
                break;
            case 1:
                if (GIU()->m_equip[1] != -100 && campaign == 1) {
                    g = 0;
                    CUboatEquip* e = new CUboatEquip(GunName(UCareer()->m_gunDefs[i].m_id),
                                                     UCareer()->m_gunDefs[i].m_id, NULL);
                    m_678[0].Add(e);
                }
                break;
            case 2:
            case 3:
            case 4:
            case 5:
                if (GIU()->m_equip[4] != -100) {
                    g = 1;
                    CUboatEquip* e = new CUboatEquip(GunName(UCareer()->m_gunDefs[i].m_id),
                                                     UCareer()->m_gunDefs[i].m_id, NULL);
                    m_678[1].Add(e);
                }
                break;
            case 6:
            case 7:
            case 8:
            case 9:
            case 10:
                if (GIU()->m_equip[2] != -100 && (campaign == 3 && id == 9 || campaign != 3 && id != 9)) {
                    g = 2;
                    CUboatEquip* e = new CUboatEquip(GunName(UCareer()->m_gunDefs[i].m_id),
                                                     UCareer()->m_gunDefs[i].m_id, NULL);
                    m_678[2].Add(e);
                }
                break;
            }
            // (n = 0 is set above, before the switch)
            for (int j = 0; j < m_list->m_numItems; j++) {
                if (g != -1) {
                    if (strcmpi(ListItem(m_list, j), g_MenuStrings.GetString(g + 0x4bb)) != 0)
                        n++;
                }
            }
            if (g != -1 && n == m_list->m_numItems) {
                MenuListBox* l = m_list; l->AddItemID(g + 0x4bb); }
        }
    }
    m_list->m_sel = -1;
}

// Fills the gun lists m_bac[0..7] with the [EQUIP%d] items available for the boat at the
// start date and adds the group lines (0x4e2 + g, 0x4e9 for the 0x4ee item of group 0).
// (Despite the name these are the eight equipment groups of the career's m_equipCfg table,
// one per equipment button; an item is offered when its date has come and its boat list
// names this family and version (-1 = every version).  The 0x4ee item of group 0 is shown
// as its own group, button 7, the snorkel picture of UpdateEquip.)
// FUNCTION: SH3 0x0045d0a0
void CPageUboat::FillEquipLists()
{
    int campaign, version, year, month;
    GetStartInfo(&campaign, &version, &year, &month);
    m_list->Clear();
    int date = (year * 100 + month) * 100 + 1;
    bool added[8];
    added[0] = false;
    added[1] = false;
    added[2] = false;
    added[3] = false;
    added[4] = false;
    added[5] = false;
    added[6] = false;
    added[7] = false;
    for (int g = 0; g < 8; g++) {
        STAB_DO(if (g == 7) break)   // SH3B-35: m_equipCfg has 7 [EQUIP%d] groups; the g = 7 pass read past the table (the snorkel line comes from group 0's 0x4ee item)
        for (int j = 0; j < GIU()->m_equipCfg[g].m_nb; j++) {
            if ((GIU()->m_equipCfg[g].m_year[j] * 100 + GIU()->m_equipCfg[g].m_month[j]) * 100 + 1 <= date) {
                for (int k = 0; k < GIU()->m_equipCfg[g].m_nbSub[j]; k++) {
                    if (GIU()->m_equipCfg[g].m_sub[j][k] == campaign
                        && (GIU()->m_equipCfg[g].m_vers[j][k] == -1 || GIU()->m_equipCfg[g].m_vers[j][k] == version)) {
                        CUboatEquip* e = new CUboatEquip(MenuString(GIU()->m_equipCfg[g].m_nameIdx[j]),
                                                         GIU()->m_equipCfg[g].m_nameIdx[j], NULL);
                        e->Link(GetListTail((sAutoList**)&m_bac[g].m_head));
                        m_bac[g].m_count++;
                        if (g == 0 && GIU()->m_equipCfg[g].m_nameIdx[j] == 0x4ee)
                            added[7] = true;
                        else
                            added[g] = true;
                    }
                }
            }
            if (g == 0 && GIU()->m_equipCfg[g].m_nameIdx[j] == 0x4ee && FindUboatName(7) == -1
                || m_bac[g].m_count == 1 && FindUboatName(g) == -1) {
                if (g == 0 && GIU()->m_equipCfg[g].m_nameIdx[j] == 0x4ee && added[7]) {
                    m_list->AddItemID(0x4e9);
                    if (GIU()->m_upgrades[7] > 0)
                        m_equip[7]->m_state = 1;
                    added[7] = false;
                } else if (added[g] && m_bac[g].m_count == 1) {
                    m_list->AddItemID(g + 0x4e2);
                    if (GIU()->m_upgrades[g] > 0)
                        m_equip[g]->m_state = 1;
                    added[g] = false;
                }
            }
        }
    }
    m_list->m_sel = -1;
}

// Fills the list with the equipment groups that have items for the boat and the start date.
// These are the three "special" groups (career m_special[0..2]; group 2 also gets the emblem
// line 0x516 and the emblem files once the player has the first rank's renown).  Note the
// date test: groups 0 and 1 accept earlier years, group 2 only the current year's months.
// FUNCTION: SH3 0x0045d4e0
void CPageUboat::FillEquipList()
{
    int campaign, version, year, month;
    GetStartInfo(&campaign, &version, &year, &month);
    for (int g = 0; g < 3; g++) {
        for (int j = 0; j < GIU()->m_special[g].m_nb; j++) {
            if ((g < 2 && GIU()->m_special[g].m_year[j] < year
                 || GIU()->m_special[g].m_month[j] <= month && GIU()->m_special[g].m_year[j] == year)) {
                for (int k = 0; k < GIU()->m_special[g].m_nbSub[j]; k++) {
                    if (GIU()->m_special[g].m_sub[j][k] == campaign
                        && (GIU()->m_special[g].m_vers[j][k] == -1 || GIU()->m_special[g].m_vers[j][k] == version)) {
                        CUboatEquip* e = new CUboatEquip(MenuString(GIU()->m_special[g].m_nameIdx[j]),
                                                         GIU()->m_special[g].m_nameIdx[j], NULL);
                        e->Link(GetListTail((sAutoList**)&m_be4[g].m_head));
                        m_be4[g].m_count++;
                    }
                }
            }
        }
        if (m_be4[g].m_count > 0)
            m_list->AddItemID(g + 0x514);
        if (g_playerExperience >= GIU()->m_firstRankRenown) {
            if (g == 2) {
                m_list->AddItemID(0x516);
                ScanEmblems();
            }
        } else if (g == 2)
            ScanEmblems();
    }
    m_list->m_sel = -1;
}

// Puts the default guns on slots 1..6: the year's default row of g_subAmmoCfg when the boat has
// the year's default tower type, otherwise the gun list of the tower definition (m_boatDefs).
// FUNCTION: SH3 0x0045d7c0
void CPageUboat::ResetGuns()
{
    int cfg = FindRoomCfg(); STAB_RET(cfg < 0)   // SH3B-26
    int campaign, version, year, month;
    GetStartInfo(&campaign, &version, &year, &month);
    int i;
    int y = STAB_SEL(StabClamp(year - g_subAmmoCfg[cfg].m_year[0], 0, StabClamp(g_subAmmoCfg[cfg].m_nbYears, 1, 10) - 1), year - g_subAmmoCfg[cfg].m_year[0]);   // SH3B-26
    if (GIU()->m_boatType == g_subAmmoCfg[cfg].m_guns[y][0]) {
        for (i = 1; i < 7; i++) {
            GIU()->m_equip[i] = g_subAmmoCfg[cfg].m_guns[y][i];
            UpdateGun(i);
        }
    } else {
        // SH3B-28 (B, TowerDefaultGuns): the gun list of the fitted tower (m_boatDefs[m_boatType], as BuyBoat);
        // the original indexed the tower table with the g_subAmmoCfg entry number
        int def = STAB_FIX_SEL(TowerDefaultGuns, (unsigned int)GIU()->m_boatType < 13 ? GIU()->m_boatType : cfg, cfg);
        for (i = 1; i < 7; i++) {
            GIU()->m_equip[i] = UCareer()->m_boatDefs[def].m_guns[i - 1];
            UpdateGun(i);
        }
    }
}

// Loads the pictures of the equipment buttons (equip_<campaign>.cfg, [EQUIP<i>] Pos0 and four
// Mat0/Crop0 state bitmaps), then sets each button's state from its crew station (buttons
// 0..7 <-> stations 9, 0x10, 4, 0x29, 6, 0x28, 0x2a, 0x19).
// FUNCTION: SH3 0x0045d8b0
void CPageUboat::LoadEquipPictures(int campaign)
{
    CIniFile ini(NULL, false);
    CIniFile* cfg = &ini;
    char section[12];
    char key[11]; // FITTED size: key and pos tie in reference density; 9..11 put key below pos as in sh3.exe (codegen-recipes item 74)
    char path[100];
    char file[0x100];
    float pos[4];
    float uv[4];
    sprintf(path, "data/menu/cfg/menu/equip_%d.cfg", campaign);
    cfg->CreateIniData(path);
    for (int i = 0; i < 8; i++) {
        sprintf(section, "EQUIP%d", i);
        sprintf(key, "Pos%d", 0);
        char* v = cfg->GetPrivateProfileStringPtr(section, key, "");
        sscanf(v, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
        m_equip[i]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
        m_equip[i]->Free();
        m_equip[i]->Alloc(4);
        for (int j = 0; j < 4; j++) {
            sprintf(key, "Mat%d %d", 0, j);
            cfg->GetPrivateProfileString(section, key, "", file, 0xff);
            sprintf(key, "Crop%d %d", 0, j);
            char* c = cfg->GetPrivateProfileStringPtr(section, key, "");
            if (*c == 0) {
                uv[0] = 0;
                uv[1] = 0;
                uv[2] = 1.0f;
                uv[3] = 1.0f;
            } else
                sscanf(c, "%g,%g,%g,%g", &uv[0], &uv[1], &uv[2], &uv[3]);
            m_equip[i]->SetBitmapChecked(j, file, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
        }
    }
    UpdateEquipButton(9, 0);
    UpdateEquipButton(0x10, 1);
    UpdateEquipButton(4, 2);
    UpdateEquipButton(0x29, 3);
    UpdateEquipButton(6, 4);
    UpdateEquipButton(0x28, 5);
    UpdateEquipButton(0x2a, 6);
    UpdateEquipButton(0x19, 7);
}

// The page is shown: first tab selected, boat list and boat info filled, the equipment graph
// points loaded, the boat title text built; hides the foreground page's control.  m_7a0 of
// the game records this page as the one that is open.
// FUNCTION: SH3 0x0045db10
void CPageUboat::ResetAlpha()
{
    MenuPage::ResetAlpha();
    m_60c->m_current = g_CampaignMode;
    g_pGame->m_7a0 = 0x07000000;
    MenuRadio** t = m_tabs;
    for (int i = 6; i != 0; i--)
        (*t++)->m_focusable = 1;
    m_tabs[0]->Check();
    m_638 = 0;
    m_tabs[0]->m_focusable = 3;
    FillBoatList();
    m_c00->m_state = 1;
    m_bfc->m_state = 1;
    m_c04->m_state = 1;
    m_a78->m_state = 1;
    SetCampaign(g_CampaignMode, g_subVersion);
    MenuItem** a = m_a80;
    for (int k = 8; k != 0; k--) {
        a[-(0xa80 - 0x690) / 4]->m_state = 0;
        (*a++)->m_state = 0;
    }
    LoadEquipCfg();
    char* s = g_MenuStrings.GetString(0x77f);
    char* fmt = g_MenuStrings.GetString(0x50);
    STAB_DO(char* a_ = (char*)UCareer() + 0x236341; char* c_ = (char*)UCareer() + 0x23632e; StabFmtCut(m_9fc, sizeof(m_9fc), fmt, "sss", StabSLen(a_, s, c_), a_, s, c_)) STAB_ORIG(sprintf(m_9fc, fmt, (char*)UCareer() + 0x236341, s, (char*)UCareer() + 0x23632e))   // UI-12
    m_list2->m_158 = true;
    m_list->m_158 = true;
    (*(MenuItem**)((char*)FindGameObject(0x62000000) + 0x108))->m_state = 0;
    Show(true, 0, true);
}

// Per frame while visible: rebuilds the career panel text (player name, rank, renown with two
// decimals, boat, flotilla; `C0x...` are colour codes of the menu text markup), the boat title
// and the date line.
// FUNCTION: SH3 0x0045dc90
void CPageUboat::Action(float dt)
{
    if (m_state == 1) {
        int flot = GIU()->m_flotList[GIU()->m_flotSel];
        char* s0f = g_MenuStrings.GetString(0xf);
        char* s33 = g_MenuStrings.GetString(0x33);
        char* s31 = g_MenuStrings.GetString(0x31);
        char* rank = g_MenuStrings.GetString(g_PlayerRank + 0xa0);
        char* s0e = g_MenuStrings.GetString(0xe);
        char* sc8 = g_MenuStrings.GetString(0xc8);
        sprintf(m_6bc, "%s\n`C0xDC6E00FF`%s\n\n`C0x00000000`%s\n`C0xDC6E00FF`%s\n\n`C0x00000000`%s\n`C0xDC6E00FF`%.02f\n\n`C0x00000000`%s\n`C0xDC6E00FF`%s\n\n`C0x00000000`%s\n`C0xDC6E00FF`%s\n\n`C0x00000000`",
                sc8, g_PlayerName, s0e, rank, s31, g_PlayerRenown, s33, g_BoatNames[g_CampaignMode][g_subVersion] + 6,
                s0f, g_MenuStrings.GetString(flot));
        char* s = g_MenuStrings.GetString(0x77f);
        char* fmt = g_MenuStrings.GetString(0x50);
        STAB_DO(char* a_ = (char*)UCareer() + 0x236341; char* c_ = (char*)UCareer() + 0x23632e; StabFmtCut(m_9fc, sizeof(m_9fc), fmt, "sss", StabSLen(a_, s, c_), a_, s, c_)) STAB_ORIG(sprintf(m_9fc, fmt, (char*)UCareer() + 0x236341, s, (char*)UCareer() + 0x23632e))   // UI-12
        int m = g_startMonth + 0x2b2;
        char* month = g_MenuStrings.GetString(m);
        sprintf(m_c1c, "%s %d, %d", month, g_startDay, g_startYear);
        MenuPage::Action(dt);
    }
}

// Fills the gun list with the guns of group g for slot i.
// FUNCTION: SH3 0x0045de30
void CPageUboat::FillGunList(int g, int i)
{
    m_list2->Clear();
    m_list2->m_sel = -1;
    for (int k = 0; k < m_678[g].m_count; k++) {
        CUboatEquip* e = m_678[g].Get(k);
        m_list2->AddItem(e->m_name);
        if (GIU()->m_equip[i] == e->m_type) {
            m_list2->m_sel = k;
            ShowGun(e->m_type);
        }
        m_list2->m_state = 1;
    }
    if ((m_list2->m_sel == -1 || m_list2->m_sel == m_678[g].m_count) && GIU()->m_equip[i] >= 0)
        ShowGun(GIU()->m_equip[i]);
}

// Fills the item list with the gun list g (7: the extra group, which also shows group 0's
// 0x4ee entry) and selects the boat's current one.
// FUNCTION: SH3 0x0045df60
void CPageUboat::FillEquipGroup(int g)
{
    m_list2->Clear();
    int k;
    for (k = 0; k < m_bac[g].m_count; k++) {
        CUboatEquip* e = m_bac[g].Get(k);
        if (g != 0 || e->m_type != 0x4ee || m_bac[0].m_count <= 1)
            m_list2->AddItem(e->m_name);
    }
    if (g == 7) {
        for (k = 0; k < m_bac[0].m_count; k++) {
            CUboatEquip* e = m_bac[0].Get(k);
            if (e->m_type == 0x4ee)
                m_list2->AddItem(e->m_name);
        }
    }
    m_list2->m_sel = -1;
    m_list2->m_state = 1;
    bool found = false;
    for (k = 0; k < m_bac[g].m_count; k++) {
        CUboatEquip* e = m_bac[g].Get(k);
        if (g == 0) {
            if (strcmp(e->m_name, MenuString(0x4ee)) == 0) {
                m_list2->SetSelection(k);
                SelectEquip(7);
                found = true;
            } else if (e->m_type == GIU()->m_upgrades[0]) {
                m_list2->SetSelection(k);
                ShowEquipCfg(g_CampaignMode, 0, k);
                SelectEquip(0);
                found = true;
            } else if (GIU()->m_upgrades[0] > 0)
                ShowEquipCfg(g_CampaignMode, 0, k);
        } else {
            if (e->m_type == GIU()->m_upgrades[g]) {
                m_list2->SetSelection(k);
                ShowEquipCfg(g_CampaignMode, g, k);
                SelectEquip(g);
                found = true;
            } else if (GIU()->m_upgrades[g] > 0) {
                ShowEquipCfg(g_CampaignMode, g, k);
                m_list->SetSelection(FindUboatName(g));
            }
        }
    }
    if (m_list2->m_sel == -1) {
        int cur = GIU()->m_upgrades[g];
        if (cur > 0 && m_list2->m_numItems == 0) {
            m_list2->m_state = 0;
            ShowEquipCfg(g_CampaignMode, g, k);
            m_c04->SetText(MenuString(GIU()->m_upgrades[g] + 0x12c));
            m_c04->m_firstLine = 0;
            m_c04->m_state = 1;
        } else if (cur < 0) {
            m_list2->AddItemID(CP_TYCHO_STRING_ID(upgradeNoneStringId, 0x1004));
            if (g != 7) { int* pn = &m_bac[g].m_count; if (g != 0) m_list2->SetSelection(*pn); else m_list2->SetSelection(*pn - 1); }
            else m_list2->SetSelection(1);
        }
    }
    if (!found)
        SelectEquip(g);
}

// Buys the equipment selected in the item list for group m_list->m_sel.  After the
// confirmation: refused when already installed or when the renown is below the item's cost
// (m_equipCfg[g].m_renown[item - first item of the group]); otherwise installed, paid, the
// career clock advanced by the group's m_daysSpent and "equipment changed" set.  Group 7 (the
// snorkel) is priced from group 0's table, where its item lives.
// FUNCTION: SH3 0x0045e380
void CPageUboat::BuyEquip()
{
    int g = m_list->m_sel;
    if (g == -1)
        return;
    MatchUboatName(&g);
    int sel = m_list2->m_sel;
    if (sel == -1)
        return;
    if (sel >= (g != 7 ? m_bac[g].m_count : m_bac[0].m_count))
        return;
    if (g_pExitPrompt_r3->Ask(NULL, g_MenuStrings.GetString(100), 1) == 1)
        return;
    CUboatEquip* e = g == 7 ? m_bac[0].Get(2) : m_bac[g].GetAt(sel);
    // SH3B-32 (B, SnorkelRefitTime): the snorkel item of group 0 found by its name (string 0x4ee, as the group-0
    // branch below identifies it); the "third item" guess stays the fallback
    if (g == 7 && STAB_FIX(SnorkelRefitTime)) {
        for (int k = 0; k < m_bac[0].m_count; k++) {
            CUboatEquip* s = m_bac[0].Get(k);
            if (s && g_MenuStrings.GetString(0x4ee) && strcmp(s->m_name, g_MenuStrings.GetString(0x4ee)) == 0) {   // A2-B-06: no compare with a missing string
                e = s;
                break;
            }
        }
    }
    if (g == 7) {
        if (!e)
            e = m_bac[0].Get(1);
        if (!e)
            e = m_bac[0].Get(0);
    }
    if (g == 0) {
        if (e->m_type == GIU()->m_upgrades[7] || e->m_type == GIU()->m_upgrades[0]) {
            g_pExitPrompt_r3->ShowOK(NULL, g_MenuStrings.GetString(0x6f4));
            return;
        }
        if (g_PlayerRenown < GIU()->m_equipCfg[0].m_renown[e->m_type - GIU()->m_equipCfg[0].m_nameIdx[0]]) {
            g_pExitPrompt_r3->ShowOK(NULL, g_MenuStrings.GetString(0x30));
            return;
        }
        if (strcmp(e->m_name, g_MenuStrings.GetString(0x4ee)) == 0) {
            SetEquip(7, e);
            FillEquipGroup(7);
        } else {
            SetEquip(0, e);
            FillEquipGroup(0);
        }
    } else {
        if (e && e->m_type == GIU()->m_upgrades[g]) {
            g_pExitPrompt_r3->ShowOK(NULL, g_MenuStrings.GetString(0x6f4));
            return;
        }
        if (g_PlayerRenown < GIU()->m_equipCfg[g == 7 ? 0 : g].m_renown[e->m_type - GIU()->m_equipCfg[g == 7 ? 0 : g].m_nameIdx[0]]) {
            g_pExitPrompt_r3->ShowOK(NULL, g_MenuStrings.GetString(0x30));
            return;
        }
        SetEquip(g, e);
        FillEquipGroup(g);
    }
    g_PlayerRenown -= GIU()->m_equipCfg[g == 7 ? 0 : g].m_renown[e->m_type - GIU()->m_equipCfg[g == 7 ? 0 : g].m_nameIdx[0]];
    // SH3B-32 (B, SnorkelRefitTime): the snorkel (group 7) takes the refit time of group 0, where its item lives
    // (m_equipCfg has 7 groups: [7] read past the table)
    AdvanceCareerDays(GIU()->m_equipCfg[g == 7 && STAB_FIX(SnorkelRefitTime) ? 0 : g].m_daysSpent);
    GIU()->m_1d9cf7 = true;
    m_c0c = false;
}

// Sets up the boat pictures (conning_barracks_<type>.cfg "CT" and the gun slots M01..S03) and
// the slot/equipment button states; type -1: the career boat.
// FUNCTION: SH3 0x0045e6a0  (fableA2: the gun-slot filter is one condition that tests `type' in both operands of the || (sh3.exe's je / je / jmp: c2 threads the second test into a jump); the !keep slot loop has the state chain written out in both arms (sh3.exe keeps the m_equip load between the -1 arm and the last else of the merged chain); the values are tested where they are read, no locals (the temp count decides the operand order of the upgrade loop's address, codegen-recipes items 148 / 150); frame order fixed by key[10])
void CPageUboat::SetupBoat(int type, int campaign, int version, bool keep)
{
    CIniFile ini(NULL, false);
    CIniFile* cfg = &ini;
    char section[12];
    char key[10];
    char path[100];
    char file[0x100];
    float pos[4];
    float uv[4];
    if (type == -1)
        sprintf(path, "data/menu/cfg/game/conning_barracks_%d.cfg", GIU()->m_boatType);
    else
        sprintf(path, "data/menu/cfg/game/conning_barracks_%d.cfg", type);
    cfg->CreateIniData(path);
    sprintf(section, "CT");
    sprintf(key, "Pos");
    char* v = cfg->GetPrivateProfileStringPtr(section, key, "");
    sscanf(v, "%g,%g,%g,%g", &pos[0], &pos[1], &pos[2], &pos[3]);
    m_slots[0]->MoveTo(pos[0], pos[1], pos[2], pos[3], 0);
    m_slots[0]->Free();
    m_slots[0]->Alloc(3);
    int i;
    for (i = 0; i < 3; i++) {
        sprintf(key, "Mat %d", i);
        cfg->GetPrivateProfileString(section, key, "", file, 0xff);
        sprintf(key, "Crop %d", i);
        char* c = cfg->GetPrivateProfileStringPtr(section, key, "");
        if (*c == 0) {
            uv[0] = 0;
            uv[1] = 0;
            uv[2] = 1.0f;
            uv[3] = 1.0f;
        } else
            sscanf(c, "%g,%g,%g,%g", &uv[0], &uv[1], &uv[2], &uv[3]);
        m_slots[0]->SetBitmapChecked(i, file, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
    }
    ShowEmblem(GIU()->m_boatType);
    char names[7][5] = {"", "M01", "A01", "A02", "S01", "S02", "S03"};
    for (i = 1; i < 7; i++) {
        sprintf(section, names[i]);
        sprintf(key, "Nb");
        int n = cfg->GetPrivateProfileInt(section, key, -1);
        for (int j = 0; j < n; j++) {
            sprintf(key, "GunIdx%d", j);
            if (cfg->EntryExists(section, key)) {
                int gun = cfg->GetPrivateProfileInt(section, key, -1);
                // with no boat type given, an empty slot (-1) shows every gun of the file
                if (!((type == -1 && (gun == GIU()->m_equip[i] || GIU()->m_equip[i] == -1)) ||
                      (type != -1 && gun == GIU()->m_equip[i])))
                    continue;
                float p[4];
                sprintf(key, "Pos%d", j);
                v = cfg->GetPrivateProfileStringPtr(section, key, "");
                sscanf(v, "%g,%g,%g,%g", &p[0], &p[1], &p[2], &p[3]);
                m_slots[i]->MoveTo(p[0], p[1], p[2], p[3], 0);
                m_slots[i]->Free();
                m_slots[i]->Alloc(4);
                for (int k = 0; k < 4; k++) {
                    sprintf(key, "Mat%d %d", j, k);
                    cfg->GetPrivateProfileString(section, key, "", file, 0xff);
                    sprintf(key, "Crop%d %d", j, k);
                    char* c = cfg->GetPrivateProfileStringPtr(section, key, "");
                    if (*c == 0) {
                        uv[0] = 0;
                        uv[1] = 0;
                        uv[2] = 1.0f;
                        uv[3] = 1.0f;
                    } else
                        sscanf(c, "%g,%g,%g,%g", &uv[0], &uv[1], &uv[2], &uv[3]);
                    m_slots[i]->SetBitmapChecked(k, file, 1, 5, 0xfffffffe, uv[0], uv[1], uv[2], uv[3]);
                }
            }
        }
    }
    int rc, ver = g_subVersion, mode = g_CampaignMode;   // FITTED (order): g_subVersion is the first of the two the function names; sh3.exe loads it first before the loop (the promoted globals are loaded in c1's symbol order = first reference)
    for (rc = 0; rc < 12; rc++) {
        if (g_subAmmoCfg[rc].m_type == mode && g_subAmmoCfg[rc].m_version == ver)
            break;
    }
    STAB_RET(rc == 12) int y = STAB_SEL(StabClamp(g_startYear - g_subAmmoCfg[rc].m_year[0], 0, StabClamp(g_subAmmoCfg[rc].m_nbYears, 1, 10) - 1), g_startYear - g_subAmmoCfg[rc].m_year[0]);   // SH3B-26
    // SH3B-28 (B, TowerDefaultGuns): the mounts of the fitted tower (m_boatDefs[m_boatType]), not of entry rc
    int defT = STAB_FIX_SEL(TowerDefaultGuns, (unsigned int)GIU()->m_boatType < 13 ? GIU()->m_boatType : rc, rc);
    if (!keep) {
        for (i = 1; i < 7; i++) {
            if (GIU()->m_boatType != g_subAmmoCfg[rc].m_guns[y][0] && GIU()->m_curPatrol == 0) {
                if (UCareer()->m_boatDefs[defT].m_guns[i - 1] >= 0) {
                    m_slots[i]->m_state = 1;
                    m_slots[i]->m_current = 0;
                    m_slots[i]->m_focusable = 1;
                } else if (UCareer()->m_boatDefs[defT].m_guns[i - 1] == -1) {
                    m_slots[i]->m_state = 1;
                    m_slots[i]->m_current = 3;
                } else
                    m_slots[i]->m_state = 0;
            } else {
                if (GIU()->m_equip[i] >= 0) {
                    m_slots[i]->m_state = 1;
                    m_slots[i]->m_current = 0;
                    m_slots[i]->m_focusable = 1;
                } else if (GIU()->m_equip[i] == -1) {
                    m_slots[i]->m_state = 1;
                    m_slots[i]->m_current = 3;
                } else
                    m_slots[i]->m_state = 0;
            }
        }
    }
    if (type != -1) {
        for (rc = 0; rc < 12; rc++) {
            if (g_subAmmoCfg[rc].m_type == campaign && g_subAmmoCfg[rc].m_version == version)
                break;
        }
        STAB_RET(rc == 12) y = STAB_SEL(StabClamp(g_startYear - g_subAmmoCfg[rc].m_year[0], 0, StabClamp(g_subAmmoCfg[rc].m_nbYears, 1, 10) - 1), g_startYear - g_subAmmoCfg[rc].m_year[0]);   // SH3B-26
        LoadEquipPictures(campaign);
        for (i = 0; i < 8; i++) {
            if (!keep) {
                if (GIU()->m_upgrades[i] >= 0) {
                    m_equip[i]->m_state = 1;
                    m_equip[i]->m_current = 0;
                    m_equip[i]->m_focusable = 1;
                } else if (GIU()->m_upgrades[i] == -1) {
                    if (m_bac[i].m_count > 0)
                        m_equip[i]->m_state = 1;
                    else
                        m_equip[i]->m_state = 0;
                    m_equip[i]->m_current = 3;
                } else
                    m_equip[i]->m_state = 0;
            } else {
                if (g_subAmmoCfg[rc].m_upgrades[y][i] >= 0) {
                    m_equip[i]->m_state = 1;
                    m_equip[i]->m_current = 0;
                    m_equip[i]->m_focusable = 1;
                } else if (g_subAmmoCfg[rc].m_upgrades[y][i] == -1) {
                    m_equip[i]->m_state = 1;
                    m_equip[i]->m_current = 3;
                } else
                    m_equip[i]->m_state = 0;
            }
        }
        if (!keep) {
            for (i = 1; i < 7; i++) {
                if (GIU()->m_equip[i] >= 0) {
                    m_slots[i]->m_state = 1;
                    m_slots[i]->m_current = 0;
                    m_slots[i]->m_focusable = 1;
                } else if (GIU()->m_equip[i] == -1) {
                    m_slots[i]->m_state = 1;
                    m_slots[i]->m_current = 3;
                } else
                    m_slots[i]->m_state = 0;
            }
        } else {
            for (i = 1; i < 7; i++) {
                if (UCareer()->m_boatDefs[type].m_guns[i - 1] >= 0) {
                    m_slots[i]->m_state = 1;
                    m_slots[i]->m_current = 0;
                    m_slots[i]->m_focusable = 1;
                } else if (UCareer()->m_boatDefs[type].m_guns[i - 1] == -1) {
                    m_slots[i]->m_state = 1;
                    m_slots[i]->m_current = 3;
                } else
                    m_slots[i]->m_state = 0;
            }
        }
    }
}

// A3-G1-38: InitBoat called behind a LoadCareer (A3-REV-10: the FUNCTION annotation belongs to InitBoat, below)
void CPageUboat::InitBoatLoaded()
{
    // A3-G1-38 (B, KeepPrePatrolPurchases): InitBoat behind a LoadCareer (continue / load career)
    s_stabBoatLoaded = true;
    InitBoat();
    s_stabBoatLoaded = false;
}

// Sets up the page for the current career boat (also called by the career pages).  Before
// the first patrol the tower type, crew stations, coatings and guns are reset to the defaults
// of the start year.
// FUNCTION: SH3 0x0045f1f0
void CPageUboat::InitBoat()
{
    m_63c = g_subVersion;
    m_boatType = GIU()->m_boatType;
    FillTorpedoStock();
    if (GIU()->m_curPatrol <= 0) {
        UpdateBoatType(false);
        // A3-G1-38 (B, KeepPrePatrolPurchases): after a LoadCareer the record's equipment, guns and crew stations
        // stay (they were reset to the year's defaults on every reload before patrol 1, the renown stayed spent)
        if (!(s_stabBoatLoaded && STAB_FIX(KeepPrePatrolPurchases))) {
            ResetCrewSlots();
            ResetEquipDefaults();
            ResetGuns();
        }
    }
    strcpy(GIU()->m_subClassName, g_BoatNames[g_CampaignMode][g_subVersion]);
    SetupBoat(-1, -1, -1, false);
    LoadEquipPictures(g_CampaignMode);
    SetCampaign(g_CampaignMode, g_subVersion);
    int i;
    for (i = 1; i < 7; i++) {
        if (m_slots[i]->m_current != 3)
            m_slots[i]->m_current = 0;
    }
    for (i = 0; i < 8; i++) {
        if (m_equip[i]->m_current != 3)
            m_equip[i]->m_current = 0;
    }
    m_aa0->m_state = 0;
    m_aa4->m_state = 0;
    m_aa8->m_state = 0;
}

// Buys the boat type selected in the list (m_boatType).
// (The conning tower / deck configuration of tab 1.)  Price m_boatDefs[type].m_cost renown;
// the career clock advances by the refit days stored at career +0x1ffaf4 (the slot-0 entry of
// the per-slot table InstallGun uses); the guns become the type's default gun list (-100 =
// no such mount on this tower); the barracks rebalances the special crew posts.
// FUNCTION: SH3 0x0045f410
void CPageUboat::BuyBoat()
{
    if (GIU()->m_boatType == m_boatType) {
        g_pExitPrompt_r3->ShowOK(NULL, g_MenuStrings.GetString(0x6f4));
        return;
    }
    if (g_pExitPrompt_r3->Ask(NULL, g_MenuStrings.GetString(100), 1) == 1) {
        m_boatType = GIU()->m_boatType;
        return;
    }
    int sel = m_list->m_114;
    if (g_PlayerRenown < UCareer()->m_boatDefs[m_boatType].m_cost) {
        g_pExitPrompt_r3->ShowOK(NULL, g_MenuStrings.GetString(0x30));
        m_list->SetSelection(sel);
        m_boatType = GIU()->m_boatType;
        return;
    }
    AdvanceCareerDays(*(int*)((char*)UCareer() + 0x1ffaf4));
    GIU()->m_1d9cf7 = true;
    ((CPageBarracks*)g_pGame->m_100)->RebalanceSpecial(false);
    m_aa0->m_state = 0;
    m_aa4->m_state = 0;
    m_aa8->m_state = 0;
    GIU()->m_boatType = m_boatType;
    for (int i = 1; i < 7; i++) {
        if (UCareer()->m_boatDefs[GIU()->m_boatType].m_guns[i - 1] != -100) {
            GIU()->m_equip[i] = UCareer()->m_boatDefs[GIU()->m_boatType].m_guns[i - 1];
            m_slots[i]->m_state = 1;
        } else {
            GIU()->m_equip[i] = -100;
            m_slots[i]->m_state = 0;
        }
        UpdateGun(i);
    }
    g_PlayerRenown -= UCareer()->m_boatDefs[GIU()->m_boatType].m_cost;
    SetupBoat(m_boatType, g_CampaignMode, g_subVersion, true);
    m_658 = false;
    m_c0c = true;
    for (int k = 0; k < 8; k++) {
        m_equip[k]->m_state = 0;
        m_a80[k]->m_state = 0;
    }
}

// Selects the boat configuration (campaign, version).  The tower type shown is the year's
// default unless the career is already under way (then the installed one).
// FUNCTION: SH3 0x0045f760
void CPageUboat::SelectBoat(int campaign, int version, bool keep)
{
    m_60c->m_current = campaign;
    int i;
    for (i = 0; i < 12; i++) {
        if (g_subAmmoCfg[i].m_type == campaign && g_subAmmoCfg[i].m_version == version)
            break;
    }
    STAB_RET(i == 12) int type = g_subAmmoCfg[i].m_guns[STAB_SEL(StabClamp(g_startYear - g_subAmmoCfg[i].m_year[0], 0, StabClamp(g_subAmmoCfg[i].m_nbYears, 1, 10) - 1), g_startYear - g_subAmmoCfg[i].m_year[0])][0];   // SH3B-26
    if (type != GIU()->m_boatType && GIU()->m_curPatrol != 0)
        type = GIU()->m_boatType;
    if (!keep)
        SetupBoat(type, campaign, version, false);
    else
        SetupBoat(m_boatType, campaign, version, keep);
}

// Switches the boat class to the one of boat list line `line` (VII, II, IX or XXI).
// The version is decoded from the class name of the line (e.g. VIIB 0, VIIC 1, VIIC/41 2,
// VIIC/42 3; IIA 0, IIB 1; IXB 0, IXC 1, IXC/40 2, IXD2 3; XXI 0).  Refused when the class is
// not available at the date (CheckCampaignDate shows the reason), when it is the current boat,
// when the renown is below the boat's price, or (type II) once the player commands a larger
// class.  On success: crew reassigned for the new class, boat name picked at random, tower
// type / crew stations / guns reset to the year's defaults, price paid, and the career clock
// advanced by the class's switch time (g_UboatTypes[class].m_days).
// FUNCTION: SH3 0x0045f880
void CPageUboat::SwitchCampaign(int line)
{
    int campaign = 0;
    if (m_list->m_numItems == 0)
        return;
    int sel = m_list->m_114;
    if (g_pExitPrompt_r3->Ask(NULL, MenuString(100), 1) == 1) {
        m_list->SetSelection(sel);
        SetCampaign(g_CampaignMode, g_subVersion);
        return;
    }
    int i;
    if (strstr(ListItem(m_list, line), "VII")) {
        if (!CheckCampaignDate(1)) {
            m_list->SetSelection(sel);
            SetCampaign(g_CampaignMode, g_subVersion);
            return;
        }
        if (m_list->GetItem(line)[3] == 'B')
            m_63c = 0;
        else if (*(int*)(m_list->GetItem(line) + 3) == '14/C')
            m_63c = 2;
        else if (*(int*)(m_list->GetItem(line) + 3) == '24/C')
            m_63c = 3;
        else
            m_63c = 1;
        for (i = 0; i < 12; i++) {
            if (g_subAmmoCfg[i].m_type == 1 && g_subAmmoCfg[i].m_version == m_63c)
                break;
        }
        if (g_CampaignMode == 1 && g_subVersion == m_63c) {
            g_pExitPrompt_r3->ShowOK(NULL, MenuString(0x6f4));
            return;
        }
        if (g_PlayerRenown < g_subAmmoCfg[i].m_renown[g_startYear - g_subAmmoCfg[i].m_year[0]]) {
            g_pExitPrompt_r3->ShowOK(NULL, MenuString(0x30));
            m_list->SetSelection(sel);
            SetCampaign(g_CampaignMode, g_subVersion);
            return;
        }
        campaign = 1;
    } else if (strstr(ListItem(m_list, line), "II")) {
        if (g_CampaignMode >= 1) {
            g_pExitPrompt_r3->ShowOK(NULL, MenuString(0x7af));
            m_list->SetSelection(sel);
            SetCampaign(g_CampaignMode, g_subVersion);
            return;
        }
        if (!CheckCampaignDate(0)) {
            m_list->SetSelection(sel);
            SetCampaign(g_CampaignMode, g_subVersion);
            return;
        }
        if (m_list->GetItem(line)[2] == 'A')
            m_63c = 0;
        else
            m_63c = 1;
        SelectBoat(0, m_63c, false);
        for (i = 0; i < 12; i++) {
            if (g_subAmmoCfg[i].m_type == 0 && g_subAmmoCfg[i].m_version == m_63c)
                break;
        }
        if (g_CampaignMode == 0 && g_subVersion == m_63c) {
            g_pExitPrompt_r3->ShowOK(NULL, MenuString(0x6f4));
            return;
        }
        if (g_PlayerRenown < g_subAmmoCfg[i].m_renown[g_startYear - g_subAmmoCfg[i].m_year[0]]) {
            g_pExitPrompt_r3->ShowOK(NULL, MenuString(0x30));
            m_list->SetSelection(sel);
            SetCampaign(g_CampaignMode, g_subVersion);
            return;
        }
        campaign = 0;
    }
    if (strstr(ListItem(m_list, line), "IX")) {
        if (!CheckCampaignDate(2)) {
            m_list->SetSelection(sel);
            SetCampaign(g_CampaignMode, g_subVersion);
            return;
        }
        if (m_list->GetItem(line)[2] == 'B')
            m_63c = 0;
        else if (*(int*)(m_list->GetItem(line) + 2) == '04/C')
            m_63c = 2;
        else if (m_list->GetItem(line)[2] == 'C')
            m_63c = 1;
        else if (m_list->GetItem(line)[2] == 'D' && m_list->GetItem(line)[3] == '2')
            m_63c = 3;
        for (i = 0; i < 12; i++) {
            if (g_subAmmoCfg[i].m_type == 2 && g_subAmmoCfg[i].m_version == m_63c)
                break;
        }
        if (g_CampaignMode == 2 && g_subVersion == m_63c) {
            g_pExitPrompt_r3->ShowOK(NULL, MenuString(0x6f4));
            return;
        }
        if (g_PlayerRenown < g_subAmmoCfg[i].m_renown[g_startYear - g_subAmmoCfg[i].m_year[0]]) {
            g_pExitPrompt_r3->ShowOK(NULL, MenuString(0x30));
            m_list->SetSelection(sel);
            SetCampaign(g_CampaignMode, g_subVersion);
            return;
        }
        campaign = 2;
    }
    if (strstr(ListItem(m_list, line), "XXI")) {
        if (!CheckCampaignDate(3)) {
            m_list->SetSelection(sel);
            SetCampaign(g_CampaignMode, g_subVersion);
            return;
        }
        m_63c = 0;
        for (i = 0; i < 12; i++) {
            if (g_subAmmoCfg[i].m_type == 3 && g_subAmmoCfg[i].m_version == m_63c)
                break;
        }
        if (g_CampaignMode == 3 && g_subVersion == m_63c) {
            g_pExitPrompt_r3->ShowOK(NULL, MenuString(0x6f4));
            return;
        }
        if (g_PlayerRenown < g_subAmmoCfg[i].m_renown[g_startYear - g_subAmmoCfg[i].m_year[0]]) {
            g_pExitPrompt_r3->ShowOK(NULL, MenuString(0x30));
            m_list->SetSelection(sel);
            SetCampaign(g_CampaignMode, g_subVersion);
            return;
        }
        campaign = 3;
    }
    ((CPageBarracks*)g_pGame->m_100)->RebalanceSpecial(false);
    ((CPageBarracks*)g_pGame->m_100)->RebalanceCareer(8);
    ArrangeCrewForSide(campaign);
    g_CampaignMode = campaign;
    g_subVersion = m_63c;
    SelectBoat(campaign, m_63c, false);
    strcpy(GIU()->m_subClassName, g_BoatNames[g_CampaignMode][g_subVersion]);
    PickBoatName();
    UpdateBoatType(true);
    SetCampaign(g_CampaignMode, g_subVersion);
    SelectBoat(g_CampaignMode, g_subVersion, false);
    ResetCrewSlots();
    ResetGuns();
    SetupBoat(-1, -1, -1, false);
    m_aa0->m_state = 0;
    m_aa4->m_state = 0;
    m_aa8->m_state = 0;
    LoadEquipPictures(g_CampaignMode);
    int c = g_CampaignMode;
    int v = g_subVersion;
    for (i = 0; i < 12; i++) {
        if (g_subAmmoCfg[i].m_type == c && g_subAmmoCfg[i].m_version == v)
            break;
    }
    g_PlayerRenown -= g_subAmmoCfg[i].m_renown[g_startYear - g_subAmmoCfg[i].m_year[0]];
    m_658 = false;
    for (int k = 0; k < 8; k++) {
        m_equip[k]->m_state = 0;
        m_a80[k]->m_state = 0;
    }
    LoadEquipCfg();
    AdvanceCareerDays(g_UboatTypes[g_CampaignMode].m_days);
    GIU()->m_1d9cf7 = true;
}

// Hides the info box (gun picture and texts); expanded at every use.
#define HideInfo() \
    { \
        m_c00->m_state = 0; \
        m_bfc->m_state = 0; \
        m_c04->m_state = 0; \
        m_a78->m_state = 0; \
        int hn = 0; \
        do m_c10[hn]->m_state = 0; \
        while (++hn < 2); \
    }

// Inline copy of SetCampaign (0x45b780): the message handler expands it for IX and XXI.
inline void CPageUboat::ShowCampaign(int campaign, int version)
{
    char path[0x34];
    m_c00->Free();
    m_c00->Alloc(1);
    m_c00->MoveTo(261.0f, 340.0f, 204.8f, 25.6f, 0);
    switch (campaign) {
    case 0:
        sprintf(path, "%s", "Data/Menu/Data/Typ2_2.tga");
        break;
    case 1:
        if (version == 0)
            sprintf(path, "%s", "Data/Menu/Data/Typ7_2.tga");
        else
            sprintf(path, "%s", "Data/Menu/Data/Typ7_3.tga");
        break;
    case 2:
        sprintf(path, "%s", "Data/Menu/Data/Typ9_2.tga");
        break;
    case 3:
        sprintf(path, "%s", "Data/Menu/Data/Typ21_2.tga");
        break;
    }
    m_c00->SetBitmapChecked(0, path, 1, 5, 0xfffffffe, 0, 0, 1.0f, 1.0f);
    sprintf(m_a60, "%s%s", g_MenuStrings.GetString(0x77f), g_BoatNames[campaign][version] + 6);
    m_bfc->SetText(m_a60);
    int n = 0;
    do {
        if (g_subAmmoCfg[n].m_type == campaign && g_subAmmoCfg[n].m_version == version)
            break;
    } while (++n < 12);
    m_c04->SetText(g_MenuStrings.GetString(n + 0x352));
    m_c04->m_firstLine = 0;
    char* fmt = g_MenuStrings.GetString(0x777);
    STAB_DO(if (n < 12) StabFmtCut(m_aac, sizeof(m_aac), fmt, "f", 0, (double)g_subAmmoCfg[n].m_renown[StabClamp(g_startYear - g_subAmmoCfg[n].m_year[0], 0, StabClamp(g_subAmmoCfg[n].m_nbYears, 1, 10) - 1)]); else m_aac[0] = 0) STAB_ORIG(sprintf(m_aac, fmt, g_subAmmoCfg[n].m_renown[g_startYear - g_subAmmoCfg[n].m_year[0]]))   // UI-12; A2-EXE-14: SetCampaign's SH3B-26 guard (no row: no price; the year clamped to the row)
    m_a78->SetText(m_aac);
}

// Disables the equipment buttons without items (and without an installed item).
#define UpdateEquipTabs() \
    for (int ek = 0; ek < 8; ek++) { \
        if (ek == 0) { \
            if (m_bac[0].m_count <= 0 && GIU()->m_upgrades[0] <= 0) \
                m_equip[0]->m_state = 0; \
            else if (GIU()->m_upgrades[7] <= 0) \
                m_equip[7]->m_state = 0; \
        } else if (ek != 7 && m_bac[ek].m_count <= 0 && GIU()->m_upgrades[ek] <= 0 || FindUboatName(ek) == -1) \
            m_equip[ek]->m_state = 0; \
    }

// The page's message handler.  The six tabs (m_638 = the open tab): 0 boat class / version
// (SwitchCampaign), 1 conning tower type (BuyBoat), 2 guns (InstallGun), 3 torpedoes, with the
// torpedo page embedded (LoadTorpedo), 4 equipment (BuyEquip), 5 hull coatings and emblem
// (InstallEquip).  Messages:
//   0xaaaa0007  a tab radio button was checked: show that tab's group and fill its lists;
//   0xaaaa0023  a list line was activated (double click): the tab's buy / install action;
//   0xaaaa0004  button released: the action button 0x0700000b (same actions), the torpedo page
//               close 0x07000106, 0x0700002f opens page 0x2f000000, a gun slot (0x0700000d..)
//               or equipment button (0x07000014..) jumps to the guns / equipment tab with that
//               slot preselected, 0x0700001c returns to the career menu;
//   0xaaaa0002  focus received: hover highlight (bitmap frame 1) of slot / equipment buttons;
//   0xaaaa000e  list selection changed: show the selected item in the info box.
// The first line of the body is a codegen device of dead locals, not game logic.
// FUNCTION: SH3 0x004602e0 -- MATCH: the FITTED dead-local count in the first line plus MenuString() for the m_c04 text (sonnet-4602e0b); history (fableS19; codegen-recipes item 208): seven `[GIU() + (K - this) + &slot[k]]` operand orders in the mark loops (item 148: the shared `K - this` temp is older than the later loops' induction temps; sh3.exe adds it first in all ten loops). No loop here may be an unroll candidate (the bound-first `for` tests, the `do` loops), `sel` is ONE variable of the 0xaaaa000e cases
int CPageUboat::Message(int msg, unsigned int id, unsigned int p)
{ /* FITTED: 620 dead locals steer the optimizer-temp numbering of this function (window 588..650; pinned_matches) */ int z0=0,z1=0,z2=0,z3=0,z4=0,z5=0,z6=0,z7=0,z8=0,z9=0,z10=0,z11=0,z12=0,z13=0,z14=0,z15=0,z16=0,z17=0,z18=0,z19=0,z20=0,z21=0,z22=0,z23=0,z24=0,z25=0,z26=0,z27=0,z28=0,z29=0,z30=0,z31=0,z32=0,z33=0,z34=0,z35=0,z36=0,z37=0,z38=0,z39=0,z40=0,z41=0,z42=0,z43=0,z44=0,z45=0,z46=0,z47=0,z48=0,z49=0,z50=0,z51=0,z52=0,z53=0,z54=0,z55=0,z56=0,z57=0,z58=0,z59=0,z60=0,z61=0,z62=0,z63=0,z64=0,z65=0,z66=0,z67=0,z68=0,z69=0,z70=0,z71=0,z72=0,z73=0,z74=0,z75=0,z76=0,z77=0,z78=0,z79=0,z80=0,z81=0,z82=0,z83=0,z84=0,z85=0,z86=0,z87=0,z88=0,z89=0,z90=0,z91=0,z92=0,z93=0,z94=0,z95=0,z96=0,z97=0,z98=0,z99=0,z100=0,z101=0,z102=0,z103=0,z104=0,z105=0,z106=0,z107=0,z108=0,z109=0,z110=0,z111=0,z112=0,z113=0,z114=0,z115=0,z116=0,z117=0,z118=0,z119=0,z120=0,z121=0,z122=0,z123=0,z124=0,z125=0,z126=0,z127=0,z128=0,z129=0,z130=0,z131=0,z132=0,z133=0,z134=0,z135=0,z136=0,z137=0,z138=0,z139=0,z140=0,z141=0,z142=0,z143=0,z144=0,z145=0,z146=0,z147=0,z148=0,z149=0,z150=0,z151=0,z152=0,z153=0,z154=0,z155=0,z156=0,z157=0,z158=0,z159=0,z160=0,z161=0,z162=0,z163=0,z164=0,z165=0,z166=0,z167=0,z168=0,z169=0,z170=0,z171=0,z172=0,z173=0,z174=0,z175=0,z176=0,z177=0,z178=0,z179=0,z180=0,z181=0,z182=0,z183=0,z184=0,z185=0,z186=0,z187=0,z188=0,z189=0,z190=0,z191=0,z192=0,z193=0,z194=0,z195=0,z196=0,z197=0,z198=0,z199=0,z200=0,z201=0,z202=0,z203=0,z204=0,z205=0,z206=0,z207=0,z208=0,z209=0,z210=0,z211=0,z212=0,z213=0,z214=0,z215=0,z216=0,z217=0,z218=0,z219=0,z220=0,z221=0,z222=0,z223=0,z224=0,z225=0,z226=0,z227=0,z228=0,z229=0,z230=0,z231=0,z232=0,z233=0,z234=0,z235=0,z236=0,z237=0,z238=0,z239=0,z240=0,z241=0,z242=0,z243=0,z244=0,z245=0,z246=0,z247=0,z248=0,z249=0,z250=0,z251=0,z252=0,z253=0,z254=0,z255=0,z256=0,z257=0,z258=0,z259=0,z260=0,z261=0,z262=0,z263=0,z264=0,z265=0,z266=0,z267=0,z268=0,z269=0,z270=0,z271=0,z272=0,z273=0,z274=0,z275=0,z276=0,z277=0,z278=0,z279=0,z280=0,z281=0,z282=0,z283=0,z284=0,z285=0,z286=0,z287=0,z288=0,z289=0,z290=0,z291=0,z292=0,z293=0,z294=0,z295=0,z296=0,z297=0,z298=0,z299=0,z300=0,z301=0,z302=0,z303=0,z304=0,z305=0,z306=0,z307=0,z308=0,z309=0,z310=0,z311=0,z312=0,z313=0,z314=0,z315=0,z316=0,z317=0,z318=0,z319=0,z320=0,z321=0,z322=0,z323=0,z324=0,z325=0,z326=0,z327=0,z328=0,z329=0,z330=0,z331=0,z332=0,z333=0,z334=0,z335=0,z336=0,z337=0,z338=0,z339=0,z340=0,z341=0,z342=0,z343=0,z344=0,z345=0,z346=0,z347=0,z348=0,z349=0,z350=0,z351=0,z352=0,z353=0,z354=0,z355=0,z356=0,z357=0,z358=0,z359=0,z360=0,z361=0,z362=0,z363=0,z364=0,z365=0,z366=0,z367=0,z368=0,z369=0,z370=0,z371=0,z372=0,z373=0,z374=0,z375=0,z376=0,z377=0,z378=0,z379=0,z380=0,z381=0,z382=0,z383=0,z384=0,z385=0,z386=0,z387=0,z388=0,z389=0,z390=0,z391=0,z392=0,z393=0,z394=0,z395=0,z396=0,z397=0,z398=0,z399=0,z400=0,z401=0,z402=0,z403=0,z404=0,z405=0,z406=0,z407=0,z408=0,z409=0,z410=0,z411=0,z412=0,z413=0,z414=0,z415=0,z416=0,z417=0,z418=0,z419=0,z420=0,z421=0,z422=0,z423=0,z424=0,z425=0,z426=0,z427=0,z428=0,z429=0,z430=0,z431=0,z432=0,z433=0,z434=0,z435=0,z436=0,z437=0,z438=0,z439=0,z440=0,z441=0,z442=0,z443=0,z444=0,z445=0,z446=0,z447=0,z448=0,z449=0,z450=0,z451=0,z452=0,z453=0,z454=0,z455=0,z456=0,z457=0,z458=0,z459=0,z460=0,z461=0,z462=0,z463=0,z464=0,z465=0,z466=0,z467=0,z468=0,z469=0,z470=0,z471=0,z472=0,z473=0,z474=0,z475=0,z476=0,z477=0,z478=0,z479=0,z480=0,z481=0,z482=0,z483=0,z484=0,z485=0,z486=0,z487=0,z488=0,z489=0,z490=0,z491=0,z492=0,z493=0,z494=0,z495=0,z496=0,z497=0,z498=0,z499=0,z500=0,z501=0,z502=0,z503=0,z504=0,z505=0,z506=0,z507=0,z508=0,z509=0,z510=0,z511=0,z512=0,z513=0,z514=0,z515=0,z516=0,z517=0,z518=0,z519=0,z520=0,z521=0,z522=0,z523=0,z524=0,z525=0,z526=0,z527=0,z528=0,z529=0,z530=0,z531=0,z532=0,z533=0,z534=0,z535=0,z536=0,z537=0,z538=0,z539=0,z540=0,z541=0,z542=0,z543=0,z544=0,z545=0,z546=0,z547=0,z548=0,z549=0,z550=0,z551=0,z552=0,z553=0,z554=0,z555=0,z556=0,z557=0,z558=0,z559=0,z560=0,z561=0,z562=0,z563=0,z564=0,z565=0,z566=0,z567=0,z568=0,z569=0,z570=0,z571=0,z572=0,z573=0,z574=0,z575=0,z576=0,z577=0,z578=0,z579=0,z580=0,z581=0,z582=0,z583=0,z584=0,z585=0,z586=0,z587=0,z588=0,z589=0,z590=0,z591=0,z592=0,z593=0,z594=0,z595=0,z596=0,z597=0,z598=0,z599=0,z600=0,z601=0,z602=0,z603=0,z604=0,z605=0,z606=0,z607=0,z608=0,z609=0,z610=0,z611=0,z612=0,z613=0,z614=0,z615=0,z616=0,z617=0,z618=0,z619=0;
    TraceMenuMessage("UBoat", msg, id, p);
    int k;
    switch (msg) {
    case 0xaaaa0007: {
        int t = id - 0x7000002;
        if (t < 0 || t >= 6)
            break;
        m_groups[t]->ResetAlpha();
        ShowGroup(t);
        LoadState();
        HideInfo()
        SelectBoat(g_CampaignMode, g_subVersion, m_c0c);
        k = 0;
        do {
            m_equip[k]->m_state = 0;
            m_a80[k]->m_state = 0;
        } while (++k < 8);
        switch (t) {
        case 0:
            FillBoatList();
            m_c00->m_state = 1;
            m_bfc->m_state = 1;
            m_c04->m_state = 1;
            m_a78->m_state = 1;
            SetCampaign(g_CampaignMode, g_subVersion);
            break;
        case 1:
            FillTypeList();
            ShowBoatType(g_CampaignMode, g_subVersion, GIU()->m_boatType);
            m_c00->m_state = 1;
            m_bfc->m_state = 1;
            m_c04->m_state = 1;
            m_a78->m_state = 1;
            break;
        case 2:
            FillGunLists();
            break;
        case 3: {
            // A3-G1-36 (B, FixTorpedoStockReroll): the stock is drawn once per stay (patrol, flotilla, month),
            // not at every click on the tab; InitBoat (career start / load) still draws
            int c36, v36, y36, m36;
            GetStartInfo(&c36, &v36, &y36, &m36);
            if (!STAB_FIX(FixTorpedoStockReroll) || s_stabStockKey[0] != GIU()->m_curPatrol
                || s_stabStockKey[1] != GIU()->m_flotList[GIU()->m_flotSel] || s_stabStockKey[2] != y36 * 12 + m36)
                FillTorpedoStock();
            }
            FillItemList();
            if (m_torpPage->IsActive())
                PlaceTorpedoPage();
            TORP()->m_8f0->MoveTo(540.0f, 550.0f, 410.0f, 400.0f, 0);
            m_torpPage->MoveTo(35.0f, 160.0f, 0, 0, 0);
            m_torpPage->ResetAlpha();
            m_610->m_state = 1;
            ((CPageTorpedo*)m_torpPage)->ShowInfo(TORP()->m_slotItem[17], TORP()->m_slotBmp[17], TORP()->m_slotBmp[17]->m_current);
            TORP()->m_sel = 0x11;
            TORP()->m_group = 1;
            break;
        case 4: {
            int n = 0;
            do m_equip[n]->m_state = 1;
            while (++n < 8);
            FillEquipLists();
            UpdateEquipTabs()
            break;
        }
        case 5:
            FillEquipList();
            break;
        }
        if (t != 3) {
            m_torpPage->Refresh();
            PlaceTorpedoPage();
            m_610->m_state = 0;
            m_108->m_state = 0;
        }
        for (k = t + 1; k < 6; k++)
            m_groups[k]->Refresh();
        m_638 = t;
        break;
    }
    case 0xaaaa0023:
        StabDoubleClickConsumed();   // A3-G1-10 (input.cpp): the double click on a list line is this page's gesture, no second click is made of it
        switch (m_638) {
        case 0:
            if (id - 0x700000a == 0) {
                m_list->m_158 = true;
                SwitchCampaign(p);
            }
            break;
        case 1:
            if (id - 0x700000a == 0) {
                m_list->m_158 = true;
                if (m_list->m_numItems != 0)
                    BuyBoat();
            }
            break;
        case 2:
            if (id - 0x700000c == 0 && m_list->m_numItems != 0) {
                m_list->m_158 = false;
                m_list2->m_158 = true;
                InstallGun();
                m_list->m_158 = true;
            }
            break;
        case 3:
            if (id - 0x700000a == 0 && m_list->m_numItems != 0) {
                m_list->m_158 = true;
                LoadTorpedo();
            }
            break;
        case 4:
            if (m_list->m_numItems != 0)
                BuyEquip();
            break;
        case 5:
            if (m_list->m_numItems != 0)
                InstallEquip();
            break;
        }
        break;
    case 0xaaaa0004:
        if (id - 0x700000b == 0) {
            switch (m_638) {
            case 0:
                SwitchCampaign(p);
                break;
            case 1:
                BuyBoat();
                break;
            case 2:
                InstallGun();
                break;
            case 3:
                LoadTorpedo();
                break;
            case 4:
                BuyEquip();
                break;
            case 5:
                InstallEquip();
                break;
            }
        } else if (id - 0x7000106 == 0) {
            m_torpPage->Refresh();
            PlaceTorpedoPage();
            m_610->m_state = 0;
            m_108->m_state = 0;
        } else if (id - 0x700002f == 0)
            Open(0x2f000000, 0);
        else if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x407)) {
            if (m_638 != 0 && m_638 != 1 && m_638 != 3 && m_638 != 4)
                HideInfo()
            int i = id - 0x700000d;
            if (i >= 0 && i < 7) {
                SelectSlot(i);
                if (i != 0) {
                    m_groups[2]->ResetAlpha();
                    ShowGroup(2);
                    int sel = m_list->m_sel;
                    LoadState();
                    HideInfo()
                    SelectBoat(g_CampaignMode, g_subVersion, m_c0c);
                    m_638 = 2;
                    m_tabs[2]->Check();
                    PressTab(2);
                    FillGunLists();
                    if (GIU()->m_boatType == 8) {
                        if (i >= 4 && i <= 6)
                            sel = 0;
                    } else {
                        switch (i) {
                        case 1:
                            sel = 0;
                            break;
                        case 2:
                        case 3:
                            sel = 1;
                            break;
                        }
                    }
                    m_list->m_sel = sel;
                    if (m_list->m_numItems == 1)
                        m_list->m_sel = 0;
                    m_slots[i]->m_current = 2;
                } else {
                    m_groups[1]->ResetAlpha();
                    ShowGroup(1);
                    LoadState();
                    HideInfo()
                    SelectBoat(g_CampaignMode, g_subVersion, m_c0c);
                    m_638 = 1;
                    m_tabs[1]->Check();
                    PressTab(1);
                    FillTypeList();
                    ShowBoatType(g_CampaignMode, g_subVersion, GIU()->m_boatType);
                    m_c04->m_state = 1;
                    m_bfc->m_state = 1;
                    m_c00->m_state = 1;
                    m_slots[0]->m_current = 2;
                }
                int g = -1;
                if (m_638 == 2) {
                    if (i >= 1 && i < 2) {
                        m_list->SetSelection(0);
                        FillGunList(0, i);
                        g = 0;
                    } else if (i >= 2 && i < 4) {
                        m_list->SetSelection(2);
                        FillGunList(2, i);
                        g = 2;
                    } else if (i >= 4) {
                        m_list->SetSelection(1);
                        FillGunList(1, i);
                        g = 1;
                    }
                }
                k = 0;
                do {
                    if (GIU()->m_upgrades[k] > 0)
                        m_equip[k]->m_current = 0;
                    else
                        m_equip[k]->m_current = 3;
                } while (++k < 8);
                if (g != -1 && m_678[g].m_count == 0 && m_list2->m_sel == -1) {
                    m_list2->AddItemID(0x1004);
                    m_list2->SetSelection(m_678[g].m_count);
                }
                if (m_638 == 4)
                    ClearLists();
                k = 0;
                do {
                    m_equip[k]->m_state = 0;
                    m_a80[k]->m_state = 0;
                } while (++k < 8);
            } else if (id - 0x7000020 == 0) {
                k = 1;
                do {
                    if (GIU()->m_equip[k] >= 0)
                        m_slots[k]->m_current = 0;
                    else
                        m_slots[k]->m_current = 3;
                } while (++k < 7);
                m_slots[0]->m_current = 0;
                k = 0;
                do {
                    if (GIU()->m_upgrades[k] > 0)
                        m_equip[k]->m_current = 0;
                    else
                        m_equip[k]->m_current = 3;
                } while (++k < 8);
                if (m_638 == 2 || m_638 == 4)
                    ClearLists();
            } else {
                int e = id - 0x7000014;
                if (e >= 0 && e < 8) {
                    SelectEquip(e);
                    ShowGroup(4);
                    LoadState();
                    HideInfo()
                    SelectBoat(g_CampaignMode, g_subVersion, m_c0c);
                    m_638 = 4;
                    m_tabs[4]->Check();
                    PressTab(4);
                    int n = 0;
                    do m_equip[n]->m_state = 1;
                    while (++n < 8);
                    FillEquipLists();
                    UpdateEquipTabs()
                    int sel;
                    if (m_638 == 4 && (sel = FindUboatName(e)) != -1) {
                        m_list->SetSelection(sel);
                        MatchUboatName(&sel);
                        FillEquipGroup(sel);
                    }
                    k = 0;
                    do {
                        if (m_slots[k]->m_current != 3)
                            m_slots[k]->m_current = 0;
                    } while (++k < 7);
                    if (m_638 == 2)
                        ClearLists();
                    m_equip[e]->m_current = 2;
                } else if (id - 0x700001c == 0)
                    Open(0x04000000, 0);
            }
        }
        break;
    case 0xaaaa0002:
        if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x407)) {
            MenuStatBmpArray* item;
            int i = id - 0x700000d;
            if (i >= 0 && i < 7) {
                for (k = 1; i > k; k++) {
                    if (m_slots[k]->m_current == 1)
                        m_slots[k]->m_current = GIU()->m_equip[k] < 0 ? 3 : 0;
                }
                for (k = i + 1; 7 > k; k++) {
                    if (m_slots[k]->m_current == 1)
                        m_slots[k]->m_current = GIU()->m_equip[k] < 0 ? 3 : 0;
                }
                item = m_slots[i];
            } else if (id - 0x7000020 == 0) {
                k = 1;
                do {
                    if (m_slots[k]->m_current == 1)
                        m_slots[k]->m_current = GIU()->m_equip[k] < 0 ? 3 : 0;
                } while (++k < 7);
                if (m_slots[0]->m_current == 1)
                    m_slots[0]->m_current = 0;
                k = 0;
                do {
                    if (m_equip[k]->m_current == 1)
                        m_equip[k]->m_current = GIU()->m_upgrades[k] <= 0 ? 3 : 0;
                } while (++k < 8);
                m_6b4->m_state = 0;
                break;
            } else {
                int e = id - 0x7000014;
                if (e >= 0 && e < 8) {
                    for (k = 0; e > k; k++) {
                        if (m_equip[k]->m_current == 1)
                            m_equip[k]->m_current = GIU()->m_upgrades[k] <= 0 ? 3 : 0;
                    }
                    for (k = e + 1; 8 > k; k++) {
                        if (m_equip[k]->m_current == 1)
                            m_equip[k]->m_current = GIU()->m_upgrades[k] <= 0 ? 3 : 0;
                    }
                    item = m_equip[e];
                } else {
                    if (id - 0x700001c == 0) {
                        m_6b4->m_state = 1;
                        float x, y;
                        m_6b0->GetAbsPos(&x, &y);
                        m_6b4->MoveTo(x - 2.0f, y + 2.0f, m_6b0->m_w + 4.0f, m_6b0->m_h + 4.0f, 0);
                    } else if (id - 0x7000009 == 0)
                        TORP()->m_368->m_state = 0;
                    break;
                }
            }
            if (item->m_current != 2)
                item->m_current = 1;
        }
        break;
    case 0xaaaa000e:
        int d = id - 0x700000a; int sel;
        switch (m_638) {
        case 0:
            if (d == 0) {
                m_c08 = p;
                m_c00->m_state = 1;
                m_bfc->m_state = 1;
                m_c04->m_state = 1;
                m_a78->m_state = 1;
                if (strstr(m_list->GetItem(p), "II")) {
                    if (m_list->GetItem(p)[2] == 'A')
                        m_63c = 0;
                    else
                        m_63c = 1;
                    SetCampaign(0, m_63c);
                }
                if (strstr(m_list->GetItem(p), "VII")) {
                    if (m_list->GetItem(p)[3] == 'B')
                        m_63c = 0;
                    // SH3B-33 (B, BoatInfoVariant): "C/41" / "C/42" at +3 of "VIIC/4x", as SwitchCampaign compares
                    // (the original compared the first four characters, "VIIC", so it showed the VIIC's data)
                    else if (STAB_FIX(BoatInfoVariant) ? strncmp(m_list->GetItem(p) + 3, "C/41", 4) == 0
                                                       : *(int*)m_list->GetItem(p) == '14/C')
                        m_63c = 2;
                    else if (STAB_FIX(BoatInfoVariant) ? strncmp(m_list->GetItem(p) + 3, "C/42", 4) == 0
                                                       : *(int*)m_list->GetItem(p) == '24/C')
                        m_63c = 3;
                    else
                        m_63c = 1;
                    SetCampaign(1, m_63c);
                }
                if (strstr(m_list->GetItem(p), "IX")) {
                    if (m_list->GetItem(p)[2] == 'B')
                        m_63c = 0;
                    else if (*(int*)(m_list->GetItem(p) + 2) == '04/C')
                        m_63c = 2;
                    else if (m_list->GetItem(p)[2] == 'C')
                        m_63c = 1;
                    else if (m_list->GetItem(p)[2] == 'D' && m_list->GetItem(p)[3] == '2')
                        m_63c = 3;
                    ShowCampaign(2, m_63c);
                }
                if (strstr(m_list->GetItem(p), "XXI")) {
                    m_63c = 0;
                    ShowCampaign(3, m_63c);
                }
                m_list2->m_state = 0;
                m_list2->Clear();
            }
            break;
        case 1:
            m_boatType = UCareer()->m_typeList[m_list->m_sel];
            m_list2->m_state = 0;
            m_list2->Clear();
            ShowBoatType(g_CampaignMode, g_subVersion, m_boatType);
            break;
        case 2: {
            sel = m_list->m_sel;
            MatchClassName(&sel);
            if (d == 0) {
                HideInfo()
                k = 0;
                do {
                    if (m_equip[k]->m_current != 3)
                        m_equip[k]->m_current = 0;
                } while (++k < 8);
                m_list2->Clear();
                int j;
                for (j = 0; j < m_678[sel].m_count; j++)
                    m_list2->AddItem(m_678[sel].GetAt(j)->m_name);
                m_list2->m_sel = -1;
                m_list2->m_state = 1;
                for (j = 0; j < m_678[sel].m_count; j++) {
                    CUboatEquip* e = m_678[sel].GetAt(j);
                    switch (sel) {
                    case 0:
                        if (e->m_type == GIU()->m_equip[1]) {
                            m_list2->SetSelection(j);
                            ShowGun(e->m_type);
                        }
                        break;
                    case 1:
                        if (e->m_type == GIU()->m_equip[4] || e->m_type == GIU()->m_equip[5]
                            || e->m_type == GIU()->m_equip[6]) {
                            m_list2->SetSelection(j);
                            ShowGun(e->m_type);
                        }
                        break;
                    case 2:
                        if (e->m_type == GIU()->m_equip[2] || e->m_type == GIU()->m_equip[3]) {
                            m_list2->SetSelection(j);
                            ShowGun(e->m_type);
                        }
                        break;
                    }
                }
                if (m_678[sel].m_count == 0 && m_list2->m_sel == -1) {
                    m_list2->AddItemID(0x1004);
                    m_list2->SetSelection(m_678[sel].m_count);
                }
                int slot = FindSelectedSlot();
                switch (sel) {
                case 0:
                    if (slot == 1)
                        SelectSlot(1);
                    else {
                        k = 1;
                        do {
                            if (m_slots[k]->m_current != 3)
                                m_slots[k]->m_current = 0;
                        } while (++k < 7);
                    }
                    break;
                case 1:
                    if (slot >= 2 && slot < 4) {
                        SelectSlot(4);
                        m_slots[5]->m_current = 2;
                        m_slots[6]->m_current = 2;
                    } else {
                        k = 1;
                        do {
                            if (m_slots[k]->m_current != 3)
                                m_slots[k]->m_current = 0;
                        } while (++k < 7);
                    }
                    break;
                case 2:
                    if (slot >= 4 && slot < 7) {
                        SelectSlot(2);
                        m_slots[3]->m_current = 2;
                    } else {
                        k = 1;
                        do {
                            if (m_slots[k]->m_current != 3)
                                m_slots[k]->m_current = 0;
                        } while (++k < 7);
                    }
                    break;
                }
                k = 1;
                do {
                    switch (sel) {
                    case 0:
                        SelectSlot(1);
                        break;
                    case 1:
                        SelectSlot(4);
                        m_slots[5]->m_current = 2;
                        m_slots[6]->m_current = 2;
                        break;
                    case 2:
                        SelectSlot(2);
                        m_slots[3]->m_current = 2;
                        break;
                    }
                } while (++k < 7);
            } else if (id - 0x700000c == 0) {
                int j = m_list2->m_sel;
                HideInfo()
                if (sel != -1 && j < m_678[sel].m_count) {
                    CUboatEquip* e = m_678[sel].GetAt(j);
                    if (e) {
                        ShowGun(e->m_type);
                        k = 1;
                        do {
                            int g = GIU()->m_equip[k];
                            if (g != -100) {
                                if (e->m_type >= 0 && e->m_type < 2 && g >= 0 && g < 2)
                                    SelectSlot(1);
                                else if (e->m_type >= 2 && e->m_type < 6 && g >= 2 && g < 6) {
                                    if (GIU()->m_boatType != 8) {
                                        SelectSlot(4);
                                        m_slots[5]->m_current = 2;
                                        m_slots[6]->m_current = 2;
                                    }
                                } else if (e->m_type >= 6 && e->m_type < 11 && g >= 6 && g < 11) {
                                    SelectSlot(2);
                                    m_slots[3]->m_current = 2;
                                }
                            }
                        } while (++k < 7);
                    }
                }
            }
            break;
        }
        case 3:
            m_list2->m_state = 0;
            m_list2->Clear();
            if (d == 0)
                { sel = m_list->m_sel; ShowTorpedo(m_items.GetAt(sel)->m_str); }
            break;
        case 4: {
            sel = m_list->m_sel;
            MatchUboatName(&sel);
            if (d == 0) {
                HideInfo()
                k = 1;
                do {
                    if (m_slots[k]->m_current != 3)
                        m_slots[k]->m_current = 0;
                } while (++k < 7);
                FillEquipGroup(sel);
            } else if (id - 0x700000c == 0) {
                int j = m_list2->m_sel;
                HideInfo()
                if (j == 0 && sel == 7 || j < m_bac[sel].m_count) {
                    ShowEquipCfg(g_CampaignMode, sel, j);
                    if (j != 2 || sel != 0) {
                        if (sel == 7)
                            j = 2;
                        CUboatEquip* e = m_bac[sel == 7 ? 0 : sel].GetAt(j);
                        if (e) {
                            m_c04->SetText(MenuString(e->m_type + 300));
                            char* fmt = g_MenuStrings.GetString(0x777);
                            STAB_DO(StabFmtCut(m_aac, sizeof(m_aac), fmt, "f", 0, (double)GIU()->m_equipCfg[sel == 7 ? 0 : sel].m_renown[e->m_type - GIU()->m_equipCfg[sel == 7 ? 0 : sel].m_nameIdx[0]])) STAB_ORIG(sprintf(m_aac, fmt, GIU()->m_equipCfg[sel == 7 ? 0 : sel].m_renown[e->m_type - GIU()->m_equipCfg[sel == 7 ? 0 : sel].m_nameIdx[0]]))   // UI-12
                            m_a78->SetText(m_aac);
                            m_a78->m_state = 1;
                        }
                    }
                }
            }
            break;
        }
        case 5: {
            sel = m_list->m_sel;
            MatchTypeName(&sel);
            m_bfc->m_state = 0;
            m_c04->m_state = 0;
            if (d == 0) {
                k = 1;
                do {
                    if (m_slots[k]->m_current != 3)
                        m_slots[k]->m_current = 0;
                } while (++k < 7);
                k = 0;
                do {
                    if (GIU()->m_upgrades[k] > 0)
                        m_equip[k]->m_current = 0;
                    else
                        m_equip[k]->m_current = 3;
                } while (++k < 8);
                m_list2->Clear();
                for (int j = 0; j < m_be4[sel].m_count; j++)
                    m_list2->AddItem(m_be4[sel].GetAt(j)->m_name);
                m_list2->SetSelection(sel == 2 && GIU()->m_1d9eb8[2] >= m_be4[2].m_count ? -1 : GIU()->m_1d9eb8[2]);
                if (GIU()->m_1d9eb8[sel] < 0)
                    m_list2->m_sel = -1;
                else if (sel < 2 && STAB_FIX(FixCoatingDisplay)) {   // A3-G1-41 (B, FixCoatingDisplay): the row of the installed coating (m_1d9eb8[sel] is its type id; the row came from the emblem index)
                    for (int j41 = 0; j41 < m_be4[sel].m_count; j41++)
                        if (m_be4[sel].GetAt(j41)->m_type == GIU()->m_1d9eb8[sel]) {
                            m_list2->SetSelection(j41);
                            break;
                        }
                }
                m_list2->m_state = 1;
                if (m_list2->m_sel < 0 && sel != 2) {
                    m_list2->AddItemID(0x1004);
                    m_list2->SetSelection(m_be4[sel].m_count);
                    MenuItem* t = m_bfc; t->SetText(g_MenuStrings.GetString(sel + 0x514));
                    m_bfc->m_state = 1;
                } else
                    ShowEquipInfo(sel, m_list2->m_sel);
            } else if (id - 0x700000c == 0) {
                int j = m_list2->m_sel;
                HideInfo()
                if (j < m_be4[sel].m_count)
                    ShowEquipInfo(sel, j);
            }
            break;
        }
        }
        break;
    }
    return MenuGroup::Message(msg, id, p);
}
