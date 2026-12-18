// SimData.h - public interface of SimData.dll (mission/campaign data: units, groups,
// waypoints, triggers, objectives, platforms library, rosters, date helpers).
//
// Original header name unknown; the DLL's inline helpers live in
// simdata\SimExternalData.h (see that file).
//
// IMPORTANT: sh3.exe calls every SimData.dll *function* through the import jmp thunk,
// so the original header did NOT declare them __declspec(dllimport).  The only
// imported data symbol, CSimData::ms_pstSimData, must be dllimport (data cannot go
// through a thunk) and is declared so individually (SIMDATA_DATA).
//
// Class bodies are generated from the export table (every exported member, with
// virtual functions in vtable order where the vtables are known; inheritance from the
// `vftable'{for X} names and the constructors).  Data layouts are only given where
// recovered; classes without data members here are NOT complete (see
// ENGINE_HEADERS.md).  Copy constructors taking `const &` and operator= are
// compiler-generated and therefore not declared.
#ifndef SIMDATA_SIMDATA_H
#define SIMDATA_SIMDATA_H
#if _MSC_VER > 1000
#pragma once
#endif
#ifndef SIMDATA_EXPORTS
#include <windows.h>
#else
// DLL build: StdAfx.h includes windows.h and math.h after this header (PCH inline functions
// defined ahead of the classes delay cl's generation of their ??_E/inline members).
struct _SYSTEMTIME;
extern "C" __declspec(dllimport) double (__cdecl atan2)(double, double);   // (__cdecl atan2): not the VS2022 build's sh3_math.h redirect
extern "C" __declspec(dllimport) double __cdecl sqrt(double);
#endif
#include "../../../lib/include/TVector.h"
#include "../MessageNet/IMessageNet.h"
#ifndef SIMDATA_EXPORTS
#include "SimExternalData.h"   // relative to this header: gives the original lowercased-path __FILE__
#else
// DLL build: SimExternalData.h is not part of the PCH; every TU includes it after StdAfx.h
char *StrDup(char const *s);
#endif
#ifdef SIMDATA_EXPORTS
#define SIMDATA_API __declspec(dllexport)
#define SIMDATA_DATA
#else
#define SIMDATA_API
#define SIMDATA_DATA __declspec(dllimport)
#endif
#ifndef ENG_STATIC_ASSERT   // compile-time checks usable by VC7.1 (no static_assert).  D10 (docs/modernization/STAGE3C_WORKPLAN.md): ENG_ASSERT_SIZE / _OFFSET = the in-memory x86 layout, checked on x86 only; ENG_ASSERT_ARCH(sizeof / offsetof, x86, x64) = checked on both (save / network / mod structures, our modules' interfaces)
#define ENG_CAT2_(a, b) a##b
#define ENG_CAT_(a, b) ENG_CAT2_(a, b)
#define ENG_STATIC_ASSERT(cond) typedef char ENG_CAT_(eng_static_assert_, __LINE__)[(cond) ? 1 : -1]
#define ENG_ASSERT_SIZE(type, size) ENG_STATIC_ASSERT(sizeof(void *) != 4 || sizeof(type) == (size))
#define ENG_ASSERT_OFFSET(type, member, off) ENG_STATIC_ASSERT(sizeof(void *) != 4 || offsetof(type, member) == (off))
#define ENG_ASSERT_ARCH(value, x86, x64) ENG_STATIC_ASSERT((value) == (sizeof(void *) == 4 ? (x86) : (x64)))
#endif
#ifndef ENG_NO_IMPLICIT_MOVE   // as Kernel.h: no exported implicit move members under VS2022 (stage 3a)
#if defined(_MSC_VER) && _MSC_VER >= 1900
#define ENG_NO_IMPLICIT_MOVE(T) T &operator=(const T &) = default;
#else
#define ENG_NO_IMPLICIT_MOVE(T)
#endif
#endif
#if !defined(ENG_X64_OR_X86) && defined(_WIN64)   // as Kernel.h, which comes first in every image (a test may include this header alone); 7 blank lines went for these, so __LINE__ below is unchanged
#define ENG_HIDES(w) __pragma(warning(suppress: w))
#define ENG_X64_OR_X86(x64, x86) x64
#elif !defined(ENG_X64_OR_X86)
#define ENG_HIDES(w)
#define ENG_X64_OR_X86(x64, x86) x86
#endif
class CIniFile;   // FileManager.dll
enum EUnitType { EUnitType_0 };
enum EUnitSide { EUnitSide_0 };
enum EUnitCommander { EUnitCommander_0 };
enum ECargoType { ECargoType_0 };
enum ECrewRating { ECrewRating_0 };
enum EEditedLayer { EEditedLayer_0 };
enum EEvent { EEvent_0 };
enum EObjective { EObjective_0 };
enum EObjectiveType { EObjectiveType_0 };
enum ETonnageType { ETonnageType_0 };
enum ETrigObjState { ETrigObjState_0 };
enum ETrigger { ETrigger_0 };
class CAir;
class CAirGroup;
class CCargoList;
class CClassRoster;
class CCountry;
class CDefSideEntry;
class CDefaultSideList;
class CDisplayNames;
class CEarthCoords;
class CEquipment;
class CEvent;
class CEventMessage;
class CEventUpdInst;
class CEventUpdObj;
class CLand;
class CLoadout;
class CMEditorParams;
class CMapNote;
class CMapPos;
class CMapZone;
class CMissEngineObj;
class CMissObjID;
class CMission;
class CName;
class CObjDestroyClass;
class CObjReach;
class CObjTonnage;
class CObjective;
class COrdnance;
class COrdnanceUnit;
class CPlatform;
class CPlatformsLibrary;
class CRandomUnit;
class CRandomUnitGroup;
class CRandomUnitGroupInst;
class CSea;
class CSensorCfg;
class CSimData;
class CSubmarine;
class CTrigClassDestroyed;
class CTrigObjective;
class CTrigReach;
class CTrigTime;
class CTrigTonnage;
class CTrigUnitDestroyed;
class CTrigger;
class CTypeID;
class CUnit;
class CUnitGroup;
class CUnitNamesList;
class CUnitNamesMap;
class CUnitsRoster;
class CUsedNamesMap;
class CWaypoint;
class CWaypointList;
struct sNameInfo;
#ifdef SIMDATA_EXPORTS
class SIMDATA_API CTypeID
{
public:
    ENG_X64_OR_X86(intptr_t, long) m_lTypeID;   // +0x04 (x64 +0x08: pointer-sized, sh3.exe / SH3Sim keep pointers in it: the unit's commander, a trigger's zone / objective)
public:
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    virtual void Load(void *,char *);   // slot 2
    virtual void Save(void *,char *);   // slot 2
    // inline in the DLL, defined in SimExternalData.h (outside the PCH): every SimData TU
    // inlines them (see MissionObjects.cpp)
    virtual ~CTypeID();   // slot 4
    CTypeID();
    CTypeID(CTypeID *);
};
#else
// sh3.exe does not import CTypeID/CEarthCoords: it has its own vtables (CTypeID 0x5264d0,
// CEarthCoords 0x5264e4) and inline bodies (GetTypeID returns 0x10000000/0x20000000), so the
// client view of both classes is inline (presumably the original simdata\SimExternalData.h).
class CTypeID
{
public:
    ENG_X64_OR_X86(intptr_t, long) m_lTypeID;   // +0x04 (x64 +0x08: pointer-sized, sh3.exe / SH3Sim keep pointers in it: the unit's commander, a trigger's zone / objective)
public:
    CTypeID() { m_lTypeID = 0; }
    CTypeID(const CTypeID &o) { m_lTypeID = o.m_lTypeID; }
    virtual long GetTypeID() { return 0x10000000; }
    virtual bool IsType(long id) { return id == 0x10000000; }
    virtual void Load(void *, char *) {}
    virtual void Save(void *, char *) {}
    virtual ~CTypeID() {}
};
#endif

ENG_ASSERT_SIZE(CTypeID, 0x8);

class SIMDATA_API CPlatform : public CTypeID
{
public:
    // (SIMDATA-B) layout from the ctor/Load/Save, SimData.dll 0x1000d6a0/0x1000efb0
    char *m_szClassName;         // +0x08 ClassName
    long m_eType;                // +0x0C UnitType (EUnitType)
    char *m_szFile;              // +0x10 cfg path without extension (Data\Sea\X\X)
    float m_fMaxSpeed;           // +0x14 MaxSpeed
    float m_fLength;             // +0x18 Length
    float m_fWidth;              // +0x1C Width
    float m_fMast;               // +0x20 Mast
    float m_fDisplacement;       // +0x24 Displacement (tonnage)
    float m_fRenown;             // +0x28 RenownAwarded
    bool m_bHumanPlayable;       // +0x2C HumanPlayable
    char *m_szInterior;          // +0x30 Interior
    TVector<CEquipment *> m_equipment;  // +0x34 <file>.eqp "Equipment %d"
    TVector<void *> m_loadouts;         // +0x44 "Loadout %d" (CLoadout)
    TVector<CSensorCfg *> m_sensors;    // +0x54 <file>.sns "Sensor %d"
    long m_nTextures;            // +0x64 number of <file>_T%02d.tga skins
    long m_nNameHash;            // +0x68 hash of m_szClassName (h = h * 33 + c)
public:
    virtual ~CPlatform();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    virtual void Load(void *,char *);   // slot 2
    virtual void Save(void *,char *);   // slot 3
    CPlatform();
    CEquipment * GetEquipment(char *,long,char *);
    CSensorCfg * GetSensor(char *,long);
};

