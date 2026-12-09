// GameShared.h -- types shared by Game.cpp and the page TUs (SH3/Pages): the simulation
// front end CGameSim, the game info it holds, the dummy slots and the equipment table.
// Owned by the SH3 coordinator; page workers request changes.  Names are reconstructed.
// (sh3.exe.)  The data these views describe is loaded by game/gameinfo.cpp from the career
// files and the game's .cfg files (basic.cfg, Careers.cfg, Patrols.cfg, Flotilla.cfg ...); the
// comments give the section / key names where the loader is known.
#pragma once

#include "../Kernel/Kernel.h"

// ---- game/gameinfo.h types, as the SH3 TUs see them.  gameinfo.h itself cannot be included
// here (gameinfo_decls.h has its own CGame, SCrewRec and CGameSimView views), so this is a
// view with the same class/struct keywords and method signatures; the field names are the
// ones the SH3 TUs use.

// Priority-sorted list of pending messages of one category (gameinfo.h CMsgList, 12 bytes).
class CMsgList { public: void RemoveAll(); char _d[12]; };     // RemoveAll 0x4dba00
// Log book entry with a text (Mission/Logging.h, derived from CLogEntry), 0x28 bytes.
class CLogEntry; class CLogText { public:
    CLogText(const char* text, const char* title, int categ, int date, int time, sAutoList** list);  // 0x4b79c0
    char _data[0x28]; };
// The patrol log book (Mission/Logging.cpp; same as game/gameinfo_decls.h).  Its vtable
// (0x5237a4, no destructor slot) is emitted by the academy TU.
class CLogbook
{
public:
    int m_nCount;               // +0x04
    int m_08;                   // +0x08
    sAutoList *m_pFirst;        // +0x0c
    CLogbook() { m_pFirst = 0; m_nCount = 0; m_08 = 0; }
    ~CLogbook()
    {
        while (m_pFirst)
            delete m_pFirst;
    }
    virtual void Load(const char *file, bool append);   // 0x4b7a80 (vftable 0x5237a4 [0]; Logging.cpp's signature, no return value)
    virtual void Save(const char *file);                // 0x4b7ca0 (vftable [1])
    void Clear();                               // 0x4b7a50
    void AddEntry(CLogEntry* e); CLogEntry* GetEntry(int i);   // 0x4b7df0 (Logging.cpp's signature; callers cast their CLogText*), 0x4b7e20
};

