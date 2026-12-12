// CPSim.h -- the community-patch features of SH3Sim.act (docs/community-patches/N2.md): the plugin halves of
// H.sie's internal / external torpedo reload, wolfpack sensor and battery drain, and of Stiebler's ship speed
// in wind and shallow-water asdic.  Each hooked function tests g_cpSim (our exe's interface, 0 with the Steam /
// vanilla exe) and calls a helper of CPSim.cpp (a plain, non-/GL TU: the helpers are ordinary cdecl functions
// that LTCG cannot inline).  The helpers test their own ini switch (CPPluginOptions); switch off they leave
// everything as the original has it.  Switch on they do what GWX's patched SH3Sim does.
// Three hooks whose arithmetic would otherwise pass through a double argument test their switch in the caller
// (which includes CPInterface.h) and keep the arithmetic there, so that switch off the original statement runs
// and switch on the value stays on the x87 stack as in GWX's caves: the two reload steps (SubTorpedoSys.cpp) and
// the battery drain (Submarine.cpp).  (Audit 2026-12-01, F-CORE-02.)
// The header carries no engine or windows.h types.
#ifndef SH3SIM_CPSIM_H
#define SH3SIM_CPSIM_H

struct CPInterface;
// Our exe's interface (CPFindInterface at DLL load), else 0.  The emulation harness sets it
// (re/experiments/cpdll/n2).
extern const CPInterface *g_cpSim;

// hsie.internal_reload, wpn_SubTorpedoSys::Reload, called only with InternalTorpedoReload on: true = the load
// is paused (the exe's wind test blocks, the boat of the torpedo system `sys` shallower than
// InternalReloadMinDepth): the caller then does not store the tube's new value (its `<= 0` test stays).
// Reports CPLiveState::intReloadState.
__declspec(noinline) bool CPSimIntReloadPaused(const void *sys);
// hsie.external_reload, Reload's best-slot loop: the slot's held marker and the transfer state for the exe.
__declspec(noinline) void CPSimExtReloadSlot(float *slot);
// hsie.external_reload, the chosen slot's step, called only with ExternalTorpedoReload on.  0 = the caller
// runs the normal step (*slot -= step and its `<= 0` test); 1 = handled, no completion (the exe's abort cancels
// the transfer: slot 0; bad weather holds it); 2 = handled, the transfer completes (bad weather, <= 25 % left).
__declspec(noinline) int CPSimExtReloadMode(float *slot);
// hsie.wolfpack_sensor, cmdr_AIFight::Detect: the sensor's base probability pr, or the wolfpack rule's value for
// the WP_Visual sensor (MaxRange 29999); `fight` is the cmdr_AIFight (its m_pGame, +0x48).
__declspec(noinline) float CPSimWolfpack(float pr, const float *maxRange, const void *target, float dist,
                                         const void *fight);
// (hsie.battery_min_drain, unit_Submarine::vf42: in the caller, Submarine.cpp.)
// stiebler.ship_speed_wind, unit_Ship::OrderPropeller: the ordered speed (m/s) in the wind.
__declspec(noinline) double CPSimShipSpeed(double v);
// stiebler.shallow_water_asdic, the obj_Sensor copy constructor: MinSurface for the sea depth.
__declspec(noinline) void CPSimAsdic(float *minSurface, const float *otherMinSurface);

#endif // SH3SIM_CPSIM_H
