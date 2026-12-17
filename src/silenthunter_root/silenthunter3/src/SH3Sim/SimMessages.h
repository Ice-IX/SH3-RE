// SimMessages.h - the 21 network messages of SH3Sim.act (our file name: the TU has no
// __FILE__).  Message names are attested by their creators' GetName strings (sObjDestroyMsg ..
// sContactMsg, net types 0x96C-0x981, .CRT$XCU slots 29-49); the base classes, the creator
// template and every member name are ours.  re/archive/docs/sh3sim.md.
#ifndef SH3SIM_SIMMESSAGES_H
#define SH3SIM_SIMMESSAGES_H
#include <string.h>
#include "../Kernel/Kernel.h"
#include "../MessageNet/IMessageNet.h"
#include "../SimData/SimData.h"     // CEarthCoords: the messages' geodetic positions

using namespace MsgNet;

// Byte-stream helpers of Serialize (big-endian).   // our names
bool SimSerByte(CMsgStream *s, unsigned char *v);                      // 0x100243f0
bool SimSerInt(CMsgStream *s, void *v);                                // 0x10024450
bool SimReadInt(CMsgStream *s, void *v);                               // 0x10024580
bool SimWriteFloats(CMsgStream *s, float *v, unsigned int n);          // 0x100244b0
bool SimReadFloats(CMsgStream *s, float *v, unsigned int n);           // 0x10024510
bool SimSerShort(CMsgStream *s, unsigned short *v);                    // 0x100270b0
bool SimSerDouble(CMsgStream *s, double *v);     // 0x100254e0 (SimNetEx.cpp)

// An ID without SIDNet's member functions: SH3Sim imports none of them (the nil test and the
// nil initialisation are inline).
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
    int   m_nBurst;                 // +0x24  sends left in a burst of resends (master side)
    float m_fTime;                  // +0x28  the resend timer; on the receiving side the post time of the last message applied
    float m_fPeriod;                // +0x2C  the resend period, seconds (SimNetSetup)
    float m_fBurstPeriod;           // +0x30  a burst's resend period (0.25 s)
    bool m_bNeedsStart;             // +0x34  a remote object not started yet is started first (CSimNetCtl::HandleMessage)

    CSimMsg() : CMessage(false) { m_nBurst = 0; m_fTime = m_fPeriod = m_fBurstPeriod = 0; m_bNeedsStart = true; }
    virtual ~CSimMsg()
    {
        if (m_Flags & 0x80) {
            m_bStatic = true;
            GetDefaultMessenger()->CancelMessage(this);
        }
    }
    static void operator delete(void *p) { EngFree(p); }
};

// A message carrying a registered ID and the object that handles it on receipt.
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
    virtual unsigned short GetObjectType() { return 0; }   // slot 1 (0x10001010) in 1.4b, not pure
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
    virtual void OnUnRegister() {}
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
    bool m_bDetach;                 // +0x38
    sObjDestroyMsg(bool) { m_Flags |= 0x100; m_bNeedsStart = false; m_bDetach = false; }
};

// The position messages hold SimData's CEarthCoords (x / z doubles in metres, wrapped to the world, y a
// float; class ids 0x20000000 / 0x10000000: CEarthCoords / CTypeID, vftables 0x100336ec / 0x10033700; their
// inline members are emitted with the Airplane object, 0x10004380-0x10004400).

class sObjPosMsg : public CSimTargetMsg
{
    SIMMSG_COMMON(sObjPosMsg, 0x96D, 5)
    CEarthCoords m_Pos;             // +0x40
    float m_vAngles[3];             // +0x60
    float m_vMomentum[3];           // +0x6C
    float m_vAngMomentum[3];        // +0x78
    sObjPosMsg(bool);   // 0x10025830
};

class sHydroStatMsg : public CSimTargetMsg
{
    SIMMSG_COMMON(sHydroStatMsg, 0x96E, 5)
    float m_fMass;                  // +0x40  kg
    sHydroStatMsg(bool) { m_fMass = 1.0f; }
};

