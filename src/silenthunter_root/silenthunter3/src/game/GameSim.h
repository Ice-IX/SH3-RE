// GameSim.h -- the simulation front end CGameSim (scene.cpp, 0x554a88 g_pSim) and its scene loader, apart from
// scene.h so that the game's other parts (Mission, Menu, SH3) can include the one declaration: only the classes
// held by value are included, the rest is declared.  Part of sh3.exe (game library).
#ifndef GAME_GAMESIM_H
#define GAME_GAMESIM_H

#include <windows.h>                 // SYSTEMTIME
#include "../Kernel/Kernel.h"
#include "IMessageNet.h"            // via /I ../MessageNet/
#include "WaterObject.h"

#ifndef PAD
#define PAD(from, to) char _pad_##from[(to) - (from)]
#endif

class CGameSim;
class CSceneEngLoader;
class CTerrain;
class CMission;
class CSimData;
class CMisUnitsConfig;
class CCrewAI;
class CUnitModel;
class CSunHalo;
class CGameInfo;
class CTimer;
class CIniFile;
class CUnit;

// Loader of .sim/.dsd/.zon scene files (vtable 0x52d5f8).
class CSceneLoader : public cEngAnswer
{
public:
    CGameSim *m_sim;                            // +0x2250
    bool      m_loadingLibrary;                 // +0x2254 set while CGameSim::LoadObjectLibrary loads
    bool      m_bNoLights;                      // +0x2255 Answer rejects object chunks with lights ("This file must not have
                                                //         lights."): set after the scene files load and while the library loads
    char      m_cwd[0x104];                     // +0x2256 working directory at start-up
    PAD(0x235a, 0x235c);

    CSceneLoader(int port, CGameSim *sim) : cEngAnswer(port) { m_sim = sim; m_loadingLibrary = false; m_bNoLights = false; }
    sObject *World() { return root; }

    virtual int Answer(int, int, int);          // 0x4da190
    virtual bool CheckVersion(_iobuf *f);       // 0x4d7720
    void LoadFile(char *file);                  // 0x4d76d0
    char *Chunk() { return data; }         // data of the current chunk
    sRuntimeInstance *Clones() { return clones; }
};

// Fog range and colour (start/end relative to CGameSim::m_fogDistance).
struct SFogParams
{
    float        start;
    float        end;
    unsigned int color;
};

// Object statistics gathered by CGameSim::Message(1)/(2) (+0x908).
struct SSceneStats
{
    int  numObjects;            // +0x00
    int  numControllers;        // +0x04
    int  numType1;              // +0x08  controllers of class 0x2d4176a5
    int  numType2;              // +0x0c  controllers of class 0x39eeeba5
    int  numKeyCtl;             // +0x10  controllers of kind 0x12
    int  numKeyCtlRunning;      // +0x14
    int  sizeType1;             // +0x18  sum of their Message(1000) answers
    int  sizeType2;             // +0x1c
    bool enabled;               // +0x20  gather them every frame

    void Clear(bool enable)
    {
        memset(this, 0, sizeof(*this));
        enabled = enable;
    }
};

