// Sim.h - the base controllers of SH3Sim.act and the simulation manager _SimMan.  The file name
// is attested (__FILE__ "../Sim/Sim.h": the EngAlloc calls of _SimMan's Clone, line 237, and of
// its runtime class's CreateInstance, line 252; keep both lines in place).  Every class, member
// and constant name below is ours unless a comment says otherwise; re/docs/sh3sim.md.
//
// The first /GL object of SH3Sim (Sim.cpp) emits the header inlines of this file
// (0x10001000-0x100021ff); every controller TU includes it.
#ifndef SIM_SIM_H
#define SIM_SIM_H
#include "../Kernel/Kernel.h"
#include "../MessageNet/IMessageNet.h"
#include "../property/property.h"
#include "../Utils/GameplaySettings.h"
#include "../SH3Sim/SimMessages.h"

// Class IDs.  _SimMan's (0x3880b761) is its runtime class's GetClassID too.
#define SIMCONTROLLER_CLASSID   0x2DD7AA04
#define SIMLINKED_CLASSID       0x2B7BCB83
#define SIMMAN_CLASSID          0x3880B761
#define SIMNETCTL_CLASSID       0x2DD7CA00
#define SIMMANNET_CLASSID       0x48EBBDF3
#define GAMESIM_CLASSID         0x775ABC28      // sh3.exe's CGameSim (game/scene.h)

// Messages (sVirtual::Message ids).
#define SIMMSG_QUERYKIND        0x9B191BF3      // p1: class id; returns the controller if IsKindOf
#define SIMMSG_SETNET           0xF2127783      // p1: unsigned char[2] {master, create}
#define SIMMSG_LINKDELETED      0x3FD9A7C3      // a CSimLink's target was deleted
#define SIMMSG_LIGHT            0xF235          // _SimMan: (re)collect the lights

// The scene root of sh3.exe, the owner of the sim controllers: game/GameSim.h's CGameSim.  The TUs
// that read its members include Sim/SimScene.h (game/GameSim.h; windows.h for its SYSTEMTIME); the
// others only hold the pointer.  (Was a FITTED stand-in with m_pScene +0xC4 and m_814: the real
// class's m_loader, whose World() is the world root at +0x2240, and m_814.)
class CGameSim;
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

// A link to another sRefTarget: the link sits in the target's subObjects list, so the target
// deletes it (DeleteMe) when it dies; the link then clears *m_ppNotify and tells its owner.
class CSimLink : public sRefTarget
{
public:
    bool          m_bOwned;                 // +0x28  DeleteMe deletes the link itself too
    sRefTarget   *m_pTarget;                // +0x2C
    void        **m_ppNotify;               // +0x30  cleared when the target dies
    sVirtual     *m_pOwner;                 // +0x34  gets Message(m_nMsg, m_p1, m_p2)
    int           m_nMsg;                   // +0x38
    unsigned int  m_p1;                     // +0x3C
    unsigned int  m_p2;                     // +0x40

    CSimLink() : sRefTarget(0)
    {
        m_bOwned = false;
        m_pTarget = 0;
        m_ppNotify = 0;
        m_pOwner = 0;
        m_nMsg = m_p1 = m_p2 = 0;
    }
    void SetOwner(sVirtual *owner, int msg) { m_p1 = 0; m_p2 = 0; m_pOwner = owner; m_nMsg = msg; }   void Attach(sVirtual *owner, int msg) { m_pOwner = owner; m_p1 = 0; m_p2 = 0; m_nMsg = msg; }   void Own(sVirtual *owner, int msg) { m_pOwner = owner; m_nMsg = msg; m_p1 = 0; m_p2 = 0; }   // our names (CSimLinked's copy ctor; Own: its owner-less ctor)
    void Notify()
    {
        if (m_ppNotify)
            *m_ppNotify = 0;
        if (m_pOwner)
            m_pOwner->Message(m_nMsg, m_p1, m_p2);
    }
    void Set(sRefTarget *target);
    virtual void DeleteMe();
};

class CSimController;

