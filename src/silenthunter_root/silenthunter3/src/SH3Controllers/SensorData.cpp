// SensorData.cpp - "SensorData" (CSensorData render controller: a sensor's parameters and its sweep
// over the bearing sectors) and "SensorStation" (CSensorStation: removes its object when no sensor of
// its type exists) (SH3Controllers.act, __FILE__ .\SensorData.cpp; the props of CSensorData are on
// lines 64-85, SensorStation's on 437; EngAlloc lines 162 and 169).  Class ids from the export names
// (TRuntime<CSensorData, -0x20D7B873, ...>, TRuntime<CSensorStation, -0x39B559E9, ...>).  Member
// names other than the property names are ours; the classes are defined after the property lists
// (their in-class constructors are emitted at the end of the TU, as in the original).
#include "SH3CtlCommon.h"
#include "../Utils/TRuntime.h"
#include <math.h>
#include "../Stability/Stability.h"
class CSensorData;
class CSensorStation;
typedef TRuntime<CSensorData, (int)0xDF28478D, sRenderController, CRuntimeProps> SensorDataBase;
typedef TRuntime<CSensorStation, (int)0xC64AA617, sController, CRuntimeProps> SensorStationBase;

STAB_SWITCH(FixSensorStationCount, 1)

int g_nSensors[6];                  // 0x1001f670  sensors per type (indexed by the type mask, sic)

// COL-62: whole multiples M = 360 * 16^k off r while r > C (C = M + 360 as a float: r - M stays positive) or r < -M, the
// same simple loops as the original's (r stays in its x87 register, each step exact below 2^66): 1.4b's value, faster
#define WRAP_RED(M, C) while (r > C) r -= M; while (r < -M) r += M;
// FUNCTION: SH3CONTROLLERS 0x1000ef00
inline float WrapAngle(float a, float d)     // FITTED inline (not inlined): Sweep keeps this in esi across the calls (codegen-recipes item 39)
{
    float r = a + d; STAB_DO(if (r >= 7.3786976e19f || r <= -7.3786976e19f) r = 0.0f; else { WRAP_RED(2.59407339e+19f, 2.59407339e+19f) WRAP_RED(1.62129587e+18f, 1.62129587e+18f) WRAP_RED(1.01330992e+17f, 1.01330992e+17f) WRAP_RED(6.33318698e+15f, 6.33318698e+15f) WRAP_RED(3.95824186e+14f, 3.95824186e+14f) WRAP_RED(2.47390116e+13f, 2.47390116e+13f) WRAP_RED(1.54618823e+12f, 1.54618823e+12f) WRAP_RED(9.66367642e+10f, 9.66367642e+10f) WRAP_RED(6.03979776e+09f, 6.03979827e+09f) WRAP_RED(377487360.0f, 377487712.0f) WRAP_RED(23592960.0f, 23593320.0f) WRAP_RED(1474560.0f, 1474920.0f) WRAP_RED(92160.0f, 92520.0f) WRAP_RED(5760.0f, 6120.0f) })   // COL-62: +-inf (and |r| >= 2^66, 1e17+ passes) never leave the loops; below, whole multiples 360 * 16^k are taken off first (WRAP_RED), so the loops end with 1.4b's value
    while (r > 360.0f)
        r -= 360.0f;
    while (r < 0.0f)
        r += 360.0f;
    return r;
}

// The {Min, Max} group of a sector list element (FITTED helper, __forceinline as the original inlines it: both lists' groups carry the
// __LINE__ values 80-82; the #line directives are layout, not original source)
#line 80
__forceinline CProperty *SectorGroup(char *nmin, char *cmin, char *nmax, char *cmax) { return new(__FILE__, __LINE__) CGroupProp("", "", 0,
    new(__FILE__, __LINE__) CCopyProp(nmin, "float?=0", cmin, 0, 4,
    new(__FILE__, __LINE__) CCopyProp(nmax, "float?=360", cmax, (void *)4, 4, 0)), 0); }
// the Elevation list's group carries 86-88 (p5: the original's EngAlloc lines; one helper for both gave 80-82 twice)
#line 86
__forceinline CProperty *SectorGroup86(char *nmin, char *cmin, char *nmax, char *cmax) { return new(__FILE__, __LINE__) CGroupProp("", "", 0,
    new(__FILE__, __LINE__) CCopyProp(nmin, "float?=0", cmin, 0, 4,
    new(__FILE__, __LINE__) CCopyProp(nmax, "float?=360", cmax, (void *)4, 4, 0)), 0); }
