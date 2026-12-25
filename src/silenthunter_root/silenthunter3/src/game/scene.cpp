// scene.cpp (name guessed) -- the simulation front end CGameSim: scene/world loading,
// unit model library, crew figures, sky, render loop.  Code 0x4d68f0-0x4db64f.  Huge functions are STUBs with approximate or summarised bodies (see TU_MAP.md).
#define SCENE_CPP    // scene.h: CSceneNode's constructor is declared only; this file defines it (inline) in front of CGameSim::LoadScene
#include "scene.h"
#include "../ModApi/ModHooks.h"   // the mod API events (MOD_API_STEP1_WORKPLAN.md WP2): empty macros unless SH3MOD_ENABLED
#include "../ModApi/ModFilterHooks.h"   // SH3F_ENV_PROFILE (step 2 WP5; the plain value without the API)
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../Modernization/Modernization.h"
#else                                       // without the community patches: the vanilla tokens
#define MOD_CAM_SETPARAMS(cam, a, b, c, d, e, f, g, h, i, j)   cam.SetParameters(a, b, c, d, e, f, g, h, i, j)
#define MOD_RT_ASPECT(a)                    a
#define MOD_SCENE_END(cam)
#endif
#include "../Stability/Stability.h"
#include "../Stability/StateDump.h"    // [Debug] StateDump
#include "../Stability/LoadTimeHooks.h"    // [Debug] LoadTimeLog: the loads' phases (LT_*)
#include "../Mission/MisFight.h"       // CCrewAI (m_crewAI)
static bool g_bLoadErrors = false;  // 0x5661b4
// (g_bObjectUnlit 0x566890, the object being loaded was made unlit, is a function static of CSceneLoader::Answer, as g_triangleObject and g_bObjectFlag2)
// FUNCTION: SH3 0x004d6910
// CUnitModel::~CUnitModel (in class, scene.h)
// FUNCTION: SH3 0x004d6930
CUnitInstance::CUnitInstance(sRuntimeInstance **list, CUnit *unit, CGameSim *scene) : sRefTarget(list)
{
    m_unit = unit;
    m_scene = scene;
    ID[0] = 0xa667529f;
    ID[1] = 0x7c5c6cff;
    m_selTarget = 0;
}
// The constructors of the two classes whose vftables this TU emits (WaterObject.h, ConfigureMan.h) are inlines defined here.
inline CSkyController::CSkyController(sRuntimeInstance **list, CGameSim *scene) : sRenderController(list) { sController::Reset(); m_scene = scene; }
inline CCrewFigure::CCrewFigure(sRuntimeInstance **list) : sRuntimeInstance(list) { m_extra = 0; m_headPart2 = 0; m_headPart1 = 0; m_head = 0; m_body = 0; m_rankTex = 0; m_rankCleared = false; }
void AddLoadError(); void ReportLoadErrors(char *what); void SetDefaultMaterial(sObject *obj, sMaterial *mat, int flags); void AppendToList(sAutoList **list, sAutoList *node); void LinkList(sAutoList **list, sAutoList *node); void VecCopy(float *d, float *s); void VecDiff(float *out, float *a, float *b); void SetVector(float *v, float x, float y, float z); void SetPosition(sObject *obj, float x, float y, float z); void ReplaceMaterial(sObject *obj, sMaterial *from, sMaterial *to); void AddUnitModel(CGameSim *scene, char *name); void SetTexture(sGeometry *geom, char *tex, int bumpFormat); void LoadLogged(CSceneLoader *l, char *file); void LoadLoggedQuiet(CSceneLoader *l, char *file);   // the helpers are defined behind their users
// Part of sh3.exe (game library).  CGameSim is the 3D game world shown by the menus' 3D views
// and the simulation: the scene loader, the object/unit model libraries (data/Library), the sea
// (m_water), the terrain, the sky, the mission (SimData) and the career/game state (CGameInfo).
// Scene coordinates are 10 m units (unit positions in metres * 0.1); the world node is shifted
// to keep the player near the origin (m_worldOffset).
//
// Construction: [VIDEO] settings of the main config, the scene loader (and the engine loader
// hook), the object library, SimData / mission / terrain / unit configuration / crew AI,
// the collision manager "SH3ColManager", CGameInfo, the network id manager and messenger,
// the post-effect textures and the time-compression table.
// FUNCTION: SH3 0x004daba0
CGameSim::CGameSim(char *(*arg)(int id))
    : sObject(0, 0, 0), m_camera(0, 0, 0.0f, 0.0f, 1.0f, 1.0f, 1000.0f, 0.08f, 0.8f, 1.0f), m_water(0, 0),
      m_postEffectMat((unsigned int)-1, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0)
{
    m_stats.Clear(false);
    local.flag = false;
    world.flag = false;
    m_texturesHigh = g_MainCfg.GetPrivateProfileYesNo("VIDEO", "TextureResolutionHigh", true);
    m_particleDensity = g_MainCfg.GetPrivateProfileFloat("VIDEO", "ParticleDensity", 100.0f);
    m_particleDensity = __max(0.0f, m_particleDensity);
    m_particleDensity = __min(100.0f, m_particleDensity) * 0.01f;
    m_libObjects = 0;
    m_libGeometries = 0;
    m_libMaterials = 0;
    m_equipmentLib = 0;
    m_camYaw = 0.0f;
    m_camPitch = 0.0f;
    m_loader = new CSceneLoader(0x65, this);
    getcwd(m_loader->m_cwd, 0x104);
    m_engLoader = new CSceneEngLoader(m_loader);
    // IEngLoader (Utils.h) declares the Load/LoadQuiet virtuals: the polymorphic primary
    // base at +0.
    IEngLoader::SetEngineLoader(m_engLoader);
    LT_LOAD_BEGIN("game start (CGameSim)", -1);     // [Debug] LoadTimeLog: ends at the next frame
    LT_PHASE("LoadObjectLibrary (data/Library, data/Animations)");
    LoadObjectLibrary();
    LT_PHASE_END();
    m_loader->SetWorld(this);
    m_camera.world.t[1] = 0.3f;
    sCamera::EnableSpecular(true, 0.15625f);
    m_sun = 0;
    m_simData = new CSimData;
    m_mission = new CMission;
    m_terrain = new CTerrain(this);
    LT_PHASE("CSimData::Deserialize");
    m_simData->Deserialize();
    LT_PHASE_END();
    LT_PHASE("CMisUnitsConfig, CCrewAI, CGameInfo");
    m_units = new CMisUnitsConfig((CGameSim *)this);
    m_crewAI = new CCrewAI(this);
    m_models = 0;
    m_player = 0;
    m_controlRoom = 0;
    m_radioRoom = 0;
    m_conningTower = 0;
    m_lights = 0;
    m_colManager = (sRefTarget *)sRuntimeClass::Create("SH3ColManager", &subObjects, (uintptr_t)this, 0);
    if (m_colManager)
        m_colManager->refcount = 2;
    m_sunHalo = 0;
    m_precipitation = 0.0f;
    m_hours = 0.0f;
    m_seconds = 0.0f;
    ID[0] = 4;
    ID[1] = 1;
    m_gameInfo = new CGameInfo(this, true);
    LT_PHASE_END();
    LT_LOAD_READY();
    m_idManager = MsgNet::GetDefaultIDManager();
    m_idManager->SetNumWorlds(8);
    char trace[0x400];
    DWORD size;
    char user[0x400];
    user[0] = 0;
    size = sizeof(user);
    GetUserNameA(user, &size);
    strcpy(trace, "app_id_");
    strcat(trace, user);
    strcat(trace, ".trace");
    m_idManager->SetTraceFile(trace);
    m_messenger = MsgNet::GetDefaultMessenger();
    m_messenger->SetIDManager(m_idManager);
    m_fadeLength = 0.0f;
    m_fadeTime = 0.0f;
    m_fadeColorTo = 0;
    m_fadeColorFrom = 0;
    LoadEffects();
    m_postEffectMode = 0;
    m_postEffect = 0.0f;
    m_timer = &g_Timer;
    m_opticalZoom = 1.0f;
    m_terrainNode = 0;
    m_bRestartRequested = false;
    m_getString = arg;
    sAssocTable::GlobalRepository.Set(0x656d6167, (uintptr_t)this);    // "game"
    m_lastAction = 0;
    LoadTimeCompression(&g_MainCfg);
    g_bHideParticles = g_MainCfg.GetPrivateProfileYesNo("VIDEO", "HideParticlesNearView", false);
}

// Replaces the "cfg#<key>" placeholder nodes of a unit hierarchy by the equipment objects
// configured for the unit, and the "cfg#<key>" materials by the configured textures.
// FUNCTION: SH3 0x004db080
void CGameSim::PlaceEquipment(sObject *node, CUnit *unit, sObject *root)
{
    sObject *next = node->sibling;
    int index;
    if (node->name && *(unsigned int *)node->name == TAG_CFG)
    {
        sObject *src = 0;
        sObject *clone = 0;
        char *equip = m_units->GetUnitTexture(unit, node->name + 4, &index);
        if (equip)
        {
          if (*(unsigned int *)equip != TAG_NULL)
          {
            if (tolower(node->name[4]) == 'z')
            {
                LoadUnit(equip, equip, -1, -1);
                CUnitModel *m = (CUnitModel *)m_models->FindByName(equip);
                if (m)
                    src = (sObject *)m->m_model;
            }
            else
            {
                sStdNameFinder finder(equip);
                if (m_equipmentLib->child)
                    src = m_equipmentLib->child->HierarchySweep(&finder, 0, 2);
            }
            if (src)
            {
                clone = (sObject *)src->Clone();
                clone->RecCloneSubHierarchy(src);
                clone->ChangeParent(node->parent, true);
                clone->local = node->local;
                clone->local.flag = true;
                SetDefaultMaterial(clone, root->geometry->materials[tolower(node->name[4]) == 'm'], 1);
                AppendToList((sAutoList **)&clone->subObjects, node->subObjects);
                sController *c;
                for (c = (sController *)node->renderControllers; c; c = (sController *)c->next)
                    c->Assign(clone, 0, 0);
                LinkList((sAutoList **)&clone->renderControllers, (sAutoList *)node->renderControllers);
                for (c = node->controllers; c; c = (sController *)c->next)
                    c->Assign(clone, 0, 0);
                LinkList((sAutoList **)&clone->controllers, node->controllers);
                node->subObjects = 0;
                node->renderControllers = 0;
                node->controllers = 0;
                if (tolower(node->name[4]) == 'k')
                {
                    sRuntimeInstance *sel = clone->subObjects->FindByID(0, 0x1d477b17, 0);
                    if (sel)
                        *(int *)sel->Message(0x2714, 0, 0) = index;
                }
            }
            else
            {
                WriteLog("Object(equipment) %s not found in library.\n", equip);
                AddLoadError();
            }
          }
        }
        else
        {
            WriteLog("Equipment %s not found on unit %s.\n", node->name + 4, unit->m_pszName);
            AddLoadError();
        }
        node->parent->RemoveChild(node, false, true);
        node = clone;
    }
    if (node)
    {
        if (node->geometry)
        {
            for (int i = 0; i < node->geometry->numMaterials; i++)
            {
                char *key = node->geometry->materials[i]->name;
                if (!key || *(unsigned int *)key != TAG_CFG)
                    continue;
                char *tex = m_units->GetUnitTexture(unit, key + 4, &index);
                if (!tex || node->geometry->materials[i]->textures[0])
                    continue;
                if (*(unsigned int *)tex != TAG_NULL)
                {
                    ReplaceMaterial(root, node->geometry->materials[i],
                                    (sMaterial *)node->geometry->materials[i]->Clone());
                    node->geometry->materials[i]->name[0] = '_';
                    if (strstr(tex, "CRM_"))
                        node->geometry->materials[i]->textures[0] = LoadTgaTexture(tex, 0x40, 2, 0);
                    else
                        node->geometry->materials[i]->textures[0] = LoadTgaTexture(tex, 0xc, 0x85, 0);
                    if (node->geometry->materials[i]->textures[0])
                    {
                        if (node->geometry->materials[i]->textures[0]->matFlags & 0x40)
                            node->geometry->materials[i]->alphaTest = true;
                        node->geometry->materials[i]->textures[0]->refcount++;
                    }
                    node->geometry->materials[i]->Action(0);
                }
                else
                {
                    node->geometry->materials[i]->DeleteMe();
                    if ((node->geometry->materials[i] = new sMaterial(0, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0)) != 0)
                        node->geometry->materials[i]->refcount++;
                }
            }
        }
        if (node->child)
            PlaceEquipment(node->child, unit, root);
    }
    if (next)
        PlaceEquipment(next, unit, root);
}