// The network side of a controller: a controller that is also a message (registered ID) and a
// save/load object.  Members: TU 30 (SimNet.cpp, 0x1002ce00); the dtor is inline (??_G 0x1001ee80).
class CSimNetCtl : public sController, public CSimObjMsg, public ISaveLoad
{
public:
    CSimController *m_pCtl;                 // +0x80  the controller it serves (its m_pNet)

    __declspec(noinline) CSimNetCtl(CSimController *ctl);    // FITTED noinline: out of line in the original (this edi, ctl ebx)
    virtual ~CSimNetCtl() {}
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int id) { return id == SIMNETCTL_CLASSID || id == 0x11 || sRefTarget::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual void Action(float dt);
    virtual int OnNetMessage(CSimMsg *msg);                                 // 14  received
    virtual int SendNetMessage(int msg, unsigned int p1, unsigned int p2);  // 15  master side
    virtual void Refresh() {}                                              // 16
    virtual void SerializeState(CMsgStream *s);                            // 17
    // IBaseObject / IMessage
    virtual void *GetInterface(unsigned int iid, unsigned short role);
    virtual unsigned short GetObjectType() { return 0; }
    virtual bool HandleMessage(IBaseObject *sender);
    virtual unsigned int GetPhysicalDest() { return 2; }
    virtual void Serialize(CMsgStream *s);
    // ISaveLoad
    virtual void ConfigObject(unsigned int cfg);
    virtual int InstantSave(IMessenger *messenger, char const *const file, char const *const name);

    static void operator delete(void *p) { EngFree(p); }
    void Send(sRefTarget *target, int create, unsigned int id); __declspec(noinline) bool Start();   // FITTED noinline
};

// _SimMan's network side.
class CSimManNet : public CSimNetCtl
{
public:
    int m_n84;                              // +0x84

    CSimManNet(CSimController *ctl) : CSimNetCtl(ctl) { m_n84 = 0; }
    virtual unsigned int GetClassID() { return SIMMANNET_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SIMMANNET_CLASSID || CSimNetCtl::IsKindOf(id); }
    virtual void Refresh();
    virtual void SerializeState(CMsgStream *s);
    virtual int InstantSave(IMessenger *messenger, char const *const file, char const *const name);
};

class _SimMan;
// The base of every sim controller: a render controller of an object of the game's scene.
class CSimController : public sRenderController
{
public:
    bool             m_bStarted;            // +0x40  Init() succeeded
    CSimController  *m_pRoot;               // +0x44  the original of a clone chain
    CGameSim        *m_pGame;               // +0x48
    GameplaySettings *m_pSettings;          // +0x4C  the realism options (e.g. unlimited fuel/battery/air)
    bool             m_bMaster;             // +0x50  this machine simulates the object
    CSimNetCtl      *m_pNet;                // +0x54

    static _SimMan  *s_pSimMan;
    static void     *s_p44980;          // list of the sim units
    static void     *s_p44984;          // list of the running torpedoes (filled by amun_Torpedo::Init)
    static void     *s_ap44988[1024];   // slots of the live ammunition objects
    static void     *s_p45988;          // list of the AI commanders

    CSimController(sRuntimeInstance **list, sObject *owner) : sRenderController(list)
    {
        m_bStarted = false;
        m_pRoot = this;
        m_pGame = (owner && owner->IsKindOf(GAMESIM_CLASSID)) ? (CGameSim *)owner : 0;
        m_pSettings = GetGameplaySettings();
        m_bMaster = true;
        m_pNet = 0;
    }
    CSimController(CSimController &other);
    // (no declared destructor: the ??_G of CSimLinked calls ~sRenderController directly)
    virtual unsigned int GetClassID() { return SIMCONTROLLER_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SIMCONTROLLER_CLASSID || id == 0x13 || id == 0x11 || sRefTarget::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual void Action(float dt);
    virtual void DeleteMe();
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool) { return true; }
    virtual _SimMan *GetSimMan() { return s_pSimMan; }                     // 16
    virtual void *Get44980() { return s_p44980; }                          // 17
    virtual void *Get44984() { return s_p44984; }                          // 18
    virtual void *Get44988(int i) { return s_ap44988[i]; }                 // 19
    virtual void *Get45988() { return s_p45988; }                          // 20
    virtual void Destroy(bool detach);                                     // 21
    virtual int Init();                                                    // 22
    virtual void Update(float dt) {}                                       // 23
    virtual void CreateNet() {}                                            // 24

