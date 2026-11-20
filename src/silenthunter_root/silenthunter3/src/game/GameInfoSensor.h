// GameInfoSensor.h (original name) -- torpedo bookkeeping and sensors monitoring controllers.
// The EngAlloc lines of the inline Clone/CreateInstance bodies (44, 64, 94, 105) are observable.
#ifndef GAME_GAMEINFOSENSOR_H
#define GAME_GAMEINFOSENSOR_H
#include "GameInfoSensor_decls.h"
// Part of sh3.exe (game library; code in GameInfoSensor.cpp).  Do not change the line count above line 106.
#define GAMEINFOTORPEDO_CLASSID     0x39eeef7c
#define GAMEINFOTORPEDO_NETTYPE     0x8ca0
#define MONITORINGSENSORS_CLASSID   0x3a2e0940

// Controller attached to a fired torpedo: keeps CGameInfo's torpedo counters and a list
// of live torpedoes sorted by target range.  Replicated over the network (CMessage).
class CGameInfoTorpedo : public sController, public MsgNet::CMessage
{
public:
    bool               m_counted;   // +0x64  counted in CGameInfo::m_torpedoesRunning
    CGameInfoTorpedo  *m_next;      // +0x68  s_head list
    MsgNet::SIDNet     m_target;    // +0x6c  network id of the target unit
    float              m_time;      // +0x70  running time

    CGameInfoTorpedo(sRuntimeInstance **list);
    CGameInfoTorpedo(bool);
    CGameInfoTorpedo(CGameInfoTorpedo &other);
    virtual ~CGameInfoTorpedo();
    void Init();
    void Unlink();
    void Insert();
    void AttachToTarget();
    float GetTargetRange();
    float GetTime();
    // sVirtual / sRuntimeInstance / sRefTarget
    virtual unsigned int GetClassID() { return GAMEINFOTORPEDO_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == GAMEINFOTORPEDO_CLASSID || sController::IsKindOf(id); }
#ifdef GIS_EMIT_ORDER   // FITTED (emission order; defined by GameInfoSensor.cpp only, codegen-recipes item 108)
#define GIS_LATE(f) f();
#define GIS_TDELETE static void operator delete(void *p) { EngFree(p); GIS_M2(); }
#else
#define GIS_LATE(f)
#define GIS_TDELETE
#endif

    virtual sRuntimeInstance *Clone()
    {
        return new(__FILE__, __LINE__) CGameInfoTorpedo(*this);
    }
    virtual sRuntimeClass *GetRuntimeClass(); virtual void Action(float dt);
    // IBaseObject
    virtual void *GetInterface(unsigned int iid, unsigned short role);
    virtual unsigned short GetObjectType() { return GAMEINFOTORPEDO_NETTYPE; }
    // IMessage
    virtual unsigned int GetPhysicalDest() { return 6; }
    virtual void Serialize(MsgNet::CMsgStream *stream);
    static const char *GetStaticName() { return "sGameInfoTorpedo"; }
    static MsgNet::TObjectCreator<CGameInfoTorpedo, GAMEINFOTORPEDO_NETTYPE> s_creator;
    static CGameInfoTorpedo *s_head, *s_current; GIS_TDELETE
};
extern CGameSim *g_pMonitorSim;         // the simulation front end (0x5fefc0)
extern int g_bShowSensors;       // 0x5fefbc: only referenced from a data table of sh3.exe (0x53d2d0)
class CGameInfoTorpedoClass : public sRuntimeClass
{
public:
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    {   GIS_LATE(GIS_M2)
        return new(__FILE__, __LINE__) CGameInfoTorpedo(list);
    }
    CGameInfoTorpedoClass(char *name = "GameInfoTorpedo") : sRuntimeClass(name, 0, (RuntimeCategory)0x3f4) {}
    virtual unsigned int GetClassID() { return GAMEINFOTORPEDO_CLASSID; }
};

// Watches the player boat's sensors node and raises CGameInfo's detection flags.
class CGameInfoMonitoringSensors : public sController
{
public:
    CGameSim *m_sim;            // +0x40
    bool      m_found;          // +0x44  m_sensors looked up
    CSensorsObj *m_sensors;     // +0x48
    bool      m_detected, m_active; // +0x4c, +0x4d
    bool      m_isSub;          // +0x4e  unit type 0..13 or 100..104
    bool      m_flags[5];       // +0x4f
    CGameInfoMonitoringSensors(sRuntimeInstance **list, CGameSim *sim, int type);
    // WORKAROUND (__forceinline): cl declines to inline it into Clone() under /Ob1.
    __forceinline CGameInfoMonitoringSensors(CGameInfoMonitoringSensors &o) : sController(o)
    {
        m_sim = o.m_sim;
        m_isSub = o.m_isSub;    // read right after m_sim, as in sh3.exe (Clone 0x501170)
        m_sensors = 0;
        m_found = false;
        m_detected = false;
        m_active = false;

        for (int i = 0; i < 5; i++) m_flags[i] = false;
        running = true;
    }
    virtual sRuntimeInstance *Clone() { GIS_LATE(GIS_Late) return new(__FILE__, __LINE__) CGameInfoMonitoringSensors(*this); }
    virtual unsigned int GetClassID() { return MONITORINGSENSORS_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == MONITORINGSENSORS_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    void SetDetected(); virtual ~CGameInfoMonitoringSensors() { GIS_LATE(GIS_Late2) }
};

class CGameInfoMonitoringSensorsClass : public sRuntimeClass
{
public:
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int sim, unsigned int type) { GIS_LATE(GIS_Late) return new(__FILE__, __LINE__) CGameInfoMonitoringSensors(list, (CGameSim *)sim, type); }
    CGameInfoMonitoringSensorsClass(char *name = "GameInfoMonitoringSensors") : sRuntimeClass(name, 0, (RuntimeCategory)0x3e8) {}
    virtual unsigned int GetClassID() { return MONITORINGSENSORS_CLASSID; }
};

#endif
