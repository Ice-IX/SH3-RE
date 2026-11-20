// gameinfo_decls.h -- declarations gameinfo.cpp needs from other parts of sh3.exe
// (piece E = the exe's own objects, other game-library TUs).  Layouts only as far as
// gameinfo.cpp observes them; names are descriptive guesses (sh3match infers the
// addresses from the relocations).
#ifndef GAME_GAMEINFO_DECLS_H
#define GAME_GAMEINFO_DECLS_H

#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"

#include "../MessageNet/IMessageNet.h"
#include "../SimData/SimData.h"
#include "../Utils/Utils.h"

// PAD(from, to): unknown bytes between two known member offsets (keeps the layouts exact).
#define PAD(from, to) char _pad_##from[(to) - (from)]

class CGameInfo;

// The player's submarine unit (CGameSimView::m_pPlayer); an sRuntimeInstance.
// SDepthInfo: m_depth + the unit's m_94 is the boat's vertical position (negative below the
// surface: > 0.1 counts as surfaced, < -15 / -17 trigger the depth reports); m_74 + m_94 >
// -1.2 is the periscope-depth test.  Units: scene units, presumably 10 m each as the scene
// coordinates elsewhere (then -1.2 = 12 m periscope depth, -15 / -17 = 150 / 170 m).
struct SDepthInfo { PAD(0, 0x74); float m_74; PAD(0x78, 0x80); float m_depth; };   // +0x80
struct SFloodArray { PAD(0, 0xb4); };
struct SFlood { int m_count; int *m_flags; PAD(8, 0x20); };
struct SFloodHolder { PAD(0, 0xb4); SFlood m_comp[2]; };   // +0xb4, stride 0x20
struct SDamageRec { PAD(0, 0x2c); sObject *m_parent; PAD(0x30, 0xa4); float *m_pDamage; PAD(0xa8, 0x134); int m_134; PAD(0x138, 0x13c); int m_13c; int _140; int m_144; int _148; int m_14c; int _150; int m_154; };
struct SDamageNode { PAD(0, 4); SDamageNode *next; PAD(8, 0xc); SDamageRec *m_rec; };
struct SHullInfo { PAD(0, 0xb4); float m_maxHull; float m_hull; PAD(0xbc, 0x170); int m_170; };
struct CPlayerUnit
{
    PAD(0, 0x28);
    SDepthInfo *m_pDepth;           // +0x28
    PAD(0x2c, 0x90);
    union {
        float m_pos[3];             // +0x90  world position (sObject::world.t)
        struct { float m_90; float m_94; float m_98; };
    };
    PAD(0x9c, 0xa0);
    sRuntimeInstance *m_pModel;     // +0xa0
    PAD(0xa4, 0x2bc);
    SDamageNode *m_damage;          // +0x2bc
    PAD(0x2c0, 0x494);
    SFloodHolder *m_flood;          // +0x494
    sRuntimeInstance *Inst() { return (sRuntimeInstance *)this; }
};

// Unit contacts (Mission/MisContacts.h sUnitContact), as far as gameinfo reads them.
struct SContact
{
    PAD(0, 4);
    SContact *next;                 // +0x04
    PAD(8, 0x38);
    char  m_pos[0x2c];              // +0x38  position (CEarthCoords)
    char  m_dir[0x98];              // +0x64
    int   m_type;                   // +0xfc   unit type (0..13 warships, 100..104 merchants, 300..306 aircraft)
    int   m_flags;                  // +0x100  "seen by" sensor flags (Sensors.h: 1 visual, 2 radar, 4 sonar, 8 hydrophone; the reports test & 0xf or & 1)
    PAD(0x104, 0x108);
    int   m_side;                   // +0x108
    PAD(0x10c, 0x110);
    bool  m_110;                    // +0x110
    PAD(0x111, 0x11c);
    int   m_11c;                    // +0x11c
    // Distance: sUnitContact::DistanceTo 0x4b2e40, declared on sUnitContact below (the definer's name, MisContacts.cpp)
};
struct sUnitContact; extern sUnitContact *g_pContactList;  // 0x554694 (MisContacts.cpp; read as SContact)