#line 36
// "SensorData" (render controller on a sensor object of a unit: a radar antenna, a hydrophone,
// a lookout...): the sensor's parameters, read by the game's sensor simulation, and the sweep
// of its bearing.  Properties (as named in the editor; units as stated there):
//   SensorType       Visual, Radar, Sonar, Hydrophone, RadarWarning or RadioDF (turned into a
//                    bit mask 1 << type on the first Action)
//   PreciseRange, MaxRange  metres; MinHeight/MaxHeight detection heights, MinSensorHeight/
//                    MaxSensorHeight the sensor's working heights (metres)
//   Surface          standard detectable surface at maximum range (square metres)
//   RPMDetLevel      detection level as a fraction of maximum RPM (hydrophones)
//   SweepPeriod      seconds for a full sweep of all bearing sectors; SweepArc the arc
//                    covered at once (degrees, 0 = no sweep); ProbInsideArc the detection
//                    probability inside it
//   Revolving        the sensor object turns with the sweep; SkipSweep: skip the angles
//                    outside the bearing sectors
//   Bearing, Elevation  lists of sectors (Min/Max, degrees 0..360)
// The sweep (Rotate/Sweep): the bearing advances by (sum of sector widths / SweepPeriod) x dt,
// jumping over the gaps between sectors when SkipSweep is set; GetSweep reports the arc
// swept since the last step.  SetAngle/SetTarget snap angles outside the sectors to the
// nearest sector edge; RotateToTarget turns at sweep speed towards the target bearing.
// g_nSensors counts the instances per sensor type; "SensorStation" (below) uses it.
// (These comment lines replace blank padding; #line keeps the original __LINE__ values.)



// FUNCTION: SH3CONTROLLERS 0x1000ef60
template <> SensorDataBase::RuntimeClass::RuntimeClass()
{
    ExportClass("SensorData", "CSensorData Render Controller.", (RuntimeCategory)1001,
        new(__FILE__, __LINE__) CCopyProp("SensorType", "enum{Visual,Radar,Sonar,Hydrophone,RadarWarning,RadioDF}", "Sensor Type", (void *)0x48, 4, //@L64
        new(__FILE__, __LINE__) CCopyProp("PreciseRange", "float", "Precise Range (in meters)", (void *)0x50, 4,
        new(__FILE__, __LINE__) CCopyProp("MaxRange", "float", "Maximum Range (in meters)", (void *)0x54, 4,
        new(__FILE__, __LINE__) CCopyProp("MinHeight", "float", "Minimum Detection Height (in meters)", (void *)0x58, 4,
        new(__FILE__, __LINE__) CCopyProp("MaxHeight", "float", "Maximum Detection Height (in meters)", (void *)0x5C, 4,
        new(__FILE__, __LINE__) CCopyProp("MinSensorHeight", "float", "Minimum Sensor Working Height (in meters)", (void *)0x60, 4,
        new(__FILE__, __LINE__) CCopyProp("MaxSensorHeight", "float", "Maximum Sensor Working Height (in meters)", (void *)0x64, 4,
        new(__FILE__, __LINE__) CCopyProp("Surface", "float", "Standard Detectable Surface At Maximum Range (in square meters)", (void *)0x68, 4,
        new(__FILE__, __LINE__) CCopyProp("RPMDetLevel", "float", "Detection Level As Percentage Of Maximum RPM (between 0 and 1)", (void *)0x6C, 4,
        new(__FILE__, __LINE__) CCopyProp("SweepPeriod", "float", "Full Sweep Period (in seconds)", (void *)0x70, 4,
        new(__FILE__, __LINE__) CCopyProp("SweepArc", "float", "Sweep Arc (in degrees, 0 if sensor do not needs a sweep arc)", (void *)0x74, 4,
        new(__FILE__, __LINE__) CCopyProp("ProbInsideArc", "float", "Detection Probability Inside The Sweep Arc (0-1)", (void *)0x78, 4,
        new(__FILE__, __LINE__) CCopyProp("Revolving", "bool", "Sensor 3D Object Revolving When Sweeping", (void *)0x7C, 1,
        new(__FILE__, __LINE__) CCopyProp("SkipSweep", "bool", "When Sweeping Sensor Skip Invalid Sectors", (void *)0x7D, 1,

        new(__FILE__, __LINE__) CListProp("Bearing", "Bearing sectors.", (void *)0x9C, (void *)0xA0, 8,
            SectorGroup("BearingMin", "Minimum Bearing (in degrees 0-360)", "BearingMax", "Maximum Bearing (in degrees 0-360)"),




        new(__FILE__, __LINE__) CListProp("Elevation", "Elevation sectors.", (void *)0xA4, (void *)0xA8, 8, //@L85
            SectorGroup86("ElevationMin", "Minimum Elevation (in degrees 0-360)", "ElevationMax", "Maximum Elevation (in degrees 0-360)"),
            0)))))))))))))))));
}
template <> SensorDataBase::RuntimeClass SensorDataBase::rtClass SH3CTL_RTCLASS_INIT;

