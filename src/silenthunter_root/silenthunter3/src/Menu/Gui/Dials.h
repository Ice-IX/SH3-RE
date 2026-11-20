// Dials.h -- the gui dials (data/menu/cfg/Dials.cfg): rotating or sliding menu bitmaps
// bound to a game value (speed, depth, heading...), optionally draggable with the mouse to
// send a command.  Included as "Gui\Dials.h" through /I ../Menu, which gives the original
// __FILE__ string "../Menu\Gui\Dials.h" (0x528e88, EngAlloc lines 153 and 221).
// The member functions are defined here (sh3.exe 0x4a1080-0x4a167f); only Dials.cpp
// includes this header.  Names are reconstructed.
#pragma once

#include <stdlib.h>
#include <math.h>
#include "../Kernel/Kernel.h"
#include "menucontrols.h"           // ../Menubase/ via /I

class SH3Commands {
public:
    static bool PostCommand(int cmd, int p1, int p2, int p3);  // 0x50f780
    static int GetCommandID(const char* name);                  // 0x50f1c0
    static int GetCommandMask(const char* names, char separator);   // 0x50f2b0
};

#define DIAL_DEG2RAD    0.017453292f
#define DIAL_PI         3.1415925f
#define DIAL_2PI        6.283185f

// Dial flags (cfg keys)
#define DIAL_CIRCULAR       0x01    // "Circular": the bitmap rotates (angles in degrees)
#define DIAL_DYNAMIC        0x02    // "Dynamic": NewVal follows CrtVal
#define DIAL_CMDONDRAG      0x04    // "CmdOnDrag": send the command while dragging
#define DIAL_RELATIVEDRAG   0x08    // "RelativeDrag": dragging moves relative to the value
#define DIAL_LOGARITHMIC    0x10    // "Logarithmic"

// The dials controller of the game (slot 14 receives the value table, slot 16 the
// extra values).
struct IDialsCtl {
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07();
    virtual void _v08(); virtual void _v09(); virtual void _v10(); virtual void _v11();
    virtual void _v12(); virtual void _v13();
    virtual void SetValues(float* values, int (*getID)(const char* name));   // 0x38
    virtual void _v15();
    virtual void SetExtra(float* values);                                     // 0x40
};

struct SDialSnd {
    int m_snd;                      // +0x00 sound id
    float m_val;                    // +0x04 value up to which the sound is used
};

// One dial (0x54 bytes).
class CDial {
public:
    char* m_name;                   // +0x00
    float* m_value;                 // +0x04 the value shown (in CGuiDials::m_values)
    int m_cmd;                      // +0x08 command sent when dragged
    float m_min;                    // +0x0c dial position range
    float m_max;                    // +0x10
    float m_valMin;                 // +0x14 value range
    float m_valMax;                 // +0x18
    unsigned int m_flags;           // +0x1c DIAL_*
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
    MenuItem* m_dial;               // +0x48 "Dial": hit-tested control
    MenuItem* m_crt;                // +0x4c "CrtVal": the needle
    MenuItem* m_new;                // +0x50 "NewVal": the dragged needle

    CDial();
    ~CDial() { delete[] m_name; delete[] m_snds; }
    void Init(char* name, float* value, int cmd, float min, float max, float valMin,
              float valMax, unsigned int flags, float logBase);
    float GetValue(int* snd);
    float SetAngle(float* angle, int* cmd, bool drag);
    void SetSounds(int n, float step);
    void AddSound(float val, int snd);
    void Load(float* values, int index, CIniFile* ini);
    void HandleMouse();
    void Update(unsigned int pageID, bool mouse);
};

#include "GuiDials.h"



















float DialLog(float x, float k); inline float DialExp(float x, float k);

bool CGuiDials::Toggle()
{
    if (m_144)
        m_144 = false;
    else if (m_140 != 0.0f)
        m_140 = 0.0f;
    else
        m_144 = true;
    return m_144;
}

