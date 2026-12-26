// MisTDC.cpp -- the torpedo data computer (CTDC) and the target pointer helpers (CTargetPtr, FindTubeSystem).
// Reconstructed; function addresses refer to the vanilla 1.4b sh3.exe.
// TU: 0x4b6050-0x4b793f, rdata 0x529e88-0x529ee7.  Name is ours (no __FILE__ string); split from MisEvTrigObj.cpp.
#include "MisEvTrigObj.h"
static const float s_fTdcUnset = -1e10f; static const float s_fWideGyroMargin = 10.0f;   // 0x529e88 (SetObsBearing, IsInFiringEnvelope), 0x529e9c (IsInFiringEnvelope)
#include "../Stability/Stability.h"
STAB_SWITCH(FixTdcEmptyTubeSpeed, 1)   // MIS-72
// FUNCTION: SH3 0x004b6050
sRuntimeInstance* FindTubeSystem(sRuntimeInstance* obj)
{
    for (; obj; obj = ((sObject*)obj)->parent) {
        sRuntimeInstance* sys = obj->FindSubObjectByID(0, 0x3657b05f, 0);
        if (sys)
            return sys;
    }
    return 0;
}

// FUNCTION: SH3 0x004b6080
sRefTarget* CTargetPtr::Get()
{
    return m_ptr.Get();
}

// FUNCTION: SH3 0x004b6090
void CTargetPtr::Clear()
{
    m_ptr.Assign(0, 0, 0, 0);
}

// FUNCTION: SH3 0x004b60a0
bool CTDC::IsTubeSelected(int t)
{
    return (m_nSelected & (1 << t)) != 0;
}

// FUNCTION: SH3 0x004b6100
int CTDC::CountSelected()
{
    int count = 0;
    for (int t = 0; t < m_pTubes->m_nTubes; t++)
        if (m_nSelected & (1 << t))
            count++;
    return count;
}

// FUNCTION: SH3 0x004b6140
int CTDC::GetFirstTubeNumber()
{
    int n = GetNextTube(-1) + 1;
    if (n <= 0)
        n = 1;
    return n;
}

// FUNCTION: SH3 0x004b6180
int CTDC::GetTubeData0()
{
    return m_nTubeData[0];
}

// FUNCTION: SH3 0x004b6190
void CTDC::SetTubeData(int i, int v)
{
    if (i >= 1 && i <= 8)
        m_nTubeData[i] = v;
}

// FUNCTION: SH3 0x004b61b0
void CTDC::SetF5c(float v)
{
    if (m_bManualSpeed)
        m_fSpreadAngle = v;
}

// FUNCTION: SH3 0x004b61d0
float CTDC::GetF5c()
{
    return m_fSpreadAngle;
}

// FUNCTION: SH3 0x004b61e0
bool CTDC::IsTubeReady(int t)
{
    STorpTube* tube = &m_pTubes->m_pTubes[t];
    return tube->m_pTorpedo && tube->m_fLoad == 0.0f && tube->m_fLaunch == 0.0f;
}

// FUNCTION: SH3 0x004b6230
bool CTDC::IsTubeBusy(int t)
{
    STorpTube* tube = &m_pTubes->m_pTubes[t];
    return tube->m_fLoad != 0.0f || tube->m_fLaunch != 0.0f;


}

// FUNCTION: SH3 0x004b6280
bool CTDC::IsTubeOpen(int t)
{
    return m_pTubes->m_pTubes[t].m_bOpen;
}

// FUNCTION: SH3 0x004b62a0
int CTDC::IsSternTube(int t)
{
    if (t == -1)
        return -1;
    if (m_pTubes->m_pTubes[t].m_vPos[2] >= 0.0f)
        return 0;
    return 1;
}

// FUNCTION: SH3 0x004b62e0
STorpTube* CTDC::GetTube(int t)
{
    if (t == -1)
        t = GetNextTube(-1);
    return &m_pTubes->m_pTubes[t];
}

// FUNCTION: SH3 0x004b6310
amun_Torpedo* CTDC::GetTorpedo(int t)
{
    if (t == -1)
        t = GetNextTube(-1);
    if (m_pTubes && t != -1)
        return (amun_Torpedo*)m_pTubes->m_pTubes[t].m_pTorpedo;
    return 0;
}

