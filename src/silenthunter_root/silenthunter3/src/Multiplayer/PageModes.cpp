// PageModes.cpp - the three local pages of the multiplayer controllers (Multiplayer.act,
// 0x1000ee40-0x10010060; vftables 0x1004fb68, 0x1004fbd8, 0x1004fc78; the globals of .CRT$XCU slots
// 6-8, 0x1005f8fc, 0x1005f91c, 0x1005f90c, are defined in Master.cpp).  Each page is a small state
// machine over the page base's state (GetState/SetState): Command dispatches the master's requests, the
// destructor cancels the running state.  No __FILE__: the file name and all names are
// reconstructions (ours).  The three classes may have been three objects; nothing in the code
// tells (their blocks are in class order, each ending with its destructor and ??_G).  No /GS, no
// /EHsc (docs/multiplayer.md).
//
// How the local modes work (read from the code): a game is a stream of MessageNet messages.  The
// recorder (Replay.cpp's CReplayMux) is installed as the messenger's network callback, so every
// message the game sends is written to the active replay writers and, when playing back, messages
// are fed from a replay reader instead of the network.  The random generator is seeded from the
// replay, so playback is deterministic.  Files (in the save directory, base name from the caller):
//   .sav/.rsf  the game's message log (save.tmp / replay.tmp while running), .isf the objects'
//   instant save (ISaveLoad::InstantSave), .psc PlayerSettings.cfg, .rep/.nop/.p<n> a network
//   session's replay, player count and per-player settings (CPageBase::StartGame).
// Requests (Command msg):
//   page A (master mode 2): 0 abort, 0x65 load and play a session replay (.rep).
//   page B (mode 3): 0 cancel, 0xC9 open a saved game (.sav) for playback, 0xCA reseed, 0xCB
//     fast-forward through it and the .isf, then switch to mode 0 and continue recording.
//   page C (mode 0): 0 cancel, 0x12D start a new recorded game (new seed, this machine is the
//     server), 0x12E enter state 1 without recording, 0x12F save the running game, 0x130 save the
//     session files (.rep/.psc/.nop).
#include <stdio.h>
#include "Pages.h"
#include "../FileManager/FileManager.h"
#include "../Stability/StabFile.h"
// Load's argument (our view): StartGame's save directory and file name plus the record that takes the
// player count.
struct SLoadInfo
{
    int m_nPlayers;
    int m_unused_4;
    int m_unused_8;
    int m_unused_c;
};

struct SLoadPaths
{
    char      *m_pPath;
    char      *m_pFile;
    SLoadInfo *m_pInfo;
};

// --- page A (vftable 0x1004fb68, ctor 0x1000ee40) ---

// FUNCTION: MULTIPLAYER 0x1000ee40
CPageModeA::CPageModeA()
{
    SetState(0);
}

// Plays back a saved network session: restores PlayerSettings.cfg and the per-player settings,
// reports the player count to the caller, opens the .rep as the recorder's only source and seeds
// the random generator with the replay's seed.  This machine becomes world/machine 0, not server.
// FUNCTION: MULTIPLAYER 0x1000ee60
bool CPageModeA::Load(intptr_t arg)
{
    if (GetState())
        return false;
    IMaster *m = QueryMaster();
    MsgNet::IIDManager *idm = MsgNet::GetDefaultIDManager();
    MsgNet::IMessenger *msg = MsgNet::GetDefaultMessenger();
    idm->Reset();
    msg->Reset();
    CReplayReader *w = m->CreateReader();
    SLoadPaths *p = (SLoadPaths *)arg;
    SLoadInfo *info = p->m_pInfo;
    SetSaveLoadPath(p->m_pPath);
    SetSaveLoadFile(p->m_pFile);
    char name[0x800];
    char src[0x800];
    sprintf(name, "%s/%s.psc", p->m_pPath, p->m_pFile);
    sprintf(src, "%s/PlayerSettings.cfg", GetDataPath());
    IReplayConverter *conv = GetConverter();
    if (conv->ConvertFile(name, src))
        return false;
    sprintf(name, "%s/%s.nop", p->m_pPath, p->m_pFile);
    FILE *f = fopen(name, "rb");
    int n;
    if (fread(&n, 4, 1, f) != 1) {
        fclose(f);
        return false;
    }
    fclose(f);
    if (!n)
        n = 1;
    else
        for (int i = 0; i < n; i++) {
            if (i < 10)
                sprintf(name, "%s/%s.p0%d", p->m_pPath, p->m_pFile, i);
            else
                sprintf(name, "%s/%s.p%d", p->m_pPath, p->m_pFile, i);
            sprintf(src, "%s/PlayerSettings%d.cfg", GetDataPath(), i);
            if (conv->ConvertFile(name, src))
                return false;
        }
    info->m_unused_c = 0;
    info->m_nPlayers = n;
    info->m_unused_8 = 0;
    info->m_unused_4 = 0;
    sprintf(name, "%s/%s.rep", p->m_pPath, p->m_pFile);
    if (!w->Open(name))
        return false;
    CReplayMux *rec = m->CreateRecorder();
    rec->SetSourceA(w);
    rec->SetSourceB(0);
    rec->SetSourceC(0);
    rec->SetMachine(0);
    msg->SetTransport((MsgNet::INetTransport *)rec);
    idm->SetCrtWorld(0);
    idm->SetLocalMachine(0);
    idm->SetServer(false);
    SetState(1);
    RandomSeed(w->GetSeed());
    return true;
}

