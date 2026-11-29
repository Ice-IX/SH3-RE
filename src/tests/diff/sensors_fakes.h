// sensors_fakes.h - the state shared by the sensor-detection test (sensors_test.cpp) and the stand-ins of the
// sh3.exe functions that Sensors/Sensors.cpp calls (sensors_stubs.cpp).  STAGE3A_WORKPLAN "6.3b results", item 3.
// Both TUs are compiled twice, with Sensors.cpp's own sh3.exe settings under VC7.1 and under VS2022 (x_sensors.py).
#ifndef SH3_SENSORS_FAKES_H
#define SH3_SENSORS_FAKES_H

struct SnsUpdate {             // one CContactsManager::UpdateContact call
    unsigned time;
    float dirx, dirz;          // the direction vector it is given (obj + 0xf4), first and third element
    float a, b;                // its two float arguments (Detect passes the heading, then the speed)
    unsigned flags;            // the sensor flags seen
    int type, side, group;
};

struct SnsState {
    int mode;                  // RandomFloat: 0 = the search (call `searchK` returns `searchR`, every other +inf),
                               // 1 = the roll (call k returns rolls[k], 2.0 past the end)
    int searchK;
    float searchR;
    float rolls[8];
    int nCalls;                // RandomFloat calls since the reset
    float lo[8], hi[8];        // their arguments
    unsigned now;              // SecondsBetween's answer (the contact time base)
    void *contact;             // FindContact's answer
    int nUpd;
    SnsUpdate upd[4];
    float nightFog;            // cp::hooks::SensorNightFog(f) = f (H.sie night vision off: the default)
};

extern SnsState g_sns;
void SnsReset();

#endif