// FUNCTION: SH3 0x004b6350
int CTDC::GetTubeCount()
{
    if (m_pTubes)
        return m_pTubes->m_nTubes;
    return 0;
}

// FUNCTION: SH3 0x004b6370
int CTDC::CountTorpedoes(int* counts)
{
    if (!m_pTubes)
        return 0;
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < m_pTubes->m_Banks[k].m_nSlots; i++)
            if (m_pTubes->m_Banks[k].m_ppSlots[i])
                counts[k]++;
    return counts[1] + counts[0];
}

// FUNCTION: SH3 0x004b65a0
bool CTDC::SetRange(float v, bool solve, bool force)
{
    if (m_fRange != v && (!m_bLocked || force)) {
        m_fRange = v;
        if (solve)
            Solve(true);
        return true;
    }
    return false;
}

// FUNCTION: SH3 0x004b65f0
bool CTDC::SetAoB(float v, bool solve, bool force)
{
    if (m_fAoB != v && (!m_bLocked || force)) {
        m_fAoB = v;
        if (solve)
            Solve(true);
        return true;
    }
    return false;
}

// FUNCTION: SH3 0x004b6640
bool CTDC::SetSpeed(float v, bool solve, bool force)
{
    if (m_fSpeed != v && (!m_bLocked || force)) {
        m_fSpeed = v;
        if (solve)
            Solve(true);
        return true;
    }
    return false;
}

// FUNCTION: SH3 0x004b6690
bool CTDC::SetObsBearing(float v)
{
    if (m_fObsBearing == v)
        return false;
    m_fObsBearing = v;
    if (v != s_fTdcUnset) {
        if (v < 0.0f)
            m_fObsBearing = v + 360.0f;
        if (m_fObsBearing > 360.0f)
            m_fObsBearing -= 360.0f;
    }
    return true;
}

// FUNCTION: SH3 0x004b6700
bool CTDC::SetF70(float v)
{
    if (m_fEditValue == v)
        return false;
    m_fEditValue = v;
    return true;
}

// FUNCTION: SH3 0x004b6730
bool CTDC::SetTorpDepth(float v, bool solve)
{
    if (m_fTorpDepth == v)
        return false;
    int t = -1;
    while ((t = GetNextTube(t)) != -1) {
        amun_Torpedo* torp = (amun_Torpedo*)m_pTubes->m_pTubes[t].m_pTorpedo;
        if (torp) {
            torp->SetBC(v);
            m_fTorpDepth = torp->m_fDepth;
        }
    }
    if (solve)
        Solve(true);
    return true;
}

// FUNCTION: SH3 0x004b67d0
bool CTDC::SetTorpedoFlag(int v)
{
    amun_Torpedo* torp = GetTorpedo(-1);
    if (torp && torp->m_pSteer) {
        torp->m_pSteer->m_bMagnetic = v == 1;
        return true;
    }
    return false;
}

// FUNCTION: SH3 0x004b6820
float CTDC::GetSpeedTableEntry(int i)
{
    amun_Torpedo* torp = GetTorpedo(GetNextTube(-1));
    if (torp && i >= 0 && i < torp->m_nSpeeds)
        return torp->m_pSpeeds[i].m_fSpeed;
    return 0.0f;
}

// FUNCTION: SH3 0x004b6940
bool CTDC::IsWireGuided(int t)
{
    amun_Torpedo* torp = GetTorpedo(t);
    return torp && torp->IsKindOf(LUTORPEDO_CLASSID);


}

// FUNCTION: SH3 0x004b6990
void CTDC::SetStraightRun(float v)
{
    amun_Torpedo* torp = GetTorpedo(GetNextTube(-1));
    if (torp && torp->IsKindOf(LUTORPEDO_CLASSID))
        ((amun_LuTorpedo*)torp)->SetStraightRun(v);
}

// FUNCTION: SH3 0x004b6a10
void CTDC::SetTorpedoSpread(float v)
{
    amun_Torpedo* torp = GetTorpedo(GetNextTube(-1));
    if (torp && torp->IsKindOf(LUTORPEDO_CLASSID))
        ((amun_LuTorpedo*)torp)->Set128(v);
}

