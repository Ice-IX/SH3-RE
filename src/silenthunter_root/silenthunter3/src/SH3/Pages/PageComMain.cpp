// PageComMain.cpp -- the "Page com main" menu page (id 0x29000000): Ubi.com login, account
// creation and account editing.  TU name reconstructed; code 0x4881b0-0x48b5df, .rdata
// 0x525db8-0x5260bb, .data 0x53cc5c (ATL's g_pfnGetThreadACP).
//
// The TU uses ATL 7.1 (atlstr.h CStringA, atlrx.h CAtlRegExp: the name / password /
// e-mail checks of Validate); all the ATL code before Validate is template/inline code from
// those headers (E:/tools/vs2003/atlmfc/include; atlbase.h also needs the IE SDK's shlwapi.h).
//
// The TU is a /Yu user with ATL in its precompiled header (PageComMain_pch.h: the import evidence).
// Emission order (fullcheck, 0 breaks): c1xx merges the PCH inlines into the TU's functions by function
// count, so sh3.exe's order (code-page thunks, ctor, AtlThrow, ResetAlpha, string-resource helpers,
// DecodeField) follows from where the TU-side headers are included.  FITTED (order only, no code changes):
// Game.h and the page's header in front of the ctor, the ext headers behind ResetAlpha (which therefore
// uses its own FindComObject), RandomUnitL behind EncodeField with a no-code reference in Refresh (both are
// end-phase functions in sh3.exe), LoadSave defined behind Action (SaveScrollOrigin and Action wait for
// it: second end sweep).  Part of sh3.exe.
//
// Note on result codes: the game service reports a finished request as status 2 with error 666
// (0x29a, the same "success" value the other net code uses), so "error 666" below means success.
#include "PageComMain_pch.h"            // <utility>, ATL, Kernel.h, FileManager.h (SH3/build.json "tu_options" "pch")
#include "../Game.h"
#include "../_pending_game_decls.h"
#include "PageComMain.h"
inline sRuntimeInstance* FindComObject(unsigned id) { return g_pGame ? g_pGame->m_children->sRuntimeInstance::FindByID(id, 0, 0) : NULL; }   // FindGameObjectL's body (PagesL_ext.h is included behind ResetAlpha)
typedef char size_check_CPageComMain[sizeof(CPageComMain) == 0x270 ? 1 : -1]; static const char s_szUbiCom[] = "Ubi.Com"; static const char s_szUserFile[] = "user.dat"; static const char s_szLoginChars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZzyxwvutsrqponmlkjihgfedcba0123456789&+-=_().,;:'\"!?/%%\xb0@\xc4\xd6\xdc\xc0\xc1\xc2\xc8\xc9\xca\xcb\xce\xcf\xd4\xd9\xdb\xc7\xe4\xf6\xfc\xe0\xe1\xe2\xe8\xe9\xea\xeb\xee\xef\xf4\xf9\xfb\xe7\xdf";   // rdataA: the object's plain .rdata 0x525db8 (sh3.exe's second "Ubi.Com": Game.obj's literal is 0x51f61c), "user.dat" 0x525dc0, the edit box's charset 0x525dd0 (8-aligned: 116 bytes)
#include "../../Stability/Stability.h"
#line 27
// atlconv.h / atlexcept.h / atlcore.h / atlsimpstr.h helpers emitted by this TU:
// FUNCTION: SH3 0x004881b0 ATL::_AtlGetThreadACPFake
// FUNCTION: SH3 0x00488210 ATL::_AtlGetThreadACPReal
// FUNCTION: SH3 0x00488220 ATL::_AtlGetThreadACPThunk
// FUNCTION: SH3 0x00488300 ATL::AtlThrow (AtlThrowImpl)
// FUNCTION: SH3 0x004883c0 ATL::_AtlGetStringResourceImage
// FUNCTION: SH3 0x00488420 ATL::AtlFindStringResourceInstance

// ---------------------------------------------------------------- page

// The Ubi.com game object of the session: INetGame (NetSettings.h).












#define ComGame() GetSessionGame()

extern CIniFile g_MainCfg;                                                      // Main.cpp, 0x544698



