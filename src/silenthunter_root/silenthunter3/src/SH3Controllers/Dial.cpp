// Dial.cpp - "Dial" (SH3Controllers.act, __FILE__ .\Dial.cpp; EngAlloc lines 27-34 must stay).
// CDial (DialCore.h, FITTED copy of the act's Gui\Dials.h) does the value/angle mapping; the
// game hands the value table and the command-name lookup to slot 14 (SetValues).
#include "Dial.h"
#include "../Stability/Stability.h"
// FUNCTION: SH3CONTROLLERS 0x100055c0
DialClass::DialClass()
{
    ExportClass("Dial", "Dial Action Controller.", (RuntimeCategory)1000,
// A Dial turns or slides its object (a needle, a handle) to show one value of the game's dial
// value table, and lets the player set it with the mouse.  Properties:
//   Type        which value (DIAL_DEPTH, DIAL_SPEED, ... the enum below; index into the table
//               the game hands over with SetValues)
//   Display     DIAL_CIRCULAR: rotate about the local X axis; DIAL_LINEAR: move along local Y
//   DispVal     min/max display position: degrees for circular dials, object units for
//               linear ones (offset by the object's initial height)
//   RealVal     the value range mapped onto DispVal (units of that value)
//   LogFactor   k > 0: logarithmic scale, position = log(1 + k t) / log(1 + k) of the linear
//               fraction t; 0: linear
//   Command     name of the game command sent when the player moves the dial (looked up
//               through the game's command-name function)
//   CmdOnDrag   send the command continuously while dragging (else on release)
//   RelativeDrag  dragging moves the dial relative to where it was grabbed
// Mouse input arrives as MSG_DIAL_MOUSE with a DialMouse (position 0..1 on the dial face).
// (The comment lines here pad the EngAlloc calls to their original lines 27-34.)
//
        new(__FILE__, __LINE__) CCopyProp("Type", "enum {DIAL_DEPTH=0, DIAL_SPEED, DIAL_PORT_ENGINE_RPM, DIAL_STARB_ENGINE_RPM, DIAL_THROTTLE, DIAL_RUDDER, DIAL_FORE_DIVEPL, DIAL_AFT_DIVEPL, DIAL_CLOCK_HOUR, DIAL_CLOCK_MINUTE, DIAL_WATER_LEVEL, DIAL_TRIM, DIAL_GYROCOMPASS, DIAL_CHRONO_SEC, DIAL_CHRONO_MIN, DIAL_SALVO_MODE, DIAL_TORP_DEPTH, DIAL_TORP_SPEED, DIAL_TORP_SPEED_IDX, DIAL_TORP_PISTOL, DIAL_TORP_STR_RUN, DIAL_TORP_2ND_GYROANGLE, DIAL_TORP_LEG, DIAL_TORP_PATTERN_ANGLE, DIAL_SOL_BEARING, DIAL_SOL_BEARING_10THS, DIAL_SOL_RANGE, DIAL_SOL_ANGONBOW, DIAL_SOL_SPEED, DIAL_SOL_GYROANGLE, DIAL_SOL_GYROANGLE_10THS, DIAL_TUBES_SINGLE_SEL, DIAL_TUBES_SALVO_SEL, DIAL_SPREAD_ANGLE, DIAL_FUEL, DIAL_COMPR_AIR, DIAL_BATTERIES, DIAL_FORE_BATTERIES, DIAL_AFT_BATTERIES, DIAL_CO2, DIAL_TORP_ESTIM_SEC, DIAL_TORP_ESTIM_MIN, DIAL_TGT_ANG_ON_BOW, DIAL_THROTTLE_PORT, DIAL_THROTTLE_STARB, DIAL_DEPTH_UNDER_SUB_KEEL, DIAL_DEPTH_UNDER_SUB_KEEL_10THS, DIAL_HYDROPHONE, DIAL_OPEN_TUBE1, DIAL_OPEN_TUBE2, DIAL_OPEN_TUBE3, DIAL_OPEN_TUBE4, DIAL_OPEN_TUBE5, DIAL_OPEN_TUBE6, DIAL_RADAR_ANGLE, DIAL_RADAR_ONOFF, DIAL_RADAR_SWEEP, DIAL_RADAR_RANGE, DIAL_RADAR_RNG_DIGIT1, DIAL_RADAR_RNG_DIGIT2, DIAL_RADAR_RNG_DIGIT3, DIAL_RADAR_RNG_DIGIT4, DIAL_DUMMY, DIAL_HYDROPHONE_VOL}", "Dial type", (void *)offsetof(Dial, m_nType), 4,
        new(__FILE__, __LINE__) CCopyProp("Display", "enum {DIAL_CIRCULAR=0, DIAL_LINEAR}", "Display mode", (void *)offsetof(Dial, m_nDisplay), 4,
        new(__FILE__, __LINE__) CCopyProp("DispVal", "struct {float MinDVal; float MaxDVal;}", "Min and max dial display values (in degrees for circular dials or engine units for linear dials)", (void *)offsetof(Dial, m_DispMin), 8,
        new(__FILE__, __LINE__) CCopyProp("RealVal", "struct {float MinRVal; float MaxRVal;}", "Min and max real values (in specific units)", (void *)offsetof(Dial, m_RealMin), 8,
        new(__FILE__, __LINE__) CCopyProp("LogFactor", "float", "Logarithmic factor. If zero then is a linear dial", (void *)offsetof(Dial, m_fLog), 4,
        new(__FILE__, __LINE__) CCopyProp("Command", "string", "Associated command", (void *)offsetof(Dial, m_Command), 0x40,
        new(__FILE__, __LINE__) CCopyProp("CmdOnDrag", "bool", "Command on drag", (void *)offsetof(Dial, m_bCmdOnDrag), 1,
        new(__FILE__, __LINE__) CCopyProp("RelativeDrag", "bool", "Relative dragging", (void *)offsetof(Dial, m_bRelDrag), 1, 0)))))))));
}
ENG_ASSERT_OFFSET(Dial, m_nType, 0x40);
ENG_ASSERT_OFFSET(Dial, m_nDisplay, 0x54);
ENG_ASSERT_OFFSET(Dial, m_DispMin, 0x44);
ENG_ASSERT_OFFSET(Dial, m_RealMin, 0x4c);
ENG_ASSERT_OFFSET(Dial, m_fLog, 0x58);
ENG_ASSERT_OFFSET(Dial, m_Command, 0x5c);
ENG_ASSERT_OFFSET(Dial, m_bCmdOnDrag, 0x9c);
ENG_ASSERT_OFFSET(Dial, m_bRelDrag, 0x9d);
DialClass g_DialClass;
float *g_pDialValues = 0;                         // 0x1001f308
int (*g_pDialGetCmdID)(const char *name) = 0;     // 0x1001f30c

