// Platforms.cpp -- the platforms library: unit class definitions (CPlatform and the
// CSea/CSubmarine/CAir/CLand/COrdnance kinds) read from Data\<Kind>\<Class>\<Class>.cfg,
// with their equipment (.eqp), sensors (.sns), loadouts and air groups.
#include "StdAfx.h"
#include "../Kernel/EngOperators.h"
#include "SimExternalData.h"
#include <io.h>
#include <ctype.h>
#include "../Stability/Stability.h"
#if _MSC_VER >= 1900   // stage 3a: float text written into data files as MSVCR71 printed it (WP6 audit)
#include "../SH3/Crt71Fmt.h"
#endif
static inline CIniFile *Ini(void *f) { return (CIniFile *)f; }

// Sort order inside each platform kind, indexed by EUnitType - first type of the kind.
static const int s_aSurfaceOrder[14] = { 13, 10, 9, 8, 7, 12, 5, 4, 3, 2, 1, 0, 11, 6 };
static const int s_aSubmarineOrder[6] = { 3, 1, 2, 0, 4, 99 };
static const int s_aAirOrder[4] = { 0, 1, 2, 99 };
static const int s_aLandOrder[7] = { 3, 0, 1, 2, 4, 5, 99 };
static const int s_aOrdnanceOrder[9] = { 4, 0, 1, 2, 3, 5, 6, 7, 99 };
static const int s_aCategoryOrder[7] = { 0, 1, 2, 3, 4, 5, 6 };

static const char s_szCfgExt[256] = ".cfg";
static const char s_szSeaDir[256] = "Data\\Sea\\";
static const char s_szSubmarineDir[256] = "Data\\Submarine\\";
static const char s_szAirDir[256] = "Data\\Air\\";
static const char s_szLandDir[256] = "Data\\Land\\";
static const char s_szOrdnanceDir[256] = "Data\\Ordnance\\";

// FUNCTION: SIMDATA 0x1000d5a0
void CPlatformsLibrary::Clear()
{
    ClearTypeIDVector(&m_sea);
    ClearTypeIDVector(&m_submarines);
    ClearTypeIDVector(&m_air);
    ClearTypeIDVector(&m_land);
    ClearTypeIDVector(&m_ordnance);
}

// FUNCTION: SIMDATA 0x1000d5e0
// IsAirType (SimExternalData.h, inline, emitted out of line)

// FUNCTION: SIMDATA 0x1000d600
// IsRangeEndType (SimExternalData.h, inline, emitted out of line)

// FUNCTION: SIMDATA 0x1000d630
// GetTypeCategory (SimExternalData.h, inline, emitted out of line)

// ---------------------------------------------------------------------------------------
// CPlatform
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x1000d6a0
CPlatform::CPlatform()
{
    m_szClassName = 0;
    m_szInterior = 0;
    m_szFile = 0;
    m_eType = 0;
    m_bHumanPlayable = false;
    m_fMaxSpeed = 0.0f;
    m_fLength = 0.0f;
    m_fWidth = 0.0f;
    m_fMast = 0.0f;
    m_fDisplacement = 0.0f;
    m_fRenown = 0.0f;
    m_nTextures = 0;
    m_nNameHash = 0;
}

// FUNCTION: SIMDATA 0x1000d760
long CPlatform::GetTypeID()
{
    return 0x10003000;
}