// The selected/source contact (Mission/MisSelection.cpp g_pSourceContact), only the
// chain gameinfo follows to the target's 3-D object.
struct SSourceTarget { PAD(0, 0x28); sObject *m_obj; };            // +0x28
struct SSourceView { PAD(0, 0x2c); SSourceTarget *m_target; };     // +0x2c
struct sUnitContact { PAD(0, 0xf8); SSourceView *m_view; float DistanceTo(class CEarthCoords *pos); };        // +0xf8; DistanceTo 0x4b2e40 (the declaration moved here from SContact: one member function declaration in the header as before, the thunk batch of gameinfo.cpp keeps its order)
extern sUnitContact *g_pSourceContact;  // 0x5547ec
extern sUnitContact *g_pOwnContact;    // 0x554698 (MisContacts.cpp; read as SContact)
bool IsBowAspect(class CEarthCoords *pos, float *dir, CEarthCoords *target, float angle);    // 0x490a70 (RadioReports.cpp)

// Log book entry with a text (Mission/Logging.h, derived from CLogEntry), 0x28 bytes.
class CLogEntry; class CLogText
{
public:
    CLogText(const char *text, const char *title, int categ, int date, int time, sAutoList **list);  // 0x4b79c0
    char _data[0x28];
};
// A destroyed unit of the patrol (list at CLogbookHolder+0x27f8).
struct SSunkUnit
{
    PAD(0, 4);
    SSunkUnit *next;                // +0x04
    PAD(8, 0xc);
    char      *m_name;              // +0x0c
    char      *m_class;             // +0x10
    int        m_tonnage;           // +0x14
    EUnitType  m_type;              // +0x18
    int        m_side;              // +0x1c
};
struct CLogbookHolder
{
    PAD(0, 0x30);
    bool       m_30;                // +0x30  (UpdateReports: one condition of report state 0x4d)
    bool       m_31;                // +0x31  patrol grid reached (RenownReachGridObjCompleted)
    bool       m_32;                // +0x32  patrol grid patrolled (RenownPatrolGridObjCompleted)
    PAD(0x33, 0x6c);
    int        m_6c;                // +0x6c  (CMisUnitsConfig; scene.h calls it m_nCampaignDay)
    PAD(0x70, 0x27f8);
    SSunkUnit *m_sunk;              // +0x27f8
    int        m_sunkCount;         // +0x27fc
    int        m_2800;              // +0x2800
    int        m_2804;              // +0x2804  tonnage tally used as the patrol tonnage when the player is side 2
    int        m_2808;              // +0x2808  the same for side 1
    class CLogbook *Log() { return (class CLogbook *)((char *)this + 0x27e8); }
};
// Score items of the naval academy exam (CGameSimView::m_7e4).
struct SExamItem { PAD(0, 0x20); int m_type; int m_score; };   // +0x20, +0x24
struct SExamHolder { PAD(0, 0x27ec); TVector<SExamItem *> m_items; };
// The simulation data (CSimData; platforms library at +0x40).
struct SSimDataView { PAD(0, 0x40); CPlatformsLibrary m_platforms; };
// CPlatform's tonnage (+0x24) and renown value (+0x28; the field is named m_tonnage, but
// every renown sum multiplies it, while the tonnage sums take m_24).
struct SPlatformView { PAD(0, 0x24); float m_24; float m_tonnage; };   // +0x24 tonnage, +0x28 renown value