// FUNCTION: SH3 0x00488270
CPageComMain::CPageComMain(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x29000000)
{
    m_escPage = 0x50000000;
    m_closeOnFadeOut = true;
    m_loginGroup = 0;
    m_accountGroup = 0;
    m_state = 0;
    m_confirm[0] = 0;
    m_remember = true;
    m_disconnect = true;
}




// Page opened: shows the Ubi.com status line and starts on the login form.
// FUNCTION: SH3 0x00488330
void CPageComMain::ResetAlpha()
{
    MenuPage::ResetAlpha();
    Show(true, 0.001f, true);
    ((MenuItem*)FindComObject(0x3c000000))->ResetAlpha();
    m_loginGroup->m_state = 0;
    m_accountGroup->m_state = 0;
    m_state = 0;
    m_disconnect = true;
    Message(BUTTON_RELEASED, 0x29000001, 0);
}

// FITTED (emission order): the ext headers behind ResetAlpha; their function count releases the string-resource helpers here
#include "PagesL_ext.h"
#include "PageStatus.h"
using namespace ATL;
// The original TU was compiled with /Ob2 (auto-inlining): atlcoll.h's out-of-class CAtlArray
// members (ctor, dtor, SetCount, CallConstructors/CallDestructors) are inlined into the
// atlrx.h code.  SH3/build.json "tu_options" compiles this TU /Ob2 /DSH3_COMMAIN_OB2; for an /Ob1
// build the same bodies are given here as explicit `inline` specializations (copied from atlcoll.h).
#ifndef SH3_COMMAIN_OB2
struct CAtlRegExpAccess : public CAtlRegExp<> { typedef INSTRUCTION Instruction; };
#pragma push_macro("new")
#undef new
#define SH3_ATLARRAY_INLINE(E) \
template<> inline CAtlArray< E >::CAtlArray() throw() : \
    m_pData(NULL), m_nSize(0), m_nMaxSize(0), m_nGrowBy(0) \
{ \
} \
template<> inline void CAtlArray< E >::CallConstructors(E* pElements, size_t nElements) \
{ \
    size_t iElement; \
    _ATLTRY \
    { \
        for (iElement = 0; iElement < nElements; iElement++) \
            ::new(pElements + iElement) E; \
    } \
    _ATLCATCHALL() \
    { \
        while (iElement > 0) { \
            iElement--; \
            pElements[iElement].~E(); \
        } \
        _ATLRETHROW; \
    } \
} \
template<> inline void CAtlArray< E >::CallDestructors(E* pElements, size_t nElements) throw() \
{ \
    (void)pElements; \
    for (size_t iElement = 0; iElement < nElements; iElement++) \
        pElements[iElement].~E(); \
} \
template<> inline CAtlArray< E >::~CAtlArray() throw() \
{ \
    if (m_pData != NULL) { \
        CallDestructors(m_pData, m_nSize); \
        free(m_pData); \
    } \
} \
template<> inline bool CAtlArray< E >::SetCount(size_t nNewSize, int nGrowBy) \
{ \
    if (nGrowBy != -1) \
        m_nGrowBy = nGrowBy; \
    if (nNewSize == 0) { \
        if (m_pData != NULL) { \
            CallDestructors(m_pData, m_nSize); \
            free(m_pData); \
            m_pData = NULL; \
        } \
        m_nSize = 0; \
        m_nMaxSize = 0; \
    } else if (nNewSize <= m_nMaxSize) { \
        if (nNewSize > m_nSize) \
            CallConstructors(m_pData + m_nSize, nNewSize - m_nSize); \
        else if (m_nSize > nNewSize) \
            CallDestructors(m_pData + nNewSize, m_nSize - nNewSize); \
        m_nSize = nNewSize; \
    } else { \
        bool bSuccess; \
        bSuccess = GrowBuffer(nNewSize); \
        if (!bSuccess) \
            return false; \
        CallConstructors(m_pData + m_nSize, nNewSize - m_nSize); \
        m_nSize = nNewSize; \
    } \
    return true; \
}
typedef void* SH3_PVOID;
typedef CAtlRegExpAccess::Instruction SH3_INSTRUCTION;
namespace ATL {
SH3_ATLARRAY_INLINE(SH3_PVOID)
SH3_ATLARRAY_INLINE(SH3_INSTRUCTION)
}
#undef SH3_ATLARRAY_INLINE
#pragma pop_macro("new")
#endif