// FUNCTION: SIMDATA 0x1000d770
bool CPlatform::IsType(long id)
{
    return id == 0x10003000 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x1000d790
CPlatform::~CPlatform()
{
    if (m_szClassName)
        EngFree(m_szClassName);
    if (m_szInterior)
        EngFree(m_szInterior);
    if (m_szFile)
        EngFree(m_szFile);
    ClearTypeIDVector((TVector<void *> *)&m_equipment);
    ClearTypeIDVector(&m_loadouts);
    ClearTypeIDVector((TVector<void *> *)&m_sensors);
}

// The equipment fitted on node `node` (first 3 characters) at `date`, for the given
// aircraft loadout (0: the equipment without a loadout).
// FUNCTION: SIMDATA 0x1000d830
CEquipment *CPlatform::GetEquipment(char *node, long date, char *loadout)
{
    for (int i = 0; i < m_equipment.size(); i++)
    {
        CEquipment *e = m_equipment[i];
        if (date >= e->m_nStartDate && date <= e->m_nEndDate && STAB_SEL(e->m_szNodeName && !strncmp(e->m_szNodeName, node, 3), !strncmp(e->m_szNodeName, node, 3)))   // MIS-06: .eqp entry without NodeName
        {
            if (!loadout)
            {
                if (!e->m_szLoadout)
                    return e;
            }
            else if (e->m_szLoadout && !strcmp(loadout, e->m_szLoadout))
                return e;
        }
    }
    return 0;
}

// FUNCTION: SIMDATA 0x1000d8d0
CSensorCfg *CPlatform::GetSensor(char *node, long date)
{
    for (int i = 0; i < m_sensors.size(); i++)
    {
        CSensorCfg *s = m_sensors[i];
        if (date >= s->m_nStartDate && date <= s->m_nEndDate && STAB_SEL(s->m_szNodeName && !strncmp(s->m_szNodeName, node, 3), !strncmp(s->m_szNodeName, node, 3)))   // MIS-06: .sns entry without NodeName
            return s;
    }
    return 0;
}

// FUNCTION: SIMDATA 0x1000d930
void CPlatform::Save(void *f, char *sec)
{
    Ini(f)->SetPrivateProfileString(sec, "ClassName", m_szClassName, 0);
    if (m_bHumanPlayable)
        Ini(f)->SetPrivateProfileYesNo(sec, "HumanPlayable", m_bHumanPlayable, 0);
    if (m_szInterior)
        Ini(f)->SetPrivateProfileString(sec, "Interior", m_szInterior, 0);
    Ini(f)->SetPrivateProfileInt(sec, "UnitType", m_eType, 0);
    Ini(f)->SetPrivateProfileFloat(sec, "MaxSpeed", m_fMaxSpeed, 0);
    Ini(f)->SetPrivateProfileFloat(sec, "Length", m_fLength, 0);
    Ini(f)->SetPrivateProfileFloat(sec, "Width", m_fWidth, 0);
    Ini(f)->SetPrivateProfileFloat(sec, "Mast", m_fMast, 0);
    Ini(f)->SetPrivateProfileFloat(sec, "Displacement", m_fDisplacement, 0);
    Ini(f)->SetPrivateProfileFloat(sec, "RenownAwarded", m_fRenown, 0);

    char key[256];
    int i;
    for (i = 0; i < m_loadouts.size(); i++)
    {
        sprintf(key, "Loadout %d", i + 1);
        ((CLoadout *)m_loadouts[i])->Save(f, key);
    }

    char snsFile[256];
    sprintf(snsFile, "%s%s", m_szFile, ".sns");
    CIniFile sns(snsFile, false);
    sns.Empty();
    for (i = 0; i < m_sensors.size(); i++)
    {
        CSensorCfg *s = m_sensors[i];
        sprintf(key, "Sensor %d", i + 1);
        s->Save(&sns, key);
    }
    sns.SaveFile(true);

    char eqpFile[256];
    sprintf(eqpFile, "%s%s", m_szFile, ".eqp");
    CIniFile eqp(eqpFile, false);
    eqp.Empty();
    for (i = 0; i < m_equipment.size(); i++)
    {
        CEquipment *e = m_equipment[i];
        sprintf(key, "Equipment %d", i + 1);
        e->Save(&eqp, key);
    }
    eqp.SaveFile(true);
}

// ---------------------------------------------------------------------------------------
// CSea / CSubmarine / CAir / CLand
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x1000dba0
CSea::CSea()
{
}

// FUNCTION: SIMDATA 0x1000dbe0
long CSea::GetTypeID()
{
    return 0x10003001;
}

// FUNCTION: SIMDATA 0x1000dbf0
bool CSea::IsType(long id)
{
    return id == 0x10003001 || id == 0x10003000 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x1000dc20
CSea::~CSea()
{
    ClearTypeIDVector(&m_airGroups);
}

// (sic) the air groups are counted with the loadout count
// FUNCTION: SIMDATA 0x1000dc50
void CSea::Save(void *f, char *sec)
{
    CPlatform::Save(f, sec);
    char key[256];
    for (int i = 0; i < m_loadouts.size(); i++)
    {
        sprintf(key, "AirGroup %d", i + 1);
        ((CAirGroup *)m_airGroups[i])->Save(f, key);
    }
}

// FUNCTION: SIMDATA 0x1000dcc0
CSubmarine::CSubmarine()
{
    m_fMaxSpeedSubmerged = 0.0f;
    m_fPeriscopeDepth = 0.0f;
    m_fSnorkelDepth = 0.0f;
    m_fMaxDepth = 0.0f;
    m_fCrashDepth = 0.0f;
    m_fSurfaceDepth = 0.0f;
    m_fTorpLaunchMaxDepth = 0.0f;
    m_eType = 200;
    for (int i = 0; i < 10; i++)
        m_afEngine[i] = 0.0f;
    m_fStormWind = 0.0f;
    m_fStormRain = 0.0f;
}

// FUNCTION: SIMDATA 0x1000dd40
long CSubmarine::GetTypeID()
{
    return 0x10003002;
}

// FUNCTION: SIMDATA 0x1000dd50
bool CSubmarine::IsType(long id)
{
    return id == 0x10003002 || id == 0x10003000 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x1000dd80
void CSubmarine::Save(void *f, char *sec)
{
    CPlatform::Save(f, sec);
    Ini(f)->SetPrivateProfileFloat(sec, "MaxSpeedSubmerged", m_fMaxSpeedSubmerged, 0);

    char props[] = "Properties";
    Ini(f)->SetPrivateProfileFloat(props, "PeriscopeDepth", m_fPeriscopeDepth, 0);
    Ini(f)->SetPrivateProfileFloat(props, "SnorkelDepth", m_fSnorkelDepth, 0);
    Ini(f)->SetPrivateProfileFloat(props, "MaxDepth", m_fMaxDepth, 0);
    Ini(f)->SetPrivateProfileFloat(props, "CrashDepth", m_fCrashDepth, 0);
    Ini(f)->SetPrivateProfileFloat(props, "SurfaceDepth", m_fSurfaceDepth, 0);
    Ini(f)->SetPrivateProfileFloat(props, "TorpLaunchMaxDepth", m_fTorpLaunchMaxDepth, 0);

    char storm[512] = "";
#if _MSC_VER >= 1900
    {
        char a[400], b[400];
        Crt71FormatFixed(a, m_fStormWind, 6);
        Crt71FormatFixed(b, m_fStormRain, 6);
        _snprintf(storm, sizeof(storm) - 1, "%s,%s", a, b);
    }
#else
    sprintf(storm, "%f,%f", m_fStormWind, m_fStormRain);
#endif
    Ini(f)->SetPrivateProfileString(props, "StormConditions", storm, "max wind speed [m/s], max rain intensity [0,1]");

    char engine[] = "EngineProperties";
    char meters[] = "meters";
    Ini(f)->SetPrivateProfileFloat(engine, "BackEmergency", m_afEngine[0], meters);
    Ini(f)->SetPrivateProfileFloat(engine, "BackFull", m_afEngine[1], meters);
    Ini(f)->SetPrivateProfileFloat(engine, "BackStandard", m_afEngine[2], meters);
    Ini(f)->SetPrivateProfileFloat(engine, "BackSlow", m_afEngine[3], meters);
    Ini(f)->SetPrivateProfileFloat(engine, "AllStop", m_afEngine[4], meters);
    Ini(f)->SetPrivateProfileFloat(engine, "AheadSlow", m_afEngine[5], meters);
    Ini(f)->SetPrivateProfileFloat(engine, "AheadOneThird", m_afEngine[6], meters);
    Ini(f)->SetPrivateProfileFloat(engine, "AheadStandard", m_afEngine[7], meters);
    Ini(f)->SetPrivateProfileFloat(engine, "AheadFull", m_afEngine[8], meters);
    Ini(f)->SetPrivateProfileFloat(engine, "AheadFlank", m_afEngine[9], meters);
}

// FUNCTION: SIMDATA 0x1000e040
CAir::CAir()
{
    m_fMinSpeed = 0.0f;
    m_fMaxRadius = 0.0f;
    m_eType = 300;
    m_nFirstDate = 19451231;
}

// FUNCTION: SIMDATA 0x1000e070
long CAir::GetTypeID()
{
    return 0x10003003;
}

// FUNCTION: SIMDATA 0x1000e080
bool CAir::IsType(long id)
{
    return id == 0x10003003 || id == 0x10003000 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x1000e0b0
void CAir::Save(void *f, char *sec)
{
    Ini(f)->SetPrivateProfileFloat(sec, "MinSpeed", m_fMinSpeed, 0);
    Ini(f)->SetPrivateProfileFloat(sec, "MaxRadius", m_fMaxRadius, 0);
    CPlatform::Save(f, sec);
}

// FUNCTION: SIMDATA 0x1000e100
CLand::CLand()
{
}

// FUNCTION: SIMDATA 0x1000e140
long CLand::GetTypeID()
{
    return 0x10003004;
}

// FUNCTION: SIMDATA 0x1000e150
bool CLand::IsType(long id)
{
    return id == 0x10003004 || id == 0x10003000 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x1000e180
CLand::~CLand()
{
    ClearTypeIDVector(&m_airGroups);
}

// CLand::Save/Load/GetAirGroup are byte-identical to CSea's; /OPT:ICF keeps the CSea copies
// (both names are exported at 0x1000dc50, 0x1000f730 and 0x1000e1b0).
void CLand::Save(void *f, char *sec)
{
    CPlatform::Save(f, sec);
    char key[256];
    for (int i = 0; i < m_loadouts.size(); i++)
    {
        sprintf(key, "AirGroup %d", i + 1);
        ((CAirGroup *)m_airGroups[i])->Save(f, key);
    }
}

CAirGroup *CLand::GetAirGroup(long date)
{
    for (int i = 0; i < m_airGroups.size(); i++)
    {
        CAirGroup *g = (CAirGroup *)m_airGroups[i];
        if (date >= g->m_nStartDate && date <= g->m_nEndDate)
            return g;
    }
    return 0;
}

void CLand::Load(void *f, char *sec)
{
    CPlatform::Load(f, sec);
    char key[256];
    sprintf(key, "AirGroup %d", 1);
    if (Ini(f)->SectionExists(key))
    {
        TVector<void *> *v = &m_airGroups;
        int i = 1;
        do
        {
            CAirGroup *g = new CAirGroup;
            g->Load(f, key);
            v->push_back((void *&)g);
            i++;
            sprintf(key, "AirGroup %d", i);
        } while (Ini(f)->SectionExists(key));
    }
}

// The air group based here at `date`.
// FUNCTION: SIMDATA 0x1000e1b0
CAirGroup *CSea::GetAirGroup(long date)
{
    for (int i = 0; i < m_airGroups.size(); i++)
    {
        CAirGroup *g = (CAirGroup *)m_airGroups[i];
        if (date >= g->m_nStartDate && date <= g->m_nEndDate)
            return g;
    }
    return 0;
}

// ---------------------------------------------------------------------------------------
// CPlatformsLibrary
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x1000e1e0
CPlatformsLibrary::CPlatformsLibrary()
{
}

// FUNCTION: SIMDATA 0x1000e2b0
CPlatformsLibrary::~CPlatformsLibrary()
{
    Clear();
}

// qsort order: by kind, then by type within the kind, then by display name.
// FUNCTION: SIMDATA 0x1000e350
static int __cdecl ComparePlatforms(void const *a, void const *b)
{
    int t1 = (*(CPlatform **)a)->m_eType;
    int c1 = GetTypeCategory(t1);
    int t2 = (*(CPlatform **)b)->m_eType;
    int c2 = GetTypeCategory(t2);
    if (c1 == c2)
    {
        if (t1 == t2)
            return strcmp(CSimData::ms_pstSimData->m_names.GetDisplayName((*(CPlatform **)a)->m_szClassName, (EUnitType)(*(CPlatform **)a)->m_eType),
                          CSimData::ms_pstSimData->m_names.GetDisplayName((*(CPlatform **)b)->m_szClassName, (EUnitType)t2));
        if (IsSubmarineType(t1))
            return s_aSubmarineOrder[t1 - 100] - s_aSubmarineOrder[t2 - 100];
        if (IsSurfaceType(t1))
            return s_aSurfaceOrder[t1] - s_aSurfaceOrder[t2];
        // FITTED: IsLandType(t1) written out.  The original inlines IsLandType here (no out-of-line
        // IsLandType COMDAT in the image); cl inlines only the first two predicates of this chain.
        if (t1 >= 300 && t1 <= 306)
            return s_aLandOrder[t1 - 300] - s_aLandOrder[t2 - 300];
        if (IsAirType(t1))
            return s_aAirOrder[t1 - 200] - s_aAirOrder[t2 - 200];
        if (IsOrdnanceType(t1))
            return s_aOrdnanceOrder[t1 - 400] - s_aOrdnanceOrder[t2 - 400];
        return strcmp(CSimData::ms_pstSimData->m_names.GetDisplayName((*(CPlatform **)a)->m_szClassName, (EUnitType)(*(CPlatform **)a)->m_eType),
                      CSimData::ms_pstSimData->m_names.GetDisplayName((*(CPlatform **)b)->m_szClassName, (EUnitType)t2));
    }
    return s_aCategoryOrder[c1] - s_aCategoryOrder[c2];
}

// FUNCTION: SIMDATA 0x1000e520
void CPlatformsLibrary::SortPlatforms()
{
    if (CSimData::ms_pstSimData)
    {
        qsort(m_sea.m_data, m_sea.m_size, sizeof(void *), ComparePlatforms);
        qsort(m_submarines.m_data, m_submarines.m_size, sizeof(void *), ComparePlatforms);
        qsort(m_air.m_data, m_air.m_size, sizeof(void *), ComparePlatforms);
        qsort(m_land.m_data, m_land.m_size, sizeof(void *), ComparePlatforms);
    }
}

// FUNCTION: SIMDATA 0x1000e580
CPlatform *CPlatformsLibrary::SeekPlatform(char *name, TVector<void *> *list)
{
    STAB_RETV(!name, 0) long hash = HashName(name);   // MIS-06: null name is no match
    for (int i = 0; i < list->size(); i++)
    {
        CPlatform *p = (CPlatform *)(*list)[i];
        if (hash == p->m_nNameHash && !strcmp(name, p->m_szClassName))
            return p;
    }
    return 0;
}

// FUNCTION: SIMDATA 0x1000e630
CPlatform *CPlatformsLibrary::SeekPlatform(char *name, TVector<void *> *list, EUnitType type)
{
    STAB_RETV(!name, 0) long hash = HashName(name);   // MIS-06
    for (int i = 0; i < list->size(); i++)
    {
        CPlatform *p = (CPlatform *)(*list)[i];
        if (hash == p->m_nNameHash && type == p->m_eType && !strcmp(name, p->m_szClassName))
            return p;
    }
    return 0;
}

// FUNCTION: SIMDATA 0x1000e6e0
CPlatform *CPlatformsLibrary::FindPlatformByName(char *name)
{
    CPlatform *p = SeekPlatform(name, &m_sea);
    if (p)
        return p;
    p = SeekPlatform(name, &m_submarines);
    if (p)
        return p;
    p = SeekPlatform(name, &m_air);
    if (p)
        return p;
    return SeekPlatform(name, &m_land);
}

// FUNCTION: SIMDATA 0x1000e730
CPlatform *CPlatformsLibrary::FindPlatform(char *name, EUnitType type)
{
    if (type >= 0 && type <= 105)
        return SeekPlatform(name, &m_sea, type);
    if (type >= 200 && type <= 203)
        return SeekPlatform(name, &m_submarines, type);
    if (type >= 300 && type <= 306)
        return SeekPlatform(name, &m_air, type);
    if (type >= 400 && type <= 408)
        return SeekPlatform(name, &m_land, type);
    return 0;
}

// FUNCTION: SIMDATA 0x1000e7c0
CPlatform *CPlatformsLibrary::FindPlatform(CUnit *unit)
{
    if (!unit)
        return 0;
    return FindPlatform(unit->m_pszClass, (EUnitType)unit->m_eType);
}

// FUNCTION: SIMDATA 0x1000e7e0
CPlatform *CPlatformsLibrary::SeekOrdnancePlatform(char *name)
{
    STAB_RETV(!name, 0) long hash = HashName(name);   // MIS-06
    for (int i = 0; i < m_ordnance.size(); i++)
    {
        CPlatform *p = (CPlatform *)m_ordnance[i];
        if (hash == p->m_nNameHash && !strcmp(name, p->m_szClassName))
            return p;
    }
    return 0;
}

// FUNCTION: SIMDATA 0x1000e890
CPlatform *CPlatformsLibrary::SeekOrdnancePlatform(char *name, EUnitType type)
{
    STAB_RETV(!name, 0) long hash = HashName(name);   // MIS-06
    for (int i = 0; i < m_ordnance.size(); i++)
    {
        CPlatform *p = (CPlatform *)m_ordnance[i];
        if (hash == p->m_nNameHash && type == p->m_eType && !strcmp(name, p->m_szClassName))
            return p;
    }
    return 0;
}

// FUNCTION: SIMDATA 0x1000e950
CPlatform *CPlatformsLibrary::FindOrdnancePlatformByName(char *name)
{
    return SeekOrdnancePlatform(name);
}

// FUNCTION: SIMDATA 0x1000e960
CPlatform *CPlatformsLibrary::FindOrdnancePlatform(char *name, EUnitType type)
{
    return SeekOrdnancePlatform(name, type);
}

// FUNCTION: SIMDATA 0x1000e970
CEquipment *CPlatformsLibrary::FindUnitEquipment(CUnit *unit, char *node)
{
    if (unit && node)
    {
        CPlatform *p = FindPlatform(unit->m_pszClass, (EUnitType)unit->m_eType);
        if (p)
            return p->GetEquipment(node, unit->m_nDate, unit->m_pszLoadout);
    }
    return 0;
}

// FUNCTION: SIMDATA 0x1000e9b0
CSensorCfg *CPlatformsLibrary::FindUnitSensor(CUnit *unit, char *node)
{
    if (unit && node)
    {
        CPlatform *p = FindPlatform(unit->m_pszClass, (EUnitType)unit->m_eType);
        if (p)
            return p->GetSensor(node, unit->m_nDate);
    }
    return 0;
}

// FUNCTION: SIMDATA 0x1000e9f0
char *CPlatformsLibrary::GetPlatformFileName(char *name, EUnitCommander)
{
    CPlatform *p = SeekPlatform(name, &m_sea);
    if (!p)
    {
        p = SeekPlatform(name, &m_submarines);
        if (!p)
        {
            p = SeekPlatform(name, &m_air);
            if (!p)
            {
                p = SeekPlatform(name, &m_land);
                if (!p)
                    return 0;
            }
        }
    }
    return p->m_szFile;
}

// FUNCTION: SIMDATA 0x1000ea50
void CPlatformsLibrary::SavePlatforms(char *, TVector<void *> *list)
{
    for (int i = 0; i < list->size(); i++)
    {
        CPlatform *p = (CPlatform *)(*list)[i];
        char file[512];
        sprintf(file, "%s%s", p->m_szFile, s_szCfgExt);
        CIniFile ini(file, false);
        ini.Empty();
        p->Save(&ini, "Unit");
        ini.SaveFile(true);
    }
}

// FUNCTION: SIMDATA 0x1000eaf0
void CPlatformsLibrary::Save()
{
    SavePlatforms((char *)s_szSeaDir, &m_sea);
    SavePlatforms((char *)s_szSubmarineDir, &m_submarines);
    SavePlatforms((char *)s_szAirDir, &m_air);
    SavePlatforms((char *)s_szLandDir, &m_land);
    SavePlatforms((char *)s_szOrdnanceDir, &m_ordnance);
}

// FUNCTION: SIMDATA 0x1000eb50
// CPlatform `vector deleting destructor'

// (the CLand annotation comes first: the binder breaks this byte-identical tie by order)
// FUNCTION: SIMDATA 0x1000eda0  ??_ECLand@@UAEPAXI@Z
// CLand `vector deleting destructor'

// FUNCTION: SIMDATA 0x1000ebc0  ??_ECSea@@UAEPAXI@Z
// CSea `vector deleting destructor'

// FUNCTION: SIMDATA 0x1000ec80
CSubmarine::~CSubmarine()
{
}

// FUNCTION: SIMDATA 0x1000ec90
// CSubmarine `vector deleting destructor'

// FUNCTION: SIMDATA 0x1000ed20
CAir::~CAir()
{
}

// FUNCTION: SIMDATA 0x1000ed30
// CAir `vector deleting destructor'


// ---------------------------------------------------------------------------------------
// COrdnance
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x1000ee60
COrdnance::COrdnance()
{
}

// FUNCTION: SIMDATA 0x1000ee80
long COrdnance::GetTypeID()
{
    return 0x10003005;
}

// FUNCTION: SIMDATA 0x1000ee90
bool COrdnance::IsType(long id)
{
    return id == 0x10003005 || id == 0x10003000 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x1000eec0
COrdnance::~COrdnance()
{
}

// FUNCTION: SIMDATA 0x1000eed0
// COrdnance `vector deleting destructor'

// FUNCTION: SIMDATA 0x1000ef40
// CPlatformsLibrary `vector deleting destructor'

// ---------------------------------------------------------------------------------------
// Load
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x1000efb0
void CPlatform::Load(void *f, char *sec)
{
    m_szClassName = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "ClassName", 0)); STAB_DO(if (!m_szClassName) m_szClassName = StrDup(""))   // MIS-06: a cfg without ClassName (HashName, the lookups and the sort read it)
    m_bHumanPlayable = Ini(f)->GetPrivateProfileYesNo(sec, "HumanPlayable", false);
    m_szInterior = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "Interior", 0));
    m_eType = Ini(f)->GetPrivateProfileInt(sec, "UnitType", 0);
    m_fMaxSpeed = Ini(f)->GetPrivateProfileFloat(sec, "MaxSpeed", 0.0f);
    m_fLength = Ini(f)->GetPrivateProfileFloat(sec, "Length", 0.0f);
    m_fWidth = Ini(f)->GetPrivateProfileFloat(sec, "Width", 0.0f);
    m_fMast = Ini(f)->GetPrivateProfileFloat(sec, "Mast", 0.0f);
    m_fDisplacement = Ini(f)->GetPrivateProfileFloat(sec, "Displacement", 0.0f);
    m_fRenown = Ini(f)->GetPrivateProfileFloat(sec, "RenownAwarded", 0.0f);
    m_nNameHash = HashName(m_szClassName);

    char key[256];
    sprintf(key, "Loadout %d", 1);
    if (Ini(f)->SectionExists(key))
    {
        TVector<void *> *v = &m_loadouts;
        int i = 1;
        do
        {
            CLoadout *l = new CLoadout;
            l->Load(f, key);
            v->push_back((void *&)l);
            sprintf(key, "Loadout %d", ++i);
        } while (Ini(f)->SectionExists(key));
    }

    // Inline pin (emits no code): cl 13.10 inlines TVector::resize into push_back only at call
    // sites after the end of a `for (init; cond; incr)` statement (re/docs/codegen-recipes.md
    // #12); the original inlines it for m_equipment/m_sensors but not for m_loadouts above.
    // The statement of the original source that did this is not known (cl removes any
    // side-effect-free loop, e.g. `for (k = 0; k < m_loadouts.size(); k++) ;`).
    for (int k = 0; k < 0; k++)
        ;

    char eqpFile[256];
    sprintf(eqpFile, "%s%s", m_szFile, ".eqp");
    CIniFile eqp(eqpFile, false);
    sprintf(key, "Equipment %d", 1);
    if (eqp.SectionExists(key))
    {
        int i = 1;
        do
        {
            CEquipment *e = new CEquipment;
            e->Load(&eqp, key);
            m_equipment.push_back(e);
            sprintf(key, "Equipment %d", ++i);
        } while (eqp.SectionExists(key));
    }

    char snsFile[256];
    sprintf(snsFile, "%s%s", m_szFile, ".sns");
    CIniFile sns(snsFile, false);
    sprintf(key, "Sensor %d", 1);
    if (sns.SectionExists(key))
    {
        int i = 1;
        do
        {
            CSensorCfg *s = new CSensorCfg;
            s->Load(&sns, key);
            m_sensors.push_back(s);
            sprintf(key, "Sensor %d", ++i);
        } while (sns.SectionExists(key));
    }
}

// FUNCTION: SIMDATA 0x1000f450
void CSubmarine::Load(void *f, char *sec)
{
    CPlatform::Load(f, sec);
    m_fMaxSpeedSubmerged = Ini(f)->GetPrivateProfileFloat(sec, "MaxSpeedSubmerged", 0.0f);

    char props[] = "Properties";
    m_fPeriscopeDepth = Ini(f)->GetPrivateProfileFloat(props, "PeriscopeDepth", 0.0f);
    m_fSnorkelDepth = Ini(f)->GetPrivateProfileFloat(props, "SnorkelDepth", 0.0f);
    m_fMaxDepth = Ini(f)->GetPrivateProfileFloat(props, "MaxDepth", 0.0f);
    m_fCrashDepth = Ini(f)->GetPrivateProfileFloat(props, "CrashDepth", 0.0f);
    m_fSurfaceDepth = Ini(f)->GetPrivateProfileFloat(props, "SurfaceDepth", 0.0f);
    m_fTorpLaunchMaxDepth = Ini(f)->GetPrivateProfileFloat(props, "TorpLaunchMaxDepth", 0.0f);
    m_fStormWind = 7.0f;
    char *storm = Ini(f)->GetPrivateProfileStringPtr(props, "StormConditions", "");
    sscanf(storm, "%f,%f", &m_fStormWind, &m_fStormRain);

    char engine[] = "EngineProperties";
    m_afEngine[0] = Ini(f)->GetPrivateProfileFloat(engine, "BackEmergency", 0.0f);
    m_afEngine[1] = Ini(f)->GetPrivateProfileFloat(engine, "BackFull", 0.0f);
    m_afEngine[2] = Ini(f)->GetPrivateProfileFloat(engine, "BackStandard", 0.0f);
    m_afEngine[3] = Ini(f)->GetPrivateProfileFloat(engine, "BackSlow", 0.0f);
    m_afEngine[4] = Ini(f)->GetPrivateProfileFloat(engine, "AllStop", 0.0f);
    m_afEngine[5] = Ini(f)->GetPrivateProfileFloat(engine, "AheadSlow", 0.0f);
    m_afEngine[6] = Ini(f)->GetPrivateProfileFloat(engine, "AheadOneThird", 0.0f);
    m_afEngine[7] = Ini(f)->GetPrivateProfileFloat(engine, "AheadStandard", 0.0f);
    m_afEngine[8] = Ini(f)->GetPrivateProfileFloat(engine, "AheadFull", 0.0f);
    m_afEngine[9] = Ini(f)->GetPrivateProfileFloat(engine, "AheadFlank", 0.0f);
}

// The first date of the aircraft is the earliest start of its radar sensors.
// FUNCTION: SIMDATA 0x1000f6a0
void CAir::Load(void *f, char *sec)
{
    CPlatform::Load(f, sec);
    m_fMinSpeed = Ini(f)->GetPrivateProfileFloat(sec, "MinSpeed", 0.0f);
    m_fMaxRadius = Ini(f)->GetPrivateProfileFloat(sec, "MaxRadius", 0.0f);
    m_nFirstDate = 19451231;
    for (int i = 0; i < m_sensors.size(); i++)
    {
        CSensorCfg *s = m_sensors[i];
        if (STAB_SEL(s->m_szNodeName && s->m_szLinkName && tolower(*s->m_szNodeName) == 'r' && *(long *)s->m_szLinkName != *(long *)"NULL", tolower(*s->m_szNodeName) == 'r' && *(long *)s->m_szLinkName != *(long *)"NULL"))   // MIS-06: sensor without NodeName/LinkName
            m_nFirstDate = m_nFirstDate < s->m_nStartDate ? m_nFirstDate : s->m_nStartDate;
    }
}

// FUNCTION: SIMDATA 0x1000f730
void CSea::Load(void *f, char *sec)
{
    CPlatform::Load(f, sec);
    char key[256];
    sprintf(key, "AirGroup %d", 1);
    if (Ini(f)->SectionExists(key))
    {
        TVector<void *> *v = &m_airGroups;
        int i = 1;
        do
        {
            CAirGroup *g = new CAirGroup;
            g->Load(f, key);
            v->push_back((void *&)g);
            i++;
            sprintf(key, "AirGroup %d", i);
        } while (Ini(f)->SectionExists(key));
    }
}

// FUNCTION: SIMDATA 0x1000f810
CPlatform *CPlatformsLibrary::FindOrdnancePlatform(COrdnanceUnit *unit)
{
    if (!unit)
        return 0;
    return SeekOrdnancePlatform(unit->m_pszClass, (EUnitType)unit->m_eType);
}

// Every sub-directory <dir><Class>\ holding a <Class>.cfg is one platform of the given kind
// (0 sea, 1 submarine, 2 air, 3 land, 4 ordnance).  The [Unit] section is read, and the skins
// <Class>_T01.tga, _T02.tga, ... are counted up to the first missing one (at most 99).
// (A missing directory is not checked: _findnext then runs on the failed handle, as in the
// original.)
// FUNCTION: SIMDATA 0x1000f830
void CPlatformsLibrary::LoadPlatforms(char *dir, TVector<void *> *, int kind)
{
    char mask[256] = "";
    char path[256] = "";
    char file[256] = "";
    strcpy(mask, dir);
    strcat(mask, "*");
    _finddata_t fd;
    long h = _findfirst(mask, &fd);
    if (h == -1)
        { _findclose(h); STAB_DO(return) }      // MIS-24: no pass over the uninitialised fd
    do
    {
        if (STAB_SEL((fd.attrib & _A_SUBDIR) && strcmp(fd.name, ".") && strcmp(fd.name, "..") && strlen(dir) + 2 * strlen(fd.name) + 1 + strlen(s_szCfgExt) < 256, (fd.attrib & _A_SUBDIR) && strcmp(fd.name, ".") && strcmp(fd.name, "..")))   // MIS-25: skip a folder whose path/file does not fit 256
        {
            strcpy(path, dir);
            strcat(path, fd.name);
            strcat(path, "\\");
            strcat(path, fd.name);
            strcpy(file, path);
            strcat(file, s_szCfgExt);
            FILE *fp = fopen(file, "rt");
            if (fp)
            {
                fclose(fp);
                CIniFile ini(file, false);
                CPlatform *p = 0;
                switch (kind)
                {
                case 0:
                    p = new CSea;
                    p->m_szFile = StrDup(path);
                    p->Load(&ini, "Unit");
                    m_sea.push_back(p);
                    break;
                case 1:
                    p = new CSubmarine;
                    p->m_szFile = StrDup(path);
                    p->Load(&ini, "Unit");
                    m_submarines.push_back(p);
                    break;
                case 2:
                    p = new CAir;
                    p->m_szFile = StrDup(path);
                    p->Load(&ini, "Unit");
                    m_air.push_back(p);
                    break;
                case 3:
                    p = new CLand;
                    p->m_szFile = StrDup(path);
                    p->Load(&ini, "Unit");
                    m_land.push_back(p);
                    break;
                case 4:
                    p = new COrdnance;
                    p->m_szFile = StrDup(path);
                    p->Load(&ini, "Unit");
                    m_ordnance.push_back(p);
                    break;
                }
                p->m_nTextures = 0;
                for (int t = 0; t < 99; t++)
                {
                    char tga[512] = "";
                    sprintf(tga, "%s_T%02d.tga", p->m_szFile, t + 1);
                    FILE *tf = fopen(tga, "rt");
                    if (!tf)
                        break;
                    p->m_nTextures++;
                    fclose(tf);
                }
            }
        }
    } while (_findnext(h, &fd) == 0); STAB_DO(_findclose(h))     // MIS-24: the find handle
}

// Air first: ship and land classes look up their aircraft (air groups) when they load.
// FUNCTION: SIMDATA 0x1000fcc0
void CPlatformsLibrary::Load()
{
    Clear();
    LoadPlatforms((char *)s_szAirDir, &m_air, 2);
    LoadPlatforms((char *)s_szSeaDir, &m_sea, 0);
    LoadPlatforms((char *)s_szSubmarineDir, &m_submarines, 1);
    LoadPlatforms((char *)s_szLandDir, &m_land, 3);
    LoadPlatforms((char *)s_szOrdnanceDir, &m_ordnance, 4);
}