// The patrol log book (Mission/Logging.cpp CLogbook; vtable 0x5237a4 has no destructor slot).
class CLogbook
{
public:
    int        m_nCount;            // +0x04
    int        m_08;                // +0x08
    sAutoList *m_pFirst;            // +0x0c
    CLogbook() { m_pFirst = 0; m_nCount = 0; m_08 = 0; }
    ~CLogbook()
    {
        while (m_pFirst)
            delete m_pFirst;
    }
    virtual void Load(const char *file, bool append);   // 0x4b7a80 (Logging.cpp's signature)
    virtual void Save(const char *file);                // 0x4b7ca0
    void Clear();                                   // 0x4b7a50
    void AddEntry(CLogEntry *e);                    // 0x4b7df0 (Logging.cpp's signature; callers cast their CLogText*)
};

// CMisUnitsConfig's virtuals (CGameSimView::m_7ec, Mission/MisUnitsConfig.h), up to slot 6.
class CUnitsConfigCalls
{
public:
    virtual void vf00();
    virtual void vf01();
    virtual void vf02();
    virtual void vf03();
    virtual void vf04();
    virtual void vf05();
    virtual void OnUnitDestroyed(void *unit, sObject *killer, int cause);   // [6] 0x4bb740
};
// The player's damage controller (sub-object {0, 0x2e7a6593} of the player unit, CGameInfo::m_281830).
struct SDamageCtl { PAD(0, 0x2c); sObject *m_parent; PAD(0x30, 0x130); void *m_unit; PAD(0x134, 0x2bc); SDamageNode *m_damage; };
// Damage zones of the player's boat (list g_FullSelNodes, node +0x14); children are zones too.
struct SZoneType { PAD(0, 8); int m_id; };
struct SDamageZone
{
    PAD(0, 8);
    SDamageZone **m_children;       // +0x08
    int        m_nChildren;         // +0x0c
    SZoneType *m_type;              // +0x10
    float      m_damage;            // +0x14
    int        m_kind;              // +0x18
    float      m_1c;                // +0x1c
};
struct SZoneNode { PAD(0, 4); SZoneNode *next; PAD(8, 0x14); SDamageZone *m_zone; };
extern sAutoList *g_FullSelNodes;   // 0x5547d4 (Mission/MisSelection.cpp; read as SZoneNode)
extern char g_reportIdx[200];       // 0x566898  zone type -> g_gaugeRecord index (-1: none); gameinfo.cpp's own name for it
#define g_566898 g_reportIdx
extern char g_566960[];             // 0x566960  equipment item -> g_gaugeRecord2 index (-1: none)
// The torpedo tube objects are the `dummy' pointers (the first member) of four of SH3/Game.cpp's UZO slot records
// (SH3/GameShared.h CDummySlot, 0x64 bytes; fableL4: views bound to the defining objects, same code)
struct CDummySlot { sAutoPointer dummy; char _rest[0x64 - sizeof(sAutoPointer)]; };
extern CDummySlot g_SlotsUZO12_p[12];   // 0x5465d8
extern CDummySlot g_SlotsUZO14[14];     // 0x546a88
#define g_546da8 g_SlotsUZO14[8].dummy      // 0x546da8  torpedo tube objects (boat type 8: bow)
#define g_546e70 g_SlotsUZO14[10].dummy     // 0x546e70  (boat type 8: stern)
#define g_5468f8 g_SlotsUZO12_p[8].dummy    // 0x5468f8  (other boats: bow)
#define g_54695c g_SlotsUZO12_p[9].dummy    // 0x54695c  (other boats: stern)
extern int g_5fd310;                // 0x5fd310  (SH3/Pages/PageBarracks_ext.h)
extern int g_5fd30c;                // 0x5fd30c
void UpdateCareerDate();            // 0x442a80 (SH3/Pages/CareerUtils.h)
// The object of library entry 0x226e57a4 (slot 3 returns its flag bytes).
class CLibFlagsObject
{
public:
    virtual void vf00();
    virtual void vf01();
    virtual void vf02();
    virtual char *GetFlags(unsigned int id, int a, int b);     // [3]
};

