// Minimal in-process stand-ins for the engine DLL functions that menumanagers.cpp
// references, so that the reconstructed TU can be linked into a test executable.
// run_tests.py compiles everything with KERNEL_EXPORTS / FILEMANAGER_EXPORTS /
// UTILS_EXPORTS, so the engine declarations become local definitions supplied here.
#include <stdlib.h>
#include <string.h>
#include "../../silenthunter_root/silenthunter3/src/menubase/menuruntime.h"
#include "../../silenthunter_root/silenthunter3/src/game/font.h"     // CFont (CMenuFontList::Add)

// ---- Kernel: memory, messages
int g_StubAllocs;
void* EngAlloc(unsigned int size, char const*, int) { g_StubAllocs++; return malloc(size); }
void EngFree(void* p) { if (p) g_StubAllocs--; free(p); }
static void __cdecl StubWrite(char*) {}
void (__cdecl* WriteMessage)(char*) = StubWrite;

void* TestEngNew(unsigned int size, char const* f, int l) { return EngAlloc(size, f, l); }
extern "C" void menubase_test_unreachable() { abort(); }

// ---- Kernel: base classes (only what the vtables and ctors need; Kernel.h's client view
// defines sVirtual's ctor/dtor, ~sAutoList and sMaterial's ctor inline)
unsigned int sVirtual::GetClassID() { return 0; }
bool sVirtual::IsKindOf(unsigned int) { return false; }
int sVirtual::Message(int, unsigned int, unsigned int) { return 0; }
sAutoList::sAutoList(sAutoList** list) { next = 0; pprev = 0; if (list) Link(list); }
unsigned int sAutoList::GetClassID() { return 0; }
bool sAutoList::IsKindOf(unsigned int) { return false; }
sAutoList* sAutoList::SweepSubObjects(sVirtual*, unsigned int) { return 0; }
sRuntimeInstance::sRuntimeInstance(sRuntimeInstance** list) : sAutoList((sAutoList**)list) { ID[0] = ID[1] = 0; bindings = 0; }
sRuntimeInstance::sRuntimeInstance(sRuntimeInstance& o) : sAutoList(0) { ID[0] = o.ID[0]; ID[1] = o.ID[1]; bindings = 0; }
sRuntimeInstance::~sRuntimeInstance() {}
unsigned int sRuntimeInstance::GetClassID() { return 0; }
bool sRuntimeInstance::IsKindOf(unsigned int) { return false; }
sRuntimeInstance* sRuntimeInstance::Clone() { return 0; }
sRuntimeClass* sRuntimeInstance::GetRuntimeClass() { return 0; }
int sRuntimeInstance::Load(char*, int) { return 0; }
char* sRuntimeInstance::GetData(int, int*) { return 0; }
sRefTarget::sRefTarget(sRuntimeInstance** list) : sRuntimeInstance(list) { refcount = 0; name = 0; controllers = 0; subObjects = 0; }
sRefTarget::sRefTarget(sRefTarget& o) : sRuntimeInstance(o) { refcount = 0; name = 0; controllers = 0; subObjects = 0; }
sRefTarget::~sRefTarget() {}
unsigned int sRefTarget::GetClassID() { return 0; }
bool sRefTarget::IsKindOf(unsigned int) { return false; }
sAutoList* sRefTarget::SweepSubObjects(sVirtual*, unsigned int) { return 0; }
void sRefTarget::Action(float) {}
void sRefTarget::DeleteMe() { delete this; }
int g_StubMaterials;
sMaterial::sMaterial(sMaterial& o) : sRefTarget(o) { g_StubMaterials++; textures[0] = o.textures[0]; }
sMaterial::~sMaterial() { g_StubMaterials--; }
unsigned int sMaterial::GetClassID() { return 0; }
bool sMaterial::IsKindOf(unsigned int) { return false; }
sRuntimeInstance* sMaterial::Clone() { return 0; }