// Creates the 3D object of a mission unit from its class model and places it in the world.
// FUNCTION: SH3 0x004db4e0
sObject *CGameSim::CreateUnitObject(CUnit *unit, char *cls)
{
    sObject *obj = 0;
    CUnitModel *m = (CUnitModel *)m_models->FindByName(cls);
    if (m)
    {
        obj = (sObject *)m->m_model->Clone();
        m_loader->World()->AddChild(obj);
        obj->RecCloneSubHierarchy((sObject *)m->m_model);
        SetPosition(obj, (float)(unit->m_dX * 0.1 - m_loader->World()->local.t[0]),
                    (float)(unit->m_fY * 0.1f - m_loader->World()->local.t[1]),
                    (float)(unit->m_dZ * 0.1 - m_loader->World()->local.t[2]));
        obj->local.Rotate(1, -(unit->m_fHeading * 0.017453292f), 1);
        obj->local.flag = true;
        if (obj->child)
            PlaceEquipment(obj->child, unit, obj);
        if (unit->m_nCommander == 1)
        {
            m_player = obj;
            CSensorsCtl *sensors = new CSensorsCtl((sRuntimeInstance **)&obj->renderControllers, (unsigned int)(uintptr_t)this);
            sensors->Assign(obj, 0, 0);
            sensors->Reset();
        }
        new CUnitInstance(&obj->subObjects, unit, this);
        sRuntimeInstance *sel = obj->subObjects->FindByID(0, 0x1d477b17, 0);
        if (sel)
            *(int *)sel->Message(0x2714, 0, 0) = unit->m_nCargoInt;
    }
    m_units->OnUnitSpawned(unit, obj);
    return obj;
}

// ---- the object's namespace-scope data (sh3.exe .data 0x53d250
// .data in definition order; cl writes the string literals of namespace-scope initialisers at the head of the
// object's .rdata, last definition first (sh3.exe 0x52d588 "byte" .. 0x52d5f0 "*.dat": the first bytes of piece A).
char *g_unitFileExt[6] = { "*.dat", "*.dsd", "*.sim", "*.zon", "*.cam", "*.val" };                      // 0x53d250
signed char g_ctlKeySize[8] = { 4, 12, 16, 4, 24, 2, 1, 0 };                                            // 0x53d268
char *g_ctlTypeName[8] = { "float", "point3", "quat", "RGBA", "TM", "morph", "texcoord", "byte" };      // 0x53d270
// .bss: g_ctlType is the one uninitialised global (in front of the zero-initialised group, which cl keeps in
// definition order: g_bLoadErrors at the head of the file, then these; cl-data-order.md).  The function statics
// follow in their own sections (s_statsBack 0x566648, s_quad, s_overlay, the guard 0x566888, then Answer's
// 0x56688c g_triangleObject / 0x566890 g_bObjectUnlit / 0x566891 g_bObjectFlag2).
unsigned int g_ctlType;             // 0x5661b0
char g_szLoading[0x80] = {0};       // 0x5661b8
char g_szLoadErrors[0x400] = {0};   // 0x566238
bool g_bNoLighting = false;         // 0x566638
bool g_bHideParticles = false;      // 0x566639
sVirtual *g_loadProgress = 0;       // 0x56663c
int g_loadProgressMsg = 0;          // 0x566640
bool g_bSceneDirty = false;         // 0x566644

// Out-of-line copies emitted with the vtables of this TU:
inline CUnitInstance::~CUnitInstance() { if (m_unit) m_scene->m_units->OnUnitRemoved(m_unit); delete m_selTarget; }   // defined here, in front of ~CGameSim
// Saves the HideParticlesNearView setting if it was toggled in game (Ctrl+P), then tears down
// the loader, libraries, terrain, mission and game info.
// FUNCTION: SH3 0x004d78a0
CGameSim::~CGameSim()
{
    bool hide = g_MainCfg.GetPrivateProfileYesNo("VIDEO", "HideParticlesNearView", false);
    if (g_bHideParticles != hide)
    {
        g_MainCfg.SetPrivateProfileYesNo("VIDEO", "HideParticlesNearView", g_bHideParticles,
                                         "Activate/deactivate with Ctrl+P (in order to avoid NVIDIA problem)");
        g_MainCfg.SaveFile(false);
    }
    SetFileCallback(0, 0);
    m_loader->Answer(0, 0, 0);
    sObject::RemoveChild(m_loader->World(), false, false);
    m_equipmentLib->DeleteMe();
    while (*m_loader->objectList)
        (*m_loader->objectList)->DeleteMe();
    delete m_loader;
    delete m_engLoader;
    IEngLoader::SetEngineLoader(0);
    delete m_terrain;
    delete m_units;
    delete m_crewAI;
    delete m_mission;
    delete m_simData;
    if (m_colManager)
        m_colManager->DeleteMe();
    delete m_gameInfo;
    ReleaseEffects();
}

// Loads a unit class into the model library: <file>.dat/.dsd/.sim/.zon/.cam/.val in turn.  Units
// of types 0..13, 100..104, 300..306, 400..408 get a GameInfoMonitoringSensors controller when
// `sensors` is 1 (GameInfoSensor.cpp).  The files must produce exactly one top-level object.
// FUNCTION: SH3 0x004d7a90
void CGameSim::LoadUnit(char *name, char *file, int type, int sensors)
{
    if (m_models->FindByName(name))
        return;
    sObject *before = m_loader->World()->child;
    for (unsigned int i = 0; i < sizeof(g_unitFileExt) / sizeof(g_unitFileExt[0]); i++)
    {
        char path[0x400];
        strcpy(path, file);
        strcat(path, g_unitFileExt[i] + 1);     // entries start with a wildcard ("*.sim")
        CSceneLoader *l = m_loader;
        l->merging = 1;
        WriteLog("\n****************** <%s> *******************\n", path);
        if (!l->Load(path))
            WriteLog("  Not Found.\n");
        l->merging = 0;
    }
    if (m_loader->World()->child != before)
    {
        AddUnitModel(this, name);
        CUnitModel *m = m_models;
        if (sensors == 1 && ((type >= 0 && type <= 13) || (type >= 100 && type <= 104) ||
                             (type >= 300 && type <= 306) || (type >= 400 && type <= 408)))
        {
            sRuntimeClass::Create("GameInfoMonitoringSensors", (sRuntimeInstance **)&m->m_model->controllers,
                                  (uintptr_t)this, type);
            if (m->m_model->controllers)
                m->m_model->controllers->Assign(m->m_model, 0, 0);
        }
    }
    if (m_loader->World()->child != before)
    {
        WriteLog("This file must contain a single unit");
        AddLoadError();
    }
}

// Returns the library model `name`, loading it if needed.
// FUNCTION: SH3 0x004d7c50
sRefTarget *FindOrLoadUnit(CGameSim *scene, char *name)
{
    CUnitModel *m = (CUnitModel *)scene->m_models->FindByName(name);
    if (!m)
    {
        sObject *before = scene->m_loader->World()->child;
        scene->m_loader->LoadFile(name);
        if (scene->m_loader->World()->child != before)
        {
            AddUnitModel(scene, name);
            m = scene->m_models;
        }
        else
            m = 0;
        if (scene->m_loader->World()->child != before)
        {
            WriteLog("This file must contain a single unit");
            AddLoadError();
        }
    }
    if (m)
        return m->m_model;
    return 0;
}

// Builds a 3D crew figure: body model (its "Body" part textured with bodyTex; a body material
// without texture gets a 256 x 32 "RankDeco<ptr>" render target for the rank decoration), head
// model under the body's DMY_Head dummy, optional extra model (headgear) under the dummy's first
// child.  Returns the body; the CCrewFigure controller sits in its subObjects.
// FUNCTION: SH3 0x004d7ce0
sObject *CGameSim::CreateFigure(char *headFile, char *headTex, char *bodyFile, char *bodyTex,
                                char *extraFile, char *extraTex)
{
    sRefTarget *src = FindOrLoadUnit(this, bodyFile); STAB_RETV(!src, 0)   // SIM-217: no body model (Game.cpp then needs a test too)
    sObject *body = (sObject *)src->Clone();
    body->RecCloneSubHierarchy((sObject *)src);
    CCrewFigure *fig = new CCrewFigure(&body->subObjects);
    for (fig->m_body = body->child; fig->m_body; fig->m_body = fig->m_body->sibling)
        if (strstr(fig->m_body->name, "Body"))
            break;
    STAB_DO(if (!fig->m_body || !fig->m_body->geometry || fig->m_body->geometry->numMaterials < 2) { body->Action(0.0f); return body; }) SetTexture(fig->m_body->geometry, bodyTex, 2);   // SIM-217: no "Body" part: the bare body
    if (!fig->m_body->geometry->materials[1]->textures[0])
    {
#ifdef _WIN64
        char name[] = "RankDecoxxxxxxxxxxxxxxxx";
        _ui64toa((unsigned __int64)(uintptr_t)fig->m_body, name + 8, 16);   // x64 audit PI-02: the whole address (two figures
                                                                            // 4 GB apart shared one texture by the low 32 bits)
#else
        char name[] = "RankDecoxxxxxxxx";
        itoa((int)(intptr_t)fig->m_body, name + 8, 16);
#endif
        fig->m_rankTex = Tex.AddTexture(name, 0, (MatFlag)0x28, (TexFormat)5, 0x100, 0x20,
                                        (DataFormat)6, (TexType)0, 1, true);
        fig->m_body->geometry->ReplaceMaterial(1, (sMaterial *)fig->m_body->geometry->materials[1]->Clone());
        fig->m_body->geometry->materials[1]->alphaTest = true;
        fig->m_body->geometry->materials[1]->textures[0] = fig->m_rankTex;
        fig->m_rankTex->refcount++;
    }
    src = FindOrLoadUnit(this, headFile); STAB_DO(if (!src) { body->Action(0.0f); return body; })   // SIM-217: no head model
    fig->m_head = (sObject *)src->Clone();
    fig->m_head->RecCloneSubHierarchy((sObject *)src);
    fig->m_head->local.Init(true, true);
    fig->m_head->local.flag = true;
    sObject *dummy;
    for (dummy = body->child; dummy; dummy = dummy->sibling)
        if (strstr(dummy->name, "DMY_Head"))
            break;
    STAB_DO(if (!dummy) { body->Action(0.0f); return body; }) sObject *hat = dummy->child;   // SIM-217: no DMY_Head dummy
    dummy->AddChild(fig->m_head);
    SetTexture(fig->m_head->geometry, headTex, 8);
    if (fig->m_body->geometry->numMaterials == 3)
        fig->m_body->geometry->ReplaceMaterial(2, fig->m_head->geometry->materials[0]);
    for (sObject *c = fig->m_head->child; c; c = c->sibling)
    {
        if (!fig->m_headPart1)
            fig->m_headPart1 = c;
        else
            fig->m_headPart2 = c;
        c->geometry->ReplaceMaterial(0, fig->m_head->geometry->materials[0]);
    }
    if (STAB_SEL(extraFile && hat && FindOrLoadUnit(this, extraFile), extraFile))   // SIM-217: no extra model or no slot for it
    {
        fig->m_extra = (sObject *)FindOrLoadUnit(this, extraFile)->Clone();
        fig->m_extra->local.Init(true, true);
        fig->m_extra->local.flag = true;
        hat->AddChild(fig->m_extra);
        SetTexture(fig->m_extra->geometry, extraTex, 2);
    }
    body->Action(0.0f);
    return body;
}
// The helpers from AddLoadError to CSiblingSwitch::Action.
// (CSceneNode's constructor is defined behind LoadScene.)