// FUNCTION: MULTIPLAYER 0x1000f120
bool CPageModeA::Command(int msg, intptr_t arg)
{
    switch (msg) {
    case 0:
        return Abort();
    case 0x65:
        return Load(arg);
    }
    return false;
}

// FUNCTION: MULTIPLAYER 0x1000f170
CPageModeA::~CPageModeA()
{
    while (GetState()) 
        Abort();
}

// --- page B (vftable 0x1004fbd8, ctor 0x1000f1d0) ---

// FUNCTION: MULTIPLAYER 0x1000f1d0
CPageModeB::CPageModeB()
{
    SetState(0);
}

// FUNCTION: MULTIPLAYER 0x1000f200
bool CPageModeB::Cancel(intptr_t arg)
{
    return Abort();
}

// Moves the master's replay objects to each chunk time of the reader (our name), letting the
// messenger dispatch each chunk's messages: this is the fast-forward through a recorded game.
// FUNCTION: MULTIPLAYER 0x1000f230
bool CPageModeB::Sync(IMaster *m, CReplayReader *r)
{
    float a, b;
    while (r->GetChunkTime(&a, &b)) { STAB_DO(if ((*(unsigned int *)&a & 0x7FFFFFFF) > 0x7F800000) break)    // MP-10: a NaN chunk time is never consumed
        if (m->HasReader()) {
            CReplayReader *x = m->CreateReader();
            x->SetOffset(a);
            x->SetTime(b);
        }
        if (m->HasWriterA()) {
            CReplayWriter *x = m->CreateWriterA();
            x->SetOffset(a);
            x->SetTime(b);
        }
        if (m->HasWriterB()) {
            CReplayWriter *x = m->CreateWriterB();
            x->SetOffset(a);
            x->SetTime(b);
        }
        MsgNet::GetDefaultMessenger()->Update();
    }
    return true;
}