struct SensorSector { float Min; float Max; };      // "BearingMin/Max", "ElevationMin/Max"

// the signed difference a - b, folded into [-180, 180] (FITTED __forceinline: inlined in the original)
static __forceinline float AngleDiff(float a, float b)
{
    float d = a - b;
    if (d > 180.0f)
        d -= 360.0f;
    if (d < -180.0f)
        d += 360.0f;
    return d;
}

class CSensorData : public SensorDataBase
{
public:
    int   m_nSensorType;            // +0x48  "SensorType" (Action makes it a mask)
    bool  m_b4C;                    // +0x4C
    float m_fPreciseRange;          // +0x50  "PreciseRange"
    float m_fMaxRange;              // +0x54  "MaxRange"
    float m_fMinHeight;             // +0x58  "MinHeight"
    float m_fMaxHeight;             // +0x5C  "MaxHeight"
    float m_fMinSensorHeight;       // +0x60  "MinSensorHeight"
    float m_fMaxSensorHeight;       // +0x64  "MaxSensorHeight"
    float m_fSurface;               // +0x68  "Surface"
    float m_fRPMDetLevel;           // +0x6C  "RPMDetLevel"
    float m_fSweepPeriod;           // +0x70  "SweepPeriod"
    float m_fSweepArc;              // +0x74  "SweepArc"
    float m_fProbInsideArc;         // +0x78  "ProbInsideArc"
    bool  m_bRevolving;             // +0x7C  "Revolving"
    bool  m_bSkipSweep;             // +0x7D  "SkipSweep"
    int   m_n80;                    // +0x80
    float m_fAngle;                 // +0x84  the current bearing
    float m_fPrev;                  // +0x88  the bearing before the last step
    float m_fStep;                  // +0x8C  the last step
    float m_fTotalArc;              // +0x90  the sum of the bearing sectors
    int   m_n94;                    // +0x94
    int   m_nFlags;                 // +0x98  3
    SensorSector *m_pBearing;       // +0x9C  "Bearing"
    int   m_nBearing;               // +0xA0
    SensorSector *m_pElevation;     // +0xA4  "Elevation"
    int   m_nElevation;             // +0xA8
    float m_fTarget;                // +0xAC
    int   m_nCounted;               // COL-60 (stage 2): the g_nSensors index this instance counted, -1: none