// Remembers that g_szLoading (the file being loaded) failed: appended once to g_szLoadErrors.
// FUNCTION: SH3 0x004d6a30
void AddLoadError()
{
    g_bLoadErrors = true;
    if (!strstr(g_szLoadErrors, g_szLoading))
    {
        STAB_RET(strlen(g_szLoading) + 2 > sizeof g_szLoading || strlen(g_szLoadErrors) + strlen(g_szLoading) + 2 > sizeof g_szLoadErrors) strcat(g_szLoading, ",");   // SIM-215: the list (1 KB) and the name (0x80) stay inside their buffers
        strcat(g_szLoadErrors, g_szLoading);
    }
}

// Shows the collected load errors in a message box (the text, including its spelling, is the
// original's) and clears the list.
// FUNCTION: SH3 0x004d6aa0
void ReportLoadErrors(char *what)
{
    if (!WriteMessage)
        return;
    char buf[0x4c8];
    STAB_DO(if (!g_szLoadErrors[0]) strcpy(g_szLoadErrors, ",")) g_szLoadErrors[strlen(g_szLoadErrors) - 1] = '.';   // SIM-215: an empty list wrote [-1]
    sprintf(buf, "%s loading error. See <Game.log>.\nResponsabili:\n%s", what, g_szLoadErrors);
    WriteMessage(buf);
    g_szLoadErrors[0] = 0;
    g_szLoading[0] = 0;
}

// Gives every untextured geometry of a hierarchy the material `mat`.
// FUNCTION: SH3 0x004d6b20
void SetDefaultMaterial(sObject *obj, sMaterial *mat, int flags)
{
    if (obj->geometry && !obj->geometry->materials[0]->textures[0])
        obj->geometry->ReplaceMaterial(0, mat);
    if (obj->sibling && (flags & 2))
        SetDefaultMaterial(obj->sibling, mat, 3);
    if (obj->child && (flags & 1))
        SetDefaultMaterial(obj->child, mat, 3);
}

// Appends `node` to the end of an sAutoList chain.
// FUNCTION: SH3 0x004d6b80
void AppendToList(sAutoList **list, sAutoList *node)
{
    if (node)
    {
        sAutoList **pp = list;
        if (*pp)
            do pp = &(*pp)->next; while (*pp);
        *pp = node;
        node->pprev = pp;
    }
}

// Inline form of AppendToList.
inline void LinkList(sAutoList **list, sAutoList *node)
{
    if (node)
    {
        sAutoList **pp = list;
        if (*pp)
            do pp = &(*pp)->next; while (*pp);
        *pp = node;
        node->pprev = pp;
    }
}

#include "GameMath.h"   // SetPosition, VecCopy
inline void VecDiff(float *out, float *a, float *b)
{
    out[0] = a[0] - b[0];
    out[1] = a[1] - b[1];
    out[2] = a[2] - b[2];
}
#include "MathInline.h"   // SetVector, FtoU, RoundToUInt

// Replaces material `from` by `to` in a whole hierarchy.
// FUNCTION: SH3 0x004d6bb0
void ReplaceMaterial(sObject *obj, sMaterial *from, sMaterial *to)
{
    if (obj->geometry)
        for (int i = 0; i < obj->geometry->numMaterials; i++)
            if (obj->geometry->materials[i] == from)
                obj->geometry->ReplaceMaterial(i, to);
    for (sObject *c = obj->child; c; c = c->sibling)
        ReplaceMaterial(c, from, to);
}

// Moves the unit just loaded into the world into the unit model library.
// FUNCTION: SH3 0x004d6c10
void AddUnitModel(CGameSim *scene, char *name)
{
    new CUnitModel((sRuntimeInstance **)&scene->m_models);
    scene->m_models->name = new char[strlen(name) + 1];
    strcpy(scene->m_models->name, name);
    scene->m_models->m_model = scene->m_loader->World()->child;
    sObject *world = scene->m_loader->World();
    world->RemoveChild(world->child, false, false);
}

// Clones the first material of `geom` and gives it the texture `tex` (and its bump map
// "...B.tga" if the material has none).
// FUNCTION: SH3 0x004d6cc0
void SetTexture(sGeometry *geom, char *tex, int bumpFormat)
{
    geom->ReplaceMaterial(0, (sMaterial *)geom->materials[0]->Clone());
    if (geom->materials[0]->textures[0])
        geom->materials[0]->textures[0]->DeleteMe();
    geom->materials[0]->textures[0] = LoadTgaTexture(tex, 0x28, 9, 0);
    geom->materials[0]->textures[0]->refcount++;
    if (!geom->materials[0]->textures[1])
    {
        char c = tex[strlen(tex) - 5];
        tex[strlen(tex) - 5] = 'B';
        geom->materials[0]->textures[1] = LoadTgaTexture(tex, 0x28, bumpFormat, 0);
        geom->materials[0]->textures[1]->refcount++;
        tex[strlen(tex) - 5] = c;
    }
}
// CSiblingSwitch's constructor (declared in scene.h): appends the node at the end of the children of `parent`.
inline CSiblingSwitch::CSiblingSwitch(sObject *parent, bool hide) : sObject(parent, 0, 0)
{
    m_hideSiblings = hide;
    parent->child = sibling;
    sObject **pp = &parent->child;
    for (sObject *o = *pp; o; o = *pp)
        pp = &o->sibling;
    *pp = this;
    sibling = 0;
    m_savedSibling = 0;
}

// FUNCTION: SH3 0x004d6da0
void CSiblingSwitch::Action(float dt)
{
    if (m_hideSiblings)
    {
        CSiblingSwitch *s = (CSiblingSwitch *)sibling;
        s->m_savedSibling = s->sibling;
        s->sibling = 0;
    }
    else
    {
        sibling = m_savedSibling;
        m_savedSibling = 0;
    }
}
#ifdef CP_ENABLED                           // community-patch hooks (docs/community-patches/PLAN.md, WP3)
#include "../CommunityPatches/CPHooks.h"
#else                                       // without the community patches: the vanilla tokens
#define CP_SCENE_LOAD()
#define CP_SCENE_ACTION_BEGIN(dt)
#define CP_SCENE_ACTION_RETURN                  return
#define CP_SCENE_ACTION_END(gameDt)
#define CP_SCENE_ISINRANGE(vanilla, obj, career, range, rain, seaWind) vanilla
#define CP_SCENE_NIGHT_FOG(fogEnd, above)       fogEnd
#define CP_SCENE_POST_EFFECT(effect, strength, underwater)
#endif

#ifdef SH3MOD_ENABLED
#include <string.h>
#include "../FileManager/FileManager.h"    // ExistFile
#include "../ModApi/ModHost.h"             // HostLog
#endif
// The mod API's environment set (SH3F_ENV_PROFILE, step 2 WP5): the sea type whose colour tables the scene loads,
// asked with the player's position, the mission's date and Env.cfg's number of sea types.  A result outside 0..255
// keeps the game's type, and so does a type whose colour tables are not there: the game takes the files of the
// type's [EnvColors] / [SkyColors] key SeaTypeNN and, without a key, the fixed names EnvColors00.dat /
// SkyColors00.dat, which an install with named tables (EnvColors_Atl.dat, ...) does not have; the scene would then
// load no colours (a black sky, the moon's quad drawn black).  Called only while a mod has the filter.
static int ModSeaType(CGameSim *sim, CUnit *player, CSeaEnv &env, int seaType)
{
    CMission *m = sim->m_mission;
    SH3CtxEnvProfile ctx = { sizeof(ctx), env.m_seaTypesNo, player ? player->m_dX / 120000.0 : 0.0,
                             player ? player->m_dZ / 120000.0 : 0.0, (sh3i32)m->m_nStartYear, (sh3i32)m->m_nStartMonth,
                             (sh3i32)m->m_nStartDay, 0 };
    sh3i32 v = SH3MOD_FILTER_I32(SH3F_ENV_PROFILE, &ctx, (sh3i32)seaType);
    if (v == seaType || v < 0 || v > 255)
        return seaType;
#ifdef SH3MOD_ENABLED
    char envFile[sizeof(env.m_path)], skyFile[sizeof(env.m_path)];
    strcpy(envFile, env.GetEnvColors((unsigned char)v));
    strcpy(skyFile, env.GetSkyColors((unsigned char)v));
    if (!ExistFile(envFile) || !ExistFile(skyFile)) {
        sh3mod::HostLog("ENV_PROFILE: sea type %d has no colour tables (%s, %s; Data/Env/Env.cfg [EnvColors] / "
                        "[SkyColors] SeaType%02d); the mission's %d is kept", (int)v, envFile, skyFile, (int)v, seaType);
        return seaType;
    }
#endif
    return (int)v;
}