class SIMDATA_API CAir : public CPlatform
{
public:
    float m_fMinSpeed;           // +0x6C MinSpeed
    float m_fMaxRadius;          // +0x70 MaxRadius
    long m_nFirstDate;           // +0x74 earliest StartDate of the radar sensors (yyyymmdd)
public:
    virtual ~CAir();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    virtual void Load(void *,char *);   // slot 2
    virtual void Save(void *,char *);   // slot 3
    CAir();
};

// One squadron of an air group: an aircraft class and the number of planes (Equipment.cpp; sh3.exe's air strikes
// read m_nPlanes / m_pPlatform).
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
    virtual ~CAirSquadron();
    virtual long GetTypeID() { return 0x10002200; }
    virtual bool IsType(long id) { return id == 0x10002200 || id == 0x10000000; }
};
class SIMDATA_API CAirGroup : public CTypeID
{
public:
    // (SIMDATA-B, from the ctor 0x10005bc0, Save 0x10005610 and CSea::GetAirGroup)
    long m_unused_08;            // +0x08 (not set by the ctor; no access in SimData or sh3.exe's sources)
    long m_nStartDate;           // +0x0C StartDate
    long m_nEndDate;             // +0x10 EndDate
    CAirSquadron *m_squadrons[10]; // +0x14 Squadron<n>Class / Squadron<n>No (Equipment.cpp)
    long m_nSquadrons;           // +0x3C
    float m_fMaxRadius;          // +0x40 largest CAir::m_fMaxRadius of the squadrons
public:
    virtual ~CAirGroup();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    virtual void Load(void *,char *);   // slot 2
    virtual void Save(void *,char *);   // slot 3
    CAirGroup();
};

class SIMDATA_API CCargoList
{
public:
    TVector<void *> m_cargo;     // +0x04 (layout from the ctor, SimData.dll 0x10005ab0)
public:
    virtual ~CCargoList();   // slot 0 (secondary vtable)
    virtual void Load();   // slot 1
    virtual void Save();   // slot 2
    void Clear();
    CCargoList();
};

class SIMDATA_API CClassRoster : public CTypeID
{
public:
    // (SIMDATA-B) one unit class of a country roster (Data\Roster\<country>\<kind>\<class>.cfg)
    char *m_szClassName;         // +0x08 ClassName
    long m_eType;                // +0x0C UnitType (-1)
    long m_nAppearanceDate;      // +0x10 AppearanceDate (19380101)
    long m_nDisappearanceDate;   // +0x14 DisappearanceDate (19451231)
    char *m_szDisplayName;       // +0x18 DisplayName
    CPlatform *m_pPlatform;      // +0x1C LinkClassesToPlatforms
    CCountry *m_pCountry;        // +0x20 owning country (LoadRoster)
    long m_nNameHash;            // +0x24 HashName(m_szClassName)
    TVector<void *> m_names;     // +0x28 CName* "Unit %d"
public:
    virtual ~CClassRoster();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    virtual void Load(void *,char *);   // slot 2
    virtual void Save(void *,char *);   // slot 3
    void Clear();
    CClassRoster();
};

ENG_HIDES(4264) class SIMDATA_API CCountry : public CTypeID   // Save(char *) / Load(char *) overload CTypeID::Save / Load(void *, char *)
{
public:
    // (SIMDATA-B) a country of the units roster (Data\Roster\<country>\)
    char *m_szName;              // +0x08
    long m_nNameHash;            // +0x0C
    TVector<void *> m_rosters[5];  // +0x10 CClassRoster* by kind: Sea, Submarine, Air, Land, Ordnance
public:
    virtual ~CCountry();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    void Clear();
    CCountry(char *);
    CClassRoster * FindClassRosterByName(char *);  // *
private:
    void SaveRoster(char *,TVector<void *> *);
public:
    ENG_HIDES(4263) void Save(char *);
    CClassRoster * FindClassRosterByType(EUnitType,TVector<void *> &);  // *
private:
    void LoadRoster(char *,TVector<void *> *);
public:
    ENG_HIDES(4263) void Load(char *);
};

ENG_ASSERT_SIZE(CClassRoster, 0x38);
ENG_ASSERT_SIZE(CCountry, 0x60);

class SIMDATA_API CDefSideEntry : public CTypeID
{
public:
    char *m_szCountry;           // +0x08 Country
    long m_nSide;                // +0x0C Side (EUnitSide)
    long m_nStartDate;           // +0x10 StartDate (yyyymmdd, default 19380101)
    long m_nEndDate;             // +0x14 EndDate (default 19451231)
    long m_nHash;                // +0x18 hash of m_szCountry
public:
    virtual ~CDefSideEntry();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    virtual void Load(void *,char *);   // slot 2
    virtual void Save(void *,char *);   // slot 3
    CDefSideEntry();
};

class SIMDATA_API CDefaultSideList
{
public:
    TVector<void *> m_entries;   // +0x04 (layout from the ctor, SimData.dll 0x10004df0)
    TVector<long> m_dates;       // +0x14 the dates on which some side changes
public:
    virtual ~CDefaultSideList();   // slot 0 (secondary vtable)
    virtual void Load();   // slot 1
    virtual void Save();   // slot 2
    CDefaultSideList();
    void Clear();
    EUnitSide GetCountryDefSide(char *,long);  // *
    bool SideChangedDate(long);
};

class SIMDATA_API CDisplayNames
{
public:
    char *m_szLanguage;          // +0x00
    CIniFile *m_apNames[5];      // +0x04 <lang>Names.cfg of Data\Sea\ .. Data\Ordnance\ (LoadNames)
    CIniFile *m_pClassNames;     // +0x18 Data\Roster\<lang>.cfg: [ClassNames] category names
public:
    void Clear();
    void LoadNames();
    char * GetMainCatName(EUnitType);
    char * GetSubCatName(EUnitType);
    char * GetClassCatName(EUnitType);
    char * GetDisplayName(char *,EUnitType);
    CDisplayNames();
    ~CDisplayNames();
    void SetLanguage(char *);
};

#ifdef SIMDATA_EXPORTS
class SIMDATA_API CEarthCoords : public CTypeID
{
public:
    double m_dX;                 // +0x08 east-west (sh3.exe: x)
    double m_dZ;                 // +0x10 north-south (sh3.exe: z)
    float  m_fY;                 // +0x18 altitude (size 0x20 by alignment; no explicit pad: the
                                 // copy constructors copy only +0x04..+0x1b)
public:
    // the default/copy ctors and the dtor are inline in the DLL: every SimData TU inlines them
    // (out-of-line copies in MissionObjects.cpp; e.g. CRandomUnitGroup ctors 0x100103f0/0x10010980)
    virtual ~CEarthCoords();   // slot 0 (secondary vtable); inline, SimExternalData.h
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    CEarthCoords();   // inline, SimExternalData.h
    CEarthCoords(CEarthCoords *o);   // inline, SimExternalData.h
    CEarthCoords(double,double,float);
    void NormalizeCoords();
    void OffsetWithMeters(double,double,float);
    double DistanceTo(CEarthCoords &);
    // exported inline members: emitted in the PCH object (StdAfx, 0x10014a10..0x10014b01)
    void OffsetWithKM(double dx, double dz)
    {
        m_dX += dx * 1000.0;
        m_dZ += dz * 1000.0;
        NormalizeCoords();
    }
    float FastDistanceTo(CEarthCoords &to)
    {
        float dx = (float)(m_dX - to.m_dX);
        float dz = (float)(m_dZ - to.m_dZ);
        float dy = m_fY - to.m_fY;
        float d = dx * dx + dz * dz + dy * dy;
        *(unsigned long *)&d = (*(unsigned long *)&d >> 1) + 0x1fbc4b00;
        return d;
    }
    float AngleTo(CEarthCoords &to)
    {
        float a = (float)atan2(to.m_dX - m_dX, to.m_dZ - m_dZ) * 57.295776f;
        if (a < 0.0f)
            a += 360.0f;
        return a;
    }
    float VertAngleTo(CEarthCoords &to)
    {
        float dx = (float)(to.m_dX - m_dX);
        float dz = (float)(to.m_dZ - m_dZ);
        float dy = to.m_fY - m_fY;
        float a = (float)atan2((double)dy, sqrt((double)(dx * dx + dz * dz))) * 57.295776f;
        if (a < 0.0f)
            a += 360.0f;
        return a;
    }
};

#else
class CEarthCoords : public CTypeID
{
public:
    double m_dX;                 // +0x08 east-west
    double m_dZ;                 // +0x10 north-south
    float  m_fY;                 // +0x18 altitude
    // +0x1c: alignment padding only (an explicit pad member would be copied by operator=, sh3.exe copies +4..+0x1b)
public:
    CEarthCoords() { m_dX = 0.0; m_dZ = 0.0; m_fY = 0.0f; }
    CEarthCoords(const CEarthCoords &o) : CTypeID(o) { m_dX = o.m_dX; m_dZ = o.m_dZ; m_fY = o.m_fY; }
    CEarthCoords(double x, double z, float y) { m_dX = x; m_dZ = z; m_fY = y; }   // inline (sh3.exe 0x4ab2b0)
    virtual long GetTypeID() { return 0x20000000; }
    virtual bool IsType(long id) { return id == 0x20000000 || id == 0x10000000; }
    virtual ~CEarthCoords() {}
    void NormalizeCoords();      // sh3.exe's own copy (0x4ab1e0)
    float AngleTo(CEarthCoords &to);         // sh3.exe's own copy (0x4909c0): bearing in degrees
    float FastDistanceTo(CEarthCoords &to);  // sh3.exe's own copy (0x4ab260)
    void OffsetWithMeters(double dx, double dz, float dy);  // MissionEngine.dll's own copy (0x10001190)
    double DistanceTo(CEarthCoords &to);     // sh3.exe's own copy (0x440c70): exact 3-D distance
};
#endif