    CSensorData(sRuntimeInstance **list, sObject *owner) : SensorDataBase(list, owner), m_nSensorType(1), m_b4C(true),
        m_fPreciseRange(0), m_fMaxRange(0), m_fMinHeight(0), m_fMaxHeight(0), m_fMinSensorHeight(0),
        m_fMaxSensorHeight(0), m_fSurface(0), m_fRPMDetLevel(0), m_fSweepPeriod(0), m_fSweepArc(0),
        m_fProbInsideArc(0), m_bRevolving(false), m_bSkipSweep(true), m_n80(0), m_fAngle(0), m_fPrev(0), m_fStep(0),
        m_fTotalArc(0), m_n94(0), m_nFlags(3), m_fTarget(0)
    {   // FITTED split (sw2 pass): the scalars in the initializer list, the sector lists in the body (search of 64
        // splits; the original stores the owner and the constant 1 (ecx) first and the lists last)
        m_nBearing = 0;
        m_pBearing = 0;
        m_nElevation = 0; m_pElevation = 0;
        m_nCounted = -1;    // COL-60: the templates are not counted
    }
    CSensorData(CSensorData &o) : SensorDataBase(o)
    {
        m_nSensorType = o.m_nSensorType;
        m_b4C = o.m_b4C;
        m_fPreciseRange = o.m_fPreciseRange;
        m_fMaxRange = o.m_fMaxRange;
        m_fMinHeight = o.m_fMinHeight;
        m_fMaxHeight = o.m_fMaxHeight;
        m_fMinSensorHeight = o.m_fMinSensorHeight;
        m_fMaxSensorHeight = o.m_fMaxSensorHeight;
        m_fSurface = o.m_fSurface;
        m_fRPMDetLevel = o.m_fRPMDetLevel;
        m_fSweepPeriod = o.m_fSweepPeriod;
        m_fSweepArc = o.m_fSweepArc;
        m_fProbInsideArc = o.m_fProbInsideArc;
        m_bRevolving = o.m_bRevolving;
        m_bSkipSweep = o.m_bSkipSweep;
        m_n80 = 0;
        m_fAngle = 0;
        m_fPrev = 0;
        m_fStep = 0;
        m_fTotalArc = 0;
        m_n94 = 0;
        m_nFlags = 3;
        m_fTarget = 0;
        m_nBearing = o.m_nBearing;
        if (m_nBearing) {
#line 162 // LAYOUT
            m_pBearing = (SensorSector *)EngAlloc(o.m_nBearing * sizeof(SensorSector), __FILE__, __LINE__); //@L162
            memcpy(m_pBearing, o.m_pBearing, o.m_nBearing * sizeof(SensorSector));
        }


        m_nElevation = o.m_nElevation;
        if (m_nElevation) {
            m_pElevation = (SensorSector *)EngAlloc(o.m_nElevation * sizeof(SensorSector), __FILE__, __LINE__); //@L169
            memcpy(m_pElevation, o.m_pElevation, o.m_nElevation * sizeof(SensorSector));
        }
        m_nCounted = -1;
        if (STAB_FIX(FixSensorStationCount)) {
            // COL-60 (B, FixSensorStationCount): count the raw type (the index SensorStation tests) and let the
            // destructor take back exactly what was counted here.  The original counts the copied value (a mask
            // when the source has run) and the destructor decrements the index whose bit equals the value, so
            // destroyed templates (never counted) and never-run clones take from the wrong type.
            int raw = o.m_nSensorType;
            if (o.m_bFlag) {                    // the source has run: its type is the mask 1 << raw
                int i = 0;
                while (i < 6 && o.m_nSensorType != 1 << i)
                    i++;
                raw = i;
            }
            if (raw >= 0 && raw < 6) {
                g_nSensors[raw]++;
                m_nCounted = raw;
            }
        } else if (!StabOn() || (unsigned)m_nSensorType < 6)   // A2-SIM-06 (A, under Enabled): a copy of a run sensor carries the mask (8 / 16 / 32 for types 3..5): no write past the 6 counters; in-bounds values count as the original
        g_nSensors[m_nSensorType]++;
    }
    virtual ~CSensorData()
    {
        if (m_pBearing)
            EngFree(m_pBearing);
        if (m_nElevation)
            EngFree(m_pElevation);
        if (STAB_FIX(FixSensorStationCount)) {     // COL-60
            if (m_nCounted >= 0)
                g_nSensors[m_nCounted]--;
            return;
        }
        for (int i = 0; i < 6; i++)
            if (m_nSensorType == 1 << i) {
                g_nSensors[i]--;
                break;
            }
    }
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool b) { return true; }
    virtual void Rotate(int dir, float dt);                                 // 16
    virtual void GetSweep(float *prev, float *next, bool *full);            // 17
    virtual float GetAngle() { return m_fAngle; }                           // 18
    virtual void SetAngle(float a);                                         // 19
    virtual bool InBearing(float a);                                        // 20
    virtual void Sweep(int dir, float step);                                // 21
    virtual void RotateToTarget(float dt);                                  // 22
    virtual void UpdateObject();                                            // 23
    virtual void SetTarget(float a);                                        // 24
    virtual void SetFlags(int f);                                           // 25
};

// FUNCTION: SH3CONTROLLERS 0x1000f5b0
void CSensorData::Action(float dt)
{
    if (m_bFlag)
        return;
    m_bFlag = true;
    m_nSensorType = 1 << m_nSensorType;
    if (m_fSweepArc > 0.0f && m_pBearing) {
        m_fPrev = m_fAngle = m_pBearing[0].Min;
        m_fTarget = m_pBearing[0].Min;
    }
    if (m_pBearing)
        for (int i = 0; i < m_nBearing; i++)
            m_fTotalArc += m_pBearing[i].Max - m_pBearing[i].Min;
    m_fMaxRange = m_fMaxRange > 0.01f ? m_fMaxRange : 0.01f;
}