// One patrol of a career (gameinfo.h SPatrol, 0x6dd8 bytes; Patrols.cfg [PATROL %03d]).
struct SPatrol {
    int m_number;                                                   // +0x000  PatrolNumber
    int m_year, m_month, m_day, m_hour, m_minute;                   // +0x004  start of the patrol
    int m_endYear, m_endMonth, m_endDay, m_endHour, m_endMinute;    // +0x018
    int m_realYear, m_realMonth, m_realDay, m_realHour, m_realMinute;   // +0x02c  real time
    int m_startLocation;                                            // +0x040  StartLocation
    int m_endLocation;                                              // +0x044  EndLocation (string id)
    int m_campaign;                                                 // +0x048  SubType
    int m_campaignFlag;                                             // +0x04c  SubVersion
    char m_subName[0x14];                                           // +0x050  SubName
    char m_patrolArea[0x0c];                                        // +0x064  PatrolArea
    float m_tonnage;                                                // +0x070  TonnageSunk
    float m_merchantTonnage, m_warshipTonnage;                      // +0x074
    int m_kills;                                                    // +0x07c  ShipsSunkNb
    int m_merchantShipsSunkNb;                                      // +0x080  MerchantShipsSunkNb
    int m_warShipsSunkNb;                                           // +0x084  WarShipsSunkNb
    int m_088[14];                                                  // +0x088  warships sunk per class (PatrolCraftSunkNb .. AuxiliaryCruiserSunkNb)
    char _pad_0c0[0x5f00 - 0xc0];
    int m_5f00[7];                                                  // +0x5f00  PlanesDownNb, OffDead, PODead, SeamenDead, OffWounded, POWounded, SeamenWounded
    int m_5f1c[7];                                                  // +0x5f1c  NbMedals2ndCross, 1stCross, German, Knights, Front, Uboat, Wounded
    int m_5f38;                                                     // +0x5f38  PromotionsNb
    int m_flotilla;                                                 // +0x5f3c  Flotilla (string id)
    bool m_5f40;                                                    // +0x5f40  AssignQual
    char _pad_5f41[3];
    float m_5f44;                                                   // +0x5f44  100  HullIntegrity
    float m_renown;                                                 // +0x5f48  DeltaRenown
    char m_desc[0x614c - 0x5f4c];                                   // +0x5f4c  mission description
    char m_saves[100][0x20];                                        // +0x614c  save game names of the patrol
    int m_nSaves;                                                   // +0x6dcc  NbSaves
    char _pad_6dd0[0x6dd4 - 0x6dd0];
    int m_6dd4;                                                     // +0x6dd4  NbDaysInBase
};
typedef char chk_SPatrol[sizeof(SPatrol) == 0x6dd8 ? 1 : -1];
// One flotilla of a career record (gameinfo.h SCareerFlotilla, 0x14 bytes).
struct SCareerFlotilla {
    int m_flotilla;                     // +0x00
    int m_patrols;                      // +0x04
    int m_year, m_month, m_day;         // +0x08
};
// One record of Careers.cfg per patrol (gameinfo.h SCareer, 0x5d0 bytes).
struct SCareer {
    int m_000;                          // +0x000  CareerNumber
    int m_004;                          // +0x004  patrols
    float m_tonnageSunk;                // +0x008  TonnageSunk
    float m_merchantTotalTonnage;       // +0x00c  MerchantTotalTonnage
    float m_warshipsTotalTonnage;       // +0x010  WarshipsTotalTonnage
    int m_shipsSunkNb;                  // +0x014  ShipsSunkNb
    int m_merchantTotalShipsSunk;       // +0x018
    int m_warshipsTotalShipsSunk;       // +0x01c
    int m_patrolCraftSunk;              // +0x020
    int m_corvetteSunk;                 // +0x024
    int m_frigateSunk;                  // +0x028
    int m_destroyerEscortSunk;          // +0x02c
    int m_destroyerSunk;                // +0x030
    int m_mineSweeperSunk;              // +0x034
    int m_lightCruiserSunk;             // +0x038
    int m_heavyCruiserSunk;             // +0x03c
    int m_escortCarrierSunk;            // +0x040
    int m_aircraftCarrierSunk;          // +0x044
    int m_battleCruiserSunk;            // +0x048
    int m_battleShipSunk;               // +0x04c
    int m_mineLayingShipSunk;           // +0x050
    int m_auxiliaryCruiserSunk;         // +0x054
    int m_planesDownNb;                 // +0x058  PlanesDownNb
    int m_nTransfers;                   // +0x05c  NbFlot
    SCareerFlotilla m_transfers[10];    // +0x060
    char m_name[0x20];                  // +0x128  player name
    int m_rank;                         // +0x148
    int m_14c[6];                       // +0x14c  StartMonth, StartDay, StartYear, CrtMonth, CrtDay, CrtYear
    int m_164;                          // +0x164  CrtFlotilla
    int m_168;                          // +0x168  CrtBase
    int m_16c;                          // +0x16c  CrtPort
    double m_170;                       // +0x170  DeparturePointLong
    double m_178;                       // +0x178  DeparturePointLat
    int m_180;                          // +0x180  DeparturePointHeading (a float in Careers.cfg)
    char m_portName[0x32];              // +0x184  PortName
    char _pad_1b6[2];
    int m_1b8;                          // +0x1b8  OffDead
    int m_1bc;                          // +0x1bc  PODead
    int m_1c0;                          // +0x1c0  SeamenDead
    int m_1c4;                          // +0x1c4  SubType
    int m_1c8;                          // +0x1c8  SubVersion
    char m_e0[2][0x100];                // +0x1cc  E0%d (E01, E02)
    union {
        int m_3cc[19];                  // +0x3cc
        struct {
            int m_z01[7];               // +0x3cc  keys Z01 M01 A01 A02 S01 S02 S03
            int m_upg[10];              // +0x3e8  keys SuperChargerUpg .. RadarCoatingsUpg
            int m_albTar[2];            // +0x410  keys ALB TAR
        };
    };
    float m_renown;                     // +0x418
    float m_experience;                 // +0x41c
    int m_medals[10];                   // +0x420
    int m_448[7];                       // +0x448  ForeTubes, AftTubes, ForeResIntern, ForeResExtern, ForeResExtra, AftResIntern, AftResExtern
    int m_foreTubeSlot[10];             // +0x464  ForeTube%d
    int m_aftTubesSlot[2];              // +0x48c  AftTubes%d
    int m_foreResInternSlot[17];        // +0x494  ForeResIntern%d
    int m_foreResExternSlot[8];         // +0x4d8  ForeResExtern%d
    int m_foreResExtraSlot[2];          // +0x4f8  ForeResExtra%d
    int m_aftResInternSlot[2];          // +0x500  AftResIntern%d
    int m_aftResExternSlot[4];          // +0x508  AftResExtern%d
    float m_equipment[44];              // +0x518
    bool m_5c8;                         // +0x5c8  Finished
    bool m_5c9;                         // +0x5c9  WarOver
    char _pad_5ca[0x5d0 - 0x5ca];
};
typedef char chk_SCareer[sizeof(SCareer) == 0x5d0 ? 1 : -1];
typedef char chk_SCareer_184[(unsigned)&((SCareer*)0)->m_portName == 0x184 ? 1 : -1];
// A flotilla of the campaign (0x7800 bytes, CGameInfo+0x236358).
struct SFlotPos {                       // 0x50 bytes
    double x, y;
    char _pad[0x40];
};
struct SFlotillaSub {                   // 0x58 bytes, gameinfo.h SFlotillaSub
    int m_typeSub;                      // +0x00  "TypeSub%d%d"
    int m_versionSub;                   // +0x04  "VersionSub%d%d"
    int m_t[2][10];                     // +0x08  "T%d_%d%d%d": torpedo stock [0]: min, [1]: max per type
};
struct SFlotilla {
    int m_id;                           // +0x0000  string id
    int m_to;                           // +0x0004  "TO%d"
    int m_nbDate;                       // +0x0008  "NbDate%d" (sh3.exe gameinfo Init 0x4f528f; the Date/Month/Starting count, 0x4f5501)
    int m_nbStartingDate;               // +0x000c  "NbStartingDate%d" (0x4f5266)
    char m_emblem[0x100];               // +0x0010  "Emblem%d": emblem file
    char _pad_0110[0x149c - 0x110];
    union {
        int m_startYear;                // +0x149c
        int m_date[10];                 // +0x149c  "Date%d%d"
    };
    char _pad_14c4[0x14d0 - 0x14c4];
    union {
        int m_startMonth;               // +0x14d0
        int m_month[10];                // +0x14d0  "Month%d%d"
    };
    float m_playerStartRenown[10];      // +0x14f8  "PlayerStartRenown%d%d"
    int m_nPeriods;                     // +0x1520
    union {
        int m_bases[30];                // +0x1524
        struct {
            int m_base[10];             // +0x1524  "Base%d_%d"
            int m_date0[10];            // +0x154c  "Date%d_%d_0"
            int m_month0[10];           // +0x1574  "Month%d_%d_0"
        };
    };
    int m_endYear[10];                  // +0x159c
    int m_endMonth[10];                 // +0x15c4
    char _pad_15ec[4];
    union {
        double m_departurePoint[2][10]; // +0x15f0  [long, lat][base] as one block; CPageTransfer::Message 0x4664f0 walks it [period][k], k = 0, 1 (sh3.exe: (f * 0x180 + j) * 10 scaled by 8)
        struct {
            char _u0[0x14];
            char m_names[10][12][4][5][10]; // +0x1604  [year][month][campaign][5]
        };
        struct {
            char _u1[0xa0];
            int m_1690[10];             // +0x1690
        };
        struct {
            double m_departurePointLong[10];    // +0x15f0  "DeparturePointLong%d_%d"
            double m_departurePointLat[10];     // +0x1640  "DeparturePointLat%d_%d"
            float m_heading[10];                // +0x1690  "Heading%d_%d"
        };
        struct {
            char _u2[0xc8];
            int m_nbUboats;             // +0x16b8  "NbUboats%d"
            int m_uboat[4];             // +0x16bc  "Uboat%d_%d"
        };
    };
    char _pad_73c8[0x748c - 0x15f0 - 0x5dd8];
    SFlotillaSub m_subs[10];            // +0x748c
    char _pad_77fc[0x7800 - 0x77fc];
};
typedef char chk_SFlotilla[sizeof(SFlotilla) == 0x7800 ? 1 : -1];
typedef char chk_SFlotilla_emblem[(unsigned)&((SFlotilla*)0)->m_emblem == 0x10 ? 1 : -1];
typedef char chk_SFlotilla_subs[(unsigned)&((SFlotilla*)0)->m_subs == 0x748c && (unsigned)&((SFlotilla*)0)->m_nbUboats == 0x16b8 ? 1 : -1];
// The choices of one equipment slot (0x440 bytes).
// [AMMO_TYPE%d] sections of basic.cfg (gameinfo.h SAmmoType, 0x20 bytes).
struct SAmmoType {
    int m_idx, m_year, m_month;         // Idx, Year, Month
    int m_ap, m_he, m_aa, m_ss;         // AP, HE, AA, SS (0: missing)
    float m_renown;                     // Renown
};
struct SEquipCat {
    int m_count;                        // +0x00
    int m_04;
    int m_ids[20];                      // +0x08
    char m_names[20][50];               // +0x58
};
// [EQUIP%d] / [SPECIAL%d] sections of basic.cfg (gameinfo.h SEquipCfg, 0x3708 bytes).
struct SEquipCfg {
    int m_nb;                           // +0x0000  Nb
    int m_daysSpent;                    // +0x0004  DaysSpent
    int m_nameIdx[20];                  // +0x0008  NameIdx%d (string ids)
    int m_year[20];                     // +0x0058  Year%d
    int m_month[20];                    // +0x00a8  Month%d
    int m_nbSub[20];                    // +0x00f8  NbSub%d
    int m_sub[20][10];                  // +0x0148  Sub%d%d (campaign)
    int m_vers[20][10];                 // +0x0468  Vers%d%d (-1: any)
    float m_renown[20];                 // +0x0788  Renown%d (cost)
    char m_name[20][20][30];            // +0x07d8  Name%d%d
    float m_value[20];                  // +0x36b8  SpeedBoost%d / Energy%d
};
typedef char chk_SEquipCfg[sizeof(SEquipCfg) == 0x3708 ? 1 : -1];

