// CPHsieRadio.cpp -- H.sie V16B1 radio features (work package WP6, docs/community-patches/PLAN.md section 2):
// hsie.bdu_messages (with stiebler.bdu_message_improvement as an option); the hook Menu/RadioReports.cpp
// calls in CRadioReports::Update, the game data it reads, and WP6's per-scene reset.  The computation is
// cp::radio::BdUReplyOf (CPHsieRadioCalc.cpp).
//
// Credits: H.sie (V16B1 "BDU Messages") and Stiebler (4C "BdU message improvement").  Re-implemented from the
// documented logic (docs/community-patches/INVENTORY.md "H.sie B"); no patch code is copied.
#ifdef CP_ENABLED
#include <windows.h>
#include "../Kernel/Kernel.h"               // Random32, sRuntimeInstance
#include "../Menu/Gui/GuiDials.h"
#include "CommunityPatches.h"
#include "CPHooks.h"
#include "CPHsieCore.h"
#include "CPHsieRadio.h"

class CMenuStrings { public: virtual char* GetString(int i); };   // Menubase/menuruntime.h
extern CMenuStrings g_MenuStrings;          // 0x566058 (menubase.cpp)

namespace
{
// CGameSim (game/scene.h): the player's unit object at +0x7f8.
struct CpRadioSimView { char _pad[0x7f8]; sRuntimeInstance* m_player; };
// SHullInfo (game/gameinfo_decls.h), the player unit's controller 0x3420f55b.
struct CpHullView { char _pad[0xb4]; float m_maxHull; float m_hull; };
// The player boat (g_pGuiDials->m_4; Menu/Gui/Dials.cpp SDialsSub): fuel = m_360 / m_358 (Dials slot 34).
struct CpFuelView { char _pad[0x358]; double m_358; double m_360; };

unsigned RawRandom(void*) { return Random32(); }
unsigned BelowRandom(void*, int n) { return cp::core::Random(n); }

// H.sie V16B1: the hull test of the BdU answer (< 50 %, NaN counts as low).  H.sie reaches the hull through
// the engine scene's first controller; this is the player unit's hull controller, which CGameInfo::UpdateHull
// reads (INVENTORY).  A missing object counts as "not low" (the patch would have faulted).
bool HullLow(void* sim)
{
    CpRadioSimView* s = (CpRadioSimView*)sim;
    if (!s || !s->m_player)
        return false;
    CpHullView* h = (CpHullView*)s->m_player->FindSubObjectByID(0, 0x3420f55b, 0);
    if (!h)
        return false;
    return !(h->m_hull / h->m_maxHull >= 0.5f);
}

// H.sie V16B1: the fuel test (< 1/3 of the tank, NaN counts as low).
bool FuelLow()
{
    if (!g_pGuiDials || !g_pGuiDials->m_4)
        return false;
    CpFuelView* f = (CpFuelView*)g_pGuiDials->m_4;
    return !(f->m_360 / f->m_358 >= (double)0.333333f);
}
}

namespace cp
{
namespace radio
{
bool MenuStringExists(int id)
{
    return g_MenuStrings.GetString(id) != 0;
}
} // namespace radio

namespace hooks
{

// H.sie V16B1: hsie.bdu_messages (CRadioReports::Update's patrol-report answer, hook 0x491ba7).
int BdUReply(int id, void* sim, int neutral, int allied, int axis)
{
    if (!g_cp.hsie.bduMessages || (id != 0x1065 && id != 0x1066))
        return id;
    radio::BdUInput in;
    in.id = id;
    in.neutral = neutral;
    in.allied = allied;
    in.axis = axis;
    in.hullLow = HullLow(sim);
    in.fuelLow = FuelLow();
    // Stiebler 4C: stiebler.bdu_message_improvement (patch-time code in the patch, an option here)
    in.stiebler = g_cp.stiebler.bduMessageImprovement;
    in.hullMessageId = g_cp.hsie.bduHullMessageId;
    RadioRng rng = { RawRandom, BelowRandom, 0 };
    int r = radio::BdUReplyOf(in, &core::Saved()->bduLastTonnage, rng);
    // Fix (FixBdUHullMessage): Stiebler's damaged-hull answer 4834 is missing from GWX's menu file (an empty
    // message); fall back to "start return" when the configured string is empty.
    if (r == in.hullMessageId && r != 4837 && in.stiebler && g_cp.hsie.fixBdUHullMessage) {
        const char* s = g_MenuStrings.GetString(r);
        if (!s || !*s)
            r = 4837;
    }
    // A menu file without H.sie's strings (e.g. the stock one): GetString(r) would be 0, which the caller
    // passes to ShowRadioMessage; keep the vanilla answer then.
    if (!radio::MenuStringExists(r))
        return id;
    return r;
}

// WP6's per-scene state: none of its own (the wolfpack's volatile fields are g_cps.hsie's, zeroed by
// SceneLoad as H.sie's LoadScene cave did).
void RadioOnSceneLoad() {}

} // namespace hooks
} // namespace cp
#endif