// FUNCTION: SH3CONTROLLERS 0x1000f660
void CSensorData::Rotate(int dir, float dt)
{
    float step = m_fTotalArc / m_fSweepPeriod * dt;     // (COL-62: an infinite step (SweepPeriod 0) is caught in Sweep and WrapAngle)
    if (m_bSkipSweep) {
        Sweep(dir, step);
        m_fTarget = m_fAngle;
        return;
    }
    m_fPrev = m_fAngle;
    m_fStep = step;
    if (!dir)
        m_fAngle = WrapAngle(m_fAngle, step);
    else
        m_fAngle = WrapAngle(m_fAngle, -step);
    m_fTarget = m_fAngle;
}

// FUNCTION: SH3CONTROLLERS 0x1000f710
bool CSensorData::InBearing(float a)
{
    for (int i = 0; i < m_nBearing; i++)
        if (a >= m_pBearing[i].Min && a <= m_pBearing[i].Max)
            return true;
    return false;
}

// FUNCTION: SH3CONTROLLERS 0x1000f760
void CSensorData::Sweep(int dir, float step)
{
    if (!m_pBearing)
        return;
    if (!(m_nFlags & 1)) {
        float a = m_fAngle;
        m_fPrev = a;
        m_fAngle = !dir ? WrapAngle(a, step) : WrapAngle(a, -step);
        m_fStep = step;
        return;
    }
    int i;
    for (i = 0; i < m_nBearing; i++) {
        float a = m_fAngle; if (a >= m_pBearing[i].Min && a <= m_pBearing[i].Max) break;
    }
    if (i == m_nBearing) {
        i = 0;
        m_fPrev = m_fAngle = m_pBearing[0].Min;
        m_fTarget = m_pBearing[0].Min;
    }
    m_fPrev = m_fAngle;
    float a = m_fAngle; int stall = 0;     // COL-62
    if (!dir) {
        while (step > 0.0f) {
            float d = m_pBearing[i].Max - a;
            while (d < 0.0f)
                d += 360.0f;
            if (d > step) {
                m_fAngle = WrapAngle(a, step);
                return;
            }
            STAB_DO(if (step > 3.402823466e+38F && ++stall > m_nBearing + 1) { step = 0.0f; break; }) step -= d;   // COL-62: an infinite step stays infinite while every sector's d is finite: a full round of sectors so is the hang
            i = i < m_nBearing - 1 ? i + 1 : 0;
            a = m_pBearing[i].Min;
        }
    } else {
        while (step > 0.0f) {
            float d = a - m_pBearing[i].Min;
            while (d < 0.0f)
                d += 360.0f;
            if (d > step) {
                m_fAngle = WrapAngle(a, -step);
                return;
            }
            STAB_DO(if (step > 3.402823466e+38F && ++stall > m_nBearing + 1) { step = 0.0f; break; }) step -= d;   // COL-62
            i = i >= 1 ? i - 1 : m_nBearing - 1;
            a = m_pBearing[i].Max;
        }
    }
    m_fStep = step;
}

// FUNCTION: SH3CONTROLLERS 0x1000f990
void CSensorData::GetSweep(float *prev, float *next, bool *full)
{
    *full = m_fStep >= m_fTotalArc ? true : false;
    *prev = m_fPrev;
    *next = WrapAngle(m_fAngle, m_fSweepArc);
}

// FUNCTION: SH3CONTROLLERS 0x1000f9f0
void CSensorData::RotateToTarget(float dt)
{
    if (m_fTarget != m_fAngle) {
        int dir = AngleDiff(m_fAngle, m_fTarget) > 0.0f;     // (COL-62: an infinite step is caught in Sweep and WrapAngle)
        Sweep(dir, m_fTotalArc / m_fSweepPeriod * dt);
        int now = AngleDiff(m_fAngle, m_fTarget) > 0.0f;
        if (dir != now)
            m_fAngle = m_fTarget;
    }
}

// FUNCTION: SH3CONTROLLERS 0x1000fad0
void CSensorData::SetAngle(float a)
{
    float r = a;
    if (!InBearing(a) && m_bSkipSweep) {
        float best = 360.0f;
        if (m_nBearing > 0) {
            int n = m_nBearing;
            SensorSector *s = m_pBearing;
            do {
                float d = (float)fabs((double)AngleDiff(a, s->Min));
                if (d < best) {
                    r = s->Min;
                    best = d;
                }
                d = (float)fabs((double)AngleDiff(a, s->Max));
                if (d < best) {
                    r = s->Max;
                    best = d;
                }
                s++;
            } while (--n);
        }
    }
    m_fAngle = r;
    m_fPrev = r;
}