// Loads a mission scene: the scene files, the mission, the player's submarine interior,
// the intro camera, the sea and sky colours of the sea type, then the terrain.
// FUNCTION: SH3 0x004d7fe0
void CGameSim::LoadScene()
{ CP_SCENE_LOAD()
    unsigned int seed = Random32();
    m_loader->m_bNoLights = false;
    g_bLoadErrors = false;
    m_hours = 0.0f;
    m_seconds = 0.0f;
    // dynamic shadows are disabled by renaming their runtime class while loading
    sRuntimeClass *shadow = sRuntimeClass::GetRuntimeClass("DynamicShadow");
    char *shadowName = shadow ? shadow->name : 0;
    if (shadow && !g_MainCfg.GetPrivateProfileYesNo("VIDEO", "DynamicShadows", false))
        shadow->name = "xxx";

    LT_PHASE("scene.dat, scene.sim, scene.dsd");
    sRuntimeInstance *saved = sRuntimeInstance::globallist;
    sRuntimeInstance::globallist = 0;
    LoadLogged(m_loader, "data/scene.dat");
    if (sRuntimeInstance::globallist)
    {
        WriteLog("Objects without owner not allowed in this file\n");
        AddLoadError();
    }
    sRuntimeInstance::globallist = saved;
    LoadLoggedQuiet(m_loader, "data/scene.sim");
    LoadLoggedQuiet(m_loader, "data/scene.dsd");
    LT_PHASE_END();

    LT_PHASE("CGameInfo::LoadMission (campaign and mission files)");
    m_units->Reset();
    m_mission->Clear();
    m_gameInfo->LoadMission(m_mission);
    m_units->SetupPlayerUnit();
    LT_PHASE_END();
    m_time.wYear = (WORD)m_mission->m_nStartYear;
    m_time.wMonth = (WORD)m_mission->m_nStartMonth;
    m_time.wDay = (WORD)m_mission->m_nStartDay;
    m_time.wHour = (WORD)m_mission->m_nStartHour;
    m_time.wMinute = (WORD)m_mission->m_nStartMinute;
    m_time.wSecond = 0;
    m_time.wMilliseconds = 0;
    m_time.wDayOfWeek = 0;
    FILETIME ft;
    SystemTimeToFileTime(&m_time, &ft);
    FileTimeToSystemTime(&ft, &m_time);
    LT_PHASE("CMisUnitsConfig::Init");
    m_units->Init(seed);
    m_units->ApplyPlayerNames();
    CountCrewGrades((int *)&m_units->m_nCrewFit, (int *)&m_units->m_nCrewWounded, (int *)&m_units->m_nCrewLost);
    LT_PHASE_END();

    // move the world origin by whole water tiles near the player
    float sizeX = m_water.m_sea.m_heightScale * 3.0f;
    float sizeZ = m_water.m_sea.m_scaleZ * 3.0f;
    m_loader->World()->local.flag = false;
    m_loader->World()->world.flag = false;
    CUnit *player = m_units->m_pPlayerUnit;
    if (player)
    {
        double x = player->m_dX * 0.1;
        if (fabs(x) > sizeX * 20.0f || fabs(player->m_dZ * 0.1) > sizeZ * 20.0f)
        {
            sObject *world = m_loader->World();
            world->local.t[0] = (int)((world->local.t[0] + x) / sizeX) * sizeX;
            world = m_loader->World();
            world->local.t[2] = (int)((player->m_dZ * 0.1 + world->local.t[2]) / sizeZ) * sizeZ;
        }
    }

    // the player's submarine interior: <class>_<part> for the three groups of parts
    LT_PHASE("the submarine interior (CR, RR, CT files)");
    char *cls = m_units->GetPlayerPlatformValue();
    if (cls)
    {
        char path[0x4c8];
        strcpy(path, cls);
        strcat(path, "_"); static char *s_interiorFiles[3][4] = { { "CR.dat", "CR.sim", "CR.dsd", "CR.cam" }, { "RR.dat", "RR.sim", "RR.dsd", "RR.cam" }, { "CT.dat", "CT.sim", "CT.dsd", "CT.cam" } };   // 0x53d290: a function static (its strings lie among this function's literals, 0x52d8fc, behind "Body"; the table behind the namespace-scope .data)
        g_bNoLighting = true;
        int i;
        for (i = 0; i < 4; i++)
        {
            strcpy(path + strlen(cls) + 1, s_interiorFiles[0][i]);
            LoadLoggedQuiet(m_loader, path);
        }
        if (child->ID[0] != 2 && child->ID[1] != 1)
            m_controlRoom = child;
        for (i = 0; i < 4; i++)
        {
            strcpy(path + strlen(cls) + 1, s_interiorFiles[1][i]);
            LoadLoggedQuiet(m_loader, path);
        }
        if (child->ID[0] != 2 && child->ID[1] != 1)
            m_radioRoom = child;
        for (i = 0; i < 4; i++)
        {
            strcpy(path + strlen(cls) + 1, s_interiorFiles[2][i]);
            LoadLoggedQuiet(m_loader, path);
        }
        if (child->ID[0] != 2 && child->ID[1] != 1 && child != (sObject *)m_controlRoom && child != (sObject *)m_radioRoom)
            m_conningTower = child;
        g_bNoLighting = false;
    }
    LT_PHASE_END();

    LT_PHASE("IntroCam.dat, sea and sky colours");
    LoadLoggedQuiet(m_loader, "data/IntroCam.dat");
    m_lastAction = new CSiblingSwitch(m_loader->World(), true);
    m_lastAction = new CSiblingSwitch(m_loader->World(), false);
    m_lastAction->name = new char[11];
    strcpy(m_lastAction->name, "LastAction");

    CSeaEnv env;
    int seaType = m_mission->m_bSeaType;        // (an int: passed zero-extended, as 1.4b does)
    if (SH3MOD_FILTERING(SH3F_ENV_PROFILE))
        seaType = ModSeaType(this, player, env, seaType);
    LoadLoggedQuiet(m_loader, env.GetEnvColors(seaType));
    LoadLoggedQuiet(m_loader, env.GetSkyColors(seaType));
    sObject *skyColor = (sObject *)((sRefTarget *)sObject::globallist)->FindByName("SkyColor");
    if (skyColor)
        skyColor->ChangeParent(m_lights, true);
    LT_PHASE_END();
    LT_PHASE("CTerrain::Clear, Reset");
    m_terrain->Clear();
    m_terrain->Reset((m_mission->m_nStartYear * 100 + m_mission->m_nStartMonth) * 100 + m_mission->m_nStartDay);
    LT_PHASE_END();
    LT_PHASE("CCrewAI::Start");
    m_crewAI->Start();
    LT_PHASE_END();
    m_loader->m_bNoLights = true;
    LT_PHASE("CMisUnitsConfig::SpawnUnits (unit creation)");
    m_units->RegisterUsedNames();
    m_units->m_dMinSpawnRadius = 0.0;
    m_units->SpawnUnits(true);
    m_units->m_dMinSpawnRadius = 20000.0;
    LT_PHASE_END();

    // start the camera at the player
    if (m_player)
    {
        m_camera.local = m_player->local;
        m_camera.local.t[1] += 1.0f;
        float angles[3];
        m_camera.local.ToRadAngles(angles, (AxisMode)2);
        m_camPitch = angles[1];
        m_camYaw = angles[0];
        m_camera.local.flag = true;
        m_player->refcount++;
    }
    if (g_bLoadErrors && WriteMessage)
    {
        char buf[0x4c8];
        STAB_DO(if (!g_szLoadErrors[0]) strcpy(g_szLoadErrors, ",")) g_szLoadErrors[strlen(g_szLoadErrors) - 1] = '.';   // SIM-215
        sprintf(buf, "%s loading error. See <Game.log>.\nResponsabili:\n%s", "Scene", g_szLoadErrors);
        WriteMessage(buf);
        g_szLoadErrors[0] = 0;
        g_szLoading[0] = 0;
    }
    if (shadow)
        shadow->name = shadowName;
    if (!(m_fadeTime > 0.0f))
    {
        m_fadeTime = 3.0f;
        m_fadeLength = 3.0f;
        m_fadeColorFrom = 0xff;
        m_fadeColorTo = 0;
    }

    // the node under which the terrain sectors are placed, at the world origin
    m_terrainNode = new CSceneNode(m_loader->World());
    float *dst = m_terrainNode->local.t, *src = m_loader->World()->local.t;
    dst[0] = src[0] * -1.0f;
    dst[1] = src[1] * -1.0f; dst[2] = src[2] * -1.0f;
    m_terrainNode->local.flag = true;
    LT_PHASE("CTerrain::CreateSectors, Update");
    m_terrain->CreateSectors(m_terrainNode);
    m_terrain->Update(0);
    LT_PHASE_END();
    WriteLog("Game = 0x%08X\n", this);
    WriteLog("GlobalSector = 0x%08X\n", m_loader->World());
    g_bSceneDirty = false;
}
inline CSceneNode::CSceneNode(sObject *parent) : sObject(parent, 0, 0) { }   // CSceneNode's constructor (declared in scene.h).
// Loads the museum scene: like LoadScene, without the submarine interior.
// FUNCTION: SH3 0x004d8a00
void CGameSim::LoadMuseumScene()
{
    unsigned int seed = Random32();
    m_loader->m_bNoLights = false;
    g_bLoadErrors = false;
    m_hours = 0.0f;
    m_seconds = 0.0f;
    // dynamic shadows are disabled by renaming their runtime class while loading
    sRuntimeClass *shadow = sRuntimeClass::GetRuntimeClass("DynamicShadow");
    char *shadowName = shadow ? shadow->name : 0;
    if (shadow && !g_MainCfg.GetPrivateProfileYesNo("VIDEO", "DynamicShadows", false))
        shadow->name = "xxx";

    LT_PHASE("scene.dat, scene.sim, scene.dsd");
    sRuntimeInstance *saved = sRuntimeInstance::globallist;
    sRuntimeInstance::globallist = 0;
    LoadLogged(m_loader, "data/scene.dat");
    if (sRuntimeInstance::globallist)
    {
        WriteLog("Objects without owner not allowed in this file\n");
        AddLoadError();
    }
    sRuntimeInstance::globallist = saved;
    LoadLoggedQuiet(m_loader, "data/scene.sim");
    LoadLoggedQuiet(m_loader, "data/scene.dsd");
    LT_PHASE_END();

    LT_PHASE("CGameInfo::LoadMission (campaign and mission files)");
    m_units->Reset();
    m_mission->Clear();
    m_gameInfo->LoadMission(m_mission);
    m_units->SetupPlayerUnit();
    LT_PHASE_END();
    m_time.wYear = (WORD)m_mission->m_nStartYear;
    m_time.wMonth = (WORD)m_mission->m_nStartMonth;
    m_time.wDay = (WORD)m_mission->m_nStartDay;
    m_time.wHour = (WORD)m_mission->m_nStartHour;
    m_time.wMinute = (WORD)m_mission->m_nStartMinute;
    m_time.wSecond = 0;
    m_time.wMilliseconds = 0;
    m_time.wDayOfWeek = 0;
    FILETIME ft;
    SystemTimeToFileTime(&m_time, &ft);
    FileTimeToSystemTime(&ft, &m_time);
    LT_PHASE("CMisUnitsConfig::Init");
    m_units->Init(seed);
    m_units->ApplyPlayerNames();
    LT_PHASE_END();

    // move the world origin by whole water tiles near the player
    float sizeX = m_water.m_sea.m_heightScale * 3.0f;
    float sizeZ = m_water.m_sea.m_scaleZ * 3.0f;
    m_loader->World()->local.flag = false;
    m_loader->World()->world.flag = false;
    CUnit *player = m_units->m_pPlayerUnit;
    if (player)
    {
        double x = player->m_dX * 0.1;
        if (fabs(x) > sizeX * 20.0f || fabs(player->m_dZ * 0.1) > sizeZ * 20.0f)
        {
            sObject *world = m_loader->World();
            world->local.t[0] = (int)((world->local.t[0] + x) / sizeX) * sizeX;
            world = m_loader->World();
            world->local.t[2] = (int)((player->m_dZ * 0.1 + world->local.t[2]) / sizeZ) * sizeZ;
        }
    }

    LT_PHASE("IntroCam.dat, sea and sky colours");
    LoadLoggedQuiet(m_loader, "data/IntroCam.dat");
    m_lastAction = new CSceneNode(m_loader->World());
    m_lastAction->name = new char[11];
    strcpy(m_lastAction->name, "LastAction");

    CSeaEnv env;
    int seaType = m_mission->m_bSeaType;        // (an int: passed zero-extended, as 1.4b does)
    if (SH3MOD_FILTERING(SH3F_ENV_PROFILE))
        seaType = ModSeaType(this, player, env, seaType);
    LoadLoggedQuiet(m_loader, env.GetEnvColors(seaType));
    LoadLoggedQuiet(m_loader, env.GetSkyColors(seaType));
    sObject *skyColor = (sObject *)((sRefTarget *)sObject::globallist)->FindByName("SkyColor");
    if (skyColor)
        skyColor->ChangeParent(m_lights, true);
    LT_PHASE_END();
    LT_PHASE("CTerrain::Clear, Reset");
    m_terrain->Clear();
    m_terrain->Reset((m_mission->m_nStartYear * 100 + m_mission->m_nStartMonth) * 100 + m_mission->m_nStartDay);
    LT_PHASE_END();
    LT_PHASE("CCrewAI::Start");
    m_crewAI->Start();
    LT_PHASE_END();
    m_loader->m_bNoLights = true;
    LT_PHASE("CMisUnitsConfig::SpawnUnits (unit creation)");
    m_units->RegisterNationNames();
    m_units->m_dMinSpawnRadius = 0.0;
    m_units->SpawnUnits(true);
    m_units->m_dMinSpawnRadius = 20000.0;
    LT_PHASE_END();

    // start the camera at the player
    if (m_player)
    {
        m_camera.local = m_player->local;
        m_camera.local.t[1] += 1.0f;
        float angles[3];
        m_camera.local.ToRadAngles(angles, (AxisMode)2);
        m_camPitch = angles[1];
        m_camYaw = angles[0];
        m_camera.local.flag = true;
        m_player->refcount++;
    }
    if (g_bLoadErrors)
        ReportLoadErrors("Scene");
    if (shadow)
        shadow->name = shadowName;
    if (!(m_fadeTime > 0.0f))
    {
        m_fadeTime = 0.8f;
        m_fadeLength = 0.8f;
        m_fadeColorFrom = 0xff;
        m_fadeColorTo = 0;
    }

    // the node under which the terrain sectors are placed, at the world origin
    m_terrainNode = new CSceneNode(m_loader->World());
    float *dst = m_terrainNode->local.t, *src = m_loader->World()->local.t;
    dst[0] = src[0] * -1.0f;
    dst[1] = src[1] * -1.0f; dst[2] = src[2] * -1.0f;
    m_terrainNode->local.flag = true;
    LT_PHASE("CTerrain::CreateSectors, Update");
    m_terrain->CreateSectors(m_terrainNode);
    m_terrain->Update(0);
    LT_PHASE_END();
    WriteLog("Game = 0x%08X\n", this);
    WriteLog("GlobalSector = 0x%08X\n", m_loader->World());
    g_bSceneDirty = false;
}

