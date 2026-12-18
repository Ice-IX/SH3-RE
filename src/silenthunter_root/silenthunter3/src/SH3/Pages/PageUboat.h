// PageUboat.h -- the "Page uboat" menu page (id 0x07000000, 0x456eb0-0x462340): the
// U-boat equipment screen (slots, torpedo loading, deck gun, flak).  Names reconstructed.
// Part of sh3.exe; the code is in PageUboat.cpp.
#pragma once
#include "menucontrols.h"         // ../Menubase/ via /I

// The list entries of the page (sAutoList nodes; vtables 0x522044/0x522058/0x52206c, their
// inline members are the first functions of the TU, 0x456eb0-0x457024).  GetClassID is the
// shared `return -1` (ICF 0x4b7940), IsKindOf the folded 0x456ee0.
// CUboatItem: one line of the torpedo stock (torpedo type, number available).
// CUboatName: a boat name candidate (PickBoatName).
// CUboatEquip: a gun, equipment item or emblem offered in a list (display name, type id).
struct CUboatItem : sAutoList {                     // vtable 0x522044, 0x14 bytes
    CUboatItem(int str, int count, sAutoList** list) : sAutoList(list)
    {
        m_str = str;
        m_count = count;
    }
    virtual ~CUboatItem() {}
    virtual unsigned int GetClassID() { return 0xffffffff; }
    virtual bool IsKindOf(unsigned int id) { return id == 0xffffffff || sVirtual::IsKindOf(id); }
    int m_str;                      // +0x0c  string index (- 0x3d4)  = torpedo type
    int m_count;                    // +0x10  torpedoes of that type in stock
};
struct CUboatName : sAutoList {                     // vtable 0x522058, 0x18 bytes
    CUboatName(const char* name, sAutoList** list) : sAutoList(list) { strcpy(m_name, name); }
    virtual ~CUboatName() {}
    virtual unsigned int GetClassID() { return 0xffffffff; }
    virtual bool IsKindOf(unsigned int id) { return id == 0xffffffff || sVirtual::IsKindOf(id); }
    char m_name[0xc];               // +0x0c
};
struct CUboatEquip : sAutoList {                    // vtable 0x52206c, 0x58 bytes
    CUboatEquip(const char* name, int type, sAutoList** list) : sAutoList(list)
    {
        strcpy(m_name, name);
        m_type = type;
    }
    virtual ~CUboatEquip() {}
    virtual unsigned int GetClassID() { return 0xffffffff; }
    virtual bool IsKindOf(unsigned int id) { return id == 0xffffffff || sVirtual::IsKindOf(id); }
    char m_name[0x48];              // +0x0c
    int m_type;                     // +0x54
};

// A counted list of sAutoList nodes (0x456f10 Set, 0x456f80 Clear, 0x456fb0 Remove).
template <class T> struct TNodeList {
    int m_count;
    T* m_head;
    TNodeList() { m_head = NULL; m_count = 0; }
    ~TNodeList() { while (m_head) delete m_head; }
    T* SetCount(int i, int count)
    {
        if (i >= m_count || !m_count)
            return NULL;
        int k = 0;
        T* n = m_head;
        while (k < i && n) {
            n = (T*)n->next;
            k++;
        }
        if (k != i)
            return NULL;
        n->m_count = count;
        return n;
    }
    void Clear()
    {
        while (m_head)
            delete m_head;
        m_count = 0;
    }
    void Add(T* e)             // appends e (0x4b7950 GetListTail; FillGunLists 0x45ccc0 inlines it)
    {
        e->Link(GetListTail((sAutoList**)&m_head));
        m_count++;
    }
    void Remove(int i)
    {
        if (i >= m_count || !m_count)
            return;
        T* n = m_head;
        int k = 0;
        while (k < i && n) {
            n = (T*)n->next;
            k++;
        }
        if (k != i)
            return;
        delete n;
        m_count--;
    }
    T* GetAt(int i);            // out of line: 0x471420 (ICF-folded with CReplayList::Get)
    T* Get(int i)
    {
        if (i >= m_count || !m_count)
            return NULL;
        T* n = m_head;
        int k = 0;
        while (k < i && n) {
            n = (T*)n->next;
            k++;
        }
        if (k != i)
            return NULL;
        return n;
    }
};

// Out of line and not `inline' (sh3.exe folds the copies of the TUs that call it into 0x471420).
template <class T> T* TNodeList<T>::GetAt(int i)
{
    if (i < m_count && m_count) {
        int j = 0;
        sAutoList* p = m_head;
        while (j < i && p) {
            p = p->next;
            j++;
        }
        return j == i ? (T*)p : NULL;
    }
    return NULL;
}