// The account fields are stored crypted in data/user.dat: one random key byte, then the
// CCfgCrypt-encoded text.
// FUNCTION: SH3 0x004884a0
void DecodeField(char* out, char* in)
{
    if (!out)
        return;
    CCfgCrypt crypt;
    if (in && *in) {
        strcpy(out, in + 1);
        crypt.SetLastChar((unsigned char)in[0]);
        crypt.DecodeString(out);
    } else
        out[0] = 0;
}

// FUNCTION: SH3 0x00488520 ATL::CSimpleStringT<char>::ThrowMemoryException

// FUNCTION: SH3 0x00488560 CPageComMain::`scalar deleting destructor'

inline float RandomUnitL();         // defined after EncodeField (FITTED: defers EncodeField behind ??_G)

// Page closing.  Leaving the account form (states 3 and 7) only returns to the login form; a
// real exit logs out and shuts the multiplayer session down, unless the player went on to the
// lobby (m_disconnect false).
// FUNCTION: SH3 0x004885a0
void CPageComMain::Refresh()
{
    g_pGame->m_page2a->Close();
    INetGame* game = ComGame();
    if (m_disconnect && game)
        game->Logout(0);
    if (m_state == 7 || m_state == 3) {
        Message(BUTTON_RELEASED, 0x29000001, 0);
        return;
    }
    if (m_disconnect && game)
        GetMultiplayerMaster()->Shutdown();
    MenuPage::Refresh(); (void)&RandomUnitL;   // FITTED (no code): defers Refresh behind ??_G (sh3.exe: its PCH inlines)
    Show(false, 0.001f, true);
}

// The inverse of DecodeField: a random key byte, then the encoded copy of `in`.
// FUNCTION: SH3 0x004886a0
void EncodeField(char* out, char* in)
{
    if (!out)
        return;
    CCfgCrypt crypt;
    if (in) {
        out[0] = (char)(RandomUnitL() * 256.0);
        strcpy(out + 1, in);
        crypt.SetLastChar((unsigned char)out[0]);
        crypt.EncodeString(out + 1);
    } else
        out[0] = 0;
}

inline float RandomUnitL() { return (float)(Random32() * (1.0 / 4294967296.0)); }   // not static: no local copy

// The two records of user.dat (0x23 bytes in all): key byte + name, key byte + password.
struct CCryptName { char c[0x11]; };
struct CCryptPassword { char c[0x12]; };

// After the menus are loaded: loads the remembered login, binds the edit boxes of both forms to
// the account buffers (the password boxes masked, m_111), restricts the login name's characters
// and reads [Ubi.Com] RememberPassword from main.cfg.
// FUNCTION: SH3 0x00488cb0
void CPageComMain::SaveScrollOrigin()
{
    m_loginGroup = FindByID(0x29020000, 0, 0);
    m_accountGroup = FindByID(0x29010000, 0, 0);
    LoadSave(false);
    MenuEditBox* edit = (MenuEditBox*)FindByID(0x29020004, 0, 0);
    if (edit)
        edit->SetBuffer(m_acc.m_name, 0x10);
    edit = (MenuEditBox*)FindByID(0x29020003, 0, 0);
    if (edit)
        edit->SetBuffer(m_acc.m_password, 0x11);
    edit = (MenuEditBox*)FindByID(0x29010004, 0, 0);
    if (edit)
        edit->SetBuffer(m_newAcc.m_name, 0x10);
    edit = (MenuEditBox*)FindByID(0x29010003, 0, 0);
    if (edit)
        edit->SetBuffer(m_newAcc.m_password, 0x11);
    edit = (MenuEditBox*)FindByID(0x29010006, 0, 0);
    if (edit)
        edit->SetBuffer(m_confirm, 0x11);
    edit = (MenuEditBox*)FindByID(0x29010008, 0, 0);
    if (edit)
        edit->SetBuffer(m_newAcc.m_email, 0x81);
    edit = (MenuEditBox*)FindByID(0x29010003, 0, 0);
    if (edit)
        edit->m_111 = true;
    edit = (MenuEditBox*)FindByID(0x29010006, 0, 0);
    if (edit)
        edit->m_111 = true;
    edit = (MenuEditBox*)FindByID(0x29020003, 0, 0);
    if (edit)
        edit->m_111 = true;
    edit = (MenuEditBox*)FindByID(0x29020004, 0, 0);
    if (edit)
        edit->m_100 = (int)s_szLoginChars;
    m_remember = g_MainCfg.GetPrivateProfileYesNo(s_szUbiCom, "RememberPassword", m_remember);
    ((MenuCheckBox*)FindByID(0x29020005, 0, 0))->m_checked = m_remember;
    MenuGroup::SaveScrollOrigin();
}

