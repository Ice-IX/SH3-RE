// gameinfo.h -- CGameInfo: the career / patrol / crew / renown / message state of the game
// (gameinfo.cpp, sh3.exe 0x4db650-0x50039f).  Reconstructed; names are guesses, offsets
// come from the code.  The object is huge (0x281840 bytes) and lives inside the
// simulation front end (CGameSim::m_pGameInfo).
#ifndef GAME_GAMEINFO_H
#define GAME_GAMEINFO_H

#include "gameinfo_types.h"

using MsgNet::SIDNet;
using MsgNet::IBaseObject;
using MsgNet::IMessage;
using MsgNet::IMessenger;
using MsgNet::CMessage;
using MsgNet::ISaveLoad;

#define IID_ISAVELOAD   0xdc4d7b64
#define IID_IMESSAGE    0xef92d140

// ------------------------------------------------------------------ crew message records
// One pending crew/radio message (sAutoList node, vtable 0x52dea8, 0xbd8 bytes).
// Templates are read from data\cfg\Message_XX.cfg, pending ones are saved per category
// next to the save game (.hlm .nav .wea .rad .son .wat = categories 0..5: helm, navigation, weapons, radio, sonar, watch).
struct CMsgRecord : public sAutoList
{
    int   m_id;                     // +0x0c  "MsgId"
    float m_priority;               // +0x10  "Priority"
    float m_timeout;                // +0x14  "Timeout" (minutes of game time)
    int   m_nParams;                // +0x18  "NbParam"
    int   m_param[7];               // +0x1c  "Param%d": number of ogg variants of param %d
    char  m_ogg[7][7][0x3c];        // +0x38  "MsgOgg%d%d"
    int   m_val[7];                 // +0xbb4 "Val%d"
    long  m_date;                   // +0xbd0 "CrtDate"
    long  m_time;                   // +0xbd4 "CrtTime"

    CMsgRecord() : sAutoList(0) { m_priority = 100.0f; m_timeout = 0; }
    virtual ~CMsgRecord() {}
    virtual unsigned int GetClassID() { return 0xffffffff; }
    virtual bool IsKindOf(unsigned int id) { return id == 0xffffffff || sVirtual::IsKindOf(id); }
};
ENG_ASSERT_SIZE(CMsgRecord, 0xbd8);

// Priority-sorted list of pending messages of one category (vtable 0x52debc).
class CMsgList
{
public:
    int         m_count;            // +0x04
    CMsgRecord *m_head;             // +0x08

    CMsgList() { m_head = 0; m_count = 0; }
    ~CMsgList();                                        // inline, gameinfo.cpp (after RemoveAll)

    virtual void Load(const char *file, int cat);       // 0x4e46b0
    virtual void Save(const char *file, int cat);       // 0x4dbae0

    void RemoveAt(int idx);                             // 0x4db9b0
    void RemoveAll();                                   // 0x4dba00
    CMsgRecord *GetActive(CGameSim *sim, int idx);      // 0x4dba50
    void Insert(CMsgRecord *rec, long date, long time); // 0x4e45e0
};

// --------------------------------------------------------------- CGameInfo's own message
// 0x2c bytes, vtables 0x52ed64 (IBaseObject) / 0x52ecf8 (IMessage).
class CGameInfo;
class CGameInfoMsg : public CMessage
{
public:
    SIDNet     m_id;                // +0x24
    CGameInfo *m_owner;             // +0x28

    CGameInfoMsg(CGameInfo *owner, bool bStatic);       // 0x4e41f0
    virtual ~CGameInfoMsg()                             // 0x4e42a0 (??_G 0x4e4280)
    {
        MsgNet::GetDefaultIDManager()->ReleaseID(m_id);
        m_id.SetNil();
    }

    virtual void *GetInterface(unsigned int iid, unsigned short role);  // 0x4db940
    virtual unsigned short GetObjectType() { return 0x892e; }           // 0x4e4260
    virtual SIDNet &GetID() { return m_id; }                            // 0x4e4270
    virtual unsigned int GetPhysicalDest() { return 2; } virtual void Serialize(MsgNet::CMsgStream *) {}   // ICF 0x412db0 (vftable 0x52ecf8 slot 1, the CPageNetObject body) / 0x516bd0
    virtual bool OnReceive(IMessenger *messenger);                      // 0x4e43d0
};

#include "../SH3Collisions/Explosive.h"   // IExplosive: second base of CGameInfo (vtable 0x523490, emitted with sh3.exe's TU at 0x46bc80)
// ------------------------------------------------------------------------- patrols
// A ship sunk in a patrol (0x40 bytes; Patrols.cfg ShipSunkName/ClassName/Tonnage%d).
struct SSunkShip
{
    char  m_name[0x1e];             // +0x00
    char  m_class[0x1e];            // +0x1e
    float m_tonnage;                // +0x3c
};

