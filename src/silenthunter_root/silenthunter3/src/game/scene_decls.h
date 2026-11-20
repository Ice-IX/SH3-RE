// scene_decls.h -- declarations the scene TU needs from other parts of sh3.exe (piece E
// globals).  The game-library classes come from their own headers (gameinfo.h,
// WaterObject.h, Terrain.h, SunHalo.h; included by scene.h).  Names are descriptive
// guesses; sh3match infers the addresses from the relocations.  Part of the sh3.exe game
// library sources.
#ifndef GAME_SCENE_DECLS_H
#define GAME_SCENE_DECLS_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <io.h>
#include <direct.h>
#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"
#include "../Utils/Utils.h"
#include "IMessageNet.h"            // via /I ../MessageNet/

#ifndef PAD
#define PAD(from, to) char _pad_##from[(to) - (from)]
#endif

class CGameSim;
class CUnit;

// ---- piece E (sh3.exe's own objects) ----
extern bool g_bHideParticles;       // 0x566639  Ctrl+P toggle
extern char g_szLoading[];          // 0x5661b8  file being loaded (for error reports)
extern char g_szLoadErrors[];       // 0x566238  comma separated list of files that failed
extern char *g_unitFileExt[6];      // 0x53d250  unit file extensions tried by LoadUnit
void VecSub(float *out, float *a, float *b);    // 0x449be0 (SH3/Pages/MenuMovie.cpp)

// ---- mission units configuration (scene +0x7ec; Mission/MisUnitsConfig.h CMisUnitsConfig);
// only the members used here ----
class CMisUnitsConfig : public MsgNet::IBaseObject
{
public:
    virtual void *GetInterface(unsigned int iid, unsigned short role);
    virtual unsigned short GetObjectType();
    virtual MsgNet::SIDNet &GetID();
    virtual bool HandleMessage(MsgNet::IBaseObject *sender);
    virtual ~CMisUnitsConfig();                 // slot 4
    virtual void vf05();
    virtual void vf06();
    virtual void vf07();
    virtual void vf08();
    virtual void vf09();
    virtual void RemoveUnit(sRefTarget *unit);      // slot 10 OnUnitRemoved
    virtual void ResetUnitObject(CUnit *unit);      // slot 11
    virtual int OnUnitSpawned(CUnit *unit, sObject *obj);       // slot 12

    CMisUnitsConfig(class CGameSim *sim);                    // 0x4ba830 (Mission, 0x2c60 bytes)
    char   _pad_0x04[0x28 - 0x04];
    double m_d28;                       // +0x28
    char   _pad_0x30[0x6c - 0x30];
    long   m_nCampaignDay;              // +0x6c
    long   m_nCampaignMonth;            // +0x70
    long   m_nCampaignYear;             // +0x74
    char   _pad_0x78[0x88 - 0x78];
    CUnit *m_pPlayerUnit;               // +0x88
    char   _pad_0x8c[0x2c60 - 0x8c];

    char *GetUnitTexture(CUnit *unit, char *key, int *index);   // 0x4b9260 (Mission)
    void UpdateLogic(float dt);                                 // 0x4bbc70 (Mission)
    void Reset();                                               // 0x4b9a70
    void SetupPlayerUnit();                                     // 0x4b8de0
    void Init(unsigned int seed);                               // 0x4bac10
    void ApplyPlayerNames();                                    // 0x4b90d0
    int GetPlayerPlatformValue();                               // 0x4b8d60 (char*: class name of the player's unit)
    void RegisterUsedNames();                                   // 0x4b95f0
    void RegisterNationNames();                                 // 0x4b9970
    void SpawnUnits(bool force);                                // 0x4bb3b0
};

// Sensors controller of the player's unit (Sensors/Sensors.h, ctor 0x518670, 0x274 bytes).
struct CSensorsCtl : public sRenderController
{
    char _pad_0x40[0x274 - 0x40];
    CSensorsCtl(sRuntimeInstance **list, unsigned int id);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool);
};

