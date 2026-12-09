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

// The contacts (Mission): the own boat's (g_pOwnContact, its platform is the boat's CSubmarine), the
// highlighted and the source contact (g_pHighlighted, g_pSourceContact, g_nSelPart: MisSelection.cpp).
#include "../../Mission/MisSelection.h"
#include "../../Mission/PlatformsInfo.h"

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

// The torpedo data computer (Mission's CTDC / CTargetPtr).
#include "../../Mission/TDC.h"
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
// Player-side helper driving the boat's weapon stations (Mission MisFight.h; CSubTargeting +0x24).
#include "../../Mission/WeaponStations.h"
#include "../../Mission/GunTargeting.h"
#include "../../Mission/SubTargeting.h"
extern CSubTargeting *g_pSubWeapon;  // 0x5546c4 (Mission MisContacts.cpp)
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