ENG_ASSERT_SIZE(CEarthCoords, 0x20);

class SIMDATA_API CMapPos : public CEarthCoords
{
public:
#ifdef SIMDATA_EXPORTS
    // inline in the DLL (like CTypeID/CEarthCoords, SimExternalData.h): see the
    // CRandomUnitGroup/CUnit ctors
#endif
    virtual ~CMapPos();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    virtual void Load(void *,char *);   // slot 2
    virtual void Save(void *,char *);   // slot 3
    CMapPos();   // DLL: inline, SimExternalData.h
    CMapPos(double,double,float);
    CMapPos(CMapPos *);   // DLL: inline, SimExternalData.h
    void RandomizeWithDistance(float);
};

ENG_ASSERT_SIZE(CMapPos, 0x20);

class SIMDATA_API CEquipment : public CTypeID
{
public:
    // (SIMDATA-B, from CPlatform::GetEquipment and the Save at 0x100054b0)
    char *m_szLinkName;          // +0x08 LinkName
    char *m_szNodeName;          // +0x0C NodeName (GetEquipment matches its first 3 chars)
    long m_nStartDate;           // +0x10 StartDate
    long m_nEndDate;             // +0x14 EndDate
    long m_nCargoType;           // +0x18 CargoType
    char *m_szLoadout;           // +0x1C Loadout
public:
    virtual ~CEquipment();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    virtual void Load(void *,char *);   // slot 2
    virtual void Save(void *,char *);   // slot 3
    CEquipment();
};

class SIMDATA_API CMissObjID
{
public:
    MsgNet::SIDNet m_ID;         // +0x04
    CTypeID       *m_pTypeIDObj; // +0x08 (GetTypeIDObj)
public:
    virtual ~CMissObjID();   // slot 0 (secondary vtable)
    CMissObjID(CTypeID *);
#ifdef SIMDATA_EXPORTS
    // inline in the DLL: emitted in StdAfx.obj, folded (ICF) with TVector<void *>::size at 0x10014670
    CTypeID * GetTypeIDObj() { return m_pTypeIDObj; }
#else
    CTypeID * GetTypeIDObj();
#endif
};

ENG_ASSERT_SIZE(CMissObjID, 0xC);

class SIMDATA_API CLand : public CPlatform
{
public:
    TVector<void *> m_airGroups; // +0x6C CAirGroup* "AirGroup %d"
public:
    virtual ~CLand();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    virtual void Load(void *,char *);   // slot 2
    virtual void Save(void *,char *);   // slot 3
    CLand();
    CAirGroup * GetAirGroup(long);  // *
};

class SIMDATA_API CLoadout : public CTypeID
{
public:
    char *m_szName;              // +0x08 Name
    long m_nStartDate;           // +0x0C StartDate
    long m_nEndDate;             // +0x10 EndDate
    long m_nType;                // +0x14 Type
public:
    virtual ~CLoadout();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    virtual void Load(void *,char *);   // slot 2
    virtual void Save(void *,char *);   // slot 3
    CLoadout();
};

class SIMDATA_API CMEditorParams
{
public:
    float m_fInitLongOff;        // +0x04
    float m_fInitLatOff;         // +0x08
    long m_nZoomIndex;           // +0x0C
public:
    virtual ~CMEditorParams();   // slot 0 (secondary vtable)
    virtual void Load(void *,char *);   // slot 1
    virtual void Save(void *,char *);   // slot 2
    CMEditorParams();
};

class SIMDATA_API CMapNote : public CMapPos
{
public:
    char *m_szTitle;             // +0x20
    char *m_szText;              // +0x24
public:
    virtual ~CMapNote();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    virtual void Load(void *,char *);   // slot 2
    virtual void Save(void *,char *);   // slot 3
    CMapNote(char *,char *,float,float);
    CMapNote();
    CMapNote(CMapNote *);
};


class SIMDATA_API CMapZone : public CMapPos
{
public:
    // Centre = the CMapPos base (Long/Lat/Height).  Read by sh3.exe 0x4b9d00 (player inside a
    // trigger zone).  The ctor is CMapZone(name, radius, maxHeight, minHeight).
    char  *m_szName;             // +0x20 Name
    float  m_fRadius;            // +0x24 Radius, km
    float  m_fMaxDepth;          // +0x28 MaxHeight (players above/below are outside)
    float  m_fMinDepth;          // +0x2C MinHeight
public:
    virtual ~CMapZone();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    virtual void Load(void *,char *);   // slot 2
    virtual void Save(void *,char *);   // slot 3
    CMapZone(char *,float,float,float);
    CMapZone();
    CMapZone(CMapZone *);
};
ENG_ASSERT_OFFSET(CMapZone, m_fRadius, 0x24);
ENG_ASSERT_OFFSET(CMapZone, m_fMinDepth, 0x2C);

// (class order: CWaypoint and CWaypointList follow CMapZone, the CEvent family follows the CTrig
// family.  The original header's order is unknown.)
class SIMDATA_API CWaypoint : public CMapPos
{
public:
    // (MissionEngine.dll) the position is the CMapPos base
    float m_fSpeed;              // +0x20 Speed: speed from this waypoint on (knots)
    float m_fRadius;             // +0x24 Radius
    long m_nJumpTo;              // +0x28 Loop: waypoint to continue with instead of the next one (<0: none)
    long m_nJumpChance;          // +0x2C LoopProbability: percent chance of taking m_nJumpTo
    CTypeID *m_pParent;          // +0x30 owning unit/group (SetWaypointsParent)
    virtual ~CWaypoint();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    virtual void Load(void *,char *);   // slot 2
    virtual void Save(void *,char *);   // slot 3
    void CopyParams(CWaypoint *);
    void CopyParams(CUnit *);
    void CopyParams(CRandomUnitGroup *);
    void CopyParams(COrdnanceUnit *);
    CWaypoint(double,double,float);  // *
    CWaypoint();
    CWaypoint(CWaypoint *);
};

ENG_ASSERT_OFFSET(CWaypoint, m_fSpeed, 0x20);
ENG_ASSERT_OFFSET(CWaypoint, m_nJumpChance, 0x2C);

class SIMDATA_API CWaypointList
{
public:
    // (Mission project) sh3.exe 0x4b9f60/0x4bb150 read CUnit+0x2c (= +0x0C here) as the
    // waypoint count (last index = count-1): the list is a TVector at +0x04.  (0x4b9d00's
    // floats at +0x24..+0x2c belong to CMapZone, not to CUnit.)
#ifdef SIMDATA_EXPORTS
    TVector<void *> m_waypoints;        // +0x04 CWaypoint* (m_grow +04, m_data +08, m_size +0C, m_capacity +10)
#else
    TVector<CWaypoint *> m_waypoints;   // +0x04 (m_grow +04, m_data +08, m_size +0C, m_capacity +10)
#endif
    long m_nCurWaypoint;         // +0x14 index of the waypoint being steered to (MissionEngine.dll)
public:
    virtual ~CWaypointList();  // *   // slot 0 (secondary vtable)
    virtual void Load(void *,char *);   // slot 1
    virtual void Save(void *,char *);   // slot 2
    void ClearWaypoints();
    CWaypointList();  // *
    int GetWaypointIndex(CWaypoint *);
    void DeleteWaypoint(CWaypoint *);
    void SetWaypointsParent(CTypeID *);
    void UpdateRandomWaypoints();
    double ComputeTravelTimeToLastWP(CMapPos *,float);
    void SetWaypointsSpeed(float);  // *
    CWaypoint * AddWaypoint(double,double,float,int,CTypeID *);  // *
    void CopyWaypointsFromList(CWaypointList *);
};

ENG_ASSERT_SIZE(CWaypointList, 0x18);
ENG_ASSERT_OFFSET(CWaypointList, m_waypoints, 0x04);

class SIMDATA_API CMissEngineObj
{
public:
    bool m_bSpawned;             // +0x04 (Mission project: set/cleared when the unit's 3D object is created/removed, sh3.exe 0x4ba460/0x4ba4d0)
                                 // (no explicit pad: the copy ctor/operator= copy only +0x04)
public:
#ifdef SIMDATA_EXPORTS
    // inline in the DLL: the CUnit/CUnitGroup/CRandomUnitGroup ctors and dtors inline them
    // (out-of-line copies at 0x10010360/0x10010380, RandomUnits.cpp)
    // (defined in SimExternalData.h, outside the PCH)
#endif
    virtual ~CMissEngineObj();   // slot 0 (secondary vtable)
    CMissEngineObj();
    CMissEngineObj(CMissEngineObj *);
};

ENG_ASSERT_SIZE(CMissEngineObj, 0x8);

// (SIMDATA-A) a unit name with its class (UnitNames.cpp); sNameInfo ctor 0x1000baa0
struct SIMDATA_API sNameInfo
{
public:
    char *m_szName;              // +0x00 StrDup'd unit name
    char *m_szClass;             // +0x04 StrDup'd class name
    CClassRoster *m_pRoster;     // +0x08
    EUnitType m_eType;           // +0x0C (default -1)
    void *m_pData;               // +0x10 owner object (unit, ...)
    long m_nHash;                // +0x14 hash of m_szName (h = h * 33 + c), the map key
    long m_nClassHash;           // +0x18 hash of m_szClass
public:
    sNameInfo();
    ~sNameInfo();
    sNameInfo(char *,char *,CClassRoster *,EUnitType,void *);
};
ENG_ASSERT_SIZE(sNameInfo, 0x1C);

