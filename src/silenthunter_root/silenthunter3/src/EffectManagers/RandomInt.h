// RandomInt.h -- RandomInt: a random integer in [0, n), shared by EffectManagers/InteriorEffectsManager.cpp,
// EffectManagers/InteriorSMProxy.cpp.  Each file includes it where its own first copy stood (every call follows).
// Needs Random32 (Kernel.h) first.
#ifndef EFFECTMANAGERS_RANDOMINT_H
#define EFFECTMANAGERS_RANDOMINT_H

inline int RandomInt(int n) { return (int)(n * (Random32() * (1.0 / 4294967296.0))); }

#endif
