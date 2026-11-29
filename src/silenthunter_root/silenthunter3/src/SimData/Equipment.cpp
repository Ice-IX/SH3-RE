// Equipment.cpp -- the per-date configuration entries of the platforms: equipment, sensors,
// loadouts, the cargo list (Data\Sea\CargoDef.cfg) and the air groups of the airbases.
#include "StdAfx.h"
#include "../Kernel/EngOperators.h"
#include "SimExternalData.h"
#include "../Stability/Stability.h"
static inline CIniFile *Ini(void *f) { return (CIniFile *)f; }

// Named constants: the plain .rdata of this object, ahead of its string literals (the
// original starts the object's .rdata with the section name and a char[256] file name).
static const char s_szCargoEntry[] = "CargoEntry";
static const char s_szCargoDefFile[256] = "Data\\Sea\\CargoDef.cfg";

// One squadron of an air group: an aircraft class and the number of planes.
class CAirSquadron : public CTypeID
{
public:
    char *m_szClass;             // +0x08 Squadron<n>Class
    long m_nPlanes;              // +0x0C Squadron<n>No
    CAir *m_pPlatform;           // +0x10 platform of m_szClass

    CAirSquadron(char *cls, long planes)
    {
        m_szClass = StrDup(cls);
        m_nPlanes = planes;
        m_pPlatform = 0;
    }
    virtual ~CAirSquadron()
    {
        if (m_szClass)
            EngFree(m_szClass);
    }
    virtual long GetTypeID() { return 0x10002200; }
    virtual bool IsType(long id) { return id == 0x10002200 || id == 0x10000000; }
};

// FUNCTION: SIMDATA 0x100054b0
void CEquipment::Save(void *f, char *sec)
{
    Ini(f)->SetPrivateProfileString(sec, "NodeName", m_szNodeName, 0);
    Ini(f)->SetPrivateProfileString(sec, "LinkName", m_szLinkName, 0);
    Ini(f)->SetPrivateProfileInt(sec, "StartDate", m_nStartDate, 0);
    Ini(f)->SetPrivateProfileInt(sec, "EndDate", m_nEndDate, 0);
    if (m_nCargoType != -1)
        Ini(f)->SetPrivateProfileInt(sec, "CargoType", m_nCargoType, 0);
    if (m_szLoadout)
        Ini(f)->SetPrivateProfileString(sec, "Loadout", m_szLoadout, 0);
}

// FUNCTION: SIMDATA 0x10005540
void CSensorCfg::Save(void *f, char *sec)
{
    Ini(f)->SetPrivateProfileString(sec, "NodeName", m_szNodeName, 0);
    Ini(f)->SetPrivateProfileString(sec, "LinkName", m_szLinkName, 0);
    Ini(f)->SetPrivateProfileInt(sec, "StartDate", m_nStartDate, 0);
    Ini(f)->SetPrivateProfileInt(sec, "EndDate", m_nEndDate, 0);
}

// FUNCTION: SIMDATA 0x100055a0
void CLoadout::Save(void *f, char *sec)
{
    Ini(f)->SetPrivateProfileString(sec, "Name", m_szName, 0);
    Ini(f)->SetPrivateProfileInt(sec, "Type", m_nType, 0);
    Ini(f)->SetPrivateProfileInt(sec, "StartDate", m_nStartDate, 0);
    Ini(f)->SetPrivateProfileInt(sec, "EndDate", m_nEndDate, 0);
}

// (folded with CUnitsRoster::Clear)
// FUNCTION: SIMDATA 0x10005600
void CCargoList::Clear()
{
    ClearTypeIDVector(&m_cargo);
}

// FUNCTION: SIMDATA 0x10005610
void CAirGroup::Save(void *f, char *sec)
{
    Ini(f)->SetPrivateProfileInt(sec, "StartDate", m_nStartDate, 0);
    Ini(f)->SetPrivateProfileInt(sec, "EndDate", m_nEndDate, 0);
    for (int i = 0; i < m_nSquadrons; i++) {
        if (m_squadrons[i]) {
            char key[256];
            sprintf(key, "Squadron%dClass", i + 1);
            Ini(f)->SetPrivateProfileString(sec, key, m_squadrons[i]->m_szClass, 0);
            sprintf(key, "Squadron%dNo", i + 1);
            Ini(f)->SetPrivateProfileInt(sec, key, m_squadrons[i]->m_nPlanes, 0);
        }
    }
}

// FUNCTION: SIMDATA 0x100056e0
// CAirSquadron::GetTypeID
// FUNCTION: SIMDATA 0x100056f0
// CAirSquadron::IsType
// FUNCTION: SIMDATA 0x10005710
// CAirSquadron scalar deleting destructor

