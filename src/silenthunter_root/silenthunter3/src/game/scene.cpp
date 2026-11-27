// scene.cpp (name guessed) -- the simulation front end CGameSim: scene/world loading,
// unit model library, crew figures, sky, render loop.  Code 0x4d68f0-0x4db64f.  Huge functions are STUBs with approximate or summarised bodies (see TU_MAP.md).
#define SCENE_CPP    // scene.h: CSceneNode's constructor is declared only; this file defines it (inline) in front of CGameSim::LoadScene
#include "scene.h"
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../Modernization/Modernization.h"
#else                                       // the byte-identical build: the vanilla tokens (no include)
#define MOD_CAM_SETPARAMS(cam, a, b, c, d, e, f, g, h, i, j)   cam.SetParameters(a, b, c, d, e, f, g, h, i, j)
#define MOD_RT_ASPECT(a)                    a
#define MOD_SCENE_END(cam)
#endif
#ifdef STAB_ENABLED                         // stage-2 fixes (docs/stability/STABILITY_FIXES.md)
#include "../Stability/Stability.h"
#else                                       // the byte-identical build: the original tokens (no include: it takes a $L number)
#define STAB_RET(cond)
#define STAB_RETV(cond, v)
#define STAB_DO(stmt)
#define STAB_ORIG(stmt)                     stmt;
#define STAB_SEL(fixed, orig)               orig
#endif
#line 5
static bool g_bLoadErrors = false;  // 0x5661b4  (static: cl lets its store pass the pointer stores; zero-initialised: behind g_ctlType 0x5661b0, the object's only uninitialised global, and in front of the block at the end of the file)
// (g_bObjectUnlit 0x566890, the object being loaded was made unlit, is a function static of CSceneLoader::Answer now, as g_triangleObject and g_bObjectFlag2: static as before (Answer's h[8] load for `|= 8' passes its store, 0x4da5be; fableS4), and at its address: behind DrawMuseum's statics, not in front of g_ctlType; fableL4, Answer's code unchanged)
// FUNCTION: SH3 0x004d6910
// CUnitModel::~CUnitModel (in class, scene.h: emitted behind ??_GCUnitModel 0x4d68f0 at the head of the object)
// FUNCTION: SH3 0x004d6930
CUnitInstance::CUnitInstance(sRuntimeInstance **list, sRefTarget *obj, CGameSim *scene) : sRefTarget(list)
{
    m_object = obj;
    m_scene = scene;
    ID[0] = 0xa667529f;
    ID[1] = 0x7c5c6cff;
    m_extra = 0;
}
// The constructors of the two classes whose vftables this TU emits (WaterObject.h, ConfigureMan.h) are inlines defined here: sh3.exe's .rdata has the vftables in the order CSceneLoader 0x52d5f8, CUnitModel, CUnitInstance, CSkyController, CCrewFigure, and the classes' GetClassID / IsKindOf (0x4d69b0 .. 0x4d6a23) follow CUnitInstance's in that order: the constructors were compiled here (standalone, dropped by the linker), behind CUnitInstance's (fableL6; every function byte-identical).
inline CSkyController::CSkyController(sRuntimeInstance **list, CGameSim *scene) : sRenderController(list) { sController::Reset(); m_scene = scene; }
inline CCrewFigure::CCrewFigure(sRuntimeInstance **list) : sRuntimeInstance(list) { m_extra = 0; m_headPart2 = 0; m_headPart1 = 0; m_head = 0; m_body = 0; m_rankTex = 0; m_rankCleared = false; }
void AddLoadError(); void ReportLoadErrors(char *what); void SetDefaultMaterial(sObject *obj, sMaterial *mat, int flags); void AppendToList(sAutoList **list, sAutoList *node); void LinkList(sAutoList **list, sAutoList *node); void VecCopy(float *d, float *s); void VecDiff(float *out, float *a, float *b); void SetVector(float *v, float x, float y, float z); void SetPosition(sObject *obj, float x, float y, float z); void ReplaceMaterial(sObject *obj, sMaterial *from, sMaterial *to); void AddUnitModel(CGameSim *scene, char *name); void SetTexture(sGeometry *geom, char *tex, int bumpFormat); void LoadLogged(CSceneLoader *l, char *file); void LoadLoggedQuiet(CSceneLoader *l, char *file);   // the helpers are defined behind their users (fableL11: every CGameSim member below is an end-phase function in sh3.exe)
//
//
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
      m_858((unsigned int)-1, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0)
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
    m_b4 = 0;
    m_camYaw = 0.0f;
    m_camPitch = 0.0f;
    m_loader = new CSceneLoader(0x65, this);
    getcwd(m_loader->m_cwd, 0x104);
    m_engLoader = new CSceneEngLoader(m_loader);
    // IEngLoader (Utils.h) declares the Load/LoadQuiet virtuals: the polymorphic primary
    // base at +0.
    IEngLoader::SetEngineLoader(m_engLoader);
    LoadObjectLibrary();
    m_loader->SetWorld(this);
    m_camera.world.t[1] = 0.3f;
    sCamera::EnableSpecular(true, 0.15625f);
    m_sun = 0;
    m_7e8 = (sVirtual *)new CSimData;
    m_mission = new CMission;
    m_terrain = new CTerrain(this);
    ((CSimData *)m_7e8)->Deserialize();
    m_units = new CMisUnitsConfig((CGameSim *)this);
    m_7f0 = new CCrewAI((char *)this);
    m_models = 0;
    m_player = 0;
    m_7fc = 0;
    m_800 = 0;
    m_804 = 0;
    m_lights = 0;
    m_818 = (sRefTarget *)sRuntimeClass::Create("SH3ColManager", &subObjects, (unsigned int)this, 0);
    if (m_818)
        m_818->refcount = 2;
    m_sunHalo = 0;
    m_820 = 0.0f;
    m_hours = 0.0f;
    m_seconds = 0.0f;
    ID[0] = 4;
    ID[1] = 1;
    m_gameInfo = new CGameInfo(this, true);
    m_idManager = MsgNet::GetDefaultIDManager();
    m_idManager->vf02(8);
    char trace[0x400];
    DWORD size;
    char user[0x400];
    user[0] = 0;
    size = sizeof(user);
    GetUserNameA(user, &size);
    strcpy(trace, "app_id_");
    strcat(trace, user);
    strcat(trace, ".trace");
    m_idManager->vf12((int)trace);
    m_messenger = MsgNet::GetDefaultMessenger();
    m_messenger->vf08((int)m_idManager);
    m_84c = 0.0f;
    m_848 = 0.0f;
    m_854 = 0;
    m_850 = 0;
    LoadEffects();
    m_900 = 0;
    m_postEffect = 0.0f;
    m_92c = &g_Timer;
    m_930 = 1.0f;
    m_810 = 0;
    m_940 = false;
    m_948 = (int)arg;
    sAssocTable::GlobalRepository.Set(0x656d6167, (unsigned int)this);    // "game"
    m_814 = 0;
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
                if (m_b4->child)
                    src = m_b4->child->HierarchySweep(&finder, 0, 2);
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
                for (c = (sController *)node->_unk_0xa0; c; c = (sController *)c->next)
                    c->Assign(clone, 0, 0);
                LinkList((sAutoList **)&clone->_unk_0xa0, (sAutoList *)node->_unk_0xa0);
                for (c = node->controllers; c; c = (sController *)c->next)
                    c->Assign(clone, 0, 0);
                LinkList((sAutoList **)&clone->controllers, node->controllers);
                node->subObjects = 0;
                node->_unk_0xa0 = 0;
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
                        if (node->geometry->materials[i]->textures[0]->_unk_0x38 & 0x40)
                            node->geometry->materials[i]->_unk_0xa7 = true;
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
            CSensorsCtl *sensors = new CSensorsCtl((sRuntimeInstance **)&obj->_unk_0xa0, (unsigned int)this);
            sensors->Assign(obj, 0, 0);
            sensors->Reset();
        }
        new CUnitInstance(&obj->subObjects, (sRefTarget *)unit, this);
        sRuntimeInstance *sel = obj->subObjects->FindByID(0, 0x1d477b17, 0);
        if (sel)
            *(int *)sel->Message(0x2714, 0, 0) = unit->m_n68;
    }
    m_units->OnUnitSpawned(unit, obj);
    return obj;
}