    void RemoveTarget(bool detach, bool del)
    {
        sObject *obj = (sObject *)target;
        if (obj->parent) {
            if (detach)
                SimDetach(obj, obj->parent);
            obj->parent->RemoveChild(obj, true, del);
        } else if (del)
            obj->DeleteMe();
    }
    // World <-> scene coordinates (the scene is the world / 10, shifted by the world root).
    void ToScene(float *out, CEarthCoords *pos);
    void FromScene(CEarthCoords *pos, float *v);
    void ToSceneScaled(float *out, CEarthCoords *pos);
    void FromSceneScaled(CEarthCoords *pos, float *v);

    static void SimDetach(sObject *obj, sObject *parent);
    static void SimWrapPos(CEarthCoords *pos);
};

// A sim controller holding a link to another controller (FindController).  // FITTED
class CSimLinked : public CSimController
{
public:
    CSimLink m_Link;                        // +0x58
    __forceinline CSimLinked(sRuntimeInstance **list) : CSimController(list, 0) { m_Link.Own(this, SIMMSG_LINKDELETED); }   // FITTED (CSimAttached's attaching ctor: owner, msg, p1, p2; forceinline)
    CSimLinked(sRuntimeInstance **list, sObject *owner);   CSimLinked(CSimLinked &other) : CSimController(other) { m_Link.Attach(this, SIMMSG_LINKDELETED); }
    virtual unsigned int GetClassID() { return SIMLINKED_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SIMLINKED_CLASSID || CSimController::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual bool OnLinkDeleted() { return true; }                          // 25

    sRuntimeInstance *FindController(sObject *obj, unsigned int id, unsigned int p);
    __declspec(noinline) void SetLink(sRefTarget *target);   // FITTED noinline (out of line in the original: this ecx, target eax)
};

// The simulation manager, one per scene (s_pSimMan): wave heights, lights, controller state.
class _SimMan : public CSimController
{
public:
    float         m_fDt;                    // +0x58  the last Update's dt
    unsigned int  m_nLightState;            // +0x5C  sCamera::dLightState at the last collect
    int           m_nLights;                // +0x60
    CSimLink      m_aLights[50];            // +0x64  [0] the sun (+0xA8: "SunLight")
    float         m_fLight;                 // +0xDAC  mean luminance of the scene's lights (below 0.21: night for the AI)
    float         m_fDB0;                   // +0xDB0  a scene range (m) from CGameSim; presumably where the fog starts
    float         m_fDB4;                   // +0xDB4  10000; the fog range (m) the sensors' Fog factor uses (AIFight.cpp)
    float         m_fWaves;                 // +0xDB8  1; the sea state: mean absolute wave height of the sea grid
    bool          m_bDBC;                   // +0xDBC  set in the frame in which m_fLight crossed the night threshold

