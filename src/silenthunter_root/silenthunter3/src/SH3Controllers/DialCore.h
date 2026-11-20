// DialCore.h - FITTED: the part of "Gui\Dials.h" (__FILE__ "../Menu\Gui\Dials.h", EngAlloc
// line 153) that SH3Controllers.act's Dial.cpp compiles.  The act was built with an older
// Dials.h than sh3.exe's (src/Menu/Gui/Dials.h, other project): CDial is 0x48 bytes (no menu
// items) and has an inline constructor.  That header cannot be included here (it defines menu
// functions the act does not have), so this copy keeps only CDial and sets __FILE__/__LINE__
// with #line.  Bodies follow src/Menu/Gui/Dials.h.
#ifndef SH3CONTROLLERS_DIALCORE_H
#define SH3CONTROLLERS_DIALCORE_H
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "SH3CtlCommon.h"

#define DIAL_DEG2RAD    0.017453292f
#define DIAL_PI         3.1415925f
#define DIAL_2PI        6.283185f

#define DIAL_CIRCULAR       0x01
#define DIAL_DYNAMIC        0x02
#define DIAL_CMDONDRAG      0x04
#define DIAL_RELATIVEDRAG   0x08
#define DIAL_LOGARITHMIC    0x10

struct SDialSnd {
    int m_snd;                      // +0x00
    float m_val;                    // +0x04
};

// One dial (0x48 bytes in this version).
class CDial {
public:
    char* m_name;                   // +0x00
    float* m_value;                 // +0x04
    int m_cmd;                      // +0x08
    float m_min;                    // +0x0c
    float m_max;                    // +0x10
    float m_valMin;                 // +0x14
    float m_valMax;                 // +0x18
    unsigned int m_flags;           // +0x1c
    float m_logBase;                // +0x20
    float m_lastAngle;              // +0x24
    float m_lastVal;                // +0x28
    float m_sndAccum;               // +0x2c
    float m_sndStep;                // +0x30
    int m_sndCount;                 // +0x34
    int m_sndMax;                   // +0x38
    SDialSnd* m_snds;               // +0x3c
    float m_wrap;                   // +0x40
    bool m_dragging;                // +0x44

    CDial()
    {
        m_name = 0; m_value = 0; m_cmd = 0; m_valMin = 0; m_valMax = 1.0f; m_flags = DIAL_CIRCULAR;
        m_logBase = 0; m_min = 0; m_max = DIAL_2PI; m_wrap = 0; m_dragging = false; m_sndStep = 0;
        m_sndMax = 0; m_sndCount = 0; m_snds = 0; m_sndAccum = 0; m_lastVal = 0; m_lastAngle = 0;
    }
    __forceinline ~CDial() { delete[] m_name; delete[] m_snds; }   // FITTED __forceinline (the ??_G of Dial inlines it)
    void Init(char* name, float* value, int cmd, float min, float max, float valMin,
              float valMax, unsigned int flags, float logBase);
    float GetValue(int* snd);
    float SetAngle(float* angle, int* cmd, bool drag);
};

float DialLog(float x, float k); float DialExp(float x, float k);

#line 149 "../Menu\\Gui\\Dials.h"
void CDial::Init(char* name, float* value, int cmd, float min, float max, float valMin,
                 float valMax, unsigned int flags, float logBase)
{
    if (name && *name) {
        strcpy(m_name = new(__FILE__, __LINE__) char[strlen(name) + 1], name);

    } else m_name = 0;
    m_value = value; m_cmd = cmd;
    m_min = min; m_max = max;
    m_valMin = valMin; m_valMax = valMax;
    m_flags = flags; m_logBase = logBase;
    if (flags & DIAL_CIRCULAR) {
        min *= DIAL_DEG2RAD;
        m_min = min;
        m_max = max * DIAL_DEG2RAD;
        while (m_max < m_min) m_max += DIAL_2PI;
        m_wrap = min - (DIAL_2PI - (m_max - min)) * 0.5f;
    }
    m_dragging = false;
    if (value) m_lastVal = *value;
    m_sndAccum = 0;
}

#endif // SH3CONTROLLERS_DIALCORE_H