// One patrol of a career (0x6dd8 bytes; CGameInfo::m_patrols[career][idx]).
// One [PATROL %03d] section of Patrols.cfg (SavePatrolsSection / ReadPatrolsFile).
struct SPatrol
{
    union {
        int   m_dates[18];          // +0x000  the 18 ints below as one array (ReInitPatrol, ReadPatrolsFile)
        struct {
            int m_patrolNumber;     // +0x000  PatrolNumber
            int m_startYear;        // +0x004  StartYear
            int m_startMonth;       // +0x008
            int m_startDay;         // +0x00c
            int m_startHour;        // +0x010
            int m_startMin;         // +0x014
            int m_endYear;          // +0x018  EndYear
            int m_endMonth;         // +0x01c
            int m_endDay;           // +0x020
            int m_endHour;          // +0x024
            int m_endMin;           // +0x028
            int m_realYear;         // +0x02c  RealYear
            int m_realMonth;        // +0x030
            int m_realDay;          // +0x034
            int m_realHour;         // +0x038
            int m_realMin;          // +0x03c
            int m_startLocation;    // +0x040  StartLocation
            int m_endLocation;      // +0x044  EndLocation
        };
    };
    int   m_subType;                // +0x048  -1  SubType
    int   m_subVersion;             // +0x04c  -1  SubVersion
    char  m_subName[0x14];          // +0x050  SubName
    char  m_patrolArea[0x0c];       // +0x064  PatrolArea
    union {
        int   m_sunkTotals[6];      // +0x070  the six totals below as one int array (ReInitPatrol clears it)
        struct {
            float m_tonnage;        // +0x070  tonnage sunk (TonnageSunk)
            float m_merchantTonnageSunk;    // +0x074  MerchantTonnageSunk
            float m_warshipTonnageSunk;     // +0x078  WarshipTonnageSunk
            int   m_kills;          // +0x07c  ShipsSunkNb (entries of m_sunkShips)
            int   m_merchantShipsSunkNb;    // +0x080  MerchantShipsSunkNb
            int   m_warShipsSunkNb;         // +0x084  WarShipsSunkNb
        };
    };
    int   m_warShipsSunkByClass[14];    // +0x088  warships sunk per class (PatrolCraftSunkNb .. AuxiliaryCruiserSunkNb)
    int   m_warShipsSide[14][20];   // +0x0c0  -100  WarShipsSide%d_%d (the side of each warship sunk, index of m_sideRenown)
    PAD(0x520, 0x570);
    char  m_classNameWarShips[14][20][30];  // +0x570  ClassNameWarShips%d_%d
    PAD(0x2640, 0x2898);
    bool  m_completedPatrol;        // +0x2898  CompletedPatrol
    bool  m_reachGridObjCompleted;  // +0x2899  ReachGridObjCompleted
    bool  m_patrolGridObjCompleted; // +0x289a  PatrolGridObjCompleted
    PAD(0x289b, 0x289c);
    int   m_merchantShipsSunkByClass[4];    // +0x289c  merchants sunk per class (SupplyShipNb .. TroopTransportNb)
    int   m_merchantShipsSide[4][20];       // +0x28ac  MerchantShipsSide%d_%d
    char  m_classNameMerchant[4][20][30];   // +0x29ec  ClassNameMerchant%d_%d
    int   m_aircraftDownByClass[7]; // +0x334c  aircraft shot down per class (FighterAircraftNb .. AirENVIRONMENTALNb)
    int   m_aircraftSide[7][20];    // +0x3368  AircraftSide%d_%d
    char  m_classNameAircraft[7][20][30];   // +0x3598  ClassNameAircraft%d_%d
    SSunkShip m_sunkShips[100];     // +0x4600  ships sunk in the patrol
    int   m_planesDownAndCasualties[7]; // +0x5f00  PlanesDownNb, OffDead, PODead, SeamenDead, OffWounded, POWounded, SeamenWounded
    int   m_nbMedals[7];            // +0x5f1c  NbMedals2ndCross, 1stCross, German, Knights, Front, Uboat, Wounded
    int   m_promotionsNb;           // +0x5f38  PromotionsNb
    int   m_flotilla;               // +0x5f3c  Flotilla (string id)
    bool  m_assignQual;             // +0x5f40  AssignQual
    PAD(0x5f41, 0x5f44);
    float m_hullIntegrity;          // +0x5f44  100  HullIntegrity
    float m_renown;                 // +0x5f48  renown earned in the patrol (DeltaRenown)
    char  m_desc[0x614c - 0x5f4c];  // +0x5f4c  mission description
    char  m_saves[100][0x20];       // +0x614c  save game names of the patrol

    int   m_nSaves;                 // +0x6dcc  NbSaves (entries of m_saves)
    bool  m_changedRank;            // +0x6dd0  ChangedRank
    PAD(0x6dd1, 0x6dd4);
    int   m_nbDaysInBase;           // +0x6dd4  NbDaysInBase
};
ENG_ASSERT_ARCH(sizeof(SPatrol), 0x6dd8, 0x6dd8);

// One flotilla of a career (Careers.cfg Flotilla%d, ...InFlotilla%d), 0x14 bytes.
struct SCareerFlotilla
{
    int m_flotilla;                 // +0x00  Flotilla%d
    int m_nbPatrolsInFlotilla;      // +0x04  NbPatrolsInFlotilla%d
    int m_startYearInFlotilla;      // +0x08  StartYearInFlotilla%d
    int m_startMonthInFlotilla;     // +0x0c  StartMonthInFlotilla%d
    int m_startDayInFlotilla;       // +0x10  StartDayInFlotilla%d
};

// One record of Careers.cfg per patrol (0x5d0 bytes); [CAREER %03d] keys in the comments.
struct SCareer
{
    union {
        int    m_counters[22];      // +0x000  CareerNumber .. AuxiliaryCruiserSunk below as one int array (the reset, the loaders)
        struct {
            int    m_careerNumber;          // +0x000  CareerNumber
            int    m_patrols;               // +0x004  Patrols
            float  m_tonnageSunk;           // +0x008  TonnageSunk
            float  m_merchantTotalTonnage;  // +0x00c  MerchantTotalTonnage
            float  m_warshipsTotalTonnage;  // +0x010  WarshipsTotalTonnage
            int    m_shipsSunkNb;           // +0x014  ShipsSunkNb
            int    m_merchantTotalShipsSunk;    // +0x018
            int    m_warshipsTotalShipsSunk;    // +0x01c
            int    m_patrolCraftSunk;       // +0x020
            int    m_corvetteSunk;          // +0x024
            int    m_frigateSunk;           // +0x028
            int    m_destroyerEscortSunk;   // +0x02c
            int    m_destroyerSunk;         // +0x030
            int    m_mineSweeperSunk;       // +0x034
            int    m_lightCruiserSunk;      // +0x038
            int    m_heavyCruiserSunk;      // +0x03c
            int    m_escortCarrierSunk;     // +0x040
            int    m_aircraftCarrierSunk;   // +0x044
            int    m_battleCruiserSunk;     // +0x048
            int    m_battleShipSunk;        // +0x04c
            int    m_mineLayingShipSunk;    // +0x050
            int    m_auxiliaryCruiserSunk;  // +0x054
            int    m_planesDownNb;          // +0x058  PlanesDownNb
            int    m_nbFlot;                // +0x05c  NbFlot
            SCareerFlotilla m_flotillas[10];    // +0x060
        };
    };
    char   m_name[0x20];            // +0x128  player name (PlayerName)
    int    m_rank;                  // +0x148  (10 after a reset) (PlayerRank)
    int    m_startCrtDate[6];       // +0x14c  StartMonth, StartDay, StartYear, CrtMonth, CrtDay, CrtYear
    int    m_crtFlotilla;           // +0x164  (-1 after a reset) (CrtFlotilla)
    int    m_crtBase;               // +0x168  CrtBase
    int    m_crtPort;               // +0x16c  CrtPort
    double m_departurePointLong;    // +0x170  DeparturePointLong
    double m_departurePointLat;     // +0x178  DeparturePointLat
    union {
        int    m_departurePointHeadingBits; // +0x180  the heading as an int (ReInitCareerRecord clears it, the career
                                            //         copies move it, CareerUtils reads it through a float cast)
        float  m_departurePointHeading; // +0x180  DeparturePointHeading
    };
    char   m_portName[0x32];        // +0x184  PortName
    PAD(0x1b6, 0x1b8);
    int    m_offDead;               // +0x1b8  OffDead
    int    m_poDead;                // +0x1bc  PODead
    int    m_seamenDead;            // +0x1c0  SeamenDead
    int    m_subType;               // +0x1c4  (-1 after a reset) (SubType)
    int    m_subVersion;            // +0x1c8  (-1 after a reset) (SubVersion)
    char   m_e0[2][0x100];          // +0x1cc  E0%d (E01, E02; "NULL" after a reset)
    union {
        int    m_boatConfig[19];    // +0x3cc  the 19 keys below as one array (-1 after a reset)
        struct {
            int    m_z01[7];        // +0x3cc  keys Z01 M01 A01 A02 S01 S02 S03
            int    m_upg[10];       // +0x3e8  keys SuperChargerUpg .. RadarCoatingsUpg
            int    m_albTar[2];     // +0x410  keys ALB TAR
        };
    };
    union {
        int    m_renownBits;        // +0x418  Renown as an int (the reset clears it as one)
        float  m_renown;            // +0x418  Renown
    };
    float  m_experience;            // +0x41c  Experience
    int    m_medals[10];            // +0x420  (-1 after a reset; mirrored in g_PlayerMedals) (Medal%d)
    union {
        int    m_tubeCounts[7];     // +0x448  the seven counts below as one array (-1 after a reset; CGameInfo::m_tubeCounts)
        struct {
            int    m_foreTubes;     // +0x448  ForeTubes
            int    m_aftTubes;      // +0x44c  AftTubes
            int    m_foreResIntern; // +0x450  ForeResIntern
            int    m_foreResExtern; // +0x454  ForeResExtern
            int    m_foreResExtra;  // +0x458  ForeResExtra
            int    m_aftResIntern;  // +0x45c  AftResIntern
            int    m_aftResExtern;  // +0x460  AftResExtern
        };
    };
    // Per-slot values of the counts above (keys ForeTube%d, AftTubes%d, ForeResIntern%d, ...;
    // -1 when absent). The m_...Slot names avoid clashing with the count keys.
    int    m_foreTubeSlot[10];      // +0x464  ForeTube%d
    int    m_aftTubesSlot[2];       // +0x48c  AftTubes%d
    int    m_foreResInternSlot[17]; // +0x494  ForeResIntern%d
    int    m_foreResExternSlot[8];  // +0x4d8  ForeResExtern%d
    int    m_foreResExtraSlot[2];   // +0x4f8  ForeResExtra%d
    int    m_aftResInternSlot[2];   // +0x500  AftResIntern%d
    int    m_aftResExternSlot[4];   // +0x508  AftResExtern%d
    float  m_equipment[44];         // +0x518  keys AttackPeriscope .. Hydrophones_Receivers
    bool   m_finished;              // +0x5c8  Finished
    bool   m_warOver;               // +0x5c9  WarOver
    PAD(0x5ca, 0x5d0);
};
ENG_ASSERT_ARCH(sizeof(SCareer), 0x5d0, 0x5d0);
// ------------------------------------------------- crew models and boat configuration (basic.cfg)