    _SimMan(sRuntimeInstance **list, sObject *owner);
    _SimMan(_SimMan &other);
    virtual ~_SimMan();
    virtual unsigned int GetClassID() { return SIMMAN_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SIMMAN_CLASSID || CSimController::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) _SimMan(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual int Init();
    virtual void Update(float dt);
    virtual void CreateNet() { new CSimManNet(this); }
    virtual float GetLight() { return m_fLight; }                         // 25
    static __declspec(noinline) void SetInstance(_SimMan *p);     // FITTED noinline
    float WaveHeight(float x, float z, float *v);                          // 0x100018c0 (this eax, v edi; v: in/out)   // our name  (sea surface height at world x, z in metres)
};

class _SimManClass : public CRuntimeProps
{ public:
    _SimManClass() { ExportClass("_SimMan", "_SimMan Action Controller.", (RuntimeCategory)1000, 0); }
    virtual unsigned int GetClassID() { return SIMMAN_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int) {
        return new(__FILE__, __LINE__) _SimMan(list, (sObject *)id0); }
};

// Sim.cfg ("./Data/Cfg/Sim.cfg"), read once by a static loader.
// The AI gunners' limits ([AI Cannons], [AI AA guns]).
struct SSimAIWeapon
{
    float fMaxFireRange;                    // metres
    float fMaxErrorAngle;                   // radians (degrees in the file)
    float fMaxFireWait;                     // seconds
};
// The detection model of one sensor kind ([Visual] [Radar] [Hydrophone] [Sonar]); how each
// factor enters the detection chance: cmdr_AIFight::Detect (AIFight.cpp) and
// docs/mechanics/simulation.md.  A factor of 0 in the file switches its term off.
struct SSimDetection
{
    float fDetectionTime;                   // inverted: 1 / s
    float fLoseTime;                        // inverted
    float fSensitivity;
    float fHeightFactor;                    // inverted
    float fFogFactor;                       // inverted
    float fLightFactor;                     // inverted
    float fWavesFactor;                     // inverted
    float fEnemySurfaceFactor;              // inverted
    float fEnemySpeedFactor;                // 1.94175 / x
    float fSpeedFactor;                     // 1.94175 / x
    float fNoiseFactor;                     // inverted
};
extern float g_fWavesAmplitude;
extern float g_fWavesAttenuation;
extern SSimAIWeapon g_SimAIWeapons[2];      // AI Cannons, AI AA guns
extern SSimDetection g_SimDetection[4];     // Visual, Radar, Hydrophone, Sonar
extern float g_fLostContactTime;            // seconds (minutes in the file): how long a lost contact is remembered

// Hierarchy helpers of the controller TUs (cdecl: some are passed as callbacks).   // our names
typedef void (*SimCtlFn)(sRuntimeInstance *list, sRuntimeInstance *except, unsigned int id, bool invert);
float SimClamp(float x, float lo, float hi);
float SimMax(float a, float b);
__declspec(noinline) sRuntimeInstance *SimFindCtl(sObject *obj, unsigned int id, bool recurse);   // FITTED noinline (18 callers, never inlined in the original)
void SimStopCtls(sRuntimeInstance *list, sRuntimeInstance *except, unsigned int id, bool invert);
void SimResetCtls(sRuntimeInstance *list, sRuntimeInstance *except, unsigned int id, bool invert);
void SimRunCtls(sRuntimeInstance *list, sRuntimeInstance *except, unsigned int id, bool invert);
void SimForAllCtls(sObject *obj, SimCtlFn fn, sRuntimeInstance *except, unsigned int id, bool invert);
void SimMessageAll(sRefTarget *obj, int msg, unsigned int p1, unsigned int p2, unsigned int id);
__declspec(noinline) void SimSetVisible(sObject *obj, bool visible);   // FITTED noinline (out of line in obj_Extensible::Update)
void SimSetVisibleIf(sObject *obj, int key, bool visible);
sObject *SimFindByName(sObject *obj, const char *name);
void SimUpdateMatrices(sObject *obj, int flags, bool act);

// An auto list with a counter or owner (obj_Hydro, wpn_Cannon) (vftable 0x10033e10; its ??_G is the ICF survivor 0x10019320).   // FITTED
struct SSimAutoList : public sAutoList
{
    union { int m_nC; CSimController *m_pCtl; };    // +0x0C  the member (a unit list: its controller)
    SSimAutoList() : sAutoList(0) { m_nC = 0; }   SSimAutoList(sAutoList **list, int c) : sAutoList(list) { m_nC = c; }   // FITTED (cmdr_AIShip::vf32's role lists)
};

// Clear a link: detach from the target and notify the owner (CSimLink's inline pattern; AICmdr.h and
// Funnel.cpp had their own copies).  At the end of the file: the __LINE__ of _SimMan's news above stays.   // FITTED
__forceinline void SimUnlink(CSimLink *l)   // FITTED forceinline (LTCG keeps it out of line otherwise)
{
    if (l->m_pTarget) {
        l->Remove();
        l->m_pTarget = 0;
        l->Notify();
    }
}

#endif // SIM_SIM_H
