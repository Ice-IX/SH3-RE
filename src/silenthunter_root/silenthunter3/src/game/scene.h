// scene.h -- the simulation front end (CGameSim: world/scene loader, units, crew figures,
// render loop) of the scene TU (name guessed; sh3.exe 0x4d68f0-0x4db64f) and its helper
// classes.  Layout from the code; names are guesses.  Part of sh3.exe (game library).  Scene units: 10 m.
#ifndef GAME_SCENE_H
#define GAME_SCENE_H

#include "scene_decls.h"         // first: IMessageNet.h through /I ../MessageNet/
#include "gameinfo.h"
#include "ConfigureMan.h"
#include "WaterObject.h"
#include "Terrain.h"
#include "SunHalo.h"
#include "Env.h"

// Loader of .sim/.dsd/.zon scene files (vtable 0x52d5f8).
class CSceneLoader : public cEngAnswer
{
public:
    CGameSim *m_sim;                            // +0x2250
    bool      m_2254;                           // +0x2254
    bool      m_2255;                           // +0x2255
    char      m_cwd[0x104];                     // +0x2256 working directory at start-up
    PAD(0x235a, 0x235c);

    CSceneLoader(int port, CGameSim *sim) : cEngAnswer(port) { m_sim = sim; m_2254 = false; m_2255 = false; }
    sObject *World() { return (sObject *)_unk_0x2240; }

    virtual int Answer(int, int, int);          // 0x4da190
    virtual bool CheckVersion(_iobuf *f);       // 0x4d7720
    void LoadFile(char *file);                  // 0x4d76d0
    char *Chunk() { return (char *)_unk_0x2010; }  // data of the current chunk
    sRuntimeInstance *Clones() { return *(sRuntimeInstance **)((char *)this + 0x201c); }
};

// Engine loader callback handed to IEngLoader::SetEngineLoader (vtable 0x52d7dc).
class CSceneEngLoader : public IEngLoader
{
public:
    CSceneLoader *m_loader;                     // +0x04

    CSceneEngLoader(CSceneLoader *loader) { m_loader = loader; }

    virtual bool Load(char *file);              // 0x4d7780
    virtual void LoadQuiet(char *file);         // 0x4d77c0
};

// A loaded unit model in the scene's unit library (vtable 0x52d608, 0x2c bytes).
class CUnitModel : public sRefTarget
{
public:
    sRefTarget *m_model;                        // +0x28

    CUnitModel(sRuntimeInstance **list) : sRefTarget(list) { m_model = 0; }
    __declspec(noinline) virtual ~CUnitModel() { if (m_model) m_model->DeleteMe(); }   // 0x4d6910: in class and not inlined: sh3.exe has ??_GCUnitModel 0x4d68f0 in front of it at the head of the object (the in-class constructor is compiled there, ??_G on demand behind it, the destructor behind ??_G; cl-emission-order.md "An in-class __declspec(noinline) dtor"); fableL6
};

// A unit instance placed in the world (vtable 0x52d634, 0x34 bytes).
class CUnitInstance : public sRefTarget
{
public:
    sRefTarget *m_object;                       // +0x28
    sVirtual   *m_extra;                        // +0x2c
    CGameSim   *m_scene;                        // +0x30

    CUnitInstance(sRuntimeInstance **list, sRefTarget *obj, CGameSim *scene);  // 0x4d6930
    virtual ~CUnitInstance();                   // inline, below CGameSim
    virtual unsigned int GetClassID() { return 0x7c5c6cff; }
    virtual bool IsKindOf(unsigned int id) { return id == 0x7c5c6cff || sRefTarget::IsKindOf(id); }
};

// Scene node that hides its sibling chain while m_hideSiblings is set (vtable 0x52d700).
class CSiblingSwitch : public sObject
{
public:
    bool     m_hideSiblings;                    // +0xb4
    sObject *m_savedSibling;                    // +0xb8