// Head model files of a crew nationality folder (data/Crew/Head/...).
struct SHeadSet
{
    int  m_nNations;                // +0x0000  nation folders of data/Crew/Head/OFF|POS
    int  m_nHeadTga[20];            // +0x0004
    char m_headDat[20][100];        // +0x0054
    char m_helmetDat[20][100];      // +0x0824
    char m_hphonesDat[20][100];     // +0x0ff4
    char m_casketDat[2][100];       // +0x17c4
    char m_headTga[20][10][100];    // +0x188c
    char m_helmetTga[20][100];      // +0x66ac
    char m_hphonesTga[20][100];     // +0x6e7c
    char m_casketTga[2][100];       // +0x764c
    char m_dat[2][100];             // +0x7714  [officer] head model
    int  m_nTga[2];                 // +0x77dc
    char m_tga[2][10][100];         // +0x77e4
};
ENG_ASSERT_ARCH(sizeof(SHeadSet), 0x7fb4, 0x7fb4);

// The (nation, head) pairs of a head set in use (0x3cc bytes; CPageBarracks picks the heads of new crew
// members outside them).
struct SHeadPool
{
    int  m_nation[121];             // +0x000
    int  m_head[121];               // +0x1e4
    int  m_n;                       // +0x3c8
};
ENG_ASSERT_ARCH(sizeof(SHeadPool), 0x3cc, 0x3cc);

// One compartment of a boat type: a "Comp%d" record of a [SUBMARINE%d] section of basic.cfg
// (0x370 bytes).  m_slots are the crew slot ids of the compartment (the value of the key named
// by m_subs[j]); FindMedal/LoadCareer/Serialize/CheckDamageStatus use m_slots, m_count and
// m_timeRecovery (the old SMedalGroup view framed these records 0x2f4 bytes late).
struct SCompartmentCfg
{
    int   m_type;                   // +0x000  "Comp%d"  compartment type (row of the slot table)
    char  m_subs[15][0x32];         // +0x004  "Subs%d%d"
    PAD(0x2f2, 0x2f4);
    int   m_slots[15];              // +0x2f4  [<Subs%d%d>]
    int   m_count;                  // +0x330  "Nb%d"
    int   m_timeRecovery[15];       // +0x334  "TimeRecovery%d%d" (days of leave)
};
ENG_ASSERT_ARCH(sizeof(SCompartmentCfg), 0x370, 0x370);

// [TORPEDO_TYPE%d] of basic.cfg (0x18 bytes).
struct STorpedoType
{
    int   m_idx, m_year, m_month;   // "Idx" "Year" "Month"
    int   m_prototypeYear;          // "PrototypeYear"
    int   m_prototypeMonth;         // "PrototypeMonth"
    float m_renown;                 // "Renown"
};

// [CONING_TYPE%d] of basic.cfg (0xdc bytes).
struct SConingType
{
    int   m_idx, m_year, m_month;   // +0x00 "Idx" "Year" "Month"
    int   m_subNb;                  // +0x0c "SubNb"
    struct { int m_type, m_version; } m_subs[20];   // +0x10 "SubType%d" "SubVersion%d"
    int   m_unused_b0;              // +0xb0  not read or written by name: sh3.exe's three +0xb0 displacements into
                                    //        m_coningTypes (0x45ecfd, 0x45f5bc, 0x45f5dd) are m_guns[i - 1], i >= 1
    int   m_guns[6];                // +0xb4 "M01" "A01" "A02" "S01" "S02" "S03" (-100: none)
    PAD(0xcc, 0xd8);
    float m_renown;                 // +0xd8 "Renown"
};
ENG_ASSERT_ARCH(sizeof(SConingType), 0xdc, 0xdc);

// [AMMO_TYPE%d] of basic.cfg (0x20 bytes).
struct SAmmoType
{
    int   m_idx, m_year, m_month;   // "Idx" "Year" "Month"
    int   m_ap, m_he, m_aa, m_ss;   // "AP" "HE" "AA" "SS" (0: missing)
    float m_renown;                 // "Renown"
};

// [Z01] [M01] [A01] [A02] [S01] [S02] [S03] gun sections of basic.cfg (0x440 bytes).
struct SGunCfg
{
    int   m_nbGuns;                 // +0x000 "NbGuns"
    int   m_daysSpent;              // +0x004 "DaysSpent"
    int   m_idx[20];                // +0x008 "Idx%d"
    char  m_dummy[20][50];          // +0x058 "Dummy%d"
};
ENG_ASSERT_ARCH(sizeof(SGunCfg), 0x440, 0x440);