class CPageUboat : public MenuPage {
public:
    CPageUboat(MenuItem* parent, const char* name);
    virtual ~CPageUboat();
    virtual void Draw(void* cam);
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    void DrawSlots(void* cam);
    void ShowTorpedo(int type);
    int FindSelectedSlot();                         // 0x457420
    void SelectSlot(int i);                         // 0x457460
    void SelectEquip(int i);                        // 0x4574f0
    void ClearLists();                              // 0x4575d0
    void SetEquip(int i, CUboatEquip* e);           // 0x457e50
    void UpdateEquip(int i);                        // 0x457840
    void ShowGroup(int i);                          // 0x457eb0
    void PressTab(int i);                           // 0x457f10
    void GetStartInfo(int* campaign, int* version, int* year, int* month);   // 0x457f90
    int FindRoomCfg();                              // 0x458280
    void UpdateBoatType(bool reset);                // 0x4582c0
    void LoadEquipCfg();                            // 0x459b90
    void PlaceTorpedoPage();                        // 0x459a20
    void LoadState();                               // 0x457610
    int FindUboatName(int i);                       // 0x45a2a0
    void MatchUboatName(int* i);                    // 0x45aab0
    void MatchTypeName(int* i);                     // 0x45ab60
    void UpdateGun(int i);                          // 0x458ec0
    void ResetGuns();                               // 0x45d7c0
    void FillItemList();                            // 0x45c9b0
    void FillBoatList();                            // 0x458090
    void FillTypeList();                            // 0x458370
    void FindCrewValue(int* a, int* b, int value);  // 0x458570
    void ResetEquipDefaults();                      // 0x458670
    void ShowEmblem(int type);                      // 0x459740
    void LoadGunPicture(int i);                     // 0x459410
    void LoadEquipPictures(int campaign);           // 0x45d8b0
    virtual void ResetAlpha();                      // 0x45db10
    void FillGunList(int g, int i);                 // 0x45de30
    void SelectBoat(int campaign, int version, bool keep);  // 0x45f760
    void SetCampaign(int campaign, int version);    // 0x45b780
    void ShowGun(int type);                         // 0x45c630
    void SetupBoat(int type, int campaign, int version, bool keep);  // 0x45e6a0
    void MatchClassName(int* i);                    // 0x45a960
    virtual void Action(float dt);                  // 0x45dc90
    void FillTorpedoStock();                        // 0x45ca80
    void InitBoat();                                // 0x45f1f0
    void InitBoatLoaded();                          // A3-G1-38: InitBoat behind a LoadCareer (no original)
    void ResetCrewSlots();                          // 0x4587a0
    void ShowEquipInfo(int group, int i);           // 0x45a5a0
    void InstallGun();                              // 0x45ac10
    void InstallEquip();                            // 0x45afb0
    void ShowBoatType(int campaign, int version, int type);  // 0x45b9d0
    void UpdateEquipButton(int value, int i);       // 0x4598b0
    void ScanEmblems();                             // 0x45a320
    void LoadTorpedo();                             // 0x45b2c0
    void PickBoatName();                            // 0x45c7f0
    void BuyBoat();                                 // 0x45f410
    void FillEquipList();                           // 0x45d4e0
    void ShowEquipCfg(int campaign, int g, int k);  // 0x45bc70
    void FillEquipGroup(int g);                     // 0x45df60
    void BuyEquip();                                // 0x45e380
    void FillGunLists();                            // 0x45ccc0
    void FillEquipLists();                          // 0x45d0a0
    void SwitchCampaign(int line);                  // 0x45f880
    virtual intptr_t Message(int msg, uintptr_t id, uintptr_t p);  // 0x4602e0
    void ShowCampaign(int campaign, int version);   // inline copy of SetCampaign