// FUNCTION: SH3CONTROLLERS 0x10005830
sRuntimeClass *Dial::GetRuntimeClass() { return &g_DialClass; }

// FUNCTION: SH3CONTROLLERS 0x10005840
void Dial::SetValues(float *values, int (*getID)(const char *name))
{
    g_pDialValues = values;
    g_pDialGetCmdID = getID;
}

// FUNCTION: SH3CONTROLLERS 0x10005860
bool Dial::Setup()
{
    if (!g_pDialValues)
        return false;
    STAB_RETV(m_nType < 0 || m_nType >= 64, false) memcpy(m_Rot, &((sObject *)target)->local, sizeof(m_Rot));   // COL-99: Type outside the game table (CGuiDials::m_values[64]): dial inactive
//
    unsigned int flags = 0;
    if (m_fLog > 0)
        flags = DIAL_LOGARITHMIC;
    if (m_bCmdOnDrag)
        flags |= DIAL_CMDONDRAG;
    if (m_bRelDrag)
        flags |= DIAL_RELATIVEDRAG;
    switch (m_nDisplay) {
    case 0:
        m_Dial.Init(m_Command, g_pDialValues + m_nType, g_pDialGetCmdID ? g_pDialGetCmdID(m_Command) : 0,
                    m_DispMin, m_DispMax, m_RealMin, m_RealMax, flags | DIAL_CIRCULAR, m_fLog);
        break;
    case 1:
        m_Dial.Init(m_Command, g_pDialValues + m_nType, g_pDialGetCmdID ? g_pDialGetCmdID(m_Command) : 0,
                    m_DispMin + ((sObject *)target)->local.t[1], m_DispMax + ((sObject *)target)->local.t[1],
                    m_RealMin, m_RealMax, flags, m_fLog);
        break;
    }
    return true;
}

// FUNCTION: SH3CONTROLLERS 0x10005960
float DialLog(float x, float k)
{
    x = __max(__min(x, 1.0f), 0.0f);
    if (!(k <= 0.0f))
        x = (float)(log(x * k + 1.0f) / log(k + 1.0f));
    return x;
}