// FUNCTION: SH3 0x004b6a90
void CTDC::SetTorpedoParam8c(float v)
{
    amun_Torpedo* torp = GetTorpedo(GetNextTube(-1));
    if (torp && torp->IsKindOf(LUTORPEDO_CLASSID))
        ((amun_LuTorpedo*)torp)->Set12C(v);
}

// FUNCTION: SH3 0x004b6b10
void CTDC::SetTorpedoParam94(float v)
{
    amun_Torpedo* torp = GetTorpedo(GetNextTube(-1));
    if (torp && torp->IsKindOf(LUTORPEDO_CLASSID))
        ((amun_LuTorpedo*)torp)->Set130(v);
}

// FUNCTION: SH3 0x004b6b90
void CTDC::UpdateTorpedoSpeed()
{
    amun_Torpedo* torp = GetTorpedo(GetNextTube(-1));
    if (!torp) {
        m_fTorpDepth = 3.0f;
        m_fTorpRunSpeed = 30.0f;
        return;
    }
    m_fTorpDepth = torp->m_fDepth;
    m_fTorpRunSpeed = torp->m_pSpeeds[torp->m_nSpeedSel].m_fSpeed;
}

// FUNCTION: SH3 0x004b6c30
void CTDC::SetObservedBearing(float v)
{
    SetObsBearing(v);
    *(unsigned int*)&m_fObsRange = TDC_UNSET;
    *(unsigned int*)&m_fObsAoB = TDC_UNSET;
    *(unsigned int*)&m_fObsSpeed = TDC_UNSET;
}

// Copy the observation into the solution inputs: the bearing always; range/AoB/speed when
// observed (partial = false), else with `relative` the AoB only follows the bearing change.
// FUNCTION: SH3 0x004b6c50
void CTDC::ApplyObservation(bool partial, bool relative)
{
    float delta = m_fObsBearing - m_fBearing;
    m_fBearing = m_fObsBearing;
    if (!partial) {
        if (TDCIsSet(m_fObsRange))
            m_fRange = m_fObsRange;
        if (TDCIsSet(m_fObsAoB))
            m_fAoB = m_fObsAoB;
        if (TDCIsSet(m_fObsSpeed))
            m_fSpeed = m_fObsSpeed;
    } else if (relative) {
        if (TDCIsSet(m_fAoB))
            m_fAoB += delta;
        else
            m_fAoB = delta;
        float adj;
        if (m_fAoB < -180.0f)
            adj = 360.0f;
        else if (m_fAoB > 180.0f)
            adj = -360.0f;
        else
            adj = 0.0f;
        m_fAoB += adj;
    }
    Solve(true);
}

// Target lock: mode 0 lock, 1 unlock, 2 toggle; a change takes the observed bearing and re-solves.
// FUNCTION: SH3 0x004b6d30
bool CTDC::SetLock(int mode)
{
    bool old = m_bLocked;
    switch (mode) {
    case 0:
        m_bLocked = true;
        break;
    case 1:
        m_bLocked = false;
        break;
    case 2:
        m_bLocked = !old;
        break;
    }
    if (m_bLocked != old) {
        m_fBearing = m_fObsBearing;
        Solve(true);
    }
    return m_bLocked;
}

// FUNCTION: SH3 0x004b6d90
void CTDC::SetTubeDoors(bool v, int tube)
{
    if (tube >= 0) {
        m_pTubes->SetTubeDoor(tube, v);
        return;
    }
    for (int t = 0; t < GetTubeCount(); t++)
        if (IsTubeSelected(t))
            m_pTubes->SetTubeDoor(t, v);
}

// FUNCTION: SH3 0x004b60c0
int CTDC::GetNextTube(int t) { for (++t; m_pTubes && t < m_pTubes->m_nTubes; ++t) if (m_nSelected & (1 << t)) return t; return -1; }

// FUNCTION: SH3 0x004b68b0
int CTDC::FindSpeedIndex(float speed)
{
    amun_Torpedo* torp = GetTorpedo(GetNextTube(-1));
    int i = 0;
    if (torp) {
        while (i < torp->m_nSpeeds) {
            if (torp->m_pSpeeds[i].m_fSpeed >= speed)
                return i;
            i++;
        }
    }
    return 0;
}

