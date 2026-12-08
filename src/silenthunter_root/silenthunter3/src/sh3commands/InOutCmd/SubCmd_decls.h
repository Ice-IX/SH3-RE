// SubCmd_decls.h -- declarations SubCmd.cpp needs beyond _pending_engine_decls.h:
//   * MessageNet.dll (namespace MsgNet), as far as SubCmd uses it;
//   * Utils.dll's time compression manager;
//   * sh3.exe-side classes/globals (layouts only as far as SubCmd observes them,
//     names are descriptive guesses; the matcher infers sh3.exe addresses).
//
// MessageNet comes from ../../MessageNet/IMessageNet.h.
#ifndef SH3COMMANDS_SUBCMD_DECLS_H
#define SH3COMMANDS_SUBCMD_DECLS_H

#include "../SH3Commands.h"

#define PAD(from, to) char _pad_##from[(to) - (from)]
#define VSLOT(n) virtual void _vslot##n()

// ======================================================== MessageNet.dll
// SIDNet, IBaseObject (slot 1 = GetObjectType), IMessage, CMessage, IMessenger,
// IIDManager (slot 5 SetCrtWorld(unsigned char), slot 19 RegisterObject),
// ISaveLoad, TIDManager, GetDefaultIDManager: all from the published header.
#include "../../MessageNet/IMessageNet.h"

// ====================================================== Utils.dll (thunk)
// ITimeComprManager / GetTimeComprManager (slot 10 GetFrameTime) come from Utils.h.

// ====================================================== sh3.exe
class Game;

// String table (global object): text of a message id.
class CMenuStrings
{
public:
    virtual char *GetString(int id);
};
extern CMenuStrings g_MenuStrings;

// Extra values of an on-screen crew message (index 0 = value, rest unused = -1).
struct MsgParams
{
    int value;
    int extra[6];
};

// The game's user interface (Game+0x83c).
class CGameInfo        // game/gameinfo.h (Game +0x83c)
{
public:
    PAD(0, 0x1fea5c);
    bool m_bMultiplayerMaster;      // +0x1fea5c
    PAD(0x1fea5d, 0x1fea74);
    bool m_bTorpedoFired;           // +0x1fea74 (ExecuteCmd Fire_torpedo, after a launch)
    bool m_bLaunchRequest;          // +0x1fea75

    void PostLogMessage(const char *text, int cat, struct CGameSimView *sim, int idx, bool setVals, int *vals);  // 0x4efb40
};

// Position of a simulated unit / route waypoint.
struct SimPos
{
    PAD(0, 8);
    double x;       // +0x08
    double y;       // +0x10
    float  z;       // +0x18
};

struct WaypointList
{
    PAD(0, 0x28);
    SimPos **items; // +0x28
    int      count; // +0x2c
};

struct Route
{
    PAD(0, 0x28);
    WaypointList *waypoints;    // +0x28
};

// Speed settings (float per engine order).
struct SpeedSettings
{
    PAD(0, 0x70);
    float periscopeDepth;       // +0x70 (ExecuteCmd: Periscope_depth, default 12)
    float snorkelDepth;         // +0x74 (Snorkel_depth, default 10)
    float diveDepth;            // +0x78 (Dive, default 300)
    float crashDepth;           // +0x7c (Crash_dive, default 70)
    PAD(0x80, 0x84);
    float maxDepth;             // +0x84
    float backEmergency;        // +0x88
    float backFull;             // +0x8c
    float backStandard;         // +0x90
    float backSlow;             // +0x94
    float allStop;              // +0x98
    float aheadSlow;            // +0x9c
    float aheadOneThird;        // +0xa0
    float aheadStandard;        // +0xa4
    float aheadFull;            // +0xa8
    float aheadFlank;           // +0xac
};

