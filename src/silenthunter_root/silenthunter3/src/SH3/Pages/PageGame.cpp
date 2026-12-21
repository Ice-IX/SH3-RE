// PageGame.cpp -- "Page game" (id 0x6b000000) and helpers (sh3.exe).
// The in-game page: it is the active page while the 3D world runs.  Showing it (ResetAlpha)
// loads the mission and enters the game; hiding it (Refresh) leaves the game again.  Each
// frame its Action steps the simulation, and its Draw renders the 3D scene under the
// station pages.  (Menu library convention: ResetAlpha shows a page, Refresh hides it.)
// TU name reconstructed; code 0x44bf30-0x44d55f, .rdata 0x52122c-0x5213cf.
// Pending: 0x44c860, 0x44ca50, dtor body 0x44cc20,
// 0x44ccc0, ResetAlpha 0x44ce80, Draw 0x44d470 and the IGamePause-like slots 32..35.
#include "PageGame.h"
#include "../../Stability/Stability.h"
#include "../../Stability/LoadTimeHooks.h"   // [Debug] LoadTimeLog: the load and its phases (LT_*)
bool StateDumpEnabled(); void StateDumpLoadBegin(int mode); void StateDumpLoadEnd(int mode);   // [Debug] StateDump (Stability/StateDump.h; declared here, on a line that was empty, so no line moves)
// FUNCTION: SH3 0x0044bf30
inline CMessageFinder::CMessageFinder(int msg, uintptr_t p1, uintptr_t p2)
{
    m_msg = msg;
    m_p1 = p1;
    m_p2 = p2;
    m_enabled = true;
}

// FUNCTION: SH3 0x0044bf60
intptr_t CMessageFinder::Message(int msg, uintptr_t p1, uintptr_t p2)
{
    intptr_t r = p1 ? ((sVirtual*)p1)->Message(m_msg, m_p1, m_p2) : 0;
    return m_enabled ? r : 0;
}

// FUNCTION: SH3 0x0044bfa0
CPageGame::CPageGame(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x6b000000)
{
    char file[0x100];
    char value[0x100];
    strcpy(file, ".\\game.ini");
    GetPrivateProfileStringA(NULL, NULL, "", value, 0x100, file);
    m_cmdPageMgr = 0;
    m_endCmdSent = false;
    m_waitingBarrier = false;
    m_barrierSetUp = false;
    m_connLostShown = false;
    m_reportFlags = 0;
    m_state = 0;
}

// FUNCTION: SH3 0x0044c060
void CPageGame::SaveScrollOrigin()
{
    MenuGroup::SaveScrollOrigin();
    m_state = 0;
}

// The same helper as camera/CameraBehavior/AxisRender.cpp's (stores z, x, y).
// FUNCTION: SH3 0x0044c080
void TransformPoint(float* out, Transform3D* tr, float* v)
{
    float x = tr->m[0][0] * v[0] + tr->m[0][1] * v[1] + tr->m[0][2] * v[2] + tr->t[0];
    float y = tr->m[1][0] * v[0] + tr->m[1][1] * v[1] + tr->m[1][2] * v[2] + tr->t[1];
    float z = tr->m[2][0] * v[0] + tr->m[2][1] * v[1] + tr->m[2][2] * v[2] + tr->t[2];
    out[2] = z; out[0] = x; out[1] = y;
}

// The sweep visitor SweepObjects passes to HierarchySweep: for each object it calls the user's
// finder on the object itself (flag 2) and on the members of three of its sub-lists (flags 4,
// 8, 0x10: the lists at +0x20, +0x24, +0xa0); the first non-zero answer ends the sweep.
// FUNCTION: SH3 0x0044c0e0
intptr_t CChildSweeper::Message(int msg, uintptr_t p1, uintptr_t p2)
{
    sObject* obj = (sObject*)p1;
    intptr_t r;
    if ((m_flags & 2) && (r = m_finder->Message(m_msg, p1, p2)) != 0)
        return r;
    if ((m_flags & 4) && (r = (intptr_t)((sAutoList*)obj->subObjects)->Sweep(m_finder, m_msg)) != 0)
        return r;
    if ((m_flags & 8) && (r = (intptr_t)((sAutoList*)obj->controllers)->Sweep(m_finder, m_msg)) != 0)
        return r;
    if ((m_flags & 0x10) && (r = (intptr_t)((sAutoList*)obj->renderControllers)->Sweep(m_finder, m_msg)) != 0)
        return r;
    return 0;
}