// Compute the firing solution from the inputs (degrees -> radians, knots -> m/s) and store the
// gyro angles for bow and stern tubes in degrees 0..360; the selected tube's one becomes the
// firing angle.  Only with automatic update on, unless forced.
// FUNCTION: SH3 0x004b63d0
bool CTDC::Solve(bool force)
{
    if (!m_bAuto && !force)
        return false;
    m_nSolution = ComputeFiringSolution(m_pTubes, m_fBearing * 0.017453292f, m_fRange,
        m_fAoB * 0.017453292f, m_fSpeed * 0.51499933f, m_fTorpRunSpeed * 0.51499933f,
        m_fTorpDepth, &m_fGyro, &m_fGyro2);
    if (!m_nSolution)
        return false;
    float gyro = ((m_fGyro <= 0.0f ? 0.0f : 6.283185f) - m_fGyro) * 57.295784f;
    m_fGyro = gyro;
    float gyro2 = ((m_fGyro2 <= 0.0f ? 0.0f : 6.283185f) - m_fGyro2) * 57.295784f;
    m_fGyro2 = gyro2;
    int t = GetNextTube(-1);
    if (t != -1 && !(m_pTubes->m_pTubes[t].m_vPos[2] >= 0.0f))
        gyro = gyro2;
    m_fFireAngle = gyro;
    m_fRunTime[0] = m_pTubes->m_fRunTime[0];
    m_fRunTime[1] = m_pTubes->m_fRunTime[1];
    return true;
}

// A new bearing turns the angle on the bow by the same amount (the target is assumed to keep
// its course), wrapped into -180..180.
// FUNCTION: SH3 0x004b6510
bool CTDC::SetBearing(float v, bool solve, bool force)
{
    if (m_fBearing != v && (!m_bLocked || force)) {
        // the AoB adjusted in place as in ApplyObservation (0x4b6c50, relative arm), m_fBearing stored last
        m_fAoB = v - m_fBearing + m_fAoB;
        float adj;
        if (m_fAoB < -180.0f)
            adj = 360.0f;
        else if (m_fAoB > 180.0f)
            adj = -360.0f;
        else
            adj = 0.0f;
        m_fAoB += adj;
        m_fBearing = v;
        if (solve)
            Solve(true);
        return true;
    }
    return false;
}

struct sUnitContact;
extern sUnitContact* g_pSourceContact;     // 0x5547ec (MisSelection.cpp)
float AddAngles(float a, float b);          // 0x4bc400 (MissionGenerator.cpp)
bool SendCommand(int cmd, intptr_t p1, intptr_t p2, intptr_t p3);   // 0x50fa20, SH3Commands.h

// True when the observed target is inside the firing envelope (range 300..1000 m, gyro
// within +-15 deg (+-25 when wide), angle on the bow 45..100 deg).
// Extra gyro tolerance for the "wide" firing check: s_fWideGyroMargin (0x529e9c), defined at the top of the file.

// FUNCTION: SH3 0x004b6df0
bool CTDC::IsInFiringEnvelope(bool wide)
{
    if (!g_pSourceContact)
        return false;
    float range = m_fObsRange;
    if (range == s_fTdcUnset || range < 300.0f || range > 1000.0f)
        return false;
    float gyro;
    if (!TDCIsSet(m_fFireAngle))
        gyro = s_fTdcUnset;
    else if (m_fFireAngle > 180.0f)
        gyro = 360.0f - m_fFireAngle;
    else
        gyro = m_fFireAngle;
    float margin = wide ? s_fWideGyroMargin : 0.0f;
    if (gyro == s_fTdcUnset || gyro < -15.0f - margin || gyro > 15.0f + margin)
        return false;
    float aob = (float)fabs(m_fObsAoB);
    if (aob == s_fTdcUnset || aob < 45.0f || aob > 100.0f)
        return false;
    return true;
}

// Bearing of `to` seen from `from`, relative to the heading, in -180..180.
// FUNCTION: SH3 0x004b6f10
float RelativeBearing(CEarthCoords* from, float heading, CEarthCoords* to)
{
    float bearing = (float)atan2(to->m_dX - from->m_dX, to->m_dZ - from->m_dZ) * 57.295776f;
    if (bearing < 0.0f)
        bearing += 360.0f;
    float rel = AddAngles(bearing, -heading);
    if (rel > 180.0f)
        rel -= 360.0f;
    return rel;
}