void CGuiDials::Reset(unsigned int pageID)
{
    for (int i = 0; i < m_count; i++) {
        CDial* d = &m_dials[i];
        if (d->m_dial && (d->m_dial->ID[0] & 0xff000000) == pageID)
            d->m_dial->m_state = 1;
        if (d->m_crt && (d->m_crt->ID[0] & 0xff000000) == pageID)
            d->m_crt->m_state = 1;
        if (d->m_new && (d->m_new->ID[0] & 0xff000000) == pageID)
            d->m_new->m_state = 0;
    }
}

float DialLog(float x, float k)
{
    x = __max(__min(x, 1.0f), 0.0f);
    if (!(k <= 0.0f))
        x = (float)(log(x * k + 1.0f) / log(k + 1.0f));
    return x;
}

float DialExp(float x, float k)
{
    x = __max(__min(x, 1.0f), 0.0f);
    if (!(k <= 0.0f))
        x = (float)((exp(log(k + 1.0f) * x) - 1.0f) / k);
    return x;
}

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

float CDial::GetValue(int* snd)
{
    if (!m_value) return 0.0f;
    if (snd && m_sndCount && m_sndStep > 0.0f) {
        m_sndAccum += (m_lastVal - *m_value) / m_sndStep;
        m_lastVal = *m_value;
        *snd = -1;
        if (fabs(m_sndAccum) >= 1.0f) {
            for (int i = 0; i < m_sndCount; i++) {
                *snd = m_snds[i].m_snd;
                if (*m_value < m_snds[i].m_val) break;
            }
            m_sndAccum -= (int)m_sndAccum;
        }
    }
    float t = (*m_value - m_valMin) / (m_valMax - m_valMin);
    t = __max(0.0f, __min(1.0f, t));
    if (m_flags & DIAL_LOGARITHMIC) t = DialLog(t, m_logBase);
    float mn = m_min; return mn + (m_max - mn) * t;
}

float CDial::SetAngle(float* angle, int* cmd, bool drag)
{
    float d = *angle - m_lastAngle;
    m_lastAngle = *angle;
    if (m_flags & DIAL_RELATIVEDRAG) {
        if (drag && !m_dragging) d = 0;
        else if ((m_flags & DIAL_CIRCULAR) && fabs(d) > DIAL_PI)
            d -= (d < 0.0f ? -1 : 1) * 2 * DIAL_PI;
        *angle = GetValue(0) + d;
    }
    if ((m_flags & DIAL_CIRCULAR) && *angle < m_wrap) *angle += DIAL_2PI;
    *angle = __min(__max(*angle, m_min), m_max);
    unsigned int flags = m_flags;
    float t = (*angle - m_min) / (m_max - m_min);
    if (flags & DIAL_LOGARITHMIC) t = DialExp(t, m_logBase);
    m_dragging = drag;
    float mn = m_valMin;
    float v = mn + (m_valMax - mn) * t;
    *cmd = drag && !(flags & DIAL_CMDONDRAG) ? 0 : m_cmd;

    return v;
}

void CDial::SetSounds(int n, float step)
{
    m_sndCount = 0;
    m_sndMax = n;
    delete[] m_snds;
    if (n > 0) m_snds = new(__FILE__, __LINE__) SDialSnd[m_sndMax];
    else {
        m_sndMax = 0;
        m_snds = 0;
    }
    for (int i = 0; i < m_sndMax; i++) {
        m_snds[i].m_val = 0;
        m_snds[i].m_snd = -1;
    }
    m_sndStep = step;
}

void CDial::AddSound(float val, int snd)
{
    if (m_sndCount < m_sndMax) {
        m_sndCount++;
        int i;
        for (i = m_sndCount - 1; i > 0 && val < m_snds[i - 1].m_val; i--)
            m_snds[i] = m_snds[i - 1];
        m_snds[i].m_val = val;
        m_snds[i].m_snd = snd;
    }
}