// ---- Kernel: input
bool sInput::EnableMouse(bool) { return false; }
bool sInput::IsMouseEnabled() { return false; }
void sInput::SetMouseSenzitivity(float, float) {}
sInput* sInput::Input;

// ---- FileManager: CIniFile backed by nothing (every lookup returns the default)
CCfgCrypt::CCfgCrypt() {}
CCfgCrypt::~CCfgCrypt() {}
CIniFile::CIniFile(char const*, bool) {}
CIniFile::~CIniFile() {}
void CIniFile::Empty() {}
bool CIniFile::DeleteSection(char const*) { return false; }
bool CIniFile::SectionExists(char const*) { return false; }
void CIniFile::AddNewSection(char const*) {}
bool CIniFile::EntryExists(char const*, char const*) { return false; }
bool CIniFile::DeleteEntry(char const*, char const*) { return false; }
bool CIniFile::GetPrivateProfileString(char const*, char const*, char const* d, char* o, unsigned short n)
{ strncpy(o, d, n); return false; }
char* CIniFile::GetPrivateProfileStringPtr(char const*, char const*, char* d) { return d; }
bool CIniFile::SetPrivateProfileString(char const*, char const*, char const*, char const*) { return false; }
int CIniFile::GetPrivateProfileInt(char const*, char const*, int d) { return d; }
bool CIniFile::SetPrivateProfileInt(char const*, char const*, int, char const*) { return false; }
float CIniFile::GetPrivateProfileFloat(char const*, char const*, float d) { return d; }
bool CIniFile::SetPrivateProfileFloat(char const*, char const*, float, char const*) { return false; }
double CIniFile::GetPrivateProfileDouble(char const*, char const*, double d) { return d; }
bool CIniFile::SetPrivateProfileDouble(char const*, char const*, double, char const*) { return false; }
bool CIniFile::GetPrivateProfileYesNo(char const*, char const*, bool d) { return d; }
bool CIniFile::SetPrivateProfileYesNo(char const*, char const*, bool, char const*) { return false; }
bool CIniFile::GetPrivateProfileBool(char const*, char const*, bool d) { return d; }
bool CIniFile::SetPrivateProfileBool(char const*, char const*, bool, char const*) { return false; }
char* CIniFile::GetPrivateProfileCommentPtr(char const*, char const*, char* d) { return d; }
bool CIniFile::CreateIniData(char const*) { return true; }
void CIniFile::Destroy() {}
sTexture* LoadTgaTexture(char*, unsigned int, unsigned int, char*) { return 0; }

// ---- Utils
char const* const GetLanguageStr(int) { return "English"; }

// ---- sh3.exe functions outside the menu library
int g_StubFonts;
// CMenuFontList::Add constructs the game's CFont (game/font.h; font.cpp in sh3.exe): a loaded stub font,
// counted like the MenuFont stand-ins below (the test checks that the list deletes every font it made)
CFontBase::~CFontBase() {}
int CFontBase::Render(sCamera*, float, float, float, float, char*, unsigned int, unsigned int, float, float, bool,
                      int*, int*, int) { return 0; }
void CFontBase::DrawString(sCamera*, float, float, char*, unsigned int, float, float, bool) {}
int CFontBase::GetLineHeight(float) { return 0; }
bool CFontBase::IsLoaded() { return m_loaded; }
CFont::CFont(char*) { g_StubFonts++; m_loaded = true; }
CFont::~CFont() { g_StubFonts--; }
void CFont::Reload(char*) {}
MenuFont::MenuFont(char*) { g_StubFonts++; }
MenuFont::~MenuFont() { g_StubFonts--; }
bool MenuFont::Load() { return true; }
int g_StubDraws;
void DrawMenuBitmap(sCamera*, sMaterial*, unsigned int, float, float, float, float,
                    float, float, float, float, float, float, float*, int) { g_StubDraws++; }