// FUNCTION: SH3 0x004b6f80
CTargetPtr::~CTargetPtr()
{
    m_ptr.Assign(0, 0, 0, 0);
}

// Points at the torpedo tube system of a unit; returns it.
// FUNCTION: SH3 0x004b6fa0
sRuntimeInstance* CTargetPtr::Set(sRuntimeInstance* obj)
{
    if (!obj)
        return 0;
    m_ptr.Assign(0, 0, 0, 0);
    sRuntimeInstance* tubes = FindTubeSystem(obj);
    m_ptr.Assign((sRefTarget*)tubes, 0, 0, 0);
    return tubes;
}

// Selects a tube (exclusive: deselects the others, with a "tube deselected" sound for the
// loaded ones); manual mode toggles bow tubes.  True when the new tube can fire.
// FUNCTION: SH3 0x004b6ff0
bool CTDC::SelectTube(int tube, bool exclusive)
{
    if (tube < 0 || tube >= GetTubeCount())
        return false;
    if (exclusive) {
        for (int t = GetNextTube(-1); t != -1; t = GetNextTube(t)) {
            if (t != tube && IsTubeReady(t))
                SendCommand(0xc7, t, 0, 0);
        }
    }
    if (!m_bManualSpeed) {
        m_nSelected = 1 << tube;
    } else if (tube != -1 && m_pTubes->m_pTubes[tube].m_vPos[2] >= 0.0f) {
        unsigned int old = m_nSelected;
        unsigned int bit = 1 << tube;
        if (bit & m_nSelected)
            m_nSelected &= ~bit;
        else
            m_nSelected |= bit;
        if (!m_nSelected)
            m_nSelected = old;
    }
    int t = GetNextTube(-1);
    amun_Torpedo* torp = GetTorpedo(t);
    m_fFireAngle = (t == -1 || m_pTubes->m_pTubes[t].m_vPos[2] >= 0.0f) ? m_fGyro : m_fGyro2;
    // MIS-72 (B, FixTdcEmptyTubeSpeed): an empty / reloading tube keeps UpdateTorpedoSpeed's defaults (3 / 30)
    // instead of 0, which made the next solution divide by zero (SH3Sim SimTdcSolve: 10 / speed) and store a NaN gyro
    m_fTorpDepth = torp ? torp->m_fDepth : STAB_FIX_SEL(FixTdcEmptyTubeSpeed, 3.0f, 0.0f);
    m_fTorpRunSpeed = torp ? torp->m_pSpeeds[torp->m_nSpeedSel].m_fSpeed : STAB_FIX_SEL(FixTdcEmptyTubeSpeed, 30.0f, 0.0f);
    STAB_RETV(t == -1, false) return m_pTubes->m_pTubes[t].m_pTorpedo && m_pTubes->m_pTubes[t].m_fLoad == 0.0f && m_pTubes->m_pTubes[t].m_fLaunch == 0.0f;   // MIS-76: no selected tube inside the count
}

// Selects the tubes of a bit mask; returns how many were selected.
// FUNCTION: SH3 0x004b71e0
int CTDC::SetTubeMask(unsigned int mask, bool sound)
{
    if (!mask)
        return 0; STAB_RETV(!(mask & (GetTubeCount() >= 32 ? ~0u : (1u << GetTubeCount()) - 1)), 0)   // MIS-76: a mask without a tube inside the count keeps the selection
    int count = 0;
    for (int t = 0; t < GetTubeCount(); t++) {
        unsigned int bit = 1 << t;
        if (sound) {

            if (m_pTubes->m_pTubes[t].m_pTorpedo && m_pTubes->m_pTubes[t].m_fLoad == 0.0f && m_pTubes->m_pTubes[t].m_fLaunch == 0.0f
                && !(mask & (m_nSelected & bit)))
                SendCommand(0xc7, t, 0, 0);
        }
        if (mask & bit) {
            count++;
            m_nSelected |= bit;
        } else {
            m_nSelected &= ~bit;
        }
    }
    return count;
}

// Tube key n (1-based): tubes beyond the last one map to the last tube, the stern keys to 0.
// FUNCTION: SH3 0x004b72c0
void CTDC::SelectTubeKey(int n)
{
    if (m_bManualSpeed)
        return;
    float half = (7 - GetTubeCount()) * 0.5f;
    n--;
    if (n >= GetTubeCount()) {
        int t = n < GetTubeCount() + half ? GetTubeCount() - 1 : 0;
        SelectTube(t, false);
    } else {
        SelectTube(n, false);
    }
}