// Per frame: the form state machine driven by the game service status (GetStatus): 0 logged
// out (leave the page), 2 a request finished (failed login: error box; account created or
// updated: error 666, back to the login form), 3 / 4 busy (status line texts), 6 logged in (from
// the login form: save the login and open Page ComLobby; from "edit account": show the account
// form filled in).
// FUNCTION: SH3 0x00488e90
void CPageComMain::Action(float dt)
{
    MenuPage::Action(dt);
    if (MenuItem::m_state != 1)
        return;
    MenuControl* login = (MenuControl*)FindByID(0x29000001, 0, 0);
    MenuControl* create = (MenuControl*)FindByID(0x29000002, 0, 0);
    MenuControl* edit = (MenuControl*)FindByID(0x29000003, 0, 0);
    if (m_state >= 6 && m_state <= 7) {
        login->m_focusable = 0;
        create->m_focusable = 0;
    } else {
        login->m_focusable = 1;
        create->m_focusable = 1;
    }
    edit->m_focusable = 1;
    INetGame* game = ComGame();
    if (!game)
        return;
    switch (game->GetStatus()) {
    case 0:
        m_disconnect = true;
        Open(m_escPage, 0);
        break;
    case 2:
        g_pGame->m_page2a->Close();
        if (m_state == 2 || m_state == 6) {
            m_state = 1;
            char* title = g_MenuStrings.GetString(0xbc2);
            g_pExitPrompt_r3->ShowOK(title, GetNetErrorText(game->GetError()));
        } else if (m_state == 4) {
            if (game->GetError() == 666) {
                m_acc = m_newAcc;
                Message(BUTTON_RELEASED, 0x29000001, 0);
                if (!g_pExitPrompt_r3->Ask("", g_MenuStrings.GetString(0xca0), 0))
                    Message(BUTTON_RELEASED, 0x29000023, 0);
            } else {
                ShowNetError(game->GetError());
                m_state = 3;
            }
        } else if (m_state == 7) {
            if (game->GetError() == 666) {
                m_acc = m_newAcc;
                Message(BUTTON_RELEASED, 0x29000001, 0);
                g_pExitPrompt_r3->ShowOK("", g_MenuStrings.GetString(0xc02));
            } else {
                ShowNetError(game->GetError());
                m_state = 6;
            }
        }
        break;
    case 6:
        g_pGame->m_page2a->Close();
        if (m_state == 2) {
            m_state = 1;
            m_disconnect = false;
            LoadSave(true);
            Open(0x2c000000, 0);
        } else if (m_state == 6) {
            m_loginGroup->m_state = 0;
            m_accountGroup->m_state = 1;
            strcpy(m_confirm, m_acc.m_password);
            m_state = 7;
        } else if (m_state == 8) {
            if (game->GetError() == 666) {
                game->Logout(0);
                Message(BUTTON_RELEASED, 0x29000001, 0);
                g_pExitPrompt_r3->ShowOK("", g_MenuStrings.GetString(0xc02));
            } else {
                ShowNetError(game->GetError());
                m_state = 6;
            }
        }
        break;
    case 3:
        g_pGame->m_page2a->SetStatusText(g_MenuStrings.GetString(0xcc9));
        break;
    case 4:
        g_pGame->m_page2a->SetStatusText(g_MenuStrings.GetString(0xcc8));
        break;
    }
    ((MenuControl*)FindByID(0x29010004, 0, 0))->m_focusable = m_state != 7;
}