    // Appends itself at the end of the children of `parent`.
    // The constructors of this header's three node classes are compiled inside scene.cpp, not at
    // the class (fableL10; sh3.exe's import order, re/docs/cl-emission-order.md): scene.cpp defines
    // them as inlines between its functions.  CSceneNode's body must stay visible to the other
    // users (Terrain.cpp's EditLocations 0x50a1d0 has it inlined): SCENE_BODY keeps it in class
    // for them and declares it only for scene.cpp (FITTED form; same line count as before).
#ifdef SCENE_CPP
#define SCENE_BODY(body) ;
#else
#define SCENE_BODY(body) body
#endif
    CSiblingSwitch(sObject *parent, bool hide);
    virtual void Action(float dt);              // 0x4d6da0
};

// Plain scene node (vtable 0x52d988) and sector node (vtable 0x52dde8).
class CSceneNode : public sObject
{
public:
    CSceneNode(sObject *parent) SCENE_BODY(: sObject(parent, 0, 0) {})   // scene.cpp: inline in front of CSceneLoader::LoadFile
};
// NOTE: Kernel.h's client view has no declared ~sSectorAlignedBox: the original ??_G
// (0x4dab80) calls ~sSector directly (see ENGINE_HEADERS.md, pass 4 and pass 5).
class CSceneSector : public sSectorAlignedBox
{
public:
    CSceneSector(sObject *parent, sRuntimeInstance **list);   // __forceinline, scene.cpp (behind CSceneLoader::Answer)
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
    sObject      *m_b4;                         // +0x0b4  equipment object library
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
    sVirtual     *m_7e8;                        // +0x7e8  CSimData (+0x40 platforms library)
    CMisUnitsConfig *m_units;                   // +0x7ec
    CCrewAI      *m_7f0;                        // +0x7f0
    CUnitModel   *m_models;                     // +0x7f4  unit model library (sRefTarget list)
    sObject      *m_player;                     // +0x7f8
    sObject      *m_7fc;                        // +0x7fc  interior parts of the player's submarine
    sObject      *m_800;                        // +0x800
    sObject      *m_804;                        // +0x804
    sObject      *m_lights;                     // +0x808  the "Sky" object (Ambient, SunLight)
    sObject      *m_sun;                        // +0x80c  its "Sun" child
    sObject      *m_810;                        // +0x810
    sObject      *m_814;                        // +0x814  its siblings are updated every sub step
    sRefTarget   *m_818;                        // +0x818
    CSunHalo     *m_sunHalo;                    // +0x81c
    float         m_820;                        // +0x820
    float         m_seconds;                    // +0x824  seconds of the current hour
    float         m_hours;                      // +0x828
    SYSTEMTIME    m_time;                       // +0x82c  current game time
    CGameInfo    *m_gameInfo;                   // +0x83c
    MsgNet::TIDManager<MsgNet::IBaseObject> *m_idManager;  // +0x840
    MsgNet::IMessenger *m_messenger;            // +0x844
    float         m_848;                        // +0x848  countdown (s)
    float         m_84c;                        // +0x84c
    int           m_850;                        // +0x850
    int           m_854;                        // +0x854
    sMaterial     m_858;                        // +0x858
    int           m_900;                        // +0x900  post effect requested for this frame
    float         m_postEffect;                 // +0x904
    SSceneStats   m_stats;                      // +0x908
    CTimer *m_92c;                              // +0x92c
    float         m_930;                        // +0x930
    float         m_worldOffset[3];             // +0x934  shift applied to the world origin
    bool          m_940;                        // +0x940
    bool          m_texturesHigh;               // +0x941  [VIDEO] TextureResolutionHigh
    float         m_particleDensity;            // +0x944  [VIDEO] ParticleDensity / 100 (message 13)
    int           m_948;                        // +0x948  constructor argument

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
ENG_ASSERT_OFFSET(CGameSim, m_858, 0x858);
ENG_ASSERT_SIZE(CSceneLoader, 0x235c);

// CUnitInstance::~CUnitInstance() is an inline of scene.cpp, defined in front of CGameSim::~CGameSim:
// sh3.exe has ??_GCUnitInstance 0x4d7810 there (with ??_GCSkyController and ??_GCCrewFigure behind it), not behind
// the constructor 0x4d6930 (fableL6).
//
// (Line count of this header kept as it was during the comment pass: the ENG_ASSERT lines name
// typedefs by __LINE__.)
//

#endif