#ifdef SIMDATA_EXPORTS
// std::multimap<long, sNameInfo *> (multi: insert never checks for duplicates, 0x1000c950);
// defined in StdAfx.h after <map>, which comes after this header (see StdAfx.h)
class TNamesMap;
#else
typedef void TNamesMap;
#endif

class SIMDATA_API CUnitNamesMap
{
public:
    TNamesMap *m_pMap;           // +0x00 name hash -> sNameInfo (heap-allocated by the ctor)
public:
    void Clear();
    bool IsUnitInList(char *);
    void RemoveUnit(char *);
    void AddUnit(char *,char *,CClassRoster *,EUnitType,void *);  // *
    CUnitNamesMap();
    ~CUnitNamesMap();
};

class SIMDATA_API CUsedNamesMap : public CUnitNamesMap
{
public:
    CUsedNamesMap();
    ~CUsedNamesMap();
    bool NamesAvailable(CClassRoster *,long);
    void GetUnitAvailableName(CClassRoster *,char *);
    char * GetNextAvailableName(CClassRoster *,long);  // *
    void FillFromMission(CMission *);
    void FillFromMissionWithOrdnance(CMission *);
};

class SIMDATA_API CMission
{
public:
    // Layout from the DLL's ctor/Load/Save (ini keys in the comments); sizeof == 0x2844.
    long m_bMultiplayer;                        // +0x0004 MissionType
    long m_nMissionDataType;                    // +0x0008 MissionDataType
    char m_szTitle[0x40];                       // +0x000C Title
    char m_szBriefing[10000];                   // +0x004C Briefing
    long m_nFog;                        // +0x275C Fog (randomised by the mission generator)
    long m_nFogRand;                        // +0x2760 FogRand
    long m_nClouds;                        // +0x2764 Clouds
    long m_nCloudsRand;                        // +0x2768 CloudsRand
    long m_nPrecipitation;                        // +0x276C Precip
    long m_nPrecipitationRand;                        // +0x2770 PrecipRand
    long m_nWindHeading;                        // +0x2774 WindHeading
    float m_fWindSpeed;                       // +0x2778 WindSpeed (default 5.0)
    long m_nWindRand;                        // +0x277C WindRand
    long m_nWeatherInterval;                        // +0x2780 WeatherRndInterval (default 5)
    unsigned char m_bSeaType;               // +0x2784 SeaType (stored/saved as a byte: movzx)
    long m_nStartHour;                          // +0x2788 Hour
    long m_nStartMinute;                        // +0x278C Minute
    long m_nStartYear;                          // +0x2790 Year
    long m_nStartMonth;                         // +0x2794 Month
    long m_nStartDay;                           // +0x2798 Day
    TVector<CUnitGroup *> m_groups;             // +0x279C
    TVector<CUnit *> m_units;                   // +0x27AC
    TVector<CRandomUnitGroup *> m_randomGroups; // +0x27BC
    TVector<void *> m_typeIDs27cc;              // +0x27CC
    TVector<void *> m_typeIDs27dc;              // +0x27DC
    TVector<CObjective *> m_objectives;         // +0x27EC
    TVector<CTrigger *> m_triggers;             // +0x27FC
    TVector<CEvent *> m_events;                 // +0x280C
    TVector<COrdnanceUnit *> m_ordnance;        // +0x281C
    CUsedNamesMap m_usedNames;                  // +0x282C unit names in use (FillFromMission)
    CUnitNamesMap m_destroyedNames;             // +0x2830 "DestroyedUnit %d"
    CMEditorParams m_editorParams;              // +0x2834 [EditorParams]
    virtual ~CMission();  // *   // slot 0 (secondary vtable)
    virtual void Load(void *,char *);   // slot 1
    virtual void Save(void *,char *);   // slot 2
    virtual void SaveLayer(void *,char *,EEditedLayer);   // slot 3
    void Clear();  // *
    bool Serialize(char const *);  // *
    bool SerializeLayer(char const *,EEditedLayer);
    void LoadDestroyedNames(CIniFile *);
    CMission();  // *
    bool Deserialize(char const *);  // *
    void SaveGroups(CIniFile *,TVector<void *> *);
    void SaveUnits(CIniFile *,TVector<void *> *);
    void SaveRandomGroups(CIniFile *,TVector<void *> *);
    void SaveMapNotes(CIniFile *,TVector<void *> *);
    void SaveMapZones(CIniFile *,TVector<void *> *);
    void SaveObjectives(CIniFile *,TVector<void *> *);
    void SaveTriggers(CIniFile *,TVector<void *> *);
    void SaveEvents(CIniFile *,TVector<void *> *);
    void SaveOrdnanceUnits(CIniFile *,TVector<void *> *);
    void DeleteUnit(CUnitGroup *,CUnit *);  // *
    void RemoveUnit(CUnitGroup *,CUnit *);  // *
    void DeleteGroup(CUnitGroup *);  // *
    void DeleteRandomGroup(CRandomUnitGroup *);  // *
    CUnitGroup * FindGroupByName(char const *);  // *
    CUnit * FindUnitByName(char const *,char const *);  // *
    CUnit * FindUnitByNameInMission(char const *);
    CMapZone * FindMapZoneByName(char const *);  // *
    CMapNote * FindMapNoteByName(char const *);
    CRandomUnitGroup * FindRndGroupByName(char const *);
    CTrigger * FindTriggerByName(char const *);  // *
    CObjective * FindObjectiveByName(char const *);  // *
    CEvent * FindEventByName(char const *);
    CUnit * FindPlayerUnit();  // *
    void DeleteNote(CMapNote *);
    void DeleteZone(CMapZone *);
    void DeleteObjective(CObjective *);
    void DeleteTrigger(CTrigger *);
    void DeleteEvent(CEvent *);
    void DeleteOrdnanceUnit(COrdnanceUnit *);  // *
    int GetNumberOfHumanPlayers();  // *
    void UpdateSides(long,bool);
    void FilterMissionByDates(long,long);  // *
    void UpdateUnitsConfiguration();
    CMission(CMission *);
    void LoadGroups(CIniFile *,TVector<void *> *);
    void LoadUnits(CIniFile *,TVector<void *> *);
    void LoadRandomGroups(CIniFile *,TVector<void *> *);
    void LoadMapNotes(CIniFile *,TVector<void *> *);
    void LoadMapZones(CIniFile *,TVector<void *> *);
    void LoadObjectives(CIniFile *,TVector<void *> *);
    void LoadTriggers(CIniFile *,TVector<void *> *);
    void LoadEvents(CIniFile *,TVector<void *> *);
    void LoadOrdnanceUnits(CIniFile *,TVector<void *> *);
    void AddUnit(CUnit *);  // *
    void AddGroup(CUnitGroup *);
    void AddRandomGroup(CRandomUnitGroup *);
private:
    int AddUnitsToGroupFromRandomEntry(CRandomUnitGroup *,CRandomUnit *,CUnitGroup *,long,long,CUnitNamesList *,CUnitNamesList *,bool,bool);
public:
    CUnitGroup * CreateRndGroupInst(CRandomUnitGroup *,int,bool);
    CUnitGroup * CreateGroupFromRndGroupInst(CRandomUnitGroup *,CRandomUnitGroupInst *);  // *
    void SaveDestroyedNames(CIniFile *);
};
ENG_ASSERT_OFFSET(CMission, m_nFog, 0x275C);
ENG_ASSERT_OFFSET(CMission, m_nStartHour, 0x2788);
ENG_ASSERT_OFFSET(CMission, m_groups, 0x279C);
ENG_ASSERT_OFFSET(CMission, m_objectives, 0x27EC);
ENG_ASSERT_OFFSET(CMission, m_ordnance, 0x281C);
ENG_ASSERT_OFFSET(CMission, m_szBriefing, 0x4C);
ENG_ASSERT_OFFSET(CMission, m_usedNames, 0x282C);
ENG_ASSERT_OFFSET(CMission, m_editorParams, 0x2834);
ENG_ASSERT_SIZE(CMission, 0x2844);

class SIMDATA_API CName : public CTypeID
{
public:
    // (SIMDATA-B) a unit name of a class roster
    char *m_szName;              // +0x08 Name
    long m_nCommissionDate;      // +0x0C DOC (19380101)
    long m_nDecommissionDate;    // +0x10 DOD (19451231)
    long m_nNameHash;            // +0x14
public:
    virtual ~CName();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    virtual void Load(void *,char *);   // slot 2
    virtual void Save(void *,char *);   // slot 3
    CName();
};

class SIMDATA_API CObjective : public CTypeID, public CMissObjID
{
public:
    // (Mission project) from sh3.exe accesses.  sh3.exe uses CTypeID::m_lTypeID (+0x04) of
    // objectives/triggers as the resolved target (map zone, objective...).
    char *m_szName;              // +0x14 ObjName
    long m_nObj;                 // +0x18 Obj (EObjective)
    int m_nType;                 // +0x1C ObjType: 0 primary, 1 secondary, 2/3 hidden
    int m_nState;                // +0x20 ObjStatus: 0 pending, 1 complete, 2 failed
    long m_nRenown;              // +0x24 RenownAwarded
public:
    virtual ~CObjective();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    virtual void Load(void *,char *);   // slot 2
    virtual void Save(void *,char *);   // slot 3
    CObjective();
    CObjective(char *,EObjective,EObjectiveType);
    CObjective(CObjective *);
};
ENG_ASSERT_OFFSET(CObjective, m_nState, 0x20);

