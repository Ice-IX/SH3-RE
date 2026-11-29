#include "StdAfx.h"  // PageNetClassament.cpp -- the "Page net classament" menu page (id 0x2e000000): the totals
// of every player of a multiplayer mission (units sunk, renown), sortable by column.
// TU name reconstructed; code 0x48f010-0x49081f, .rdata 0x5263a4-0x5264af (page vtables
// 0x5263a4/0x5263c0/0x5263c8, row format 0x526448, model vtable 0x526480),
// .bss 0x554088 (TListModel<CClassEntry*>::s_sorting), 0x55408c (g_pRadioReports).
#include "PagesM_ext.h"
#include "PageNetClassament.h"
#include "../../Stability/Stability.h"
typedef char size_check_CPageNetClassament[sizeof(CPageNetClassament) == 0x10c ? 1 : -1];

// A row of the classament: the totals of one player.
struct CClassEntry {
    int m_player;               // +0x00  player id in the session (0..31)
    int m_4;                    // +0x04  units of types 100..104 sunk (merchant types, per game/gameinfo.cpp)
    int m_8;                    // +0x08  units of types 0..13 sunk (warship types)
    float m_renown;             // +0x0c  renown of all units sunk (UnitRenown)
};

// The players of the session with their totals (built from the mission state by Fill).
class CNetClassModel : public TListModel<CClassEntry*> {
public:
    CNetClassModel() { m_sourceVersion = 0; }
    virtual int GetKey(int i) { return i; }
    virtual int GetCount() { return m_entries.size(); }
    virtual CClassEntry* GetItem(int i);            // out of line (sh3.exe emits it among the STL instances)
    virtual bool Compare(CClassEntry* a, CClassEntry* b, int col);
    virtual void FormatRow(CClassEntry* e, std::string& text);
    virtual int GetSourceVersion() { return m_sourceVersion; }

    void Fill();                                    // 0x48fbb0

    std::vector<CClassEntry> m_entries; SH3_STL_PAD     // +0x24
    int m_sourceVersion;        // +0x34
};

// The renown a sunk unit is worth (same helper as PageNetResults.cpp): the unit class's renown
// value (its platform's m_fRenown) times the career's renown factor for the unit's side.
inline float UnitRenown(CSunkUnitM* u)
{
    CPlatform* p = CSimData::ms_pstSimData->m_platforms.FindPlatform(u->m_class, (EUnitType)u->m_type);
    if (p)
        return CareerM()->m_sideRenown[u->m_1c] * p->m_fRenown;
    return 0.0f;
}

// FUNCTION: SH3 0x0048f010
CPageNetClassament::CPageNetClassament(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x2e000000)
{
    m_escPage = 0x50000000;
    m_closeOnFadeOut = true;
    m_model = 0;
}

// Also CPageNetResults::Refresh, CPageCareerHist::Refresh, CPageNetSessionSettings::Refresh,
// CPageTransfer::Refresh and CPageAcademy::Refresh (ICF).
// FUNCTION: SH3 0x0048f060
void CPageNetClassament::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.001f, true);
}

// FUNCTION: SH3 0x0048f080 TListModel<CClassEntry*>::SortPred
// FUNCTION: SH3 0x0048f0a0 std::fill<CClassEntry*, CClassEntry>
// FUNCTION: SH3 0x0048f0e0 std::copy_backward<CClassEntry*>

// Sort columns: 0 player name, 1 boat (CNetPlayerInfo::m_10), ascending; 2 merchants, 3 warships,
// 4 renown, descending.
// FUNCTION: SH3 0x0048f120 (column 0 compared after the switch: Pages TU_MAP "Network pages", fourth pass)
bool CNetClassModel::Compare(CClassEntry* a, CClassEntry* b, int col)
{
    INetState* state = NetStateM(); STAB_RETV(!state, false)   // GB-05
    CNetPlayerInfo* pa = state->FindPlayer(a->m_player, 1);
    CNetPlayerInfo* pb = state->FindPlayer(b->m_player, 1);
    if (!pa || !pb)
        return false;
    switch (col) {
    case 0: break;              // compared after the switch
    case 1:
        return strcmp(pa->m_10, pb->m_10) < 0;
    case 2:
        return a->m_4 > b->m_4;
    case 3:
        return a->m_8 > b->m_8;
    case 4:
        return a->m_renown > b->m_renown;
    default: return false;
    }
    return strcmp(pa->m_name, pb->m_name) < 0;
}

// One row: player, boat, merchants, warships (string 0xc00 for none), renown with one decimal.
// FUNCTION: SH3 0x0048f2b0
void CNetClassModel::FormatRow(CClassEntry* e, std::string& text)
{
    char str4[0x40];
    char str8[0x40];
    char buf[0x400];
    INetState* state = NetStateM(); STAB_DO(if (!state || !state->FindPlayer(e->m_player, 1)) { text = "?"; return; })   // GB-05: player not in the roster
    if (!e->m_4)
        strcpy(str4, g_MenuStrings.GetString(0xc00));
    else
        sprintf(str4, "%d", e->m_4);
    if (!e->m_8)
        strcpy(str8, g_MenuStrings.GetString(0xc00));
    else
        sprintf(str8, "%d", e->m_8);
    sprintf(buf, " `C0xffffffff`%s `T220`%s `T320`%s `T470`%s `T620`%.1f",
            state->FindPlayer(e->m_player, 1)->m_name, state->FindPlayer(e->m_player, 1)->m_10,
            str4, str8, e->m_renown);
    text = buf;
}

