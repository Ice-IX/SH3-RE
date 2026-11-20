// CareerUtils.h -- career / campaign helpers of sh3.exe (CareerUtils.cpp 0x43deb0-0x4445cf, CampaignUtils.cpp 0x4445d0-0x44647f):
// career folders, crew slot ranges, start dates, the language switch and the career start /
// reload steps.  Names are reconstructed; signatures of the functions not reconstructed yet
// are the callers' (see PagesK_ext.h / PagesI_ext.h).
#pragma once

bool IsCampaignOver();                          // 0x43deb0  (0/1 in eax; callers test al)
int MapRankIndex(int i);                        // 0x43def0
void FindCrewSlotForQual(int* comp, int* slot, int qual);   // 0x43df60  (-1/-1: not found)
void CheckEquipmentCrewSlot(int k);             // 0x43e050
void MakeCareerDir(char* path);                 // 0x43e4d0
void StoreTubeConfig();                         // 0x43e580
bool PatrolsFileExists();                       // 0x43e9e0
int MarkPromotions();                           // 0x43ea60
bool InitQualificationFlags();                  // 0x43ebb0
void ReloadCareerState();                       // 0x43eca0
bool IsSpecialSlotKind(int kind);               // 0x43ffa0
void InitCrewRanges();                          // 0x440020
void CountCrewGrades(int* a, int* b, int* c);   // 0x440180
int FindFreeCrewSlot(int side);                 // 0x4408a0
void PrepareCareerStart();                      // 0x440900
int GetYearPeriod();                            // 0x440b20  from the start year
int GetYearPeriod(int year, int side);          // 0x440ba0
void SplitDate(int date, int* year, int* month, int* day);   // 0x440c10
void SetTextLanguage(int lang);                 // 0x440cb0
void CountCrewQualifications(int* off, int* po, int* sea, int* q8, int* q7, int* q6, int* q3, int* q2,
                             int* q1, int* q0); // 0x440430
void UpdatePortDate();                          // 0x440d00
void UpdateCareerRank();                        // 0x440f10  (patrol area + departure point)
void UpdateCareerStatus();                      // 0x4412d0
void SaveCareer();                              // 0x4416c0
void UpdateCareerAfterDays();                   // 0x442760
void UpdateAvailableFlotillas();                // 0x442980
void UpdateCareerDate();                        // 0x442a80
void UpdateFlotillaBase();                      // 0x443060
void UpdateFlotillaBase(int career, int patrol);    // 0x443250
void StartNewPatrol();                         // 0x4434a0  (ends the patrol, saves Patrols.cfg)
void ResetCampaignState();                      // 0x4445d0
bool CheckCareerStart();                        // 0x4447f0
void ArrangeCrewForSide(int side);              // 0x4448b0
struct CBaseUnitD;
struct CMissionObjectives;
void LoadPlayerSubmarine(bool a);               // 0x444e80
CBaseUnitD* FindNearbyBase(int player, CMissionObjectives* objs, int date, int time, float range);   // 0x444ca0
void AdvanceCareerDays(int days);               // 0x445a60
void SetCampaignDate(int a);                    // 0x445b60