// Environment parameters attached to the "Sky" object (sub-object id {0, 0x2c913c15}).
// Field names describe where SetupSky copies them (see Sea.h for the CSeaWaves members).  This
// is how a scene's sky file sets the sea look, the waves and the fog of an environment.
struct SSkyEnvironment : public sRuntimeInstance
{
    float waveHeight;           // +0x18 -> sea +0x10 (copied with the next two as one vector: the tile x scale)
    float sea14;                // +0x1c          vertical wave scale
    float sea18;                // +0x20          tile z scale
    float sea2c;                // +0x24
    int   water334;             // +0x28
    float sea20;                // +0x2c
    float sea24;                // +0x30
    float seaNormalScale;       // +0x34
    float sea5c;                // +0x38
    unsigned int seaColor1;     // +0x3c
    unsigned int seaColor2;     // +0x40
    float seaAmplitude;         // +0x44
    float seaWindSpeed;         // +0x48
    float seaSmallWaves;        // +0x4c
    float seaDispersion;        // +0x50
    float seaChoppiness;        // +0x54
    float seaWindDirX;          // +0x58
    float seaWindDirZ;          // +0x5c
    float fog7a8;               // +0x60 (divided by fogDistance)
    float fog7ac;               // +0x64 (divided by fogDistance)
    unsigned int fogColor;      // +0x68
    unsigned char sea58;        // +0x6c
    float sea50;                // +0x70
    float sea54;                // +0x74
    float sea60;                // +0x78
    float sea64;                // +0x7c
    char  _pad_0x80[4];
    float fogDistance;          // +0x84
    char  _pad_0x88[4];
    float fog7b4;               // +0x8c (divided by fogDistance)
    float fog7b8;               // +0x90 (divided by fogDistance)
    unsigned int fogUnderColor; // +0x94
    float water330;             // +0x98
    unsigned int color7c4;      // +0x9c
    float fog7d0;               // +0xa0
    unsigned int color7d4;      // +0xa4
    float fog7e0;               // +0xa8
    int   seaCutoff;            // +0xac
    float seaCutoffScale;       // +0xb0
    float sea68;                // +0xb4
};

// CGameInfo members called by the scene whose gameinfo.h declarations have the wrong
// argument lists (CheckDepthReports takes 2 arguments, UpdateReports 3 different ones).
struct CGameInfoCalls
{
    void CheckDepthReports(CGameSim *sim, float dt);            // 0x4fb150
    void UpdateReports(int *state, CGameSim *sim, float dt);    // 0x4fa9f0
};

// Simulation object at CGameSim +0x7f0 (updated every sub step).
class CCrewAI : public sVirtual     // Mission MisFight.h (crew AI of the player's boat)
{
public: char _pad_0x04[0x158 - 0x04];
    CCrewAI(char *sim);                                         // 0x4c3eb0 (Mission MisFight.cpp)
    virtual void Update(float dt);                              // slot 4
    virtual void Start();                                       // slot 5
};

void CountCrewGrades(int *a, int *b, int *c);   // 0x440180 (SH3/Pages/CareerUtils.h)
// (s_interiorFiles 0x53d290, the parts of the player's submarine interior, is a function static of CGameSim::LoadScene)
extern bool g_bSceneDirty;          // 0x566644  forces one update while the time is stopped

// Scene file loading state (piece E globals).
extern sVirtual *g_loadProgress;    // 0x56663c  told about every chunk (Message(g_loadProgressMsg, size, 0))
extern int g_loadProgressMsg;       // 0x566640
extern bool g_bNoLighting;          // 0x566638  loads every object unlit
// (g_bObjectUnlit 0x566890 is scene.cpp's own static: only CSceneLoader::Answer uses it)
// (g_bObjectFlag2 0x566891, the file header had flag 2 set, and g_triangleObject 0x56688c, the object that will be
// rendered as plain triangles, are function statics of CSceneLoader::Answer as well)
extern unsigned int g_ctlType;      // 0x5661b0  type of the controller chunk being loaded
extern signed char g_ctlKeySize[];  // 0x53d268  key size of each controller type (+4 for the time)
extern char *g_ctlTypeName[];       // 0x53d270

// Screen-space quad used for overlays (sh3.exe 0x5666f0, four sPoints of 0x3c bytes).
struct SQuadPoint
{
    float pos[3];               // +0x00
    Quat  color;                // +0x0c
    char  _pad_0x1c[0x3c - 0x1c];
};
// (s_quad 0x5666f0 and s_quadPoints 0x53d2c0 -> s_quad[0..3] are function statics of CGameSim::DrawMuseum:
// they lie among its other statics, behind the object's namespace-scope data)

// The frame stopwatch (SH3 Timer.h CTimer, Timer.cpp g_Timer 0x544878), CGameSim +0x92c.
class CTimer
{ public:
    virtual void Update(unsigned mask);
    virtual float GetSeconds(int channel);                      // slot 1
};
extern CTimer g_Timer;

#define TAG_CFG     0x23676663      // "cfg#": placeholder resolved through the unit configuration
#define TAG_NULL    0x4c4c554e      // "NULL": no equipment

#endif
