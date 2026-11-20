// CameraCmd_decls.h -- declarations CameraCmd.cpp needs beyond ../SH3Commands.h.
// (Local stand-ins until the engine / sh3.exe headers are shared.)
#ifndef SH3COMMANDS_CAMERACMD_DECLS_H
#define SH3COMMANDS_CAMERACMD_DECLS_H

#include "../SH3Commands.h"

// sCamera (Kernel.h), ITimeComprManager / GetTimeComprManager /
// GetGameplaySettings (Utils.h) come from ../_pending_engine_decls.h.

// ------------------------------------------------------------- sh3.exe
extern struct sUnitContact *g_pAimedContact;                        // 0x5547f0 (Mission/MisSelection.cpp)
extern sUnitContact *g_pOwnContact;                                 // 0x554698 (Mission/MisContacts.cpp)
sObject *FindTaggedObject(sObject *obj, int id);          // 0x477c30 (SH3 PageDeckgun.cpp; recursive search)
inline sObject *CamFindTaggedObject(sObject *obj, int id);   // CameraCmd.cpp (FITTED, emission order)

// Mission/MisContacts.cpp, Mission/MisSelection.cpp (the type names are Mission's).
struct SCamera;
struct SelObject;
void LockTargetInView(SCamera *cam, bool lock);                     // 0x4b4f20
bool IsTargetLocked();                                              // 0x4b47a0
void FireGunsInView(SCamera *cam);                                  // 0x4b4f70
SelObject *GetSelectedTargetObject();                               // 0x4b8620
struct CContactsManager { void *CycleTarget(void *current, bool backwards); };   // 0x4b4430
// 0x5546c4: Mission declares it as a CSubTargeting*, but CameraCmd calls the
// CContactsManager member CycleTarget on it.
extern struct CSubTargeting *g_pSubWeapon;                          // 0x5546c4 (Mission/MisContacts.cpp)
extern class CGame *g_pGame;                                        // 0x5449b0 (game/Game.cpp)

// Fields read by offset (layouts not shared yet).
#define CC_FIELD(p, type, off) (*(type *)((char *)(p) + (off)))
// The player unit (SH3Commands::s_pSH3Commands->target): station objects
// searched by FindTaggedObject / handed to SelectTarget.
#define PU_STATIONS(u)      CC_FIELD(u, sObject *, 0x7f8)   // +0x7F8 weapon / bridge stations (SelectTarget, IsTargetInList)
#define PU_COMMAND_ROOM(u)  CC_FIELD(u, sObject *, 0x7fc)   // +0x7FC
#define PU_RADIO_ROOM(u)    CC_FIELD(u, sObject *, 0x800)   // +0x800
#define PU_CONNING(u)       CC_FIELD(u, sObject *, 0x804)   // +0x804
#define PU_SCENE(u)         CC_FIELD(u, char *, 0xc4)       // +0x0C4; its +0x2240 is the free camera's target
#define GPS_NO_EXTERNAL_CAMS(gs) CC_FIELD(gs, int, 0x34)    // GameplaySettings +0x34 (as in MenuCmd_decls.h)
#define GAME_REMOTE_CAM(g)  CC_FIELD(g, sRuntimeInstance *, 0xd4)   // CGame +0xD4
#define CONTACT_HEADING(c)  CC_FIELD(c, float, 0x64)        // sUnitContact +0x64 (Menu/NavMap.cpp m_heading)

// The CAMMSG_SET_TARGET record (CameraCmd::SelectTarget builds the same one).
struct CamTargetMsg {
    int id;                 // camera / station id, -1: none
    sRefTarget *target;
    bool flag;
    bool b9;
    bool bA;
    // FITTED: a setter; DoCommand evaluates the target before it stores id, target, flag.
    void Set(int i, sRefTarget *t, bool f) { id = i; target = t; flag = f; }
};

// Messages understood by the camera manager object (sCamera::camlist child 0x2e3ddbb1).
// The names of e004 and e02b are guesses from the commands that send them.
#define CAMMSG_LEAVE_VIEW       0xce48e004  // free camera, map / log / crew pages
#define CAMMSG_SET_TARGET       0xce48e005
#define CAMMSG_GET_TARGETS      0xce48e009
#define CAMMSG_GET_CAMERA       0xce48e00a
#define CAMMSG_IS_EXTERNAL      0xce48e00c
#define CAMMSG_TURN_LEFT        0xce48e00f
#define CAMMSG_TURN_RIGHT       0xce48e010
#define CAMMSG_TURN_UP          0xce48e011
#define CAMMSG_TURN_DOWN        0xce48e012
#define CAMMSG_MOVE_FORWARD     0xce48e013
#define CAMMSG_MOVE_BACKWARD    0xce48e014
#define CAMMSG_STRAFE_LEFT      0xce48e015
#define CAMMSG_STRAFE_RIGHT     0xce48e016
#define CAMMSG_STRAFE_UP        0xce48e017
#define CAMMSG_STRAFE_DOWN      0xce48e018
#define CAMMSG_ROT_LEFT         0xce48e019
#define CAMMSG_ROT_RIGHT        0xce48e01a
#define CAMMSG_ROT_UP           0xce48e01b
#define CAMMSG_ROT_DOWN         0xce48e01c
#define CAMMSG_GET_ZOOM         0xce48e01e
#define CAMMSG_ZOOM_IN          0xce48e020
#define CAMMSG_ZOOM_OUT         0xce48e021
#define CAMMSG_ZOOM_STEP        0xce48e022  // p1 1 = in / 0 = out, p2 1 = cycle
#define CAMMSG_SET_AIMED_OBJECT 0xce48e026  // the aimed contact's object (0: none)
#define CAMMSG_TIGHT_TOGGLE     0xce48e027
#define CAMMSG_VIEW_TO_HEADING  0xce48e02b

#endif
