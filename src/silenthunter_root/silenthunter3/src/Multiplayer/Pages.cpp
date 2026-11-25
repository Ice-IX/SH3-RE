// Pages.cpp - the page base of the multiplayer controllers (Multiplayer.act, 0x1000c070-0x1000c540;
// no __FILE__ string: the file name and the names are reconstructions).  A page interface (vftable
// 0x1004f928: destructor + 23 pure) and the page base (vftable 0x1004f988); the network-session page
// is PageNetSession.cpp, the other three page classes (0x1004fb68, 0x1004fbd8, 0x1004fc78) are
// PageModes.cpp.  Declarations: Pages.h.  No /GS, no /EHsc (docs/multiplayer.md).
//
// A "page" here is not a menu screen: it is the state machine behind one way of running a game
// through the multiplayer plug-in (the network session, and the three local modes of
// PageModes.cpp).  The game polls the page the master selected (IMaster::SetMode / GetCurrentPage),
// sends it requests with OnMessage(msg, arg) and reads its state with GetC (the page's current
// state number) and GetB.  m_nId is a change counter: NextId bumps it (never 0) whenever the page
// has something new to show.

#include <stdio.h>
#include "Pages.h"
#include "../FileManager/FileManager.h"

// FUNCTION: MULTIPLAYER 0x1000c070
void CPageBase::SetC(int c)
{
    m_nC = c;
}

// FUNCTION: MULTIPLAYER 0x1000c080
void CPageBase::SetB(int b)
{
    m_nB = b;
}

// FUNCTION: MULTIPLAYER 0x1000c090
// CPageBase::GetId (in-class)

// FUNCTION: MULTIPLAYER 0x1000c0a0
void CPageBase::NextId()
{
    if (++m_nId == 0)
        m_nId = 1;
}

// FUNCTION: MULTIPLAYER 0x1000c0b0
// CPageBase::GetPage (in-class)

// FUNCTION: MULTIPLAYER 0x1000c0c0
// CPageBase::GetConverter (in-class)

// Prepares MessageNet for a game: resets the messenger and the ID manager, then sets the current
// world, this machine's number (its player slot) and whether this machine is the object server.
// FUNCTION: MULTIPLAYER 0x1000c0d0
bool CPageBase::InitNet(unsigned char world, unsigned char machine, bool server)
{
    MsgNet::IIDManager *idm = MsgNet::GetDefaultIDManager();
    MsgNet::IMessenger *m = MsgNet::GetDefaultMessenger();
    if (!idm || !m)
        return false;
    // the client views' placeholder slots: messenger 6, ID manager 8 (Reset), 5 (SetCrtWorld),
    // 15 (SetLocalMachine), 17 (SetServer)
    m->vf06();
    idm->vf08();
    idm->SetCrtWorld(world);
    ((IIDManagerNet *)idm)->SetLocalMachine(machine);
    ((IIDManagerNet *)idm)->SetServer(server);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1000c130
// ??_GIPage (ICF: ??_GCPageBase)

// FUNCTION: MULTIPLAYER 0x1000c150
CPageBase::CPageBase()
{
    m_nId = 1;
    m_nC = 0;
    m_nB = 0;
}

// FUNCTION: MULTIPLAYER 0x1000c170
CPageBase::~CPageBase()
{
}

// FUNCTION: MULTIPLAYER 0x1000c4f0
// CPageBase::DeleteRecord (in-class; ICF: DeleteEntryA, DeleteEntryB)

// FUNCTION: MULTIPLAYER 0x1000c520
SPageEntry::SPageEntry()
{
    m_Name[0] = 0;
    m_Text[0] = 0;
    m_nValue = 0;
}

// FUNCTION: MULTIPLAYER 0x1000c1f0
// CPageBase::NewRecord (in-class)

// FUNCTION: MULTIPLAYER 0x1000c210
// CPageBase::NewEntryA (in-class; ICF: NewEntryB)

// FUNCTION: MULTIPLAYER 0x1000c180
// CPageBase::GetMaster (in-class)

// Back to idle: detaches the messenger from the network (callback 0) and frees the replay
// recorder, writer and readers.
// FUNCTION: MULTIPLAYER 0x1000c230
void CPageBase::Reset()
{
    MsgNet::GetDefaultMessenger()->vf10(0);
    IMasterView *m = QueryMaster();
    if (m) {
        m->ReleaseRecorder();
        m->ReleaseWriter();
        m->ReleaseReaderA();
        m->ReleaseReaderB();
    }
}

// Saves the session for a later load: the replay (.rep), the player settings (.psc, one .p<n> per
// player) and the player count (.nop).  Allowed in master modes 0 and 1 while a replay reader
// exists; arg points to SSavePaths (directory and base name).  The name StartGame is FITTED.
// FUNCTION: MULTIPLAYER 0x1000c2a0
// (logic complete; the original saves ebp/esi only after the early failure exit and keeps `this` in
// ebx, ours pushes all four registers up front and spills `this`)
bool CPageBase::StartGame(int arg)
{
    SSavePaths *p = (SSavePaths *)arg;
    bool ok = true;
    int n;
    IConverterView *conv;
    char name[0x800];
    char dst[0x800];
    int mode;
    IMasterView *m = QueryMaster();
    if (!m || ((mode = m->GetMode()) != 0 && mode != 1) || !m->GetReaderB()) {
        ok = false;
        goto out;
    }
    SetSaveLoadPath(p->m_pPath);
    SetSaveLoadFile(p->m_pFile);
    {
        IReplayWriterView *w = m->GetWriterB();
        sprintf(name, "%s/%s.rep", p->m_pPath, p->m_pFile);
        if (!w->SaveAs(name))
            goto fail;
    }
    sprintf(name, "%s/PlayerSettings.cfg", GetDataPath());
    sprintf(dst, "%s/%s.psc", p->m_pPath, p->m_pFile);
    conv = (IConverterView *)GetConverter();
    if (conv->ConvertFile(name, dst))
        goto fail;
    if (mode == 1)
        n = GetPage()->GetPlayerCount(true);
    else
        n = 0;
    sprintf(name, "%s/%s.nop", p->m_pPath, p->m_pFile);
    {
        FILE *f = fopen(name, "wb");
        if (!f)
            goto fail;
        if (fwrite(&n, 4, 1, f) != 1) {
            ok = false;
            fclose(f);
            goto done;
        }
        fclose(f);
    }
    for (int i = 0; i < n; i++) {
        sprintf(name, "%s/PlayerSettings%d.cfg", GetDataPath(), i);
        sprintf(dst, i < 10 ? "%s/%s.p0%d" : "%s/%s.p%d", p->m_pPath, p->m_pFile, i);
        if (conv->ConvertFile(name, dst))
            goto fail;
    }
    goto done;
fail:
    ok = false;
done:
out:
    SetSaveLoadPath("");
    SetSaveLoadFile("");
    return ok;
}
