// RandomTimes.h -- RandomTimes, shared by Mission.cpp and MissionObjects.cpp. Each file includes it where its own copy stood (every caller follows).
// Needs the file's own Random01 first.
#ifndef SIMDATA_RANDOMTIMES_H
#define SIMDATA_RANDOMTIMES_H

// A separate local keeps cl from folding 2^-32 into the scale factor.
static inline double RandomTimes(double k)
{
    double r = Random01();
    return r * k;
}

#endif
