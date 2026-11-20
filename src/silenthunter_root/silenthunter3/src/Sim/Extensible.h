// Extensible.h - obj_Extensible, the extensible parts of a submarine, and its net side (FITTED
// file name; the runtime class name, description, property names and type enum are attested).
// Members: Extensible.cpp (TU 32) and, for the net side, SimNetEx.cpp.  re/docs/sh3sim.md.
#ifndef SIM_EXTENSIBLE_H
#define SIM_EXTENSIBLE_H
#include "SimParts.h"
#include "SimUnitNet.h"
#include "../property/property.h"

#define EXTENSIBLE_CLASSID      0x37BA9324
#define SNORKEL_CLASSID         0x37BA9325
#define CONNINGTOWER_CLASSID    0x37BA9785
#define PENDULUM_CLASSID        0x37C6BFFA
#define SIMEXTNET_CLASSID       0x2DD7CD01
#define SUBMARINE_CLASSID       0x2E7A6593

// The extensible's net side (0xc8 bytes, vftable 0x10038d38): the position message.  Its members
// are in the code-only region after TU 28 (Action 0x10025640, OnNetMessage 0x100256d0, Refresh
// 0x10025600, SerializeState 0x10025730).   // FITTED name
class CSimExtensibleNet : public CSimNetCtl
{
public:
    sExtensiblePosMsg m_Pos;                // +0x84

    __declspec(noinline) CSimExtensibleNet(CSimController *ctl) : CSimNetCtl(ctl), m_Pos(false) { SimNetSetup(&m_Pos, 5.0f, this); }   // FITTED noinline (out of line in the original: this eax, ctl ecx)
    virtual unsigned int GetClassID() { return SIMEXTNET_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SIMEXTNET_CLASSID || CSimNetCtl::IsKindOf(id); }
    virtual void Action(float dt);                                          // 0x10025640
    virtual int OnNetMessage(CSimMsg *msg);                                 // 0x100256d0
    virtual void Refresh();                                                 // 0x10025600
    virtual void SerializeState(CMsgStream *s);                             // 0x10025730
};

// A mast of the submarine (periscope, antenna, snorkel) raised and lowered over ext_time seconds.
// vftable 0x10038e10 (30 slots), 0xcc bytes.  The height moves between m_fC4 (retracted) and
// m_fC8 (extended); m_fB8 is the current fraction, m_fB4 the wanted one.  m_fC4/m_fC8 are in
// metres above the submarine's keel; m_fBC/m_fMaxHeight the object's local y (scene units).
class obj_Extensible : public CSimAttached
{
public:
    int   m_nType;                          // +0xAC  "type" (PERISCOPE_ATTAK .. SNORKEL)
    float m_fExtTime;                       // +0xB0  "ext_time" 10 (s); inverted (1/s) by Init
    float m_fB4;                            // +0xB4  wanted fraction [0, 1]
    float m_fB8;                            // +0xB8  current fraction
    float m_fBC;                            // +0xBC  retracted local y (the snorkel's swing: its start angle)
    float m_fMaxHeight;                     // +0xC0  "max_height" (m in the file; the extended local y after Init)
    float m_fC4;                            // +0xC4  retracted height
    float m_fC8;                            // +0xC8  extended height

    __declspec(noinline) obj_Extensible(sRuntimeInstance **list, sObject *owner) : CSimAttached(list, owner)   // FITTED noinline (out of line in the original: this in edx)
    {
        m_nA0 = 1;
        m_nType = 0;
        m_fB4 = m_fB8 = 0;
        m_fBC = m_fMaxHeight = 0;
        m_fC4 = m_fC8 = 0;
        m_fExtTime = 10.0f;
    }
    __declspec(noinline) obj_Extensible(obj_Extensible &other) : CSimAttached(other)   // FITTED noinline (this esi, other edi)
    {
        m_nType = other.m_nType;
        m_fExtTime = other.m_fExtTime;
        m_fBC = other.m_fBC;
        m_fMaxHeight = other.m_fMaxHeight;
        m_fB4 = other.m_fB4;
        m_fB8 = other.m_fB8;
        m_fC4 = other.m_fC4;
        m_fC8 = other.m_fC8;
    }
    virtual unsigned int GetClassID() { return EXTENSIBLE_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == EXTENSIBLE_CLASSID || CSimAttached::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new obj_Extensible(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x1002e920
    virtual int Init();                                                    // 0x1002e960
    virtual void Update(float dt);                                         // 0x1002ec10
    virtual void CreateNet();                                              // 0x1002e930
    virtual float GetFraction() { return m_fB8; }                          // 26
    virtual void SetTarget(float f);                                       // 27 0x1002eab0
    virtual float GetHeight(bool abs);                                     // 28 0x1002eb10
    virtual void SetHeight(float h, bool abs);                             // 29 0x1002eb50
};

class obj_ExtensibleClass : public CRuntimeProps
{
public:
    __declspec(noinline) obj_ExtensibleClass();    // 0x1002e730 (this on the stack; obj_SnorkelClass calls it)
    virtual unsigned int GetClassID() { return EXTENSIBLE_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new obj_Extensible(list, (sObject *)id0);
    }
};

#endif // SIM_EXTENSIBLE_H