// FUNCTION: SH3CONTROLLERS 0x100059e0
float DialExp(float x, float k)
{
    x = __max(__min(x, 1.0f), 0.0f);
    if (!(k <= 0.0f))
        x = (float)((exp(log(k + 1.0f) * x) - 1.0f) / k);
    return x;
}

// FUNCTION: SH3CONTROLLERS 0x10005a70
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
    float t = STAB_SEL(m_valMax != m_valMin || *m_value != m_valMin ? (*m_value - m_valMin) / (m_valMax - m_valMin) : 0.0f, (*m_value - m_valMin) / (m_valMax - m_valMin));   // COL-99: 0 / 0 (the minimum of an empty range): the minimum, not NaN; other values of an empty range give +-inf, clamped to 1 / 0 as the original
    t = __max(0.0f, __min(1.0f, t));
    if (m_flags & DIAL_LOGARITHMIC) t = DialLog(t, m_logBase);
    float mn = m_min; return mn + (m_max - mn) * t;
}

// FUNCTION: SH3CONTROLLERS 0x10005ba0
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
    float t = STAB_SEL(m_max != m_min ? (*angle - m_min) / (m_max - m_min) : 0.0f, (*angle - m_min) / (m_max - m_min));   // COL-99
    if (flags & DIAL_LOGARITHMIC) t = DialExp(t, m_logBase);
    m_dragging = drag;
    float mn = m_valMin;
    float v = mn + (m_valMax - mn) * t;
    if (drag && !(flags & DIAL_CMDONDRAG)) *cmd = 0;
    else *cmd = m_cmd;
    return v;
}

// FUNCTION: SH3CONTROLLERS 0x10005cf0
Dial::Dial(sRuntimeInstance **list, unsigned int id) : sController(list)
{
    m_nType = 0;
    m_nDisplay = 0;
    m_DispMin = 0;
    m_DispMax = 360.0f;
    m_RealMin = 0;
    m_RealMax = 1.0f;
    m_fLog = 0;
    m_Command[0] = 0;
    m_bCmdOnDrag = false;
    m_bRelDrag = false;
    m_bInit = false;
}

// FUNCTION: SH3CONTROLLERS 0x10005e00
Dial::Dial(Dial &other) : sController(other)
{
    m_nType = other.m_nType;
    m_nDisplay = other.m_nDisplay;
    m_DispMin = other.m_DispMin;
    m_DispMax = other.m_DispMax;
    m_RealMin = other.m_RealMin;
    m_RealMax = other.m_RealMax;
    m_fLog = other.m_fLog;
    strcpy(m_Command, other.m_Command);
    m_bCmdOnDrag = other.m_bCmdOnDrag;
    m_bRelDrag = other.m_bRelDrag;
    m_bInit = false;
}

// FUNCTION: SH3CONTROLLERS 0x10005f00
void Dial::Action(float dt)
{
    if (!m_bInit)
        m_bInit = Setup();
    sObject *obj = (sObject *)target;
    if (obj && m_Dial.m_value) {
        float v = m_Dial.GetValue(0);
        switch (m_nDisplay) {
        case 0:
            memcpy(obj->local.m, m_Rot, sizeof(m_Rot));
            obj->local.Rotate(0, -v, 1);
            break;
        case 1:
            obj->local.t[1] = v;
            break;
        }
        obj->local.flag = true;
    }
}

// FUNCTION: SH3CONTROLLERS 0x10005f90
int Dial::Message(int msg, unsigned int a, unsigned int b)
{
    if (msg == (int)MSG_DIAL_MOUSE) {
        DialMouse *m = (DialMouse *)a;
        m->cmd = 0;
        if (m_Dial.m_value) {
            float angle = 0;
            switch (m_nDisplay) {
            case 0:
                angle = -(float)atan2(-(m->x - 0.5f), m->y - 0.5f);
                break;
            case 1:
                angle = m->y;
                break;
            }
            m->value = m_Dial.SetAngle(&angle, &m->cmd, m->drag);
            if (m->cmd)
                return 1;
        }
    }
    return 0;
}


// Header (Dial.h, DialCore.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x100054c0
// CDial::Init
// FUNCTION: SH3CONTROLLERS 0x10005dc0
// Dial::GetClassID (folded with DialClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10005dd0
// Dial::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10006020
// Dial::Clone
// FUNCTION: SH3CONTROLLERS 0x10006050
// DialClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x10006090
// Dial::`scalar deleting destructor'
