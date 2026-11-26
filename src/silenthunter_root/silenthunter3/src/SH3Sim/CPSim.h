// CPSim.h -- the community-patch features of SH3Sim.act (docs/community-patches/N2.md): the plugin halves of
// H.sie's internal / external torpedo reload, wolfpack sensor and battery drain, and of Stiebler's ship speed
// in wind and shallow-water asdic.  Each hooked function tests g_cpSim (our exe's interface, 0 with the Steam /
// vanilla exe) and calls a helper of CPSim.cpp (a plain, non-/GL TU: the helpers are ordinary cdecl functions
// that LTCG cannot inline).  The helpers test their own ini switch (CPPluginOptions); switch off they leave
// everything as the original has it.  Switch on they do what GWX's patched SH3Sim does.
// The header carries no engine or windows.h types, so that the hooked TUs need nothing else.
#ifndef SH3SIM_CPSIM_H
#define SH3SIM_CPSIM_H

struct CPInterface;
// Our exe's interface (CPFindInterface at DLL load), else 0.  The emulation harness sets it
// (re/experiments/cpdll/n2).
extern const CPInterface *g_cpSim;

// hsie.internal_reload, wpn_SubTorpedoSys::Reload: the tube's step (*remaining -= dec; the original's
// `TUBE_F(t, 0x28) -= ...` and its `<= 0` test of the new value): true = the load completes.  A paused load
// (InternalTorpedoReload on, the exe's wind test blocks, the boat of the torpedo system `sys` shallower than
// InternalReloadMinDepth) does not store the new value; reports CPLiveState::intReloadState.  (The callers pass
// their `this`: a field is read only when the feature needs it, so the switched-off path reads what the
// original reads.)
__declspec(noinline) bool CPSimIntReloadStep(float *remaining, double dec, const void *sys);
// hsie.external_reload, Reload's best-slot loop: the slot's held marker and the transfer state for the exe.
__declspec(noinline) void CPSimExtReloadSlot(float *slot);
// hsie.external_reload, the chosen slot's step (*slot -= dec and its `<= 0` test): true = the transfer
// completes.  The exe's abort cancels it (0, no completion), bad weather holds or completes it.
__declspec(noinline) bool CPSimExtReloadStep(float *slot, double dec);
// hsie.wolfpack_sensor, cmdr_AIFight::Detect: the sensor's base probability pr, or the wolfpack rule's value for
// the WP_Visual sensor (MaxRange 29999); `fight` is the cmdr_AIFight (its m_pGame, +0x48).
__declspec(noinline) float CPSimWolfpack(float pr, const float *maxRange, const void *target, float dist,
                                         const void *fight);
// hsie.battery_min_drain, unit_Submarine::vf42: the electric motors' new drain.
__declspec(noinline) double CPSimBattery(double drain);
// stiebler.ship_speed_wind, unit_Ship::vf41: the ordered speed (m/s) in the wind.
__declspec(noinline) double CPSimShipSpeed(double v);
// stiebler.shallow_water_asdic, the obj_Sensor copy constructor: MinSurface for the sea depth.
__declspec(noinline) void CPSimAsdic(float *minSurface, const float *otherMinSurface);

#endif // SH3SIM_CPSIM_H
