// SimMessages.h - the 21 network messages of SH3Sim.act (our file name: the TU has no
// __FILE__).  Message names are attested by their creators' GetName strings (sObjDestroyMsg ..
// sContactMsg, net types 0x96C-0x981, .CRT$XCU slots 29-49); the base classes, the creator
// template and every member name are ours.  re/docs/sh3sim.md.
#ifndef SH3SIM_SIMMESSAGES_H
#define SH3SIM_SIMMESSAGES_H
#include <string.h>
#include "../Kernel/Kernel.h"
#include "../MessageNet/IMessageNet.h"
#include "../SimData/SimData.h"     // CEarthCoords: the messages' geodetic positions

using namespace MsgNet;

// Byte-stream helpers of Serialize (big-endian; global functions, so LTCG gives them register
// conventions: stream in eax, value pointer in edx/ecx).   // our names
bool SimSerByte(CMsgStream *s, unsigned char *v);                      // 0x100243f0
bool SimSerInt(CMsgStream *s, void *v);                                // 0x10024450
bool SimReadInt(CMsgStream *s, void *v);                               // 0x10024580
bool SimWriteFloats(CMsgStream *s, float *v, unsigned int n);          // 0x100244b0
bool SimReadFloats(CMsgStream *s, float *v, unsigned int n);           // 0x10024510
bool SimSerShort(CMsgStream *s, unsigned short *v);                    // 0x100270b0
__declspec(noinline) bool SimSerDouble(CMsgStream *s, double *v);     // 0x100254e0 (SimNetEx.cpp; FITTED noinline: out of line in the original's callers)

// An ID without SIDNet's member functions: SH3Sim imports none of them (the nil test and the
// nil initialisation are inline).   // FITTED
struct SSimID
{
    SSimID() { id = 0xFFFF; machine = 0xFF; }
    unsigned short id;
    unsigned char  machine;
};

// The common base of the messages.   // our name and members
class CSimMsg : public CMessage
{
public:
    int   m_n24;                    // +0x24  1: resend periodically (master side)
    float m_f28;                    // +0x28  periods, seconds (0.25 / 4.0 set by the net controllers)
    float m_f2C;                    // +0x2C
    float m_f30;                    // +0x30
    bool m_b34;                     // +0x34

    CSimMsg() : CMessage(false) { m_n24 = 0; m_f28 = m_f2C = m_f30 = 0; m_b34 = true; }
    virtual ~CSimMsg()
    {
        if (m_Flags & 0x80) {
            m_bStatic = true;
            GetDefaultMessenger()->CancelMessage(this);
        }
    }
    static void operator delete(void *p) { EngFree(p); }
};

// A message carrying a registered ID and the object that handles it on receipt.   // FITTED
class CSimObjMsg : public CSimMsg
{
public:
    SSimID m_ID;                    // +0x38

    CSimObjMsg();
    virtual ~CSimObjMsg()
    {
        if (m_ID.id != 0xFFFF && m_ID.machine != 0xFF)
            GetDefaultIDManager()->ReleaseID(*(SIDNet *)&m_ID);
    }
    virtual unsigned short GetObjectType() { return 0; }   // P10: the original's slot 1 (0x10001010), not pure
    virtual SIDNet &GetID() { return *(SIDNet *)&m_ID; }
    virtual bool OnReceive(IMessenger *messenger) { return true; }
};

// The messages delivered to a target object on receipt.   // our name
class CSimTargetMsg : public CSimObjMsg
{
public:
    void *m_pTarget;                // +0x3C  the addressed net controller (CSimNetCtl; its CSimObjMsg base at +0x40)

    CSimTargetMsg() { m_pTarget = 0; }
    virtual bool OnReceive(IMessenger *messenger);     // 0x100264a0 (SimMessages.cpp: Airplane uses it first, yet it lies here)
};

// The object creator of a message: statically initialised, registered by the dynamic
// initializer.  CreateObject uses plain new (EngAlloc(size, 0, 0)).   // our name
template <class T, unsigned short ID>
class TSimCreator : public IObjectCreator
{
public:
    TSimCreator() { Register(this); }
    virtual ~TSimCreator() { UnRegister(ID); }
    virtual unsigned short GetType() { return ID; }
    virtual char const *GetName() { return T::GetStaticName(); }
    virtual IBaseObject *CreateObject() { return new T(false); }
    virtual void vf03() {}
    static void operator delete(void *p) { EngFree(p); }
};