// A simulated unit (the player's own boat, targets).
struct SimUnit
{
    PAD(0, 0x38);
    SimPos  pos;                // +0x38
    PAD(0x58, 0x68);
    float   speed;              // +0x68 (knots)
    PAD(0x6c, 0xf8);
    Route  *route;              // +0xf8
    PAD(0xfc, 0x114);
    SpeedSettings **speeds;     // +0x114
};
extern struct sUnitContact *g_pOwnContact;     // 0x554698 (Mission MisContacts.cpp; seen as SimUnit)
extern struct sUnitContact *g_pHighlighted;    // 0x5547e8 (Mission MisSelection.cpp; seen as SimUnit)

// Game object (gun, torpedo tube, crew member...): reached through sAutoPointer / weapon entries.
class GameObject
{
public:
    VSLOT(0); VSLOT(1); VSLOT(2); VSLOT(3); VSLOT(4); VSLOT(5); VSLOT(6); VSLOT(7); VSLOT(8); VSLOT(9);
    VSLOT(10); VSLOT(11); VSLOT(12); VSLOT(13); VSLOT(14); VSLOT(15); VSLOT(16); VSLOT(17); VSLOT(18);
    VSLOT(19); VSLOT(20); VSLOT(21); VSLOT(22); VSLOT(23); VSLOT(24); VSLOT(25); VSLOT(26); VSLOT(27);
    virtual void SetFlags(int flags);                   // slot 28
    VSLOT(29); VSLOT(30); VSLOT(31); VSLOT(32); VSLOT(33); VSLOT(34); VSLOT(35); VSLOT(36);
    virtual int CanFire(int a, int b, int c, int d);    // slot 37

    PAD(4, 0xd4);
    int   m_d4;             // +0xd4
    PAD(0xd8, 0xf0);
    int   m_f0;             // +0xf0
    float m_elevation;      // +0xf4
    int   m_targetMode;     // +0xf8
    int   m_type;           // +0xfc
    PAD(0x100, 0x130);
    int   m_flags;          // +0x130
    int   m_variant;        // +0x134
    PAD(0x138, 0x16c);
    float m_reloadTime;     // +0x16c
    PAD(0x170, 0x184);
    float m_flooded;        // +0x184
};

struct WeaponEntry
{
    GameObject *object;     // +0x00
    PAD(4, 0x34);
    int         target;     // +0x34
};

class WeaponSystem
{
public:
    VSLOT(0); VSLOT(1); VSLOT(2); VSLOT(3); VSLOT(4); VSLOT(5); VSLOT(6); VSLOT(7); VSLOT(8); VSLOT(9);
    VSLOT(10); VSLOT(11); VSLOT(12); VSLOT(13); VSLOT(14); VSLOT(15); VSLOT(16); VSLOT(17); VSLOT(18);
    VSLOT(19); VSLOT(20); VSLOT(21); VSLOT(22); VSLOT(23); VSLOT(24); VSLOT(25); VSLOT(26); VSLOT(27);
    VSLOT(28); VSLOT(29); VSLOT(30); VSLOT(31);
    virtual int Update(int index, int flags);           // slot 32

    PAD(4, 0xac);
    WeaponEntry *entries;   // +0xac
    int          count;     // +0xb0
};