// Defined after its callers SaveScrollOrigin and Action (FITTED definition order: they wait for it and
// come out in the second end sweep, after the first wave of ATL templates, as in sh3.exe).
// Reads or writes the remembered login.  The password is stored only when "remember password" is
// checked (else an empty record); a file of any other size than 0x23 bytes is ignored.
// FUNCTION: SH3 0x00488740
void CPageComMain::LoadSave(bool save)
{
    CCryptPassword password;
    int size;
    CCryptName name;
    char path[1284];
    sprintf(path, "%s/%s", GetDataPath(), s_szUserFile);
    if (save) {
        EncodeField(name.c, m_acc.m_name);
        WriteBinaryFile(path, name.c, 0x11, false);
        if (m_remember)
            EncodeField(password.c, m_acc.m_password);
        else {
            m_acc.m_password[0] = 0;
            password.c[0] = 0;
        }
        WriteBinaryFile(path, password.c, 0x12, true);
    } else {
        char* data = ReadBinaryFile(path, &size);
        if (data) {
            if (size == 0x23) {
                name = *(CCryptName*)data;
                STAB_DO(name.c[sizeof(name.c) - 1] = 0) DecodeField(m_acc.m_name, name.c);   // SH3A-29: the record terminated (16 bytes of text at most: m_name[0x10])
                password = *(CCryptPassword*)(data + 0x11);
                STAB_DO(password.c[sizeof(password.c) - 1] = 0) DecodeField(m_acc.m_password, password.c);   // SH3A-29: (17 bytes: m_password[0x11])
            }
            EngFree(data);
        }
    }
}

// ATL template code emitted by this TU (atlstr.h CStringT<char>, atlrx.h CAtlRegExp /
// CAtlREMatchContext, atlcoll.h CAtlArray), from the real ATL 7.1 headers:
// FUNCTION: SH3 0x00488530 ATL::CAtlArray<CAtlRegExp<>::INSTRUCTION>::operator[]
// FUNCTION: SH3 0x004888a0 ATL::CAtlRegExp<>::GetInstruction
// FUNCTION: SH3 0x004888d0 ATL::CAtlRegExp<>::FixupMatchContext
// FUNCTION: SH3 0x00488940 ATL::CAtlREMatchContext<>::Pop
// FUNCTION: SH3 0x00488970 ATL::CAtlRegExp<>::MatchToken
// FUNCTION: SH3 0x00488990 ATL::CSimpleStringT<char>::Empty
// FUNCTION: SH3 0x00488a00 ATL::CSimpleStringT<char>::Fork
// FUNCTION: SH3 0x00488a80 ATL::CSimpleStringT<char>::Reallocate
// FUNCTION: SH3 0x00488ab0 ATL::CAtlRegExp<>::ParseCharItem
// FUNCTION: SH3 0x00488b30 ATL::CAtlArray<CAtlRegExp<>::INSTRUCTION>::GrowBuffer
// FUNCTION: SH3 0x00488bf0 ATL::CAtlArray<void*>::GrowBuffer
// FUNCTION: SH3 0x00489280 ATL::CSimpleStringT<char>::~CSimpleStringT
// FUNCTION: SH3 0x004892a0 ATL::CAtlREMatchContext<>::Initialize
// FUNCTION: SH3 0x00489350 ATL::CSimpleStringT<char>::PrepareWrite2
// FUNCTION: SH3 0x004893a0 ATL::CAtlREMatchContext<>::~CAtlREMatchContext
// FUNCTION: SH3 0x004893e0 ATL::CAtlRegExp<>::AddInstruction
// FUNCTION: SH3 0x00489450 ATL::CAtlREMatchContext<>::Push(void*)
// FUNCTION: SH3 0x004894e0 ATL::CAtlRegExp<>::CParseState::Restore
// FUNCTION: SH3 0x00489540 ATL::CAtlRegExp<>::AddInstructions
// FUNCTION: SH3 0x004895b0 ATL::CAtlRegExp<>::Match
// FUNCTION: SH3 0x00489c80 ATL::CAtlRegExp<>::ParseAltE
// FUNCTION: SH3 0x00489e20 ATL::CAtlRegExp<>::ParseNot
// FUNCTION: SH3 0x0048a000 ATL::CAtlRegExp<>::ParseCharSet
// FUNCTION: SH3 0x0048a0f0 ATL::CAtlRegExp<>::ParseRE
// FUNCTION: SH3 0x0048a170 ATL::CStringT<char>::LoadString
// FUNCTION: SH3 0x0048a240 ATL::CSimpleStringT<char>::Append
// FUNCTION: SH3 0x0048a2d0 ATL::CSimpleStringT<char>::SetString
// FUNCTION: SH3 0x0048a380 ATL::CAtlRegExp<>::ParseArg
// FUNCTION: SH3 0x0048a4e0 ATL::CAtlRegExp<>::ParseGroup
// FUNCTION: SH3 0x0048a590 ATL::CAtlRegExp<>::ParseCharClass
// FUNCTION: SH3 0x0048a600 ATL::CAtlRegExp<>::Parse
// FUNCTION: SH3 0x0048a740 ATL::CAtlRegExp<>::ParseSE
// FUNCTION: SH3 0x0048a930 ATL::CAtlRegExp<>::ParseE
// FUNCTION: SH3 0x0048acf0 ATL::CAtlRegExp<>::ParseAbbrev
// FUNCTION: SH3 0x0048ad60 ATL::CSimpleStringT<char>::operator=
// FUNCTION: SH3 0x0048ada0 ATL::CSimpleStringT<char>::operator+=
// FUNCTION: SH3 0x0048ade0 ATL::CStringT<char>::CStringT(const char*)

