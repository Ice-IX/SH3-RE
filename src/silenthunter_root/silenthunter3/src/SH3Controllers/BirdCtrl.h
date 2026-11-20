// BirdCtrl.h - the "BirdCtrl" render controller: a flock of ten birds ("Pescarus" geometry)
// circling around its object (__FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\sh3controllers\BirdCtrl.h"; EngAlloc lines
// 163 (Clone) and 197 (CreateInstance) must stay).  Class and member names not attested (FITTED);
// the layout follows the original's code.
#ifndef SH3CONTROLLERS_BIRDCTRL_H
#define SH3CONTROLLERS_BIRDCTRL_H
#include "SH3CtlCommon.h"

#define BIRDCTRL_CLASSID 0xE7A12D14
#define MSG_ORIGIN_SHIFT 0x4A342CBD     // Message: the world origin moved by (float *)b
#define BIRD_COUNT 10

// FITTED: the vector helpers are inline functions with pointer parameters (the copy temps of an
// inlined pointer parameter give the original's code: BirdState's constructor schedules the ten
// inlined element constructors as the original only through VecInit, both BirdCtrl constructors were
// 156 bytes long with plain stores; SyncPositions/GetCenter through VecCopy/VecAdd).  Names not attested.
inline void VecInit(float *v, float x, float y, float z) { v[0] = x; v[1] = y; v[2] = z; }

// one bird's state (0x70 bytes)
struct BirdState
{
    float pos[3];                   // +0x00
    float dir[3];                   // +0x0C  heading (0, 0, 1)
    float sep[3];                   // +0x18  separation from the neighbours
    float align[3];                 // +0x24  the neighbours' mean heading
    unsigned short nNear;           // +0x30
    float speed;                    // +0x34  0.1
    float yaw;                      // +0x38
    float pitch;                    // +0x3C
    float roll;                     // +0x40
    float turn;                     // +0x44  yaw rate
    float w[BIRD_COUNT];            // +0x48  closeness to every bird (symmetric)
    BirdState()
    {
        VecInit(pos, 0, 0, 0);
        VecInit(dir, 0, 0, 1.0f);
        yaw = 0;
        pitch = 0;
        roll = 0;
        turn = 0;
        speed = 0.1f;
    }
};

class BirdCtrl : public sRenderController
{
public:
    BirdState    m_Birds[BIRD_COUNT];   // +0x040
    sObject     *m_pBirdObj[BIRD_COUNT]; // +0x4A0
    float        m_Goal[3];         // +0x4C8  where the flock flies to
    char         _pad4d4[0x1C];     // +0x4D4
    int          m_nMode;           // +0x4F0  0 player, 1 circling, 2 another unit
    sObject     *m_pUnit;           // +0x4F4
    sAutoPointer m_Target;          // +0x4F8
    float        m_fModeTime;       // +0x524
    bool         m_bActive;         // +0x528
    float        m_Home[3];         // +0x52C
    char         _pad538[0x18];     // +0x538
    Transform3D  m_Tr;              // +0x550  model -> flight orientation
    bool         m_bGroup;          // +0x584  units nearby
    float        m_GroupDir[3];     // +0x588
    float        m_fGroupTime;      // +0x594
    bool         m_b598;            // +0x598
    sVirtual    *m_pSound;          // +0x59C
    float        m_fTime;           // +0x5A0
    bool         m_bInit;           // +0x5A4

    BirdCtrl(sRuntimeInstance **list, unsigned int id);   // 0x10002500
    BirdCtrl(BirdCtrl &other);           // 0x10002760
    virtual ~BirdCtrl() {}
    virtual unsigned int GetClassID() { return BIRDCTRL_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == BIRDCTRL_CLASSID || sRenderController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool b);

    void Scatter(float *at);                    // 0x10001550
    void UpdateFlock(float dt);                 // 0x10001680
    void SyncPositions();                       // 0x100021d0
    void GetCenter(float *c);                   // 0x10002380
    void FindBirdGroup(bool *found, float *dir);        // 0x10002020 (thiscall; this unused)
    bool FindBirdUnit(sObject **out);                   // 0x10002110
    void BirdAhead(float *dir, float *from, float *out); // 0x10002330
// How the flock behaves (BirdCtrl.cpp):
//
// Setup (first Action): ten clones of the scene object "Pescarus" (a seagull model) are made
// siblings of the controller's object, hidden; the object gets an empty geometry so it is
// rendered (BeforeRender does nothing itself), and a sound controller (class 0x382A769F) on the
// object is looked up for the flock's cries.
//
// Appearance: once a second the game root's unit grid is scanned for other units within one
// grid cell of the player (FindBirdGroup, "units nearby": near land or other ships).  When
// there are some, the flock appears 100 units ahead of the player in their direction at a
// height of 4 and its goal is the player's boat.  When there are none and no bird is within
// 100 units of the player any more, the flock is hidden again (otherwise it returns home).
//
// Goals while active (m_nMode, switched every 150 s of active time):
//   0  follow the player's boat; after 150 s look for another unit within 80 units (mode 2),
//      else start circling (mode 1)
//   1  circle the player on a radius of 20 at a height of 0..4 (one turn in about 190 s)
//   2  follow that unit until 150 s are up or it is more than 160 units from the player
//
// Flight (UpdateFlock, a boids model, run with dt * 6): neighbours closer than 1 unit get a
// closeness weight; birds separate (strongly above 80% closeness) and align their heading with
// their neighbours (factor 1.5); each steers towards the goal (weight 0.5), away from units it
// gets within twice their geometry radius of, and up when below height 2.1 (and climbs hard
// below 0.1).  Pitch changes by 0.02/s up to +-0.8 rad; speed stays between 0.1 and 0.4 and
// drops while climbing; turning banks the bird (roll = -20 x turn rate).
//
// MSG_ORIGIN_SHIFT: when the world origin is moved, all positions are shifted with it.
//
// Units here are world units of the scene; the code does not say more about their scale.
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) BirdCtrl(*this); }
};

class BirdCtrlClass : public CRuntimeProps
{
public:
    BirdCtrlClass() { ExportClass("BirdCtrl", "Bird Flock Manager Controller.", (RuntimeCategory)1001, 0); }
    virtual unsigned int GetClassID() { return BIRDCTRL_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id, unsigned int)
// The runtime class "BirdCtrl" (render controller, category 1001) has no properties; id is the
// game root, kept in g_pBirdRoot.  (The comment lines here are padding for line 197.)
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
    { return new(__FILE__, __LINE__) BirdCtrl(list, id); }
};

#endif // SH3CONTROLLERS_BIRDCTRL_H