class SIMDATA_API CObjDestroyClass : public CObjective
{
public:
    char *m_szClass;             // +0x28 ClassName
    long m_nCount;               // +0x2C No
    long m_nDestroyed;           // +0x30 Destroyed
public:
    virtual ~CObjDestroyClass();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0 (secondary vtable)
    virtual bool IsType(long);   // slot 1 (secondary vtable)
    virtual void Load(void *,char *);   // slot 2 (secondary vtable)
    virtual void Save(void *,char *);   // slot 3 (secondary vtable)
    CObjDestroyClass();
    CObjDestroyClass(char *,EObjectiveType,char *,int);
    CObjDestroyClass(CObjDestroyClass *);
};

class SIMDATA_API CObjReach : public CObjective
{
public:
    char *m_szZone;              // +0x28 ZoneName
public:
    virtual ~CObjReach();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0 (secondary vtable)
    virtual bool IsType(long);   // slot 1 (secondary vtable)
    virtual void Load(void *,char *);   // slot 2 (secondary vtable)
    virtual void Save(void *,char *);   // slot 3 (secondary vtable)
    CObjReach();
    CObjReach(char *,EObjectiveType,char *);
    CObjReach(CObjReach *);
};

class SIMDATA_API CObjTonnage : public CObjective
{
public: ENG_NO_IMPLICIT_MOVE(CObjTonnage)
    long m_nTonnage;             // +0x28 Tonnage
    long m_nTonnageType;         // +0x2C TonnageType
    long m_nCurTonnage;          // +0x30 CurrentTonnage
public:
#ifndef SIMDATA_EXPORTS
    virtual ~CObjTonnage();   // slot 0 (secondary vtable)
#else
    // no user-declared destructor in the DLL's view: the original's ~CObjTonnage (0x10004160) is
    // the implicit one
#endif
    virtual long GetTypeID();   // slot 0 (secondary vtable)
    virtual bool IsType(long);   // slot 1 (secondary vtable)
    virtual void Load(void *,char *);   // slot 2 (secondary vtable)
    virtual void Save(void *,char *);   // slot 3 (secondary vtable)
    CObjTonnage();
    CObjTonnage(char *,EObjectiveType,int,ETonnageType);
    CObjTonnage(CObjTonnage *);
};

class SIMDATA_API COrdnance : public CPlatform
{
public:
    virtual ~COrdnance();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    COrdnance();
};


class SIMDATA_API COrdnanceUnit : public CMapPos, public CWaypointList
{
public:
    // (SIMDATA-A, OrdnanceUnit.cpp: Init 0x1000ce70, Save 0x1000ceb0, Load 0x1000d250; size 0x78)
    long m_eType;                // +0x38 Type (EUnitType, -1)
    char *m_pszCountry;          // +0x3C Origin
    char *m_pszClass;            // +0x40 Class
    char *m_pszName;             // +0x44 Name
    long m_nSide;                // +0x48 Side (EUnitSide)
    float m_fHeading;            // +0x4C Heading
    float m_fRandomRadius;       // +0x50 RandStartRadius
    long m_nEntryDate;           // +0x54 GameEntryDate (19380101)
    long m_nEntryTime;           // +0x58 GameEntryTime
    long m_nExitDate;            // +0x5C GameExitDate (19451231)
    long m_nExitTime;            // +0x60 GameExitTime
    float m_fDensity;            // +0x64 Density
    float m_fHeightMin;          // +0x68 HeightIntervalMin
    float m_fHeightMax;          // +0x6C HeightIntervalMax
    long m_unused_70;            // +0x70 (zeroed by the constructors, not saved, never read)
    bool m_bIn3D;                // +0x74 In3D (saved only when set)
public:
    virtual ~COrdnanceUnit();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    virtual void Load(void *,char *);   // slot 2
    virtual void Save(void *,char *);   // slot 3
    void Init();
    void GetUnitEntryDateAndTime(long,long,long *,long *);
    COrdnanceUnit();
    COrdnanceUnit(EUnitType,char *,char *,char *,EUnitSide,double,double,float,float,float,float,float);
    COrdnanceUnit(COrdnanceUnit *);
    void CopyWPFromUnit(COrdnanceUnit *);
};
ENG_ASSERT_OFFSET(COrdnanceUnit, m_fDensity, 0x64);
ENG_ASSERT_SIZE(COrdnanceUnit, 0x78);

class SIMDATA_API CPlatformsLibrary
{
public:
    // platform lists by kind (Data\<Kind>\); five members, not an array: the ctor/dtor are unrolled
    TVector<void *> m_sea;        // +0x04 CSea (FindPlatform: types 0..105)
    TVector<void *> m_submarines; // +0x14 CSubmarine (FindPlatform: 200..203, sic)
    TVector<void *> m_air;        // +0x24 CAir (FindPlatform: 300..306, sic)
    TVector<void *> m_land;       // +0x34 CLand (FindPlatform: 400..408, sic)
    TVector<void *> m_ordnance;   // +0x44 COrdnance (Seek/FindOrdnancePlatform)
public:
    virtual ~CPlatformsLibrary();   // slot 0 (secondary vtable)
    void Clear();
    CPlatformsLibrary();
    void SortPlatforms();
    CPlatform * SeekPlatform(char *,TVector<void *> *);
    CPlatform * SeekPlatform(char *,TVector<void *> *,EUnitType);
    CPlatform * FindPlatformByName(char *);  // *
    CPlatform * FindPlatform(char *,EUnitType);  // *
    CPlatform * FindPlatform(CUnit *);  // *
    CPlatform * SeekOrdnancePlatform(char *);
    CPlatform * SeekOrdnancePlatform(char *,EUnitType);
    CPlatform * FindOrdnancePlatformByName(char *);
    CPlatform * FindOrdnancePlatform(char *,EUnitType);
    CEquipment * FindUnitEquipment(CUnit *,char *);  // *
    CSensorCfg * FindUnitSensor(CUnit *,char *);  // *
    char * GetPlatformFileName(char *,EUnitCommander);
private:
    void SavePlatforms(char *,TVector<void *> *);
public:
    void Save();
    CPlatform * FindOrdnancePlatform(COrdnanceUnit *);
private:
    void LoadPlatforms(char *,TVector<void *> *,int);
public:
    void Load();
};

class SIMDATA_API CRandomUnit : public CTypeID
{
public:
    // (SIMDATA-B) a unit template of a random group (Init 0x1000fd50, Load 0x100100d0); size 0x38
    long m_eType;                // +0x08 Type (-1)
    char *m_szOrigin;            // +0x0C Origin (country)
    char *m_szClass;             // +0x10 Class
    long m_nSide;                // +0x14 Side
    long m_nCargoExt;            // +0x18 CargoExt (-1)
    long m_nCargoInt;            // +0x1C CargoInt
    long m_nCrewRating;          // +0x20 CrewRating (2)
    long m_nCfgDate;             // +0x24 CfgDate (19380101)
    char *m_szLoadout;           // +0x28 Loadout
    long m_nCount;               // +0x2C No
    long m_nSpawnChance;         // +0x30 SpawnProbability (100)
    bool m_bEscort;              // +0x34 Escort
public:
    virtual ~CRandomUnit();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    virtual void Load(void *,char *);   // slot 2
    virtual void Save(void *,char *);   // slot 3
    void Init();
    CRandomUnit();
    CRandomUnit(EUnitType,char *,char *,EUnitSide,int,ECargoType,ECrewRating,long,char *,int,long);
    CRandomUnit(CRandomUnit *);
};

class SIMDATA_API CRandomUnitGroup : public CMapPos, public CWaypointList, public CMissObjID, public CMissEngineObj
{
public:
    long m_nCategory;            // +0x4C Category (-1)
    char *m_szName;              // +0x50 GroupName
    TVector<CRandomUnit *> m_units;               // +0x54 unit templates (sh3.exe 0x4b95f0)
    TVector<CRandomUnitGroupInst *> m_instances;   // +0x64 (sh3.exe MisUnitsConfig 0x4ba170)
    // (MissionEngine.dll) spawning schedule and the values copied into each instance
    long m_nCommandEntry;        // +0x74 CommandEntry (-1)
    long m_nDelayMin;            // +0x78 DelayMin (60)
    long m_nSpawnInterval;       // +0x7C minutes between spawn attempts
    long m_nSpawnChance;         // +0x80 percent chance of an instance per attempt
    long m_nReportInterval;      // +0x84 copied to the instances (as CUnit +0x84)
    long m_nReportChance;        // +0x88
    float m_fRandomRadius;       // +0x8C instance start position randomisation
    float m_fHeading;            // +0x90
    float m_fSpeed;              // +0x94 knots
    long m_nColumns;             // +0x98 ColumnsNo (1)
    long m_nSpacing;             // +0x9C Spacing (500)
    bool m_bDeleteAtLastWP;      // +0xA0 instances are removed on reaching the last waypoint (no explicit pad)
    long m_nLastSpawn;           // +0xA4 index of the last spawn attempt
    long m_nEntryDate;           // +0xA8
    long m_nEntryTime;           // +0xAC
    long m_nExitDate;            // +0xB0
    long m_nExitTime;            // +0xB4
    virtual ~CRandomUnitGroup();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    virtual void Load(void *,char *);   // slot 2
    virtual void Save(void *,char *);   // slot 3
    void Init();
    CRandomUnitGroup();
    void DeleteRandomInst(CRandomUnitGroupInst *);
    int GetAverageUnitsNo();  // *
    CRandomUnitGroup(CRandomUnitGroup *);
    void AddRandomInst(CRandomUnitGroupInst *);
};