// FITTED: import evidence (a function the linker discarded; sh3exe-link.md fableL3): three MSVCR71 imports that only discarded code references are first loaded among the game objects besides PageNetSession's; the IAT order fixes their number, not their names or this object.
int CM_NameLenW(wchar_t *d, const wchar_t *w) { wcscpy(d, w); _resetstkoflw(); return (int)wcslen(w); }

// The account form's rules (ATL regular expressions), each failure with its own message box:
// name: a letter, then at least two of letters, digits, '_', '.', '-'; shorter than 16;
// password: 6..16 characters of the same set with at least one letter and one digit, and not
// containing the name; e-mail: name@domain.tld form; the confirmation must equal the password.
// FUNCTION: SH3 0x0048ae60
#if _MSC_VER >= 1900   // VS2022: ATL 14 has no atlrx.h; ComAccountRules.h's checks accept exactly the strings of the
#include "ComAccountRules.h"   // ATL patterns of the VC7.1 version below (differential test: src/tests/SH3/run_com_rules.py)
bool CPageComMain::Validate()
{
    if (!ComNameRule(m_newAcc.m_name) || strlen(m_newAcc.m_name) >= 0x10) {
        g_pExitPrompt_r3->ShowOK("", GetNetErrorText(2));
        return false;
    }
    if (!ComPasswordRule(m_newAcc.m_password) || strlen(m_newAcc.m_password) >= 0x11 || strlen(m_newAcc.m_password) < 6) {
        g_pExitPrompt_r3->ShowOK("", GetNetErrorText(11));
        return false;
    }
    if (strstr(m_newAcc.m_password, m_newAcc.m_name)) {
        g_pExitPrompt_r3->ShowOK("", g_MenuStrings.GetString(0xca1));
        return false;
    }
    if (!ComEmailRule(m_newAcc.m_email)) {
        g_pExitPrompt_r3->ShowOK("", g_MenuStrings.GetString(0xcb4));
        return false;
    }
    if (strcmp(m_newAcc.m_password, m_confirm)) {
        ShowNetError(0x1392);
        m_confirm[0] = 0;
        return false;
    }
    return true;
}
#else
bool CPageComMain::Validate()
{
    CAtlRegExp<> regexp;
    CAtlREMatchContext<> mc;
    CStringA pattern("^{[a-zA-Z]");
    for (int i = 0; i < 2; i++)
        pattern += "[a-zA-Z0-9_\\.\\-]";
    pattern += "+}$";
    regexp.Parse(pattern);
    if (!regexp.Match(m_newAcc.m_name, &mc) || strlen(m_newAcc.m_name) >= 0x10) {
        g_pExitPrompt_r3->ShowOK("", GetNetErrorText(2));
        return false;
    }
    pattern = "^{[_\\.\\-]*(([0-9][0-9_\\.\\-]*[a-zA-Z])|([a-zA-Z][a-zA-Z_\\.\\-]*[0-9]))[a-zA-Z0-9_\\.\\-]*}$";
    regexp.Parse(pattern);
    if (!regexp.Match(m_newAcc.m_password, &mc) || strlen(m_newAcc.m_password) >= 0x11 || strlen(m_newAcc.m_password) < 6) {
        g_pExitPrompt_r3->ShowOK("", GetNetErrorText(11));
        return false;
    }
    if (strstr(m_newAcc.m_password, m_newAcc.m_name)) {
        g_pExitPrompt_r3->ShowOK("", g_MenuStrings.GetString(0xca1));
        return false;
    }
    pattern = "^{[a-zA-Z0-9]+([a-zA-Z0-9_\\.\\-]+)*}";
    pattern += "@{[a-zA-Z0-9]+((\\.|-)[a-zA-Z0-9]+)*}";
    pattern += "\\.{[a-zA-Z0-9]+}$";
    regexp.Parse(pattern);
    if (!regexp.Match(m_newAcc.m_email, &mc)) {
        g_pExitPrompt_r3->ShowOK("", g_MenuStrings.GetString(0xcb4));
        return false;
    }
    if (strcmp(m_newAcc.m_password, m_confirm)) {
        ShowNetError(0x1392);
        m_confirm[0] = 0;
        return false;
    }
    return true;
}
#endif

