#include "StdAfx.h"  // PageNetResults.cpp -- the "Page net results" menu page (id 0x2d000000): the units sunk by
// the players of a multiplayer mission, sortable by column.
// TU name reconstructed; code 0x48d5d0-0x48f00f, .rdata 0x526270-0x5263a3 (page vtables
// 0x526270/0x52628c/0x526298, row format 0x526318, "NONE", model vtable 0x526374),
// .bss 0x554084 (TListModel<CResultEntry*>::s_sorting).  Part of sh3.exe.
#include "PagesM_ext.h"
#include "PageNetResults.h"
#include "../../Stability/Stability.h"
typedef char size_check_CPageNetResults[sizeof(CPageNetResults) == 0x10c ? 1 : -1];

// A row of the results: one sunk unit.
struct CResultEntry {
    char m_name[0x40];          // +0x00  the player's submarine
    int m_player;               // +0x40  player id (0..31)
    float m_renown;             // +0x44  UnitRenown of the record
    CSunkUnitM* m_unit;         // +0x48  the mission state's record (name, class, count, side, date)
};

// The units sunk by every player of the mission (copied from the mission state by Fill).
class CNetResultsModel : public TListModel<CResultEntry*> {
public:
    CNetResultsModel()
    {
        m_34 = 0;
        m_38 = 0;
        m_sourceVersion = 0;
    }
    virtual int GetKey(int i) { return i; }
    virtual int GetCount() { return m_entries.size(); }
    virtual CResultEntry* GetItem(int i);           // out of line (sh3.exe emits it among the STL instances)
    virtual bool Compare(CResultEntry* a, CResultEntry* b, int col);
    virtual void FormatRow(CResultEntry* e, std::string& text);
    virtual int GetSourceVersion() { return m_sourceVersion; }

    void Fill();                                    // 0x48e3b0

    std::vector<CResultEntry> m_entries; SH3_STL_PAD    // +0x24
    int m_34;                   // +0x34  (only cleared)
    int m_38;                   // +0x38  (only cleared)
    int m_sourceVersion;        // +0x3c  bumped by Fill
};

// The renown a sunk unit is worth: the renown of its platform class (SimData m_fRenown) times
// the career's factor for the unit's side (CCareer::m_sideRenown); the record's count does not
// enter it.
inline float UnitRenown(CSunkUnitM* u)
{
    CPlatform* p = CSimData::ms_pstSimData->m_platforms.FindPlatform(u->m_class, (EUnitType)u->m_type);
    if (p)
        return CareerM()->m_sideRenown[u->m_1c] * p->m_fRenown;
    return 0.0f;
}

// FUNCTION: SH3 0x0048d5d0
CPageNetResults::CPageNetResults(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x2d000000)
{
    m_escPage = 0x50000000;
    m_closeOnFadeOut = true;
    m_model = 0;
}

// FUNCTION: SH3 0x0048d620 std::vector<CResultEntry>::size
// FUNCTION: SH3 0x0048d640 TListModel<CResultEntry*>::SortPred
// FUNCTION: SH3 0x0048d660 std::fill<CResultEntry*, CResultEntry>
// FUNCTION: SH3 0x0048d690 TListModel<T>::Row::operator=

// Sides 1 and 2 are enemies.
// FUNCTION: SH3 0x0048d6c0
bool IsEnemySide(int a, int b)
{
    if ((a == 2 && b == 1) || (a == 1 && b == 2))
        return true;
    return false; (void)&MenuStr;   // FITTED (no code): defers IsEnemySide past the TU-end leaves (TU_MAP "Network pages", fourth pass)
}

// The side column, relative to the local player's side `own`: string 0x109a for side 0, 0x109b
// the same side, 0x109c the enemy side (1 against 2), 0x109d any other.
// FUNCTION: SH3 0x0048d6f0
char* GetSideText(CSideInfoM* own, int side)
{
    char* text = MenuStr(0x109d);
    if (!side)
        return MenuStr(0x109a);
    int s = own->m_side;
    if ((s == 2 && side == 1) || (s == 1 && side == 2))
        return MenuStr(0x109c);
    if (s == side)
        return MenuStr(0x109b);
    return text;
}

