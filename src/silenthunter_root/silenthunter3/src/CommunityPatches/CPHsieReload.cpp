// CPHsieReload.cpp -- H.sie V16B1 internal / external torpedo reload, exe parts (work package WP5,
// docs/community-patches/PLAN.md section 2; docs/community-patches/WP5.md): the dispatcher entries of
// hsie.internal_torpedo_reload (messages) and hsie.external_torpedo_reload (state machine).  The command
// lockout is CPHsieSensors.cpp's DiveCommandBlocked; the pure parts are in CPHsieSensorsCalc.cpp.
//
// The SH3Sim halves (pausing / holding the reload) are DLL code: with GWX's SH3Sim they report through
// CP_SHARED (TEMPORARY, GWX-DLL compatibility); with the Steam SH3Sim the events stay 0 and these
// features show nothing.
//
// Credit: H.sie (V16B1 hardcode fixes).  Re-implemented from the documented logic (docs/community-patches/
// INVENTORY.md "H.sie C" and DLL "hsie.internal_reload" / "hsie.external_reload"); no patch code is copied.
#ifdef CP_ENABLED
#include "../Kernel/Kernel.h"               // Random32
#include "CommunityPatches.h"
#include "GwxCompat.h"
#include "CPHooks.h"
#include "CPHsieCore.h"
#include "CPHsieSensors.h"

namespace
{
unsigned Random32Value()                    // the dive wait's roll: Kernel Random32, as the patch calls it
{
    return Random32();
}
}

namespace cp
{
namespace hooks
{

// H.sie V16B1: hsie.internal_torpedo_reload messages (dispatcher 0x6353ad)
void HsieInternalReloadMessages()
{
    if (!g_cp.hsie.internalTorpedoReload)
        return;
    CommunityPatchState::Hsie& s = g_cps.hsie;
    // TEMPORARY (GWX-DLL compatibility): GWX's SH3Sim reports the reload step in CP_SHARED.intReloadState
    // (0x63e158); remove when our own SH3Sim implements the internal reload half; see
    // docs/community-patches/PLAN.md
    s.intReloadNow = CP_SHARED.intReloadState;
    CP_SHARED.intReloadState = 0;
    int msg = hsie::InternalReloadMessageOf(s.intReloadNow, s.intReloadPrev);
    if (msg)
        core::Report(2, msg, 0.0f);         // 4827 sea too rough, dive deeper / 4826 reloading continues
    s.intReloadPrev = s.intReloadNow;
}

// H.sie V16B1: hsie.external_torpedo_reload state machine (dispatcher 0x63541b)
void HsieExternalReload()
{
    if (!g_cp.hsie.externalTorpedoReload)
        return;
    CommunityPatchState::Hsie& s = g_cps.hsie;
    // TEMPORARY (GWX-DLL compatibility): the state (0x63e140) and SH3Sim's event (0x63e144) are in CP_SHARED
    // because GWX's SH3Sim reads / writes them; remove when our own SH3Sim implements the external reload
    // half; see docs/community-patches/PLAN.md
    hsie::ExtReloadOut o = hsie::ExtReloadStepOf(&CP_SHARED.extReloadAbort, CP_SHARED.extTransferState,
                                                 &s.extDiveRequest, &s.extDiveWait, core::TimeCompr()->prevCompr,
                                                 Random32Value);
    if (o.cap)
        core::CapTelegraph(g_cp.hsie.extReloadSpeedCap);
    if (o.msg)
        core::Report(2, o.msg, o.value);    // 4819 reloading, 4820 reloaded, 4821 weather, 4822 alarm, 4824 dive
    CP_SHARED.extTransferState = 0;
}

} // namespace hooks
} // namespace cp
#endif