// The session's "0xab0550ba" value (of `obj`, or of the multiplayer session's object).
// FUNCTION: SH3 0x0044c160
intptr_t GetMultiplayerValue(sVirtual* obj)
{
    if (!obj) {
        IMultiplayerSession* session = GetMultiplayerMaster();
        if (!session)
            return 0;
        obj = session->GetLocal();
        if (!obj)
            return 0;
    }
    return obj->Message(0xab0550ba, 0, 0);
}

// CMessageFinder's and CChildSweeper's scalar deleting destructors are identical (ICF):
// FUNCTION: SH3 0x0044c1c0 CMessageFinder::`scalar deleting destructor'

// ---- the in-game overlays (Menu/Gui/Dials.cpp, Menu/UnitPicker.cpp, Menu/NavMap.cpp)
#include "../../Menu/Gui/GuiDials.h"   // CGuiDials (Menu/Gui/Dials.cpp): ctor 0x4a28b0, dtor 0x4a2960, Action 0x4a1c40
#include "../../Menu/UnitPicker.h"     // CUnitList (ctor 0x4a29c0, dtor 0x4a29f0), CUnitPicker (ctor 0x4a2c30, dtor 0x4a2c50)
extern CGuiDials* g_pGuiDials;          // 0x5543dc
extern CUnitList* g_pUnitList;          // 0x5543e0
extern CUnitPicker* g_pUnitPicker;      // 0x5543e4
void DestroyMapViews(); inline void PG_Req() { delete g_pGuiDials; delete g_pUnitList; delete g_pUnitPicker; }   // 0x4a8380.  PG_Req: a never-called inline (no code) that requests the deleting destructors of the three overlays here.
void PauseSounds();                     // 0x402930 (Game.cpp)
MenuPage* ShowGamePage(unsigned id, bool show, float delay);    // 0x404400 (Game.cpp)
#include "../../sh3commands/InOutCmd/MenuCmd.h"   // MenuCmd::ClosePage 0x50fc10; CPageGame::m_cmdPageMgr
#include "../../Multiplayer/Client.h"   // IClientPlayers, IClientConnection, IClientBarriers (the local client's answers)

// Leaving the game: releases every network ID, closes the in-game pages and overlays.
// FUNCTION: SH3 0x0044c1e0
void CPageGame::Refresh()
{
    PauseSounds();
    MsgNet::IIDManager* mgr = MsgNet::GetDefaultIDManager();
    MsgNet::SIDNet id;
    for (id.machine = 0; id.machine < mgr->GetNumWorlds(); id.machine++) {
        for (id.id = mgr->GetNextID(0xffff, id.machine); !id.IsNil(); id.id = mgr->GetNextID(id.id, id.machine)) {
            MsgNet::IBaseObject* obj = mgr->FindObject(id);
            if (obj) {
                MsgNet::SIDNet& oid = obj->GetID();
                if (oid == id) {
                    mgr->ReleaseID(oid);
                    oid.SetNil();
                }
            }
        }
    }
    if (STAB_SEL(GetMultiplayerMaster() && GetMultiplayerMaster()->GetMode() == 1, GetMultiplayerMaster()->GetMode() == 1))   // SH3A-15: no Multiplayer.Master (act not loaded): as single player
        GetGameplaySettings()->LoadCurrentSettings();
    if (g_MenuEventSink)
        g_MenuEventSink->Message(1000, 0, 1);
    ((MenuCmd*)m_cmdPageMgr)->ClosePage();
    ShowGamePage(0x23000000, false, 0);
    ShowGamePage(0x22000000, false, 0);
    ShowGamePage(0x3f000000, false, 0);
    ShowGamePage(0x53000000, false, 0);
    ShowGamePage(0x5f000000, false, 0);
    g_MenuInput.ShowSystemCursor(false);
    MenuPage::Refresh();
    GetTimeComprManager()->Release();
    delete g_pGuiDials;
    g_pGuiDials = NULL;
    delete g_pUnitList;
    g_pUnitList = NULL;
    delete g_pUnitPicker;
    g_pUnitPicker = NULL;
    DestroyMapViews();
    GetNetState()->Command(0, 0);
    Show(false, 0, true);
    m_state = 0;
    m_barrierSetUp = false;
}