// FUNCTION: SH3 0x004b7380
void CTDC::SelectSalvo(int i)
{
    if (m_bManualSpeed && i >= 1 && i <= 8 && m_nTubeData[i]) {
        m_nTubeData[0] = i;
        SetTubeMask(m_nTubeData[i], false);
    }
}

// Next tube: dir -1 any, 0 next bow tube, 1 next stern tube.  Returns the selected tube.
// FUNCTION: SH3 0x004b73b0
int CTDC::CycleTube(int dir)
{
    if (m_bManualSpeed)
        return -1;
    int t = GetNextTube(-1);
    switch (dir) {
    case -1:
        t++;
        t = t >= GetTubeCount() ? 0 : t;
        break;
    case 0:
        do
            t++;
        while (t < GetTubeCount() && IsSternTube(t) == 1);
        if (t == GetTubeCount())
            t = 0;
        break;
    case 1:
        if (t + 1 == GetTubeCount())
            t = -1;
        do
            t++;
        while (t < GetTubeCount() && IsSternTube(t) == 0);
        if (t == GetTubeCount())
            t = GetTubeCount() - 1;
        break;
    }
    SelectTube(t, true);
    return t;
}

// Manual mode: only bow tubes, salvo groups.  Automatic: back to one tube.
// FUNCTION: SH3 0x004b7510
void CTDC::SetManualMode(bool manual)
{
    m_bManualSpeed = manual;
    if (manual) {
        for (int t = 0; t < GetTubeCount(); t++) {
            if (IsSternTube(t) == 1)
                m_nSelected &= ~(1 << t);
        }
        if (!m_nSelected)
            m_nSelected = 1;
        int i = m_nTubeData[0];
        if (i >= 1 && i <= 8 && m_nTubeData[i])
            SetTubeMask(m_nTubeData[i], false);
    } else {
        for (int t = 0; t < GetTubeCount(); t++)    // GetNextTube(-1) open-coded as in sh3.exe (same result)
            if (m_nSelected & (1 << t)) { m_nSelected = IsSternTube(t) == 0 ? 1 << t : 1; break; }
        // (the first selected tube; no store when none is selected)
    }
}

#include "MisContacts.h"   // sUnitContact: the TDC reads the newest sample (m_samples[0])
extern bool g_bRealismRecognition;          // 0x5546c8 (MisContacts.cpp)
bool Selection_GetWorldPos(CEarthCoords* out);   // 0x4b8b10 (MisSelection.cpp)
float __cdecl BearingTo(CEarthCoords* from, float heading, CEarthCoords* to);   // 0x490a10
#ifdef CP_ENABLED                           // community-patch hooks (docs/community-patches/PLAN.md, WP5)
#include "../CommunityPatches/CPHsieSensors.h"
#else                                       // community patches off: the vanilla behaviour
#define CP_TDC_OBS_RANGE(range)                 range
#endif
#if defined(SH3MOD_ENABLED)
#include "../ModApi/ModFilterHooks.h"
// The mod API (5D D1): SH3F_CONTACT_REPORT for what Observe set (all: the range, angle on the bow and speed too).
static void ModObserve(CTDC *t, sUnitContact *target, bool bearing, bool all)
{
    unsigned fields = (bearing ? SH3CRF_BEARING : 0u) | (all ? SH3CRF_RANGE | SH3CRF_AOB | SH3CRF_SPEED : 0u);
    if (!fields || !SH3MOD_FILTERING(SH3F_CONTACT_REPORT))
        return;
    float v[4] = { t->m_fObsBearing, t->m_fObsRange, t->m_fObsAoB, t->m_fObsSpeed };
    sh3mod::ContactReport(SH3CR_TDC, target, v, fields);
    if (bearing)
        t->m_fObsBearing = v[0];
    if (all) {
        t->m_fObsRange = v[1];
        t->m_fObsAoB = v[2];
        t->m_fObsSpeed = v[3];
    }
}
#define MOD_OBSERVE(x) x
#else
#define MOD_OBSERVE(x)
#endif
// Feeds the observed bearing (and, unless realistic targeting is on, range/AoB/speed).
// FUNCTION: SH3 0x004b7600
void CTDC::Observe(sUnitContact* own, sUnitContact* target, bool bearing, bool full)
{
    if (!own || !target)
        return;
    CEarthCoords pos;    // (the ctor zeroes it; no explicit stores)

    if (Selection_GetWorldPos(&pos))
        m_fTorpDepth = (float)fabs(pos.m_fY);
    else
        pos = target->m_samples[0].m_pos;
    if (bearing)
        m_fObsBearing = BearingTo(&own->m_samples[0].m_pos, own->m_samples[0].m_fHeading, &pos);
    if (g_bRealismRecognition && !full) {
        MOD_OBSERVE(ModObserve(this, target, bearing, false);)
        return;
    }
    CEarthCoords* op = &own->m_samples[0].m_pos; double dx = op->m_dX - pos.m_dX;
    double dz = op->m_dZ - pos.m_dZ;
    float dy = op->m_fY - pos.m_fY;
    m_fObsRange = CP_TDC_OBS_RANGE((float)sqrt(dy * dy + dz * dz + dx * dx));
    m_fObsAoB = RelativeBearing(&pos, target->m_samples[0].m_fHeading, op);
    m_fObsSpeed = target->m_samples[0].m_fSpeed;
    MOD_OBSERVE(ModObserve(this, target, bearing, true);)
}