// A compartment of a submarine type (gameinfo.h SCompartmentCfg, basic.cfg [SUBMARINE%d] "Comp%d", 0x370 bytes).
struct SCompartmentCfg {
    int m_type;                         // +0x000  compartment type (row of the slot table)
    char m_subs[15][0x32];              // +0x004  "Subs%d%d"
    char _pad_2f2[2];
    int m_slots[15];                    // +0x2f4
    int m_count;                        // +0x330  "Nb%d"
    int m_timeRecovery[15];             // +0x334  "TimeRecovery%d%d"
};
typedef char chk_SCompartmentCfg[sizeof(SCompartmentCfg) == 0x370 ? 1 : -1];
// Model name tables of the crew of one compartment (0x7fb4 bytes).
struct CCrewModelNames {
    char heads[20][100];        // +0x0000
    char bodies[20][100];       // +0x07d0
    char uniforms[22][100];     // +0x0fa0  [20]: officers, [21]: special
    char faces[20][10][100];    // +0x1838
    char hands[20][100];        // +0x6658
    char coats[22][100];        // +0x6e28  [20]: officers, [21]: special
    char hats[2][100];          // +0x76c0
    char _pad_7788[8];
    char extras[2][10][100];    // +0x7790
    char _pad_7f60[0x7fb4 - 0x7f60];
};
class CGameSim;
struct CGameSimView;           // game/gameinfo_decls.h's view of CGameSim (in CGameInfo's signatures)
class CIniFile;
// The game info object (game/gameinfo.cpp's CGameInfo, 0x281840 bytes) at CGameSim+0x83c.
// Former page views merged here: CCareerB/C/D/E/I/K/M/S/U, CCareerFiles, PageFinal's and
// PageBarracks_ext.h's CGameInfo, CCareerLC (PageLoadCareer), CCareerLayout (PageLayout),
// PageUboat's SEquipGroup / line colours, CareerUtils' SCareerV / SPatrolV / CGameInfoStepsV and
// method views, PageBarracks' CareerOnBoard().
class CGameInfo {
public:
    // methods (names and signatures of game/gameinfo.h)
    void ReleaseIDs(); void RegisterIDs();                          // 0x4db960, 0x4e43e0
    void SavePatrolsSection(int idx, int career, CIniFile* ini, bool keepStartDate);   // 0x4dbfa0
    void DeleteFolder(const char* dir);                             // 0x4dd8e0
    void LoadCareerEquipment();                                     // 0x4dd990
    void ResetPatrol(int career, int idx);                          // 0x4dfe60
    void LoadAcademyResults();                                      // 0x4e02c0 (thiscall: the callers load ecx; this unused)
    void LoadCrewConfig();                                          // 0x4ef450
    void SaveAcademyResults();                                      // 0x4e0380 (thiscall: every caller loads ecx = career)
    int GetCurrentCareer();                                         // 0x4e06d0
    void LoadCrewFile(int idx, const char* file);                   // 0x4e0770
    void SaveCrewFile(int idx, const char* file);                   // 0x4e0cc0
    void GetValue1feaa0(int* out); int IsPlayerAtSurface(CGameSimView* sim);    // 0x4e1a00, 0x4e1a20
    bool Get1fea8c();                                               // 0x4e1d70  patrol over
    void DeleteFiles(const char* dir, const char* name); void DeleteCareerFiles(bool all); void DeleteCareersCfg(); void RemovePlayerFolder();   // 0x4e2200, 0x4e2350, 0x4e24a0, 0x4e24e0
    int GetExamGrade(int i); void ApplyAcademyBonus();              // 0x4e2520  academy course 0..4, 0x4e2590
    void UpdateRenownInPatrol(CGameSimView* sim);                   // 0x4e25f0
    void UpdateRenownForTest(CGameSimView* sim);                    // 0x4e2c10
    void EvolvePlayerRank(bool inCareer);                           // 0x4e3290
    bool IsCrewSlotFilled(int k);                                   // 0x4e33f0
    bool IsFlagSet46a();                                            // 0x4e4180 (as gameinfo.h; the SH3 callers test al)
    bool HasPendingFlags();                                         // 0x4e41a0 (as gameinfo.h; the SH3 callers test al)
    void SaveCareerSection(int idx, int flag, CIniFile* ini);       // 0x4e4940
    void PlayerAwardMedals();                                       // 0x4e86a0
    void EvolveCrewExperience();                                    // 0x4e8510
    void ResetCareerEquipment();                                    // 0x4eda80
    void ResetCareerRecord(int career, int idx);                    // 0x4eece0
    void DeleteCurrentCareer(int unused, bool all);                 // 0x4efe80 (the load page passes g_PlayerName)
    void ComputeCrewQualification();                                // 0x4eff70
    void SaveCareer(int idx, bool crew);                            // 0x4f0250
    void ReInitCareerFile(const char* player);                      // 0x4f02c0 (0: g_PlayerName)
    void ReInitPatrolsFile(const char* player);                     // 0x4f05c0 (0: g_PlayerName)
    void SetCrewConfig(int n); void FindCareerSlot(int* out); void NewCareerSlot(int* out);  // 0x4f8af0, 0x4f8b90, 0x4f8d70
    void GetSavedFilesPerPatrol(int idx);                           // 0x4f8f80
    int CheckDamageStatus(int* msg, CGameSimView* sim, int atSurface, bool* unused);    // 0x4f91d0
    void UpdateExamScore(CGameSimView* sim, bool ships);            // 0x4fa8e0
    void UpdateReports(int* state, CGameSimView* sim, float dt);    // 0x4fa9f0
    void PostLogMessage(const char* text, int cat, CGameSimView* sim, int idx, bool setVals, int* vals); void QueueMessage(int cat, int idx, long date, long time);   // 0x4efb40, 0x4ef9e0
    void LoadCareer(int idx, int mode);                             // 0x4fe8d0
    void SetDatesForCareer(int idx, int flag);                      // 0x4ff730
    // defined in SH3/Pages/PageLayout.cpp (thiscall: the callers load ecx = career)
    bool IsAbove5fd854();                                           // 0x47b600
    bool IsAbove5fd858();                                           // 0x47b620