// Loads a saved game (.sav), its replay (.rsf) and the player settings (.psc) and plays the save
// (our name).
// FUNCTION: MULTIPLAYER 0x1000f320
bool CPageModeB::Start(intptr_t arg)
{
    if (GetState())
        return false;
    IMaster *m = QueryMaster();
    MsgNet::IIDManager *idm = MsgNet::GetDefaultIDManager();
    MsgNet::IMessenger *msg = MsgNet::GetDefaultMessenger();
    idm->Reset();
    msg->Reset();
    CReplayReader *r = m->CreateReader();
    SSavePaths *p = (SSavePaths *)arg;
    SetSaveLoadPath(p->m_pPath);
    SetSaveLoadFile(p->m_pFile);
    char name[0x800];
    char src[0x800]; STAB_DO(bool StabReplayFileOk(char *name); sprintf(name, "%s/%s.isf", p->m_pPath, p->m_pFile); if (!StabReplayFileOk(name)) return false)   // MP-06: Run opens <name>.isf (0x1000f6c0: the file and its header); when that fails the mission runs on in mode 3 with a dead reader as clock: refuse the load as for a missing .sav (Replay.cpp: the same Open on a reader of its own)
    sprintf(name, "%s/%s.sav", p->m_pPath, p->m_pFile);
    sprintf(src, "%s/save.tmp", GetDataPath());
    IReplayConverter *conv = GetConverter();
    if (conv->ConvertFile(name, src))
        return false;
    sprintf(name, "%s/%s.rsf", p->m_pPath, p->m_pFile);
    sprintf(src, "%s/replay.tmp", GetDataPath());
    if (STAB_SEL(conv->ConvertFile(name, src) > 1, conv->ConvertFile(name, src)))    // MP-07: a missing .rsf (nothing in it is ever read) does not fail the load
        return false;
    sprintf(name, "%s/%s.psc", p->m_pPath, p->m_pFile);
    sprintf(src, "%s/PlayerSettings.cfg", GetDataPath());
    if (conv->ConvertFile(name, src))
        return false;
    sprintf(name, "%s/%s.sav", p->m_pPath, p->m_pFile);
    if (!r->Open(name))
        return false;
    unsigned int seed = r->GetSeed();
    CReplayMux *rec = m->CreateRecorder();
    rec->SetSourceA(r);
    rec->SetSourceB(0);
    rec->SetSourceC(0);
    rec->SetMachine(0);
    msg->SetTransport((MsgNet::INetTransport *)rec);
    idm->SetCrtWorld(0);
    idm->SetLocalMachine(0);
    idm->SetServer(false);
    SetState(1);
    RandomSeed(seed);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1000f590
bool CPageModeB::Seed(intptr_t arg)
{
    if (GetState() != 1)
        return false;
    RandomSeed(QueryMaster()->CreateReader()->GetSeed());
    SetState(2);
    return true;
}

// Plays the save to its end, then continues the game from it: the replay goes on into replay.tmp and
// save.tmp (our name).
// FUNCTION: MULTIPLAYER 0x1000f610
bool CPageModeB::Run(intptr_t arg)
{
    if (GetState() != 2)
        return false;
    IMaster *m = QueryMaster();
    CReplayReader *r = m->CreateReader();
    if (!Sync(m, r))
        return false;
    char name[0x400];
    char tmp[0x400];
    sprintf(name, "%s/%s.isf", GetSaveLoadPath(), GetSaveLoadFile());
    if (!r->Open(name))
        return false;
    if (!Sync(m, r))
        return false;
    float t = r->GetTime();
    SetState(0);
    m->SetMode(0);
    IPage *page = m->GetCurrentPage();
    CReplayMux *rec = m->CreateRecorder();
    rec->ClearSourceA();
    m->ReleaseReader();
    page->Command(0x12e, 0);
    MsgNet::IIDManager *idm = MsgNet::GetDefaultIDManager();
    MsgNet::SIDNet id;
    for (id.machine = 0; id.machine < idm->GetNumWorlds(); id.machine++) {
        for (id.id = idm->GetNextID(0xffff, id.machine); !id.IsNil(); id.id = idm->GetNextID(id.id, id.machine)) {
            MsgNet::IBaseObject *o = idm->FindObject(id);
            MsgNet::ISaveLoad *sl;
            if (o && (sl = (MsgNet::ISaveLoad *)o->GetInterface(0xdc4d7b64, 0)) != 0)
                sl->ConfigObject(0);
        }
    }
    sprintf(tmp, "%s/replay.tmp", GetDataPath());
    CReplayWriter *w = m->CreateWriterA();
    if (!w->Open(tmp, 0, true))
        return false;
    w->SetOffset(t);
    w->SetTime(t);
    rec->SetSourceB(0);
    sprintf(tmp, "%s/save.tmp", GetDataPath());
    w = m->CreateWriterB();
    if (!w->Open(tmp, 0, true))
        return false;
    w->SetOffset(t);
    w->SetTime(t);
    rec->SetSourceC(w);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1000f8b0
bool CPageModeB::Command(int msg, intptr_t arg)
{
    switch (msg) {
    case 0:
        return Cancel(arg);
    case 0xc9:
        return Start(arg);
    case 0xca:
        return Seed(arg);
    case 0xcb:
        return Run(arg);
    }
    return false;
}

// FUNCTION: MULTIPLAYER 0x1000f9f0
CPageModeB::~CPageModeB()
{
    while (GetState()) 
        Abort();
}

// --- page C (vftable 0x1004fc78, ctor 0x1000fa60) ---

// FUNCTION: MULTIPLAYER 0x1000fa60
CPageModeC::CPageModeC()
{
    SetState(0);
}

// FUNCTION: MULTIPLAYER 0x1000fa80
bool CPageModeC::Cancel(intptr_t arg)
{
    return Abort();
}

// Starts a new recorded game: the replay goes into replay.tmp and save.tmp with a new random seed
// (our name).
// FUNCTION: MULTIPLAYER 0x1000fad0
bool CPageModeC::Save(intptr_t arg)
{
    if (GetState())
        return false;
    SLoadInfo *info = (SLoadInfo *)arg;
    if (info) {
        info->m_unused_c = 0;
        info->m_nPlayers = 1;
        info->m_unused_8 = 0;
        info->m_unused_4 = 0;
    }
    IMaster *m = QueryMaster();
    MsgNet::IMessenger *msg = MsgNet::GetDefaultMessenger();
    MsgNet::IIDManager *idm = MsgNet::GetDefaultIDManager();
    msg->Reset();
    idm->Reset();
    unsigned int seed = Random32();
    char name[0x400];
    sprintf(name, "%s/replay.tmp", GetDataPath());
    m->CreateWriterA()->Open(name, seed, false);
    sprintf(name, "%s/save.tmp", GetDataPath());
    CReplayWriter *w = m->CreateWriterB();
    bool stabOpened = w->Open(name, seed, false);  // A2-MP-07: the result is returned (the original dropped it)
    CReplayMux *rec = m->CreateRecorder();
    rec->SetSourceA(0);
    rec->SetSourceB(0);
    rec->SetSourceC(w);
    msg->SetTransport((MsgNet::INetTransport *)rec);
    idm->SetCrtWorld(0);
    idm->SetLocalMachine(0);
    idm->SetServer(true);
    RandomSeed(seed);
    SetState(1);
    return STAB_SEL(stabOpened, true);   // A2-MP-07: false when save.tmp could not be opened (the mission still starts; every save then refuses, A2-MP-02)
}

// Saves the running game: the save and replay files (.sav, .rsf), the player settings (.psc) and the
// objects' own save (.isf); the save file is then reopened to continue (our name).
// FUNCTION: MULTIPLAYER 0x1000fc40
bool CPageModeC::Load(intptr_t arg)
{
    if (GetState() != 1)
        return false;
    bool ok;
    SSavePaths *p = (SSavePaths *)arg;
    IMaster *m;
    CReplayWriter *w;
    CReplayWriter *wb;
    MsgNet::IIDManager *idm;
    MsgNet::IMessenger *msg;
    float t;
    char name[0x800];
    char cur[0x400]; STAB_DO(cur[0] = 0)
    char dst[0x800];
    bool stabRetry = false;     // A2-MP-07: the running log was intact when this save began (a reopen may follow a failure)
    bool stabIsfOk = true;      // A2-MP-02: every chunk of the .isf and its flush succeeded
    bool stabHeld = false;      // A2-MP-04: MP-13 held messages, sent into the .isf and captured for save.tmp
    // MP-04: write the set as temporaries and commit it at the end, but only when the longest temporary name fits;
    // otherwise write in place as the original does.  A3-FIX-01: the rule is StabFile.h's StabSaveSetUsesTmp, which
    // the writers of the save's side files in sh3.exe (crew file, .msf, .map, the six message lists) ask as well:
    // their temporaries are part of the same commit, rollback and recovery.
    bool tmpSet = StabSaveSetUsesTmp(p->m_pPath, p->m_pFile) != 0;
    m = QueryMaster();
    if (!m || m->GetMode() != 0)
        goto fail;
    w = m->CreateWriterB();
    if (!w)
        goto fail;
    // A2-MP-02: refuse while the running log has stopped (IsClosed) or lost data (a failed write or flush): its copy
    // would be a save with a hole.  A2-MP-07: from here a failure that leaves the writer without its file reopens it.
    STAB_DO(if (w->IsClosed() || w->StabState() != 0) goto fail; strcpy(cur, w->GetName()); t = w->GetTime(); stabRetry = true)
    idm = MsgNet::GetDefaultIDManager();
    msg = MsgNet::GetDefaultMessenger();
    if (!idm || !msg)
        goto fail;
    // A2-MP-01: an earlier interrupted commit of this name is finished first.  A3-FIX-02: when that cannot be done
    // (a .sh3bak is left) the save is refused: SaveAs would overwrite the temporaries the recovery needs.
    // A3-FIX-01: only the recovery, not the discard: sh3.exe has already written the crew file's and the .msf's
    // temporaries of this save (it ran the discard before that, PageSaveInGame.cpp); the four below are overwritten.
    if (tmpSet && !StabRecoverSaveSet(p->m_pPath, p->m_pFile))
        goto fail;
    SetSaveLoadPath(p->m_pPath);
    SetSaveLoadFile(p->m_pFile);
    sprintf(name, (tmpSet ? "%s/%s.sav" STAB_TMP_SUFFIX : "%s/%s.sav"), p->m_pPath, p->m_pFile);     // MP-04
    if (!w->SaveAs(name))
        goto fail;
    wb = m->CreateWriterA();
    sprintf(name, (tmpSet ? "%s/%s.rsf" STAB_TMP_SUFFIX : "%s/%s.rsf"), p->m_pPath, p->m_pFile);     // MP-04
    if (!wb->SaveAs(name) && STAB_SEL(wb->StabState() != 1, true))   // A2-MP-06: writer B without a file writes the empty .rsf as the original (nothing reads it)
        goto fail;
    sprintf(name, "%s/PlayerSettings.cfg", GetDataPath());
    sprintf(dst, (tmpSet ? "%s/%s.psc" STAB_TMP_SUFFIX : "%s/%s.psc"), p->m_pPath, p->m_pFile);      // MP-04
    if (GetConverter()->ConvertFile(name, dst))
        goto fail;
    msg->Update();
    sprintf(name, (tmpSet ? "%s/%s.isf" STAB_TMP_SUFFIX : "%s/%s.isf"), p->m_pPath, p->m_pFile);     // MP-04
    strcpy(cur, w->GetName());
    t = w->GetTime();
    STAB_DO(if (w->StabState() != 0) goto fail)    // A2-MP-02: what the Update above wrote to the running log must be complete too
    if (!w->Open(name, 0, false))
        goto fail;
    w->SetOffset(t);
    w->SetTime(t);
    // MP-13 ([Stability] FixSaveWindowMessages): MessageNet holds back what is not the save's own traffic until
    // the window closes below (GetStat 0x1301 / 0x1300; 0 = the switch is off or an original MessageNet)
    if (StabOn())
        ((MsgNet::IMessenger *)msg)->GetStat(0x1301);
    // a block: the gotos to fail above must not jump into id's scope
    { MsgNet::SIDNet id;

    for (id.machine = 0; id.machine < idm->GetNumWorlds(); id.machine++) {
        // MP-13 (a diagnostic): the messages this world's InstantSaves post (queue growth) and the ones the
        // Update below writes to the .isf; more written than posted = other traffic in the .isf (missing from save.tmp)
        MsgNet::IMessenger *ms = (MsgNet::IMessenger *)msg;
        unsigned int q0 = StabOn() ? (unsigned int)ms->GetStat(0) : 0;
        for (id.id = idm->GetNextID(0xffff, id.machine); !id.IsNil(); id.id = idm->GetNextID(id.id, id.machine)) {
            MsgNet::IBaseObject *o = idm->FindObject(id);
            MsgNet::ISaveLoad *sl;
            if (o && (sl = (MsgNet::ISaveLoad *)o->GetInterface(0xdc4d7b64, 0)) != 0)
                sl->InstantSave(msg, p->m_pPath, p->m_pFile);
        }
        unsigned int q1 = StabOn() ? (unsigned int)ms->GetStat(0) : 0;
        // A2-MP-09: messages, not send passes (a message that splits itself with flag 0x800 is one message);
        // GetStat STAB_MSGSTAT_SENTMSGS, 0 from an original MessageNet (then the line never fires)
        unsigned int s0 = StabOn() ? (unsigned int)ms->GetStat(STAB_MSGSTAT_SENTMSGS) : 0;
        msg->Update();
        if (StabOn()) {
            unsigned int posted = q1 > q0 ? q1 - q0 : 0, sent = (unsigned int)ms->GetStat(STAB_MSGSTAT_SENTMSGS) - s0;
            if (sent > posted)
                StabMpLog("MP-13: save, world %d: %u messages written to the .isf, %u posted by InstantSave",
                          (int)id.machine, sent, posted);
        }
    } }

    // MP-13: close the window; the held messages join the queue (the number is returned).  A2-MP-04: the original
    // wrote such a follow-up into this save's .isf, so one more Update sends it there now, and the writer keeps a copy
    // of those chunks for save.tmp (below), where every later save finds it.  Without held messages nothing changes.
    STAB_DO(stabHeld = ((MsgNet::IMessenger *)msg)->GetStat(0x1300) != 0)
    STAB_DO(if (stabHeld) { w->StabCapture(1); msg->Update(); w->StabCapture(3); })
    STAB_DO(StabMpPoll())               // MP-20: messages dropped since the last check (this save's included)
    STAB_DO(stabIsfOk = w->StabState() == 0)   // A2-MP-02: every chunk of the .isf was written and flushed
    ok = w->Open(cur, 0, true);         // closes the .isf(.tmp) writer and reopens the running log
    STAB_DO(if (!stabIsfOk) { ok = false; if (tmpSet) StabDiscardSaveSet(p->m_pPath, p->m_pFile); })   // A2-MP-02: a broken .isf is not committed
    if (tmpSet && STAB_SEL(stabIsfOk, true) && !StabCommitSaveSet(p->m_pPath, p->m_pFile)) {   // MP-04: then the complete set replaces the old one
        ok = false;
        StabDiscardSaveSet(p->m_pPath, p->m_pFile);   // A2-MP-01: the old set is in place again; its temporaries go
    }
    w->SetOffset(t);
    w->SetTime(t);
    STAB_DO(if (stabHeld) w->StabCapture(2))   // A2-MP-04: the held messages' chunks into the running log as well
    goto out;
fail: if (tmpSet) StabDiscardSaveSet(p->m_pPath, p->m_pFile); STAB_DO(if (stabRetry) { w->StabCapture(0); if (w->StabState() == 1) { w->Open(cur, 0, true); w->SetOffset(t); w->SetTime(t); } })   // MP-04 / MP-05 / A2-MP-07
    ok = false;
out:
    SetSaveLoadPath("");
    SetSaveLoadFile("");
    return ok;
}

// FUNCTION: MULTIPLAYER 0x1000ff50
bool CPageModeC::Command(int msg, intptr_t arg)
{
    switch (msg) {
    case 0:
        return Cancel(arg);
    case 0x12d:
        return Save(arg);
    case 0x12e:
        if (GetState() != 0)
            return false;
        MsgNet::GetDefaultIDManager()->SetServer(true);
        SetState(1);
        return true;
    case 0x12f:
        return Load(arg);
    case 0x130:
        if (GetState() != 1)
            break;
        return StartGame(arg);
    }
    return false;
}

// FUNCTION: MULTIPLAYER 0x1000fff0
CPageModeC::~CPageModeC()
{
    while (GetState()) 
        Abort();
}

// The pages' Poll: out of line, so that Master::Action calls them as 1.4b does (Master.cpp includes Pages.h;
// with the bodies in the class VC7.1 inlined them there, ModeA's call vanishing and B/C asking GetState virtually).
// 0x10025290 (an empty `ret 4`, ICF)
void CPageModeA::Poll(int dt)
{
}

// ICF: CPageModeC::Poll
// FUNCTION: MULTIPLAYER 0x1000f1f0
void CPageModeB::Poll(int dt)
{
    GetState();
}

void CPageModeC::Poll(int dt)
{
    GetState();
}

// In-class members and compiler-generated functions:
// FUNCTION: MULTIPLAYER 0x1000f1b0
// ??_GCPageModeA
// FUNCTION: MULTIPLAYER 0x1000f310
// CPageModeB::GetPlayerCount (ICF: CPageModeC::GetPlayerCount)
// FUNCTION: MULTIPLAYER 0x1000fa40
// ??_GCPageModeB
// FUNCTION: MULTIPLAYER 0x1000fab0
// GetSession (ICF: FindSession, CPageModeA::GetPlayerCount)
// FUNCTION: MULTIPLAYER 0x1000fac0
// GetSessionCount (ICF: GetX, GetLocalPlayer)
// FUNCTION: MULTIPLAYER 0x10010040
// ??_GCPageModeC