class CGameSim : public sObject
{
public:
    sObject      *m_equipmentLib;               // +0x0b4  equipment object library
    sObject      *m_libObjects;                 // +0x0b8  objects of the library (detached global list)
    sGeometry    *m_libGeometries;              // +0x0bc
    sMaterial    *m_libMaterials;               // +0x0c0
    CSceneLoader *m_loader;                     // +0x0c4
    CSceneEngLoader *m_engLoader;               // +0x0c8
    sCamera       m_camera;                     // +0x0cc
    CWaterObject  m_water;                      // +0x2a8
    CTerrain     *m_terrain;                    // +0x79c
    float         m_camPitch;                   // +0x7a0  start camera angles (LoadScene)
    float         m_camYaw;                     // +0x7a4
    SFogParams    m_fogAbove;                   // +0x7a8  fog above the water (SetupSky)
    SFogParams    m_fogUnder;                   // +0x7b4  fog under the water
    float         m_fogDistance;                // +0x7c0
    float         m_waterColor0[3];             // +0x7c4  underwater colour gradient
    float         m_waterAlpha0;                // +0x7d0
    float         m_waterColor1[3];             // +0x7d4
    float         m_waterAlpha1;                // +0x7e0
    CMission     *m_mission;                    // +0x7e4  (+0x2778 visibility, +0x281c ordnance)
    CSimData     *m_simData;                    // +0x7e8  the unit database (SimData.dll)
    CMisUnitsConfig *m_units;                   // +0x7ec
    CCrewAI      *m_crewAI;                     // +0x7f0  the crew AI of the player's boat (Mission/MisFight.h)
    CUnitModel   *m_models;                     // +0x7f4  unit model library (sRefTarget list)
    sObject      *m_player;                     // +0x7f8
    sObject      *m_controlRoom;                // +0x7fc  the player's interior parts: <class>_CR.dat (LoadScene)
    sObject      *m_radioRoom;                  // +0x800  <class>_RR.dat
    sObject      *m_conningTower;               // +0x804  <class>_CT.dat
    sObject      *m_lights;                     // +0x808  the "Sky" object (Ambient, SunLight)
    sObject      *m_sun;                        // +0x80c  its "Sun" child
    sObject      *m_terrainNode;                // +0x810  the node the terrain sectors are created under
    sObject      *m_lastAction;                 // +0x814  the "LastAction" node: its siblings are updated every sub step
    sRefTarget   *m_colManager;                 // +0x818  SH3Collisions' SH3ColManager
    CSunHalo     *m_sunHalo;                    // +0x81c
    float         m_precipitation;              // +0x820  rain intensity (CRain, SEnvMgr)
    float         m_seconds;                    // +0x824  seconds of the current hour
    float         m_hours;                      // +0x828
    SYSTEMTIME    m_time;                       // +0x82c  current game time
    CGameInfo    *m_gameInfo;                   // +0x83c
    MsgNet::TIDManager<MsgNet::IBaseObject> *m_idManager;  // +0x840
    MsgNet::IMessenger *m_messenger;            // +0x844
    float         m_fadeTime;                   // +0x848  colour fade countdown (s)
    float         m_fadeLength;                 // +0x84c
    int           m_fadeColorFrom;              // +0x850
    int           m_fadeColorTo;                // +0x854
    sMaterial     m_postEffectMat;              // +0x858  full-screen material of the post effect
    int           m_postEffectMode;             // +0x900  post effect requested for this frame
    float         m_postEffect;                 // +0x904
    SSceneStats   m_stats;                      // +0x908
    CTimer *m_timer;                            // +0x92c  g_Timer
    float         m_opticalZoom;                // +0x930  the active camera's optical zoom (CCameraManager::Action; 1: none); scales the waves
    float         m_worldOffset[3];             // +0x934  shift applied to the world origin
    bool          m_bRestartRequested;          // +0x940  (the pages ask for the mission restart)
    bool          m_texturesHigh;               // +0x941  [VIDEO] TextureResolutionHigh
    float         m_particleDensity;            // +0x944  [VIDEO] ParticleDensity / 100 (message 13)
    char *(*m_getString)(int id);               // +0x948  string table lookup (the constructor argument)

    CGameSim(char *(*getString)(int id));       // 0x4daba0 (SH3 Game.cpp passes GetMenuString)
    virtual ~CGameSim();                        // 0x4d78a0
    virtual unsigned int GetClassID() { return 0x775abc28; }
    virtual bool IsKindOf(unsigned int id) { return id == 0x775abc28 || sObject::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);    // 0x4d9eb0
    virtual void Action(float dt);              // 0x4d7190
    virtual sObject *CreateUnitObject(CUnit *unit, char *cls);     // 0x4db4e0 (slot 17)

    void SetupSky();                            // 0x4d6dd0
    void LoadScene();                           // 0x4d7fe0
    void LoadMuseumScene();                     // 0x4d8a00
    void DrawMuseum();                          // 0x4d90f0
    void LoadTimeCompression(CIniFile *ini);    // 0x4d7620
    bool IsInRange(sObject *obj, bool career);  // 0x4d7670
    void LoadUnit(char *name, char *file, int type, int sensors);   // 0x4d7a90
    sObject *CreateFigure(char *headFile, char *headTex, char *bodyFile, char *bodyTex,
                          char *extraFile, char *extraTex);         // 0x4d7ce0
    void LoadObjectLibrary();                         // 0x4d9c10
    void PlaceEquipment(sObject *node, CUnit *unit, sObject *root);  // 0x4db080
    void LoadEffects();                         // 0x504130 (SunHalo.cpp)
    void ReleaseEffects();                      // 0x504160 (SunHalo.cpp)
    void RenderPostEffect();                    // 0x504170 (SunHalo.cpp)
};
ENG_ASSERT_OFFSET(CGameSim, m_water, 0x2a8);
ENG_ASSERT_OFFSET(CGameSim, m_terrain, 0x79c);
ENG_ASSERT_OFFSET(CGameSim, m_lights, 0x808);
ENG_ASSERT_OFFSET(CGameSim, m_gameInfo, 0x83c);
ENG_ASSERT_OFFSET(CGameSim, m_postEffectMat, 0x858);
ENG_ASSERT_SIZE(CSceneLoader, 0x235c);

extern CGameSim *g_pSim;            // 0x554a88 (Mission/MisUnitsConfig.cpp)

#endif // GAME_GAMESIM_H