    char _pad_00[0x30];
    float m_30[17];                                                 // +0x30  reload time per torpedo type
    float m_74[12];                                                 // +0x74
    CMsgList m_slots[6];                                            // +0xa4  CH, N, WP, RA, SN, UZO
    char _pad_ec[0x1bc380 - 0xec];
    CCrewModelNames m_crewModels[2];                                // +0x1bc380
    char _pad_1cc2e8[0x1cca2c - 0x1cc2e8];
    int m_subType;                                                  // +0x1cca2c  boat type of the new career (SubType)
    int m_subVersion;                                               // +0x1cca30  boat version (SubVersion)
    char _pad_1cca34[0x1cca84 - 0x1cca34];
    SCompartmentCfg m_comps[4][15];                                 // +0x1cca84  [boat type / campaign][compartment]
    float m_academyBonus;                                           // +0x1d98c4  AcademyBonus: renown for a passed academy exam
    char _pad_1d98c8[0x1d9900 - 0x1d98c8];
    int m_1d9900;                                                   // +0x1d9900  travel days of a transfer
    int m_1d9904;                                                   // +0x1d9904  days in port before the next patrol
    int m_1d9908;                                                   // +0x1d9908
    int m_1d990c;                                                   // +0x1d990c
    float m_1d9910;                                                 // +0x1d9910
    float m_1d9914;                                                 // +0x1d9914
    float m_renownStepCrew;                                         // +0x1d9918  [MEDALS_CREW] RenownStep
    float m_sunkInPatrol;                                           // +0x1d991c  SunkInPatrol
    float m_renownStep2ndClass;                                     // +0x1d9920  RenownStep2ndClass
    float m_sunkInPatrol1stClass;                                   // +0x1d9924  SunkInPatrol1stClass
    float m_sunkInPatrolGerman;                                     // +0x1d9928  SunkInPatrolGerman
    float m_sunkInPatrolKnights;                                    // +0x1d992c  SunkInPatrolKnights
    float m_1d9930;                                                 // +0x1d9930
    float m_1d9934;                                                 // +0x1d9934
    float m_1d9938;                                                 // +0x1d9938
    char _pad_1d993c[0x1d9944 - 0x1d993c];
    SPatrol* m_patrols[111];                                        // +0x1d9944  [career][0..m_nPatrols)
    int m_curPatrol;                                                // +0x1d9b00  number of the current patrol (1-based)
    int m_nPatrols;                                                 // +0x1d9b04
    float m_renownStep[4];                                          // +0x1d9b08  [PROMOTIONS] RenownStep%d
    CLogbook m_log;                                                 // +0x1d9b18  the career log book (gameinfo.h)
    SCareer* m_careers[111];                                        // +0x1d9b28  [career][patrol]
    int m_nCareerSlots;                                             // +0x1d9ce4
    int m_curCareer;                                                // +0x1d9ce8
    bool m_1d9cec;                                                  // +0x1d9cec
    char m_baseName[0x1d9cf7 - 0x1d9ced];                           // +0x1d9ced  (strcpy target; longer)
    bool m_1d9cf7;                                                  // +0x1d9cf7  date animation running
    char _pad_1d9cf8[0x1d9d04 - 0x1d9cf8];
    float m_sideRenown[3];                                          // +0x1d9d04  renown factor per unit side: NEUTRAL, ALLIED, AXIS
    float m_firstRankRenown;                                        // +0x1d9d10  FirstRankRenown
    float m_secondRankRenown;                                       // +0x1d9d14  SecondRankRenown
    float m_endCampaign;                                            // +0x1d9d18  EndCampaign
    char _pad_1d9d1c[0x1d9d6c - 0x1d9d1c];
    union {
        int m_tubeCounts[7];                                        // +0x1d9d6c  counts of the 7 lists below (copied to SCareer::m_448)
        struct { int m_fwdUpgrades, m_aftUpgrades; };               // +0x1d9d6c  ForeTubes, AftTubes
    };
    int m_foreTube[10];                                             // +0x1d9d88  (SCareer +0x464)
    int m_aftTubes[2];                                              // +0x1d9db0  (SCareer +0x48c)
    int m_foreResIntern[17];                                        // +0x1d9db8  (SCareer +0x494)
    int m_foreResExtern[8];                                         // +0x1d9dfc  (SCareer +0x4d8)
    int m_foreResExtra[2];                                          // +0x1d9e1c  (SCareer +0x4f8)
    int m_aftResIntern[2];                                          // +0x1d9e24  (SCareer +0x500)
    int m_aftResExtern[4];                                          // +0x1d9e2c  (SCareer +0x508)
    int m_flotSel;                                                  // +0x1d9e3c  index in m_flotList
    int m_1d9e40;                                                   // +0x1d9e40
    int m_yearIdx;                                                  // +0x1d9e44  g_startYear - 1939
    int m_1d9e48;                                                   // +0x1d9e48
    int m_base;                                                     // +0x1d9e4c  -1: no patrol yet
    double m_1d9e50;                                                // +0x1d9e50  DeparturePointLong
    double m_departurePointLat;                                     // +0x1d9e58  DeparturePointLat
    int m_1d9e60;                                                   // +0x1d9e60
    int m_boatType;                                                 // +0x1d9e64  8 / 9
    union {
        int m_equip[7];                                             // +0x1d9e68  [1..6]: equipment ids (M01, A01, A02, S01, S02, S03)
        struct { int _1d9e68a; int m_guns[6]; };                    // +0x1d9e6c  installed gun per mount
        struct { int _1d9e68b, _1d9e6c; int m_1d9e70, m_1d9e74, m_1d9e78, m_1d9e7c, m_1d9e80; };  // special crew counts
    };
    char _pad_1d9e84[0x1d9e90 - 0x1d9e84];
    union {
        int m_upgrades[12];                                         // +0x1d9e90  [0] engine, [1] hull, [2..7] special equipment, [10] ALB, [11] TAR
        struct { int m_engineLevel, m_hullLevel; };                 // +0x1d9e90  m_upgrades[0], [1]
        struct { int _1d9e90[10]; int m_1d9eb8[4]; };               // +0x1d9eb8  m_upgrades[10], [11], then gameinfo.h m_1d9ec0, m_1d9ec4 (its Serialize view)
    };
    char m_e0[2][0x100];                                            // +0x1d9ec8  E01/E02 of the career
    int m_compCrew[11][15];                                         // +0x1da0c8  crew record per compartment slot (-1: empty)
    bool m_1da35c;                                                  // +0x1da35c
    char _pad_1da35d[0x1da36c - 0x1da35d];
    CLogbook m_log2;                                                // +0x1da36c  log book (academy manual pages)
    bool m_1da37c;                                                  // +0x1da37c  quitting after the save
    char _pad_1da37d[0x1da380 - 0x1da37d];
    unsigned int m_lineColors[3];                                   // +0x1da380  [LINE_COLORS] ColorSelected, ColorNotSelectable, ColorOthers
    int m_onBoard[44];                                              // +0x1da38c  i if crew record i is assigned to a compartment (-1: not on board)
    unsigned char m_1da43c[0x1da447 - 0x1da43c];                    // +0x1da43c  (indexed by i / k in PageBarracks)
    bool m_1da447[11];                                              // +0x1da447
    bool m_1da452[0x1da463 - 0x1da452];                             // +0x1da452  (indexed by barracks item; SH3A-61: indices up to 43 reach m_1da463, alias them in the port)
    bool m_1da463[0x1da47e - 0x1da463];                             // +0x1da463  (indexed by category * 3 + item)
    bool m_1da47e;                                                  // +0x1da47e
    char _pad_1da47f[2];
    union {
        bool m_1da481[6];                                           // +0x1da481  (indexed by special type)
        struct { bool _1da481[3]; bool m_1da484; };                 // +0x1da484
    };
    char _pad_1da487[1];
    int m_nAces;                                                    // +0x1da488  basic.cfg [INIT] Nb (gameinfo.h; the aces page reads it as the last index)
    char _pad_1da48c[0x1fe9d0 - 0x1da48c];
    float m_openComp;                                               // +0x1fe9d0  [DAMAGE] OpenComp
    float m_partiallyOpenComp;                                      // +0x1fe9d4  PartiallyOpenComp
    float m_enclosedComp;                                           // +0x1fe9d8  EnclosedComp
    int m_flotList[10];                                             // +0x1fe9dc  (10, as gameinfo.h: SH3A-61)
    char _pad_1fea04[0x1fea58 - 0x1fea04];
    int m_1fea58;                                                   // +0x1fea58  menu to return to / patrol state
    bool m_1fea5c;                                                  // +0x1fea5c
    char _pad_1fea5d[0x1fea60 - 0x1fea5d];
    float m_1fea60;                                                 // +0x1fea60  patrol log fatigue accumulator
    bool m_1fea64;                                                  // +0x1fea64  qualification display mode
    char _pad_1fea65[0x1feab8 - 0x1fea65];
    int m_1feab8;                                                   // +0x1feab8
    float m_hull;                                                   // +0x1feabc
    char _pad_1feac0[0x1feaca - 0x1feac0];
    bool m_1feaca;                                                  // +0x1feaca
    char _pad_1feacb[0x1fead8 - 0x1feacb];
    int m_academyCourse;                                            // +0x1fead8
    int m_medalsInPatrol[7];                                        // +0x1feadc  SPatrol::m_5f1c of the current patrol
    int m_1feaf8;                                                   // +0x1feaf8
    char _pad_1feafc[4];
    bool m_1feb00;                                                  // +0x1feb00
    char _pad_1feb01[0x1ff910 - 0x1feb01];
    SAmmoType m_ammoTypes[11];                                      // +0x1ff910  [AMMO_TYPE%d]
    char _pad_1ffa70[0x1ffaf0 - 0x1ffa70];
    SEquipCat m_equipCats[7];                                       // +0x1ffaf0  [1..6]: the slots of m_equip
    char _pad_2018b0[0x2029b0 - 0x2018b0];
    union {
        SEquipCfg m_equipCfg[7];                                    // +0x2029b0  [EQUIP%d] (gameinfo.h m_equip)
        struct {
            char _u_2029b0[0x204cb8 - 0x2029b0];
            float m_engineFactor[(0x2083b4 - 0x204cb8) / 4];        // +0x204cb8
            float m_hullFactor[1];                                  // +0x2083b4
        };
    };
    char _pad_21aae8[0x225000 - 0x21aae8];
    SEquipCfg m_special[3];                                         // +0x225000  [SPECIAL%d]
    char _pad_22f518[0x236328 - 0x22f518];
    char m_subClassName[0x19];                                      // +0x236328  [PLAYER_SUBMARINE] ClassName
    char m_subName[0x236350 - 0x236341];                            // +0x236341
    int m_nFlotillas;                                               // +0x236350
    int m_nbFlotilla2;                                              // +0x236354  Flotilla.cfg NbFlotilla, read twice (gameinfo.h)
    SFlotilla m_flotillas[1];                                       // +0x236358
    char _pad_23db58[0x281358 - 0x23db58]; int m_flotillasByYear[10][11]; char _pad_281510[0x281834 - 0x281510];  // +0x281358  [year - 1939]: year, flotillas starting then (-1)
    int m_281834;                                                   // +0x281834  reset by the settings page
    bool m_281838;                                                  // +0x281838
};
ENG_ASSERT_OFFSET(CGameInfo, m_1d9930, 0x1d9930);
ENG_ASSERT_OFFSET(CGameInfo, m_1d9934, 0x1d9934);
ENG_ASSERT_OFFSET(CGameInfo, m_1d9938, 0x1d9938);
ENG_ASSERT_OFFSET(CGameInfo, m_1feab8, 0x1feab8);
ENG_ASSERT_OFFSET(CGameInfo, m_1da43c, 0x1da43c);
typedef CGameInfo CCareer;
// Note: cl lays out PageVideosettings::Message 0x471cd0's locals differently depending on this
// header's content; this set of checks was picked to keep it matched (rerun it after edits).
// It flips with the amount of member/offset-expression content (not plain typedefs): e.g. adding
// both SaveCareerSection and PlayerAwardMedals flipped it, removing any one check restored it, and
// the SCareer statistics fields flipped it back.  Comments and plain typedefs don't matter.
#define SH3_CHK_OFS(m, o) typedef char chk_CGameInfo_##m[(unsigned)&((CGameInfo*)0)->m == (o) ? 1 : -1]
SH3_CHK_OFS(m_crewModels, 0x1bc380); SH3_CHK_OFS(m_comps, 0x1cca84); SH3_CHK_OFS(m_curPatrol, 0x1d9b00); SH3_CHK_OFS(m_1d9cf7, 0x1d9cf7); SH3_CHK_OFS(m_aftResExtern, 0x1d9e2c);
SH3_CHK_OFS(m_base, 0x1d9e4c); SH3_CHK_OFS(m_equip, 0x1d9e68); SH3_CHK_OFS(m_guns, 0x1d9e6c);
SH3_CHK_OFS(m_1d9e80, 0x1d9e80); SH3_CHK_OFS(m_endCampaign, 0x1d9d18); SH3_CHK_OFS(m_1da35c, 0x1da35c);
SH3_CHK_OFS(m_departurePointLat, 0x1d9e58); SH3_CHK_OFS(m_log2, 0x1da36c); SH3_CHK_OFS(m_compCrew, 0x1da0c8); SH3_CHK_OFS(m_1da484, 0x1da484);
SH3_CHK_OFS(m_flotList, 0x1fe9dc); SH3_CHK_OFS(m_1feb00, 0x1feb00); SH3_CHK_OFS(m_equipCats, 0x1ffaf0);
SH3_CHK_OFS(m_hullFactor, 0x2083b4); SH3_CHK_OFS(m_special, 0x225000);
SH3_CHK_OFS(m_lineColors, 0x1da380); SH3_CHK_OFS(m_1da452, 0x1da452); SH3_CHK_OFS(m_1da463, 0x1da463); SH3_CHK_OFS(m_openComp, 0x1fe9d0);
SH3_CHK_OFS(m_engineFactor, 0x204cb8); SH3_CHK_OFS(m_nFlotillas, 0x236350); SH3_CHK_OFS(m_flotillas, 0x236358); SH3_CHK_OFS(m_281838, 0x281838);
SH3_CHK_OFS(m_1d9eb8, 0x1d9eb8); SH3_CHK_OFS(m_e0, 0x1d9ec8); SH3_CHK_OFS(m_subClassName, 0x236328);
#undef SH3_CHK_OFS
struct CMissionState {                                              // CGameSim::m_7ec: the CMisUnitsConfig (Mission/MisUnitsConfig.h; data view)
    bool PchLayoutPad();   // FITTED, never defined or called (Pages PCH heap layout, codegen-recipes 105); 0x4b5d20 is CMisUnitsConfig::AreObjectivesComplete (MisEvTrigObj.cpp)
    char _pad[0x30];
    bool m_30;                                                      // +0x30
};
class CGameSim : public sObject { public:    // `class` as game/scene.h (alias-decisions.md: CGameSim class key)
    struct { char _pad[0x30]; sObject* models; }* m_b4;            // +0x0b4  .models: the model library

