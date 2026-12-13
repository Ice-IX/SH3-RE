// PageBarracks.h -- "Page barracks" (id 0x67000000): the crew management page (crew pool, officers, qualifications, promotions).  One very large TU, PageBarracks.cpp (0x412890-0x43d32f); class and member names are reconstructed.
#pragma once

#include "PageBarracks_ext.h"
#ifndef PAGEBARRACKS_DTOR   // opt-in (emission order, pb20): PageBarracks.cpp declares the destructor here and defines it after the crew-name generator; every other includer keeps the in-class body
#define PAGEBARRACKS_DTOR virtual ~CPageBarracks() {}
#endif

// Image: sh3.exe.  Mechanics overview: docs/mechanics/crew-barracks.md; vocabulary (records, categories,
// grades) at the top of PageBarracks.cpp.
//
// The CMessage-based network part of the page (second base at +0x108, 0x200 bytes).  The vtables 0x51fb94/0x51fb28/0x51fb1c
// are its own; their slots are shared (ICF) with the torpedo page (worker A).  Name unknown.
// It holds the crew state that is saved with the game (Serialize): the casualty counters and the
// per-compartment damage / flooding levels.
class CSimAttached;      // SH3Sim: a part of the player boat (UpdateItem: its damage value m_pA4)
class unit_Ship;
class CMenuProgressBar;  // MenuMovie.h: the crew bars

class CPageNetObject : public MsgNet::CMessage, public MsgNet::ISaveLoad {
public:
    CPageNetObject();   // inline, defined in PageBarracks.cpp after the crew-name generator (FITTED order, TU map eighteenth pass)
    virtual bool OnReceive(MsgNet::IMessenger* messenger) { return true; }  // 0x412d80 (declared first: sh3.exe emits it first; overrides only, slots fixed by the bases)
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

    int m_28;                   // +0x28  (page +0x130)  wounded crew count (TickRecovery; mirrored in g_5fd30c)
    int m_2c;                   // +0x2c  lost crew count (RefreshCrew; mirrored in g_5fd310)
    int m_30;                   // +0x30  m_28 at the last morale update (Train)
    int m_34;                   // +0x34  m_2c at the last morale update
    float m_38[12];             // +0x38  (page +0x140)  per category: compartment damage 0..1 (>= 0.99: destroyed; SetGauge2, UpdateCompartment)
    float m_68[12];             // +0x68  (page +0x170)  per category: flooding 0..1 (>= 0.99: flooded; ShowItemGauge)
    float m_98[44];             // +0x98  (page +0x1a0)  serialised as floats (Serialize 0x42b060)
    int m_148;                  // +0x148
    int m_14c;                  // +0x14c
    int m_150;                  // +0x150
    float m_154;                // +0x154  a float (Serialize 0x42b060)
    bool m_158;                 // +0x158 (page +0x260)
    char m_159[44];             // +0x159
    char m_185[44];             // +0x185
    char m_1b1[12];             // +0x1b1
    char m_1bd[12];             // +0x1bd
    char m_1c9[12];             // +0x1c9
    char m_1d5[12];             // +0x1d5
    char m_1e1[12];             // +0x1e1
    char _pad_1ed[3];
    int m_1f0;                  // +0x1f0
    bool m_1f4;                 // +0x1f4
    bool m_1f5;                 // +0x1f5
    bool m_1f6;                 // +0x1f6
    bool m_1f7;                 // +0x1f7
    bool m_1f8;                 // +0x1f8 (page +0x300)
    bool m_1f9;                 // +0x1f9  set by Serialize
    MsgNet::SIDNet m_id;        // +0x1fa (page +0x302)
};