// Sort columns: 0 player, 1 boat, 2 unit name, 3 unit class (ascending), 4 count, 5 renown
// (descending), 7 date and time (oldest first); column 6 (side) does not sort.
// FUNCTION: SH3 0x0048d760 (column 0 compared after the switch: Pages TU_MAP "Network pages", fourth pass)
bool CNetResultsModel::Compare(CResultEntry* a, CResultEntry* b, int col)
{
    INetState* state = NetStateM(); STAB_RETV(!state, false)   // GB-05
    CNetPlayerInfo* pa = state->FindPlayer(a->m_player, 1);
    CNetPlayerInfo* pb = state->FindPlayer(b->m_player, 1); STAB_RETV((col == 0 || col == 1) && (!pa || !pb), !pa && pb)   // GB-05: a missing player sorts first
    switch (col) {
    case 0: break;              // compared after the switch
    case 1:
        return strcmp(pa->m_10, pb->m_10) < 0;
    case 2:
        return strcmp(a->m_unit->m_name, b->m_unit->m_name) < 0;
    case 3:
        return strcmp(a->m_unit->m_class, b->m_unit->m_class) < 0;
    case 4:
        return a->m_unit->m_count > b->m_unit->m_count;
    case 5:
        return a->m_renown > b->m_renown;
    case 7:
        return a->m_unit->m_date < b->m_unit->m_date
            || (a->m_unit->m_date == b->m_unit->m_date && a->m_unit->m_time < b->m_unit->m_time);
    default: return false;
    }
    return strcmp(pa->m_name, pb->m_name) < 0;
}

// One row: player, boat, unit name, class display name, count, renown, side, date/time.
// FUNCTION: SH3 0x0048d980
void CNetResultsModel::FormatRow(CResultEntry* e, std::string& text)
{
    char buf[0x400];
    INetState* state = NetStateM();
    float renown;
    CSunkUnitM* u = e->m_unit; STAB_DO(CNetPlayerInfo* pl = state ? state->FindPlayer(e->m_player, 1) : 0; if (!pl) { text = "?"; return; })   // GB-05: player not in the roster
    CPlatform* p = CSimData::ms_pstSimData->m_platforms.FindPlatform(u->m_class, (EUnitType)u->m_type);
    if (p)
        renown = CareerM()->m_sideRenown[u->m_1c] * p->m_fRenown;
    else
        renown = 0;
    sprintf(buf, " `C0xffffffff`%s `T120`%s `T215`%s `T363`%s `T495`%d `T580`%.1f `T650`%s `T780`%s ",
            state->FindPlayer(e->m_player, 1)->m_name, state->FindPlayer(e->m_player, 1)->m_10,
            e->m_unit->m_name, GetDisplayName(e->m_unit->m_class, (EUnitType)e->m_unit->m_type),
            e->m_unit->m_count, renown, GetSideText(MissionStateM()->m_88, e->m_unit->m_1c),
            FormatDateTime(e->m_unit->m_date, e->m_unit->m_time));
    text = buf;
}

// FUNCTION: SH3 0x0048dae0 std::copy_backward<CResultEntry*>
// FUNCTION: SH3 0x0048db10 std::_Push_heap<Row*, int, Row, pred>
// FUNCTION: SH3 0x0048dbb0 std::_Rotate<Row*, int, Row>
// FUNCTION: SH3 0x0048dd20 std::allocator<CResultEntry>::construct
// FUNCTION: SH3 0x0048dd40 std::_Uninit_copy<CResultEntry*>
// FUNCTION: SH3 0x0048ddb0 std::_Uninit_fill_n<CResultEntry*>
// FUNCTION: SH3 0x0048de20
CResultEntry* CNetResultsModel::GetItem(int i)
{
    if (i < m_entries.size()) return &m_entries[i];
    return 0;
}
// FUNCTION: SH3 0x0048de60 std::vector<CResultEntry>::_Ucopy
// FUNCTION: SH3 0x0048de80 std::vector<CResultEntry>::_Ufill
// FUNCTION: SH3 0x0048deb0 std::vector<CResultEntry>::_Insert_n
// FUNCTION: SH3 0x0048e160 std::vector<CResultEntry>::insert
// FUNCTION: SH3 0x0048e1d0 std::_Sort<Row*, int, pred>
// FUNCTION: SH3 0x0048e320 std::vector<CResultEntry>::push_back

