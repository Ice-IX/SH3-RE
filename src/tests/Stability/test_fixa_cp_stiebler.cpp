// test_fixa_cp_stiebler.cpp -- round 2 slice fix_a, cp rows tycho.mouse_sensitivity and
// stiebler.helper.show_ok_dialog: CPStieblerCmd.cpp (the real TU, CP_ENABLED) included.
//  * cp::hooks::MouseScale(vanilla) (CGameInput::Update's CP_INPUT_MOUSE_SCALE): vanilla / MouseSlowdown when it is
//    above 1, else vanilla unchanged (1, 0, a negative value, 1.0 exactly);
//  * cp::stiebler::ShowOK(title, text): CPageMessage::ShowOK of the game's g_pExitPrompt_r3 with title and text,
//    nothing for a NULL / empty text or without the page.  The member ShowOK (sh3.exe 0x43dd20, the menu system)
//    is bound to a recording fake (thiscall = fastcall with the edx slot unused), g_pExitPrompt_r3 is this test's.
// LINK:
// INCLUDE: ../../lib/include MessageNet Menubase game Mission SH3 Utils Sim
#define CP_ENABLED
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CPStieblerCmd.cpp"
#include <stdio.h>
#include <string.h>

static int s_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_fail++; } } while (0)

CPageMessage *g_pExitPrompt_r3;
CommunityPatchOptions g_cp;
static int s_calls;
static void *s_this;
static char *s_title, *s_text;
extern "C" void __fastcall FxShowOK(void *self, void *, char *title, char *text)
{
    s_calls++;
    s_this = self;
    s_title = title;
    s_text = text;
}
#pragma comment(linker, "/alternatename:?ShowOK@CPageMessage@@QAEXPAD0@Z=@FxShowOK@16")

// STUBS BEGIN (build/fixa/krn/gen_stubs.py: the symbols the included TU refers to outside what the test reaches, bound to a zero block, never called)
extern "C" char fx_stub_block[0x10000] = { 0 };
extern "C" void *fx_stub_imp = fx_stub_block;
#pragma comment(linker, "/alternatename:?GetMenuStringA@@YAPADH@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?GetTimeComprManager@@YAPAVITimeComprManager@@XZ=_fx_stub_block")
#pragma comment(linker, "/alternatename:?MinimumTCOf@stiebler@cp@@YA_NPAM00M@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?MinuteOfDay@core@cp@@YAIXZ=_fx_stub_block")
#pragma comment(linker, "/alternatename:?RequestNewGrid@hooks@cp@@YAXXZ=_fx_stub_block")
#pragma comment(linker, "/alternatename:?SavedByUboatOf@stiebler@cp@@YA_NIM@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?ScuttleDueByMinuteOf@stiebler@cp@@YA_NIIH@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?ScuttleDueByTimeOf@stiebler@cp@@YA_NMH@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?ShowOK@CPageMessage@@QAEXPAD0@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?ShowRadioMessage@CRadioReports@@QAEXPAVCGameSim@@PAVCLogbook@@PAD_N22@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?StieblerSimOnEnterGame@hooks@cp@@YAXXZ=_fx_stub_block")
#pragma comment(linker, "/alternatename:?SurrenderCrewExcludedOf@stiebler@cp@@YA_N_NHDHHH@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?SurrenderExcludedOf@stiebler@cp@@YAH_NHH@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?SurvivorSplitOf@stiebler@cp@@YAXHHIPAH0@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?TimeCompr@core@cp@@YAPAVCTimeComprManager@@XZ=_fx_stub_block")
#pragma comment(linker, "/alternatename:?Toggle@CGuiDials@@QAE_NXZ=_fx_stub_block")
#pragma comment(linker, "/alternatename:?g_MenuInput@@3VCMenuInput@@A=_fx_stub_block")
#pragma comment(linker, "/alternatename:?g_cps@@3UCommunityPatchState@@A=_fx_stub_block")
#pragma comment(linker, "/alternatename:?g_crew@@3PAUSCrewRec@@A=_fx_stub_block")
#pragma comment(linker, "/alternatename:?g_pGuiDials@@3PAUCGuiDials@@A=_fx_stub_block")
#pragma comment(linker, "/alternatename:?g_pRadioReports@@3PAVCRadioReports@@A=_fx_stub_block")
#pragma comment(linker, "/alternatename:?g_pSim@@3PAVCGameSim@@A=_fx_stub_block")
#pragma comment(linker, "/alternatename:?s_current@CGameInfoTorpedo@@2PAV1@A=_fx_stub_block")
#pragma comment(linker, "/alternatename:__imp_?EngAlloc@@YAPAXIPBDH@Z=_fx_stub_imp")
#pragma comment(linker, "/alternatename:__imp_?EngFree@@YAXPAX@Z=_fx_stub_imp")
#pragma comment(linker, "/alternatename:__imp_?Random32@@YAIXZ=_fx_stub_imp")
// STUBS END

int main()
{
    // MouseScale
    const float v = 1.0f / 600.0f;
    g_cp.tycho.mouseSlowdown = 2.0f;
    CHECK(cp::hooks::MouseScale(v) == v / 2.0f);
    g_cp.tycho.mouseSlowdown = 4.0f;
    CHECK(cp::hooks::MouseScale(v) == v / 4.0f);
    g_cp.tycho.mouseSlowdown = 1.0f;
    CHECK(cp::hooks::MouseScale(v) == v);
    g_cp.tycho.mouseSlowdown = 0.0f;
    CHECK(cp::hooks::MouseScale(v) == v);
    g_cp.tycho.mouseSlowdown = -3.0f;
    CHECK(cp::hooks::MouseScale(v) == v);
    g_cp.tycho.mouseSlowdown = 1.5f;
    CHECK(cp::hooks::MouseScale(v) == v / 1.5f);

    // ShowOK
    char page[64];
    char text[] = "Scuttling charges set!", title[] = "T";
    g_pExitPrompt_r3 = 0;
    cp::stiebler::ShowOK(title, text);
    CHECK(s_calls == 0);                            // no page
    g_pExitPrompt_r3 = (CPageMessage *)page;
    cp::stiebler::ShowOK(title, 0);
    cp::stiebler::ShowOK(title, "");
    CHECK(s_calls == 0);                            // no text
    cp::stiebler::ShowOK(title, text);
    CHECK(s_calls == 1 && s_this == page && s_title == title && s_text == text);
    cp::stiebler::ShowOK(0, text);
    CHECK(s_calls == 2 && s_title == 0 && s_text == text);
    printf("test_fixa_cp_stiebler: %d failure(s)\n", s_fail);
    return s_fail != 0;
}