// Sub-systems of the player's submarine reached by SubCmd::ExecuteCmd (slot names are ours).
class SubPeriscope              // Submarine +0x4a0 (attack), +0x4a4 (observation)
{
public:
    VSLOT(0); VSLOT(1); VSLOT(2); VSLOT(3); VSLOT(4); VSLOT(5); VSLOT(6); VSLOT(7); VSLOT(8); VSLOT(9);
    VSLOT(10); VSLOT(11); VSLOT(12); VSLOT(13); VSLOT(14); VSLOT(15); VSLOT(16); VSLOT(17); VSLOT(18);
    VSLOT(19); VSLOT(20); VSLOT(21); VSLOT(22); VSLOT(23); VSLOT(24); VSLOT(25); VSLOT(26); VSLOT(27);
    virtual float GetHeight(int i);                     // slot 28
};
class SubSnorkel                // Submarine +0x4b4
{
public:
    VSLOT(0); VSLOT(1); VSLOT(2); VSLOT(3); VSLOT(4); VSLOT(5); VSLOT(6); VSLOT(7); VSLOT(8); VSLOT(9);
    VSLOT(10); VSLOT(11); VSLOT(12); VSLOT(13); VSLOT(14); VSLOT(15); VSLOT(16); VSLOT(17); VSLOT(18);
    VSLOT(19); VSLOT(20); VSLOT(21); VSLOT(22); VSLOT(23); VSLOT(24); VSLOT(25); VSLOT(26); VSLOT(27);
    VSLOT(28);
    virtual void SetTarget(int target, int b);          // slot 29
    PAD(4, 0xb4);
    float m_fPos;               // +0xb4
    float m_fTarget;            // +0xb8
    PAD(0xbc, 0xc8);
    int   m_nRaised;            // +0xc8 (Rise_snorkel's target)
};
class SubDecoys                 // Submarine +0x498
{
public:
    VSLOT(0); VSLOT(1); VSLOT(2); VSLOT(3); VSLOT(4); VSLOT(5); VSLOT(6); VSLOT(7); VSLOT(8); VSLOT(9);
    VSLOT(10); VSLOT(11); VSLOT(12); VSLOT(13); VSLOT(14); VSLOT(15); VSLOT(16); VSLOT(17); VSLOT(18);
    VSLOT(19); VSLOT(20); VSLOT(21); VSLOT(22); VSLOT(23); VSLOT(24); VSLOT(25);
    virtual int Deploy();                               // slot 26 (0: launched)
};
struct SubEngineInfo { PAD(0, 0x18); float m_fMaxSpeed; };      // +0x18
struct SubTelegraph                                             // Submarine +0x320
{
    float m_fSpeed;             // +0x00 ordered speed (sign: ahead / back)
    SubEngineInfo *m_pEngine;   // +0x04
};

// The player's submarine.  Its Message (slot 3) takes orders: 0 rudder (p1 = angle in radians),
// 2 depth (p1 = depth, p2 = crash flag), 3 periscope (p1 = index, p2 = height); p1/p2 carry float bits.
class Submarine : public sVirtual
{
public:
    VSLOT(4); VSLOT(5); VSLOT(6); VSLOT(7); VSLOT(8); VSLOT(9);
    VSLOT(10); VSLOT(11); VSLOT(12); VSLOT(13); VSLOT(14); VSLOT(15); VSLOT(16); VSLOT(17); VSLOT(18);
    VSLOT(19); VSLOT(20); VSLOT(21); VSLOT(22); VSLOT(23); VSLOT(24); VSLOT(25); VSLOT(26); VSLOT(27);
    VSLOT(28); VSLOT(29); VSLOT(30); VSLOT(31); VSLOT(32); VSLOT(33); VSLOT(34); VSLOT(35); VSLOT(36);
    VSLOT(37); VSLOT(38); VSLOT(39); VSLOT(40);
    virtual int SetThrottle(float speed, int b);        // slot 41 (nonzero: accepted)
    VSLOT(42); VSLOT(43);
    virtual void SetPropulsion(int recharge);           // slot 44

    PAD(4, 0x2c);
    int     m_id;               // +0x2c
    PAD(0x30, 0xb4);
    float   m_depth;            // +0xb4
    PAD(0xb8, 0x180);
    float   m_keelDepth;        // +0x180
    PAD(0x184, 0x2a8);
    float   m_speed;            // +0x2a8
    PAD(0x2ac, 0x320);
    SubTelegraph *m_telegraph;  // +0x320
    PAD(0x324, 0x358);
    double  m_358;              // +0x358
    double  m_turnRemaining;             // +0x360
    float   m_turnRate;         // +0x368
    PAD(0x36c, 0x398);
    double  m_batteryMax;       // +0x398
    double  m_battery;          // +0x3a0
    PAD(0x3a8, 0x494);
    WeaponSystem *m_weapons;    // +0x494
    SubDecoys    *m_decoys;     // +0x498
    PAD(0x49c, 0x4a0);
    SubPeriscope *m_periscope;  // +0x4a0
    SubPeriscope *m_obsPeriscope;   // +0x4a4
    PAD(0x4a8, 0x4b4);
    SubSnorkel   *m_snorkel;    // +0x4b4
};