// [EQUIP%d] / [SPECIAL%d] sections of basic.cfg (0x3708 bytes).
struct SEquipCfg
{
    int   m_nb;                     // +0x0000 "Nb"
    int   m_daysSpent;              // +0x0004 "DaysSpent"
    int   m_nameIdx[20];            // +0x0008 "NameIdx%d"
    int   m_year[20];               // +0x0058 "Year%d"
    int   m_month[20];              // +0x00a8 "Month%d"
    int   m_nbSub[20];              // +0x00f8 "NbSub%d"
    int   m_sub[20][10];            // +0x0148 "Sub%d%d"
    int   m_vers[20][10];           // +0x0468 "Vers%d%d" (-1: missing)
    float m_renown[20];             // +0x0788 "Renown%d"
    char  m_name[20][20][30];       // +0x07d8 "Name%d%d" / "Name%d"
    float m_value[20];              // +0x36b8 "SpeedBoost%d" (EQUIP0) / "Energy%d" (EQUIP1)
};
ENG_ASSERT_ARCH(sizeof(SEquipCfg), 0x3708, 0x3708);

// Per starting date of a flotilla (Flotilla.cfg, 0x58 bytes).
struct SFlotillaSub
{
    int   m_typeSub;                // "TypeSub%d%d"
    int   m_versionSub;             // "VersionSub%d%d"
    int   m_t[2][10];               // "T%d_%d%d%d" (.., 0) / (.., 1)
};

// One flotilla of Flotilla.cfg (0x7800 bytes, CGameInfo::m_flotillas).
struct SFlotillaCfg
{
    int    m_flotilla;              // +0x0000 "Flotilla%d"
    int    m_to;                    // +0x0004 "TO%d"
    int    m_nbDate;                // +0x0008 "NbDate%d" (Init stores it here, sh3.exe 0x4f528f; the Date/Month/Starting count)
    int    m_nbStartingDate;        // +0x000c "NbStartingDate%d" (sh3.exe 0x4f5266)
    char   m_emblem[0x100];         // +0x0010 "Emblem%d"
    int    m_iNbName;               // +0x0110 "iNbName%d%d" (of the last starting date)
    char   m_name[10][50][10];      // +0x0114 "Name%d%d%d"
    int    m_date[10];              // +0x149c "Date%d%d"
    bool   m_starting[10];          // +0x14c4 "Starting%d%d"
    PAD(0x14ce, 0x14d0);
    int    m_month[10];             // +0x14d0 "Month%d%d"
    float  m_playerStartRenown[10]; // +0x14f8 "PlayerStartRenown%d%d"
    int    m_nbBases;               // +0x1520 "NbBases%d"
    int    m_base[10];              // +0x1524 "Base%d_%d"
    int    m_date0[10];             // +0x154c "Date%d_%d_0"
    int    m_month0[10];            // +0x1574 "Month%d_%d_0"
    int    m_date1[10];             // +0x159c "Date%d_%d_1"
    int    m_month1[10];            // +0x15c4 "Month%d_%d_1"
    PAD(0x15ec, 0x15f0);
    double m_departurePointLong[10];    // +0x15f0 "DeparturePointLong%d_%d"
    double m_departurePointLat[10];     // +0x1640 "DeparturePointLat%d_%d"
    float  m_heading[10];           // +0x1690 "Heading%d_%d"
    int    m_nbUboats;              // +0x16b8 "NbUboats%d"
    int    m_uboat[4];              // +0x16bc "Uboat%d_%d"
    char   m_months[10][12][4][5][10];  // +0x16cc "<Jan..Dec>%d%d%d%d"
    SFlotillaSub m_subs[10];        // +0x748c
    PAD(0x77fc, 0x7800);
};
ENG_ASSERT_ARCH(sizeof(SFlotillaCfg), 0x7800, 0x7800);

