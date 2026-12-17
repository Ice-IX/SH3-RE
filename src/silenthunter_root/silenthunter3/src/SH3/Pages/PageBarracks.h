// PageBarracks.h -- "Page barracks" (id 0x67000000): the crew management page (crew pool, officers, qualifications, promotions).  One very large TU, PageBarracks.cpp (0x412890-0x43d32f); class and member names are reconstructed.
#pragma once

#include "PageBarracks_ext.h"
#ifndef PAGEBARRACKS_DTOR   // opt-in: PageBarracks.cpp declares the destructor here and defines it after the crew-name generator; every other includer keeps the in-class body
#define PAGEBARRACKS_DTOR virtual ~CPageBarracks() {}
#endif

// Image: sh3.exe.  Mechanics overview: docs/mechanics/crew-barracks.md; vocabulary (records, categories,
// grades) at the top of PageBarracks.cpp.
//
// The CMessage-based network part of the page (second base at +0x108, 0x200 bytes).  The vtables 0x51fb94/0x51fb28/0x51fb1c
// are its own; their slots are shared (ICF) with the torpedo page.  Name unknown.
// It holds the crew state that is saved with the game (Serialize): the casualty counters and the
// per-compartment damage / flooding levels.
class CSimAttached;      // SH3Sim: a part of the player boat (UpdateItem: its damage value m_pBoundDamage)
class unit_Ship;
class CMenuProgressBar;  // MenuMovie.h: the crew bars

class CPageNetObject : public MsgNet::CMessage, public MsgNet::ISaveLoad {
public:
    CPageNetObject();   // inline, defined in PageBarracks.cpp after the crew-name generator
    virtual bool OnReceive(MsgNet::IMessenger* messenger) { return true; }  // 0x412d80 (overrides only, slots fixed by the bases)
    virtual void* GetInterface(unsigned int iid, unsigned short role)   // 0x40a690 (ICF)
    {
        if (iid == 0xdc4d7b64)
            return (MsgNet::ISaveLoad*)this;
        if (iid == 0xef92d140)
            return (MsgNet::IMessage*)this;
        return 0;
    }
    virtual unsigned short GetObjectType() { return 0xf318; }      // 0x412d90
    virtual MsgNet::SIDNet& GetID() { return m_id; }                // 0x412da0
    virtual unsigned int GetPhysicalDest() { return 2; }            // 0x412db0
    virtual void Serialize(MsgNet::CMsgStream* stream);  virtual void ConfigObject(unsigned int cfg) {}   // 0x42b060; ConfigObject: ICF 0x516bd0 (the shared `ret 4`: vftables 0x51fb1c/0x51fba8 slot 0), as CTorpedoNet (PageTorpedo.h)
    virtual int InstantSave(MsgNet::IMessenger* messenger, char const* const file, char const* const name)
    {                                                               // 0x412dc0
        messenger->Post(this, 0, 0);
        SaveMessages(messenger, file, name);
        return 1;
    }
    void Register();                                                // 0x41fe70

    int m_nWounded;             // +0x28  (page +0x130)  wounded crew count (TickRecovery; mirrored in g_crewWoundedCount)
    int m_nLost;                // +0x2c  lost crew count (RefreshCrew; mirrored in g_crewLostCount)
    int m_nLastWounded;         // +0x30  m_nWounded at the last morale update (Train)
    int m_nLastLost;            // +0x34  m_nLost at the last morale update
    float m_fCompDamage[12];    // +0x38  (page +0x140)  per category: compartment damage 0..1 (>= 0.99: destroyed; SetGauge2, UpdateCompartment)
    float m_fCompFlooding[12];  // +0x68  (page +0x170)  per category: flooding 0..1 (>= 0.99: flooded; ShowItemGauge)
    float m_fNetItemValues[44]; // +0x98  (page +0x1a0)  44 floats (as many as the damage view's items), serialised only (Serialize 0x42b060); nothing else reads or writes it (all modules)
    int m_nNetValue0;           // +0x148  serialised only (Serialize 0x42b060); nothing else reads or writes it (all modules)
    int m_nNetValue1;           // +0x14c  serialised only (Serialize 0x42b060); nothing else reads or writes it (all modules)
    int m_nNetValue2;           // +0x150  serialised only (Serialize 0x42b060); nothing else reads or writes it (all modules)
    float m_fNetValue;          // +0x154  serialised only (Serialize 0x42b060); nothing else reads or writes it (all modules)
    bool m_bGunCrewToBridge;    // +0x158 (page +0x260)  the last drop moved gun crew (9 / 10) onto the bridge while the game page is shown (RebalanceSpecial, not DistributeRecruits)
    char m_netItemBytes0[44];   // +0x159  44 bytes (one per item), serialised only (Serialize 0x42b060); nothing else reads or writes it (all modules)
    char m_netItemBytes1[44];   // +0x185  44 bytes, serialised only (Serialize 0x42b060); nothing else reads or writes it (all modules)
    char m_netCatBytes0[12];    // +0x1b1  12 bytes (one per category), serialised only (Serialize 0x42b060); nothing else reads or writes it (all modules)
    char m_netCatBytes1[12];    // +0x1bd  serialised only (Serialize 0x42b060); nothing else reads or writes it (all modules)
    char m_netCatBytes2[12];    // +0x1c9  serialised only (Serialize 0x42b060); nothing else reads or writes it (all modules)
    char m_netCatBytes3[12];    // +0x1d5  serialised only (Serialize 0x42b060); nothing else reads or writes it (all modules)
    char m_netCatBytes4[12];    // +0x1e1  serialised only (Serialize 0x42b060); nothing else reads or writes it (all modules)
    int m_nNetValue3;           // +0x1f0  serialised only (Serialize 0x42b060); nothing else reads or writes it (all modules)
    bool m_bNetFlag0;           // +0x1f4  serialised only (Serialize 0x42b060); nothing else reads or writes it (all modules)
    bool m_bNetFlag1;           // +0x1f5  serialised only (Serialize 0x42b060); nothing else reads or writes it (all modules)
    bool m_bNetFlag2;           // +0x1f6  serialised only (Serialize 0x42b060); nothing else reads or writes it (all modules)
    bool m_bNetFlag3;           // +0x1f7  serialised only (Serialize 0x42b060); nothing else reads or writes it (all modules)
    bool m_unused_1f8;          // +0x1f8 (page +0x300)  cleared by Serialize, OnOpen, ShowCrewPage and SaveScrollOrigin; never read
    bool m_bSerialized;         // +0x1f9  set by Serialize, cleared by the next OnClose
    MsgNet::SIDNet m_id;        // +0x1fa (page +0x302)
};