// The simulation front end (CGame::m_sim, CGame+0xd8).  Only the members gameinfo uses.
struct CGameSimView
{
    PAD(0, 0x20);
    sRuntimeInstance *m_20;         // +0x20  root of the simulation objects
    PAD(0x24, 0x7e4);
    SExamHolder *m_7e4;             // +0x7e4
    SSimDataView *m_simData;        // +0x7e8
    CLogbookHolder *m_7ec;          // +0x7ec  (log book at +0x27e8)
    PAD(0x7f0, 0x7f8);
    struct CPlayerUnit *m_pPlayer;  // +0x7f8
    PAD(0x7fc, 0x82c);
    _SYSTEMTIME m_time;             // +0x82c  current game date/time (16 bytes)
    CGameInfo *m_pGameInfo;         // +0x83c
    PAD(0x840, 0x948);
    char *(*m_getString)(int id);   // +0x948  string table lookup
};

// sh3.exe's game object (SH3/Game.h); gameinfo only reads m_sim.
class CGame
{
public:
    PAD(0, 0xd8);
    CGameSimView *m_sim;                // +0xd8
};
extern CGame *g_pGame;              // 0x5449b0

extern CIniFile g_MainCfg;          // 0x544698  main configuration ([PLAYER] Name ...)
extern char  g_PlayerName[0x31];    // 0x5f5f60  current player (career folder name)
extern int   g_PlayerRank;          // 0x5f5fa4
extern float g_playerExperience;    // 0x5f5fa8  [PLAYER] Experience
extern int   g_PlayerMedals[10];    // 0x5f6014..0x5f6038 (mirror of SCareer::m_420)
extern float g_PlayerRenown;              // 0x5f5fac
extern int   g_CampaignMode;        // 0x5f603c  boat type of the career ([PLAYER] SubmarineType: 0 II, 1 VII, 2 IX, 3 XXI, as SetCrewConfig picks the crew files)

// Crew records (G's .bss; SH3/Pages/PageBarracks_ext.h CSlotDef has the same layout).
struct SCrewRec
{
    char  name[0x34];               // +0x00  "Name" (0x31 read)
    int   m_index;                  // +0x34  "Index"
    int   id;                       // +0x38  "NrComp": compartment, -1: empty
    float m_renown;                 // +0x3c  "Renown"
    int   m_patrols;                // +0x40  "Patrols"
    int   m_type;                   // +0x44  "Type"
    int   m_grade;                  // +0x48  "Grad" 0..8
    bool  m_4c;                     // +0x4c
    float m_morale;                 // +0x50  "Morale"
    float m_fatigue;                // +0x54  "Fatigue"
    int   m_58;                     // +0x58  "HealthStatus"
    bool  m_wasWounded;             // +0x5c  "WasWounded"
    float m_exp;                    // +0x60  "Experience"
    int   m_rank;                   // +0x64  "Rank"
    int   m_nQual;                  // +0x68  "NrQual"
    int   m_qual[3];                // +0x6c  "Qualification%d"
    int   m_special;                // +0x78  "SpecialAbility"
    int   m_medalIdx[9];            // +0x7c  "MedalsInx%d"
    float m_hitPoints;              // +0xa0  "HitPoints"
    PAD(0xa4, 0xac);
    bool  m_ac;                     // +0xac
    PAD(0xad, 0xb0);
    int   m_head;                   // +0xb0  "HeadIdx"
    int   m_headTga;                // +0xb4  "HeadTgaIdx"
    int   m_body;                   // +0xb8  "BodyIdx"
    int   m_bodyTga;                // +0xbc  "BodyTgaIdx"
    bool  m_hasHelmet;              // +0xc0  "HasHelmet"
    int   m_helmet;                 // +0xc4  "HelmetIdx"
    int   m_helmetTga;              // +0xc8  "HelmetTgaIdx"
    int   m_voice;                  // +0xcc  "VoiceIdx"
    bool  m_prom;                   // +0xd0  "Prom"
    bool  m_medal[9];               // +0xd1  "Medal%d"
    bool  m_qualFlag[9];            // +0xda  "Qual%d"
    PAD(0xe3, 0xe4);
};
extern SCrewRec g_crew[];           // 0x5f6238  (121 records)
extern int g_nSeamen;               // 0x5fce04  crew of grade 0..2
extern int g_nPettyOfficers;        // 0x5fce00  grade 3..5
extern int g_nOfficers;             // 0x5fcdfc  grade 6..8