// ---- views used by Action (sh3.exe 0x44c460)
#include "PageMessage.h"                // CPageMessage::ShowOK 0x43dd20
#include "../../Mission/MisContacts.h"     // CContactsManager, g_pContactsMgr
#include "../../Mission/SubTargeting.h"   // CSubTargeting::Update 0x4b4fc0, g_pSubWeapon
extern bool g_bSceneDirty;                      // 0x566644 (game/scene.cpp): one update while the time is stopped
bool IsTimeStopped();                           // 0x4028d0 (Game.cpp)
void StopTime(bool stop, bool force);           // 0x403f90 (Game.cpp)

// Per frame while shown: the multiplayer connection check (a lost session stops the time and tells the
// player once), the start barrier, the report flags, and the in-game updates of the simulation and the
// contacts while the time runs.
// Time: the simulation gets the real frame time dt; the targeting and the gauges get dt * the time
// compression.  When the patrol state (CGameInfo::m_reportState) reaches 0x4d or more the game ends:
// command 0x1b in single player, 0x1c (once) in a multiplayer game.
// FUNCTION: SH3 0x0044c460
void CPageGame::Action(float dt)
{
    MenuPage::Action(dt);
    if (m_state != 1)
        return;
    GetTimeComprManager()->EndFrame();
    IMultiplayerSession* session = GetMultiplayerMaster();
    sRuntimeInstance* local = session ? session->GetLocal() : NULL;
    IClientConnection* conn = !local ? NULL : (IClientConnection*)local->Message(0xab0440ba, 0, 0);
    if (STAB_SEL(session && GetMultiplayerMaster()->GetMode() == 1, GetMultiplayerMaster()->GetMode() == 1)) {   // SH3A-15: no Multiplayer.Master (act not loaded): as single player
        if (conn && conn->IsJoined())
            m_connLostShown = false;
        else {
            StopTime(true, true);
            if (!m_connLostShown) {
                m_connLostShown = true;
                g_pExitPrompt_r3->ShowOK("", g_MenuStrings.GetString(0xc16));
                SH3Commands::PostCommand(0x1c, 0, 0, 0);
            }
        }
    }
    if (!m_barrierSetUp) {
        m_barrierSetUp = true;
        if (g_pGame->m_multiplayer) {
            IMultiplayerSession* s = GetMultiplayerMaster();
            sRuntimeInstance* l = s ? s->GetLocal() : NULL;
            IClientBarriers* barriers = !l ? NULL : (IClientBarriers*)l->Message(0xbac27c49, 0, 0);
            if (barriers) {
                barriers->SetBarrier(2);
                m_waitingBarrier = true;
            }
        }
    }
    if (m_waitingBarrier) {
        IMultiplayerSession* s = GetMultiplayerMaster();
        sRuntimeInstance* l = s ? s->GetLocal() : NULL;
        IClientBarriers* barriers = !l ? NULL : (IClientBarriers*)l->Message(0xbac27c49, 0, 0);
        if (!barriers) {
            m_waitingBarrier = false;
            return;
        }
        if (barriers->IsBarrierSet(2)) {
            sRefTarget* mp = (sRefTarget*)g_pGame->m_multiplayer;
            if (mp)
                mp->Action(0);
            Sleep(5);
            return;
        }
        m_waitingBarrier = false;
    }
    if (!m_reportFlags) {
        sRefTarget* flags = GetLibrary(0x2ab52f64)->Get(0x226e57a4);
        if (flags)
            flags = (sRefTarget*)flags->Message(0x7dbc4114, 0, 0);
        m_reportFlags = (intptr_t)flags;
    }
    MsgNet::IMessenger* messenger = MsgNet::GetDefaultMessenger();
    if (messenger)
        messenger->Update();
    char* report = (char*)m_reportFlags;
    if (report && !report[0] && report[1])
        SH3Commands::PostCommand(0xc, 0, 0, 0);
    if (g_bSceneDirty)
        g_pGame->SetupAllSlots();
    if (!IsTimeStopped()) {
        g_pContactsMgr->ClearNewContacts();
        g_pGame->m_sim->Action(dt);
        float t = GetTimeCompr((E_TimeCompr)0x12) * dt;
        g_pSubWeapon->Update(t);
        g_pGuiDials->Action(t);
        g_pContactsMgr->UpdateClosest();
    } else if (g_bSceneDirty)
        g_pGame->m_sim->Action(0.001f);
    if (g_pGame->m_sim->m_gameInfo->m_reportState >= 0x4d) {
        if (STAB_SEL(!session || GetMultiplayerMaster()->GetMode() == 0, GetMultiplayerMaster()->GetMode() == 0))   // SH3A-15: no Multiplayer.Master (act not loaded): as single player
            SH3Commands::PostCommand(0x1b, 0, 0, 0);
        else if (m_endCmdSent)
            return;             // (sh3.exe: this path skips the messenger call below)
        else {
            m_endCmdSent = true;
            SH3Commands::PostCommand(0x1c, 0, 0, 0);
        }
    }
    if (messenger)
        messenger->Update();
}