// The torpedo data computer (Mission MisEvTrigObj.h: CTDC, whose first member is a CTargetPtr).
class CTargetPtr
{
public:
    sAutoPointer m_ptr;         // +0x00 tube system of the targeted unit
    // 0x4b6080: sh3.exe's own `return m_ptr.Get();` (Kernel.h's sAutoPointer::Get is dllimport)
    sRefTarget *Get();                      // 0x4b6080
    void Clear();                           // 0x4b6090
    sRuntimeInstance *Set(sRuntimeInstance *obj);   // 0x4b6fa0
};
// Target record of a launched torpedo (EngAlloc'd by SubCmd::FireTorpedo into the torpedo's +0xa0):
// the selected part (g_nSelPart or -1), the runtime ID of the target's 3-D object, the tube.
// our names (layout from 0x511e8f-0x511eb7).
struct STorpedoTarget
{
    int part;                   // +0x00
    unsigned int id[2];         // +0x04 sRuntimeInstance::ID of the target object
    int tube;                   // +0x0c
};
// The torpedo in a tube (Mission MisEvTrigObj.h: CTorpedo), as an sRefTarget: its controller list
// receives the GameInfoTorpedo.
class CTorpedo : public sRefTarget
{
public:
    PAD(0x28, 0xa0);
    STorpedoTarget *m_pTarget;  // +0xa0
};
struct STube                    // Mission MisEvTrigObj.h
{
    CTorpedo *m_pTorpedo;       // +0x00
    PAD(4, 0x28);
    float m_fReload;            // +0x28
    bool  m_b2c;                // +0x2c (selects message 0x289 instead of 0x298 while reloading)
    PAD(0x2d, 0x30);
    float m_fFlooding;          // +0x30
};
class CTDC
{
public:
    CTargetPtr m_target;        // +0x00
    PAD(0x2c, 0x34);
    bool  m_bManualSpeed;       // +0x34 (FireTorpedo: fire every selected tube, fanned)
    PAD(0x35, 0x60);
    union {
        // FireTorpedo reads +0x8c/+0x90 as m_fParams[stern ? 12 : 11] (the setne / dead `add 0xb` of
        // 0x511eb4 and 0x51222e): the TDC values are an indexed float array. FITTED union.
        float m_fParams[16];    // +0x60
        struct {
            float m_fObsBearing;    // +0x60
            float m_fObsRange;      // +0x64
            PAD(0x68, 0x84);
            float m_fTorpSpeed;     // +0x84
            float m_fTorpRunSpeed;  // +0x88
            float m_f8c;            // +0x8c bow tube value
            float m_f90;            // +0x90 stern tube value
            PAD(0x94, 0x9c);
            float m_fFireAngle;     // +0x9c degrees
        };
    };
    int   m_nSolution;          // +0xa0 0 none, 1 bow tubes only, 2 stern tubes only
    int  GetNextTube(int t);                // 0x4b60c0 (MisEvTrigObj.cpp)
    bool IsTubeSelected(int t);             // 0x4b60a0 (MisEvTrigObj.cpp)
    int  CountSelected();                   // 0x4b6100
    float GetF5c();                         // 0x4b61d0 (spread angle of a salvo)
    bool IsTubeReady(int t);                // 0x4b61e0
    bool IsTubeOpen(int t);                 // 0x4b6280
    int  IsSternTube(int t);                // 0x4b62a0
    STube *GetTube(int t);                  // 0x4b62e0
    int  GetTubeCount();                    // 0x4b6350
    int  CountTorpedoes(int *counts);       // 0x4b6370
    void SetTubesSpeed(bool on, int t);     // 0x4b6d90
    // ExecuteCmd's TDC orders (names and signatures as in Mission MisEvTrigObj.h)
    void SetF5c(float v);                   // 0x4b61b0
    bool SetBearing(float v, bool solve, bool force);   // 0x4b6510
    bool SetRange(float v, bool solve, bool force);     // 0x4b65a0
    bool SetAoB(float v, bool solve, bool force);       // 0x4b65f0
    bool SetSpeed(float v, bool solve, bool force);     // 0x4b6640
    bool SetF70(float v);                   // 0x4b6700
    bool SetTorpSpeed(float v, bool solve); // 0x4b6730
    bool SetTorpedoFlag(int v);             // 0x4b67d0
    float GetSpeedTableEntry(int i);        // 0x4b6820
    void SetTorpedoDepth(float v);          // 0x4b6990
    void SetTorpedoSpread(float v);         // 0x4b6a10
    void SetTorpedoParam8c(float v);        // 0x4b6a90
    void SetTorpedoParam94(float v);        // 0x4b6b10
    void ApplyObservation(bool partial, bool relative); // 0x4b6c50
    bool SetLock(int mode);                 // 0x4b6d30
    bool SelectTube(int tube, bool exclusive);  // 0x4b6ff0
    void SelectTubeKey(int n);              // 0x4b72c0
    void SelectSalvo(int i);                // 0x4b7380
    int  CycleTube(int dir);                // 0x4b73b0
    void SetManualMode(bool manual);        // 0x4b7510
    bool SetTorpRunSpeed(float v, bool solve);  // 0x4b7710
};
// Player-side helper driving the boat's weapon stations (Mission MisFight.h; CSubTargeting +0x24).
class CWeaponStations
{
public:
    bool IsSelectedWeaponManned();          // 0x4c04a0
    void ToggleSelectedWeaponManned();      // 0x4c0500
    void ToggleAuto();                      // 0x4c0540
    void FireTurret();                      // 0x4c0550
    void SetDirection(float d);             // 0x4c05f0
    void SetSelectedWeaponFireMode(bool single);    // 0x4c0620
};
class CGunTargeting             // deck/AA gun targeting of the player's sub (Mission MisUnitsConfig.h)
{
public:
    PAD(0, 0x18);
    SimUnit *m_target;          // +0x18 (m_pContact)
    void ReportTarget();        // 0x4bbf30
};
struct CSubTargeting
{
public:
    CTDC *m_selection;              // +0x00 m_pTDC
    PAD(4, 0x20);
    CGunTargeting *m_targets;       // +0x20 m_pGuns
    CWeaponStations *m_stations;    // +0x24
    void *GetSelectionB();          // 0x4b4110
    void UpdateTDC(bool fire);      // 0x4b4c70 (MisContacts.cpp)
    bool LockTDC();                 // 0x4b4750 (MisContacts.cpp)
    void SetDepthOffset(float d);   // 0x4b49d0 (SetMode(int) in MisContacts.cpp)
};
extern CSubTargeting *g_pSubWeapon;  // 0x5546c4 (Mission MisContacts.cpp)
// The selected/source contact (Mission MisSelection.cpp), only the chain to the target's 3-D object
// (as in game/gameinfo_decls.h).
struct SSourceTarget { PAD(0, 0x28); sObject *m_obj; };            // +0x28
struct SSourceView { PAD(0, 0x2c); SSourceTarget *m_target; };     // +0x2c
struct sUnitContact { PAD(0, 0xf8); SSourceView *m_view; };        // +0xf8
extern sUnitContact *g_pSourceContact;  // 0x5547ec (Mission MisSelection.cpp)
extern int g_nSelPart;                  // 0x53d0c8 (Mission MisSelection.cpp)
extern bool g_bRealismRecognition;