// FUNCTION: SIMDATA 0x10005750
CEquipment::CEquipment()
{
    m_szLinkName = 0;
    m_szNodeName = 0;
    m_nStartDate = 19380101;
    m_nEndDate = 19451231;
    m_nCargoType = -1;
    m_szLoadout = 0;
}

// FUNCTION: SIMDATA 0x10005780
long CEquipment::GetTypeID()
{
    return 0x10002051;
}

// FUNCTION: SIMDATA 0x10005790
bool CEquipment::IsType(long id)
{
    return id == 0x10002051 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x100057b0
CEquipment::~CEquipment()
{
    if (m_szLinkName)
        EngFree(m_szLinkName);
    if (m_szNodeName)
        EngFree(m_szNodeName);
    if (m_szLoadout)
        EngFree(m_szLoadout);
}

// [Equipment n] of a <Class>.eqp: the object LinkName is mounted at node NodeName of the unit's
// 3D model between StartDate and EndDate (so a class's guns, AA and radars change over the war;
// CPlatform::GetEquipment picks the entry for a node and date).
// FUNCTION: SIMDATA 0x100057f0
void CEquipment::Load(void *f, char *sec)
{
    m_szNodeName = SIMDATA_INI_NAME(StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "NodeName", 0)));   // IniParserFix (SimData.h)
    m_szLinkName = SIMDATA_INI_NAME(StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "LinkName", 0)));
    m_nStartDate = Ini(f)->GetPrivateProfileInt(sec, "StartDate", 19380101);
    m_nEndDate = Ini(f)->GetPrivateProfileInt(sec, "EndDate", 19451231);
    m_nCargoType = Ini(f)->GetPrivateProfileInt(sec, "CargoType", -1);
    m_szLoadout = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "Loadout", 0));
}

// FUNCTION: SIMDATA 0x10005890
CSensorCfg::CSensorCfg()
{
    m_szLinkName = 0;
    m_szNodeName = 0;
    m_nStartDate = 19380101;
    m_nEndDate = 19451231;
}

// FUNCTION: SIMDATA 0x100058c0
long CSensorCfg::GetTypeID()
{
    return 0x10002001;
}

// FUNCTION: SIMDATA 0x100058d0
bool CSensorCfg::IsType(long id)
{
    return id == 0x10002001 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x100058f0
CSensorCfg::~CSensorCfg()
{
    if (m_szLinkName)
        EngFree(m_szLinkName);
    if (m_szNodeName)
        EngFree(m_szNodeName);
}

// FUNCTION: SIMDATA 0x10005930
void CSensorCfg::Load(void *f, char *sec)
{
    m_szNodeName = SIMDATA_INI_NAME(StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "NodeName", 0)));   // IniParserFix (SimData.h)
    m_szLinkName = SIMDATA_INI_NAME(StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "LinkName", 0)));
    m_nStartDate = Ini(f)->GetPrivateProfileInt(sec, "StartDate", 19380101);
    m_nEndDate = Ini(f)->GetPrivateProfileInt(sec, "EndDate", 19451231);
}

// FUNCTION: SIMDATA 0x100059b0
CLoadout::CLoadout()
{
    m_szName = 0;
    m_nStartDate = 19380101;
    m_nEndDate = 19451231;
    m_nType = 0;
}

// FUNCTION: SIMDATA 0x100059e0
long CLoadout::GetTypeID()
{
    return 0x10002071;
}

// FUNCTION: SIMDATA 0x100059f0
bool CLoadout::IsType(long id)
{
    return id == 0x10002071 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x10005a10
CLoadout::~CLoadout()
{
    if (m_szName)
        EngFree(m_szName);
}

// FUNCTION: SIMDATA 0x10005a40
void CLoadout::Load(void *f, char *sec)
{
    m_szName = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "Name", 0));
    m_nType = Ini(f)->GetPrivateProfileInt(sec, "Type", 0);
    m_nStartDate = Ini(f)->GetPrivateProfileInt(sec, "StartDate", 19380101);
    m_nEndDate = Ini(f)->GetPrivateProfileInt(sec, "EndDate", 19451231);
}

// FUNCTION: SIMDATA 0x10005ab0
CCargoList::CCargoList()
{
}

// FUNCTION: SIMDATA 0x10005af0
CCargoList::~CCargoList()
{
    Clear();
}

// FUNCTION: SIMDATA 0x10005b20
void CCargoList::Save()
{
    CIniFile ini(s_szCargoDefFile, false);
    ini.Empty();
    for (int i = 0; i < m_cargo.size(); i++) {
        char sec[256];
        sprintf(sec, "%s %d", s_szCargoEntry, i + 1);
        ((CEquipment *)m_cargo[i])->Save(&ini, sec);
    }
    ini.SaveFile(true);
}

