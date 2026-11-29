// TRuntime.h - runtime-class template of the engine's controllers (the .act plugins).  Attested as
// "../Utils/TRuntime.h" (EventCamera, SH3Sound, ...) and as "e:\ubi_projects\silenthunter_root\silenthunter3\src\utils\TRuntime.H"
// (CameraManager, CameraBehavior); EngAlloc lines 28 (Clone) and 38 (RuntimeClass::CreateInstance) occur in those images:
// keep both lines in place.  The exports name the instances: TRuntime<class T, int id, class Base, class RuntimeBase>::rtClass
// (re/docs/cameramanager.md, eventcamera.md).  RuntimeClass's constructor is specialised per instance (class name and
// description).  TConfiguratorCtl copies its data to the controllers of its class below its object.  Not used by sh3.exe or
// Utils.dll.  T: the final class; CLASSID: its class ID; BASE: sController or sRenderController; RTBASE: the runtime class base.
#ifndef UTILS_TRUNTIME_H
#define UTILS_TRUNTIME_H
#pragma once
#ifdef TRUNTIME_PLAIN_NEW           // opt-in (EffectManagers.act: no __FILE__ strings, plain new = EngAlloc(size, 0, 0))
#define TRUNTIME_NEW new
#else                               // default: __LINE__ is that of the use (28, 38)
#define TRUNTIME_NEW new(__FILE__, __LINE__)
#endif
#include "../Kernel/Kernel.h"
#include "UtilsMisc.h"
#include "utlObject.h"

template <class T, int CLASSID, class BASE, class RTBASE>
class TRuntime : public BASE
{
public:
    TRuntime(sRuntimeInstance **list, sObject *owner) : BASE(list) { m_pOwner = owner; m_bFlag = false; }
    TRuntime(TRuntime &other) : BASE(other) { m_pOwner = other.m_pOwner; m_bFlag = false; }
    virtual unsigned int GetClassID() { return CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == CLASSID || BASE::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return TRUNTIME_NEW T(*(T *)this); }
    virtual sRuntimeClass *GetRuntimeClass() { return &rtClass; }

    class RuntimeClass : public RTBASE
    {
    public:
        RuntimeClass();
        virtual unsigned int GetClassID() { return CLASSID; }
        virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
        {
            return TRUNTIME_NEW T(list, (sObject *)id0);
        }
    };
    static __declspec(dllexport) RuntimeClass rtClass;

    sObject *m_pOwner;              // +0x40  id0 of sRuntimeClass::Create
    bool     m_bFlag;               // +0x44
};

// rtClass and RuntimeClass::RuntimeClass() are defined for each instance in the plugin's TU
// (explicit specializations: one initializer per class, no template-instance COMDAT data).

// Configures other controllers: the interface of TConfiguratorCtl.
class IConfigurator
{
public:
    bool m_bAll;                    // +0x04  configure even without an object

    IConfigurator() { m_bAll = false; }
    virtual ~IConfigurator() {}
    virtual bool Configure(sController *self, sObject *obj);
    virtual bool Accept(sRuntimeInstance *inst, int occurrence) { return true; }
    virtual void Apply(sRuntimeInstance *inst);
    virtual sController *GetSource() = 0;
};

// Sweeps the hierarchy for the controllers of the source's class (Configure).
class CConfiguratorSweep : public sVirtual
{
public:
    IConfigurator *m_pConfigurator; // +0x04
    sController   *m_pSelf;         // +0x08
    int            m_nCount;        // +0x0C

    CConfiguratorSweep(IConfigurator *cfg, sController *self) { m_pConfigurator = cfg; m_pSelf = self; m_nCount = 0; }
    virtual int Message(int msg, unsigned int p1, unsigned int p2)
    {
        unsigned int id = m_pConfigurator->GetSource()->GetClassID();
        sRuntimeInstance *inst = (sRuntimeInstance *)p1;
        if (inst->GetClassID() == id && inst != m_pSelf) {
            if (m_pConfigurator->Accept(inst, ++m_nCount))
                m_pConfigurator->Apply(inst);
        }
        return 0;
    }
};

inline bool IConfigurator::Configure(sController *self, sObject *obj)
{
    if (!obj && !m_bAll)
        return false;
    CConfiguratorSweep sweep(this, self);
    utl::FullHSweep::Sweep(obj, &sweep, 0, 0x1D);
    return sweep.m_nCount > 0;
}

inline void IConfigurator::Apply(sRuntimeInstance *inst)
{
    if (inst->GetRuntimeClass()) {
        int size;
        char *data = GetSource()->GetData(0, &size);
        if (data) {
            inst->Load(data, size);
            EngFree(data);
        }
    }
}

// T: the configured controller class; RT: its runtime class.  The data to replicate is a T
// member; InstaceOccurence selects the occurrence to configure (0: all).
template <class T, int CLASSID, class RT>
class TConfiguratorCtl : public TRuntime<TConfiguratorCtl<T, CLASSID, RT>, CLASSID, sController, RT>, public IConfigurator
{
public:
    typedef TRuntime<TConfiguratorCtl<T, CLASSID, RT>, CLASSID, sController, RT> Base;

    T   m_Data;                     // +0x50
    int m_nOccurrence;              // "InstaceOccurence"

#ifdef TRUNTIME_CFG_ALL_FIRST
    // opt-in (CameraBehavior.act build.json): m_bAll stored before m_nOccurrence, as in the copy ctor below and in the
    // original's configurator ctors 0x100021c0/0x10003530/0x10004610 (mov byte [esi+0x4c],1 before mov [esi+0xd8],0)
    TConfiguratorCtl(sRuntimeInstance **list, sObject *owner) : Base(list, owner), m_Data(0) { m_bAll = true; m_nOccurrence = 0; }
#else
    TConfiguratorCtl(sRuntimeInstance **list, sObject *owner) : Base(list, owner), m_Data(0) { m_nOccurrence = 0; m_bAll = true; }
#endif
    TConfiguratorCtl(TConfiguratorCtl &other) : Base(other), m_Data(other.m_Data) { m_bAll = true; m_nOccurrence = other.m_nOccurrence; }

    virtual void Action(float dt)
    {
        sObject *obj = (sObject *)this->target;   // this->: members of the dependent base (two-phase lookup)
        if (obj) {
            if (!obj->child)
                return;
            if (!Configure(this, obj))
                Trace("On the object %s there is a configurator controller %s which  is useless: it didn't replicate its data\n",
                      obj->name, this->GetRuntimeClass()->name);
        }
        this->Remove();
        sRefTarget::DeleteMe();
    }
#ifdef TRUNTIME_ACCEPT_EXPR
    // opt-in (CameraBehavior.act build.json): one boolean expression; the result is built in eax
    // (xor eax,eax / mov eax,1) as in CameraBehavior's HideObjCfg/EditObjPosCfg (camerabehavior.md)
    virtual bool Accept(sRuntimeInstance *inst, int occurrence) { return !m_nOccurrence || occurrence == m_nOccurrence; }
#else
    virtual bool Accept(sRuntimeInstance *inst, int occurrence)
    {
        if (m_nOccurrence && occurrence != m_nOccurrence)
            return false;
        return true;
    }
#endif
    virtual sController *GetSource() { return &m_Data; }
};

#endif // UTILS_TRUNTIME_H