// Renders the scene through the main camera (also used by the museum pages): one or two passes, gradient, fade, stats.
inline void SetQuadPos(float* p, float x, float y, float z) { p[0] = x; p[1] = y; p[2] = z; }
inline float LerpF(float a, float b, float t) { return (b - a) * t + a; }
// View of the "FogParameters" user data of an interior sector (SH3Controllers/Fog.h: FogParams m_Params after the sRuntimeInstance, x86 +0x18).
// x64: was a 0x18-byte pad (x86 sizeof(sRuntimeInstance)), the fog read 0x20 bytes short of m_Params (X64_CLASSID_CASTS.tsv; layout/run_views.py FOREIGN).
struct SFogUserData : public sRuntimeInstance { SFogParams fog; };
inline void ScaleVec(float *d, float *s, float *k) { d[0] = s[0] * k[0]; d[1] = s[1] * k[1]; d[2] = s[2] * k[2]; }
// The camera matrix, read again for each of the two points (sh3.exe 0x4d95f3).
inline Transform3D *CamWorld(CGameSim *g) { return g ? &g->m_camera.world : 0; }
// FUNCTION: SH3 0x004d90f0
void CGameSim::DrawMuseum()
{
    static sMaterial s_overlay(0xffff0050, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0); static sPoint s_quad[4]; static sPoint *s_quadPoints[4] = { &s_quad[0], &s_quad[1], &s_quad[2], &s_quad[3] };   // 0x5666f0 / 0x53d2c0: function statics (s_quad lies between s_statsBack and s_overlay, the pointer table behind LoadScene's)
#define QUAD_COLOR(i) (*(Quat *)&s_quad[i].r)   // a vertex colour (sPoint r, g, b, a) as a Quat
    float *camParams = &m_camera.viewLeft;
    // (cam is declared in front of ComputeHorizon: sh3.exe forms &m_camera there with its own lea, 0x4d9267)
    int clearFlags = 7;
    float savedSea[3];
    savedSea[0] = m_water.m_sea.m_heightScale;
    savedSea[1] = m_water.m_sea.m_scaleY;
    savedSea[2] = m_water.m_sea.m_scaleZ;
    // the wave scale as a vector (x and z from m_opticalZoom, y unchanged), read before m_opticalZoom is reset
    float scale[3];
    scale[0] = m_opticalZoom; scale[1] = 1.0f; scale[2] = m_opticalZoom;
    m_opticalZoom = 1.0f;
    ScaleVec(&m_water.m_sea.m_heightScale, &m_water.m_sea.m_heightScale, scale);
    if (m_camera.worldObject == this)
    {
        m_camera.WriteText(300, 300, -1, "Camera out of sectors", -1, -1);
        return;
    }
    // draw order: terrain node, sky, water last
    m_loader->World()->RemoveChild(m_terrainNode, false, false);
    m_loader->World()->AddChild(m_terrainNode);
    STAB_DO(if (m_lights) m_loader->World()->RemoveChild(m_lights, false, false)) STAB_ORIG(m_loader->World()->RemoveChild(m_lights, false, false))   // SIM-223: a scene without "Sky"
    STAB_DO(if (m_lights) m_loader->World()->AddChild(m_lights)) STAB_ORIG(m_loader->World()->AddChild(m_lights))
    m_loader->World()->RemoveChild(&m_water, false, false);
    m_loader->World()->AddChild(&m_water);
    sCamera *cam = &m_camera;
    m_water.ComputeHorizon(cam);
    sCamera::EnableDepthTest(true); CP_SCENE_POST_EFFECT(&m_postEffectMode, &m_postEffect, g_bUnderwater) SH3MOD_SCENE_LENS(&m_postEffectMode, &m_postEffect, g_bUnderwater, m_postEffectMat.textures[0] != 0) SH3MOD_SCENE_SUN(m_sun, g_bUnderwater)   // the mod API (step 5B): SH3F_GAME_LENS_EFFECT, SH3F_SUN_VISIBILITY
    for (;;)
    {
        float zFar = g_bUnderwater ? m_fogUnder.end * m_fogDistance : m_fogDistance;
        MOD_CAM_SETPARAMS(m_camera, camParams[0], camParams[1], camParams[2], camParams[3], zFar,   // m_camera.SetParameters (modernization build: calibrated / Hor+ views)
                               m_camera.zNear, m_camera.scaleX, 1.0f, 0.0f, 0.0f);
        SFogParams fog;
        fog.start = 0.0f;
        fog.end = 10.0f;
        fog.color = 0;
        if (m_camera.worldObject == m_loader->World())
        {
            SFogParams *p = g_bUnderwater ? &m_fogUnder : &m_fogAbove;
            fog = *p;
            fog.end = CP_SCENE_NIGHT_FOG(fog.end, p == &m_fogAbove) * m_fogDistance * 10.0f;
            fog.start = fog.start * m_fogDistance * 10.0f;
        }
        else
        {
            // an interior sector carries its own fog parameters
            SFogUserData *ud = (SFogUserData *)m_camera.worldObject->subObjects->FindByID(0, 0x3b50e390, 0);
            if (ud)
                fog = ud->fog;
        }
        sCamera::SetFog(1, fog.color, fog.start * 0.1f, fog.end * 0.1f, 1.0f);
        if (m_water.m_updateBump |= m_camera.worldObject == m_loader->World())
        {
            CSkyController *sky = STAB_SEL(m_lights ? (CSkyController *)((sRuntimeInstance *)m_lights->renderControllers)->FindByID(0, 0x623677ab, 0) : 0, (CSkyController *)((sRuntimeInstance *)m_lights->renderControllers)->FindByID(0, 0x623677ab, 0));   // SIM-223
            if (sky)
                sky->BeforeRender(&m_camera, 0, true);
            m_water.RenderReflection(m_water.geometry->materials[0]->textures[1], &m_camera);
        }
        if (m_postEffect > 0.0f && m_postEffectMode)
        {
            if (!m_postEffectMat.textures[0])
                m_postEffectMat.textures[0] = Tex.AddTexture("GameRenderTarget", 0, (MatFlag)300, (TexFormat)0x49, 0x400, 0x400,
                                                   (DataFormat)6, (TexType)0, 1, true);
            if (m_postEffectMat.textures[0])
            {
                int w, h;
                GetViewport(w, h);
                sTexture *t = m_postEffectMat.textures[0];
                m_camera.SetRenderTarget(t, 0, 0, 0.0f, 0.0f, 1.0f, 1.0f,
                                         MOD_RT_ASPECT((camParams[2] - camParams[0]) * t->height * w /
                                             ((camParams[3] - camParams[1]) * (t->width * h))));
            }
        }
        else
            cam->SetActive();
        cam->ClearViewport(clearFlags, g_bUnderwater ? m_fogUnder.color : 0, 0);
        if (clearFlags == 2)
            m_water.RenderHorizon(&m_camera);
        // full screen quad just behind the near plane
        SetQuadPos(&s_quad[0].x, 0.0f, (float)m_camera.viewportBottom, m_camera.zNear * 1.001f);
        SetQuadPos(&s_quad[1].x, (float)m_camera.viewportRight, (float)m_camera.viewportBottom, m_camera.zNear * 1.001f);
        SetQuadPos(&s_quad[2].x, (float)m_camera.viewportRight, 0.0f, m_camera.zNear * 1.001f);
        SetQuadPos(&s_quad[3].x, 0.0f, 0.0f, m_camera.zNear * 1.001f);

        cam->Render();
        SH3MOD_EV_RENDER3D(SH3RL_3D_WORLD, cam, g_bUnderwater, fog.color, fog.start * 0.1f, fog.end * 0.1f)   // the mod API (step 3): in the scene, its fog on
        sCamera::SetFog(0, 0, 0.0f, 0.0f, 1.0f);
        if (g_bUnderwater)
        {
            // water colour gradient from the top to the bottom of the screen
            // (the world height of the points 10 units in front of the camera at the top and the bottom of the view;
            // y[] is a 3-vector in sh3.exe's frame, its third element is never written)
            float pt[3], pb[3], y[3];
            pt[0] = 0.0f; pt[1] = m_camera.aspect * 10.0f; pt[2] = 10.0f;
            pb[0] = 0.0f; pb[1] = m_camera.aspect * -10.0f; pb[2] = 10.0f;
            Transform3D *wt = CamWorld(this);
            y[0] = wt->m[1][1] * pt[1] + wt->m[1][2] * pt[2] + wt->m[1][0] * pt[0] + wt->t[1];
            Transform3D *wb = CamWorld(this);
            y[1] = wb->m[1][1] * pb[1] + wb->m[1][2] * pb[2] + wb->m[1][0] * pb[0] + wb->t[1];
            y[0] = -__min(0.0f, __max(-1.0f, y[0] * 0.1f));
            y[1] = -__min(0.0f, __max(-1.0f, y[1] * 0.1f));
            s_quad[0].r = (m_waterColor1[0] - m_waterColor0[0]) * y[0] + m_waterColor0[0];
            s_quad[0].g = (m_waterColor1[1] - m_waterColor0[1]) * y[0] + m_waterColor0[1];
            s_quad[0].b = (m_waterColor1[2] - m_waterColor0[2]) * y[0] + m_waterColor0[2];
            s_quad[0].a = LerpF(m_waterAlpha0, m_waterAlpha1, y[0]);
            s_quad[2].r = (m_waterColor1[0] - m_waterColor0[0]) * y[1] + m_waterColor0[0];
            s_quad[2].g = (m_waterColor1[1] - m_waterColor0[1]) * y[1] + m_waterColor0[1];
            s_quad[2].b = (m_waterColor1[2] - m_waterColor0[2]) * y[1] + m_waterColor0[2];
            s_quad[2].a = LerpF(m_waterAlpha0, m_waterAlpha1, y[1]);
            QUAD_COLOR(1) = QUAD_COLOR(0);
            QUAD_COLOR(3) = QUAD_COLOR(2);
            cam->BeginDrawPrimitive(&s_overlay, 4, false);
            cam->DrawPrimitive(s_quadPoints, true);
            cam->EndDrawPrimitive();
        }
        else if (m_camera.worldObject == m_loader->World())
        {
            STAB_DO(if (m_sunHalo) m_sunHalo->Update(&m_camera)) STAB_ORIG(m_sunHalo->Update(&m_camera))   // SIM-223: a Sky without "Sun"
            SH3MOD_SUN_HALO(m_sunHalo) STAB_DO(if (m_sunHalo) m_sunHalo->Render(&m_camera)) STAB_ORIG(m_sunHalo->Render(&m_camera)) SH3MOD_SUN_HALO_END()   // (the mod API, 5B: SH3F_SUN_VISIBILITY's glare)
        }
        if (!m_water.m_horizonCount || !g_bUnderwater)
            break;
        // second pass: the part of the screen above the water
        g_bUnderwater = false;
        clearFlags = 2;
        if (m_postEffect > 0.0f && m_postEffectMode && m_postEffectMat.textures[0])
            cam->ReleaseRenderTarget();
        sObject::sFrame++;
    }
    sCamera::EnableDepthTest(false);
    if (m_fadeTime > 0.0f)
    {
        // fade between two colours
        float f = 1.0f - m_fadeTime / m_fadeLength;
        f = f * f * f;
        ColorToQuat(m_fadeColorFrom, QUAD_COLOR(0), true);
        ColorToQuat(m_fadeColorTo, QUAD_COLOR(1), true);
        s_quad[0].r = (s_quad[1].r - s_quad[0].r) * f + s_quad[0].r;
        s_quad[0].g = (s_quad[1].g - s_quad[0].g) * f + s_quad[0].g;
        s_quad[0].b = (s_quad[1].b - s_quad[0].b) * f + s_quad[0].b;
        s_quad[0].a = (s_quad[1].a - s_quad[0].a) * f + s_quad[0].a;
        QUAD_COLOR(3) = QUAD_COLOR(0);
        QUAD_COLOR(2) = QUAD_COLOR(0);
        QUAD_COLOR(1) = QUAD_COLOR(0);
        // (q3, q2, q1: sh3.exe 0x4d9981.. stores the copies of each component in that order)
        cam->BeginDrawPrimitive(&s_overlay, 4, false);
        cam->DrawPrimitive(s_quadPoints, true);
        cam->EndDrawPrimitive();
    }
    if (m_stats.enabled)
    {
        static sMaterial s_statsBack(0x50, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0);
        char text[0x100];
        sprintf(text, "%u ActionObjects\n%u ActionCtls\n%u ParticleGens\n%u FastParticleGens\n%u KeyCtls\n"
                      "%u RunningKeyCtls\n%u StdParticles\n%u FastParticle\n\n%4.4f %%MECH CPU\n",
                m_stats.numObjects, m_stats.numControllers, m_stats.numType1, m_stats.numType2,
                m_stats.numKeyCtl, m_stats.numKeyCtlRunning, m_stats.sizeType1, m_stats.sizeType2,
                (double)((x87float)m_timer->GetSeconds(10) * 6000.0f));
        cam->BeginDrawPrimitive(&s_statsBack, 4, false);
        cam->DrawBitmap(250.0f, (float)m_camera.viewportBottom - m_camera.viewportTop - 200.0f, 140.0f, 120.0f,
                        -1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f);
        cam->EndDrawPrimitive();
        cam->WriteText(250, m_camera.viewportBottom - m_camera.viewportTop - 210, -1, text, -1, -1);
    }
    if (m_postEffect > 0.0f && m_postEffectMode && m_postEffectMat.textures[0])
    {
        m_camera.scaleY = 1.0f;
        cam->ReleaseRenderTarget();
        RenderPostEffect();
        m_postEffectMode = 0;
    }
    SH3MOD_EV_RENDER3D(SH3RL_3D_OVERLAY, cam, false, 0, 0.0f, 0.0f) SH3MOD_SCENE_LENS_END(&m_postEffectMode, &m_postEffect, m_postEffectMat.textures[0] != 0) SH3MOD_SCENE_SUN_END()   // the mod API (steps 3, 5B): over the scene; the game's lens effect and sun back
    m_water.m_sea.m_heightScale = savedSea[0];
    m_water.m_sea.m_scaleY = savedSea[1];
    m_water.m_sea.m_scaleZ = savedSea[2]; MOD_SCENE_END(&m_camera)
}

