// Torpedo.h - the torpedoes of SH3Sim: amun_Torpedo (TU 25), amun_LuTorpedo (TU 26),
// amun_FaTorpedo (TU 27) and amun_AcousticTorpedo (TU 28) (file and member names are ours; the
// runtime class names, descriptions and property names are attested).  The inline members of all
// four classes are emitted in the Torpedo object's class-definition block (0x10020bc0-0x10021010).
// re/archive/docs/sh3sim.md.
//
// Image: SH3Sim.act.  The run, depth keeping and pistol logic are in SH3Sim/Torpedo.cpp; the
// pattern (LUT), ladder (FAT) and acoustic variants only add steering or settings.  Simulation
// units: scene units of 10 m, radians, seconds.
#ifndef SIM_TORPEDO_H
#define SIM_TORPEDO_H
#include "Amun.h"

#define TORPEDO_CLASSID         0x2F39AE75
#define LUTORPEDO_CLASSID       0xB383D103
#define FATORPEDO_CLASSID       0x2F39AE76
#define ACOUSTICTORPEDO_CLASSID 0x2F39AE77

#define SIMTORPEDONET_CLASSID   0x2DD7CC02

// The torpedo's net side (0x128 bytes, vftable 0x10037878; created by amun_Torpedo::CreateNet;
// its members are in the SimNetEx area 0x10023cf0-0x100243ef).
class CSimTorpedoNet : public CSimAmmoNet
{
public:
    int            m_unused_84;             // +0x84  nothing reads or writes it (all modules checked; the ctor does not set it)
    sTorpedoPosMsg m_Pos;                   // +0x88
    int            m_unused_108, m_unused_10C;  // +0x108 nothing reads or writes them (as m_unused_84)
    float          m_vPosCorr[3];           // +0x110 remote copy: position correction still to blend in (as CSimUnitNet's; OnNetMessage sets, Action blends)
    float          m_vRotCorr[3];           // +0x11C remote copy: rotation correction (pitch, yaw, 0; as m_vPosCorr)

    CSimTorpedoNet(CSimController *ctl) : CSimAmmoNet(ctl), m_Pos(false) { Refresh(); }
    virtual unsigned int GetClassID() { return SIMTORPEDONET_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SIMTORPEDONET_CLASSID || CSimAmmoNet::IsKindOf(id); }
    virtual void Action(float dt);                                          // 0x10023d60
    virtual int OnNetMessage(CSimMsg *msg);                                 // 0x10024090
    virtual int SendNetMessage(int msg, unsigned int p1, unsigned int p2);  // 0x10023fb0
    virtual void Refresh();                                                 // 0x10023cf0
    virtual void SerializeState(CMsgStream *s);                             // 0x10024300
};

class amun_Torpedo;
extern amun_Torpedo *g_apSimTorpedoes[];    // 0x10045998, by type   // our name

// A speed setting (8 bytes, "Speeds").
struct STorpSpeed
{
    float m_fSpeed;                         // knots
    float m_fRange;                         // metres run at that speed
};

// The torpedo's steering record (0x30 bytes; ctor 0x10021010).
// In game terms the pistol model (arming distance, dud chances by impact angle, magnetic pistol
// state); the fields are described at its ctor in Torpedo.cpp.
struct STorpSteer
{
    float m_fArmDist, m_fDudCos1, m_fDudChance1, m_fDudCos2, m_fDudChance2, m_fDudCos3, m_fDudChance3, m_fDudCos4, m_fDudChance4;   // the (cos, chance) pairs: Torpedo.cpp's ctor
    bool  m_bMagnetic;
    int   m_nMaxSignal;
    float m_fPrematureRate;

    STorpSteer(int type);
};