// FUNCTION: SIMDATA 0x10005bc0
CAirGroup::CAirGroup()
{
    m_nStartDate = 19380101;
    m_nEndDate = 19451231;
    m_nSquadrons = 0;
    for (int i = 0; i < 10; i++)
        m_squadrons[i] = 0;
    m_fMaxRadius = 0;
}

// FUNCTION: SIMDATA 0x10005c00
long CAirGroup::GetTypeID()
{
    return 0x10002201;
}

// FUNCTION: SIMDATA 0x10005c10
bool CAirGroup::IsType(long id)
{
    return id == 0x10002201 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x10005c30
CAirGroup::~CAirGroup()
{
    for (int i = 0; i < 10; i++) {
        if (m_squadrons[i])
            delete m_squadrons[i];
    }
}

// [AirGroup n] of a ship or land class: StartDate, EndDate and Squadron1Class/Squadron1No ..
// Squadron10Class/No (stops at the first missing class).  Each squadron's aircraft class must
// already be in the platforms library (the air classes are loaded first); the group's radius is
// the largest MaxRadius of its aircraft.
// FUNCTION: SIMDATA 0x10005c60
void CAirGroup::Load(void *f, char *sec)
{
    m_nStartDate = Ini(f)->GetPrivateProfileInt(sec, "StartDate", 19380101);
    m_nEndDate = Ini(f)->GetPrivateProfileInt(sec, "EndDate", 19451231);
    int i;
    for (i = 0; i < 10; i++) {
        char key[256];
        sprintf(key, "Squadron%dClass", i + 1);
        char *cls = Ini(f)->GetPrivateProfileStringPtr(sec, key, 0);
        sprintf(key, "Squadron%dNo", i + 1);
        long planes = Ini(f)->GetPrivateProfileInt(sec, key, 0);
        if (!cls) {
            m_nSquadrons = i;
            break;
        }
        m_squadrons[i] = new CAirSquadron(cls, planes);
        m_nSquadrons = i + 1;
        m_squadrons[i]->m_pPlatform =
            (CAir *)CSimData::ms_pstSimData->m_platforms.FindPlatformByName(m_squadrons[i]->m_szClass);
        if (!m_squadrons[i]->m_pPlatform && WriteMessage) {
            char msg[256];
            sprintf(msg, STAB_SEL("The air entry of class %.180s not found in the platforms library", "The air entry of class %s not found in the platforms library"), cls);   // MIS-04 (note): msg[256]
            WriteMessage(msg);
        }
    }
    m_fMaxRadius = 0;
    for (i = 0; i < m_nSquadrons; i++)
        m_fMaxRadius = STAB_SEL(m_squadrons[i]->m_pPlatform ? __max(m_fMaxRadius, m_squadrons[i]->m_pPlatform->m_fMaxRadius) : m_fMaxRadius, __max(m_fMaxRadius, m_squadrons[i]->m_pPlatform->m_fMaxRadius));   // MIS-04: a squadron class not in the library
}

// FUNCTION: SIMDATA 0x10005e30
// CEquipment vector deleting destructor
// FUNCTION: SIMDATA 0x10005f00
// CSensorCfg vector deleting destructor
// FUNCTION: SIMDATA 0x10005fb0
// CLoadout vector deleting destructor
// FUNCTION: SIMDATA 0x10006040
// CCargoList vector deleting destructor
// FUNCTION: SIMDATA 0x100060f0
// CAirGroup vector deleting destructor

// Data\Sea\CargoDef.cfg: [CargoEntry 1], [CargoEntry 2], ... in the CEquipment layout (LinkName,
// NodeName, StartDate, EndDate, CargoType, Loadout); which object is shown for which cargo type
// is decided by the game, not here.
// FUNCTION: SIMDATA 0x10006190
void CCargoList::Load()
{
    CIniFile ini(s_szCargoDefFile, false);
    Clear();
    char sec[256];
    sprintf(sec, "%s %d", s_szCargoEntry, 1);
    if (ini.SectionExists(sec)) {
        int n = 1;
        do {
            CEquipment *e = new CEquipment();
            e->Load(&ini, sec);
            m_cargo.push_back(e);
            sprintf(sec, "%s %d", s_szCargoEntry, ++n);
        } while (ini.SectionExists(sec));
    }
}

#ifdef STAB_ENABLED
// [Stability] IniParserFix (INI-PARSER, SimData.h SIMDATA_INI_NAME): the StrDup copy of a name read from an ini value
// without its leading / trailing spaces and tabs (here, OrdnanceUnit.cpp and RandomUnits.cpp); off: s unchanged.
STAB_SWITCH(IniParserFix, 1)
char *SimData_IniName(char *s)
{
    return STAB_FIX(IniParserFix) ? StabTrimBlanks(s) : s;
}
#endif