// What the messages carry (multiplayer replication of the simulation; the master machine of an
// object sends, the others apply).  ID is the net object type, DEST the physical destination
// code returned by GetPhysicalDest (2, 5 or 7; their exact meaning is MessageNet's, not decoded
// here):
//   0x96C sObjDestroyMsg      an object is destroyed (CSimController::Destroy)
//   0x96D sObjPosMsg          a unit's position (geodetic, doubles), angles, momentum, angular momentum
//   0x96E sHydroStatMsg       a floating unit's mass (kg; sent when it changes by > 1%: flooding)
//   0x96F sShipCmdMsg         a ship's rudder order, propeller shaft rates and declutch bits
//   0x970 sAirplaneCmdMsg     an airplane's autopilot order (speed, height, target point)
//   0x971 sSubDepthMsg        a submarine's ordered depth and its main ballast / dive tank
//                             levels, orders and blow flags
//   0x972 sTurretAnglesMsg    a turret's yaw and pitch
//   0x973 sCannonFireMsg      a gun salvo
//   0x974..0x97C              the other weapons firing: searchlight, depth-charge rack, K-gun,
//                             hedgehog, torpedo tube open/fire/end of fire, Bold decoy, bomb
//   0x97D sTorpedoPosMsg      a torpedo's position and steering
//   0x97F sTorpedoExplMsg     where a torpedo exploded
//   0x980 sExtensiblePosMsg   a mast's raise/lower position
//   0x981 sContactMsg         an AI contact (the contact's net ID and its data)
// The roles above come from the message names and from where the net controllers send them
// (SimNet.cpp, SimNetEx.cpp); the payload member names are ours.
#define SIMMSG_COMMON(NAME, ID, DEST) \
    public: \
        static const char *GetStaticName() { return #NAME; } \
        static TSimCreator<NAME, ID> s_creator; \
        virtual unsigned short GetObjectType() { return ID; } \
        virtual unsigned int GetPhysicalDest() { return DEST; } \
        virtual void Serialize(CMsgStream *s);

class sObjDestroyMsg : public CSimMsg
{
    SIMMSG_COMMON(sObjDestroyMsg, 0x96C, 7)
    bool m_b38;                     // +0x38
    sObjDestroyMsg(bool) { m_Flags |= 0x100; m_b34 = false; m_b38 = false; }
};

// The position messages hold SimData's CEarthCoords (x / z doubles in metres, wrapped to the world, y a
// float; class ids 0x20000000 / 0x10000000: CEarthCoords / CTypeID, vftables 0x100336ec / 0x10033700; their
// inline members are emitted with the Airplane object, 0x10004380-0x10004400).

class sObjPosMsg : public CSimTargetMsg
{
    SIMMSG_COMMON(sObjPosMsg, 0x96D, 5)
    CEarthCoords m_Pos;             // +0x40
    float m_v60[3];                 // +0x60
    float m_v6C[3];                 // +0x6C
    float m_v78[3];                 // +0x78
    __declspec(noinline) sObjPosMsg(bool);   // 0x10025830 (this eax; FITTED noinline: LTCG inlines it into CSimHydroNet's ctor otherwise)
};

class sHydroStatMsg : public CSimTargetMsg
{
    SIMMSG_COMMON(sHydroStatMsg, 0x96E, 5)
    float m_f40;                    // +0x40
    sHydroStatMsg(bool) { m_f40 = 1.0f; }
};

class sShipCmdMsg : public CSimTargetMsg
{
    SIMMSG_COMMON(sShipCmdMsg, 0x96F, 5)
    float m_fOrder;                 // +0x40  the rudder order (SAirWing::m_fAngle)
    bool m_b44;                     // +0x44
    bool m_b45;                     // +0x45
    int  m_Data[8];                 // +0x48
    sShipCmdMsg(bool) { m_fOrder = 0; m_b45 = false; m_b44 = false; memset(m_Data, 0, sizeof(m_Data)); }
};

class sAirplaneCmdMsg : public CSimTargetMsg
{
    SIMMSG_COMMON(sAirplaneCmdMsg, 0x970, 5)
    float m_fOrderSpeed, m_fMinHeight;  // +0x40  (unit_Airplane's)
    CEarthCoords m_Pos;             // +0x48
    float m_v68[3];                 // +0x68
    sAirplaneCmdMsg(bool) { m_fOrderSpeed = m_fMinHeight = 0; m_v68[0] = m_v68[1] = m_v68[2] = 0; }   // 0x10025a70
};

class sSubDepthMsg : public CSimTargetMsg
{
    SIMMSG_COMMON(sSubDepthMsg, 0x971, 5)
    float m_fDepth;                 // +0x40  the ordered depth (unit_Submarine::m_f418)
    float m_fLevel[2];              // +0x44  the main ballast's and the dive tank's levels (m_41C, m_430)
    float m_fOrder[2];              // +0x4C  their ordered levels
    bool  m_bBlowing[2];            // +0x54  their blowing flags
    sSubDepthMsg(bool) { m_fDepth = 0; m_fLevel[0] = m_fLevel[1] = 0; m_fOrder[0] = m_fOrder[1] = 0; m_bBlowing[1] = false; m_bBlowing[0] = false; }
};

class sTurretAnglesMsg : public CSimTargetMsg
{
    SIMMSG_COMMON(sTurretAnglesMsg, 0x972, 5)
    float m_f40, m_f44;             // +0x40
    sTurretAnglesMsg(bool) { m_f40 = m_f44 = 0; }
};

class sCannonFireMsg : public CSimTargetMsg
{
    SIMMSG_COMMON(sCannonFireMsg, 0x973, 5)
    bool  m_b40, m_b41;             // +0x40
    float m_f44;                    // +0x44
    char  m_Data[0xA8 - 0x48];      // +0x48
    sCannonFireMsg(bool) { m_b40 = false; m_f44 = 10000.0f; m_b41 = false; memset(m_Data, 0, sizeof(m_Data)); }
};

class sSearchlightFireMsg : public CSimMsg
{
    SIMMSG_COMMON(sSearchlightFireMsg, 0x974, 5)
    bool m_b38;                     // +0x38
    sSearchlightFireMsg(bool) { m_Flags |= 0x100; m_b38 = false; }
};

class sDCRackFireMsg : public CSimMsg
{
    SIMMSG_COMMON(sDCRackFireMsg, 0x975, 5)
    bool m_b38;                     // +0x38
    int  m_n3C;                     // +0x3C
    sDCRackFireMsg(bool) { m_Flags |= 0x100; m_b38 = false; m_n3C = 0; }
};

class sKGunFireMsg : public CSimMsg
{
    SIMMSG_COMMON(sKGunFireMsg, 0x976, 5)
    bool  m_b38;                    // +0x38
    int   m_n3C;                    // +0x3C
    float m_v40[3];                 // +0x40
    __declspec(noinline) sKGunFireMsg(bool);   // 0x10025d10 (this esi; FITTED noinline, like sBombFireMsg's)
};

class sHedgehogFireMsg : public CSimMsg
{
    SIMMSG_COMMON(sHedgehogFireMsg, 0x977, 5)
    sHedgehogFireMsg(bool) { m_Flags |= 0x100; }
};

class sOpenTubeMsg : public CSimMsg
{
    SIMMSG_COMMON(sOpenTubeMsg, 0x978, 5)
    bool m_b38, m_b39;              // +0x38
    __declspec(noinline) sOpenTubeMsg(bool);   // 0x10025dd0 (FITTED noinline, like sBombFireMsg's)
};

class sFireTubeMsg : public CSimMsg
{
    SIMMSG_COMMON(sFireTubeMsg, 0x979, 7)
    bool m_b38, m_b39;              // +0x38
    int  m_n3C, m_n40, m_n44, m_n48; // +0x3C
    __declspec(noinline) sFireTubeMsg(bool);   // 0x10025e50 (FITTED noinline)
};

class sEndFireTubeMsg : public CSimMsg
{
    SIMMSG_COMMON(sEndFireTubeMsg, 0x97A, 2)
    bool m_b38;                     // +0x38
    __declspec(noinline) sEndFireTubeMsg(bool);   // 0x10025f10 (FITTED noinline)
};

class sBoldFireMsg : public CSimMsg
{
    SIMMSG_COMMON(sBoldFireMsg, 0x97B, 7)
    sBoldFireMsg(bool) { m_Flags |= 0x100; }
};

class sBombFireMsg : public CSimMsg
{
    SIMMSG_COMMON(sBombFireMsg, 0x97C, 7)   // P10: GetPhysicalDest 7 (the original's slot: 0x10026430, `mov eax, 7`)
    CEarthCoords m_Pos;             // +0x38  the release position
    float m_v58[3];                 // +0x58  the angles
    float m_v64[3];                 // +0x64  the velocity
    __declspec(noinline) sBombFireMsg(bool);   // 0x10025fc0 (this esi; FITTED noinline)
};

class sTorpedoPosMsg : public CSimTargetMsg
{
    SIMMSG_COMMON(sTorpedoPosMsg, 0x97D, 5)
    CEarthCoords m_Pos;             // +0x40
    float m_v60[2];                 // +0x60
    float m_f68;                    // +0x68
    float m_v6C[2];                 // +0x6C
    float m_v74[3];                 // +0x74
    __declspec(noinline) sTorpedoPosMsg(bool);   // 0x100260d0 (this eax; FITTED noinline, like sObjPosMsg's)
};

class sTorpedoExplMsg : public CSimMsg
{
    SIMMSG_COMMON(sTorpedoExplMsg, 0x97F, 5)
    CEarthCoords m_Pos;             // +0x38  where it exploded
    __declspec(noinline) sTorpedoExplMsg(bool);   // 0x10026200 (this esi; FITTED noinline)
};

class sExtensiblePosMsg : public CSimTargetMsg
{
    SIMMSG_COMMON(sExtensiblePosMsg, 0x980, 5)
    int m_n40;                      // +0x40
    sExtensiblePosMsg(bool) { m_n40 = 0; }
};

class sContactMsg : public CSimMsg
{
    SIMMSG_COMMON(sContactMsg, 0x981, 5)
    SSimID m_Unit;                  // +0x38  the contact's net ID
    int    m_n3C;                   // +0x3C
    float  m_f40, m_f44;            // +0x40
    int    m_n48[4];                // +0x48
    __declspec(noinline) sContactMsg(bool);   // 0x10026340 (FITTED noinline, like sBombFireMsg's)
};

#endif // SH3SIM_SIMMESSAGES_H
