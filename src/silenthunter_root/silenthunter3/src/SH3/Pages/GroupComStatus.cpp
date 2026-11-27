#define KERNEL_DEFER_OPERATORS  // GroupComStatus.cpp -- "Group com status" (id 0x3c000000); code 0x48d1d0-0x48d5cf, .rdata 0x5261cc-0x52626f, .data 0x53cc88. FITTED (emission order): EngOperators.h after the class headers, so ??_GMenuGroup waits for ??3 and comes last as in sh3.exe
// Part of sh3.exe: the Ubi.com busy/cancel status line shown over the network pages.
__declspec(dllimport) inline void* __cdecl operator new(unsigned int size, char const* file, int line);   // used by menucontrols.h inlines before EngOperators.h
#include "PagesG_ext.h"
#include "GroupComStatus.h"
#include "../../Kernel/EngOperators.h"
inline sRuntimeInstance* FindGameObjectGS(unsigned id) { return g_pGame ? g_pGame->m_children->sRuntimeInstance::FindByID(id, 0, 0) : NULL; }   // not static (FindGameObjectG would leave an unreferenced local copy). Pages that, when idle and active, are reopened by the status line (0x53cc88).
static unsigned int s_pages[4] = { 0x57000000, 0x56000000, 0x58000000, 0x59000000 };   // session settings, net login, game settings, mission settings
#include "../../Stability/Stability.h"
// FUNCTION: SH3 0x0048d1d0
void CGroupComStatus::SaveScrollOrigin()
{
    m_spinner = FindByID(0x3c000001, 0, 0);
    m_cancel = FindByID(0x3c000002, 0, 0);
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x0048d210
void CGroupComStatus::ResetAlpha()
{
    if (m_spinner)
        *(float*)((char*)m_spinner + 0x128) = 0;
    if (m_cancel)
        m_cancel->m_state = 0;
    MenuGroup::ResetAlpha();
    MenuItem::Show(true, 0.001f, true);
}

// FUNCTION: SH3 0x0048d250
CGroupComStatus::CGroupComStatus(MenuItem* parent, const char* name)
    : MenuGroup(parent, name, 0x3c000000)
{
    m_spinner = 0;
    m_cancel = 0;
}

// The cancel button: asks for confirmation (string 0xbbe); unless the answer is 1, the session's
// pending request is cancelled (INetState command 0) and the player is logged out of Ubi.com.
// FUNCTION: SH3 0x0048d2a0 -- a switch on msg with a switch on the id (as the other Message handlers): the MenuGroup::Message fallback then sits after the tests
int CGroupComStatus::Message(int msg, unsigned int a, unsigned int b)
{
    switch (msg) { case BUTTON_RELEASED: switch (a) { case 0x3c000002:
    if (g_pExitPrompt_r3->Ask("", g_MenuStrings.GetString(0xbbe), 1) != 1) {
        GetNetState()->Command(0, 0);
        if (GetSessionGame())
            GetSessionGame()->Logout(1);
    }
    return 0; } }
        return MenuGroup::Message(msg, a, b);
}

// ICF-folded with CPageStatus::Refresh (0x480640).
void CGroupComStatus::Refresh()
{
    MenuGroup::Refresh();
    MenuItem::Show(false, 0.001f, true);
}

// Per frame (dt in seconds): hidden when there is no Ubi.com game object.  While the service is
// busy (status > 2) the icon turns and the cancel button shows (except in status 5).  When the
// service and the session are both idle again, an open session-setup page (s_pages) that is not
// fading is sent back to "Page NetMain" (0x50000000).
// FUNCTION: SH3 0x0048d3e0
void CGroupComStatus::Action(float dt)
{
    if (0) this->CGroupComStatus::~CGroupComStatus();   // FITTED (no code): as in PageStatus.cpp's Close, the class's own ??_G is then MenuGroup's code (the vftable's slot 0 is 0x48d590)
    MenuGroup::Action(dt);
    if (m_state != 1)
        return;
    INetGame* game = GetSessionGame();
    if (!game) {
        Refresh();
        return;
    }
    if (game->GetStatus() > 2) {
        STAB_DO(if (m_spinner) *(float*)((char*)m_spinner + 0x128) += dt * 5.5f) STAB_ORIG(*(float*)((char*)m_spinner + 0x128) += dt * 5.5f)   // GA-15
        if (m_cancel)
            m_cancel->m_state = game->GetStatus() != 5;
    } else if (game->GetStatus() == 0) {
        if (m_cancel)
            m_cancel->m_state = 0;
        if (!GetNetState()->GetStatus()) {
            for (unsigned int i = 0; i < 4; i++) {
                MenuPage* page = (MenuPage*)FindGameObjectGS(s_pages[i]);
                if (page && page->IsActive() && page->m_fadeSpeed == 0.0f) {
                    page->Open(0x50000000, 0.001f);
                    return;
                }
            }
        }
    }
}

// The scalar deleting destructor is MenuGroup's, emitted here:
// FUNCTION: SH3 0x0048d590 MenuGroup::`scalar deleting destructor'