sObject *FindTaggedObject(sObject *obj, int id);   // 0x477c30
sRuntimeInstance *FindTubeSystem(sRuntimeInstance *obj);   // 0x4b6050
bool TargetWithAAGun(sUnitContact *c);              // 0x4b48c0 (MisTargeting.cpp; mans the flak gun)
bool TargetWithDeckGun(sUnitContact *c);            // 0x4b47b0 (MisTargeting.cpp; mans the deck gun)
float RandomFloat(float lo, float hi);              // 0x417ee0
struct SMessageBox; SMessageBox *GetGameMessageBox();   // 0x4b8480 (Mission Logging.cpp)
void ResetContactDisplayInfo(sUnitContact *c);      // 0x4b2ab0 (Mission MisContacts.cpp)

// SH3/Pages/PageGame.h: sends its message to every swept object (ctor 0x44bf30, out of line here).
class CMessageFinder : public sVirtual
{
public:
    int m_msg;                  // +0x04
    unsigned int m_p1;          // +0x08
    unsigned int m_p2;          // +0x0c
    bool m_enabled;             // +0x10
    CMessageFinder(int msg, unsigned int p1, unsigned int p2);
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
};

// Crew AI of the player's boat (Game +0x7f0; Mission MisFight.h CCrewAI): every submarine
// order is offered to it first.  Slot name is ours.
class SubCmd;
class CCrewAI
{
public:
    VSLOT(0); VSLOT(1); VSLOT(2); VSLOT(3); VSLOT(4); VSLOT(5); VSLOT(6); VSLOT(7); VSLOT(8);
    virtual void OnSubCommand(int cmd, int p1, int p2, int p3, SubCmd *handler);    // slot 9
};