// ------------------------------------------------------------------------- CGameInfo
class CGameInfo : public CMessage, public IExplosive, public ISaveLoad
{
public:
    CGameInfoMsg *m_pMsg;           // +0x2c
    union {
        float  m_compState[12];     // +0x30  per compartment: its efficiency (CPageBarracks::GetSkill; UpdateReports: any
                                    //        < 0.33 drops time compression; PageTorpedo divides reload times by it)
        int    m_compStateInts[11]; // +0x30  int view: the constructor zeroes 11 of them as ints
    };
    float      m_radioSkill[3];     // +0x60  the radio operators' skills (CPageBarracks::RadioSkill)
    float      m_sonarSkill[2];     // +0x6c  the sonar operators' skills (CPageBarracks::SonarSkill)
    union {
        float  m_compSkill[12];     // +0x74  per compartment: the skill value GetSkill stores with it (the barracks' bar)
        int    m_compSkillInts[11]; // +0x74  int view: the constructor zeroes 11 of them as ints
    };
    CMsgList   m_msgLists[6];       // +0xa4
    CMsgRecord m_msgTemplates[6][100];  // +0xec
    SHeadSet   m_headSets[2];       // +0x1bc32c  [0] officers (grade 6..8), [1] crew (0..5)
    SHeadPool  m_usedHeads[2];      // +0x1cc294  the heads in use: [0] the crew, [1] the recruits (m_n 0 in the constructor)
    int        m_subType;           // +0x1cca2c  boat type of the new career (SubType)
    int        m_subVersion;        // +0x1cca30  boat version (SubVersion)
    PAD(0x1cca34, 0x1cca84);
    SCompartmentCfg m_comps[4][15]; // +0x1cca84  [boat type / campaign][compartment]  basic.cfg
                                    //   [SUBMARINE%d] "Comp%d" records (Init fills 4 x 15)
    float      m_academyBonus;      // +0x1d98c4  renown for a passed academy exam  "AcademyBonus"
    union {
        float  m_rankLevel[4];      // +0x1d98c8  "RankLevel%d"
        struct {
            float m_rankLevel0;
            float m_rankRenown[3];  // +0x1d98cc  renown limits of the top ranks
        };
    };
    float      m_medalSettings[3];  // +0x1d98d8  "MedalSettings%d"
    float      m_medalRenown[7];    // +0x1d98e4  career renown for the medals 4..10  "MedalScore%d"
    int        m_transferFlotilla;  // +0x1d9900  [TIME] "TransferFlotilla"
    int        m_nbDaysInBase;      // +0x1d9904  "NbDaysInBase"
    int        m_nbPatrolsInFlotilla;   // +0x1d9908  "NbPatrolsInFlotilla"
    int        m_nbMonthsInFlotilla;    // +0x1d990c  "NbMonthsInFlotilla"
    float      m_decreaseFatigueMax;    // +0x1d9910  [MEDALS_CREW] "DecreaseFatigueMax"
    float      m_increaseMoraleMin;     // +0x1d9914  "IncreaseMoraleMin"
    float      m_renownStepCrew;        // +0x1d9918  "RenownStep"
    float      m_sunkInPatrol;          // +0x1d991c  "SunkInPatrol"
    float      m_renownStep2ndClass;    // +0x1d9920  "RenownStep2ndClass"
    float      m_sunkInPatrol1stClass;  // +0x1d9924  "SunkInPatrol1stClass"
    float      m_sunkInPatrolGerman;    // +0x1d9928  "SunkInPatrolGerman"
    float      m_sunkInPatrolKnights;   // +0x1d992c  "SunkInPatrolKnights"
    float      m_hpStep;                // +0x1d9930  "HpStep"
    float      m_hpStep1stClass;        // +0x1d9934  "HpStep1stClass"
    float      m_experienceCrew;        // +0x1d9938  "Experience"
    float      m_stepForMorale;         // +0x1d993c  "StepForMorale"
    float      m_stepForFatigue;        // +0x1d9940  "StepForFatigue"
    SPatrol   *m_patrols[111];      // +0x1d9944  [career][0..m_nPatrols)
    int        m_curPatrol;         // +0x1d9b00  number of the current patrol (1-based)
    int        m_nPatrols;          // +0x1d9b04  patrols per career (Patrols.cfg [INIT] Size)
    float      m_renownStep[4];     // +0x1d9b08  [PROMOTIONS] "RenownStep%d"
    CLogbook   m_log;               // +0x1d9b18
    SCareer   *m_careers[111];      // +0x1d9b28  [career][patrol]
    int        m_nCareerSlots;      // +0x1d9ce4  (Careers.cfg [INIT] Size)
    int        m_curCareer;         // +0x1d9ce8
    bool       m_bAdvancePortDate;  // +0x1d9cec  UpdatePortDate (0x440d00) moves the port date on only when set: true after the
                                    //            constructor, a new patrol (PageCampaign, PageCareerNew) and a patrol's end
                                    //            (PageFinal); cleared by the new-career page (PageCareerMain)
    char       m_patrolArea[10];    // +0x1d9ced  PatrolArea of the current patrol
    bool       m_bAnimateCalendar;  // +0x1d9cf7  the career menu animates the calendar up to the new date (set when days pass)
    float      m_renownReachGridObjCompleted;   // +0x1d9cf8  [RENOWN] "RenownReachGridObjCompleted"
    float      m_renownPatrolGridObjCompleted;  // +0x1d9cfc  "RenownPatrolGridObjCompleted"
    float      m_renownCompletedPatrol;         // +0x1d9d00  "CompletedPatrol"
    float      m_sideRenown[3];                 // +0x1d9d04  "NEUTRAL" "ALLIED" "AXIS"
    float      m_firstRankRenown;               // +0x1d9d10  "FirstRankRenown"
    float      m_secondRankRenown;              // +0x1d9d14  "SecondRankRenown"
    float      m_endCampaign;                   // +0x1d9d18  "EndCampaign"
    float      m_examLimits[5][4];  // +0x1d9d1c  grade limits of the academy exams
    int        m_tubeCounts[7];         // +0x1d9d6c  counts of the 7 lists below (copied to SCareer::m_tubeCounts)
    int        m_foreTube[10];        // +0x1d9d88  (SCareer +0x464)
    int        m_aftTubes[2];         // +0x1d9db0  (SCareer +0x48c)
    int        m_foreResIntern[17];        // +0x1d9db8  (SCareer +0x494)
    int        m_foreResExtern[8];         // +0x1d9dfc  (SCareer +0x4d8)
    int        m_foreResExtra[2];         // +0x1d9e1c  (SCareer +0x4f8)
    int        m_aftResIntern[2];         // +0x1d9e24  (SCareer +0x500)
    int        m_aftResExtern[4];         // +0x1d9e2c  (SCareer +0x508)
    int        m_flotillaIdx;       // +0x1d9e3c  index of the career's flotilla in m_flotList
    int        m_selPatrol;         // +0x1d9e40  patrol selected in the patrol history (Log_<n>.cfg of the captain's log)
    int        m_yearIdx;            // +0x1d9e44  g_startYear - 1939 (0x40ac20)
    int        m_startLocation;           // +0x1d9e48  CrtBase - 750
    int        m_crtPort;              // +0x1d9e4c  CrtPort
    double     m_departurePointLong;    // +0x1d9e50  Careers.cfg "DeparturePointLong" (last record)
    double     m_departurePointLat;     // +0x1d9e58  "DeparturePointLat"
    float      m_departurePointHeading; // +0x1d9e60  "DeparturePointHeading"
    int        m_coningTower;       // +0x1d9e64  main cfg [PLAYER] "ConingTower" (= SCareer Z01; 8 selects the other torpedo tube pointers)
    int        m_guns[10];          // +0x1d9e68  [PLAYER] "M01" .. "S03" in [1..6] (-100: none)
    union {
        struct {
            int m_upgrades[12];     // +0x1d9e90  the 10 *Upg keys, then ALB, TAR (SCareer::m_boatConfig[7..18])
            int m_emblemType;       // +0x1d9ec0  the boat emblem bought on the boat page (CPageUboat::InstallEquip group 2)
            int m_unused_1d9ec4;    // +0x1d9ec4  the fourth m_installedEquip slot: set -1 by the constructor, -100 by
                                    //            ResetEquipDefaults (0x4586fc) and saved; InstallEquip has three groups,
                                    //            nothing in sh3.exe reads it
        };
        struct {
            int m_upgradeSlots[10]; // +0x1d9e90  m_upgrades[0..9] (Serialize's view)
            int m_installedEquip[4];    // +0x1d9eb8  per boat page equipment group the installed item (InstallEquip):
                                        //            [0] [1] the coatings (ALB, TAR), [2] the emblem
        };
    };
    char       m_e0[2][0x100];      // +0x1d9ec8  E01/E02 of the career
    int        m_compCrew[11][15];  // +0x1da0c8  crew record per compartment slot (-1: empty)
    bool       m_patrolCompleted;   // +0x1da35c  (-> SPatrol CompletedPatrol, renown bonus)
    PAD(0x1da35d, 0x1da360);
    char      *m_reportFlags;       // +0x1da360  flags of library object 0x226e57a4 ([0]: no reports, [1]: report now)
    bool       m_reportFlagsFound;  // +0x1da364  m_reportFlags looked up
    PAD(0x1da365, 0x1da368);
    IObjectLibrary *m_pDefaultLib;  // +0x1da368  GetLibrary(0x2ab52f64), the default object library
    CLogbook   m_log2;              // +0x1da36c
    bool       m_quitAfterSave;     // +0x1da37c  quitting after the save (the save pages)
    PAD(0x1da37d, 0x1da380);
    unsigned int m_lineColors[3];   // +0x1da380  [LINE_COLORS] "ColorSelected", "ColorNotSelectable", "ColorOthers"
    int        m_onBoard[44];       // +0x1da38c  i if crew record i is assigned to a compartment