// (the crew bars m_pHitPointsBar / m_pExpBar / m_pSkillBars are CMenuProgressBars: MenuMovie.h)

class CPageBarracks : public MenuPage, public CPageNetObject {
public:
    CPageBarracks(MenuItem* parent, const char* name);              // 0x41fee0
    PAGEBARRACKS_DTOR                                               // 0x412e00 (virtual ~CPageBarracks() {}; see the opt-in above)
    virtual void Reset();                                           // 0x425e60
    virtual void OnOpen();                                          // 0x439530
    virtual void OnClose();                                         // 0x439560
    virtual void Draw(void* cam);                                   // 0x41e670
    virtual int Message(int msg, unsigned int a, unsigned int b);   // 0x42f3e0
    virtual void Action(float dt);                                  // 0x43a2d0
    virtual void SaveScrollOrigin();                                // 0x43c010

    // implemented before the constructor (0x412890-0x41fe6f)
    // Many names below were invented before the functions were understood; the comments in
    // PageBarracks.cpp give their actual meaning (e.g. RecoverCrew distributes casualties,
    // TrainOfficer / TrainItem / TrainSkill repair damage, TryPromote sends crew to rest).
    int FindCareerCrew(int idx, bool pool);                         // 0x412e60
    void UpdateRank(int a, int b);                                  // 0x412f20
    void ShowOfficerButtons(bool on);                               // 0x412fc0
    void ShowCategorySlots(int cat);                                // 0x4133e0
    void LoadPoolFaces();                                           // 0x4135a0
    void LoadOfficerFaces();                                        // 0x413710
    void ResetPoolList();                                           // 0x413800
    void SetPoolOrigin(float x, float y);                           // 0x416750
    void SetSlider(int a, int b);                                   // 0x416d10
    void ShowPoolPos(int a);                                        // 0x416db0
    void UpdateSlider(int a, int b, int c);                         // 0x417210
    void ShowPoolList(int n, int page, int base, int mode);         // 0x4178e0
    int GetCategoryUsed(int cat, int* a, int* b);                   // 0x417f60
    void ShowPoolPage(int idx);                                     // 0x4180c0
    void GetSelection(int cat, int* a, int* b);                     // 0x4181d0
    void ShowPoolEntry(int i, bool a);                              // 0x4182a0
    int CountUsed(int cat);                                         // 0x418370
    int CountCategory(int cat);                                     // 0x4183c0
    int FindEmpty(int cat, int* first, int* last, int, bool);        // 0x418410
    int FindEmpty2(int cat, int* first, int* last, int);            // 0x418470
    void ShowOfficerIcon(int i);                                    // 0x4184d0
    int TakeMarked(int cat);                                        // 0x418550
    int TakeAnyMarked();                                            // 0x4185b0
    int GetOfficerSlot(int cat);                                    // 0x418600
    void Train(struct SCrewRec* r, int a, int c);                   // inline
    void TrainCrew(int i, bool b, int a, int c);                    // 0x418640
    void TrainAll(int a, int b);                                    // 0x4187a0
    void AddFatigue(int i, int j);                                  // 0x418800
    void AddFatigue2(int i, int j, bool a, bool b);                 // 0x4188a0
    int GetSpecialType(int i);                                      // 0x418e30
    bool CanUseSlot(int cat, int* slot);                            // 0x418f30
    bool MoveCrew(int cat, int idx, int* counts);                   // 0x419000
    void SwapOfficerIcons(int a, int b);                            // 0x4190d0
    void ClearSelection(int sel, int value);                        // 0x419130
    int FindFreeSlot(int cat);                                      // 0x419320
    int FindBusy(int cat);                                          // 0x4193d0
    bool SwapCrew(int a, int b, int id);                            // 0x419420 (SH3A-42: returns whether it swapped)
    void Rebalance(int* cats, int* counts, int* targets);           // 0x4194d0
    void RemoveOfficer(int i);                                      // 0x419610
    void DismissOfficer(int i);                                     // 0x419650
    void RebalanceAll();                                            // 0x4196a0
    void RebalanceOfficers();                                       // 0x419800
    void CancelDrag();                                              // 0x419940
    void LoadSlot(int k);                                           // 0x4199d0
    int HitCrew(float x, float y, int cat);                         // 0x419a10
    int GetLevel5(float x);                                         // 0x419ef0
    int GetLevel3(float x);                                         // 0x419f90
    void ClearHighlights();                                         // 0x419fe0
    void ResetQualButtons();                                        // 0x41a2f0
    void ShowQualButtons();                                         // 0x41a360
    void ResetCourse();                                             // 0x41a4c0
    void ShowCourse();                                              // 0x41a530
    void ResetQualSlot(int i);                                      // 0x41a5e0
    void PlaceQualSlot(int i);                                      // 0x41aa50
    void HideQualSlots();                                           // 0x41ab10
    void HideCourse();                                              // 0x41ac20
    void PlaceCourse();                                             // 0x41ac40
    void PlaceQualButton(int i);                                    // 0x41ad90
    void ResetCrewStats(int i);                                     // 0x41add0
    void HideQualButtons();                                         // 0x41aca0
    void ResetCrewIcons();                                          // 0x41b1c0
    bool HasQual(int i);                                            // inline
    bool HasQualAt(int r);                                          // inline
    void ShowCrew(int idx);                                         // 0x418b50
    void Notify();                                                  // 0x41baa0
    void GetCrewTarget(int cat, int* out);                          // 0x41bc60
    bool HasTarget(int i, int cat);                                 // 0x41bce0
    void TargetBonus(int i, int one, int* t, float* out);           // 0x41bd40
    void TargetBonuses(int i, float* out, int cat);                 // 0x41be00
    void ClearMark(int i);                                          // 0x41bfb0
    float CrewSkill(int i, int cat);                                // 0x41bff0
    float SonarSkill(int k);                                        // 0x41c070
    float GetSkill(int i, float* value);                            // 0x41c310
    void UpdateOfficer(int idx);                                    // 0x41d7c0
    void RefreshCrew(int idx);                                      // 0x41d950
    void RefreshCrewIfDue(int i);                                   // 0x41da30
    bool IsSpecialItem(int v);                                      // 0x41da90
    bool IsOfficerCat(int v);                                       // 0x41db00
    float FatigueRate(float dt);                                    // 0x41db40
    void FormatTime(float t, char* buf);                            // 0x41db90
    void FormatHours(float t, char* buf);                           // 0x41dbe0
    void SetTitle(int k);                                           // 0x41de80
    void GetItemLogInfo(int k, int* slot, int* text);               // 0x41dfe0
    void SetGaugeBar(float v, int* frame, int k, bool officer);     // 0x41e1f0
    void SetSortMode(bool b);                                       // 0x41e3f0
    void DecayMorale(float dt, int j);                              // 0x41ded0
    void Decay(float dt, float* v);                                 // 0x41df60