// ---- views for the player-name labels (Mission / the multiplayer plugin)
class CUnit;
#include "../../Mission/MisUnitsConfig.h"

#include "../../Sim/Amun.h"           // CSimController's lists (SSimAutoList), CSimAmmo::m_Link: the shooter

// Draws a player's name above a unit (data: the unit's CUnit, state 1 or 2).
// FUNCTION: SH3 0x0044c860
void DrawPlayerName(sCamera* cam, sController* obj, CUnit* data, unsigned int color, float height)
{
    IMultiplayerSession* session = GetMultiplayerMaster();
    sRuntimeInstance* local = session ? session->GetLocal() : NULL;
    IClientPlayers* names = !local ? NULL : (IClientPlayers*)local->Message(0xab0550ba, 0, 0);
    sObject* geom = (sObject*)obj->target;
    if (geom && names) {
        float scr[2];
        float* box = geom->geometry->bboxMin;   // {min, max}: bboxMax follows
        float p[3];
        p[0] = (box[3] + box[0]) * 0.5f;
        p[1] = box[4];
        p[2] = (box[5] + box[2]) * 0.5f;
        TransformPoint(p, &geom->world, p);
        p[1] += height;
        VectorInverseTransform(p, cam->world, p);
        FastNormalize(p, p);
        p[0] *= 10.0f;
        p[1] *= 10.0f;
        p[2] *= 10.0f;
        if (cam->ProjectToViewport(scr, p)) {
            int slot = ((CMisUnitsConfig*)g_pGame->m_sim->m_units)->GetPlayerSlot(data);
            SPlayerId* player = names->FindPlayerBySlot(slot);
            if (player) {
                CFont* font = g_pMenuFonts->GetFont(5);
                if (font) {
                    font->Render(cam, scr[0] - 250.0f, scr[1] + 30.0f, 500.0f, 60.0f, player->m_Name, 5, color,
                                   1.0f, 1.0f, 0, 0, 0, 0);
                    return;
                }
                cam->WriteText((int)scr[0], (int)scr[1], 0, player->m_Name, color, -1);
            }
        }
    }
}

// The players' names (and their torpedoes') in a multiplayer game.
// FUNCTION: SH3 0x0044ca50
void CPageGame::DrawPlayerNames(sCamera* cam)
{
    if (STAB_SEL(GetMultiplayerMaster() && GetMultiplayerMaster()->GetMode() == 1, GetMultiplayerMaster()->GetMode() == 1)) {   // SH3A-15: no Multiplayer.Master (act not loaded): as single player
        CGameSim* sim = g_pGame->m_sim;
        if (cam->worldObject == sim->m_loader->World() && sim->m_player) {
            CSimController* ctl = (CSimController*)utl::FindCtl(sim->m_player, SIMCONTROLLER_CLASSID, false);
            if (g_pGame->m_net.m_showNamesOnTorpedos) {
                for (SSimAutoList* n = (SSimAutoList*)ctl->Get44984(); n; n = (SSimAutoList*)n->next) {
                    sController* obj = n->m_pCtl;
                    sRefTarget* owner = ((CSimAmmo*)obj)->m_Link.m_pTarget;
                    CUnit** info;
                    if (owner && (info = (CUnit**)owner->Message(0x9b191bf3, 0x4b911073, 0)) != NULL && *info &&
                        ((*info)->m_nCommander == 1 || (*info)->m_nCommander == 2))
                        DrawPlayerName(cam, obj, *info, 0xff0000ff, 0.05f);
                }
            }
            if (g_pGame->m_net.m_showPlayersNames) {
                for (SSimAutoList* n = (SSimAutoList*)ctl->Get44980(); n; n = (SSimAutoList*)n->next) {
                    sController* obj = n->m_pCtl;
                    CUnit** info = (CUnit**)obj->Message(0x9b191bf3, 0x4b911073, 0);
                    if (info && *info && ((*info)->m_nCommander == 1 || (*info)->m_nCommander == 2))
                        DrawPlayerName(cam, obj, *info, 0xffff77ff, 0.2f);
                }
            }
        }
    }
}