struct PosObject
{
    PAD(0, 0x28);
    struct { PAD(0, 0x74); float m_74; } *m_28;     // +0x28
    PAD(0x2c, 0x5c);
    float x;            // +0x5c
    PAD(0x60, 0x64);
    float z;            // +0x64
    PAD(0x68, 0x94);
    float m_94;         // +0x94
};

class DepthCalc
{
public:
    VSLOT(0);
    virtual float Compute(double x, double z);  // slot 1
};

class Game
{
public:
    PAD(0, 0xc4);
    struct { PAD(0, 0x2240); PosObject *pos; } *m_c4;  // +0xc4
    PAD(0xc8, 0x79c);
    struct { PAD(0, 8); DepthCalc *calc; } *m_79c;     // +0x79c
    PAD(0x7a0, 0x7f0);
    CCrewAI   *m_crewAI;                                // +0x7f0
    PAD(0x7f4, 0x7f8);
    PosObject *m_7f8;                                 // +0x7f8
    PAD(0x7fc, 0x83c);
    CGameInfo     *m_interface;                         // +0x83c
};

// game/GameInfoSensor.h's CGameInfoTorpedo (net type 0x8ca0), as far as SubCmd uses it:
// SubCmd::InstantSave posts every live torpedo (list head 0x5fefc4), SubCmd::HandleMessage
// attaches a received one to its target (0x501590).
class CGameInfoTorpedo : public sController, public MsgNet::CMessage
{
public:
    bool               m_counted;   // +0x64
    CGameInfoTorpedo  *m_next;      // +0x68  s_head list
    void AttachToTarget();                      // 0x501590
    static CGameInfoTorpedo *s_head;            // 0x5fefc4
};

// Kernel runtime object answering Message(0xab0220ba): the multiplayer master.
class IMultiplayer
{
public:
    VSLOT(0); VSLOT(1); VSLOT(2); VSLOT(3); VSLOT(4); VSLOT(5); VSLOT(6); VSLOT(7); VSLOT(8); VSLOT(9);
    VSLOT(10); VSLOT(11); VSLOT(12); VSLOT(13); VSLOT(14); VSLOT(15); VSLOT(16); VSLOT(17); VSLOT(18);
    VSLOT(19); VSLOT(20); VSLOT(21); VSLOT(22); VSLOT(23); VSLOT(24); VSLOT(25); VSLOT(26); VSLOT(27);
    VSLOT(28); VSLOT(29); VSLOT(30);
    virtual int GetMode();                      // slot 31
};

#endif