// ---- the object's namespace-scope data (fableL4; sh3.exe .data 0x53d250-0x53d290, .bss 0x5661b0-0x566645) ----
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
__forceinline CUnitInstance::~CUnitInstance() { if (m_object) m_scene->m_units->RemoveUnit(m_object); delete m_extra; }   // WORKAROUND: __forceinline (the original ??_G inlines it; no other use of the dtor is known). Defined here (was at the end of scene.h): sh3.exe has ??_GCUnitInstance 0x4d7810 right in front of ~CGameSim (fableL6)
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
    m_b4->DeleteMe();
    while (*m_loader->objectList)
        (*m_loader->objectList)->DeleteMe();
    delete m_loader;
    delete m_engLoader;
    IEngLoader::SetEngineLoader(0);
    delete m_terrain;
    delete m_units;
    delete m_7f0;
    delete m_mission;
    delete m_7e8;
    if (m_818)
        m_818->DeleteMe();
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
        l->_unk_0x2238 = 1;
        WriteLog("\n****************** <%s> *******************\n", path);
        if (!l->Load(path))
            WriteLog("  Not Found.\n");
        l->_unk_0x2238 = 0;
    }
    if (m_loader->World()->child != before)
    {
        AddUnitModel(this, name);
        CUnitModel *m = m_models;
        if (sensors == 1 && ((type >= 0 && type <= 13) || (type >= 100 && type <= 104) ||
                             (type >= 300 && type <= 306) || (type >= 400 && type <= 408)))
        {
            sRuntimeClass::Create("GameInfoMonitoringSensors", (sRuntimeInstance **)&m->m_model->controllers,
                                  (unsigned int)this, type);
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
        char name[] = "RankDecoxxxxxxxx";
        itoa((int)fig->m_body, name + 8, 16);
        fig->m_rankTex = Tex.AddTexture(name, 0, (MatFlag)0x28, (TexFormat)5, 0x100, 0x20,
                                        (DataFormat)6, (TexType)0, 1, true);
        fig->m_body->geometry->ReplaceMaterial(1, (sMaterial *)fig->m_body->geometry->materials[1]->Clone());
        fig->m_body->geometry->materials[1]->_unk_0xa7 = true;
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
// The helpers from AddLoadError to CSiblingSwitch::Action stand here, between CreateFigure and LoadScene (fableL19; they stood behind Message).  They are compiled in place either way (0x4d6a30 .. 0x4d6dcf, in front of every deferred function), but the place of CSiblingSwitch's constructor in the file is the place of the class's ??_G among the deferred functions: sh3.exe has it at 0x4d7fc0, between CreateFigure and LoadScene, while the class's vftable lies between ReportLoadErrors' and SetupSky's literals (the constructor compiled in place).  Both hold only with this file order.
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

// Inline form of AppendToList used where the original inlines the append.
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

// Inline vector helpers.
inline void VecCopy(float *d, float *s)
{
    d[0] = s[0];
    d[1] = s[1];
    d[2] = s[2];
}
inline void VecDiff(float *out, float *a, float *b)
{
    out[0] = a[0] - b[0];
    out[1] = a[1] - b[1];
    out[2] = a[2] - b[2];
}
inline void SetVector(float *v, float x, float y, float z) { v[0] = x; v[1] = y; v[2] = z; }   // as Terrain.cpp's
// Sets the translation of a transform.
inline void SetPosition(sObject *obj, float x, float y, float z)
{
    obj->local.t[0] = x;
    obj->local.t[1] = y;
    obj->local.t[2] = z;
}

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
// CSiblingSwitch's constructor (declared in scene.h): appends the node at the end of the children of `parent`. Defined here, in front of the class's Action (fableL18): sh3.exe has the class's vftable between ReportLoadErrors' and SetupSky's literals (fableL6) and loads sObject's vftable imports behind SetDefaultMaterial's ReplaceMaterial and in front of SetupSky's ColorToVector.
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
#else                                       // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_SCENE_LOAD()
#define CP_SCENE_ACTION_BEGIN(dt)
#define CP_SCENE_ACTION_RETURN                  return
#define CP_SCENE_ACTION_END(gameDt)
#define CP_SCENE_ISINRANGE(vanilla, obj, career, range, rain, seaWind) vanilla
#define CP_SCENE_NIGHT_FOG(fogEnd, above)       fogEnd
#define CP_SCENE_POST_EFFECT(effect, strength, underwater)
#define CP_SCENE_COLMGR_ACTION(mgr, dt)         mgr->Action(dt)
#endif
#line 609

// Loads a mission scene: the scene files, the mission, the player's submarine interior,
// the intro camera, the sea and sky colours of the sea type, then the terrain.
// FUNCTION: SH3 0x004d7fe0
void CGameSim::LoadScene()
{ CP_SCENE_LOAD()
    unsigned int seed = Random32();
    m_loader->m_2255 = false;
    g_bLoadErrors = false;
    m_hours = 0.0f;
    m_seconds = 0.0f;
    // dynamic shadows are disabled by renaming their runtime class while loading
    sRuntimeClass *shadow = sRuntimeClass::GetRuntimeClass("DynamicShadow");
    char *shadowName = shadow ? shadow->name : 0;
    if (shadow && !g_MainCfg.GetPrivateProfileYesNo("VIDEO", "DynamicShadows", false))
        shadow->name = "xxx";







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

    m_units->Reset();
    m_mission->Clear();
    m_gameInfo->LoadMission(m_mission);
    m_units->SetupPlayerUnit();
    m_time.wYear = (WORD)m_mission->m_nStartYear;
    m_time.wMonth = (WORD)m_mission->m_nStartMonth;
    m_time.wDay = (WORD)m_mission->m_nStartDay;
    m_time.wHour = (WORD)m_mission->m_nStartHour;
    m_time.wMinute = (WORD)*(long *)((char *)m_mission + 0x278c);
    m_time.wSecond = 0;
    m_time.wMilliseconds = 0;
    m_time.wDayOfWeek = 0;
    FILETIME ft;
    SystemTimeToFileTime(&m_time, &ft);
    FileTimeToSystemTime(&ft, &m_time);
    m_units->Init(seed);
    m_units->ApplyPlayerNames();
    CountCrewGrades((int *)&m_units->m_nCampaignDay, (int *)&m_units->m_nCampaignMonth, (int *)&m_units->m_nCampaignYear);

    // move the world origin by whole water tiles near the player
    float sizeX = m_water.m_sea.m_heightScale * 3.0f;
    float sizeZ = m_water.m_sea.m_18 * 3.0f;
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
    char *cls = (char *)m_units->GetPlayerPlatformValue();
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
            m_7fc = child;
        for (i = 0; i < 4; i++)
        {
            strcpy(path + strlen(cls) + 1, s_interiorFiles[1][i]);
            LoadLoggedQuiet(m_loader, path);
        }
        if (child->ID[0] != 2 && child->ID[1] != 1)
            m_800 = child;
        for (i = 0; i < 4; i++)
        {
            strcpy(path + strlen(cls) + 1, s_interiorFiles[2][i]);
            LoadLoggedQuiet(m_loader, path);
        }
        if (child->ID[0] != 2 && child->ID[1] != 1 && child != (sObject *)m_7fc && child != (sObject *)m_800)
            m_804 = child;
        g_bNoLighting = false;
    }

    LoadLoggedQuiet(m_loader, "data/IntroCam.dat");
    m_814 = new CSiblingSwitch(m_loader->World(), true);
    m_814 = new CSiblingSwitch(m_loader->World(), false);
    m_814->name = new char[11];
    strcpy(m_814->name, "LastAction");

    CSeaEnv env;
    LoadLoggedQuiet(m_loader, env.GetEnvColors(m_mission->m_bWeather2784));
    LoadLoggedQuiet(m_loader, env.GetSkyColors(m_mission->m_bWeather2784));
    sObject *skyColor = (sObject *)((sRefTarget *)sObject::globallist)->FindByName("SkyColor");
    if (skyColor)
        skyColor->ChangeParent(m_lights, true);
    m_terrain->Clear();
    m_terrain->Reset((m_mission->m_nStartYear * 100 + m_mission->m_nStartMonth) * 100 + m_mission->m_nStartDay);
    m_7f0->Start();
    m_loader->m_2255 = true;
    m_units->RegisterUsedNames();
    m_units->m_d28 = 0.0;
    m_units->SpawnUnits(true);
    m_units->m_d28 = 20000.0;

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
    if (!(m_848 > 0.0f))
    {
        m_848 = 3.0f;
        m_84c = 3.0f;
        m_850 = 0xff;
        m_854 = 0;
    }

    // the node under which the terrain sectors are placed, at the world origin
    m_810 = new CSceneNode(m_loader->World());
    float *dst = m_810->local.t, *src = m_loader->World()->local.t;
    dst[0] = src[0] * -1.0f;
    dst[1] = src[1] * -1.0f; dst[2] = src[2] * -1.0f;
    m_810->local.flag = true;
    m_terrain->CreateSectors(m_810);
    m_terrain->Update(0);
    WriteLog("Game = 0x%08X\n", this);
    WriteLog("GlobalSector = 0x%08X\n", m_loader->World());
    g_bSceneDirty = false;
}
inline void Sc_L3(CGameSim *p) { if (p) p->LoadScene(); } inline CSceneNode::CSceneNode(sObject *parent) : sObject(parent, 0, 0) { Sc_L3(0); }   // CSceneNode's constructor (declared in scene.h).  Sc_L3: FITTED (fableL19; no code in any user: the argument is 0).  sh3.exe has the class's vftable 0x52d988 inside LoadScene's literals, at the place of its `new CSceneNode` (between "Game = .." and "Scene"; a function's literals are emitted last use first): LoadScene was the first compiled user of the vftable, so no copy of the constructor was compiled in front of it.  An inline is expanded uncompiled only along the edge of a call cycle that c2 drops: LoadScene -> constructor -> Sc_L3 -> LoadScene, with the constructor the last of the three in the file.  The copy and the class's ??_G follow LoadScene (dropped / folded by the link).
// Loads the museum scene: like LoadScene, without the submarine interior.
// FUNCTION: SH3 0x004d8a00
void CGameSim::LoadMuseumScene()
{
    unsigned int seed = Random32();
    m_loader->m_2255 = false;
    g_bLoadErrors = false;
    m_hours = 0.0f;
    m_seconds = 0.0f;
    // dynamic shadows are disabled by renaming their runtime class while loading
    sRuntimeClass *shadow = sRuntimeClass::GetRuntimeClass("DynamicShadow");
    char *shadowName = shadow ? shadow->name : 0;
    if (shadow && !g_MainCfg.GetPrivateProfileYesNo("VIDEO", "DynamicShadows", false))
        shadow->name = "xxx";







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

    m_units->Reset();
    m_mission->Clear();
    m_gameInfo->LoadMission(m_mission);
    m_units->SetupPlayerUnit();
    m_time.wYear = (WORD)m_mission->m_nStartYear;
    m_time.wMonth = (WORD)m_mission->m_nStartMonth;
    m_time.wDay = (WORD)m_mission->m_nStartDay;
    m_time.wHour = (WORD)m_mission->m_nStartHour;
    m_time.wMinute = (WORD)*(long *)((char *)m_mission + 0x278c);
    m_time.wSecond = 0;
    m_time.wMilliseconds = 0;
    m_time.wDayOfWeek = 0;
    FILETIME ft;
    SystemTimeToFileTime(&m_time, &ft);
    FileTimeToSystemTime(&ft, &m_time);
    m_units->Init(seed);
    m_units->ApplyPlayerNames();

    // move the world origin by whole water tiles near the player
    float sizeX = m_water.m_sea.m_heightScale * 3.0f;
    float sizeZ = m_water.m_sea.m_18 * 3.0f;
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

    LoadLoggedQuiet(m_loader, "data/IntroCam.dat");
    m_814 = new CSceneNode(m_loader->World());
    m_814->name = new char[11];
    strcpy(m_814->name, "LastAction");

    CSeaEnv env;
    LoadLoggedQuiet(m_loader, env.GetEnvColors(m_mission->m_bWeather2784));
    LoadLoggedQuiet(m_loader, env.GetSkyColors(m_mission->m_bWeather2784));
    sObject *skyColor = (sObject *)((sRefTarget *)sObject::globallist)->FindByName("SkyColor");
    if (skyColor)
        skyColor->ChangeParent(m_lights, true);
    m_terrain->Clear();
    m_terrain->Reset((m_mission->m_nStartYear * 100 + m_mission->m_nStartMonth) * 100 + m_mission->m_nStartDay);
    m_7f0->Start();
    m_loader->m_2255 = true;
    m_units->RegisterNationNames();
    m_units->m_d28 = 0.0;
    m_units->SpawnUnits(true);
    m_units->m_d28 = 20000.0;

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
    if (!(m_848 > 0.0f))
    {
        m_848 = 0.8f;
        m_84c = 0.8f;
        m_850 = 0xff;
        m_854 = 0;
    }

    // the node under which the terrain sectors are placed, at the world origin
    m_810 = new CSceneNode(m_loader->World());
    float *dst = m_810->local.t, *src = m_loader->World()->local.t;
    dst[0] = src[0] * -1.0f;
    dst[1] = src[1] * -1.0f; dst[2] = src[2] * -1.0f;
    m_810->local.flag = true;
    m_terrain->CreateSectors(m_810);
    m_terrain->Update(0);
    WriteLog("Game = 0x%08X\n", this);
    WriteLog("GlobalSector = 0x%08X\n", m_loader->World());
    g_bSceneDirty = false;
}

// Renders the scene through the main camera (also used by the museum pages): one or two passes, gradient, fade, stats.
inline void SetQuadPos(float* p, float x, float y, float z) { p[0] = x; p[1] = y; p[2] = z; }   // FITTED (hB12)
inline float LerpF(float a, float b, float t) { return (b - a) * t + a; }
// View of the "FogParameters" user data of an interior sector (SH3Controllers/Fog.h: FogParams m_Params at +0x18).
struct SFogUserData { char _pad_0x00[0x18]; SFogParams fog; };
inline void ScaleVec(float *d, float *s, float *k) { d[0] = s[0] * k[0]; d[1] = s[1] * k[1]; d[2] = s[2] * k[2]; }
// FITTED: sh3.exe reads the camera matrix again for each of the two points (no CSE between the sums at 0x4d95f3):
// the matrix pointer is a variable of its own per use, which is what c1 makes of a derived-to-base conversion of
// `this` (`this ? this + K : 0`, codegen-recipes item 158); which class conversion the original had is not known.
inline Transform3D *CamWorld(CGameSim *g) { return g ? &g->m_camera.world : 0; }
// FUNCTION: SH3 0x004d90f0
void CGameSim::DrawMuseum()
{
    static sMaterial s_overlay(0xffff0050, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0); static SQuadPoint s_quad[4]; static sPoint *s_quadPoints[4] = { (sPoint *)&s_quad[0], (sPoint *)&s_quad[1], (sPoint *)&s_quad[2], (sPoint *)&s_quad[3] };   // 0x5666f0 / 0x53d2c0: function statics (s_quad lies between s_statsBack and s_overlay, the pointer table behind LoadScene's)
    float *camParams = (float *)m_camera._pad_0xb4;
    // (cam is declared in front of ComputeHorizon: sh3.exe forms &m_camera there with its own lea, 0x4d9267)
    int clearFlags = 7;
    float savedSea[3];
    savedSea[0] = m_water.m_sea.m_heightScale;
    savedSea[1] = m_water.m_sea.m_14;
    savedSea[2] = m_water.m_sea.m_18;
    // the wave scale as a vector (x and z from m_930, y unchanged), read before m_930 is reset
    float scale[3];
    scale[0] = m_930; scale[1] = 1.0f; scale[2] = m_930;
    m_930 = 1.0f;
    ScaleVec(&m_water.m_sea.m_heightScale, &m_water.m_sea.m_heightScale, scale);
    if (m_camera.worldObject == this)
    {
        m_camera.WriteText(300, 300, -1, "Camera out of sectors", -1, -1);
        return;
    }
    // draw order: terrain node, sky, water last
    m_loader->World()->RemoveChild(m_810, false, false);
    m_loader->World()->AddChild(m_810);
    STAB_DO(if (m_lights) m_loader->World()->RemoveChild(m_lights, false, false)) STAB_ORIG(m_loader->World()->RemoveChild(m_lights, false, false))   // SIM-223: a scene without "Sky"
    STAB_DO(if (m_lights) m_loader->World()->AddChild(m_lights)) STAB_ORIG(m_loader->World()->AddChild(m_lights))
    m_loader->World()->RemoveChild(&m_water, false, false);
    m_loader->World()->AddChild(&m_water);
    sCamera *cam = &m_camera;
    m_water.ComputeHorizon(cam);
    sCamera::EnableDepthTest(true); CP_SCENE_POST_EFFECT(&m_900, &m_postEffect, g_bUnderwater)
    for (;;)
    {
        float zFar = g_bUnderwater ? m_fogUnder.end * m_fogDistance : m_fogDistance;
        MOD_CAM_SETPARAMS(m_camera, camParams[0], camParams[1], camParams[2], camParams[3], zFar,   // m_camera.SetParameters (modernization build: calibrated / Hor+ views)
                               m_camera.zNear, m_camera._unk_0xe4, 1.0f, 0.0f, 0.0f);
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
            CSkyController *sky = STAB_SEL(m_lights ? (CSkyController *)((sRuntimeInstance *)m_lights->_unk_0xa0)->FindByID(0, 0x623677ab, 0) : 0, (CSkyController *)((sRuntimeInstance *)m_lights->_unk_0xa0)->FindByID(0, 0x623677ab, 0));   // SIM-223
            if (sky)
                sky->BeforeRender(&m_camera, 0, true);
            m_water.RenderReflection(m_water.geometry->materials[0]->textures[1], &m_camera);
        }
        if (m_postEffect > 0.0f && m_900)
        {
            if (!m_858.textures[0])
                m_858.textures[0] = Tex.AddTexture("GameRenderTarget", 0, (MatFlag)300, (TexFormat)0x49, 0x400, 0x400,
                                                   (DataFormat)6, (TexType)0, 1, true);
            if (m_858.textures[0])
            {
                int w, h;
                GetViewport(w, h);
                sTexture *t = m_858.textures[0];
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
        SetQuadPos(s_quad[0].pos, 0.0f, (float)m_camera.viewportBottom, m_camera.zNear * 1.001f);
        SetQuadPos(s_quad[1].pos, (float)m_camera.viewportRight, (float)m_camera.viewportBottom, m_camera.zNear * 1.001f);
        SetQuadPos(s_quad[2].pos, (float)m_camera.viewportRight, 0.0f, m_camera.zNear * 1.001f);
        SetQuadPos(s_quad[3].pos, 0.0f, 0.0f, m_camera.zNear * 1.001f);
        // (hB12, FITTED helper) sh3.exe evaluates each vertex z, y, x and then stores x, y, z
        // (0x4d9529: fld zNear / fmul 1.001 / fild bottom / mov [s_quad],0 / fstp / fstp), the order of
        // arguments evaluated right to left into an inline setter; plain member stores compute each
        // value right before its store




        cam->Render();
        sCamera::SetFog(0, 0, 0.0f, 0.0f, 1.0f);
        if (g_bUnderwater)
        {
            // water colour gradient from the top to the bottom of the screen
            // (the world height of the points 10 units in front of the camera at the top and the bottom of the view;
            // y[] is a 3-vector in sh3.exe's frame, its third element is never written)
            float pt[3], pb[3], y[3];
            pt[0] = 0.0f; pt[1] = *(float *)&m_camera._pad_0xe8[0] * 10.0f; pt[2] = 10.0f;
            pb[0] = 0.0f; pb[1] = *(float *)&m_camera._pad_0xe8[0] * -10.0f; pb[2] = 10.0f;
            Transform3D *wt = CamWorld(this);
            y[0] = wt->m[1][1] * pt[1] + wt->m[1][2] * pt[2] + wt->m[1][0] * pt[0] + wt->t[1];
            Transform3D *wb = CamWorld(this);
            y[1] = wb->m[1][1] * pb[1] + wb->m[1][2] * pb[2] + wb->m[1][0] * pb[0] + wb->t[1];
            y[0] = -__min(0.0f, __max(-1.0f, y[0] * 0.1f));
            y[1] = -__min(0.0f, __max(-1.0f, y[1] * 0.1f));
            s_quad[0].color.x = (m_waterColor1[0] - m_waterColor0[0]) * y[0] + m_waterColor0[0];
            s_quad[0].color.y = (m_waterColor1[1] - m_waterColor0[1]) * y[0] + m_waterColor0[1];
            s_quad[0].color.z = (m_waterColor1[2] - m_waterColor0[2]) * y[0] + m_waterColor0[2];
            s_quad[0].color.w = LerpF(m_waterAlpha0, m_waterAlpha1, y[0]);
            s_quad[2].color.x = (m_waterColor1[0] - m_waterColor0[0]) * y[1] + m_waterColor0[0];
            s_quad[2].color.y = (m_waterColor1[1] - m_waterColor0[1]) * y[1] + m_waterColor0[1];
            s_quad[2].color.z = (m_waterColor1[2] - m_waterColor0[2]) * y[1] + m_waterColor0[2];
            s_quad[2].color.w = LerpF(m_waterAlpha0, m_waterAlpha1, y[1]);
            s_quad[1].color = s_quad[0].color;
            s_quad[3].color = s_quad[2].color;
            cam->BeginDrawPrimitive(&s_overlay, 4, false);
            cam->DrawPrimitive(s_quadPoints, true);
            cam->EndDrawPrimitive();
        }
        else if (m_camera.worldObject == m_loader->World())
        {
            STAB_DO(if (m_sunHalo) m_sunHalo->Update(&m_camera)) STAB_ORIG(m_sunHalo->Update(&m_camera))   // SIM-223: a Sky without "Sun"
            STAB_DO(if (m_sunHalo) m_sunHalo->Render(&m_camera)) STAB_ORIG(m_sunHalo->Render(&m_camera))
        }
        if (!m_water.m_horizonCount || !g_bUnderwater)
            break;
        // second pass: the part of the screen above the water
        g_bUnderwater = false;
        clearFlags = 2;
        if (m_postEffect > 0.0f && m_900 && m_858.textures[0])
            cam->ReleaseRenderTarget();
        sObject::sFrame++;
    }
    sCamera::EnableDepthTest(false);
    if (m_848 > 0.0f)
    {
        // fade between two colours
        float f = 1.0f - m_848 / m_84c;
        f = f * f * f;
        ColorToQuat(m_850, s_quad[0].color, true);
        ColorToQuat(m_854, s_quad[1].color, true);
        s_quad[0].color.x = (s_quad[1].color.x - s_quad[0].color.x) * f + s_quad[0].color.x;
        s_quad[0].color.y = (s_quad[1].color.y - s_quad[0].color.y) * f + s_quad[0].color.y;
        s_quad[0].color.z = (s_quad[1].color.z - s_quad[0].color.z) * f + s_quad[0].color.z;
        s_quad[0].color.w = (s_quad[1].color.w - s_quad[0].color.w) * f + s_quad[0].color.w;
        s_quad[3].color = s_quad[0].color;
        s_quad[2].color = s_quad[0].color;
        s_quad[1].color = s_quad[0].color;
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
                (double)(m_92c->GetSeconds(10) * 6000.0f));
        cam->BeginDrawPrimitive(&s_statsBack, 4, false);
        cam->DrawBitmap(250.0f, (float)m_camera.viewportBottom - m_camera.viewportTop - 200.0f, 140.0f, 120.0f,
                        -1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f);
        cam->EndDrawPrimitive();
        cam->WriteText(250, m_camera.viewportBottom - m_camera.viewportTop - 210, -1, text, -1, -1);
    }
    if (m_postEffect > 0.0f && m_900 && m_858.textures[0])
    {
        *(float *)&m_camera._pad_0xe8[4] = 1.0f;
        cam->ReleaseRenderTarget();
        RenderPostEffect();
        m_900 = 0;
    }
    m_water.m_sea.m_heightScale = savedSea[0];
    m_water.m_sea.m_14 = savedSea[1];
    m_water.m_sea.m_18 = savedSea[2]; MOD_SCENE_END(&m_camera)
}

// Loads the object library (data/Library: every unit file type) and the animations
// (data/Animations/*.anm), then detaches the loaded objects, geometries and materials
// from the engine's global lists.
// FUNCTION: SH3 0x004d9c10
// (the goto keeps the extension loop top-tested like the original; a plain for/while is rotated)
void CGameSim::LoadObjectLibrary()
{
    m_loader->m_2254 = true;
    m_loader->m_2255 = true;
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
            long h = _findfirst(g_unitFileExt[i], &fd);
            if (h != -1)
            {
                do
                {
                    // The quiet logged load, through the helper the other loaders use (fableL19; it
                    // was written out here: `l->_unk_0x2238 = 1`, the two log lines around
                    // `l->Load`, `l->_unk_0x2238 = 0`; byte-identical).  The helper is defined
                    // behind this function, so the function waits for it, as LoadScene and
                    // LoadMuseumScene do (emission order: sh3.exe has it behind DrawMuseum).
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
        long h = _findfirst("*.anm", &fd);
        if (h != -1)
        {
            do
            {
                //
                // (the same helper for the animation files)
                //
                //
                //
                LoadLoggedQuiet(m_loader, fd.name);
            } while (_findnext(h, &fd) == 0);
            _findclose(h);
        }
    }
    m_loader->m_2254 = false;
    m_loader->CreateClones(sObject::globallist);
    m_b4 = child;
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
    if (m_b4)
        m_b4->ID[0] = 3;
    if (g_bLoadErrors)
        ReportLoadErrors("Library");
}

// Messages to the game world: 1 / 2 count objects / controllers for the statistics, 3 / 4 shift
// objects after a world-origin move (each object gets 0x4a342cbd with the old origin and the
// offset), 10 "is the camera under water", 11 current time compression factor (as a float),
// 12 compression above level 3, 13 particle density, 14 hide particles near the view, "merg"
// merge a scene file.
// FUNCTION: SH3 0x004d9eb0 (case 11: the original stores the float after popping edi: the call sits in a comma expression, fableB2)
int CGameSim::Message(int msg, unsigned int p1, unsigned int p2)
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
        obj->Message(0x4a342cbd, (unsigned int)m_loader->World()->local.t, (unsigned int)m_worldOffset);
        obj->SweepSubObjects(this, 4);
        if (!(obj->_unk_0xb1 & 4))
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
        ((sObject *)p1)->Message(0x4a342cbd, (unsigned int)m_loader->World()->local.t, (unsigned int)m_worldOffset);
        return 0;
    case 10:
        return g_bUnderwater;
    case 11:
        *(float *)&p1 = ((void)0, GetTimeCompr((E_TimeCompr)0x12));   // FITTED: the call as the right operand of a comma (what a release-build assert-style macro leaves): its result is a temp of its own, so the store is scheduled after `add esp' / `pop edi' as in sh3.exe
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
// FUNCTION: SH3 0x004d6dd0 (the ColorToQuat IAT load sits two stores later in sh3.exe: the first three sea fields are one VecCopy, fableB2; the default block matches through SetVector, pb33)
void CGameSim::SetupSky()
{
    m_lights = (sObject *)((sRefTarget *)sObject::globallist)->FindByName("Sky");
    if (m_lights)
    {
        CSkyController *ctl = new CSkyController((sRuntimeInstance **)&m_lights->_unk_0xa0, this);
        ctl->Assign(m_lights, 0, 0);
        for (m_sun = m_lights->child; m_sun; m_sun = m_sun->sibling)
            if (!strcmpi(m_sun->name, "Sun"))
                break;
        if (m_sun)
            m_sunHalo = new CSunHalo(m_sun, "data/misc/sunhalo.tga");
        SSkyEnvironment *env = (SSkyEnvironment *)m_lights->subObjects->FindByID(0, 0x2c913c15, 0);
        if (env)
        {
            CSeaWaves &sea = m_water.m_sea;
            VecCopy(&sea.m_heightScale, &env->waveHeight);   // the grid scale (x, height, z) as one vector: stores through the
                                                             // inline's pointer keep their order edges to the later stores,
                                                             // which holds the ColorToQuat load back behind the second one
            sea.m_20 = env->sea20;
            sea.m_24 = env->sea24;
            sea.m_normalScale = env->seaNormalScale;
            sea.m_2c = env->sea2c;
            sea.m_5c = env->sea5c;
            ColorToQuat(env->seaColor1, *(Quat *)&sea.m_30, true);
            ColorToQuat(env->seaColor2, *(Quat *)&sea.m_40, true);
            m_water.geometry->radius = __max(env->waveHeight, env->sea18) * (1.0f / sqrt(2.0f)) * 3.0f;
            sea.m_amplitude = env->seaAmplitude;
            sea.m_windSpeed = env->seaWindSpeed;
            sea.m_smallWaves = env->seaSmallWaves;
            sea.m_dispersion = env->seaDispersion;
            sea.m_choppiness = env->seaChoppiness;
            sea.m_windDir[0] = env->seaWindDirX;
            sea.m_windDir[2] = env->seaWindDirZ;
            sea.m_58 = env->sea58;
            sea.m_50 = env->sea50;
            sea.m_54 = env->sea54;
            sea.m_cutoff = (float)env->seaCutoff;
            sea.m_cutoffScale = env->seaCutoffScale;
            sea.m_60 = env->sea60;
            sea.m_64 = env->sea64;
            sea.m_68 = env->sea68;
            m_water.m_330 = env->water330;
            m_fogDistance = env->fogDistance;
            m_fogAbove.start = env->fog7a8 / m_fogDistance;
            m_fogAbove.end = env->fog7ac / m_fogDistance;
            m_fogAbove.color = env->fogColor;
            m_fogUnder.start = env->fog7b4 / m_fogDistance;
            m_fogUnder.end = env->fog7b8 / m_fogDistance;
            m_fogUnder.color = env->fogUnderColor;
            m_water.m_334 = env->water334;
            ColorToVector(env->color7c4, m_waterColor0, true);
            m_waterAlpha0 = env->fog7d0;
            ColorToVector(env->color7d4, m_waterColor1, true);
            m_waterAlpha1 = env->fog7e0;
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
    if (m_848 != 0.0f)
    {
        m_848 -= dt;
        if (m_848 < 0.0f)
            m_848 = 0.0f;
    }
    if (m_player && dt != 0.0f)
    {
        float sizeX = m_water.m_sea.m_heightScale * 3.0f;
        float sizeZ = m_water.m_sea.m_18 * 3.0f;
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
                r->Message(0x4a342cbd, 0, (unsigned int)m_worldOffset);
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
        m_7f0->Update(step);
        sObject *next;
        for (sObject *o = STAB_SEL(m_814 ? m_814->sibling : 0, m_814->sibling); o; o = next)   // SIM-228: no top node between Answer type 0 and LoadScene
        {
            next = o->sibling;
            o->Action(step);
        }
        if (m_818)
            CP_SCENE_COLMGR_ACTION(m_818, step);
        m_units->UpdateLogic(step);
        m_gameInfo->CheckDepthReports((CGameSimView *)this, step);
        GetTimeComprManager()->vf11();
        if (messenger)
            messenger->vf05();
        done += step;
        remaining = GetTimeCompr((E_TimeCompr)0x12) * dt - done;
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
    m_gameInfo->UpdateReports(&m_gameInfo->m_1fea58, (CGameSimView *)this, done);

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
CP_SCENE_ACTION_END(done) }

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
// sea's m_windSpeed field otherwise, compared with the object's floats at +0xb0 / +0xb4 (what
// these are is not known; the use of m_windSpeed here is as in the original).
// FUNCTION: SH3 0x004d7670
bool CGameSim::IsInRange(sObject *obj, bool career)
{
    if (!obj)
        return false;
    float range = career ? m_mission->m_fWeather2778 : m_water.m_sea.m_windSpeed;
    return CP_SCENE_ISINRANGE(range > ((float *)obj)[0xb0 / 4] || m_820 > ((float *)obj)[0xb4 / 4], obj, career, range, m_820, m_water.m_sea.m_windSpeed);
}


// Load a scene file with the Game.log banner; the loader flag _unk_0x2238 is set meanwhile (meaning not known).
// FUNCTION: SH3 0x004d76d0
void CSceneLoader::LoadFile(char *file)
{
    _unk_0x2238 = 1;
    WriteLog("\n****************** <%s> *******************\n", file);
    if (!Load(file))
        WriteLog("  Not Found.\n");
    _unk_0x2238 = 0;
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
    l->_unk_0x2238 = 1;
    WriteLog("\n****************** <%s> *******************\n", file);
    if (!l->Load(file))
        WriteLog("  Not Found.\n");
    l->_unk_0x2238 = 0;
}
// FUNCTION: SH3 0x004d7780
inline bool CSceneEngLoader::Load(char *file)   // FITTED: inline (emission order: a vftable-only virtual, compiled on demand behind ??_GCSceneLoader as in sh3.exe)
{
    CSceneLoader *l = m_loader;
    WriteLog("\n****************** <%s> *******************\n", file);
    bool ok = l->cAnswer::Load(file);
    if (!ok)
        WriteLog("  Not Found.\n");
    return ok;
}

// FUNCTION: SH3 0x004d77c0
inline void CSceneEngLoader::LoadQuiet(char *file)   // FITTED: inline (as Load)
{
    CSceneLoader *l = m_loader;
    l->_unk_0x2238 = 1;
    WriteLog("\n****************** <%s> *******************\n", file);
    if (!l->Load(file))
        WriteLog("  Not Found.\n");
    l->_unk_0x2238 = 0;
}
// Called for every chunk of a scene file (.sim/.dsd/.zon/.anm): keeps the library
// lists apart from the scene, reports duplicates and suspicious data.
// FUNCTION: SH3 0x004da190 (fableS3: case 2's conflict test apart from `loaded', case 1000's copy loop; fableS4, codegen-recipes item 181.6: the sector box through SetVector, the unlit flag a static and the chunk byte read at each use, no `geom' local, the allocation size in the function's id buffer, GlobalFind's argument from the member, the clone search with its own "not found" return, the key data read behind the type test)
int CSceneLoader::Answer(int type, int sub, int size)
{
    int ret = 0; static sObject *g_triangleObject; static bool g_bObjectUnlit; static bool g_bObjectFlag2;   // 0x56688c / 0x566890 / 0x566891: function statics (their own .bss sections behind DrawMuseum's statics, as in sh3.exe; fableL4: declarations only, the code is byte-identical to the file-scope form)
    unsigned int id[2];     // one id buffer for the whole function: the object and material cases copy the chunk's id into it, the controller case keeps the allocation size in id[0] (sh3.exe: [esp + 0x14] in all three, read back from memory; fableS4)
    if (g_loadProgress)
        g_loadProgress->Message(g_loadProgressMsg, size, 0);
    switch (type)
    {
    case 0:     // file begin / end
        switch (sub)
        {
        case 1:
        {
            if (m_2254)
            {
                _unk_0x2238 -= _unk_0x2238 > 0;
                sRuntimeInstance::SolveLateBindings(false);
                _unk_0x2234 = false;
                ret = 0;
            }
            else
                ret = cEngAnswer::Answer(0, 1, size);
            if (_unk_0x2238 == 0)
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
            if (_unk_0x2238 == 0)
            {
                // a new scene: forget the old one
                World()->RemoveChild(&m_sim->m_water, false, false);
                while (m_sim->m_camera._unk_0xa0)
                    delete (sVirtual *)m_sim->m_camera._unk_0xa0;
                while (m_sim->m_camera.controllers)
                    delete m_sim->m_camera.controllers;
                while (m_sim->m_models)
                    delete m_sim->m_models;
                m_sim->m_sun = 0;
                if (m_sim->m_player)
                    m_sim->m_player->DeleteMe();
                m_sim->m_player = 0;
                m_sim->m_lights = 0;
                m_sim->m_7fc = 0;
                m_sim->m_800 = 0;
                m_sim->m_804 = 0;
                m_sim->m_810 = 0;
                delete m_sim->m_sunHalo;
                m_sim->m_sunHalo = 0;
                m_sim->m_814 = 0;
            }
            ret = cEngAnswer::Answer(0, 0, size);
            if (_unk_0x2238 == 1 && World()->GetClassID() != 10)
            {
                // put the loaded world under an all-enclosing sector
                CSceneSector *sector = new CSceneSector((sObject *)_unk_0x223c, (sRuntimeInstance **)objectList);
                sector->ID[0] = 2;
                sector->ID[1] = 1;
                m_sim->RemoveChild(World(), false, true);
                SetVector(sector->bmin, -1e8f, -1000.0f, -1e8f);   // the vector setter: its stores keep their order edges
                SetVector(sector->bmax, 1e8f, 200.0f, 1e8f);       // (bmin[1] in front of the second constant, 0x4da4f7; fableS4)
                sector->AddVisibleSectorID(sector->ID, true);
                _unk_0x2240 = (int)sector;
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
        if (sub == 2 && m_2255)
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
        if (!obj || memcmp(obj->ID, id, 8))
        {
            ret = cEngAnswer::Answer(4, sub, size);
            obj = *objectList;
            if (STAB_SEL(obj && !memcmp(obj->ID, id, 8), !obj || !memcmp(obj->ID, id, 8)))   // SIM-216: a load that gave no object is logged below
            {
                if (g_bObjectUnlit && obj->geometry)
                    obj->geometry->_unk_0xa5 &= ~4;
                if (!g_bObjectFlag2 && obj->geometry && !obj->geometry->_unk_0xa0 && obj->geometry->numFaces > 6)
                    g_triangleObject = obj;
                goto obj_done;

            }
        }
        WriteLog("Object already loaded (or ID conflict): \"%s\".\n", STAB_SEL(obj && obj->FindBypID(id, 0) ? ((sRefTarget *)obj->FindBypID(id, 0))->name : "?", ((sRefTarget *)obj->FindBypID(id, 0))->name));   // SIM-216
        AddLoadError();
    obj_done:   g_bObjectUnlit = false;     // FITTED goto: one shared tail, the failure path jumps back (sh3.exe 0x4da71a)
        return ret;
    }
    case 8:     // end of the geometry of an object
        ret = cEngAnswer::Answer(8, sub, size);
        if (g_triangleObject && *(unsigned int *)g_triangleObject->name != 0x5f444853)     // "SHD_"
        {
            WriteLog("Object \"%s\" rendered as triangles.\n", g_triangleObject->name);
            AddLoadError();
            if (!g_triangleObject->geometry->_unk_0x9c)     // no `geom' local: the object in eax, its geometry in ecx (0x4da758; fableS4)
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
        bool conflict = loaded;     // fableS3: tested apart from `loaded' (sh3.exe lays the error arm out in place, 0x4da86b)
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
            unsigned int *data = (unsigned int *)Chunk();   // the class test reads this copy; the logs below re-read Chunk() (sh3.exe 0x4da95d..)
            char *cls = (char *)data + 0x11;
            if (sRuntimeClass::GetRuntimeClass(cls) && data[2] && data[3])
            {
                if (GlobalFind((unsigned int *)_unk_0x2010))     // the member itself: a tree temp (ecx by rotation; through Chunk() it is a colourer node in eax)
                {
                    WriteLog("Duplicate: Controller(class \"%s\", ID:%x-%x).\n", Chunk() + 0x11, ((unsigned int *)Chunk())[0], ((unsigned int *)Chunk())[1]);
                    AddLoadError();
                    return ret;
                }
                sRuntimeInstance *o;        // search first; "not found" returns on its own, the clone message runs into the common return (the four early exits jump to ITS epilogue, 0x4daa14)
                for (o = Clones(); o; o = (sRuntimeInstance *)o->next)
                    if (o->ID[0] == ((unsigned int *)Chunk())[2] && o->ID[1] == ((unsigned int *)Chunk())[3])
                        break;
                if (!o)
                {
                    WriteLog("Owner not found: Controller(class \"%s\", Owner ID:%x-%x).\n", Chunk() + 0x11, ((unsigned int *)Chunk())[2], ((unsigned int *)Chunk())[3]);
                    AddLoadError();
                    return ret;
                }
                WriteLog("Owner is a CLONE. Controller will not be loaded: Controller(class \"%s\", Owner ID:%x-%x).(WARNING)\n",
                         Chunk() + 0x11, ((unsigned int *)Chunk())[2], ((unsigned int *)Chunk())[3]);
            }
        }
        return ret;
    }
    case 6:     // animation keys
    {
        if (g_ctlType < 8)
        {
            char *data = Chunk();       // read behind the type test (`jae' in front of the load, 0x4daa2c; fableS4)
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
            // fableS3: a copy loop of its own (two walking pointers, sh3.exe 0x4dab10), not the strcpy intrinsic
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

// CSceneSector's constructor (declared in scene.h; FITTED __forceinline as before: sh3.exe inlines it in Answer, /Ob1 does not). Defined here, behind Answer.  Sc_L2: FITTED (fableL19; no code in any user: the argument is 0).  sh3.exe has the class's vftable 0x52dde8 inside Answer's literals (between "..must not have lights" and "Tu") and loads Answer's imports as one list with ??0sSectorAlignedBox at the place of the `new`: Answer was the first compiled user, no copy of the constructor stood in front of it.  The call cycle Answer -> constructor -> Sc_L2 -> Answer (the constructor the last of the three in the file) makes c2 compile Answer first with the constructor expanded; the copy and ??_GCSceneSector 0x4dab80 follow it as in sh3.exe.
inline void Sc_L2(CSceneLoader *p) { if (p) p->CSceneLoader::Answer(0, 0, 0); } __forceinline CSceneSector::CSceneSector(sObject *parent, sRuntimeInstance **list) : sSectorAlignedBox(parent, 0, list) { Sc_L2(0); }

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
#if 0   // binder name marker (as MineFields.cpp's; fableL18 / fableL19): 0x4d7fc0 is CSiblingSwitch's ??_G, the copy that stands between CreateFigure and LoadScene (CSceneNode's byte-identical one follows LoadScene)
_GCSiblingSwitch()
#endif
// (fableL18's late inline Sc_L1 stood here; fableL19's forms need none)