// FUNCTION: SH3 0x0044cbc0
sObject* SweepObjects(sObject* root, sVirtual* finder, unsigned int msg, unsigned int flags)
{
    CChildSweeper sweeper(finder, msg, flags);
    return root->HierarchySweep(&sweeper, 0, flags & 1);
}

// FUNCTION: SH3 0x0044cc20
CPageGame::~CPageGame()
{
    delete g_pGuiDials;
    g_pGuiDials = NULL;
    delete g_pUnitList;
    g_pUnitList = NULL;
    delete g_pUnitPicker;
    g_pUnitPicker = NULL;
    DestroyMapViews();
}

// ---- LoadGame / ResetAlpha (copies of other TUs' declarations: Menu/PageLoading.cpp,
// Game.cpp, gameinfo.cpp, CareerUtils.cpp, Menu/NavMap.cpp)
#include "../../Menu/PageLoading.h"    // CLoadingPage ("Page loading")
// CGameSim::LoadScene 0x4d7fe0 and CGameInfo::RegisterIDs 0x4e43e0 are declared in ../GameShared.h.
#include "../../game/Terrain.h"     // CTerrain::m_maps
int CreateMapViews(char* cfg, CTerrainMaps* maps);     // 0x4a8e40
extern char g_LastMission[];            // 0x5fce08
extern int g_gameMode;                  // 0x5fd914
extern CGameSim* g_pMonitorSim;         // 0x5fefc0 (game/GameInfoSensor.cpp; alias-decisions.md)
void ResetCampaignState();              // 0x4445d0
void StopTime(bool stop, bool force);   // 0x403f90
#include "../../sh3commands/SH3Commands.h"   // CGame::m_panel
#include "../../ModApi/ModHooks.h"   // the mod API events (MOD_API_STEP1_WORKPLAN.md WP2): empty macros unless SH3MOD_ENABLED

inline MsgNet::IIDManager* IDManager() { return MsgNet::GetDefaultIDManager(); }
inline IClientPlayers* GetPlayerNames()
{
    IMultiplayerSession* session = GetMultiplayerMaster();
    sRuntimeInstance* local = session ? session->GetLocal() : NULL;
    if (!local)
        return NULL;
    return (IClientPlayers*)local->Message(0xab0550ba, 0, 0);
}
inline IClientBarriers* GetBarrier()
{
    IMultiplayerSession* session = GetMultiplayerMaster();
    if (!session)
        return NULL;
    sRuntimeInstance* local = session->GetLocal();
    if (!local)
        return NULL;
    return (IClientBarriers*)local->Message(0xbac27c49, 0, 0);
}

// Loads the mission scene behind the loading page (multiplayer: tags the player units).
// FUNCTION: SH3 0x0044ccc0
void CPageGame::LoadGame()
{
    g_pMonitorSim = g_pGame->m_sim;
    CLoadingPage* loading = new CLoadingPage(g_pGame, "Page loading");
    if (loading)
        loading->Start(g_LastMission);
    LT_PHASE("CGameSim::LoadScene");
    g_pGame->m_sim->LoadScene();
    LT_PHASE_END();
    LT_PHASE("torpedo room, sound, the first simulation step");
    if (g_gameMode != 4 && g_gameMode != 5 && g_gameMode != 6 && g_gameMode != 7)
        g_pGame->InitTorpedoRoom();
    if (g_pGame->m_sound)
        g_pGame->m_sound->Action(0);
    g_pGame->m_sim->Action(0);
    LT_PHASE_END();
    if (g_gameMode != 4 && g_gameMode != 5 && g_gameMode != 6 && g_gameMode != 7) {
        ResetCampaignState();
        g_pGame->InitShellGuns();
    }
    if (g_pGame->m_sim->m_player && STAB_SEL(GetMultiplayerMaster() && GetMultiplayerMaster()->GetMode() == 1, GetMultiplayerMaster()->GetMode() == 1)) {   // SH3A-15: no Multiplayer.Master (act not loaded): as single player
        CMessageFinder finder(0x13403e63, (unsigned char)g_pGame->m_net.m_options[4], 0);
        SweepObjects(g_pGame->m_sim->m_player, &finder, 0, 0x1d);
    }
    if (loading) {
        loading->Finish();
        delete loading;
    }
}