    // this part of the TU
    void SetQualification(int a, int b);                            // 0x425f30
    void MoveToCareer(int idx);                                     // 0x426010
    void ReturnOfficer();                                           // 0x426300
    int CountOfficers(int idx);                                     // 0x427770
    int CountTotal(int cat);                                        // 0x427830
    void HireFromPool(int idx, int slot, int id, bool high);        // 0x427860
    void ShowCrewIcons(int idx, int a, int b);                      // 0x427a30
    int FindFreeCrew(int cat, bool low);                            // 0x4280b0
    void UpdateCategoryMark(int cat);                               // 0x428620
    void TickRecovery(int i);                                       // 0x427af0
    void RecoverCrew(float n, int cat);                             // 0x427bc0
    bool MoveToCategory(int cat, int idx, bool update);             // 0x428140
    bool MoveToOfficer(int cat, int idx);                           // 0x428290
    void AssignOfficer(int a, int b, bool quiet);                   // 0x428370
    bool FillOfficer(int a, int cat);
    void BalanceSkills(int* cats, int* counts, int* targets, bool* changed);    // 0x4287e0                               // 0x428710
    void BalanceGive(int* cats, int* counts, int* targets, bool low, int* t, bool* changed);   // 0x428b00
    void BalanceTake(int* cats, int* counts, int* targets, bool low, int* t, bool* changed);   // 0x428eb0
    void BalanceAll(int* cats, int* counts, int* targets, bool* changed);   // 0x4291a0
    void ShowPromotionText(int k);                                  // 0x429280
    void UpdateSkill(int rank, int cat);                            // 0x4293e0
    void PlaceSpecialists();                                        // 0x429490
    void SetGauge(int i, float v);                                  // 0x429cc0
    void SetGauge2(float v, int i);                                 // 0x429d70
    bool IsCategoryFull(int cat);                                   // 0x429f90
    void DropSelection(int idx);                                    // 0x4297e0
    void RefreshAll();                                              // 0x429850
    void RefreshCategory(int cat);                                  // 0x429940
    void ApplySkills();                                             // 0x429b10
    void SelectOfficer(int idx);                                    // 0x429bb0
    void DecaySkill(float dt, int unused, float* value);            // 0x429c40
    void UpdateRankSkill(int rank);                                 // 0x428480
    void TrainOfficer(float* p, int cat, float* acc, float* out);   // 0x429e20
    void TryTrainOfficer(float* p, int cat, float* acc, float* out);    // 0x42a020
    void TrainItem(float* p, int k, int cat, float* acc, int item = -1);      // 0x42a130 (SH3A-59: item = the unit's own index, -1: g_itemEquipIdx[k])
    void TryTrainItem(float* p, int k, int cat, float* acc, int item = -1);   // 0x42a2d0
    void ClickCategory(int cat, bool quiet);                        // 0x42ef40
    void ResetGauges(int k, MenuStatBmpArray** items);              // 0x419d20
    void ShowCategoryInfo(int cat, bool full);                      // 0x42e800
    void UpdateCompartment(int comp, float* open, int cat, float* closed);   // 0x42a770
    void UpdateItem(CSimAttached* item, int k, int cat, int* count, int n, int base, float add, long date, long time);    // 0x42a3e0
    void SetItemColor(int t, bool on, float v);                     // 0x41e480
    void FillSecondOfficer();
    int HitOfficer(bool officers);                                  // 0x427420
    void HireOfficer(int k);                                        // 0x4268d0
    void PoolPageUp(int n, int list, int base);                     // 0x426e20
    void HireFromPoolAsk(int idx, bool officer);                    // 0x42c770
    void HireCrewAsk(int idx, bool high, bool any);                 // 0x42c960                                       // 0x42aea0
    void ApplySkill(int i, bool apply);                             // 0x42cd40
    void TickCategory(int cat);
    void FillSailors();
    void DistributeSailors();                                       // 0x42d350                                             // 0x42cfe0                                     // 0x42cdc0
    void Promote(int idx, bool all);                                // 0x42d690
    bool TransferCrew(int from, int to, bool* done, bool force, bool allow);   // 0x42aae0
    void TryPromote(int cat, bool* done, bool all);                 // 0x42ad00
    void DropCrew(int cat, int idx, int* srcCat, int slot);         // 0x42d6e0
    void DismissTemporary(int cat);                                 // 0x42e3d0
    void DistributeRecruits(int cat);                               // 0x42e4b0
    void RebalanceSpecial(bool needOfficer);                        // 0x42e680
    void ResetCrewState();                                          // 0x435300
    void InitCrewCounts();                                          // 0x435580
    void UpdateCrew(float dt);                                      // 0x435b30
    void ShowWatchCrew(bool night, bool second);                    // 0x418980 (not written yet)
    void UpdateCategoryIcon(int cat);                               // 0x41e2e0 (not written yet)
    void UpdateWatch(int mode, bool flag);                          // 0x436f40
    void ReloadOfficerFaces();                                      // 0x435950
    void TrainSkill(float* p, int cat, float* acc);                 // 0x435a20
    void RebalanceCareer(int cat);
    void SwapWatch(bool on);                                        // 0x437690                                  // 0x437560
    void Rebalance2(int* cats, int* counts, int* targets);          // 0x42db90
    void RebalanceRecovering(int* cats, int* counts, int* targets); // 0x42dd50
    void Rebalance3(int* cats, int* counts, int* targets, bool skipMarked);   // 0x42df30
    void RefreshPage();                                             // 0x438c10
    void SetCampaignMode(int mode);                                 // 0x4378a0
    void BuildCrewPage();                                           // 0x413890 (not written yet)
    void BuildQualPage();                                           // 0x414450 (not written yet)
    virtual void ResetAlpha();                                      // 0x439860
    virtual void Refresh();                                         // 0x41bad0
    void ResetCrewView(bool on);                                    // 0x41cb90
    void ShowCrewDetails(struct SCrewRec* r, int frame, bool officer, bool pool);   // 0x41cdc0
    static void ShowCrewPage();                                     // 0x41ed70 (not written yet; no this)
    void ShowPoolRange(int n, int a, int b);                        // 0x41d4a0
    void ShowQualPage();                                            // 0x41b510 (not written yet)
    void UpdateCrewRanges();                                        // 0x41b390