class SIMDATA_API CRandomUnitGroupInst : public CMapPos, public CWaypointList, public CMissObjID, public CMissEngineObj
{
public:
    // (MissionEngine.dll, which allocates 0x68 bytes)
    long m_nSpawnIndex;          // +0x4C spawn attempt that created the instance
    float m_fHeading;            // +0x50
    float m_fSpeed;              // +0x54 knots
    long m_nReportInterval;      // +0x58
    long m_nReportChance;        // +0x5C
    double m_dReportTimer;       // +0x60
    virtual ~CRandomUnitGroupInst();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    virtual void Load(void *,char *);   // slot 2
    virtual void Save(void *,char *);   // slot 3
    void Init();
    CRandomUnitGroupInst();
    CRandomUnitGroupInst(CRandomUnitGroupInst *);
};

ENG_ASSERT_OFFSET(CRandomUnitGroup, m_nSpawnInterval, 0x7C);
ENG_ASSERT_OFFSET(CRandomUnitGroup, m_bDeleteAtLastWP, 0xA0);
ENG_ASSERT_OFFSET(CRandomUnitGroup, m_nExitTime, 0xB4);
ENG_ASSERT_SIZE(CRandomUnitGroup, 0xB8);
ENG_ASSERT_SIZE(CRandomUnit, 0x38);
ENG_ASSERT_OFFSET(CRandomUnitGroupInst, m_nSpawnIndex, 0x4C);
ENG_ASSERT_SIZE(CRandomUnitGroupInst, 0x68);

class SIMDATA_API CSea : public CPlatform
{
public:
    TVector<void *> m_airGroups; // +0x6C CAirGroup* "AirGroup %d"
public:
    virtual ~CSea();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    virtual void Load(void *,char *);   // slot 2
    virtual void Save(void *,char *);   // slot 3
    CSea();
    CAirGroup * GetAirGroup(long);  // *
};

class SIMDATA_API CSensorCfg : public CTypeID
{
public:
    // (SIMDATA-B, from CPlatform::GetSensor / CAir::Load and the Save at 0x10005540)
    char *m_szLinkName;          // +0x08 LinkName
    char *m_szNodeName;          // +0x0C NodeName
    long m_nStartDate;           // +0x10 StartDate
    long m_nEndDate;             // +0x14 EndDate
public:
    virtual ~CSensorCfg();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    virtual void Load(void *,char *);   // slot 2
    virtual void Save(void *,char *);   // slot 3
    CSensorCfg();
};


class SIMDATA_API CSubmarine : public CPlatform
{
public:
    float m_fMaxSpeedSubmerged;  // +0x6C MaxSpeedSubmerged
    float m_fPeriscopeDepth;     // +0x70 [Properties] PeriscopeDepth
    float m_fSnorkelDepth;       // +0x74 SnorkelDepth
    float m_fMaxDepth;           // +0x78 MaxDepth
    float m_fCrashDepth;         // +0x7C CrashDepth
    float m_fSurfaceDepth;       // +0x80 SurfaceDepth
    float m_fTorpLaunchMaxDepth; // +0x84 TorpLaunchMaxDepth
    float m_afEngine[10];        // +0x88 [EngineProperties] BackEmergency .. AheadFlank
    float m_fStormWind;          // +0xB0 StormConditions: max wind speed [m/s]
    float m_fStormRain;          // +0xB4 StormConditions: max rain intensity [0,1]
public:
    virtual ~CSubmarine();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    virtual void Load(void *,char *);   // slot 2
    virtual void Save(void *,char *);   // slot 3
    CSubmarine();
};

class SIMDATA_API CTrigger : public CTypeID, public CMissObjID
{
public:
    char *m_szName;              // +0x14 TrigName
    long m_nType;                // +0x18 Type (ETrigger)
    bool m_bTriggered;           // +0x1C Completed (no explicit pad: operator= copies only +0x1C)
public:
    virtual ~CTrigger();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    virtual void Load(void *,char *);   // slot 2
    virtual void Save(void *,char *);   // slot 3
    CTrigger(char * = 0,ETrigger = (ETrigger)1);   // defaults: ??_FCTrigger 0x10014d80 pushes (0, 1)
    CTrigger(CTrigger *);
};
ENG_ASSERT_OFFSET(CTrigger, m_bTriggered, 0x1C);

// (trigger classes in ETrigger order 0..5: the PCH object emits their implicit members in
// definition order, StdAfx 0x10014d90..0x10015210)
class SIMDATA_API CTrigReach : public CTrigger
{
public:
    char *m_szZone;              // +0x20 ZoneName
public:
    virtual ~CTrigReach();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0 (secondary vtable)
    virtual bool IsType(long);   // slot 1 (secondary vtable)
    virtual void Load(void *,char *);   // slot 2 (secondary vtable)
    virtual void Save(void *,char *);   // slot 3 (secondary vtable)
    CTrigReach(CTrigReach *);
    CTrigReach();
#ifdef SIMDATA_EXPORTS
    // exported inline ctor (emitted in the PCH object StdAfx)
    CTrigReach(char *name, char *zone) : CTrigger(name, (ETrigger)0) { m_szZone = StrDup(zone); }
#else
    CTrigReach(char *,char *);
#endif
};

class SIMDATA_API CTrigTime : public CTrigger
{
public:
    long m_nTime;                // +0x20 Time
    long m_unused_24;            // +0x24 (zeroed, copied, not saved, never read)
    long m_unused_28;            // +0x28 (zeroed, copied, not saved, never read)
public:
    virtual ~CTrigTime();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0 (secondary vtable)
    virtual bool IsType(long);   // slot 1 (secondary vtable)
    virtual void Load(void *,char *);   // slot 2 (secondary vtable)
    virtual void Save(void *,char *);   // slot 3 (secondary vtable)
    CTrigTime(CTrigTime *);
    CTrigTime();
#ifdef SIMDATA_EXPORTS
    // exported inline ctor (emitted in the PCH object StdAfx)
    CTrigTime(char *name, long t) : CTrigger(name, (ETrigger)1) { m_nTime = t; m_unused_28 = 0; m_unused_24 = 0; }
#else
    CTrigTime(char *,long);
#endif
};

class SIMDATA_API CTrigObjective : public CTrigger
{
public:
    char *m_szObjective;         // +0x20 ObjName
    long m_nObjState;            // +0x24 ObjState
public:
    virtual ~CTrigObjective();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0 (secondary vtable)
    virtual bool IsType(long);   // slot 1 (secondary vtable)
    virtual void Load(void *,char *);   // slot 2 (secondary vtable)
    virtual void Save(void *,char *);   // slot 3 (secondary vtable)
    CTrigObjective(CTrigObjective *);
    CTrigObjective();
#ifdef SIMDATA_EXPORTS
    // exported inline ctor (emitted in the PCH object StdAfx)
    CTrigObjective(char *name, char *obj, ETrigObjState st) : CTrigger(name, (ETrigger)2) { m_szObjective = StrDup(obj); m_nObjState = st; }
#else
    CTrigObjective(char *,char *,ETrigObjState);
#endif
};

class SIMDATA_API CTrigUnitDestroyed : public CTrigger
{
public:
    char *m_szUnit;              // +0x20 UnitName
public:
    virtual ~CTrigUnitDestroyed();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0 (secondary vtable)
    virtual bool IsType(long);   // slot 1 (secondary vtable)
    virtual void Load(void *,char *);   // slot 2 (secondary vtable)
    virtual void Save(void *,char *);   // slot 3 (secondary vtable)
    CTrigUnitDestroyed(CTrigUnitDestroyed *);
    CTrigUnitDestroyed();
#ifdef SIMDATA_EXPORTS
    // exported inline ctor (emitted in the PCH object StdAfx)
    CTrigUnitDestroyed(char *name, char *unit) : CTrigger(name, (ETrigger)3) { m_szUnit = StrDup(unit); }
#else
    CTrigUnitDestroyed(char *,char *);
#endif
};

class SIMDATA_API CTrigClassDestroyed : public CTrigger
{
public:
    char *m_szClass;             // +0x20 ClassName
    long m_nCount;               // +0x24 No
    long m_nDestroyed;           // +0x28 Destroyed
public:
    virtual ~CTrigClassDestroyed();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0 (secondary vtable)
    virtual bool IsType(long);   // slot 1 (secondary vtable)
    virtual void Load(void *,char *);   // slot 2 (secondary vtable)
    virtual void Save(void *,char *);   // slot 3 (secondary vtable)
    CTrigClassDestroyed(CTrigClassDestroyed *);
    CTrigClassDestroyed();
#ifdef SIMDATA_EXPORTS
    // exported inline ctor (emitted in the PCH object StdAfx)
    CTrigClassDestroyed(char *name, char *cls, int n) : CTrigger(name, (ETrigger)4) { m_szClass = StrDup(cls); m_nCount = n; m_nDestroyed = 0; }
#else
    CTrigClassDestroyed(char *,char *,int);
#endif
};

class SIMDATA_API CTrigTonnage : public CTrigger
{
public:
    long m_nTonnage;             // +0x20 Tonnage
    long m_nTonnageType;         // +0x24 TonnageType
    long m_nCurTonnage;          // +0x28 CurrentTonnage
public:
    virtual ~CTrigTonnage();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0 (secondary vtable)
    virtual bool IsType(long);   // slot 1 (secondary vtable)
    virtual void Load(void *,char *);   // slot 2 (secondary vtable)
    virtual void Save(void *,char *);   // slot 3 (secondary vtable)
    CTrigTonnage(CTrigTonnage *);
    CTrigTonnage();
#ifdef SIMDATA_EXPORTS
    // exported inline ctor (emitted in the PCH object StdAfx)
    CTrigTonnage(char *name, int t, ETonnageType tt) : CTrigger(name, (ETrigger)5) { m_nTonnage = t; m_nCurTonnage = 0; m_nTonnageType = tt; }
#else
    CTrigTonnage(char *,int,ETonnageType);
#endif
};