    bool       m_crewFlags[0x42];   // +0x1da43c  saved in three runs (Serialize): [0..10] and [11..21] per compartment
                                    //            (the barracks' gauge state and checked category), [22..65] per crew
                                    //            record (CheckDamageStatus counts records on board without it)
    bool       m_reported[6];       // +0x1da47e  flag events already reported (reset per patrol)
    bool       m_bSurfaced;         // +0x1da484  the boat is surfaced (CPageBarracks::UpdateWatch: set on surfacing, cleared on
                                    //            diving; deck cameras, dive sequence, Emergency_surface off)
    PAD(0x1da485, 0x1da488);
    int        m_nAces;             // +0x1da488  UboatAces.cfg [INIT] Nb (the historical aces' tonnage tallies, LoadAces)
    char       m_aceName[40][256];  // +0x1da48c
    int        m_aceNbVal[40];      // +0x1dcc8c
    int        m_aceDate[40][100];  // +0x1dcd2c
    int        m_aceMonth[40][100]; // +0x1e0bac
    int        m_aceDay[40][100];   // +0x1e4a2c
    float      m_aceTonnage[40][100];   // +0x1e88ac
    PAD(0x1ec72c, 0x1fe9d0);
    float      m_openComp;          // +0x1fe9d0  [DAMAGE] "OpenComp"
    float      m_partiallyOpenComp; // +0x1fe9d4  "PartiallyOpenComp"
    float      m_enclosedComp;      // +0x1fe9d8  "EnclosedComp"
    int        m_flotList[10];      // +0x1fe9dc  flotillas of the campaign (-1: end)
    int        m_savedBoatType;     // +0x1fea04  the boat page's saved tower type (-1 in the constructor; CPageUboat)
    int        m_typeList[20];      // +0x1fea08  the tower type of each line of the boat page's list (CPageUboat::FillTypeList)
    int        m_reportState;       // +0x1fea58  crew report state of UpdateReports (driven per frame by scene.cpp; >= 0x4e: boat lost, patrol over; also picks sound variants, Menu/SoundSM.cpp)
    bool       m_bSilentRunning;    // +0x1fea5c  rigged for silent running (MenuCmd / SubCmd; fatigue, orders)
    PAD(0x1fea5d, 0x1fea60);
    float      m_oxygenUsed;        // +0x1fea60  oxygen used while submerged, 0..1 (CPageBarracks::UpdateWatch; at 1 "No more
                                    //            oxygen!" and the crew is lost; 0 again on surfacing)
    bool       m_bQualView;         // +0x1fea64  the barracks show the qualification view (crew files, the view button)
    PAD(0x1fea65, 0x1fea68);
    int        m_nTorpedoesRunning; // +0x1fea68  torpedoes in the water (CGameInfoTorpedo constructor / destructor)
    int        m_nTorpedoesOnTarget;    // +0x1fea6c  of them, those still running at a known target (CGameInfoTorpedo)
    int        m_unreportedHits;    // +0x1fea70  hits on enemy units not yet reported (OnHit; GetHullMessage counts down)
    bool       m_bTorpedoFired;     // +0x1fea74  a torpedo left a tube (SubCmd Fire_torpedo; TakeAlarmFlags)
    bool       m_bLaunchRequest;    // +0x1fea75  a launch ordered on a flooded tube (SubCmd; TakeAlarmFlags)
    PAD(0x1fea76, 0x1fea78);
    int        m_nTorpedoesOnTargetSeen; // +0x1fea78  m_nTorpedoesOnTarget when last looked at (HullChanged, GetHullMessage)
    int        m_nPlayerShells;     // +0x1fea7c  the player's shells in flight (ShellCounter)
    int        m_bPingedLastTick;   // +0x1fea80  m_bPinged of the previous report tick
    int        m_unused_1fea84;     // +0x1fea84  only cleared (ResetPatrolState 0x4e1167) and saved (Serialize)
    int        m_enemyContacts;     // +0x1fea88  number of enemy contacts last seen
    bool       m_bPlayerDetected;   // +0x1fea8c  an enemy unit detects the player (CGameInfoMonitoringSensors; per report tick)
    PAD(0x1fea8d, 0x1fea90);
    int        m_nDamageReported;   // +0x1fea90  worsened damage count last reported ("We're taking damage!")
    bool       m_bPinged;           // +0x1fea94  an enemy active sonar has the player in range ("Enemy is pinging us!")
    PAD(0x1fea95, 0x1fea98);
    int        m_nShotsAtPlayer;    // +0x1fea98  hostile ammunition fired at the player this report tick (ShellCounter)
    int        m_nDepthChargesAtPlayer; // +0x1fea9c  of them, depth charges ("Depth charges in the water!")
    int        m_patrolHits;        // +0x1feaa0  hits on enemy units in the patrol (OnHit)
    int        m_unused_1feaa4;     // +0x1feaa4  these four: only cleared by ResetPatrolState (0x4e11d3..0x4e11e5);
    int        m_unused_1feaa8;     // +0x1feaa8  no other sh3.exe instruction addresses them by displacement
    int        m_unused_1feaac;     // +0x1feaac
    int        m_unused_1feab0;     // +0x1feab0
    bool       m_bMayBeDetected;    // +0x1feab4  a new unarmed ship tracks the player ("We may have been detected")
    bool       m_bEngaged;          // +0x1feab5  an armed ship tracks the player ("Enemy ship / aircraft engaging us!")
    PAD(0x1feab6, 0x1feab8);
    int        m_side;              // +0x1feab8  the player's side (1 / 2: enemies are the other one)
    float      m_hull;              // +0x1feabc  maximum hull integrity of the player's boat (200 until known)
    int        m_reportTimer;       // +0x1feac0  (a float) seconds since the last report tick of UpdateReports (10 s)
    int        m_lastDetector;      // +0x1feac4  (cmdr_AIFight *) the unarmed ship that raised m_bMayBeDetected last
    bool       m_torpedoFiredLatch; // +0x1feac8  m_bTorpedoFired latched (TakeAlarmFlags)
    bool       m_launchRequestLatch; // +0x1feac9  m_bLaunchRequest latched
    bool       m_bContinueAfterFinal; // +0x1feaca  "Continue" chosen on the mission final page: no automatic final (0x4d)
    bool       m_bHullDamaged;      // +0x1feacb  hull damage reported ("Hull damaged!", CheckDamageStatus)
    bool       m_below15mReported; // +0x1feacc  its reported copy (report 0x202)
    bool       m_below15m;  // +0x1feacd  hull top below -15
    bool       m_tooDeepReported;   // +0x1feace  m_tooDeep reported
    bool       m_tooDeep;           // +0x1feacf  deeper than 17 scene units ("We are diving too deep!", CheckDepthReports)
    bool       m_bDetectedByShip;   // +0x1fead0  detected by a ship (unit type 0..13 / 100..104) or pinged (report kind 1)
    bool       m_bDetectedByAircraft; // +0x1fead1  detected by another unit (report kind 2: "Enemy aircraft engaging us!")
    bool       m_warshipClose;      // +0x1fead2  a warship within 250 m at periscope depth (CheckContactsInRange)
    bool       m_collisionCourse;   // +0x1fead3  "Enemy ship on collision course!" (only ever cleared)
    bool       m_shipClose;         // +0x1fead4  a ship within 150 m, bow on (CheckContactsInRange)
    bool       m_bShipDetectsNow;   // +0x1fead5  a ship's sensors detect the player right now (detection bits 0xd)
    PAD(0x1fead6, 0x1fead8);
    int        m_examIdx;           // +0x1fead8  naval academy exam being taken (g_AcademyResults index)
    int        m_medalsInPatrol[7]; // +0x1feadc  SPatrol::m_nbMedals of the current patrol
    int        m_promotions;        // +0x1feaf8  PromotionsNb
    PAD(0x1feafc, 0x1feb00);
    bool       m_assignQual;        // +0x1feb00  AssignQual
    PAD(0x1feb01, 0x1feb04);
    CGameSim *m_sim;            // +0x1feb04
    PAD(0x1feb08, 0x1feb0c);
    float      m_colors[3][4];      // +0x1feb0c  [COLOR_%d] "Red" "Green" "Blue" (/255), 1
    STorpedoType m_torpedoTypes[10];    // +0x1feb3c  [TORPEDO_TYPE%d]
    SConingType  m_coningTypes[13];     // +0x1fec2c  [CONING_TYPE%d]
    PAD(0x1ff758, 0x1ff910);
    SAmmoType  m_ammoTypes[11];     // +0x1ff910  [AMMO_TYPE%d]
    PAD(0x1ffa70, 0x1ffaf0);
    SGunCfg    m_gunCfg[7];         // +0x1ffaf0  [Z01] [M01] [A01] [A02] [S01] [S02] [S03]
    PAD(0x2018b0, 0x2029b0);
    SEquipCfg  m_equip[7];          // +0x2029b0  [EQUIP%d]
    PAD(0x21aae8, 0x225000);
    SEquipCfg  m_special[3];        // +0x225000  [SPECIAL%d]
    PAD(0x22f518, 0x236328);
    char       m_subClassName[0x19];    // +0x236328  playersettings [PLAYER_SUBMARINE] "ClassName"
    char       m_subUnitName[0x0f];     // +0x236341  "UnitName"
    int        m_nbFlotilla;        // +0x236350  Flotilla.cfg [Flotilla] "NbFlotilla"
    int        m_nbFlotilla2;       // +0x236354  (read twice)
    SFlotillaCfg m_flotillas[10];   // +0x236358
    int        m_flotillasByYear[10][11];   // +0x281358  [year - 1939]: year, flotillas starting then (-1)
    unsigned char m_subCrewSlots[4][200];   // +0x281510  basic.cfg [SUBMARINE%d] "%d"
    unit_Submarine *m_playerSub;    // +0x281830  the player boat's controller (sub-object 0x2e7a6593), looked up once per patrol
    int        m_unused_281834;     // +0x281834  only cleared (the constructor 0x4fe177, CPageSettings' 0x45332a)
    bool       m_careerChangePending; // +0x281838  new / deleted career pending (NewCareerSlot, DeleteCurrentCareer; cleared by LoadCareer)
    PAD(0x281839, 0x28183a);
    SIDNet     m_id;                // +0x28183a
    PAD(0x28183e, 0x281840);