// Rebuilds the rows from the mission state: every sunk-unit record of every active player slot.
// The boat name comes from the player's unit if it exists, else from the slot's
// [PLAYER_SUBMARINE] UnitName ("NONE" if missing).
// FUNCTION: SH3 0x0048e3b0
void CNetResultsModel::Fill()
{
    m_sourceVersion++;
    m_entries.clear(); STAB_DO(m_rows.clear())   // GB-06: the rows point into m_entries; Rebuild refills them
    for (int i = 0; i < 32; i++) {
        CMissionStateM* ms = MissionStateM();
        if (!ms->m_slots[i].m_active)
            continue;
        for (CSunkUnitM* u = ms->m_sunk[i].m_head; u; u = u->m_next) {
            CResultEntry e;
            e.m_player = i;
            e.m_unit = u;
            e.m_renown = UnitRenown(u);
            if (MissionStateM()->m_1b8[i])
                strcpy(e.m_name, MissionStateM()->m_1b8[i]->m_name);
            else
                MissionStateM()->m_slots[i].m_cfg.GetString("PLAYER_SUBMARINE", "UnitName", "NONE", e.m_name, 0x40);
            m_entries.push_back(e);
        }
    }
}

// FUNCTION: SH3 0x0048e530 TListModel<CResultEntry*>::Sort

// Column headers sort; 0x2d000002 switches to the classament, 0x2d00001c back.
// FUNCTION: SH3 0x0048e590
int CPageNetResults::Message(int msg, unsigned int a, unsigned int b)
{
    if (msg == BUTTON_RELEASED) {
        STAB_DO(if (!m_model && a != 0x2d00001c && a != 0x2d000002) return MenuGroup::Message(msg, a, b)) switch (a) {   // GB-15: no list box, no model
        case 0x2d000006:
            m_model->Sort(0);
            break;
        case 0x2d000007:
            m_model->Sort(1);
            break;
        case 0x2d000008:
            m_model->Sort(2);
            break;
        case 0x2d000001:
            m_model->Sort(3);
            break;
        case 0x2d000009:
            m_model->Sort(4);
            break;
        case 0x2d00000a:
            m_model->Sort(5);
            break;
        case 0x2d00000c:
            m_model->Sort(7);
            break;
        case 0x2d00001c:
            Open(m_escPage, 0);
            break;
        case 0x2d000002:
            Open(0x2e000000, 0);
            break;
        }
    }
    return MenuGroup::Message(msg, a, b);
}

// Page opened: rebuilds the rows, sorted by time.
// FUNCTION: SH3 0x0048e720
void CPageNetResults::ResetAlpha()
{
    if (m_model) {
        m_model->Fill();
        m_model->Sort(7);
    }
    MenuPage::ResetAlpha();
    Show(true, 0.001f, true);
}

// Folded with CPageNetClassament::Refresh (annotated there, 0x48f060).
void CPageNetResults::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.001f, true);
}

// FUNCTION: SH3 0x0048e7b0 TListModel<T>::UpdateSelection
// FUNCTION: SH3 0x0048e810 TListModel<CResultEntry*>::Rebuild
// FUNCTION: SH3 0x0048e8d0 std::vector<Row>::push_back
// FUNCTION: SH3 0x0048e960 std::_Uninit_fill_n<Row*>
// FUNCTION: SH3 0x0048e9f0 std::vector<Row>::insert
// FUNCTION: SH3 0x0048ea60 std::vector<Row>::_Insert_n
// FUNCTION: SH3 0x0048ee10 std::_Uninit_copy<Row*>
// FUNCTION: SH3 0x0048eeb0 CNetResultsModel::GetKey
// FUNCTION: SH3 0x0048eec0 CNetResultsModel::GetSourceVersion
// FUNCTION: SH3 0x0048eed0 CNetResultsModel::GetCount

// FUNCTION: SH3 0x0048eef0
void CPageNetResults::SaveScrollOrigin()
{
    MenuListBox* list = (MenuListBox*)FindByID(0x2d000040, 0, 0);
    if (list) {
        m_model = new CNetResultsModel;
        new CListModelCtl(list, m_model);
    }
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x0048ef80
CPageNetResults::~CPageNetResults()
{
    delete m_model;
}

// FUNCTION: SH3 0x0048eff0 CPageNetResults::`scalar deleting destructor'

// ICF-folded into 0x486a30 (annotated in PageNetLogin.cpp; vftable slot 9).
void CPageNetResults::Action(float dt)
{
    MenuPage::Action(dt);
}