// Loads the object library (data/Library: every unit file type) and the animations
// (data/Animations/*.anm), then detaches the loaded objects, geometries and materials
// from the engine's global lists.
// FUNCTION: SH3 0x004d9c10
void CGameSim::LoadObjectLibrary()
{
    m_loader->m_loadingLibrary = true;
    m_loader->m_bNoLights = true;
    CSceneLoader *ld = m_loader;
    g_bLoadErrors = false;
    ld->SetWorld(this);
    if (chdir("data/Library") == 0)
    {
        unsigned int i = 0;
    next:
        while (i < sizeof(g_unitFileExt) / sizeof(g_unitFileExt[0]))
        {
            _finddata_t fd;
            intptr_t h = _findfirst(g_unitFileExt[i], &fd);
            if (h != -1)
            {
                do
                {
                    // The quiet logged load, through the helper the other loaders use.
                    LoadLoggedQuiet(m_loader, fd.name);
                } while (_findnext(h, &fd) == 0);
                _findclose(h);
            }
            i++;
            goto next;
        }
        chdir("../..");
    }
    int err = chdir("data/Animations");
    if (!err)
    {
        _finddata_t fd;
        intptr_t h = _findfirst("*.anm", &fd);
        if (h != -1)
        {
            do
            {
                // (the same helper for the animation files)
                LoadLoggedQuiet(m_loader, fd.name);
            } while (_findnext(h, &fd) == 0);
            _findclose(h);
        }
    }
    m_loader->m_loadingLibrary = false;
    m_loader->CreateClones(sObject::globallist);
    m_equipmentLib = child;
    RemoveChild(child, false, false);
    if (!err)
        chdir("../..");
    m_libObjects = sObject::globallist;
    sObject::globallist = 0;
    m_libGeometries = sGeometry::globallist;
    sGeometry::globallist = 0;
    m_libMaterials = sMaterial::globallist;
    sMaterial::globallist = 0;
    sMaterial *next;
    for (sMaterial *m = m_libMaterials; m; m = next)
    {
        next = (sMaterial *)m->next;
        m->Action(0);
        if (m->controllers)
        {
            m->Remove();
            m->Link((sAutoList **)&m_libMaterials);
        }
    }
    if (m_equipmentLib)
        m_equipmentLib->ID[0] = 3;
    if (g_bLoadErrors)
        ReportLoadErrors("Library");
}

// Messages to the game world: 1 / 2 count objects / controllers for the statistics, 3 / 4 shift
// objects after a world-origin move (each object gets 0x4a342cbd with the old origin and the
// offset), 10 "is the camera under water", 11 current time compression factor (as a float),
// 12 compression above level 3, 13 particle density, 14 hide particles near the view, "merg"
// merge a scene file.
// FUNCTION: SH3 0x004d9eb0
intptr_t CGameSim::Message(int msg, uintptr_t p1, uintptr_t p2)
{
    switch (msg)
    {
    case 1:     // count an object, then its sub-objects
        m_stats.numObjects++;
        ((sRefTarget *)p1)->SweepSubObjects(this, 2);
        return 0;
    case 2:     // count a controller
    {
        sRefTarget *ctl = (sRefTarget *)p1;
        m_stats.numControllers++;
        if (ctl->IsKindOf(0x12))
        {
            m_stats.numKeyCtl++;
            if (((sController *)ctl)->running)
                m_stats.numKeyCtlRunning++;
        }
        else if (ctl->GetClassID() == 0x2d4176a5)
        {
            m_stats.numType1++;
            m_stats.sizeType1 += ctl->Message(1000, 0, 0);
        }
        else if (ctl->GetClassID() == 0x39eeeba5)
        {
            m_stats.numType2++;
            m_stats.sizeType2 += ctl->Message(1000, 0, 0);
        }
        else if (!ctl->IsKindOf(0x11))
            m_stats.numControllers--;
        ctl->SweepSubObjects(this, 2);
        return 0;
    }
    case 3:     // shift an object by the world offset
    {
        sObject *obj = (sObject *)p1;
        obj->Message(0x4a342cbd, (uintptr_t)m_loader->World()->local.t, (uintptr_t)m_worldOffset);
        obj->SweepSubObjects(this, 4);
        if (!(obj->renderFlags & 4))
        {
            if (obj->parent == m_loader->World() && !obj->local.flag)
            {
                VecSub(obj->local.t, obj->local.t, m_worldOffset);
                obj->local.flag = true;
            }
            obj->UpdateMatrix(0);
        }
        else if (!obj->world.flag)
        {
            VecSub(obj->world.t, obj->world.t, m_worldOffset);
            obj->world.flag = true;
        }
        return 0;
    }
    case 4:
        ((sObject *)p1)->Message(0x4a342cbd, (uintptr_t)m_loader->World()->local.t, (uintptr_t)m_worldOffset);
        return 0;
    case 10:
        return g_bUnderwater;
    case 11:
        *(float *)&p1 = ((void)0, GetTimeCompr((E_TimeCompr)0x12));
        return p1;
    case 12:
        if (GetTimeCompr((E_TimeCompr)0x12) > GetTimeCompr((E_TimeCompr)3))
            return 1;
        break;
    case 13:
        *(float *)p1 = m_particleDensity;
        return 0;
    case 14:
        return g_bHideParticles;
    case 0x6772656d:   // "merg": merge a scene file
        m_loader->LoadFile((char *)p1);
        break;
    }
    return 0;
}