// vftable 0x100376b0 (30 slots), 0x120 bytes.
class amun_Torpedo : public CSimAmmo
{
public:
    int           m_nType;                  // +0xA8  "type" (enum T_I .. T_VII)
    SSimAutoList  m_List;                   // +0xAC  in the list of running torpedoes (CSimController::s_p44984)
    float         m_fDepth;                 // +0xBC  "depth" 5 (slot 28 clamps it to [1, 25]); running depth, m -> scene units in Init
    float         m_fMaxDiveAngle;          // +0xC0  "max_dive_angle" 20 (deg -> rad in Init)
    int           m_nSpeeds;                // +0xC4  "Speeds" count
    int           m_nSpeedSel;              // +0xC8  the selected speed setting (index into m_pSpeeds)
    STorpSpeed   *m_pSpeeds;                // +0xCC  owned
    sObject      *m_pSplash;                // +0xD0  "splash"
    sObject      *m_pDud;                   // +0xD4  "dud_effect"
    sObject      *m_pWaterExpl;             // +0xD8  "water_explosion"
    sObject      *m_pUnderExpl;             // +0xDC  "under_explosion"
    sObject      *m_pAboveExpl;             // +0xE0  "above_explosion"
    float         m_fImpulse;               // +0xE4  "Detonating/impulse" 2000
    STorpSteer   *m_pSteer;                 // +0xE8  owned; the pistol (0 after a dud)
    float         m_fTurnRadius;            // +0xEC  95: the turn radius (m; scene units after Init)
    float         m_fMaxTurnAngle;          // +0xF0  "max_turn_angle" 135 (95 before May 1941): the gyro angle limit
    float         m_fGyroAngle;             // +0xF4  the gyro angle (radians); after Init the absolute course to steer
    float         m_fRunTimeLeft;           // +0xF8  the TDC run time at launch (wpn_SubTorpedoSys: m_fRunTime of the side), counted down to 0 each sub-step; sh3.exe's TargetRange shows it
    float         m_vRun[3];                // +0xFC  set speed (units/s; 0 = engine stopped), range, distance run (units)
    float         m_fYaw, m_fPitch;         // +0x108 heading (yaw) and pitch (radians)
    float         m_fTurnRate;              // +0x110 turn rate (rad/s): speed / turn radius
    float         m_vLocalVel[3];           // +0x114 velocity in the torpedo's own frame (units/s)