// Game event passed to CGameEventListener::OnEvent (as far as gameinfo reads it).
struct SEventTarget { PAD(0, 0xa0); void *m_a0; PAD(0xa4, 0x100); float m_100; float m_104; };
struct SEventSide { PAD(0, 0x5c); int m_side; };
struct SEventUnit { PAD(0, 0x130); SEventSide *m_side; };
struct SGameEvent { PAD(0, 0x44); SEventTarget *m_target; PAD(0x48, 0x58); SEventUnit *m_unit; };

// sh3.exe: date text and yyyymmdd / hhmmss of a file's last write time (0x4415e0).
bool GetFileWriteTime(HANDLE file, char *text, long *date, long *time);
extern float g_AcademyResults[5];        // 0x5fd314  naval academy exam results
extern bool  g_examPassed[5];       // 0x5fd328

// CareerUtils.cpp (SH3/Pages): moves the end location of patrol of the career to the
// new base when its flotilla relocated by the end date (with a message).
void UpdateFlotillaBase(int career, int patrol);    // 0x443250
// CareerUtils.cpp (SH3/Pages), as far as CGameInfo::LoadCareer uses them.
void FindCrewSlotForQual(int *comp, int *slot, int qual);  // 0x43df60  (-1/-1: not found)
void CheckEquipmentCrewSlot(int k);                 // 0x43e050  frees the crew slot of an absent M01..S03
void UpdateAvailableFlotillas();                    // 0x442980  fills CGameInfo::m_flotList for the date
void UpdateCareerAfterDays();                       // 0x442760
void UpdateCareerStatus();                          // 0x4412d0
void SaveCareer();                                  // 0x4416c0
// The controller answering message 0x95bc8d4 with its list of game event listeners.
struct IGameEventSource
{
    virtual void vf0();
    virtual void AddListener(class CGameEventListener *l);     // [1]
};

// sh3.exe career helpers (SH3/Pages, CareerUtils.cpp area; names invented).
void AdvanceCareerDays(int days);           // 0x445a60  moves the game date by days
void UpdateCareerAfterDays();               // 0x442760  (declared twice in this header; harmless)