// Starts the game: network roles, the scene, the overlays and the first pages.
// Order: session role (mode 0 single player, 1 multiplayer game: the mission is "themap.map"
// of the data path, 2 replay (set by the replay page), 3: not established), time compression reset, network IDs,
// LoadGame, the dials / unit list / unit picker overlays, CGame::EnterGame, the first pages
// (event camera 0x23, help 0x22, layout 0x3f; in multiplayer also net sync 0x53, in mode 2 only
// the replay GUI 0x5f), the map views of data/menu/cfg/Maps.cfg, and in multiplayer the
// start barrier (every player waits until all have loaded).
// FUNCTION: SH3 0x0044ce80
void CPageGame::ResetAlpha()
{
    LT_LOAD_BEGIN(0, GetMultiplayerMaster() ? GetMultiplayerMaster()->GetMode() : -1);   // [Debug] LoadTimeLog
    if (StateDumpEnabled()) StateDumpLoadBegin(GetMultiplayerMaster()->GetMode()); if (g_MenuEventSink)
        g_MenuEventSink->Message(1000, 0, 0);
    switch (STAB_SEL(GetMultiplayerMaster() ? GetMultiplayerMaster()->GetMode() : 0, GetMultiplayerMaster()->GetMode())) {   // SH3A-15: no Multiplayer.Master (act not loaded): as single player (mode 0)
    case 0: {
        char* state = (char*)&g_pGame->m_sim->m_units->m_net;
        STAB_DO(if (GetMultiplayerMaster()) GetMultiplayerMaster()->GetState()->Command(0x12d, state)) STAB_ORIG(GetMultiplayerMaster()->GetState()->Command(0x12d, state))   // SH3A-15: no Multiplayer.Master (act not loaded): as single player
        IDManager()->SetCrtWorld(0);
        break;
    }
    case 1:
        sprintf(g_LastMission, "%s/%s", GetDataPath(), "themap.map");
        if (GetPlayerNames()) {
            IClientPlayers* names = GetPlayerNames();
            IDManager()->SetCrtWorld(names->GetMasterSlot());
        }
        break;
    case 3:
        GetMultiplayerMaster()->GetState()->Command(0xca, 0);
        break;
    }
    IMultiplayerSession* session = GetMultiplayerMaster();
    if (session && session->GetMode() == 1)
        session->_v13();
    m_endCmdSent = false;
    m_connLostShown = false;
    StopTime(false, false);
    GetTimeComprManager()->Init();
    g_pGame->m_sim->m_gameInfo->RegisterIDs();
    IDManager()->Trace(">>>>> Call LoadGame", 0xff);
    LT_PHASE("CPageGame::LoadGame");
    LoadGame();
    LT_PHASE_END();
    IDManager()->Trace(">>>>> After LoadGame", 0xff);
    LT_PHASE("overlays, CGame::EnterGame, the first pages");
    new CGuiDials(g_pGame->m_sim);
    new CUnitList;
    new CUnitPicker;
    MenuPage::ResetAlpha();
    g_pGame->EnterGame();
    IDManager()->Trace(">>>>> After StartGame", 0xff);
    if (session) {
        switch (session->GetMode()) {
        case 2:
            ShowGamePage(0x5f000000, true, 0);
            break;
        case 1:
            ShowGamePage(0x53000000, true, 0);
        default:
            ShowGamePage(0x23000000, true, 0);
            ShowGamePage(0x22000000, true, 0);
            ShowGamePage(0x3f000000, true, 0);
            break;
        }
    }
    IDManager()->Trace(">>>>> After ActivatePage", 0xff);
    LT_PHASE_END();
    LT_PHASE("map views (Maps.cfg)");
    CreateMapViews("data/menu/cfg/Maps.cfg", g_pGame->m_sim->m_terrain->m_maps);
    LT_PHASE_END();
    IDManager()->Trace(">>>>> After LoadTerrainMaps", 0xff);
    if (session && session->GetMode() == 1)
        session->_v14();
    if (g_pGame && g_pGame->m_multiplayer) {
        sRuntimeInstance* mp = g_pGame->m_multiplayer;
        IClientBarriers* barrier = GetBarrier();
        if (barrier) {
            barrier->SetBarrier(1);
            // SH3B-42 / MP-106: the wait for the other players' loads.  Its limit is the client's (Multiplayer
            // Client.cpp IsBarrierSet: past it the client leaves as on a lost connection, and Wait turns false);
            // here the loop also looks at the window's message queue (PM_NOREMOVE: no posted message is taken;
            // messages SENT to the window by other threads are delivered inside the call, as by every PeekMessage), so that Windows does not mark the game "not responding" while it waits.
            while ((barrier = GetBarrier()) != NULL && barrier->IsBarrierSet(1)) {
                ((sRefTarget*)mp)->Action(0);
                STAB_DO(MSG m; PeekMessageA(&m, NULL, 0, 0, PM_NOREMOVE))
            }
        }
    } else
        IDManager()->Trace(">>>>> After Barrier 1", 0xff);
    session = GetMultiplayerMaster();
    if (STAB_SEL(session && session->GetMode() == 3, session->GetMode() == 3)) {   // SH3A-15: no Multiplayer.Master (act not loaded): as single player
        ((CMisUnitsConfig*)g_pGame->m_sim->m_units)->ClearLastAttackers();    // AI-03: no record of an earlier load
        LT_PHASE("in-mission save: message log replay (.sav) and .isf (Multiplayer command 0xcb)");
        session->GetState()->Command(0xcb, 0);
        LT_PHASE_END();
        // AI-03 (FixSaveLastAttacker): the ships' last attackers that the save's .isf carried go back into
        // their collision controllers, before any commander can run its damage check (no frame has run; the
        // release below books nothing, OnUnitDestroyed returns at the kill bit).
        ((CMisUnitsConfig*)g_pGame->m_sim->m_units)->RestoreLastAttackers();
        // AI-02 (FixSunkShipsReturn): the save is loaded (replay, .isf, every object master again, AI-01's
        // commander restart done).  The commanders of the ships booked as sunk leave now; nothing happens
        // with the switch off, or when the load failed before ConfigObject(0) (the mission is then not the server).
        ((CMisUnitsConfig*)g_pGame->m_sim->m_units)->ReleaseSunkCommanders();
    }
    if (StateDumpEnabled()) StateDumpLoadEnd(session->GetMode()); SH3MOD_EV_MISSION(SH3EV_MISSION_START, g_gameMode, session && session->GetMode() == 1) SH3Commands::PostCommand(g_pGame->m_sim->m_controlRoom ? 12 : 9, 0, 0, 0);
    m_cmdPageMgr = g_pGame->m_panel ? (intptr_t)g_pGame->m_panel->FindCmdHandler(0x736dc21a) : 0;
    Show(true, 0, true);
    LT_LOAD_READY();                // [Debug] LoadTimeLog: the load ends at the next frame
}

// Renders the 3D world (and the multiplayer name labels) unless the current command page is
// one that covers the whole screen: navigation map, attack map, captain's log, mission orders,
// radio messages, barracks.  The menus are drawn on top.
// FUNCTION: SH3 0x0044d470
void CPageGame::Draw(void* cam)
{
    if (m_state == 1 && !m_waitingBarrier) {
        MenuItem* page = (MenuItem*)m_cmdPageMgr;
        if (page && (page = ((MenuCmd*)page)->m_page) != NULL) {
            switch (page->ID[0]) {
            case 0x31000000:
            case 0x32000000:
            case 0x35000000:
            case 0x36000000:
            case 0x37000000:
            case 0x67000000:
                break;
            default:
                g_pGame->m_cameraManager->Query(0xce48e02a, 1, 0);
                g_pGame->m_sim->DrawMuseum();
                DrawPlayerNames((sCamera*)cam);
                g_pGame->m_cameraManager->Query(0xce48e02a, 0, 0);
                break;
            }
        }
        ((sCamera*)cam)->SetActive();
        MenuGroup::Draw(cam);
    }
}

// FUNCTION: SH3 0x0044d540 CPageGame::`scalar deleting destructor'