// (the CEvent family is defined after the CTrig family: see the note before CWaypoint)
class SIMDATA_API CEvent : public CTypeID, public CMissObjID
{
public:
    char *m_szName;              // +0x14 EventName
    long m_nType;                // +0x18 Type (EEvent)
#ifdef SIMDATA_EXPORTS
    TVector<void *> m_triggerNames; // +0x1C TriggersNo / Trigger<n> (char *)
#else
    TVector<char *> m_triggerNames; // +0x1C TriggersNo / Trigger<n>
#endif
    bool m_bFired;               // +0x2C Generated
    bool m_bDone;                // +0x2D Processed (no explicit pad: operator= copies +0x2C/+0x2D only)
#ifdef SIMDATA_EXPORTS
    TVector<void *> m_triggers;  // +0x30 resolved m_triggerNames (CTrigger *)
#else
    TVector<CTrigger *> m_triggers; // +0x30 resolved m_triggerNames
#endif
public:
    virtual ~CEvent();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    virtual void Load(void *,char *);   // slot 2
    virtual void Save(void *,char *);   // slot 3
    CEvent(char * = 0,EEvent = (EEvent)0);   // defaults: ??_FCEvent 0x10015260
    void ClearTriggersNamesList();
    void DeleteTrigger(char *);
    CEvent(CEvent *);
    void AddTriggerName(char *);
};
ENG_ASSERT_OFFSET(CEvent, m_triggerNames, 0x1C);
ENG_ASSERT_OFFSET(CEvent, m_triggers, 0x30);
ENG_ASSERT_SIZE(CEvent, 0x40);

class SIMDATA_API CEventMessage : public CEvent
{
public:
    char *m_pszTarget;           // +0x40 Message
#ifdef SIMDATA_EXPORTS
    // plain members: the DLL's copy ctor/operator= (0x10016de0/0x10015e10) copy each byte once
    bool m_bRepeated;            // +0x44 RepeatedUntilReceived
    bool m_bCritical;            // +0x45 Critical
#else
    union {
        struct {
            unsigned char m_nFlags; // +0x44 (sh3.exe view; +0x45 is m_bCritical below)
        };
        struct {
            bool m_bRepeated;    // +0x44 RepeatedUntilReceived
            bool m_bCritical;    // +0x45 Critical
        };
    };
#endif
public:
    virtual ~CEventMessage();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0 (secondary vtable)
    virtual bool IsType(long);   // slot 1 (secondary vtable)
    virtual void Load(void *,char *);   // slot 2 (secondary vtable)
    virtual void Save(void *,char *);   // slot 3 (secondary vtable)
    CEventMessage();
    CEventMessage(CEventMessage *);
#ifdef SIMDATA_EXPORTS
    // exported inline ctor (emitted in the PCH object StdAfx)
    CEventMessage(char *name, char *msg, bool repeated, bool critical) : CEvent(name, (EEvent)0) { m_pszTarget = StrDup(msg); m_bRepeated = repeated; m_bCritical = critical; }
#else
    CEventMessage(char *,char *,bool,bool);
#endif
};

class SIMDATA_API CEventUpdObj : public CEvent
{
public:
    char *m_pszTarget;           // +0x40 Obj
#ifdef SIMDATA_EXPORTS
    long m_nCmd;                 // +0x44 Cmd (plain member: the copy ctor/operator= copy it once)
#else
    union {
        long m_nCmd;             // +0x44 Cmd
        unsigned char m_nFlags;  // +0x44 (sh3.exe view: Cmd bits)
    };
#endif
public:
    virtual ~CEventUpdObj();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0 (secondary vtable)
    virtual bool IsType(long);   // slot 1 (secondary vtable)
    virtual void Load(void *,char *);   // slot 2 (secondary vtable)
    virtual void Save(void *,char *);   // slot 3 (secondary vtable)
    CEventUpdObj();
    CEventUpdObj(CEventUpdObj *);
#ifdef SIMDATA_EXPORTS
    // exported inline ctor (emitted in the PCH object StdAfx)
    CEventUpdObj(char *name, char *obj, long cmd) : CEvent(name, (EEvent)1) { m_pszTarget = StrDup(obj); m_nCmd = cmd; }
#else
    CEventUpdObj(char *,char *,long);
#endif
};

class SIMDATA_API CEventUpdInst : public CEvent
{
public:
    char *m_pszTarget;           // +0x40 Inst
#ifdef SIMDATA_EXPORTS
    long m_nCmd;                 // +0x44 Cmd (plain member: the copy ctor/operator= copy it once)
#else
    union {
        long m_nCmd;             // +0x44 Cmd
        unsigned char m_nFlags;  // +0x44 (sh3.exe view: Cmd bits)
    };
#endif
public:
    virtual ~CEventUpdInst();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0 (secondary vtable)
    virtual bool IsType(long);   // slot 1 (secondary vtable)
    virtual void Load(void *,char *);   // slot 2 (secondary vtable)
    virtual void Save(void *,char *);   // slot 3 (secondary vtable)
    CEventUpdInst();
    CEventUpdInst(CEventUpdInst *);
#ifdef SIMDATA_EXPORTS
    // exported inline ctor (emitted in the PCH object StdAfx)
    CEventUpdInst(char *name, char *inst, long cmd) : CEvent(name, (EEvent)2) { m_pszTarget = StrDup(inst); m_nCmd = cmd; }
#else
    CEventUpdInst(char *,char *,long);
#endif
};


class SIMDATA_API CUnit : public CMapPos, public CWaypointList, public CMissObjID, public CMissEngineObj
{
public:
    // own data (Mission project, from sh3.exe accesses); sh3.exe allocates 200 bytes
    long m_eType;                // +0x4C EUnitType: 0..13 surface ships, 100..104 submarines
    char *m_pszCountry;          // +0x50
    char *m_pszClass;            // +0x54
    char *m_pszName;             // +0x58
    long m_nSide;                // +0x5C
    long m_nCommander;           // +0x60 1 = human player, 2 = other human player
    long m_nCargoExt;            // +0x64 CargoExt (-1; flotilla for submarines)
    long m_nCargoInt;            // +0x68 CargoInt (ECargoType)
    long m_nDate;                // +0x6C yyyymmdd
    char *m_pszLoadout;          // +0x70 aircraft loadout name (sh3.exe 0x4bee70: StrDup'd)
    CUnitGroup *m_pGroup;        // +0x74
    float m_fHeading;            // +0x78
    float m_fSpeed;              // +0x7C (sh3.exe 0x4c9130: reported with the contact)
    long m_nDelayMin;            // +0x80 DelayMin: entry delay in minutes (GetUnitEntryDateAndTime)
    long m_nReportInterval;      // +0x84 minutes between radio reports, <0 = never (sh3.exe 0x4c9550)
    long m_nReportChance;        // +0x88 percent chance a due report is sent
    double m_dReportTimer;       // +0x90 seconds until the next report (+0x8C: alignment)
    long m_nCrewRating;          // +0x98 ECrewRating (MissionGenerator sets 4 for generated merchants)
    float m_fRandomRadius;       // +0x9C start position randomisation (MissionEngine.dll: RandomizeWithDistance)
    bool m_bDeleteOnLastWaypoint; // +0xA0 DeleteOnLastWaypoint: removed from the mission on reaching its last waypoint (MissionEngine.dll)
    long m_nEntryDate;           // +0xA4
    long m_nEntryTime;           // +0xA8
    long m_nExitDate;            // +0xAC last date the unit is in the mission (sh3.exe 0x4bb3b0)
    long m_nExitTime;            // +0xB0
    bool m_bEvolveFromEntryDate; // +0xB4 EvolveFromEntryDate: evolved to the current time when the mission starts (MissionEngine.dll)
    bool m_bDockedShip;          // +0xB5 DockedShip
    bool m_bPersistent;          // +0xB6 In3D: removed through the unit remover instead of deleted
    long m_nPlayer;              // +0xB8 multiplayer slot
    struct sObject *m_pObject;   // +0xBC 3D object of the unit
    unsigned long m_nFlags;      // +0xC0
    // +0xC4: alignment padding only (m_dReportTimer makes the class 8-aligned; the copy
    // ctor/operator= 0x10016e80/0x10015e70 stop at +0xC0, ??_ECUnit steps by 0xC8)
public:
    virtual ~CUnit();   // slot 0 (secondary vtable)
#ifdef SIMDATA_EXPORTS
    // inline in the DLL: emitted in StdAfx.obj's block (0x10015600/0x10015610)
    virtual long GetTypeID() { return 0x20001000; }   // slot 0
    virtual bool IsType(long id) { return id == 0x20001000 || id == 0x20000001 || id == 0x20000000 || id == 0x10000000; }   // slot 1
#else
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
#endif
    virtual void Load(void *,char *);   // slot 2
    virtual void Save(void *,char *);   // slot 3
    void Init();
    bool IsGroupCmdr();  // *
    void GetUnitEntryDateAndTime(long,long,long *,long *);
    CUnit();
    CUnit(EUnitType,char *,char *,char *,EUnitSide,EUnitCommander,int,ECargoType,double,double,float,float,float,long,ECrewRating);  // *
    void CopyWPFromUnit(CUnit *);
    CUnit(CUnit *);  // *
};