class sShipCmdMsg : public CSimTargetMsg
{
    SIMMSG_COMMON(sShipCmdMsg, 0x96F, 5)
    float m_fOrder;                 // +0x40  the rudder order (SAirWing::m_fAngle)
    bool m_nShafts;                 // +0x44  the number of shafts (unit_Ship::m_nRecs)
    bool m_nDeclutch;               // +0x45  the shafts' declutch bits
    int  m_Data[8];                 // +0x48
    sShipCmdMsg(bool) { m_fOrder = 0; m_nDeclutch = false; m_nShafts = false; memset(m_Data, 0, sizeof(m_Data)); }
};

class sAirplaneCmdMsg : public CSimTargetMsg
{
    SIMMSG_COMMON(sAirplaneCmdMsg, 0x970, 5)
    float m_fOrderSpeed, m_fMinHeight;  // +0x40  (unit_Airplane's)
    CEarthCoords m_Pos;             // +0x48
    float m_vTarget[3];             // +0x68  the target point
    sAirplaneCmdMsg(bool) { m_fOrderSpeed = m_fMinHeight = 0; m_vTarget[0] = m_vTarget[1] = m_vTarget[2] = 0; }   // 0x10025a70
};

class sSubDepthMsg : public CSimTargetMsg
{
    SIMMSG_COMMON(sSubDepthMsg, 0x971, 5)
    float m_fDepth;                 // +0x40  the ordered depth (unit_Submarine::m_fOrderedDepth)
    float m_fLevel[2];              // +0x44  the main ballast's and the dive tank's levels (m_MainBallast, m_DiveTank)
    float m_fOrder[2];              // +0x4C  their ordered levels
    bool  m_bBlowing[2];            // +0x54  their blowing flags
    sSubDepthMsg(bool) { m_fDepth = 0; m_fLevel[0] = m_fLevel[1] = 0; m_fOrder[0] = m_fOrder[1] = 0; m_bBlowing[1] = false; m_bBlowing[0] = false; }
};

class sTurretAnglesMsg : public CSimTargetMsg
{
    SIMMSG_COMMON(sTurretAnglesMsg, 0x972, 5)
    float m_fYaw, m_fPitch;         // +0x40
    sTurretAnglesMsg(bool) { m_fYaw = m_fPitch = 0; }
};

class sCannonFireMsg : public CSimTargetMsg
{
    SIMMSG_COMMON(sCannonFireMsg, 0x973, 5)
    bool  m_nAmmoType, m_nBarrelMask; // +0x40  the ammo type (wpn_Cannon::Shoot), the mask of the barrels that fired
    float m_fSpeed;                 // +0x44  the shell speed
    char  m_Data[0xA8 - 0x48];      // +0x48
    sCannonFireMsg(bool) { m_nAmmoType = false; m_fSpeed = 10000.0f; m_nBarrelMask = false; memset(m_Data, 0, sizeof(m_Data)); }
};

class sSearchlightFireMsg : public CSimMsg
{
    SIMMSG_COMMON(sSearchlightFireMsg, 0x974, 5)
    bool m_bOn;                     // +0x38
    sSearchlightFireMsg(bool) { m_Flags |= 0x100; m_bOn = false; }
};

class sDCRackFireMsg : public CSimMsg
{
    SIMMSG_COMMON(sDCRackFireMsg, 0x975, 5)
    bool m_nRec;                    // +0x38  the rack (wpn_DCRack::Drop's rec)
    int  m_nDepth;                  // +0x3C  the depth setting (a float)
    sDCRackFireMsg(bool) { m_Flags |= 0x100; m_nRec = false; m_nDepth = 0; }
};

class sKGunFireMsg : public CSimMsg
{
    SIMMSG_COMMON(sKGunFireMsg, 0x976, 5)
    bool  m_nRec;                   // +0x38  the launcher record
    int   m_nDetonateDepth;         // +0x3C  the detonation depth (a float)
    float m_vVel[3];                // +0x40  the charge's velocity
    sKGunFireMsg(bool);   // 0x10025d10
};