    char _pad_0b8[0xcc - 0xb8];
    sCamera m_camera;                                               // +0x0cc
    char _pad_2a8[0x3d0 - 0x2a8];
    float m_3d0;                                                    // +0x3d0
    char _pad_3d4[0x79c - 0x3d4];
    int m_79c;                                                      // +0x79c
    char _pad_7a0[0x7e4 - 0x7a0];
    struct CMissionObjectives* m_7e4;                               // +0x7e4  objectives (+4; items +0x27f0, count +0x27f4)
    int m_7e8;                                                      // +0x7e8
    CMissionState* m_7ec;                                           // +0x7ec
    char _pad_7f0[0x7f8 - 0x7f0];
    sObject* m_7f8;                                                 // +0x7f8  UZO model library
    sObject* m_7fc;                                                 // +0x7fc  CH model library
    sObject* m_800;                                                 // +0x800  RA model library
    sObject* m_804;                                                 // +0x804  third interior model library
    char _pad_808[0x80c - 0x808];
    struct CPeriscopeState* m_80c;                                  // +0x80c  periscope (+0x94 float height, >= 0: raised)
    char _pad_810[0x824 - 0x810];
    float m_824;                                                    // +0x824  game time
    float m_828;                                                    // +0x828  game day
    char m_time[0x10];                                              // +0x82c  _SYSTEMTIME: current game date/time
    CCareer* m_career;                                              // +0x83c
    char _pad_840[0x900 - 0x840];
    int m_900;                                                      // +0x900  event camera mode
    float m_904;                                                    // +0x904
    char _pad_908[0x940 - 0x908];
    bool m_restartRequested;                                        // +0x940
    char _pad_941[0x94c - 0x941];