    CGameInfo(void *owner, bool bStatic);       // 0x4fdda0
    void Init();                                // 0x4f0c60 (from the constructor)
    virtual ~CGameInfo();                       // 0x4e4460 (??_G 0x4f0230)

    // IBaseObject
    virtual void *GetInterface(unsigned int iid, unsigned short role);  // 0x4db910
    virtual unsigned short GetObjectType() { return 0xf317; }           // 0x4e4590
    virtual SIDNet &GetID() { return m_id; }                            // 0x4e45a0
    // IMessage
    virtual unsigned int GetPhysicalDest() { return 2; }                // ICF 0x412db0
    virtual void Serialize(MsgNet::CMsgStream *stream);                 // 0x4fb440
    virtual bool OnReceive(IMessenger *) { return true; }               // ICF 0x412d80
    // IExplosive (OnCollision / OnImpact: in sh3.exe the `xor al, al / ret 4' fold group at 0x4e1a10)
    virtual bool OnHit(SRayHit *hit); virtual bool OnCollision(SColPair *); virtual bool OnImpact(STerrainHit *);   // 0x500210; 0x4e1a10 (out of line in gameinfo.cpp behind GetValue1feaa0)
    // ISaveLoad
    virtual void ConfigObject(unsigned int) {}                          // ICF 0x516bd0
    virtual int InstantSave(IMessenger *messenger, char const *const file, char const *const name);  // 0x4db7f0