class sHedgehogFireMsg : public CSimMsg
{
    SIMMSG_COMMON(sHedgehogFireMsg, 0x977, 5)
    sHedgehogFireMsg(bool) { m_Flags |= 0x100; }
};

class sOpenTubeMsg : public CSimMsg
{
    SIMMSG_COMMON(sOpenTubeMsg, 0x978, 5)
    bool m_nTube, m_bOpen;          // +0x38  the tube index (a byte), open
    sOpenTubeMsg(bool);   // 0x10025dd0
};

class sFireTubeMsg : public CSimMsg
{
    SIMMSG_COMMON(sFireTubeMsg, 0x979, 7)
    bool m_nTube, m_nTorpType;      // +0x38  the tube index (a byte), the torpedo's type
    int  m_nSpeedBits, m_nDepthBits, m_nGyroBits, m_nRunTimeBits; // +0x3C  (floats) the torpedo's set speed, depth, gyro angle and run time left (wpn_SubTorpedoSys's launch)
    sFireTubeMsg(bool);   // 0x10025e50
};

class sEndFireTubeMsg : public CSimMsg
{
    SIMMSG_COMMON(sEndFireTubeMsg, 0x97A, 2)
    bool m_nTube;                   // +0x38  the tube index (a byte)
    sEndFireTubeMsg(bool);   // 0x10025f10
};

class sBoldFireMsg : public CSimMsg
{
    SIMMSG_COMMON(sBoldFireMsg, 0x97B, 7)
    sBoldFireMsg(bool) { m_Flags |= 0x100; }
};

class sBombFireMsg : public CSimMsg
{
    SIMMSG_COMMON(sBombFireMsg, 0x97C, 7)   // GetPhysicalDest 7 (0x10026430)
    CEarthCoords m_Pos;             // +0x38  the release position
    float m_vAngles[3];             // +0x58
    float m_vVel[3];                // +0x64
    sBombFireMsg(bool);   // 0x10025fc0
};

class sTorpedoPosMsg : public CSimTargetMsg
{
    SIMMSG_COMMON(sTorpedoPosMsg, 0x97D, 5)
    CEarthCoords m_Pos;             // +0x40
    float m_vPitchYaw[2];           // +0x60  the torpedo's pitch and yaw
    float m_fDistRun;               // +0x68  its distance run (amun_Torpedo::m_vRun[2])
    float m_vTurnGyro[2];           // +0x6C  its turn rate and gyro angle
    float m_vLocalVel[3];           // +0x74  its velocity in its own frame
    sTorpedoPosMsg(bool);   // 0x100260d0
};

class sTorpedoExplMsg : public CSimMsg
{
    SIMMSG_COMMON(sTorpedoExplMsg, 0x97F, 5)
    CEarthCoords m_Pos;             // +0x38  where it exploded
    sTorpedoExplMsg(bool);   // 0x10026200
};

class sExtensiblePosMsg : public CSimTargetMsg
{
    SIMMSG_COMMON(sExtensiblePosMsg, 0x980, 5)
    int m_nTarget;                  // +0x40  the target height (a float: obj_Extensible::SetTarget)
    sExtensiblePosMsg(bool) { m_nTarget = 0; }
};

class sContactMsg : public CSimMsg
{
    SIMMSG_COMMON(sContactMsg, 0x981, 5)
    SSimID m_Unit;                  // +0x38  the contact's net ID
    int    m_nNotify;               // +0x3C  the target point's m_pNotify (link slot / flags word)
    float  m_fUnseenTime, m_fRange; // +0x40  the target point's m_fUnseenTime and m_fRange
    int    m_anRateBits[4];         // +0x48  the target point's detection rates (m_afRate, as ints)
    sContactMsg(bool);   // 0x10026340
};

#endif // SH3SIM_SIMMESSAGES_H