    amun_Torpedo(sRuntimeInstance **list, sObject *owner);   // 0x100215c0
    amun_Torpedo(amun_Torpedo &other);               // 0x100216d0
    virtual ~amun_Torpedo();                                               // 0x10021910
    virtual amun_Torpedo **GetTorpedoes() { return g_apSimTorpedoes; }     // 27
    virtual unsigned int GetClassID() { return TORPEDO_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == TORPEDO_CLASSID || CSimAmmo::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new amun_Torpedo(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x100219b0
    virtual int Load(char *data, int size);                                // 0x10021a20
    virtual void Reset();                                                  // 0x10021a90
    virtual void Stop();                                                   // 0x10021a70
    virtual int Init();                               // 0x10021d80
    virtual void Update(float dt);                                         // 0x10021fc0
    virtual void CreateNet();                                              // 0x100219c0
    virtual void Hit(SRayHit *hit);                                  // 26 0x10022d80
    virtual void SetBC(float v);                                           // 28 0x10021d30
    virtual void Steer(float) {}                                            // 29 (0x1002f190)  the course steering hook (pattern runners)

    void Dud();                                                            // 0x10021cd0
    void Explode(float *at);                                               // 0x10021ab0
    void Detonate(SRayHit *hit);                                           // 0x10021c70
};

class amun_TorpedoClass : public CRuntimeProps
{
public:
    amun_TorpedoClass();                              // 0x10021180
    virtual unsigned int GetClassID() { return TORPEDO_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new amun_Torpedo(list, (sObject *)id0);
    }
};

// vftable 0x10037618 (38 slots), 0x13c bytes.
class amun_LuTorpedo : public amun_Torpedo
{
public:
    float m_fPatternRadius;                 // +0x120  105: the pattern turn radius (m)
    float m_fStraightRun;                   // +0x124  "straight_run" 2500 (m)
    float m_fBaseCourse;                    // +0x128  the pattern's base course (deg relative to the launch; rad absolute after Init)
    float m_fLegLength;                     // +0x12C  800: the leg length (m)
    float m_fLegAngle;                      // +0x130  90: the legs' angle to the base course (deg; rad, signed after Init)
    int   m_nRunState;                      // +0x134  the run state (0 straight, 1/2 turning, 3 leg)
    float m_fLegStart;                      // +0x138  where the leg started

    amun_LuTorpedo(sRuntimeInstance **list, sObject *owner); // 0x10022f30
    amun_LuTorpedo(amun_LuTorpedo &other);           // 0x10022fc0
    virtual ~amun_LuTorpedo() {}
    virtual unsigned int GetClassID() { return LUTORPEDO_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == LUTORPEDO_CLASSID || amun_Torpedo::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new amun_LuTorpedo(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x10023030
    virtual int Init();                                                    // 0x10023040
    virtual void Steer(float dt);                                           // 0x100231a0
    virtual float GetStraightRun() { return m_fStraightRun; }              // 30
    virtual void SetStraightRun(float v) { m_fStraightRun = v; }           // 31
    virtual float Get128() { return m_fBaseCourse; }                       // 32
    virtual void Set128(float v) { m_fBaseCourse = v; }                    // 33
    virtual float Get12C() { return m_fLegLength; }                        // 34
    virtual void Set12C(float v) { m_fLegLength = v; }                     // 35
    virtual float Get130() { return m_fLegAngle; }                         // 36
    virtual void Set130(float v) { m_fLegAngle = v; }                      // 37
};

class amun_LuTorpedoClass : public amun_TorpedoClass
{
public:
    amun_LuTorpedoClass();                            // 0x10022ec0
    virtual unsigned int GetClassID() { return LUTORPEDO_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new amun_LuTorpedo(list, (sObject *)id0);
    }
};

// vftable 0x100378c0, 0x144 bytes: the ladder ("leg_length") torpedo.
class amun_FaTorpedo : public amun_LuTorpedo
{
public:
    int    m_nLegs;                         // +0x13C  "Ladder" count
    float *m_pLegs;                         // +0x140  owned; the allowed leg lengths (m)

    amun_FaTorpedo(sRuntimeInstance **list, sObject *owner); // 0x100233a0
    amun_FaTorpedo(amun_FaTorpedo &other);           // 0x10023450
    virtual ~amun_FaTorpedo()
    {
        if (m_pLegs)
            EngFree(m_pLegs);
    }
    virtual unsigned int GetClassID() { return FATORPEDO_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == FATORPEDO_CLASSID || amun_LuTorpedo::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new amun_FaTorpedo(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x100234c0
    virtual int Load(char *data, int size);                                // 0x10023530
    virtual void Set128(float v) { m_fBaseCourse = (v < 0 ? -1 : 1) * 90.0f; }
    virtual void Set12C(float v);                                          // 0x100234d0
    virtual void Set130(float) { m_fLegAngle = 90.0f; }
};

class amun_FaTorpedoClass : public amun_TorpedoClass
{
public:
    amun_FaTorpedoClass();                            // 0x100232b0
    virtual unsigned int GetClassID() { return FATORPEDO_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new amun_FaTorpedo(list, (sObject *)id0);
    }
};

// vftable 0x10037750, 0x134 bytes: the acoustic homing torpedo.
class amun_AcousticTorpedo : public amun_Torpedo
{
public:
    float m_fStraightRun;                   // +0x120  "straight_run" 400 (m, at least 400)
    float m_fAttenuation;                   // +0x124  700 (m); (3 / value)^2 after Init: the distance attenuation of a heard signal
    float m_fOwnDirectivity;                // +0x128  0.1: the torpedo's directivity (0: all round, 1: only ahead)
    float m_fSrcDirectivity;                // +0x12C  0.2: the heard ship's directivity
    float m_fListenTimer;                   // +0x130  the time to the next listen (every 2 s)

    amun_AcousticTorpedo(sRuntimeInstance **list, sObject *owner) : amun_Torpedo(list, owner)
    {
        m_fStraightRun = 400.0f;
        m_fAttenuation = 700.0f;
        m_fOwnDirectivity = 0.1f;
        m_fSrcDirectivity = 0.2f;
    }
    amun_AcousticTorpedo(amun_AcousticTorpedo &other) : amun_Torpedo(other)
    {
        m_fStraightRun = other.m_fStraightRun;
        m_fAttenuation = other.m_fAttenuation;
        m_fOwnDirectivity = other.m_fOwnDirectivity;
        m_fSrcDirectivity = other.m_fSrcDirectivity;
    }
    virtual ~amun_AcousticTorpedo() {}
    virtual unsigned int GetClassID() { return ACOUSTICTORPEDO_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == ACOUSTICTORPEDO_CLASSID || amun_Torpedo::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new amun_AcousticTorpedo(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x10023620
    virtual int Init();                                                    // 0x10023630
    virtual void Steer(float dt);                                           // 29 0x100236b0  the acoustic homing (AcousticTorpedo.cpp)
};

class amun_AcousticTorpedoClass : public amun_TorpedoClass
{
public:
    amun_AcousticTorpedoClass();                      // 0x10023580
    virtual unsigned int GetClassID() { return ACOUSTICTORPEDO_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new amun_AcousticTorpedo(list, (sObject *)id0);
    }
};

#endif // SIM_TORPEDO_H