// Buttons: 0x29000023 OK (login, or create / update the account after Validate), 0x29000001
// show the login form, 0x29000002 new account form, 0x29000003 edit account (logs in first,
// then shows the account form), 0x2900001c back; check box 0x29020005 "remember password"
// (saved to main.cfg at once).
// FUNCTION: SH3 0x0048b240
int CPageComMain::Message(int msg, unsigned int a, unsigned int b)
{
    INetGame* game = ComGame();
    switch (msg) {
    case BUTTON_CHECKED:
        if (a == 0x29020005)
            m_remember = b != 0;
        g_MainCfg.SetPrivateProfileYesNo(s_szUbiCom, "RememberPassword", m_remember, 0);
        break;
    case BUTTON_RELEASED:
        switch (a) {
        case 0x29000023:
            if (!game)
                return 0;
            if (m_state == 1 || m_state == 5) {
                g_pGame->m_page2a->SetStatusTextID(0xcbc);
                m_state = m_state != 1 ? 6 : 2;
                if (game->GetStatus() == 2)
                    game->Login(m_acc.m_name, m_acc.m_password);
            }
            if (m_state == 7 && Validate()) {
                m_state = 8;
                g_pGame->m_page2a->SetStatusTextID(0xcc8);
                game->UpdateAccount(&m_newAcc);
            }
            if (m_state == 3 && Validate()) {
                m_state = 4;
                g_pGame->m_page2a->SetStatusTextID(0xcc9);
                game->CreateAccount(&m_newAcc);
            }
            break;
        case 0x29000001:
            m_loginGroup->m_state = 1;
            m_accountGroup->m_state = 0;
            m_state = 1;
            break;
        case 0x29000002:
            if (m_state == 1 || m_state == 5) {
                memset(&m_newAcc, 0, sizeof(m_newAcc));
                m_confirm[0] = 0;
                m_loginGroup->m_state = 0;
                m_accountGroup->m_state = 1;
                m_state = 3;
            }
            break;
        case 0x29000003:
            if (m_state == 1 || m_state == 3) {
                if (strcmp(m_newAcc.m_name, m_acc.m_name))
                    m_acc.m_email[0] = 0;
                m_newAcc = m_acc;
                strcpy(m_confirm, m_acc.m_password);
                m_loginGroup->m_state = 1;
                m_accountGroup->m_state = 0;
                if (game->GetStatus() == 2) {
                    g_pGame->m_page2a->SetStatusTextID(0xcbc);
                    game->Login(m_acc.m_name, m_acc.m_password);
                }
                m_state = 6;
            }
            break;
        case 0x2900001c:
            Open(m_escPage, 0);
            break;
        }
        break;
    }
    return MenuGroup::Message(msg, a, b);
}

// (operator new / delete: Kernel.h in the precompiled header; ??_G waits for ??3, whose IL comes at the TU end)