    void ReleaseIDs();                          // 0x4db960
    void DeleteFolder(const char *dir);         // 0x4dd8e0
    void CheckIndex(int player_idx, int idx, const char *fn);   // 0x4dfdf0
    void ResetPatrol(int career, int idx);      // 0x4dfe60
    void LoadAcademyResults();                  // 0x4e02c0 (thiscall: callers load ecx; this unused)
    void SaveAcademyResults();                  // 0x4e0380 (thiscall: callers load ecx; this unused)
    void LoadAces();                            // 0x4e0510
    int  GetCurrentCareer();             // 0x4e06d0
    int  PopEarliest(int career, int idx, long *dates, long *times);    // 0x4e06e0
    void GetValue1feaa0(int *out);                  // 0x4e1a00
    int  IsPlayerSubmerged(CGameSim *sim);                              // 0x4e1a20
    void Classify(int a, int kind, int *out);                           // 0x4e1a70
    void UpdateGauge(float f, float f2, int idx, int *cntEq, int *cntLE, int *cntGT,
                     int a, int kind, int *out, int unused);            // 0x4e1ac0
    void UpdateGauge2(float f, int idx, int *cntEq, int *cntLE, int *cntGT, int *cnt,
                      int a, int kind, int *out);                       // 0x4e1b70
    void UpdateHull(CGameSim *sim, int *cntEq, int *cntGE, int *cntLT, int a, int *out, int unused); // 0x4e1c00
    bool HullChanged();                                                 // 0x4e1cd0
    bool UpdateEnemyContacts();                                         // 0x4e1cf0
    bool IsPlayerDetected();                               // 0x4e1d70
    bool HasUnseenEnemyContacts();                                      // 0x4e1d80
    void CountDamage(CGameSim *sim, int flood, int *compartments, int *dmgA, int *dmgB);    // 0x4e1df0
    void GetHullMessage(int *out, int a, int b, int unused);            // 0x4e2170
    bool IsPeriscopeDepth(CGameSim *sim);                               // 0x4e21d0
    void DeleteFiles(const char *dir, const char *name);                // 0x4e2200
    void DeleteCareerFiles(bool all); void DeleteCareersCfg(); void RemovePlayerFolder();  // 0x4e2350, 0x4e24a0, 0x4e24e0 (thiscall: the page callers load ecx = career)
    int  GetExamGrade(int i);                                           // 0x4e2520
    void ApplyAcademyBonus();                                           // 0x4e2590
    void EvolvePlayerRank(bool inCareer);                               // 0x4e3290
    void FindMedal(int id, int *group, int *idx);                       // 0x4e3390
    bool IsCrewSlotFilled(int k);                                       // 0x4e33f0
    void LoadMission(CMission *mission);                                // 0x4e3fb0
    bool IsFlagSet46a();                                                // 0x4e4180
    bool HasPendingFlags();                                             // 0x4e41a0
    // defined in SH3/Pages/PageLayout.cpp (thiscall: the callers load ecx = career)
    bool IsGauge9Full();                                               // 0x47b600
    bool IsGauge10Full();                                               // 0x47b620
    void QueueMessage(int cat, int idx, long date, long time);          // 0x4ef9e0
    void PostLogMessage(const char *text, int cat, CGameSim *sim, int idx, bool setVals, int *vals); // 0x4efb40
    bool TakeAlarmFlags();                                              // 0x4efd20
    void CheckContactsInRange(CGameSim *sim, int periscope);        // 0x4efd50
    void DeleteCurrentCareer(int unused, bool all);                     // 0x4efe80
    void SaveCareer(int idx, bool crew);                                // 0x4f0250
    void SaveCrewFile(int idx, const char *file);                       // 0x4e0cc0
    void SaveCareerSection(int idx, int flag, CIniFile *ini);           // 0x4e4940
    void ResetCareerRecord(int career, int idx);                        // 0x4eece0
    void LoadCrewConfig();                                              // 0x4ef450
    void LoadCareerList();                                              // 0x4f0920
    void SetCrewConfig(int n);                                          // 0x4f8af0
    void FindCareerSlot(int *out);                                      // 0x4f8b90
    void NewCareerSlot(int *out);                                       // 0x4f8d70
    void CrewReport(CGameSim *sim, int strId, int cat, const bool &value, bool *pFlag, int msg, bool stopCompr);  // inline
    void CheckDepthReports(CGameSim *sim, float dt);                      // 0x4fb150
    void SavePatrolsSection(int idx, int career, CIniFile *ini, bool keepStartDate);  // 0x4dbfa0
    void LoadCareerEquipment();  // 0x4dd990
    void SaveCareerEquipment(int career, int idx);  // 0x4deba0
    void LoadCrewFile(int idx, const char *file);  // 0x4e0770
    void ResetPatrolState();  // 0x4e10e0
    bool CheckShipsInRange(CGameSim *sim, int flood, int *compartments, int *dmgA, int *dmgB, int *type);  // 0x4e1f00
    bool CheckContactDistance(CGameSim *sim, int flood, int *compartments, int *dmgA, int *dmgB);  // 0x4e2070
    void UpdateRenownInPatrol(CGameSim *sim);  // 0x4e25f0
    void UpdateRenownForTest(CGameSim *sim);  // 0x4e2c10
    void ReadPatrolsFile(int count, bool own);  // 0x4e7090
    void EvolveCrewExperience();  // 0x4e8510
    void PlayerAwardMedals();  // 0x4e86a0
    void ReadCareerSectionFile(int idx, CIniFile *ini);  // 0x4e8e90
    void ReadCareerFile();  // 0x4eb490
    void ResetCareerEquipment();  // 0x4eda80
    void SortSavesByDate(int patrol);  // 0x4ef240
    void ComputeCrewQualification();  // 0x4eff70
    void ReInitCareerFile(const char *player);  // 0x4f02c0 (0: g_PlayerName)
    void ReInitPatrolsFile(const char *player);  // 0x4f05c0 (0: g_PlayerName)
    void GetSavedFilesPerPatrol(int idx);  // 0x4f8f80
    int  CheckDamageStatus(int *msg, CGameSim *sim, int atSurface, bool *unused);  // 0x4f91d0
    void CheckDamageReports(int kind, int side, CGameSim *sim, bool flag);  // 0x4f97c0
    void CheckHullReports(int side, CGameSim *sim, bool flag);  // 0x4fa070
    void UpdateMonitoring(int *msg, CGameSim *sim, bool damage, int a3, int side, bool a5, bool a6, int);  // 0x4fa5c0
    void UpdateExamScore(CGameSim *sim, bool ships);  // 0x4fa8e0
    void UpdateReports(int *state, CGameSim *sim, float dt);  // 0x4fa9f0
    void LoadCareer(int idx, int mode);  // 0x4fe8d0
    void SetDatesForCareer(int idx, int flag);  // 0x4ff730
    void LoadMessageTemplates(int cat);         // 0x4dbd70
    void ResetMessages();                       // 0x4e42f0
    void RegisterIDs();                         // 0x4e43e0
};
ENG_ASSERT_OFFSET(CGameInfo, m_msgTemplates, 0xec);
ENG_ASSERT_OFFSET(CGameInfo, m_id, 0x28183a);
ENG_ASSERT_OFFSET(CGameInfo, m_patrols, 0x1d9944);
ENG_ASSERT_OFFSET(CGameInfo, m_aceTonnage, 0x1e88ac);
ENG_ASSERT_OFFSET(CGameInfo, m_hull, 0x1feabc);
ENG_ASSERT_OFFSET(CGameInfo, m_academyBonus, 0x1d98c4);
ENG_ASSERT_OFFSET(CGameInfo, m_transferFlotilla, 0x1d9900);
ENG_ASSERT_OFFSET(CGameInfo, m_renownStep, 0x1d9b08);
ENG_ASSERT_OFFSET(CGameInfo, m_examLimits, 0x1d9d1c);
ENG_ASSERT_OFFSET(CGameInfo, m_departurePointLong, 0x1d9e50);
ENG_ASSERT_OFFSET(CGameInfo, m_compCrew, 0x1da0c8);
ENG_ASSERT_OFFSET(CGameInfo, m_lineColors, 0x1da380);
ENG_ASSERT_OFFSET(CGameInfo, m_openComp, 0x1fe9d0);
ENG_ASSERT_OFFSET(CGameInfo, m_colors, 0x1feb0c);
ENG_ASSERT_OFFSET(CGameInfo, m_ammoTypes, 0x1ff910);
ENG_ASSERT_OFFSET(CGameInfo, m_gunCfg, 0x1ffaf0);
ENG_ASSERT_OFFSET(CGameInfo, m_equip, 0x2029b0);
ENG_ASSERT_OFFSET(CGameInfo, m_special, 0x225000);
ENG_ASSERT_OFFSET(CGameInfo, m_subClassName, 0x236328);
ENG_ASSERT_OFFSET(CGameInfo, m_flotillas, 0x236358);
ENG_ASSERT_OFFSET(CGameInfo, m_flotillasByYear, 0x281358);
ENG_ASSERT_OFFSET(CGameInfo, m_subCrewSlots, 0x281510);
ENG_ASSERT_OFFSET(CGameInfo, m_playerSub, 0x281830);
ENG_ASSERT_OFFSET(CGameInfo, m_usedHeads, 0x1cc294);

#endif