// FUNCTION: SH3 0x0048f3e0 std::allocator<CClassEntry>::construct
// FUNCTION: SH3 0x0048f410 std::_Uninit_copy<CClassEntry*>
// FUNCTION: SH3 0x0048f480 std::_Median<Row*, pred>
// FUNCTION: SH3 0x0048f530 std::_Adjust_heap<Row*, int, Row, pred>
// FUNCTION: SH3 0x0048f610 std::_Uninit_fill_n<CClassEntry*>
// FUNCTION: SH3 0x0048f680 std::_Make_heap<Row*, int, Row, pred>
// FUNCTION: SH3 0x0048f6f0
CClassEntry* CNetClassModel::GetItem(int i)
{
    if (i < m_entries.size()) return &m_entries[i];
    return 0;
}
// FUNCTION: SH3 0x0048f720 std::vector<CClassEntry>::_Ucopy
// FUNCTION: SH3 0x0048f740 std::vector<CClassEntry>::_Ufill
// FUNCTION: SH3 0x0048f770 std::vector<CClassEntry>::_Insert_n
// FUNCTION: SH3 0x0048f9e0 std::_Destroy_range<Row>
// FUNCTION: SH3 0x0048fa10 std::_Sort<Row*, int, pred>
// FUNCTION: SH3 0x0048fb60 std::vector<Row>::_Tidy

// Rebuilds the totals: for every player id 0..31 present in the session, sums the units in that
// player's list of sunk units of the mission state.
// FUNCTION: SH3 0x0048fbb0
void CNetClassModel::Fill()
{
    m_sourceVersion++;
    m_entries.clear(); STAB_DO(m_rows.clear())   // GB-06: the rows point into m_entries; Rebuild refills them
    INetState* state = NetStateM(); STAB_RET(!state)   // GB-14 class: no session state
    for (int i = 0; i < 32; i++) {
        if (!state->FindPlayer(i, 1))
            continue;
        CClassEntry e;
        e.m_4 = 0;
        e.m_8 = 0;
        e.m_renown = 0;
        e.m_player = i;
        for (CSunkUnitM* u = MissionStateM()->m_sunk[i].m_head; u; u = u->m_next) {
            e.m_renown += UnitRenown(u);
            if (u->m_type >= 0 && u->m_type <= 13)
                e.m_8 += u->m_count;
            else if (u->m_type >= 100 && u->m_type <= 104)
                e.m_4 += u->m_count;
        }
        m_entries.push_back(e);
    }
}

// FUNCTION: SH3 0x0048fd80 TListModel<CClassEntry*>::Sort

// The column headers sort; 0x2e000009 switches to the per-unit results (Page net results).
// FUNCTION: SH3 0x0048fde0
int CPageNetClassament::Message(int msg, unsigned int a, unsigned int b)
{
    if (msg == BUTTON_RELEASED) {
        STAB_DO(if (!m_model && a != 0x2e000009 && a != 0x2e00001c) return MenuGroup::Message(msg, a, b)) switch (a) {   // GB-15: no list box, no model
        case 0x2e000006:
            m_model->Sort(0);
            break;
        case 0x2e000007:
            m_model->Sort(1);
            break;
        case 0x2e000008:
            m_model->Sort(2);
            break;
        case 0x2e000001:
            m_model->Sort(3);
            break;
        case 0x2e000002:
            m_model->Sort(4);
            break;
        case 0x2e000009:
            Open(0x2d000000, 0);
            break;
        case 0x2e00001c:
            Open(m_escPage, 0);
            break;
        }
    }
    return MenuGroup::Message(msg, a, b);
}

// Page opened: recomputes the totals and sorts by renown.
// FUNCTION: SH3 0x0048ff30
void CPageNetClassament::ResetAlpha()
{
    if (m_model) {
        m_model->Fill();
        m_model->Sort(4);
    }
    MenuPage::ResetAlpha();
    Show(true, 0.001f, true);
}

// FUNCTION: SH3 0x0048ffc0 TListModel<T>::SetSelection
// FUNCTION: SH3 0x00490020 TListModel<CClassEntry*>::Rebuild
// FUNCTION: SH3 0x004900e0 std::vector<Row>::push_back
// FUNCTION: SH3 0x00490170 std::_Uninit_fill_n<Row*>
// FUNCTION: SH3 0x00490200 std::vector<Row>::insert
// FUNCTION: SH3 0x00490270 std::vector<Row>::_Insert_n
// FUNCTION: SH3 0x00490620 std::_Uninit_copy<Row*>
// FUNCTION: SH3 0x004906c0 CNetClassModel::GetSourceVersion
// FUNCTION: SH3 0x004906d0 CNetClassModel::GetCount

// FUNCTION: SH3 0x004906f0
void CPageNetClassament::SaveScrollOrigin()
{
    MenuListBox* list = (MenuListBox*)FindByID(0x2e000040, 0, 0);
    if (list) {
        m_model = new CNetClassModel;
        new CListModelCtl(list, m_model);
    }
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x00490780
CPageNetClassament::~CPageNetClassament()
{
    delete m_model;
}

// FUNCTION: SH3 0x004907f0 CPageNetClassament::`scalar deleting destructor'

// (0x490810 CRadioReports::CRadioReports and g_pRadioReports 0x55408c: Menu/RadioReports.cpp)

// ICF-folded into 0x486a30 (annotated in PageNetLogin.cpp; vftable slot 9).
void CPageNetClassament::Action(float dt)
{
    MenuPage::Action(dt);
}