// FUNCTION: SH3CONTROLLERS 0x1000fbd0
void CSensorData::SetTarget(float a)
{
    m_fTarget = a;
    if (!InBearing(a) && m_bSkipSweep) {
        float best = 360.0f;
        for (int i = 0; i < m_nBearing; i++) {
            float d = (float)fabs((double)AngleDiff(a, m_pBearing[i].Min));
            if (d < best) {
                m_fTarget = m_pBearing[i].Min;
                best = d;
            }
            d = (float)fabs((double)AngleDiff(a, m_pBearing[i].Max));
            if (d < best) {
                m_fTarget = m_pBearing[i].Max;
                best = d;
            }
        }
    }
}

// FUNCTION: SH3CONTROLLERS 0x1000fcc0
void CSensorData::UpdateObject()
{
    if (m_bRevolving) {
        // the original re-reads target at each use (codegen-recipes item 31)
        ((sObject *)target)->local.Init(true, false);
        ((sObject *)target)->local.Rotate(1, m_fAngle * 0.017453292f, 1);
        ((sObject *)target)->local.flag = true;
    }
}

// FUNCTION: SH3CONTROLLERS 0x1000fd10
void CSensorData::SetFlags(int f)
{
    m_nFlags = f;
    if (!(f & 1)) {
        m_fTarget = m_fAngle;
        m_bSkipSweep = false;
    }
    else
        m_bSkipSweep = true;
}

class CSensorStation : public SensorStationBase
{
public:
    int m_nSensorType;              // +0x48  "SensorType"
    CSensorStation(sRuntimeInstance **list, sObject *owner) : SensorStationBase(list, owner) { m_nSensorType = 0; }
    CSensorStation(CSensorStation &other) : SensorStationBase(other) { STAB_DO(m_nSensorType = other.m_nSensorType) }   // COL-61: not malloc garbage (indexes g_nSensors)
    virtual void Action(float dt);
};
// "SensorStation": placed on the crew station / equipment model of a sensor (e.g. the radar
// operator's set in the interior).  On its first Action it removes its object if no
// SensorData of its "SensorType" exists (the boat has no such sensor fitted), then stops.
// Note that g_nSensors is indexed with the raw type here but with the bit mask by CSensorData
// (its copy constructor), so the count used here only matches for some types (sic).































// FUNCTION: SH3CONTROLLERS 0x1000fd40
template <> SensorStationBase::RuntimeClass::RuntimeClass()
{
    ExportClass("SensorStation", "CSensorStation Action Controller.", (RuntimeCategory)1000,
        new(__FILE__, __LINE__) CCopyProp("SensorType", "enum{Visual,Radar,Sonar,Hydrophone,RadarWarning,RadioDF}", "Sensor Type", (void *)offsetof(CSensorStation, m_nSensorType), 4, 0)); //@L437
}
ENG_ASSERT_OFFSET(CSensorStation, m_nSensorType, 0x48);
template <> SensorStationBase::RuntimeClass SensorStationBase::rtClass SH3CTL_RTCLASS_INIT;

// FUNCTION: SH3CONTROLLERS 0x1000fdb0
void CSensorStation::Action(float dt)
{
    sRefTarget::Action(dt);
    if (m_bFlag)
        return;
    m_bFlag = true;
    sObject *obj = (sObject *)target;
    if (obj && obj->parent && !g_nSensors[m_nSensorType])
        obj->parent->RemoveChild(obj, true, true);
    Stop();
}

// Header (TRuntime.h), in-class and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x1000fea0
// CSensorData::CSensorData(sRuntimeInstance **, sObject *)
// FUNCTION: SH3CONTROLLERS 0x1000ff50
// CSensorData::CSensorData(CSensorData &)
// FUNCTION: SH3CONTROLLERS 0x100100d0
// CSensorData::~CSensorData
// FUNCTION: SH3CONTROLLERS 0x10010280
// CSensorData::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x1000fe00
//   TRuntime<CSensorData>::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x1000fe50
//   TRuntime<CSensorStation>::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10010170
//   TRuntime<CSensorData>::Clone
// FUNCTION: SH3CONTROLLERS 0x100101a0
//   TRuntime<CSensorData>::RuntimeClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x100101e0
//   TRuntime<CSensorStation>::Clone
// FUNCTION: SH3CONTROLLERS 0x10010230
//   TRuntime<CSensorStation>::RuntimeClass::CreateInstance