ENG_ASSERT_SIZE(CUnit, 0xC8);
ENG_ASSERT_OFFSET(CUnit, m_waypoints, 0x24);   // CWaypointList (+0x20) TVector; size at +0x2C
ENG_ASSERT_OFFSET(CUnit, m_bSpawned, 0x48);
ENG_ASSERT_OFFSET(CUnit, m_eType, 0x4C);
ENG_ASSERT_OFFSET(CUnit, m_nCrewRating, 0x98);
ENG_ASSERT_OFFSET(CUnit, m_dReportTimer, 0x90);
ENG_ASSERT_OFFSET(CUnit, m_nDate, 0x6C);
ENG_ASSERT_OFFSET(CUnit, m_nEntryDate, 0xA4);
ENG_ASSERT_OFFSET(CUnit, m_pObject, 0xBC);
ENG_ASSERT_OFFSET(CUnit, m_fRandomRadius, 0x9C);
ENG_ASSERT_OFFSET(CUnit, m_nCurWaypoint, 0x34);

class SIMDATA_API CUnitGroup : public CTypeID, public CMissObjID, public CMissEngineObj
{
public:
    // (SIMDATA-B, Units.cpp: Init 0x100182e0, Load 0x10018cf0; size 0x44)
    long m_nCategory;            // +0x1C Category (-1; 0 = convoy, 1/2 = column formations)
    char *m_szName;              // +0x20 GroupName
    TVector<CUnit *> m_units;    // +0x24
    CUnit *m_pLeader;            // +0x34
#ifdef SIMDATA_EXPORTS
    char *m_pszLeaderName;       // +0x38 CommandUnitName (StrDup'd; UpdateUnitsReferences; a plain
                                 // member: the copy ctor/operator= 0x10017080/0x10015fe0 copy it once)
#else
    union {
        char *m_pszLeaderName;   // +0x38 CommandUnitName (StrDup'd; UpdateUnitsReferences)
        void *m_pWaypoints;      //       (Mission project name: freed when the leader leaves)
    };
#endif
    float m_fRandomRadius;       // +0x3C RandStartRadius
    bool m_bDeleteAtLastWP;      // +0x40 DeleteOnLastWaypoint (true)
    bool m_bEvolve;              // +0x41 EvolveFromEntryDate
public:
    virtual ~CUnitGroup();   // slot 0 (secondary vtable)
#ifdef SIMDATA_EXPORTS
    // inline in the DLL: emitted in StdAfx.obj's block (0x100156c0/0x100156d0)
    virtual long GetTypeID() { return 0x20001001; }   // slot 0
    virtual bool IsType(long id) { return id == 0x20001001 || id == 0x10000000; }   // slot 1
#else
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
#endif
    virtual void Load(void *,char *);   // slot 2
    virtual void Save(void *,char *);   // slot 3
    void GetGroupEntryDateAndTime(long,long,long *,long *);
    void Init();
    void RemoveUnit(CUnit *);
    bool Contains(CUnit *);
    CUnit * FindUnitByName(char const *);
    int CountUnits();
    void UpdateUnitsReferences();
    void CopyWPOnAllUnits();  // *
    void SetLeader(CUnit *);  // *
    void PivotAroundLeader(float);
    void OffsetGroupUnitsPos(double,double,float);
    void SetSpeed(float);
    void SetHeading(float);
    void SetEntryDateTime(long,long);  // *
    void SetExitDateTime(long,long);
    void SetSecondsUntilReport(double);  // *
    void ComputeCenterPoint(CEarthCoords &,double &);  // *
    CUnitGroup();
    CUnitGroup(CUnitGroup *);
    void AddUnit(CUnit *);  // *
    void ArrangeGroupUnits(CUnitNamesList &,CUnitNamesList &,int,int);
    void ArrangeGroupUnits(int,int);
    void AutoArrangeGroupUnits();  // *
};
ENG_ASSERT_OFFSET(CUnitGroup, m_units, 0x24);
ENG_ASSERT_OFFSET(CUnitGroup, m_pszLeaderName, 0x38);
ENG_ASSERT_OFFSET(CUnitGroup, m_bEvolve, 0x41);
ENG_ASSERT_SIZE(CUnitGroup, 0x44);

class SIMDATA_API CUnitNamesList : public CTypeID
{
public:
    TVector<sNameInfo *> m_names;   // +0x08 (CUnitGroup::ArrangeGroupUnits; size 0x18)
public:
    virtual ~CUnitNamesList();   // slot 0 (secondary vtable)
    virtual long GetTypeID();   // slot 0
    virtual bool IsType(long);   // slot 1
    void Clear();
    bool IsUnitInList(char *);
    void RemoveUnit(char *);
    CUnitNamesList();
    void AddUnit(char *,char *,CClassRoster *,EUnitType,void *);
};
ENG_ASSERT_SIZE(CUnitNamesList, 0x18);

class SIMDATA_API CUnitsRoster
{
public:
    TVector<void *> m_countries; // +0x04 CCountry* (layout from the ctor, 0x100123b0)
public:
    virtual ~CUnitsRoster();   // slot 0 (secondary vtable)
    void Clear();
    CUnitsRoster();
    CCountry * FindCountryByName(char *);  // *
    void Save();
    void LinkClassesToPlatforms();
    CName * FindUnitCName(CUnit *);
    CName * FindUnitCName(CUnit *,char *);
    CName * FindUnitCNameNotUnique(CUnit *);
    CName * FindOrdnanceUnitCName(COrdnanceUnit *);
    CClassRoster * FindUnitRoster(char *,char *);  // *
    CClassRoster * FindUnitRoster(CUnit *);  // *
    CClassRoster * FindOrdnanceUnitRoster(COrdnanceUnit *);
    void Load();
    void SortRoster();
};

class SIMDATA_API CSimData
{
public:
    MsgNet::IIDManager *m_pIDManager;   // +0x04 (created by the ctor)
    CDefaultSideList m_sides;           // +0x08
    CCargoList m_cargo;                 // +0x2C
    CPlatformsLibrary m_platforms;      // +0x40
    CUnitsRoster m_roster;              // +0x94
    CDisplayNames m_names;              // +0xA8
public:
    virtual ~CSimData();   // slot 0 (secondary vtable)
    void ClearData();
    void Serialize();
    CSimData();  // *
    void LoadLanguage(char *);  // *
    void Deserialize();  // *
    SIMDATA_DATA static CSimData *ms_pstSimData;  // * (data: imported with dllimport)
};
ENG_ASSERT_OFFSET(CSimData, m_roster, 0x94);
ENG_ASSERT_OFFSET(CSimData, m_names, 0xA8);
ENG_ASSERT_SIZE(CSimData, 0xC4);

// ---------------------------------------------------------------------------
// Free functions (dates, names, random)
// ---------------------------------------------------------------------------
SIMDATA_API char *GetMainCatName(EUnitType type);
SIMDATA_API char *GetSubCatName(EUnitType type);
SIMDATA_API char *GetClassCatName(EUnitType type);
SIMDATA_API char *GetDisplayName(char *name, EUnitType type);
SIMDATA_API unsigned int PseudoRandom(char *seed, unsigned int range);
SIMDATA_API int GetDayOfWeek(int day, int month, int year);
SIMDATA_API void GetDateTimeFromSystemTime(_SYSTEMTIME *st, long *date, long *time);
SIMDATA_API void MinutesFromStartToSystemTime(_SYSTEMTIME *st, long, long, long);
SIMDATA_API char *FormatDateTime(int, int, int, int, int);
SIMDATA_API char *FormatDateTime(long date, long time);
SIMDATA_API char *FormatDateTimeDDMMYY(int, int, int, int, int);
SIMDATA_API char *FormatDateTimeDDMMYY(long date, long time);
SIMDATA_API char *FormatTime(int, int);
SIMDATA_API char *FormatTime(long time);
SIMDATA_API bool FilterByDate(CTypeID *obj, long, long);
SIMDATA_API void ClearTypeIDVector(TVector<void *> *v, int *);
SIMDATA_API void ClearTypeIDVector(TVector<void *> *v);
SIMDATA_API void AddMinutesToDateAndTime(long date, long time, long minutes, long *outDate, long *outTime);
SIMDATA_API long MinutesBetweenDates(long date1, long time1, long date2, long time2);
SIMDATA_API void SubstractMinutesFromDateAndTime(long date, long time, long minutes, long *outDate, long *outTime);

#ifdef SIMDATA_EXPORTS
// Exported instantiation.  With the precompiled header the /Yc object (StdAfx) emits every member
// not already pulled into an earlier object: size 0x10014670, TVector(long) 0x10015830, capacity,
// bufbytes, pop_back, operator= 0x100158a0, the copy ctor 0x100167f0; the others are in
// MissionObjects' range (0x10002240.., 0x10004260..).
template class __declspec(dllexport) TVector<void *>;
#endif

// [Stability] IniParserFix (INI-PARSER, docs/stability/GAMEPLAY_FIXES.md; Equipment.cpp SimData_IniName): a name
// read from an ini value and looked up later (an .eqp's NodeName / LinkName, a unit's Class) loses its leading /
// trailing spaces and tabs in the StrDup copy (OneAlex "LinkName=Rocket_rack1 ", GWX "Class=BBRevenge "); the ini
// value stays as it is.  Off, or without STAB_ENABLED (the byte-level builds): the copy unchanged.
#ifdef SIMDATA_EXPORTS
#ifdef STAB_ENABLED
char *SimData_IniName(char *s);
#define SIMDATA_INI_NAME(s) SimData_IniName(s)
#else
#define SIMDATA_INI_NAME(s) (s)
#endif
#endif

#endif // SIMDATA_SIMDATA_H