// ---- configuration tables gameinfo.cpp fills from data\cfgasic.cfg etc. (CGameInfo::Init)
// Crew limits and versions of one submarine type ([SUBMARINE%d], 0xe0 bytes).
struct SSubmarineCfg
{
    int  m_nrMinOff;                // +0x00 "NrMinOff"
    int  m_nrMaxOff;                // +0x04 "NrMaxOff"
    int  m_nrMaxPO;                 // +0x08 "NrMaxPO"
    int  m_nrMinPO;                 // +0x0c "NrMinPO"
    int  m_nrMaxSeamen;             // +0x10 "NrMaxSeamen"
    int  m_nrMinSeamen;             // +0x14 "NrMinSeamen"
    int  m_nbVersion;               // +0x18 "NbVersion"
    int  m_version[6];              // +0x1c "Version%d"
    char m_name[6][0x14];           // +0x34 "Name%d" (gi6: sh3.exe 0x4f66e2 writes Name%d at +0x34 + i*0x14)
    // (+0xac: m_name ends where m_year starts; no pad)
    int  m_year[6];                 // +0xac "Year%d"
    int  m_month[6];                // +0xc4 "Month%d"
    int  m_daysSpentInBase;         // +0xdc "DaysSpentInBase"
};
extern SSubmarineCfg g_submarineCfg[4];     // 0x5fd330
// Torpedo room / boat configuration per submarine type ([SUBMARINE_AMMO%d], 0xa5c bytes).
struct SSubAmmoCfg
{
    int   m_type;                   // +0x000 "Type"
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
    int   m_guns[10][7];            // +0x7b4 "Z01_%d%d" .. "S03_%d%d" (-100: missing)
    int   m_upgrades[10][10];       // +0x8cc "<upgrade>_%d%d" (-100: missing)
};
extern SSubAmmoCfg g_subAmmoCfg[12];        // 0x566a70 (12 records: the range to 0x56e6c0 holds exactly 12 and no padding)
extern int   g_maxAmmoPerSlot[4];           // 0x566a2c [SUBMARINE_AMMOLIMITS%d] "MaxAmmoPerSlot"
extern int   g_shellSlots[12];              // 0x566a3c [SUBMARINE_AMMO%d] "ShellSlots" (one per g_subAmmoCfg record)
extern int   g_crewIdentity[4 * 0x79];      // 0x56e780 (i at init; the range to 0x56ef10 is four times 0x79 ints)
struct SFatigueCoef { float m_regular[2]; float m_specific[2]; float m_badWeather[2]; };
extern SFatigueCoef g_fatigueCoef[12];      // 0x56ef10 [FATIGUE_COEF] "RegularFactor%d0" ...
extern int   g_compNumberOfCrew[13];        // 0x56f030 [COMPARTMENT] "NumberOfCrew%d"
extern float g_compInterval1[13];           // 0x56f064 "Interval1_%d"
extern float g_compInterval2[13];           // 0x56f098 "Interval2_%d"
extern float g_compInterval3[13];           // 0x56f0cc "Interval3_%d"
// [CREW_%d] per crew grade (9)
extern float g_crewMoraleStep[9];           // 0x56f100 "MoraleStep"
extern float g_crewFatigueStep[9];          // 0x56f124 "FatigueStep"
extern float g_crewMoraleMin[9];            // 0x56f148 "MoraleMin"
extern float g_crewMoraleMax[9];            // 0x56f16c "MoraleMax"
extern float g_crewFatigueMin[9];           // 0x56f190 "FatigueMin"
extern float g_crewFatigueMax[9];           // 0x56f1b4 "FatigueMax"
extern float g_crewCoefMorale[9];           // 0x56f1d8 "CoefMorale"
extern float g_crewCoefFatigue[9];          // 0x56f1fc "CoefFatigue"
extern float g_crewQualEffect[9];           // 0x56f220 "QualEffect"
extern float g_crewHp[9];                   // 0x56f244 "Hp"
extern float g_crewWounded[9];              // 0x56f268 "Wounded"
extern float g_crewDead[9];                 // 0x56f28c "Dead"
extern float g_crewSunkShips[9];            // 0x56f2b0 "SunkShips"
extern float g_crewTorpedoImpact[9];        // 0x56f2d4 "TorpedoImpact"
extern float g_crewExperience[9];           // 0x56f2f8 "Experience"
struct SAwardedMedal { int m_idx, m_cantity; };
struct SCareerMedals; extern SCareerMedals g_5f5fc8;    // 0x5f5fc8 (gameinfo.cpp): g_daysAtBase, then the nine awarded medals: one object (the array is not 8-aligned)
#define g_awardedMedals ((SAwardedMedal *)((char *)&g_5f5fc8 + 4))    // 0x5f5fcc medals.cfg [AWARDED_MEDAL_%d]
struct SEquipItem { int m_idx, m_idxVersion, m_cantity; };
extern SEquipItem g_equipment[20];          // 0x5f6058 submarine.cfg [EQUIPMENT_%d]
extern SEquipItem g_weapons[20];            // 0x5f6148 submarine.cfg [WEAPON_%d]
extern bool  g_gameInfoInit;                // 0x5fd910 (set at the end of CGameInfo::Init)

#endif