    CGameSim(char* (*getString)(int id));                           // 0x4daba0
    bool IsInRange(sObject* obj, bool career);                      // 0x4d7670
    sObject* CreateFigure(char* head, char* face, char* hat, char* extra,
                          char* body, char* hands);                 // 0x4d7ce0 (scene.cpp's name)
    void LoadScene(); void LoadMuseumScene();                       // 0x4d7fe0, 0x4d8a00
    void DrawMuseum();                                              // 0x4d90f0
};
int GetPlayerContactPlatform();                                                    // 0x4b27e0

// A slot of a model attached to a DMY_Soclu_* dummy (0x64 bytes).
struct CDummySlot {
    sAutoPointer dummy;         // +0x00
    sObject* object;            // +0x2c
    char model[0x64 - 0x30];    // +0x30  name of the attached model (empty: none)

    void Detach()
    {
        if (object) {
            if (object->parent)
                object->parent->RemoveChild(object, false, true);
            object->DeleteMe();
            object = NULL;
            model[0] = 0;
        }
    }
    void Clear()
    {
        dummy.Assign(NULL, NULL, NULL, 0);
        object = NULL;
        model[0] = 0;
    }
};

// Crew records (0xe4 bytes each; gameinfo.cpp loads them from CREW_MEMBER_%d, game/gameinfo_decls.h SCrewRec).
// (PageBarracks_ext.h's CCrewRec view merged here.)
struct SCrewRec {
    union {
        char model[0x38];       // +0x00  model name
        struct {
            char name[0x34];    // +0x00  "Name"
            int m_34;           // +0x34  "Index"
        };
    };
    int id;                     // +0x38  -1: empty
    float m_3c;                 // +0x3c  "Renown"
    int m_40;                   // +0x40  "Patrols"
    int m_44;                   // +0x44  "Type"
    int grade;                  // +0x48  (also the attach mode, 0..8)
    bool m_4c;                  // +0x4c
    char _pad_4d[3];
    float m_50;                 // +0x50  "Morale"
    float m_54;                 // +0x54  "Fatigue"
    int kind;                   // +0x58  2: not a model ("HealthStatus")
    bool m_5c;                  // +0x5c  "WasWounded"
    char _pad_5d[3];
    float m_exp;              // +0x60  "Experience"
    float m_64;                 // +0x64
    int count;                  // +0x68
    int list[13];               // +0x6c  list[0]: specialisation; list[4..12]: model parts
    float m_a0;                 // +0xa0
    int m_a4;                   // +0xa4
    int m_a8;                   // +0xa8
    bool m_ac;                  // +0xac
    char _pad_ad[3];
    int head;                   // +0xb0  crew model index
    int face;                   // +0xb4
    int m_b8;                   // +0xb8
    int extra;                  // +0xbc
    bool dressed;               // +0xc0
    char _pad_c1[3];
    int m_c4, m_c8, m_cc;       // +0xc4
    bool m_d0;                  // +0xd0
    bool quals[9];              // +0xd1  qualifications
    bool m_da[10];              // +0xda
};
typedef char chk_SCrewRec[sizeof(SCrewRec) == 0xe4 ? 1 : -1];
extern SCrewRec g_crew[];   // 0x5f6238
extern float g_playerExperience;    // 0x5f5fa8  [PLAYER] Experience (game/gameinfo_decls.h)

