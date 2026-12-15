// SimMath.h - small out-of-line math helpers shared by several objects (file, class and
// function names are ours).  re/archive/docs/sh3sim.md.
#ifndef SIM_SIMMATH_H
#define SIM_SIMMATH_H

// Wrap *v into [lo, hi) by whole periods (0x10008420, Ship.cpp; 24 callers).
void SimWrap(float *v, float lo, float hi);

// A uniform random number in [lo, hi) (0x1000e8a0, Cannon.cpp; hi when lo >= hi; 17 callers, inlined
// in 1.4b into the ammunition's Init/Hit).
float SimRandom(float lo, float hi);

// Move *v towards target by speed * dt (0x100084c0, Ship.cpp); false once it is there.
bool SimApproach(float *v, float target, float speed, float dt);

// The smaller of two values (0x10004360, Airplane.cpp; 4 callers in the AI commanders).
float SimMin(float a, float b);

// The arc sine clamped to [-1, 1] (0x1000e920, Cannon.cpp).
float SimAsin(float x);

// A point through a local transform (0x10002c10, Sim.cpp) and the position of an object's point in
// an ancestor's frame (0x10002b60, Sim.cpp).
void SimXformPt(Transform3D *t, float *p, float *out);
void SimPosIn(float *out, sObject *obj, sObject *anc, float *p);

#endif // SIM_SIMMATH_H