// Sets the run speed setting of the selected tubes' torpedoes.
// FUNCTION: SH3 0x004b7710
bool CTDC::SetTorpRunSpeed(float v, bool solve)
{
    if (m_fTorpRunSpeed == v)
        return false;
    int t = -1;
    int idx = FindSpeedIndex(v);
    while ((t = GetNextTube(t)) != -1) {
        amun_Torpedo* torp = (amun_Torpedo*)m_pTubes->m_pTubes[t].m_pTorpedo;
        if (!torp)
            continue;
        if (idx >= torp->m_nSpeeds) {
            idx = torp->m_nSpeeds - 1;
            t = -1;
            continue;
        }
        torp->m_nSpeedSel = idx;
        m_fTorpRunSpeed = torp->m_pSpeeds[idx].m_fSpeed;
    }
    if (solve)
        Solve(true);
    return true;
}

void SetTdcSpreadAngle(float v);            // 0x4b7ef0 (Logging.cpp)

// Start state: tube 1 selected, nothing observed, range 500 m, locked, automatic; the spread
// angle of the first tube's torpedo goes to the TDC display helper (SetTdcSpreadAngle).
// FUNCTION: SH3 0x004b77d0
CTDC::CTDC(wpn_SubTorpedoSys* tubes)
{
    m_target.Clear();
    if (!tubes && WriteMessage)
        WriteMessage("Sub torpedo controller not found");
    m_pTubes = tubes;
    m_fSpreadAngle = 0.08726646f;
    m_bManualSpeed = false;
    m_nSelected = 1;
    for (int k = 1; k <= 8; k++)
        m_nTubeData[k] = 0;
    m_nTubeData[0] = 1;
    SelectTube(0, false);
    m_nSolution = 0;
    float* state = &m_fObsBearing;
    for (int i = 0; i < 16; i++)
        state[i] = 0.0f;
    if (m_fObsBearing != 0.0f)
        m_fObsBearing = 0.0f;
    *(unsigned int*)&m_fObsRange = TDC_UNSET;
    *(unsigned int*)&m_fObsAoB = TDC_UNSET;
    *(unsigned int*)&m_fObsSpeed = TDC_UNSET;
    m_fRange = 500.0f;
    m_fBearing = 0.0f;
    m_fAoB = 0.0f;
    m_fSpeed = 0.0f;
    m_fGyro = 0.0f;
    m_fGyro2 = 0.0f;
    m_fFireAngle = 0.0f;
    UpdateTorpedoSpeed();
    if (m_pTubes)
        Solve(true);
    m_bLocked = true;
    m_bAuto = true;
    float spread;
    amun_Torpedo* torp;
    if (m_pTubes && (torp = (amun_Torpedo*)m_pTubes->m_pTubes[0].m_pTorpedo) != 0)
        spread = torp->m_fMaxTurnAngle * 0.017453292f;
    else
        spread = 0.0f;
    SetTdcSpreadAngle(spread);
}