    void UpdateComponentFlags(int cat);                             // 0x41e590
    void ShowCourseIcons(int course);                               // 0x41b260
    void UpdateRestMark(int i, float unused);                       // 0x41bea0
    void ShowItemGauge(float v, int i, float a, float b, float extra);  // 0x41dc60
    void ShowQualIcons(int k, MenuStatBmpArray** items, bool sel);  // 0x419b40
    void ClearQualSelection();                                      // 0x41a140
    float RadioSkill(int k);                                        // 0x41c110
    void PlaceCrewSlots(int cat, int from, int to, float x, float y, int base, int scale, bool flag);   // 0x4131e0
    void ShowMedalSlots();                                          // 0x41a670
    void PoolPageDown(int n, int list, int base);                   // 0x417a30
    void ShowQualIcons2(int q);                                     // 0x41ae10

    // <layout>
    // Mostly control pointers and their text buffers.  Recurring groups: m_pSlotFigures / m_pSlotRestMarks / m_pSlotSpecIcons
    // the 108 crew slot icons (figure, rest mark, specialisation); m_pOfficerIcons / m_pOfficerRestMarks / m_pOfficerPostFrames the 13
    // officer posts (icon, rest mark, empty-post frame); m_pPoolOfficerIcons / m_pPoolEntryMarks / m_pPoolCrewIcons / m_pPoolSpecIcons / m_pPoolGradeBadges the
    // recruit pool list entries; m_pSkillBars the skill bars and m_pStationChecks the station check boxes per
    // category; m_pDamageGauges / m_pDamageIcons / m_pItemPictures the damage view gauges, icons and item pictures.
    // Selection state: m_nSelOfficer officer post, m_nSelPetty / m_nSelSeaman crew slot (petty officer / seaman),
    // m_nSelPoolOfficer / m_nSelPoolPetty / m_nSelPoolSeaman pool entry (officer / petty officer / seaman), -1 for none;
    // m_nPoolTab pool tab, m_nQualTab qualification tab, m_nPoolScroll[3] scroll origin per pool list.
    bool m_bRedrawAll;                          // +0x308  redraw all categories on the next ApplySkills
    float m_fViewX;                             // +0x30c  origin of the crew view (SetPoolOrigin): x
    float m_fViewY;                             // +0x310  y
    char m_szPlayerRenown[100];                 // +0x314  text of m_pRenownItems[1]: the player's renown
    float m_fLastDay;                           // +0x378  game day of the last update
    float m_fLastTime;                          // +0x37c  game time of the last update
    int m_nDragSlot;                            // +0x380  crew slot being dragged modally (-1: none)
    bool m_bQuartersMedic[2];                   // +0x384  quarters 6 / 7 have a medic (UpdateCategoryMark)
    MenuItem* m_pBackButton;                    // +0x388  0x27a90001 back button (opens m_escPage)
    MenuStaticBmp* m_pSelFrame;                 // +0x38c  selection frame (tsel.tga)
    MenuItem* m_pOfficerFocus;                  // +0x390  0x67000888 focus frame over an officer / officer candidate (32 x 40)
    MenuItem* m_pSeamanFocus;                   // +0x394  0x67000889 focus frame over a seaman (grade < 3)
    MenuItem* m_pPettyFocus;                    // +0x398  0x67000890 focus frame over a petty officer (grade >= 3)
    MenuItem* m_pStartDate;                     // +0x39c  the start date label (text m_szStartDate)
    char m_szStartDate[0x34];                   // +0x3a0  the start date text ("%s %d, %d")
    int m_nSelMedal;                            // +0x3d4  medal chosen on the qualification view (-1: none)
    int m_nSelCourse;                           // +0x3d8  course chosen on the qualification view (-1: none)
    MenuItem* m_pMoraleLabel;                   // +0x3dc  0x67000027 label of m_pMoraleBar (SetPoolOrigin: 16 above it)
    MenuItem* m_pFatigueLabel;                  // +0x3e0  0x67000028 label of m_pFatigueBar
    MenuItem* m_pHitPointsLabel;                // +0x3e4  0x67000029 label of m_pHitPointsBar
    MenuItem* m_pExpBarItem;                    // +0x3e8  0x67000130 (the same id as m_pExpBar)  FindByID gives the experience bar itself (m_pExpBar): SetPoolOrigin moves it, the crew view shows / hides it
    MenuItem* m_pQualCaption;                   // +0x3ec  0x6700002d "QUAL" (Name=Qual)
    CMenuProgressBar* m_pHitPointsBar;          // +0x3f0  the selected crewman's hit points (of g_crewHp[8])
    CMenuProgressBar* m_pExpBar;                // +0x3f4  his experience toward the next grade
    int m_nPendingWatch;                        // +0x3f8  pending surface / dive transfer for UpdateWatch (0: none)
    char _pad_3fc[0x1e0];
    MenuItem* m_pPageCaption;                   // +0x5dc  0x67000011 page caption: text 0x12 (crew view) / 0x15 (qualification view)
    MenuItem* m_pPoolRowNames[3];               // +0x5e0  0x6700b001.. pool list rows (text m_szPoolRows)
    MenuItem* m_pPoolViewItems[10];             // +0x5ec  [0..2] 0x6700b004.. pool rows: grade text (0xa0 + grade); [3] "CREWMAN IN BASE", [4] "CREWMAN DESCRIPTION", [5] "NAME & RANK", [6] "RENOWN|VALUE" captions; [7] "Enlist", [8] "Dismiss", [9] "Awards" buttons (0x67000022..0x6700002c)
    MenuStatBmpArray* m_pPoolOfficerIcons[32];  // +0x614
    MenuStatBmpArray* m_pPoolEntryMarks[36];    // +0x694  (SaveScrollOrigin writes [24 + i], i < 12: SH3A-61)  per pool entry (12): [0..11] grade badges 0x27100001.. (grade.tga, frame grade - 6), [12..23] morale bars 0x67000066.. (label "M"), [24..35] fatigue bars 0x67000096.. ("F")
    MenuItem* m_pCrewTotalBars[3];              // +0x724  0x67000900.. crew count bars (PB_BAR): officers, petty officers, seamen
    MenuSlider* m_pPoolSlider;                  // +0x730  pool list slider (m_pPoolPageUp / m_pPoolPageDown: its arrows)
    MenuSlider* m_pPoolPageUp;                  // +0x734  0x67000004 pool list arrow: PoolPageUp
    MenuSlider* m_pPoolPageDown;                // +0x738  0x67000005 pool list arrow: PoolPageDown
    MenuItem* m_pOkButton;                      // +0x73c  "OK" button 0x67000416
    int m_nSliderRange;                         // +0x740  slider range
    int m_nSelPoolOfficer;                      // +0x744  selected pool entry: officer (-1: none)
    int m_nSelPoolPetty;                        // +0x748  petty officer
    int m_nSelPoolSeaman;                       // +0x74c  seaman
    int m_nPoolScrollMax;                       // +0x750  range of the pool list scroll (= m_pPoolSlider->m_max; 0: no scrolling)
    float m_fPoolIconX[32];                     // +0x754  pool entry icon x
    float m_fPoolIconY[32];                     // +0x7d4  y
    float m_fQualIconX[9];                      // +0x854  qualification icon x
    float m_fQualIconY[9];                      // +0x878  qualification icon y
    int m_nPoolFace[32];                        // +0x89c  face index of each officer candidate in the pool
    int m_nOfficerFace[13];                     // +0x91c  face index of each officer post
    bool m_bHighlightedOnly;                    // +0x950  hit tests accept highlighted targets only (set by RefreshPage, cleared by OnClose)
    int m_nOfficerHireBalance;                  // +0x954  +1 per officer hired from the pool, -1 per officer returned to it, 0 on reset; never read
    int m_nScrollItem;                          // +0x958  item of the pending text-scroll message 0xaaaa001d (-1: none)
    MenuStatBmpArray* m_pPoolCrewIcons[32];     // +0x95c  0x27300001.. pool entry figure of a petty officer / seaman (petsea01.tga; [0..11] used)
    MenuStatBmpArray* m_pPoolSpecIcons[12];     // +0x9dc  pool entry: first specialisation icon
    MenuStatBmpArray* m_pPoolGradeBadges[12];   // +0xa0c  pool entry: grade badge
    MenuStatBmpArray* m_pCrewFigure;            // +0xa3c  0x27500001 the selected petty officer / seaman figure (petsea00.tga, 0 / 1)
    MenuStatBmpArray* m_pCrewGradeBadge;        // +0xa40  the selected crewman's grade badge (crew)
    MenuStatBmpArray* m_pPromotionToken;        // +0xa44  promotion token 0x67000640
    MenuItem* m_pPromotionCount;                // +0xa48  its count label
    char m_szPromotions[12];                    // +0xa4c  promotions left (career m_promotions) as text
    float m_fTokenX;                            // +0xa58  m_pPromotionToken's rectangle: x
    float m_fTokenY;                            // +0xa5c  y
    float m_fTokenW;                            // +0xa60  w
    float m_fTokenH;                            // +0xa64  h
    MenuStatBmpArray* m_pCourseButtons[9];      // +0xa68  the nine course buttons 0x67000642 + k
    float m_fCourseX[9];                        // +0xa8c  course button x
    float m_fCourseY[9];                        // +0xab0  y
    MenuControl* m_pCourseChecks[9];            // +0xad4  their check boxes (m_nSelCourse)
    MenuItem* m_pBoatText;                      // +0xaf8  the boat's unit / class text
    MenuItem* m_pMinMaxLabel;                   // +0xafc  0x6700001c "Min Max Crt" (string 0x59)
    char m_szBoat[0xc8];                        // +0xb00  text of m_pBoatText
    char m_szPoolRows[3][300];                  // +0xbc8  pool list rows: name and renown
    MenuItem* m_pCrewTotals;                    // +0xf4c  0x67000010 crew totals text: officers, petty officers, seamen / their maximum
    char m_szCrewTotals[0x194];                          // +0xf50  text of m_pCrewTotals
    MenuItem* m_pRenownItems[3];                // +0x10e4  [0] 0x6700001d "CURRENT RENOWN", [1] 0x6700001e its value (m_szPlayerRenown), [2] 0x6700001b "Confirm" button
    MenuItem* m_pCrewCaptions[5];               // +0x10f0  0x67000007.. crew view captions (text ids 0xe6 + i; SetPoolOrigin also moves [5] = m_pExpLabel)
    MenuItem* m_pExpLabel;                      // +0x1104  0x6700aaaf "Experience:"
    MenuItem* m_pSpecTexts[3];                  // +0x1108  the selected crewman's specialisation names
    MenuStatBmpArray* m_pSpecIcons[3];          // +0x1114  their icons
    MenuControl* m_pQualIcons[9];               // +0x1120  qualification icons (m_fQualIconX / m_fQualIconY)
    MenuItem* m_pExpText;                       // +0x1144  the selected crewman's texts: experience (m_szExp),
    MenuItem* m_pRenownText;                    // +0x1148  renown (m_szRenown),
    MenuItem* m_pNameText;                      // +0x114c  name,
    MenuItem* m_pGradeText;                     // +0x1150  grade,
    MenuItem* m_pCrewExtraText;                 // +0x1154  0x67000033, a text without a string (CreateMenuTextA4 -1): moved with the crew view, shown by ResetCrewView, hidden by ShowCrewDetails; nothing sets its text
    MenuItem* m_pPatrolsText;                   // +0x1158  patrols (m_szPatrols)
    MenuItem* m_pWasWoundedText;                // +0x115c  0x67000630 "Was wounded on last patrol"
    MenuStatBmpArray* m_pPortrait;              // +0x1160  portrait (ofaces, 77 frames)
    MenuStatBmpArray* m_pOfficerGradeBadge;     // +0x1164  the selected crewman's grade badge (officer)
    CMenuProgressBar* m_pMoraleBar;             // +0x1168  the selected crewman's morale and (1 - fatigue) bars
    CMenuProgressBar* m_pFatigueBar;            // +0x116c
    char m_szExp[0x32];                         // +0x1170  the selected crewman's texts: experience,
    char m_szPatrols[0x32];                     // +0x11a2  ... patrols,
    char m_szRenown[0x32];                      // +0x11d4  ... renown
    MenuStatBmpArray* m_pPoolRowSpecIcons[9];   // +0x1208  0x27066001.. pool rows: three specialisation icons per row (ShowPoolRange hides them)
    MenuStatBmpArray* m_pMedalSlots[7];         // +0x122c  the seven medal slots 0x67000612 + k (m_pMedalButtons buttons, m_pMedalLabels labels, m_szMedalCounts counts)
    MenuControl* m_pMedalButtons[7];            // +0x1248
    MenuItem* m_pMedalLabels[7];                // +0x1264
    char m_szMedalCounts[7][10];                // +0x1280
    float m_fMedalX[7];                         // +0x12c8  medal slot x
    float m_fMedalY[7];                         // +0x12e4  y
    CMenuProgressBar* m_pSkillBars[12];         // +0x1300  skill bar per category (value = career m_compSkill[cat])
    int m_nPoolScroll[3];                       // +0x1330  scroll origin of the three pool lists
    int m_nSelOfficer;                          // +0x133c
    int m_nSelPetty;                            // +0x1340
    int m_nSelSeaman;                           // +0x1344
    int m_nOfficers;                            // +0x1348  officers on board (hire +1, return to the pool -1)
    int m_nPoolOfficers;                        // +0x134c  officer candidates in the pool (at most 32)
    int m_nPoolTab;                             // +0x1350
    int m_nQualTab;                             // +0x1354
    MenuStatBmpArray* m_pOfficerIcons[13];      // +0x1358
    MenuItem* m_pOfficerRestMarks[13];          // +0x138c
    MenuStatBmpArray* m_pWatchPlanButtons[6];   // +0x13c0  0x67000300.. watch plan buttons (labels 0x1a7 + i; BalanceSkills / BalanceAll)
    int m_unused_13d8;                          // +0x13d8  set to 0 by the ctor and ShowCrewPage, never read
    MenuRadio* m_pPoolTabs[3];                  // +0x13dc  pool tabs
    MenuRadio* m_pQualTabs[3];                  // +0x13e8  qualification tabs
    MenuStatBmpArray* m_pPoolList;              // +0x13f4  pool list
    MenuItem* m_pViewFrames[3];                 // +0x13f8  0x67000042.. BB00.tga frames: [1] the crew view, [0] / [2] the damage view
    MenuItem* m_pCategoryFrames[12];            // +0x1404  frame per category box (BB00.tga)
    float m_fCatBoxX[48];                       // +0x1434  category boxes [mode * 12 + cat]: x
    float m_fCatBoxY[48];                       // +0x14f4  y
    float m_fCatBoxW[48];                       // +0x15b4  width
    float m_fCatBoxH[48];                       // +0x1674  height
    float m_fSlotX[12][16];                     // +0x1734  crew slot icon x [cat][slot]
    float m_fSlotY[12][16];                     // +0x1a34  crew slot icon y
    bool m_bDragging;                           // +0x1d34  a drag is in progress
    MenuItem* m_pOfficerPostFrames[13];         // +0x1d38
    float m_fPostBoxX[52];                      // +0x1d6c  officer post boxes [mode * 13 + post]: x
    float m_fPostBoxY[52];                      // +0x1e3c  y
    float m_fPostBoxW[52];                      // +0x1f0c  width
    float m_fPostBoxH[52];                      // +0x1fdc  height
    MenuCheckBox* m_pStationChecks[12];         // +0x20ac
    int m_nCatFirst0;                           // +0x20dc  first crew record (- 13) per category (UpdateCrewRanges): category 0
    int m_nCatFirst1;                           // +0x20e0  category 1   (RefreshPage writes the ten ints as an array through
    int m_nCatFirst2;                           // +0x20e4  category 2    a pointer from m_nCatFirst0: keep them together)
    int m_nCatFirst3;                           // +0x20e8  category 3
    int m_nCatFirst4[5];                        // +0x20ec  categories 4..8
    int m_nCatFirst11;                          // +0x2100  category 11
    float m_fCrewUpdateTime;                    // +0x2104  scaled game time not yet given to UpdateCrew (stepped in 1 s parts)
    MenuStatBmpArray* m_pSlotFigures[108];      // +0x2108
    MenuStatBmpArray* m_pSlotRestMarks[108];    // +0x22b8
    MenuStatBmpArray* m_pSlotSpecIcons[108];    // +0x2468
    MenuStatBmpArray* m_pHealthStatus;          // +0x2618  0x27800001 the selected crewman's health stamp (CBS03_*.tga; frame by m_healthStatus and language)
    int m_nCheckedCat;                          // +0x261c  category chosen by a check box (-1: none)
    int m_nLastSunk;                            // +0x2620  ships sunk at the last morale update (Train)
    int m_nLastTorpHits;                        // +0x2624  torpedo hits at the last morale update
    MenuItem* m_pCategoryIcons[12];             // +0x2628  icon per category (QBig.tga)
    bool m_bDraggingOfficer;                    // +0x2658  the drag in progress is an officer's (an officer icon was picked up)
    MenuStatBmpArray* m_pEmblem;                // +0x265c  0x67000024 the boat emblem on the conning tower picture ([CT] PozEmblem)
    MenuStatBmpArray* m_pBoatPicture;           // +0x2660  0x27a10001 the boat picture (damage view; frame = campaign mode)
    MenuItem* m_pItemPictures[44];              // +0x2664
    MenuStatBmpArray* m_pDamageGauges[19];      // +0x2714
    MenuStatBmpArray* m_pDamageIcons[11];       // +0x2760  (SH3A-61: the loops reach [11] = m_pHullIntegrity; alias them in the port)
    MenuItem* m_pHullIntegrity;                 // +0x278c  0x67000404 "HULL INTEGRITY %s %" (string 0x24d) at sea
    char m_szHullIntegrity[100];                // +0x2790  text of m_pHullIntegrity
    MenuStatBmpArray* m_pBackground;            // +0x27f4  0x67000415 the page background (frame: view)
    bool m_bSavedShowInset;                     // +0x27f8  the event camera's m_bShowInset, kept while the barracks are shown
    MenuItem* m_pRoomLabels[2];                 // +0x27fc  0x67000320.. "SONAR" / "RADIO" (strings 0x24b + i)
    MenuItem* m_pPostLabels[3];                 // +0x2804  0x67000399.. "CE" / "NO" / "WP" (strings 0x26 + i)
    MenuStatBmpArray* m_pTowerAndGuns[7];       // +0x2810  0x67000417.. BuildCrewPage: [0] conning tower ([CT]), [1..6] gun mounts
    MenuStatBmpArray* m_pEquipPics[8];          // +0x282c  0x6700041e.. equipment shown when a crewman can operate it: [0] snorkel, [1..5] sensors /
                                                //          decoy, [5] radar antenna, [6] radar warning receiver (BuildCrewPage)
    MenuItem* m_pAssignedToLabel;               // +0x284c  0x67000326 "assigned to" (string 0x2b2)
    char m_szTitle[52];                         // +0x2850  page title
    MenuItem* m_pTitle;                         // +0x2884  title text
    MenuStatBmpArray* m_pRepairPicture;         // +0x2888  repair picture
    unit_Ship* m_pPlayerShip;                   // +0x288c  the player boat's controller, cached (UpdateCrew: its guns)
    MenuItem* m_pPumpTimeTexts[8];              // +0x2890  0x67000349.. per item gauge: pump-out time (ShowItemGauge)
    char m_szPumpTime[8][50];                   // +0x28b0  their texts
    MenuItem* m_pPumpTimeIcons[8];              // +0x2a40  0x67000369.. their icons
    MenuItem* m_pSinkTimeTexts[8];              // +0x2a60  0x67000359.. per item gauge: time to sink (GetTimeToSink)
    char m_szSinkTime[8][50];                   // +0x2a80  their texts
    MenuItem* m_pSinkTimeIcons[8];              // +0x2c10  0x67000379.. their icons
    MenuStatBmpArray* m_pHammer;                // +0x2c30  repair hammer (ciocan.tga)
    union { int m_nHammerInt; float m_fHammer; };   // +0x2c34  the repair hammer's swing (-1..1; m_nHammerInt: the int store of 0 on reset)
    MenuScrollText* m_pInfoText;                // +0x2c38  0x67000389.. the info text columns (PB_SCROLL(k)): text (hover help, compartment and items),
    MenuScrollText* m_pInfoState;               // +0x2c3c  state,
    MenuScrollText* m_pInfoTime;                // +0x2c40  repair time (ShowCategoryInfo)
    char m_szInfoText[512];                     // +0x2c44  their texts
    char m_szInfoState[512];                    // +0x2e44
    char m_szInfoTime[512];                     // +0x3044
    bool m_bDamagedLogged[44];                  // +0x3244  per item: "damaged" log entry posted
    bool m_bDestroyedLogged[44];                // +0x3270  per item: "destroyed" log entry posted
    bool m_bCompDamagedLogged[12];              // +0x329c  per compartment: "damaged" log entry posted (UpdateCrew)
    bool m_bCompDestroyedLogged[12];            // +0x32a8  "destroyed" (>= 0.99)
    bool m_bFloodLightLogged[12];               // +0x32b4  flooding below 0.35 reported
    bool m_bFloodMediumLogged[12];              // +0x32c0  flooding below 0.6
    bool m_bFloodHeavyLogged[12];               // +0x32cc  flooding 0.6 and more
    int m_nCatItems[12][16];                    // +0x32d8  per category: item ids (g_gaugeRecord2 index) [0..14], count at [15]
    int m_nBoatCfg;                             // +0x35d8  boat configuration (g_subAmmoCfg index)
    char m_szLogBuf[256];                       // +0x35dc  scratch buffer of the log entries
    char m_cItemCat[44];                        // +0x36dc  per item (g_gaugeRecord2 index): its category (m_nCatItems)
    bool m_bLostMsgDue;                         // +0x3708  the lost-crew message is still to be posted (BarracksCrewMessage clears it)
    bool m_bWoundedMsgDue;                      // +0x3709  the wounded-crew message likewise
    bool m_bElectricCrewMsgDue;                 // +0x370a  "not enough crew" log for the electric motors (category 4) may be posted again
    bool m_bDieselCrewMsgDue;                   // +0x370b  likewise the diesel engines (category 3)
    // </layout>
};
ENG_ASSERT_OFFSET(CPageBarracks, m_pOfficerFocus, 0x390);
ENG_ASSERT_OFFSET(CPageBarracks, m_pSeamanFocus, 0x394);
ENG_ASSERT_OFFSET(CPageBarracks, m_pPettyFocus, 0x398);
ENG_ASSERT_OFFSET(CPageBarracks, m_pStartDate, 0x39c);
ENG_ASSERT_OFFSET(CPageBarracks, m_szStartDate, 0x3a0);
ENG_ASSERT_OFFSET(CPageBarracks, m_pMoraleLabel, 0x3dc);
ENG_ASSERT_OFFSET(CPageBarracks, m_pFatigueLabel, 0x3e0);
ENG_ASSERT_OFFSET(CPageBarracks, m_pHitPointsLabel, 0x3e4);
ENG_ASSERT_OFFSET(CPageBarracks, m_pExpBarItem, 0x3e8);
ENG_ASSERT_OFFSET(CPageBarracks, m_pQualCaption, 0x3ec);
ENG_ASSERT_OFFSET(CPageBarracks, m_pHitPointsBar, 0x3f0);
ENG_ASSERT_OFFSET(CPageBarracks, m_pExpBar, 0x3f4);
ENG_ASSERT_OFFSET(CPageBarracks, m_szExp, 0x1170);
ENG_ASSERT_OFFSET(CPageBarracks, m_szPatrols, 0x11a2);
ENG_ASSERT_OFFSET(CPageBarracks, m_szRenown, 0x11d4);
ENG_ASSERT_OFFSET(CPageBarracks, m_bSavedShowInset, 0x27f8);
ENG_ASSERT_OFFSET(CPageBarracks, m_bLostMsgDue, 0x3708);
ENG_ASSERT_OFFSET(CPageBarracks, m_bWoundedMsgDue, 0x3709);
ENG_ASSERT_OFFSET(CPageBarracks, m_bElectricCrewMsgDue, 0x370a);
ENG_ASSERT_OFFSET(CPageBarracks, m_bDieselCrewMsgDue, 0x370b);

ENG_ASSERT_SIZE(CPageBarracks, 0x370c);   // == MENU_PAGE_CLASS size (MenuPages.h)
