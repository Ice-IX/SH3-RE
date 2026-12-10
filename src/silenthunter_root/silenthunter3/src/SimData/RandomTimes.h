// RandomTimes.h -- Random01 and RandomTimes (double), shared by Mission.cpp and MissionObjects.cpp.  Each file includes
// it where its own copies stood (every caller follows).  Needs Random32 (Kernel.h) first.
#ifndef SIMDATA_RANDOMTIMES_H
#define SIMDATA_RANDOMTIMES_H

static inline double Random01()
{
    return Random32() * (1.0 / 4294967296.0);
}

// A separate local keeps cl from folding 2^-32 into the scale factor.
static inline double RandomTimes(double k)
{
    double r = Random01();
    return r * k;
}

#endif