// Finds the sky, gives it its controller and the sun halo, and copies the environment
// parameters attached to it into the sea and fog settings.
// FUNCTION: SH3 0x004d6dd0
void CGameSim::SetupSky()
{
    m_lights = (sObject *)((sRefTarget *)sObject::globallist)->FindByName("Sky");
    if (m_lights)
    {
        CSkyController *ctl = new CSkyController((sRuntimeInstance **)&m_lights->renderControllers, this);
        ctl->Assign(m_lights, 0, 0);
        for (m_sun = m_lights->child; m_sun; m_sun = m_sun->sibling)
            if (!strcmpi(m_sun->name, "Sun"))
                break;
        if (m_sun)
            m_sunHalo = new CSunHalo(m_sun, "data/misc/sunhalo.tga");
        EnvData *env = (EnvData *)m_lights->subObjects->FindByID(0, ENVDATA_CLASSID, 0);
        if (env)
        {
            CSeaWaves &sea = m_water.m_sea;
            VecCopy(&sea.m_heightScale, &env->m_fScaleX);   // the grid scale (x, height, z) as one vector: stores through the
                                                             // inline's pointer keep their order edges to the later stores,
                                                             // which holds the ColorToQuat load back behind the second one
            sea.m_bumpU = env->m_fBumpU;
            sea.m_bumpV = env->m_fBumpV;
            sea.m_normalScale = env->m_fBumpAmplitude;
            sea.m_scaleNormal = env->m_fScaleNormal;
            sea.m_earthRadius = env->m_fEarthRadius;
            ColorToQuat(env->m_LightColor, *(Quat *)&sea.m_lightColorR, true);
            ColorToQuat(env->m_DarkColor, *(Quat *)&sea.m_darkColorR, true);
            m_water.geometry->radius = (float)(__max(env->m_fScaleX, env->m_fScaleZ) * (1.0f / sqrt(2.0f)) * 3.0f);
            sea.m_amplitude = env->m_fMaxWaveHeight;
            sea.m_windSpeed = env->m_fWindSpeed;
            sea.m_smallWaves = env->m_fSmallWaves;
            sea.m_dispersion = env->m_fSeaSpeed;
            sea.m_choppiness = env->m_fChoppyWave;
            sea.m_windDir[0] = env->m_fWindX;
            sea.m_windDir[2] = env->m_fWindZ;
            sea.m_waterOpacity = env->m_nWaterOpacity;
            sea.m_fresnel = env->m_fFresnel;
            sea.m_fresnelUW = env->m_fFresnelUW;
            sea.m_cutoff = (float)env->m_nLargeWavesArmonics;
            sea.m_cutoffScale = env->m_fLargeWavesCoef;
            sea.m_reflIntensity = env->m_fReflIntensity;
            sea.m_reflBias = env->m_fReflBias;
            sea.m_reflDeformation = env->m_fReflDeformation;
            m_water.m_lodFactor = env->m_fLodFactor;
            m_fogDistance = env->m_fCamZMax;
            m_fogAbove.start = env->m_fFogZMin / m_fogDistance;
            m_fogAbove.end = env->m_fFogZMax / m_fogDistance;
            m_fogAbove.color = env->m_FogColor;
            m_fogUnder.start = env->m_fUWFogZMin / m_fogDistance;
            m_fogUnder.end = env->m_fUWFogZMax / m_fogDistance;
            m_fogUnder.color = env->m_UWFogColor;
            m_water.m_patches = env->m_nPatches;
            ColorToVector(env->m_UpLightColor, m_waterColor0, true);
            m_waterAlpha0 = env->m_fUpLight;
            ColorToVector(env->m_DownLightColor, m_waterColor1, true);
            m_waterAlpha1 = env->m_fDownLight;
        }
        else
        {
            m_fogAbove.start = 0.7f;
            m_fogAbove.end = 1.0f;
            m_fogAbove.color = 0xa0c0df00;
            m_fogUnder.start = -0.004f;
            m_fogUnder.end = 0.014f;
            m_fogUnder.color = 0;
            m_fogDistance = 1000.0f;
            SetVector(m_waterColor0, 1.0f, 1.0f, 0.0f);
            m_waterAlpha0 = 0.3f;
            SetVector(m_waterColor1, 0.0f, 1.0f, 0.0f);
            m_waterAlpha1 = 0.5f;
            m_water.SetDefaults();
        }
    }
    m_water.Reset();
    g_bUnderwater = true;
    sCamera *cam = &m_camera;
    cam->SetWorld(0);
    cam->ComputeCurrentSector(this);
}

// Per-frame update: keeps the world origin near the player, advances the simulation in
// sub steps of at most one second, then the terrain, the objects and the game clock.
// FUNCTION: SH3 0x004d7190
void CGameSim::Action(float dt)
{ CP_SCENE_ACTION_BEGIN(dt)
    if (!g_bSceneDirty && dt != 0.0f && GetTimeCompr((E_TimeCompr)0x12) == GetTimeCompr((E_TimeCompr)0))
        CP_SCENE_ACTION_RETURN;
    if (m_fadeTime != 0.0f)
    {
        m_fadeTime -= dt;
        if (m_fadeTime < 0.0f)
            m_fadeTime = 0.0f;
    }
    if (m_player && dt != 0.0f)
    {
        float sizeX = m_water.m_sea.m_heightScale * 3.0f;
        float sizeZ = m_water.m_sea.m_scaleZ * 3.0f;
        if (fabs(m_player->world.t[0]) > sizeX * 20.0f || fabs(m_player->world.t[2]) > sizeZ * 20.0f)
        {
            // move the world origin by whole water tiles under the player
            VecCopy(m_worldOffset, m_loader->World()->local.t);
            sObject *world = m_loader->World();
            world->local.t[0] = (int)((m_player->world.t[0] + world->local.t[0]) / sizeX) * sizeX;
            world = m_loader->World();
            world->local.t[2] = (int)((m_player->world.t[2] + world->local.t[2]) / sizeZ) * sizeZ;
            VecDiff(m_worldOffset, m_loader->World()->local.t, m_worldOffset);
            m_loader->World()->HierarchySweep(this, 3, 1);
            sRuntimeInstance *r = subObjects->FindByID(0, 0x2fa942f6, 0);
            if (r)
                r->Message(0x4a342cbd, 0, (uintptr_t)m_worldOffset);
        }
    }
    MsgNet::IMessenger *messenger = MsgNet::GetDefaultMessenger();
    float remaining = GetTimeCompr((E_TimeCompr)0x12) * dt;
    float done = 0.0f;
    do
    {
        float step;
        if (remaining < 1.0f)
            step = remaining;
        else
        {
            step = 1.0f;
            if (remaining - 1.0f < 0.01f)
                step = remaining - 1.0f + 1.0f;
        }
        m_crewAI->Update(step);
        sObject *next;
        for (sObject *o = STAB_SEL(m_lastAction ? m_lastAction->sibling : 0, m_lastAction->sibling); o; o = next)   // SIM-228: no top node between Answer type 0 and LoadScene
        {
            next = o->sibling;
            o->Action(step);
        }
        if (m_colManager)
            m_colManager->Action(step);
        m_units->UpdateLogic(step);
        m_gameInfo->CheckDepthReports(this, step);
        GetTimeComprManager()->EndFrame();
        if (messenger)
            messenger->Update();
        done += step;
        SH3MOD_EV_SIM_STEP(step)
        remaining = (float)((x87float)GetTimeCompr((E_TimeCompr)0x12) * dt - done);
    } while (remaining > 0.0f);
    m_terrain->Update(done);
    sObject::Action(done);
    m_water.m_updateBump = false;
    for (sMaterial *m = m_libMaterials; m && m->controllers; m = (sMaterial *)m->next)
        m->Action(done);

    // game clock
    int before = (int)(m_seconds * 1000.0f);
    m_seconds += done;
    int ms = -before - (int)(m_seconds * -1000.0f);
    if (m_seconds > 3600.0f)
    {
        m_seconds -= 3600.0f;
        m_hours += 1.0f;
    }
    FILETIME ft;
    SystemTimeToFileTime(&m_time, &ft);
    ULARGE_INTEGER t;
    t.LowPart = ms;
    t.HighPart = 0;
    *(unsigned __int64 *)&ft += t.QuadPart * 10000;
    FileTimeToSystemTime(&ft, &m_time);
    m_gameInfo->UpdateReports(&m_gameInfo->m_reportState, this, done);

    if (m_stats.enabled)
    {
        SSceneStats *stats = &m_stats;
        stats->Clear(stats->enabled);
        HierarchySweep(this, 1, 1);
    }
    g_bSceneDirty = false;
    // Ctrl+P: hide the particles near the view
    if (sInput::Input->keys[0x50] > sInput::Input->prevKeys[0x50] && sInput::Input->keys[0x11] != 0.0f)
        g_bHideParticles = !g_bHideParticles;
StateDumpScene(this, done); CP_SCENE_ACTION_END(done) }

// The 15 time-compression factors from [TIME COMPRESSION] of the main config (keys are the
// manager's level names; -1 when missing).
// FUNCTION: SH3 0x004d7620
void CGameSim::LoadTimeCompression(CIniFile *ini)
{
    for (int i = 0; i < 15; i++)
    {
        char const *key = GetTimeComprManager()->GetComprName(i);
        float f = ini->GetPrivateProfileFloat("TIME COMPRESSION", key, -1.0f);
        GetTimeComprManager()->SetCompr(i, f);
    }
}

// Range test of an object against a distance: the mission's value at +0x2778 (career) or the
// sea's m_windSpeed field otherwise, compared with the object's floats at +0xb0 / +0xb4 (the object is the player's
// CSubmarine platform: m_fStormWind / m_fStormRain, x64: their own offsets; the use of m_windSpeed here is as in 1.4b).
// FUNCTION: SH3 0x004d7670
bool CGameSim::IsInRange(sObject *obj, bool career)
{
    if (!obj)
        return false;
    float range = career ? m_mission->m_fWindSpeed : m_water.m_sea.m_windSpeed;
    return CP_SCENE_ISINRANGE(range > ((float *)obj)[ENG_X64_OR_X86(offsetof(CSubmarine, m_fStormWind), 0xb0) / 4] || m_precipitation > ((float *)obj)[ENG_X64_OR_X86(offsetof(CSubmarine, m_fStormRain), 0xb4) / 4], obj, career, range, m_precipitation, m_water.m_sea.m_windSpeed);
}


// Load a scene file with the Game.log banner; the loader flag merging is set meanwhile (keep the current world).
// FUNCTION: SH3 0x004d76d0
void CSceneLoader::LoadFile(char *file)
{
    merging = 1;
    WriteLog("\n****************** <%s> *******************\n", file);
    if (!Load(file))
        WriteLog("  Not Found.\n");
    merging = 0;
}

// Starts each file with the name "Unknown(zon,dsd?)" in g_szLoading (the name the load-error list uses until a chunk names the file).
// FUNCTION: SH3 0x004d7720
bool CSceneLoader::CheckVersion(_iobuf *f)
{
    strcpy(g_szLoading, "Unknown(zon,dsd?)");
    return cEngAnswer::CheckVersion(f);
}


// Loads a scene file into the scene loader with the usual log lines.
inline void LoadLogged(CSceneLoader *l, char *file)
{
    WriteLog("\n****************** <%s> *******************\n", file);
    if (!l->Load(file))
        WriteLog("  Not Found.\n");
}
inline void LoadLoggedQuiet(CSceneLoader *l, char *file)
{
    l->merging = 1;
    WriteLog("\n****************** <%s> *******************\n", file);
    if (!l->Load(file))
        WriteLog("  Not Found.\n");
    l->merging = 0;
}
// FUNCTION: SH3 0x004d7780
inline bool CSceneEngLoader::Load(char *file)
{
    CSceneLoader *l = m_loader;
    WriteLog("\n****************** <%s> *******************\n", file);
    bool ok = l->cAnswer::Load(file);
    if (!ok)
        WriteLog("  Not Found.\n");
    return ok;
}