// Torpedo room / boat configuration per submarine type (game/gameinfo_decls.h SSubAmmoCfg,
// basic.cfg [SUBMARINE_AMMO%d], 0xa5c bytes).  Former views: CTorpRoomCfg (PageTorpedo_ext.h,
// CareerUtils.cpp, PageNetSession.cpp) and PageUboat.cpp's CUboatCfg.
struct SSubAmmoCfg
{
    int   m_type;                   // +0x000 "Type" (campaign mode)
    int   m_version;                // +0x004 "Version"
    int   m_foreTubes;              // +0x008 "ForeTubes"
    int   m_aftTubes;               // +0x00c "AftTubes"
    int   m_foreResIntern;          // +0x010 "ForeResIntern"
    int   m_foreResExtern;          // +0x014 "ForeResExtern"
    int   m_foreResExtra;           // +0x018 "ForeResExtra"
    int   m_aftResIntern;           // +0x01c "AftResIntern"
    int   m_aftResExtern;           // +0x020 "AftResExtern"
    int   m_nbYears;                // +0x024 "NbYears"
    float m_renown[10];             // +0x028 "Renown%d"
    char  m_snkMask[0x34];          // +0x050 "SNK_MASK"
    int   m_year[10];               // +0x084 "Year%d"
    int   m_foreTubeSlot[10][10];       // +0x0ac "ForeTube%d%d"
    int   m_aftTubesSlot[10][2];        // +0x23c "AftTubes%d%d"
    int   m_foreResInternSlot[10][17];  // +0x28c "ForeResIntern%d%d"
    int   m_foreResExternSlot[10][8];   // +0x534 "ForeResExtern%d%d"
    int   m_foreResExtraSlot[10][2];    // +0x674 "ForeResExtra%d%d"
    int   m_aftResInternSlot[10][2];    // +0x6c4 "AftResIntern%d%d"
    int   m_aftResExternSlot[10][4];    // +0x714 "AftResExtern%d%d"
    int   m_guns[10][7];            // +0x7b4 "Z01_%d%d" .. "S03_%d%d": [year][0] boat type, [1..6] equipment (-100: missing)
    int   m_upgrades[10][10];       // +0x8cc "<upgrade>_%d%d": [year][0] engine, [1] hull, [2..7] special equipment, [8..9] (-100: missing)
};
// (the offset checks also keep PageVideosettings::Message 0x471cd0 matched; see SH3_CHK_OFS)
typedef char chk_SSubAmmoCfg[sizeof(SSubAmmoCfg) == 0xa5c ? 1 : -1];
typedef char chk_SSubAmmoCfg_ofs[(unsigned)&((SSubAmmoCfg*)0)->m_snkMask == 0x50 && (unsigned)&((SSubAmmoCfg*)0)->m_year == 0x84
                                 && (unsigned)&((SSubAmmoCfg*)0)->m_guns == 0x7b4 && (unsigned)&((SSubAmmoCfg*)0)->m_upgrades == 0x8cc ? 1 : -1];
extern SSubAmmoCfg g_subAmmoCfg[12];        // 0x566a70 (the SH3 loops scan 12 entries)

// Dummy-slot tables (defined in Game.cpp).
extern CDummySlot g_SlotsCH_im[6];      // 0x5462b8
extern CDummySlot g_SlotsRA_cn[2];      // 0x546510
extern CDummySlot g_SlotsUZO12_p[12];   // 0x5465d8
extern CDummySlot g_SlotsUZO14[14];     // 0x546a88