    // Tabs: 0 boat class, 1 conning tower type, 2 guns, 3 torpedoes, 4 equipment, 5 coatings
    // and emblem (see the Message comment in PageUboat.cpp).
    // Slot / equipment button bitmap frames (m_current): 0 normal, 1 hover, 2 selected, 3 empty
    // or not installed.
    MenuItem* m_pCloseButton;               // +0x108  0x07000106 the close button of the enlarged torpedo page (tab 3)
    MenuRadio* m_tabs[6];                   // +0x10c  0x07000002..
    char _pad_124[0x224 - 0x124];
    char m_itemLines[0x10][0x32];           // +0x224
    char _pad_544[0x60c - 0x544];
    MenuStatBmpArray* m_pCampaignPic;       // +0x60c  0x07000001 the campaign picture
    MenuItem* m_pTorpBack;                  // +0x610  0x07000009 backdrop shown behind the torpedo page in tab 3
    MenuItem* m_groups[6];                  // +0x614  0x07010000..0x07060000
    MenuListBox* m_list;                    // +0x62c  0x0700000a
    MenuListBox* m_list2;                   // +0x630  0x0700000c
    MenuPage* m_torpPage;                   // +0x634  the torpedo page 0x40000000
    int m_curTab;                           // +0x638  the open tab (0..5)
    int m_boatVersion;                      // +0x63c  boat version picked in the class list
    int m_boatType;                         // +0x640  tower type picked in tab 1
    MenuButton* m_pBuyButton;               // +0x644  0x0700000b  the buy / install button
    TNodeList<CUboatItem> m_items;          // +0x648  torpedo stock of the base
    TNodeList<CUboatName> m_names;          // +0x650  boat name candidates
    bool m_bNothingBought;                  // +0x658  no boat / tower bought since setup
    MenuStatBmpArray* m_slots[7];           // +0x65c  0x0700000d..  [0] tower, [1..6] gun mounts
    TNodeList<CUboatEquip> m_gunOffers[3];  // +0x678  guns offered per gun class
    MenuStatBmpArray* m_equip[8];           // +0x690  0x07000014.., [7] 0x0700001b  equipment buttons
    MenuItem* m_backButton;                 // +0x6b0  0x0700001c
    MenuItem* m_backHighlight;              // +0x6b4  0x0700001d
    MenuItem* m_pCareerText;                // +0x6b8  0x07000119 the career panel text (Action)
    char m_szCareerText[0x200];             // +0x6bc  its text
    float m_pctA[8][5];                     // +0x8bc  equip_%d.cfg "Pct%d"
    float m_pctB[8][5];                     // +0x95c
    char m_szBoatTitle[0x64];               // +0x9fc  text of m_pBoatTitle
    char m_szClassTitle[0x14];              // +0xa60  boat class title ("Type" + class), set into m_pInfoTitle
    MenuItem* m_pBoatTitle;                 // +0xa74  0x07000026 the boat title (Action)
    MenuItem* m_priceText;                  // +0xa78  0x07000030
    MenuControl* m_pEmblem;                 // +0xa7c  0x07000024 the emblem
    MenuItem* m_pctMarkers[8];              // +0xa80  0x07000027..
    MenuItem* m_pRadarPic;                  // +0xaa0  0x07000040 installed radar picture (UpdateEquip 4, [RadarAntenna])
    MenuItem* m_pRwrPic;                    // +0xaa4  0x07000041 installed radar warning receiver picture (UpdateEquip 5)
    MenuItem* m_pSnorkelPic;                // +0xaa8  0x07000042 installed snorkel picture (UpdateEquip 7, [Snorkel])
    char m_priceStr[0x100];                 // +0xaac  text of m_priceText
    // m_equipOffers: equipment offered per equipment group.  The code indexes it 0..7; sh3.exe declared
    // 7 entries, so its m_equipOffers[7] was the same memory as m_coatingOffers[0].  SH3B-35: 8 entries, every later
    // member moves by 8 bytes (offsets below are sh3.exe's; add 8 from m_coatingOffers on).
    TNodeList<CUboatEquip> m_equipOffers[8]; // +0xbac
    TNodeList<CUboatEquip> m_coatingOffers[3]; // +0xbe4 (sh3.exe)  tab 5: two coating groups, [2] emblems
    MenuItem* m_pInfoTitle;                 // +0xbfc  0x0700001f title of the info box (type / class name)
    MenuControl* m_pGunPicture;             // +0xc00  0x0700001e the gun picture
    MenuScrollText* m_pGunText;             // +0xc04  0x07000021 the gun text
    int m_classListSel;                     // +0xc08  selected line of the boat class list
    bool m_bTowerBought;                    // +0xc0c  a tower type was bought (keep its slots)
    MenuItem* m_pEquipPics[2];              // +0xc10  0x07000022.. ShowEquipCfg: [0] slot picture, [1] the installed item
    MenuItem* m_pDateText;                  // +0xc18  0x07000025 the date line (Action)
    char m_szDate[0x34];                    // +0xc1c  its text
};
typedef char CPageUboat_size_check[sizeof(void *) != 4 || sizeof(CPageUboat) == 0xc50 + 8 ? 1 : -1];   // sh3.exe 0xc50, + m_equipOffers[7] (SH3B-35)