// FUNCTION: SH3 0x004d77c0
inline void CSceneEngLoader::LoadQuiet(char *file)
{
    CSceneLoader *l = m_loader;
    l->merging = 1;
    WriteLog("\n****************** <%s> *******************\n", file);
    if (!l->Load(file))
        WriteLog("  Not Found.\n");
    l->merging = 0;
}
// Called for every chunk of a scene file (.sim/.dsd/.zon/.anm): keeps the library
// lists apart from the scene, reports duplicates and suspicious data.
// FUNCTION: SH3 0x004da190
int CSceneLoader::Answer(int type, int sub, int size)
{
    int ret = 0; static sObject *g_triangleObject; static bool g_bObjectUnlit; static bool g_bObjectFlag2;   // 0x56688c / 0x566890 / 0x566891
    unsigned int id[2];     // one id buffer for the whole function: the object and material cases copy the chunk's id into it, the controller case keeps the allocation size in id[0]
    if (g_loadProgress)
        g_loadProgress->Message(g_loadProgressMsg, size, 0);
    switch (type)
    {
    case 0:     // file begin / end
        switch (sub)
        {
        case 1:
        {
            if (m_loadingLibrary)
            {
                merging -= merging > 0;
                sRuntimeInstance::SolveLateBindings(false);
                fromFile = false;
                ret = 0;
            }
            else
                ret = cEngAnswer::Answer(0, 1, size);
            if (merging == 0)
            {
                CreateClones(m_sim->m_libObjects);
                World()->AddChild(&m_sim->m_water);
                m_sim->SetupSky();
            }
            // detach the library lists from the engine's global lists again
            if (m_sim->m_libObjects)
                *m_sim->m_libObjects->pprev = 0;
            if (m_sim->m_libGeometries)
                *m_sim->m_libGeometries->pprev = 0;
            if (m_sim->m_libMaterials)
                *m_sim->m_libMaterials->pprev = 0;
            strcpy(g_szLoading, "Tu");
            return ret;
        }
        case 0:
        {
            if (merging == 0)
            {
                // a new scene: forget the old one
                World()->RemoveChild(&m_sim->m_water, false, false);
                while (m_sim->m_camera.renderControllers)
                    delete (sVirtual *)m_sim->m_camera.renderControllers;
                while (m_sim->m_camera.controllers)
                    delete m_sim->m_camera.controllers;
                while (m_sim->m_models)
                    delete m_sim->m_models;
                m_sim->m_sun = 0;
                if (m_sim->m_player)
                    m_sim->m_player->DeleteMe();
                m_sim->m_player = 0;
                m_sim->m_lights = 0;
                m_sim->m_controlRoom = 0;
                m_sim->m_radioRoom = 0;
                m_sim->m_conningTower = 0;
                m_sim->m_terrainNode = 0;
                delete m_sim->m_sunHalo;
                m_sim->m_sunHalo = 0;
                m_sim->m_lastAction = 0;
            }
            ret = cEngAnswer::Answer(0, 0, size);
            if (merging == 1 && World()->GetClassID() != 10)
            {
                // put the loaded world under an all-enclosing sector
                CSceneSector *sector = new CSceneSector(world, (sRuntimeInstance **)objectList);
                sector->ID[0] = 2;
                sector->ID[1] = 1;
                m_sim->RemoveChild(World(), false, true);
                SetVector(sector->bmin, -1e8f, -1000.0f, -1e8f);
                SetVector(sector->bmax, 1e8f, 200.0f, 1e8f);
                sector->AddVisibleSectorID(sector->ID, true);
                root = sector;
            }
            AppendToList((sAutoList **)&sObject::globallist, m_sim->m_libObjects);
            AppendToList((sAutoList **)&sGeometry::globallist, m_sim->m_libGeometries);
            AppendToList((sAutoList **)&sMaterial::globallist, m_sim->m_libMaterials);
            return ret;
        }
        }
        return cEngAnswer::Answer(0, sub, size);
    case 1:     // file header
    {
        // Chunk() at each use: sh3.exe reloads the chunk pointer after the flag stores (0x4da5b8)
        if ((Chunk()[8] & 6) == 2)
        {
            Chunk()[8] -= 2;
            g_bObjectFlag2 = true;
        }
        else
            g_bObjectFlag2 = false;
        if (g_bNoLighting)
        {
            g_bObjectUnlit = !(Chunk()[8] & 8);     // the chunk read at each use (two loads of the byte, the second in cl in front of the first: 0x4da5be)
            Chunk()[8] |= 8;
        }
        return cEngAnswer::Answer(1, sub, size);
    }
    case 4:     // object
    {
        if (sub == 2 && m_bNoLights)
        {
            int light = *(int *)(Chunk() + 0x42);
            if (light == 0 || light == 1)
            {
                WriteLog("This file must not have lights.\n");
                AddLoadError();
                return 0;
            }
        }
        id[0] = ((unsigned int *)Chunk())[0];
        id[1] = ((unsigned int *)Chunk())[1];
        sObject *obj = *objectList;
        if (!obj || memcmp(obj->ID, id, sizeof(obj->ID)))
        {
            ret = cEngAnswer::Answer(4, sub, size);
            obj = *objectList;
            if (STAB_SEL(obj ? !memcmp(obj->ID, id, sizeof(obj->ID)) : !g_bObjectUnlit && g_bObjectFlag2, !obj || !memcmp(obj->ID, id, sizeof(obj->ID))))   // SIM-216: a load that gave no object is logged below unless the flags skip both uses of obj (1.4b's silent path)
            {
                if (g_bObjectUnlit && obj->geometry)
                    obj->geometry->geoFlags &= ~4;
                if (!g_bObjectFlag2 && obj->geometry && !obj->geometry->drawList && obj->geometry->numFaces > 6)
                    g_triangleObject = obj;
                goto obj_done;

            }
        }
        WriteLog("Object already loaded (or ID conflict): \"%s\".\n", STAB_SEL(obj && obj->FindBypID(id, 0) ? ((sRefTarget *)obj->FindBypID(id, 0))->name : "?", ((sRefTarget *)obj->FindBypID(id, 0))->name));   // SIM-216
        AddLoadError();
    obj_done:   g_bObjectUnlit = false;     // one shared tail
        return ret;
    }
    case 8:     // end of the geometry of an object
        ret = cEngAnswer::Answer(8, sub, size);
        if (g_triangleObject && *(unsigned int *)g_triangleObject->name != 0x5f444853)     // "SHD_"
        {
            WriteLog("Object \"%s\" rendered as triangles.\n", g_triangleObject->name);
            AddLoadError();
            if (!g_triangleObject->geometry->strips)
                g_triangleObject->geometry->CreateDrawList(false, true, false, true);
        }
        g_triangleObject = 0;
        return ret;
    case 2:     // material
    {
        unsigned int *data = (unsigned int *)Chunk();
        id[0] = data[0];
        id[1] = data[1];
        bool loaded = *materialList && !memcmp((*materialList)->ID, data, 8);
        unsigned int format = data[5] >> 8;
        if (!loaded)
        {
            char cwd[0x104];
            getcwd(cwd, 0x104);
            if (SetCurrentDirectoryA(m_cwd))
                if ((m_sim->m_texturesHigh ? chdir("data//Textures//TNormal") : chdir("data//Textures//TLowRes")) == -1)
                    SetCurrentDirectoryA(cwd);
            ret = cEngAnswer::Answer(2, sub, size);
            SetCurrentDirectoryA(cwd);
        }
        bool conflict = loaded;
        if (!conflict)
            conflict = *materialList && memcmp((*materialList)->ID, id, 8);
        if (conflict)
        {
            WriteLog("Material already loaded (or ID conflict): \"%s\".\n",
                     STAB_SEL((*materialList)->FindBypID(id, 0) ? ((sRefTarget *)(*materialList)->FindBypID(id, 0))->name : "?", ((sRefTarget *)(*materialList)->FindBypID(id, 0))->name));   // SIM-216
            AddLoadError();
            ret = 0;
        } else {
            if ((format & 0x7f) == 8)
                WriteLog("Texture format RGB8: \"%s\". (WARNING)\n", Chunk() + 0x24);
            if (!(format & 0x80) && ((unsigned int *)Chunk())[6])
                WriteLog("Texture without compression: \"%s\". (WARNING)\n", Chunk() + 0x24);
        } return ret;
    }
    case 10:    // controller
    {
        id[0] = allocsize;      // the size before the call, in the id buffer (a memory variable: 0x4da8f8)
        g_ctlType = sub;
        ret = cEngAnswer::Answer(10, sub, size);
        if (id[0] == (unsigned int)allocsize)
        {
            // nothing was created: tell why
            sControllerChunk *data = (sControllerChunk *)Chunk();   // the class test reads this copy; the logs below re-read Chunk() (sh3.exe 0x4da95d..)
            char *cls = data->className;
            if (sRuntimeClass::GetRuntimeClass(cls) && data->ownerId[0] && data->ownerId[1])
            {
                if (GlobalFind(data->id))
                {
                    WriteLog("Duplicate: Controller(class \"%s\", ID:%x-%x).\n", ((sControllerChunk *)Chunk())->className, ((sControllerChunk *)Chunk())->id[0], ((sControllerChunk *)Chunk())->id[1]);
                    AddLoadError();
                    return ret;
                }
                sRuntimeInstance *o;        // search first; "not found" returns on its own, the clone message runs into the common return (the four early exits jump to ITS epilogue, 0x4daa14)
                for (o = Clones(); o; o = (sRuntimeInstance *)o->next)
                    if (o->ID[0] == ((sControllerChunk *)Chunk())->ownerId[0] && o->ID[1] == ((sControllerChunk *)Chunk())->ownerId[1])
                        break;
                if (!o)
                {
                    WriteLog("Owner not found: Controller(class \"%s\", Owner ID:%x-%x).\n", ((sControllerChunk *)Chunk())->className, ((sControllerChunk *)Chunk())->ownerId[0], ((sControllerChunk *)Chunk())->ownerId[1]);
                    AddLoadError();
                    return ret;
                }
                WriteLog("Owner is a CLONE. Controller will not be loaded: Controller(class \"%s\", Owner ID:%x-%x).(WARNING)\n",
                         ((sControllerChunk *)Chunk())->className, ((sControllerChunk *)Chunk())->ownerId[0], ((sControllerChunk *)Chunk())->ownerId[1]);
            }
        }
        return ret;
    }
    case 6:     // animation keys
    {
        if (g_ctlType < 8)
        {
            char *data = Chunk();
            if (*(unsigned short *)(data + 0x12))
            {
                int last = *(unsigned short *)(data + 0x12) - 1;
                float duration = *(float *)(data + 0x14 + (g_ctlKeySize[g_ctlType] + 4) * last);
                float rate = last / duration;
                if (rate > 8.0f && duration >= 0.5f)
                    WriteLog("A lot of animation keys(%f/sec): <%s> controller(ID:%x-%x).\n", (double)rate,
                             g_ctlTypeName[g_ctlType], ((unsigned int *)data)[0], ((unsigned int *)data)[1]);
            }
        }
        return cEngAnswer::Answer(6, sub, size);
    }
    case 1000:  // file name
    {
        char *name = Chunk() + 8;
        if (Chunk()[8] && 0x7f - strlen(g_szLoading) > strlen(name))
        {
            // a copy loop of its own (two walking pointers), as in sh3.exe 0x4dab10
            char *d = g_szLoading;
            char c;
            do {
                c = *name++;
                *d++ = c;
            } while (c);
        }
        return cEngAnswer::Answer(1000, sub, size);
    }
    }
    return cEngAnswer::Answer(type, sub, size);
}

// CSceneSector's constructor (declared in scene.h; __forceinline: sh3.exe inlines it in Answer). Defined here, behind Answer.
inline CSceneSector::CSceneSector(sObject *parent, sRuntimeInstance **list) : sSectorAlignedBox(parent, 0, list) { }

// FUNCTION: SH3 0x004d68f0
// CUnitModel::`scalar deleting destructor'
// FUNCTION: SH3 0x004d6970
// CUnitInstance::GetClassID
// FUNCTION: SH3 0x004d6980
// CUnitInstance::IsKindOf
// FUNCTION: SH3 0x004d69b0
// CSkyController::GetClassID
// FUNCTION: SH3 0x004d69c0
// CSkyController::IsKindOf
// FUNCTION: SH3 0x004d69f0
// CCrewFigure::GetClassID
// FUNCTION: SH3 0x004d6a00
// CCrewFigure::IsKindOf
// FUNCTION: SH3 0x004d7760
// CSceneLoader::`scalar deleting destructor'
// FUNCTION: SH3 0x004d7810
// CUnitInstance::`scalar deleting destructor'
// FUNCTION: SH3 0x004d7860
// CSkyController::`scalar deleting destructor'
// FUNCTION: SH3 0x004d7880
// CCrewFigure::`scalar deleting destructor'
// FUNCTION: SH3 0x004d7a50
// CGameSim::GetClassID
// FUNCTION: SH3 0x004d7a60
// CGameSim::IsKindOf
// FUNCTION: SH3 0x004d7fc0
// CSiblingSwitch::`scalar deleting destructor' (slot 0 of its vftable 0x52d700; ICF: also CSceneNode's, slot 0 of 0x52d988)
// FUNCTION: SH3 0x004dab80
// CSceneSector::`scalar deleting destructor'
// FUNCTION: SH3 0x004db060
// CGameSim::`scalar deleting destructor'
