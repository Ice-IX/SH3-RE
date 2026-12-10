// AngleBetween.h -- IsAngleBetween (degrees; the range may wrap through 0), shared by Menu/RadioReports.cpp,
// Mission/CrewAI.cpp.  Each file includes it where its own first copy stood (every call follows).  Needs nothing first.
#ifndef MISSION_ANGLEBETWEEN_H
#define MISSION_ANGLEBETWEEN_H

inline bool IsAngleBetween(float a, float from, float to)
{
    float x = a;
    float hi = to;
    if (to < from) {
        hi = to + 360.0f;
        if (a <= to)
            x = a + 360.0f;
    }
    return x >= from && x <= hi;
}

#endif
