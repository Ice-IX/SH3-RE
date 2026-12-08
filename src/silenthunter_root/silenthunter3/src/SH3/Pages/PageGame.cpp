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
bool StateDumpEnabled(); void StateDumpLoadBegin(int mode); void StateDumpLoadEnd(int mode);   // [Debug] StateDump (Stability/StateDump.h; declared here, on a line that was empty, so no line moves)
// FUNCTION: SH3 0x0044bf30
inline CMessageFinder::CMessageFinder(int msg, unsigned int p1, unsigned int p2)
{
    m_msg = msg;
    m_p1 = p1;
    m_p2 = p2;
    m_enabled = true;
}

// FUNCTION: SH3 0x0044bf60
int CMessageFinder::Message(int msg, unsigned int p1, unsigned int p2)
{
    int r = p1 ? ((sVirtual*)p1)->Message(m_msg, m_p1, m_p2) : 0;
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
    m_108 = 0;
    m_10c = false;
    m_10d = false;
    m_10e = false;
    m_10f = false;
    m_110 = 0;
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
int CChildSweeper::Message(int msg, unsigned int p1, unsigned int p2)
{
    sObject* obj = (sObject*)p1;
    int r;
    if ((m_flags & 2) && (r = m_finder->Message(m_msg, p1, p2)) != 0)
        return r;
    if ((m_flags & 4) && (r = (int)(*(sAutoList**)((char*)obj + 0x20))->Sweep(m_finder, m_msg)) != 0)
        return r;
    if ((m_flags & 8) && (r = (int)(*(sAutoList**)((char*)obj + 0x24))->Sweep(m_finder, m_msg)) != 0)
        return r;
    if ((m_flags & 0x10) && (r = (int)(*(sAutoList**)((char*)obj + 0xa0))->Sweep(m_finder, m_msg)) != 0)
        return r;
    return 0;
}

// The session's "0xab0550ba" value (of `obj`, or of the multiplayer session's object).
// FUNCTION: SH3 0x0044c160
int GetMultiplayerValue(sVirtual* obj)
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
struct CGuiDials { CGuiDials(sObject* root); ~CGuiDials(); void Action(float dt); char _pad[0x148]; };     // ctor 0x4a28b0, dtor 0x4a2960, Action 0x4a1c40
class CUnitList { public: CUnitList(); ~CUnitList(); char _pad[0x1c]; };          // ctor 0x4a29c0, dtor 0x4a29f0
class CUnitPicker { public: CUnitPicker(); ~CUnitPicker(); char _pad[0xc]; };     // ctor 0x4a2c30, dtor 0x4a2c50
extern CGuiDials* g_pGuiDials;          // 0x5543dc
extern CUnitList* g_pUnitList;          // 0x5543e0
extern CUnitPicker* g_pUnitPicker;      // 0x5543e4
void DestroyMapViews(); inline void PG_Req() { delete g_pGuiDials; delete g_pUnitList; delete g_pUnitPicker; }   // 0x4a8380.  PG_Req: FITTED (emission and import order, fableL18): a never-called inline that requests the deleting destructors of the three overlays here.  sh3.exe has Refresh 0x44c1e0 in front of Action 0x44c460 and loads its LoadCurrentSettings in front of GetLibrary of Action; in a plain compile the first function that deletes the overlays (Refresh) waits one walk for the ??_G it expands and comes out last, so the original had them requested earlier (presumably by an inline of the headers of the overlays)
void PauseSounds();                     // 0x402930 (Game.cpp)
MenuPage* ShowGamePage(unsigned id, bool show, float delay);    // 0x404400 (Game.cpp)
class MenuCmd { public: void ClosePage(); };    // 0x50fc10 (sh3commands MenuCmd.h); CPageGame::m_108
// The default ID manager with the slot types this page needs (IMessageNet.h's client view
// declares int placeholders for slots 3 and 11).
struct IIDManagerG {
    virtual void ReleaseID(MsgNet::SIDNet id);                                  // 0
    virtual void _v01(); virtual void _v02();
    virtual unsigned int GetNumWorlds();                                        // 3
    virtual void _v04();
    virtual void SetLocalWorld(int world);                                      // 5 (+0x14)
    virtual void _v06(); virtual void _v07();
    virtual void _v08(); virtual void _v09(); virtual void _v10();
    virtual unsigned short GetNextID(unsigned short id, unsigned char world);   // 11
    virtual void _v12();
    virtual void Trace(const char* text, int level);                            // 13 (+0x34)
    virtual void _v14(); virtual void _v15();
    virtual void _v16(); virtual void _v17(); virtual void _v18(); virtual void _v19();
    virtual void _v20();
    virtual MsgNet::IBaseObject* FindObject(MsgNet::SIDNet id);                 // 21
};

// Leaving the game: releases every network ID, closes the in-game pages and overlays.
// FUNCTION: SH3 0x0044c1e0 (SIDNet::operator== through [__imp_] at the call: IMessageNet.h MSGNET_INLINE_SIDNET_EQ, set in SH3/build.json)
void CPageGame::Refresh()
{
    PauseSounds();
    IIDManagerG* mgr = (IIDManagerG*)MsgNet::GetDefaultIDManager();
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
    ((MenuCmd*)m_108)->ClosePage();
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
    m_10e = false;
}

// ---- views used by Action (written 2026-11-10 seventh sweep from sh3.exe 0x44c460)
class CPageMessage { public: void ShowOK(char* title, char* text); };      // 0x43dd20 (PageMessage.h)
struct CContactsManager {                       // Mission/MisContacts.h (struct key as there)
    void ClearNewContacts();                    // 0x4b2910
    void UpdateClosest();                       // 0x4b2f80
};
extern CContactsManager* g_pContactsMgr;        // 0x5546a0
struct CSubTargeting { void Update(float dt); };            // 0x4b4fc0 (MisTargeting.cpp; struct key as there)
extern CSubTargeting* g_pSubWeapon;             // 0x5546c4
extern bool g_bSceneDirty;                      // 0x566644 (game/scene.cpp): one update while the time is stopped
bool IsTimeStopped();                           // 0x4028d0 (Game.cpp)
void StopTime(bool stop, bool force);           // 0x403f90 (Game.cpp)
struct IConnectionG {                           // the local client's 0xab0440ba answer (Multiplayer IClientConnection)
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03(); virtual void _v04();
    virtual bool IsJoined();                    // slot 5 (+0x14)
};
struct IBarriersG {                             // the local client's 0xbac27c49 answer (Multiplayer IClientBarriers)
    virtual void _v00();
    virtual short Set(int id);                  // slot 1 (+0x04)
    virtual bool IsSet(int id);                 // slot 2 (+0x08)
};

// Per frame while shown: the multiplayer connection check (a lost session stops the time and tells the
// player once), the start barrier, the report flags, and the in-game updates of the simulation and the
// contacts while the time runs.
// Time: the simulation gets the real frame time dt; the targeting and the gauges get dt * the time
// compression.  When the patrol state (CGameInfo::m_1fea58) reaches 0x4d or more the game ends:
// command 0x1b in single player, 0x1c (once) in a multiplayer game.
// FUNCTION: SH3 0x0044c460
void CPageGame::Action(float dt)
{
    MenuPage::Action(dt);
    if (m_state != 1)
        return;
    GetTimeComprManager()->vf11();
    IMultiplayerSession* session = GetMultiplayerMaster();
    sRuntimeInstance* local = session ? session->GetLocal() : NULL;
    IConnectionG* conn = !local ? NULL : (IConnectionG*)local->Message(0xab0440ba, 0, 0);
    if (STAB_SEL(session && GetMultiplayerMaster()->GetMode() == 1, GetMultiplayerMaster()->GetMode() == 1)) {   // SH3A-15: no Multiplayer.Master (act not loaded): as single player
        if (conn && conn->IsJoined())
            m_10f = false;
        else {
            StopTime(true, true);
            if (!m_10f) {
                m_10f = true;
                g_pExitPrompt_r3->ShowOK("", g_MenuStrings.GetString(0xc16));
                SH3Commands::PostCommand(0x1c, 0, 0, 0);
            }
        }
    }
    if (!m_10e) {
        m_10e = true;
        if (g_pGame->m_multiplayer) {
            IMultiplayerSession* s = GetMultiplayerMaster();
            sRuntimeInstance* l = s ? s->GetLocal() : NULL;
            IBarriersG* barriers = !l ? NULL : (IBarriersG*)l->Message(0xbac27c49, 0, 0);
            if (barriers) {
                barriers->Set(2);
                m_10d = true;
            }
        }
    }
    if (m_10d) {
        IMultiplayerSession* s = GetMultiplayerMaster();
        sRuntimeInstance* l = s ? s->GetLocal() : NULL;
        IBarriersG* barriers = !l ? NULL : (IBarriersG*)l->Message(0xbac27c49, 0, 0);
        if (!barriers) {
            m_10d = false;
            return;
        }
        if (barriers->IsSet(2)) {
            sRefTarget* mp = (sRefTarget*)g_pGame->m_multiplayer;
            if (mp)
                mp->Action(0);
            Sleep(5);
            return;
        }
        m_10d = false;
    }
    if (!m_110) {
        sRefTarget* flags = GetLibrary(0x2ab52f64)->Get(0x226e57a4);
        if (flags)
            flags = (sRefTarget*)flags->Message(0x7dbc4114, 0, 0);
        m_110 = (int)flags;
    }
    MsgNet::IMessenger* messenger = MsgNet::GetDefaultMessenger();
    if (messenger)
        messenger->vf05();
    char* report = (char*)m_110;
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
    if (g_pGame->m_sim->m_career->m_1fea58 >= 0x4d) {
        if (STAB_SEL(!session || GetMultiplayerMaster()->GetMode() == 0, GetMultiplayerMaster()->GetMode() == 0))   // SH3A-15: no Multiplayer.Master (act not loaded): as single player
            SH3Commands::PostCommand(0x1b, 0, 0, 0);
        else if (m_10c)
            return;             // (sh3.exe: this path skips the messenger call below)
        else {
            m_10c = true;
            SH3Commands::PostCommand(0x1c, 0, 0, 0);
        }
    }
    if (messenger)
        messenger->vf05();
}

// ---- views for the player-name labels (Mission / the multiplayer plugin)
class CUnit;
class CMisUnitsConfig { public:         // Mission/MisUnitsConfig.h
    int GetPlayerSlot(CUnit* unit);     // 0x4b8d90
    void ReleaseSunkCommanders();       // AI-02 (FixSunkShipsReturn; Mission/MisUnits.cpp)
    void ClearLastAttackers();          // AI-03 (FixSaveLastAttacker; Mission/MisUnits.cpp)
    void RestoreLastAttackers();        // AI-03
};
struct SPlayerNameG { char _pad_0[3]; char m_name[1]; };    // +0x03
struct IPlayerNamesG {                  // the local multiplayer object's 0xab0550ba answer
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05();
    virtual SPlayerNameG* GetPlayer(int slot);  // slot 6 (+0x18)
    virtual void _v07(); virtual void _v08(); virtual void _v09();
    virtual int GetLocalWorld();                // slot 10 (+0x28)
};
struct SUnitInfoG { char _pad_0[0x60]; int m_60; };         // +0x60  1, 2: a player's unit
struct SUnitBoxG { char _pad_0[0x70]; float m_box[6]; };    // +0x70  min x, y, z, max x, y, z
struct SUnitGeomG {
    char _pad_0[0x28];
    SUnitBoxG* m_28;                    // +0x28
    char _pad_2c[0x6c - 0x2c];
    Transform3D m_6c;                   // +0x6c
};
struct SUnitObjG {
    char _pad_0[0x2c];
    SUnitGeomG* m_2c;                   // +0x2c
};
struct SUnitCtlListG {                  // the player-unit controller (0x2dd7aa04) of CGameSim::m_7f8
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07();
    virtual void _v08(); virtual void _v09(); virtual void _v10(); virtual void _v11();
    virtual void _v12(); virtual void _v13(); virtual void _v14(); virtual void _v15();
    virtual void _v16();
    virtual sAutoList* GetPlayers();    // slot 17 (+0x44)
    virtual sAutoList* GetTorpedoes();  // slot 18 (+0x48)
};
struct SUnitNodeG { void* _vt; SUnitNodeG* next; int _8; sObject* m_obj; };   // +0x0c

// Draws a player's name above a unit (data: the unit's CUnit, state 1 or 2).
// STUB: SH3 0x0044c860 -- logic complete; esi/edi swapped (the original keeps cam in esi and the names object in edi)
void DrawPlayerName(sCamera* cam, sObject* obj, SUnitInfoG* data, unsigned int color, float height)
{
    IMultiplayerSession* session = GetMultiplayerMaster();
    sRuntimeInstance* local = session ? session->GetLocal() : NULL;
    IPlayerNamesG* names = !local ? NULL : (IPlayerNamesG*)local->Message(0xab0550ba, 0, 0);
    SUnitGeomG* geom = ((SUnitObjG*)obj)->m_2c;
    if (geom && names) {
        float scr[2];
        float* box = geom->m_28->m_box;
        float p[3];
        p[0] = (box[3] + box[0]) * 0.5f;
        p[1] = box[4];
        p[2] = (box[5] + box[2]) * 0.5f;
        TransformPoint(p, &geom->m_6c, p);
        p[1] += height;
        VectorInverseTransform(p, *(Transform3D*)((char*)cam + 0x6c), p);
        FastNormalize(p, p);
        p[0] *= 10.0f;
        p[1] *= 10.0f;
        p[2] *= 10.0f;
        if (cam->ProjectToViewport(scr, p)) {
            int slot = ((CMisUnitsConfig*)g_pGame->m_sim->m_7ec)->GetPlayerSlot((CUnit*)data);
            SPlayerNameG* player = names->GetPlayer(slot);
            if (player) {
                MenuFontMetrics* font = (MenuFontMetrics*)g_pMenuFonts->GetFont(5);
                if (font) {
                    font->DrawText(cam, scr[0] - 250.0f, scr[1] + 30.0f, 500.0f, 60.0f, player->m_name, 5, color,
                                   1.0f, 1.0f, 0, 0, 0, 0);
                    return;
                }
                cam->WriteText((int)scr[0], (int)scr[1], 0, player->m_name, color, -1);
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
        if (*(int*)((char*)cam + 0x108) == *(int*)(*(char**)((char*)sim + 0xc4) + 0x2240) && sim->m_7f8) {
            SUnitCtlListG* ctl = (SUnitCtlListG*)utl::FindCtl(sim->m_7f8, 0x2dd7aa04, false);
            if (g_pGame->m_net.m_showNamesOnTorpedos) {
                for (SUnitNodeG* n = (SUnitNodeG*)ctl->GetTorpedoes(); n; n = n->next) {
                    sObject* obj = n->m_obj;
                    sRuntimeInstance* owner = *(sRuntimeInstance**)((char*)obj + 0x84);
                    SUnitInfoG** info;
                    if (owner && (info = (SUnitInfoG**)owner->Message(0x9b191bf3, 0x4b911073, 0)) != NULL && *info &&
                        ((*info)->m_60 == 1 || (*info)->m_60 == 2))
                        DrawPlayerName(cam, obj, *info, 0xff0000ff, 0.05f);
                }
            }
            if (g_pGame->m_net.m_showPlayersNames) {
                for (SUnitNodeG* n = (SUnitNodeG*)ctl->GetPlayers(); n; n = n->next) {
                    sObject* obj = n->m_obj;
                    SUnitInfoG** info = (SUnitInfoG**)obj->Message(0x9b191bf3, 0x4b911073, 0);
                    if (info && *info && ((*info)->m_60 == 1 || (*info)->m_60 == 2))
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
class CLoadingPage {                    // "Page loading" (0x7238 bytes)
public:
    CLoadingPage(CGame* parent, const char* name);      // 0x493160
    virtual ~CLoadingPage();
    void Start(char* mission);          // 0x493ce0
    void Finish();                      // 0x492f20
    char _pad[0x7238 - 4];
};
struct CGameI {                         // Game.cpp members declared there as free functions (as PagesI_ext.h)
    void GetObj40000000_40c4b0();       // 0x402a70 (calls CPageTorpedo::InitRoom; callers ignore eax)
    void GetObj01000000_411190();       // 0x402ad0
};
// CGameSim::LoadScene 0x4d7fe0 and CGameInfo::RegisterIDs 0x4e43e0 are declared in ../GameShared.h.
//
class CTerrainMaps;
int CreateMapViews(char* cfg, CTerrainMaps* maps);     // 0x4a8e40
extern char g_LastMission[];            // 0x5fce08
extern int g_gameMode;                  // 0x5fd914
extern CGameSim* g_pMonitorSim;         // 0x5fefc0 (game/GameInfoSensor.cpp; alias-decisions.md)
//
void ResetCampaignState();              // 0x4445d0
void StopTime(bool stop, bool force);   // 0x403f90
struct IGamePanelLG {                   // CGame::m_panel
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07();
    virtual void _v08(); virtual void _v09(); virtual void _v10(); virtual void _v11();
    virtual void _v12(); virtual void _v13();
    virtual int Query(unsigned int id); // slot 14 (+0x38)
};
struct IBarrierG {                      // the local multiplayer object's 0xbac27c49 answer
    virtual void _v00();
    virtual void Enter(int a);          // slot 1 (+0x04)
    virtual bool Wait(int a);           // slot 2 (+0x08)  true while the others are not there
};
inline IIDManagerG* IDManager() { return (IIDManagerG*)MsgNet::GetDefaultIDManager(); }
__forceinline IPlayerNamesG* GetPlayerNames()
{
    IMultiplayerSession* session = GetMultiplayerMaster();
    sRuntimeInstance* local = session ? session->GetLocal() : NULL;
    if (!local)
        return NULL;
    return (IPlayerNamesG*)local->Message(0xab0550ba, 0, 0);
}
__forceinline IBarrierG* GetBarrier()
{
    IMultiplayerSession* session = GetMultiplayerMaster();
    if (!session)
        return NULL;
    sRuntimeInstance* local = session->GetLocal();
    if (!local)
        return NULL;
    return (IBarrierG*)local->Message(0xbac27c49, 0, 0);
}

// Loads the mission scene behind the loading page (multiplayer: tags the player units).
// FUNCTION: SH3 0x0044ccc0
void CPageGame::LoadGame()
{
    g_pMonitorSim = g_pGame->m_sim;
    CLoadingPage* loading = new CLoadingPage(g_pGame, "Page loading");
    if (loading)
        loading->Start(g_LastMission);
    g_pGame->m_sim->LoadScene();
    if (g_gameMode != 4 && g_gameMode != 5 && g_gameMode != 6 && g_gameMode != 7)
        ((CGameI*)g_pGame)->GetObj40000000_40c4b0();
    if (g_pGame->m_sound)
        g_pGame->m_sound->Action(0);
    g_pGame->m_sim->Action(0);
    if (g_gameMode != 4 && g_gameMode != 5 && g_gameMode != 6 && g_gameMode != 7) {
        ResetCampaignState();
        ((CGameI*)g_pGame)->GetObj01000000_411190();
    }
    if (g_pGame->m_sim->m_7f8 && STAB_SEL(GetMultiplayerMaster() && GetMultiplayerMaster()->GetMode() == 1, GetMultiplayerMaster()->GetMode() == 1)) {   // SH3A-15: no Multiplayer.Master (act not loaded): as single player
        CMessageFinder finder(0x13403e63, (unsigned char)g_pGame->m_net.m_40[4], 0);
        SweepObjects(g_pGame->m_sim->m_7f8, &finder, 0, 0x1d);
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
    if (StateDumpEnabled()) StateDumpLoadBegin(GetMultiplayerMaster()->GetMode()); if (g_MenuEventSink)
        g_MenuEventSink->Message(1000, 0, 0);
    switch (STAB_SEL(GetMultiplayerMaster() ? GetMultiplayerMaster()->GetMode() : 0, GetMultiplayerMaster()->GetMode())) {   // SH3A-15: no Multiplayer.Master (act not loaded): as single player (mode 0)
    case 0: {
        char* state = (char*)g_pGame->m_sim->m_7ec + 0x2c18;
        STAB_DO(if (GetMultiplayerMaster()) GetMultiplayerMaster()->GetState()->Command(0x12d, state)) STAB_ORIG(GetMultiplayerMaster()->GetState()->Command(0x12d, state))   // SH3A-15: no Multiplayer.Master (act not loaded): as single player
        IDManager()->SetLocalWorld(0);
        break;
    }
    case 1:
        sprintf(g_LastMission, "%s/%s", GetDataPath(), "themap.map");
        if (GetPlayerNames()) {
            IPlayerNamesG* names = GetPlayerNames();
            IDManager()->SetLocalWorld(names->GetLocalWorld());
        }
        break;
    case 3:
        GetMultiplayerMaster()->GetState()->Command(0xca, 0);
        break;
    }
    IMultiplayerSession* session = GetMultiplayerMaster();
    if (session && session->GetMode() == 1)
        session->_v13();
    m_10c = false;
    m_10f = false;
    StopTime(false, false);
    GetTimeComprManager()->Init();
    g_pGame->m_sim->m_career->RegisterIDs();
    IDManager()->Trace(">>>>> Call LoadGame", 0xff);
    LoadGame();
    IDManager()->Trace(">>>>> After LoadGame", 0xff);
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
    CreateMapViews("data/menu/cfg/Maps.cfg", *(CTerrainMaps**)(g_pGame->m_sim->m_79c + 0x70));
    IDManager()->Trace(">>>>> After LoadTerrainMaps", 0xff);
    if (session && session->GetMode() == 1)
        session->_v14();
    if (g_pGame && g_pGame->m_multiplayer) {
        sRuntimeInstance* mp = g_pGame->m_multiplayer;
        IBarrierG* barrier = GetBarrier();
        if (barrier) {
            barrier->Enter(1);
            // SH3B-42 / MP-106: the wait for the other players' loads.  Its limit is the client's (Multiplayer
            // Client.cpp IsBarrierSet: past it the client leaves as on a lost connection, and Wait turns false);
            // here the loop also looks at the window's message queue (PM_NOREMOVE: no posted message is taken;
            // messages SENT to the window by other threads are delivered inside the call, as by every PeekMessage), so that Windows does not mark the game "not responding" while it waits.
            while ((barrier = GetBarrier()) != NULL && barrier->Wait(1)) {
                ((sRefTarget*)mp)->Action(0);
                STAB_DO(MSG m; PeekMessageA(&m, NULL, 0, 0, PM_NOREMOVE))
            }
        }
    } else
        IDManager()->Trace(">>>>> After Barrier 1", 0xff);
    session = GetMultiplayerMaster();
    if (STAB_SEL(session && session->GetMode() == 3, session->GetMode() == 3)) {   // SH3A-15: no Multiplayer.Master (act not loaded): as single player
        ((CMisUnitsConfig*)g_pGame->m_sim->m_7ec)->ClearLastAttackers();    // AI-03: no record of an earlier load
        session->GetState()->Command(0xcb, 0);
        // AI-03 (FixSaveLastAttacker): the ships' last attackers that the save's .isf carried go back into
        // their collision controllers, before any commander can run its damage check (no frame has run; the
        // release below books nothing, OnUnitDestroyed returns at the kill bit).
        ((CMisUnitsConfig*)g_pGame->m_sim->m_7ec)->RestoreLastAttackers();
        // AI-02 (FixSunkShipsReturn): the save is loaded (replay, .isf, every object master again, AI-01's
        // commander restart done).  The commanders of the ships booked as sunk leave now; nothing happens
        // with the switch off, or when the load failed before ConfigObject(0) (the mission is then not the server).
        ((CMisUnitsConfig*)g_pGame->m_sim->m_7ec)->ReleaseSunkCommanders();
    }
    if (StateDumpEnabled()) StateDumpLoadEnd(session->GetMode()); SH3Commands::PostCommand(g_pGame->m_sim->m_7fc ? 12 : 9, 0, 0, 0);
    m_108 = g_pGame->m_panel ? ((IGamePanelLG*)g_pGame->m_panel)->Query(0x736dc21a) : 0;
    Show(true, 0, true);
}

// The camera as the page's Draw sees it (slot 17).
struct CGameCameraG {
    virtual void _v0(); virtual void _v1(); virtual void _v2(); virtual void _v3();
    virtual void _v4(); virtual void _v5(); virtual void _v6(); virtual void _v7();
    virtual void _v8(); virtual void _v9(); virtual void _v10(); virtual void _v11();
    virtual void _v12(); virtual void _v13(); virtual void _v14(); virtual void _v15();
    virtual void _v16();
    virtual void Flush();                               // slot 17 (+0x44)
};

// Renders the 3D world (and the multiplayer name labels) unless the current command page is
// one that covers the whole screen: navigation map, attack map, captain's log, mission orders,
// radio messages, barracks.  The menus are drawn on top.
// FUNCTION: SH3 0x0044d470
void CPageGame::Draw(void* cam)
{
    if (m_state == 1 && !m_10d) {
        MenuItem* page = (MenuItem*)m_108;
        if (page && (page = *(MenuItem**)((char*)page + 0x44)) != NULL) {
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
        ((CGameCameraG*)cam)->Flush();
        MenuGroup::Draw(cam);
    }
}

// FUNCTION: SH3 0x0044d540 CPageGame::`scalar deleting destructor'