// (the crew bars m_3f0 / m_3f4 / m_1300 are CMenuProgressBars: MenuMovie.h)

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
    void TrainItem(float* p, int k, int cat, float* acc, int item = -1);      // 0x42a130 (SH3A-59: item = the unit's own index, -1: g_566960[k])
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
    // Mostly control pointers and their text buffers.  Recurring groups: m_2108 / m_22b8 / m_2468
    // the 108 crew slot icons (figure, rest mark, specialisation); m_1358 / m_138c / m_1d38 the 13
    // officer posts (icon, rest mark, empty-post frame); m_614 / m_694 / m_95c / m_9dc / m_a0c the
    // recruit pool list entries; m_1300 the skill bars and m_20ac the station check boxes per
    // category; m_2714 / m_2760 / m_2664 the damage view gauges, icons and item pictures.
    // Selection state: m_133c officer post, m_1340 / m_1344 crew slot (petty officer / seaman),
    // m_744 / m_748 / m_74c pool entry (officer / petty officer / seaman), -1 for none;
    // m_1350 pool tab, m_1354 qualification tab, m_1330[3] scroll origin per pool list.
    bool m_308;                                 // +0x308  redraw all categories on the next ApplySkills
    char _pad_309[0x3];
    float m_30c;                                // +0x30c
    float m_310;                                // +0x310
    char m_314[100];                            // +0x314  text of m_10e4[1]
    float m_378;                                // +0x378  game day of the last update
    float m_37c;                                // +0x37c  game time of the last update
    int m_380;                                  // +0x380  crew slot being dragged modally (-1: none)
    bool m_384[2];                              // +0x384  quarters 6 / 7 have a medic (UpdateCategoryMark)
    char _pad_386[0x2];
    MenuItem* m_388;                            // +0x388
    MenuStaticBmp* m_38c;                       // +0x38c  selection frame (tsel.tga)
    MenuItem* m_390;                            // +0x390
    MenuItem* m_394;                            // +0x394
    MenuItem* m_398;                            // +0x398
    MenuItem* m_39c;                            // +0x39c
    char m_3a0[0x34];                           // +0x3a0  the start date text ("%s %d, %d")
    int m_3d4;                                  // +0x3d4  medal chosen on the qualification view (-1: none)
    int m_3d8;                                  // +0x3d8  course chosen on the qualification view (-1: none)
    MenuItem* m_3dc;                            // +0x3dc
    MenuItem* m_3e0;                            // +0x3e0
    MenuItem* m_3e4;                            // +0x3e4
    MenuItem* m_3e8;                            // +0x3e8
    MenuItem* m_3ec;                            // +0x3ec
    CMenuProgressBar* m_3f0;                        // +0x3f0
    CMenuProgressBar* m_3f4;                        // +0x3f4
    int m_3f8;                                  // +0x3f8  pending surface / dive transfer for UpdateWatch (0: none)
    char _pad_3fc[0x1e0];
    MenuItem* m_5dc;                            // +0x5dc
    MenuItem* m_5e0[3];                         // +0x5e0
    MenuItem* m_5ec[10];                        // +0x5ec
    MenuStatBmpArray* m_614[32];                // +0x614
    MenuStatBmpArray* m_694[36];                // +0x694  (SaveScrollOrigin writes [24 + i], i < 12: SH3A-61)
    MenuItem* m_724[3];                         // +0x724
    MenuSlider* m_730;                          // +0x730  pool list slider (m_734 / m_738: its arrows)
    MenuSlider* m_734;                          // +0x734
    MenuSlider* m_738;                          // +0x738
    MenuItem* m_73c;                            // +0x73c  "OK" button 0x67000416
    int m_740;                                  // +0x740  slider range
    int m_744;                                  // +0x744
    int m_748;                                  // +0x748
    int m_74c;                                  // +0x74c
    int m_750;                                  // +0x750
    float m_754[32];                            // +0x754
    float m_7d4[32];                            // +0x7d4
    float m_854[9];                             // +0x854  qualification icon x
    float m_878[9];                             // +0x878  qualification icon y
    int m_89c[32];                              // +0x89c  face index of each officer candidate in the pool
    int m_91c[13];                              // +0x91c  face index of each officer post
    bool m_950;                                 // +0x950  hit tests accept highlighted targets only (set by RefreshPage, cleared by OnClose)
    char _pad_951[0x3];
    int m_954;                                  // +0x954
    int m_958;                                  // +0x958
    MenuStatBmpArray* m_95c[32];                // +0x95c
    MenuStatBmpArray* m_9dc[12];                // +0x9dc
    MenuStatBmpArray* m_a0c[12];                // +0xa0c
    MenuStatBmpArray* m_a3c;                    // +0xa3c
    MenuStatBmpArray* m_a40;                    // +0xa40
    MenuStatBmpArray* m_a44;                    // +0xa44  promotion token 0x67000640
    MenuItem* m_a48;                            // +0xa48  its count label
    char m_a4c[12];                             // +0xa4c  promotions left (career m_promotions) as text
    float m_a58;                                // +0xa58
    float m_a5c;                                // +0xa5c
    float m_a60;                                // +0xa60
    float m_a64;                                // +0xa64
    MenuStatBmpArray* m_a68[9];                 // +0xa68  the nine course buttons 0x67000642 + k
    float m_a8c[9];                             // +0xa8c
    float m_ab0[9];                             // +0xab0
    MenuControl* m_ad4[9];                      // +0xad4
    MenuItem* m_af8;                            // +0xaf8
    MenuItem* m_afc;                            // +0xafc
    char m_b00[0xc8];                           // +0xb00  text of m_af8
    char m_bc8[3][300];                         // +0xbc8
    MenuItem* m_f4c;                            // +0xf4c
    char m_f50[0x194];                          // +0xf50  text of m_f4c
    MenuItem* m_10e4[3];                        // +0x10e4
    MenuItem* m_10f0[5];                        // +0x10f0
    MenuItem* m_1104;                           // +0x1104
    MenuItem* m_1108[3];                        // +0x1108
    MenuStatBmpArray* m_1114[3];                // +0x1114
    MenuControl* m_1120[9];                     // +0x1120
    MenuItem* m_1144;                           // +0x1144
    MenuItem* m_1148;                           // +0x1148
    MenuItem* m_114c;                           // +0x114c
    MenuItem* m_1150;                           // +0x1150
    MenuItem* m_1154;                           // +0x1154
    MenuItem* m_1158;                           // +0x1158
    MenuItem* m_115c;                           // +0x115c
    MenuStatBmpArray* m_1160;                   // +0x1160
    MenuStatBmpArray* m_1164;                   // +0x1164
    CMenuProgressBar* m_1168;                   // +0x1168  the selected crewman's morale and (1 - fatigue) bars
    CMenuProgressBar* m_116c;                   // +0x116c
    char m_1170[0x32];                          // +0x1170  the selected crewman's texts: experience,
    char m_11a2[0x32];                          // +0x11a2  ... r->m_40,
    char m_11d4[0x32];                          // +0x11d4  ... r->m_3c
    MenuStatBmpArray* m_1208[9];                // +0x1208  (ShowPoolRange hides them)
    MenuStatBmpArray* m_122c[7];                // +0x122c  the seven medal slots 0x67000612 + k (m_1248 buttons, m_1264 labels, m_1280 counts)
    MenuControl* m_1248[7];                     // +0x1248
    MenuItem* m_1264[7];                        // +0x1264
    char m_1280[7][10];                         // +0x1280
    char _pad_12c6[0x2];
    float m_12c8[7];                            // +0x12c8
    float m_12e4[7];                            // +0x12e4
    CMenuProgressBar* m_1300[12];                   // +0x1300  skill bar per category (value = career m_compSkill[cat])
    int m_1330[3];                              // +0x1330  scroll origin of the three pool lists
    int m_133c;                                 // +0x133c
    int m_1340;                                 // +0x1340
    int m_1344;                                 // +0x1344
    int m_1348;                                 // +0x1348
    int m_134c;                                 // +0x134c
    int m_1350;                                 // +0x1350
    int m_1354;                                 // +0x1354
    MenuStatBmpArray* m_1358[13];               // +0x1358
    MenuItem* m_138c[13];                       // +0x138c
    MenuStatBmpArray* m_13c0[6];                // +0x13c0
    int m_13d8;                                 // +0x13d8
    MenuRadio* m_13dc[3];                       // +0x13dc  pool tabs
    MenuRadio* m_13e8[3];                       // +0x13e8  qualification tabs
    MenuStatBmpArray* m_13f4;                   // +0x13f4  pool list
    MenuItem* m_13f8[3];                        // +0x13f8  three frames
    MenuItem* m_1404[12];                       // +0x1404
    float m_1434[48];                           // +0x1434  category boxes [mode * 12 + cat]: x
    float m_14f4[48];                           // +0x14f4  y
    float m_15b4[48];                           // +0x15b4  width
    float m_1674[48];                           // +0x1674  height
    float m_1734[12][16];                       // +0x1734  crew slot icon x [cat][slot]
    float m_1a34[12][16];                       // +0x1a34  crew slot icon y
    bool m_1d34;                                // +0x1d34  a drag is in progress
    char _pad_1d35[0x3];
    MenuItem* m_1d38[13];                       // +0x1d38
    float m_1d6c[52];                           // +0x1d6c  officer post boxes [mode * 13 + post]: x
    float m_1e3c[52];                           // +0x1e3c  y
    float m_1f0c[52];                           // +0x1f0c  width
    float m_1fdc[52];                           // +0x1fdc  height
    MenuCheckBox* m_20ac[12];                   // +0x20ac
    int m_20dc;                                 // +0x20dc  m_20dc..m_2100: first crew index per pool group
    int m_20e0;                                 // +0x20e0
    int m_20e4;                                 // +0x20e4
    int m_20e8;                                 // +0x20e8
    int m_20ec[5];                              // +0x20ec  last crew index (+1) per pool group
    int m_2100;                                 // +0x2100
    float m_2104;                               // +0x2104
    MenuStatBmpArray* m_2108[108];              // +0x2108
    MenuStatBmpArray* m_22b8[108];              // +0x22b8
    MenuStatBmpArray* m_2468[108];              // +0x2468
    MenuStatBmpArray* m_2618;                   // +0x2618
    int m_261c;                                 // +0x261c  category chosen by a check box (-1: none)
    int m_2620;                                 // +0x2620  ships sunk at the last morale update (Train)
    int m_2624;                                 // +0x2624  torpedo hits at the last morale update
    MenuItem* m_2628[12];                       // +0x2628
    bool m_2658;                                // +0x2658
    char _pad_2659[0x3];
    MenuStatBmpArray* m_265c;                   // +0x265c
    MenuStatBmpArray* m_2660;                   // +0x2660  damage type
    MenuItem* m_2664[44];                       // +0x2664
    MenuStatBmpArray* m_2714[19];               // +0x2714
    MenuStatBmpArray* m_2760[11];               // +0x2760  (SH3A-61: the loops reach [11] = m_278c; alias them in the port)
    MenuItem* m_278c;                           // +0x278c
    char m_2790[100];                           // +0x2790  text of m_278c
    MenuStatBmpArray* m_27f4;                   // +0x27f4
    bool m_27f8;                                // +0x27f8  the event camera's m_127, kept while the barracks are shown
    char _pad_27f9[0x3];
    MenuItem* m_27fc[2];                        // +0x27fc
    MenuItem* m_2804[3];                        // +0x2804
    MenuStatBmpArray* m_2810[7];                // +0x2810
    MenuStatBmpArray* m_282c[8];                // +0x282c
    MenuItem* m_284c;                           // +0x284c
    char m_2850[52];                            // +0x2850  page title
    MenuItem* m_2884;                           // +0x2884  title text
    MenuStatBmpArray* m_2888;                   // +0x2888  repair picture
    unit_Ship* m_288c;                          // +0x288c  the player boat's controller, cached (UpdateCrew: its guns)
    MenuItem* m_2890[8];                        // +0x2890
    char m_28b0[8][50];                         // +0x28b0
    MenuItem* m_2a40[8];                        // +0x2a40
    MenuItem* m_2a60[8];                        // +0x2a60
    char m_2a80[8][50];                         // +0x2a80
    MenuItem* m_2c10[8];                        // +0x2c10
    MenuStatBmpArray* m_2c30;                   // +0x2c30  repair hammer (ciocan.tga)
    union { int m_n2c34; float m_fHammer; };    // +0x2c34  the repair hammer's swing (-1..1; 0 = int store on reset)
    MenuScrollText* m_2c38;                     // +0x2c38  text boxes of m_2c44/m_2e44/m_3044
    MenuScrollText* m_2c3c;                     // +0x2c3c
    MenuScrollText* m_2c40;                     // +0x2c40
    char m_2c44[512];                           // +0x2c44
    char m_2e44[512];                           // +0x2e44
    char m_3044[512];                           // +0x3044
    bool m_3244[44];                            // +0x3244  per item: "damaged" log entry posted
    bool m_3270[44];                            // +0x3270  per item: "destroyed" log entry posted
    bool m_329c[12];                            // +0x329c  compartment report flags (UpdateCrew)
    bool m_32a8[12];                            // +0x32a8
    bool m_32b4[12];                            // +0x32b4
    bool m_32c0[12];                            // +0x32c0
    bool m_32cc[12];                            // +0x32cc
    int m_32d8[12][16];                         // +0x32d8  per category: item ids (g_5fd860 index) [0..14], count at [15]
    int m_35d8;                                 // +0x35d8  boat configuration (g_subAmmoCfg index)
    char m_35dc[256];                           // +0x35dc  scratch buffer of the log entries
    char m_36dc[44];                            // +0x36dc  per item (g_5fd860 index): its category (m_32d8)
    bool m_3708;                                // +0x3708
    bool m_3709;                                // +0x3709
    bool m_370a;                                // +0x370a
    bool m_370b;                                // +0x370b
    // </layout>
};
ENG_ASSERT_OFFSET(CPageBarracks, m_390, 0x390);
ENG_ASSERT_OFFSET(CPageBarracks, m_394, 0x394);
ENG_ASSERT_OFFSET(CPageBarracks, m_398, 0x398);
ENG_ASSERT_OFFSET(CPageBarracks, m_39c, 0x39c);
ENG_ASSERT_OFFSET(CPageBarracks, m_3a0, 0x3a0);
ENG_ASSERT_OFFSET(CPageBarracks, m_3dc, 0x3dc);
ENG_ASSERT_OFFSET(CPageBarracks, m_3e0, 0x3e0);
ENG_ASSERT_OFFSET(CPageBarracks, m_3e4, 0x3e4);
ENG_ASSERT_OFFSET(CPageBarracks, m_3e8, 0x3e8);
ENG_ASSERT_OFFSET(CPageBarracks, m_3ec, 0x3ec);
ENG_ASSERT_OFFSET(CPageBarracks, m_3f0, 0x3f0);
ENG_ASSERT_OFFSET(CPageBarracks, m_3f4, 0x3f4);
ENG_ASSERT_OFFSET(CPageBarracks, m_1170, 0x1170);
ENG_ASSERT_OFFSET(CPageBarracks, m_11a2, 0x11a2);
ENG_ASSERT_OFFSET(CPageBarracks, m_11d4, 0x11d4);
ENG_ASSERT_OFFSET(CPageBarracks, m_27f8, 0x27f8);
ENG_ASSERT_OFFSET(CPageBarracks, m_3708, 0x3708);
ENG_ASSERT_OFFSET(CPageBarracks, m_3709, 0x3709);
ENG_ASSERT_OFFSET(CPageBarracks, m_370a, 0x370a);
ENG_ASSERT_OFFSET(CPageBarracks, m_370b, 0x370b);

typedef char CPageBarracks_size_check[sizeof(CPageBarracks) == 0x370c ? 1 : -1];   // == MENU_PAGE_CLASS size (MenuPages.h)
