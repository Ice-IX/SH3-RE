// TimeComprManager.h - CTimeComprManager, Utils.dll's time compression manager (TimeCompr.cpp has its
// functions).  Its own header since the cleanup C11: the community patches in sh3.exe read and write its
// compression fields directly (the interface has no setters for them).  Outside Utils.dll only the members
// are used (static_cast from GetTimeComprManager()); the object is Utils.dll's static instance.
#ifndef UTILS_TIMECOMPRMANAGER_H
#define UTILS_TIMECOMPRMANAGER_H

#include <list>
#include "../Kernel/Kernel.h"           // ENG_ASSERT_OFFSET
#include "../MessageNet/IMessageNet.h"
#include "UtilsInterfaces.h"

#define NUM_COMPR 15

// MsgNet::SIDNet as Utils.dll's header had it (inline constructor; IMessageNet.h's client view
// declares it noinline, which would call the import).
struct SComprID
{
    unsigned short id;
    unsigned char  machine;

    SComprID() { id = 0xFFFF; machine = 0xFF; }
};

class CTimeComprManager : public MsgNet::CMessage, public ITimeComprManager
{
public:
    float m_fPrevCompr;             // +0x28  compression of the last Update
    float m_fCompr;                 // +0x2C  requested compression
    float m_fPrevMax;               // +0x30  limit of the last Update
    float m_fMax;                   // +0x34  current limit (lowest limit of this frame's causes)
    float m_aCompr[NUM_COMPR];      // +0x38  limit per cause (time factor; 1.0 by default)
    float m_fFrameTime;             // +0x74  set by sh3.exe each frame (SetFrameTime); unit not visible here
    SComprID m_ID;                  // +0x78

    std::list<ITimeComprListener *> m_listeners;                             // +0x7C

    CTimeComprManager(bool bStatic);
    virtual ~CTimeComprManager()
    {
        m_listeners.clear();
    }

    // MsgNet::IBaseObject
    virtual unsigned short GetObjectType() { return 0xead6; }
    virtual MsgNet::SIDNet &GetID() { return *(MsgNet::SIDNet *)&m_ID; }
    // MsgNet::IMessage
    virtual unsigned int GetPhysicalDest() { return 1; }
    virtual void Serialize(MsgNet::CMsgStream *stream);
    virtual bool OnReceive(MsgNet::IMessenger *messenger);

    // ITimeComprManager
    virtual void Init();
    virtual void Release();
    virtual char const *GetComprName(int index);
    virtual void SetCompr(int index, float value);
    virtual float GetCompr(int index);
    virtual void DoCommand(int cmd, float value);
    virtual void SetTimeCompr(int mode, float factor);
    virtual int IsLimited();
    virtual void SetFrameTime(int t);
    virtual float GetFrameTime();
    virtual void EndFrame();
    virtual void AddListener(intptr_t listener);     // (X3: pointer-sized)
    virtual void RemoveListener(intptr_t listener);
};
ENG_ASSERT_OFFSET(CTimeComprManager, m_fPrevCompr, 0x28);
ENG_ASSERT_OFFSET(CTimeComprManager, m_fMax, 0x34);

#endif // UTILS_TIMECOMPRMANAGER_H
