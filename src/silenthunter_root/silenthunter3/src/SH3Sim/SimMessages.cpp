// SimMessages.cpp - the network messages of SH3Sim.act and their object creators (our file
// name; no __FILE__).  Code 0x10025770-0x10027170: per message class its GetName, Serialize,
// GetType/CreateObject, then the creators' destructors.  The stream helpers at 0x100243f0-
// 0x10024580 lie before this TU (SimNetEx.cpp, the code-only object before it) and 0x100270b0
// after the creators.  The CSimObjMsg destructor
// (0x10002c70), its ??_G (0x10002cd0), GetID (0x10001000) and GetPhysicalDest 2 (0x10001060)
// are in Sim.cpp.  re/archive/docs/sh3sim.md.
#include <string.h>
#include "SimMessages.h"
#include "Sim.h"           // CSimNetCtl (CSimTargetMsg's addressee)
#include "../Stability/Stability.h"
STAB_SWITCH(FixShipCmdShafts, 1)   // TD-10

// (The stream helpers 0x100243f0-0x10024580 are in SimNetEx.cpp, the object before this one.)
//
// Each Serialize writes (or reads back) the message's payload in the big-endian format of
// Sim/SimSer.h; most begin with the 16-bit id of the destination object (m_To.id) and, for the
// periodic state messages, the post time (m_TimePosted, used to drop out-of-order updates and to
// simulate the state forward on receipt).  The roles of the messages: SimMessages.h.

// Every object message registers itself with MessageNet's ID manager, which gives it the
// network-wide (id, machine) pair the other machines address it by.

// ---------------------------------------------------------------- the messages
// FUNCTION: SH3SIM 0x10025770
CSimObjMsg::CSimObjMsg() : m_ID()
{
    m_Flags |= 4;
    m_bStatic = true;
    SIDNet id = GetDefaultIDManager()->RegisterObject(this);
    m_ID.id = id.id;
    m_ID.machine = id.machine;
}

// FUNCTION: SH3SIM 0x100257f0
void sObjDestroyMsg::Serialize(CMsgStream *s)
{
    SimSerShort(s, &m_To.id);
    SimSerByte(s, (unsigned char *)&m_bDetach);
}

// FUNCTION: SH3SIM 0x10025830
sObjPosMsg::sObjPosMsg(bool)
{
    m_vAngles[0] = m_vAngles[1] = m_vAngles[2] = 0;
    m_vMomentum[0] = m_vMomentum[1] = m_vMomentum[2] = 0;
    m_vAngMomentum[0] = m_vAngMomentum[1] = m_vAngMomentum[2] = 0;
}

// The body is 1.4b's call sequence (time, z, x, y, the three vectors; checked against the disassembly).
// FUNCTION: SH3SIM 0x10025890
void sObjPosMsg::Serialize(CMsgStream *s)
{
    SimSerInt(s, &m_TimePosted);
    SimSerDouble(s, &m_Pos.m_dZ);
    SimSerDouble(s, &m_Pos.m_dX);
    SimSerInt(s, &m_Pos.m_fY);
    if (s->writing)
        SimWriteFloats(s, m_vAngles, 3);
    else
        SimReadFloats(s, m_vAngles, 3);
    if (s->writing)
        SimWriteFloats(s, m_vMomentum, 3);
    else
        SimReadFloats(s, m_vMomentum, 3);
    if (s->writing)
        SimWriteFloats(s, m_vAngMomentum, 3);
    else
        SimReadFloats(s, m_vAngMomentum, 3);
}

// FUNCTION: SH3SIM 0x100264a0
bool CSimTargetMsg::OnReceive(IMessenger *messenger)
{
    if (m_pTarget)
        ((CSimObjMsg *)(CSimNetCtl *)m_pTarget)->HandleMessage(this);   // the net controller's IBaseObject (+0x40)
    return true;
}

// FUNCTION: SH3SIM 0x10025940
void sHydroStatMsg::Serialize(CMsgStream *s)
{
    SimSerShort(s, &m_To.id);
    SimSerInt(s, &m_TimePosted);
    SimSerInt(s, &m_fMass);
}

// The Serialize bodies of sShipCmdMsg, sAirplaneCmdMsg, sSubDepthMsg, sCannonFireMsg, sBombFireMsg, sTorpedoPosMsg,
// sTorpedoExplMsg and sContactMsg (IMessage slot 2 of each class) are 1.4b's wire format, written from the disassembly.
// The rudder / speed order: the time, the order, the active count (signed byte +0x44), its flag byte
// +0x45, then that many dwords of m_Data.
// TD-10 (B, FixShipCmdShafts): the shaft count (+0x44) is not on the wire (1.4b 0x10025980: the time, the order, the
// declutch byte, then [+0x44] dwords; the count byte itself is read at 0x100259a8 / 0x10025a44 and never written),
// so a receiver reads as many shaft values as ITS OWN message object holds: a received message whose count is 0
// (or smaller than the sender's) never gets the sender's shaft rates.  With the switch the reader takes the count
// from the message's length: CMessenger::Update sets the stream's first member (CNetStream::m_length) to the length
// of the message being read, its 2-byte header word and the 2-byte object id included (CSimObjMsg sets flag 4: the
// id without the machine byte), so the shaft dwords are what is left of it after the 9 bytes.  A length that does
// not give 0..8 whole dwords after them (no framing: m_length 0; another header form; a damaged message) keeps
// 1.4b's count, capped at the 8 values m_Data holds.  The writer is unchanged: a 1.4b sender writes the same bytes.
static int StabShipCmdShafts(CMsgStream *s, int own)
{
    unsigned int length = (unsigned int)(size_t)s->_vtbl_or_unk;
    if (own > 8)
        own = 8;
    if (s->error || length < 4 + 9 || s->pos < 4 + 9)
        return own;
    unsigned int end = s->pos - 9 - 4 + length;
    if (end < s->pos || end > s->size || (end - s->pos) % 4 != 0 || (end - s->pos) / 4 > 8)
        return own;
    return (int)((end - s->pos) / 4);
}

// FUNCTION: SH3SIM 0x10025980
void sShipCmdMsg::Serialize(CMsgStream *s)
{
    SimSerInt(s, &m_TimePosted);
    SimSerInt(s, &m_fOrder);
    SimSerByte(s, (unsigned char *)&m_nDeclutch);
    bool stabLen = STAB_FIX(FixShipCmdShafts) && !s->writing;   // TD-10: the reader's count from the message length
    int stabN = stabLen ? StabShipCmdShafts(s, *(signed char *)&m_nShafts) : 0;
    for (int i = 0; i < (stabLen ? stabN : *(signed char *)&m_nShafts); i++) {
        if (s->writing) {
            unsigned int x = (unsigned int)m_Data[i];
            if (s->error)
                continue;
            if (s->pos + 4 > s->size) {
                s->error = true;
                continue;
            }
            unsigned char *p = s->buffer + s->pos;
            p[0] = (unsigned char)(x >> 24);
            p[1] = (unsigned char)(x >> 16);
            p[2] = (unsigned char)(x >> 8);
            p[3] = (unsigned char)x;
            s->pos += 4;
        } else {
            if (s->error)
                continue;
            if (s->pos + 4 > s->size) {
                s->error = true;
                continue;
            }
            unsigned int x;
            memcpy(&x, s->buffer + s->pos, sizeof(x));
            unsigned char *p = (unsigned char *)&m_Data[i];
            p[0] = (unsigned char)(x >> 24);
            p[1] = (unsigned char)(x >> 16);
            p[2] = (unsigned char)(x >> 8);
            p[3] = (unsigned char)x;
            s->pos += 4;
        }
    }
}

// The autopilot order: the time, two dwords, the target position (z, x, y).
// FUNCTION: SH3SIM 0x10025af0
void sAirplaneCmdMsg::Serialize(CMsgStream *s)
{
    SimSerInt(s, &m_TimePosted);
    SimSerInt(s, &m_fOrderSpeed);
    SimSerInt(s, &m_fMinHeight);
    SimSerDouble(s, &m_Pos.m_dZ);
    SimSerDouble(s, &m_Pos.m_dX);
    SimSerInt(s, &m_Pos.m_fY);
}

// FUNCTION: SH3SIM 0x10025b50
void sSubDepthMsg::Serialize(CMsgStream *s)
{
    SimSerInt(s, &m_TimePosted);
    SimSerInt(s, &m_fDepth);
    SimSerInt(s, &m_fLevel[0]);
    SimSerInt(s, &m_fLevel[1]);
    SimSerInt(s, &m_fOrder[0]);
    SimSerInt(s, &m_fOrder[1]);
    SimSerByte(s, (unsigned char *)&m_bBlowing[0]);
    SimSerByte(s, (unsigned char *)&m_bBlowing[1]);
}

// FUNCTION: SH3SIM 0x10025bc0
void sTurretAnglesMsg::Serialize(CMsgStream *s)
{
    SimSerInt(s, &m_TimePosted);
    SimSerInt(s, &m_fYaw);
    SimSerInt(s, &m_fPitch);
}

// The shots: the time, a flag, a dword, the bit mask of the shots (signed byte +0x41) and per set bit
// (low first, up to 8, stopping when no bit is left) a vector of 3 floats from +0x48; the writer
// clears the mask afterwards.
// FUNCTION: SH3SIM 0x10025c00
void sCannonFireMsg::Serialize(CMsgStream *s)
{
    SimSerInt(s, &m_TimePosted);
    SimSerByte(s, (unsigned char *)&m_nAmmoType);
    SimSerInt(s, &m_fSpeed);
    SimSerByte(s, (unsigned char *)&m_nBarrelMask);
    int mask = *(signed char *)&m_nBarrelMask;
    float *v = (float *)m_Data;
    for (int k = 0; k < 8; k++) {
        if (!mask)
            break;
        if (mask & 1) {
            if (s->writing)
                SimWriteFloats(s, v, 3);
            else
                SimReadFloats(s, v, 3);
        }
        mask >>= 1;
        v += 3;
    }
    if (s->writing)
        m_nBarrelMask = false;
}

void sSearchlightFireMsg::Serialize(CMsgStream *s)
{
    SimSerShort(s, &m_To.id);
    SimSerByte(s, (unsigned char *)&m_bOn);
}

// FUNCTION: SH3SIM 0x10025cd0
void sDCRackFireMsg::Serialize(CMsgStream *s)
{
    SimSerShort(s, &m_To.id);
    SimSerByte(s, (unsigned char *)&m_nRec);
    SimSerInt(s, &m_nDepth);
}

// FUNCTION: SH3SIM 0x10025d10
sKGunFireMsg::sKGunFireMsg(bool)
{
    m_Flags |= 0x100;
    m_nRec = false;
    m_nDetonateDepth = 0;
    m_vVel[0] = m_vVel[1] = m_vVel[2] = 0;
}

// FUNCTION: SH3SIM 0x10025d50
void sKGunFireMsg::Serialize(CMsgStream *s)
{
    SimSerShort(s, &m_To.id);
    SimSerInt(s, &m_TimePosted);
    SimSerByte(s, (unsigned char *)&m_nRec);
    SimSerInt(s, &m_nDetonateDepth);
    if (s->writing)
        SimWriteFloats(s, m_vVel, 3);
    else
        SimReadFloats(s, m_vVel, 3);
}

// FUNCTION: SH3SIM 0x10025dd0
sOpenTubeMsg::sOpenTubeMsg(bool)
{
    m_Flags |= 0x100;
    m_nTube = false;
    m_bOpen = false;
}

// FUNCTION: SH3SIM 0x10025e50
sFireTubeMsg::sFireTubeMsg(bool)
{
    m_Flags |= 0x100;
    m_nTorpType = false;
    m_nTube = false;
    m_nSpeedBits = m_nDepthBits = m_nGyroBits = m_nRunTimeBits = 0;
}

// FUNCTION: SH3SIM 0x10025f10
sEndFireTubeMsg::sEndFireTubeMsg(bool)
{
    m_nTube = false;
}

// FUNCTION: SH3SIM 0x10025fa0
void sHedgehogFireMsg::Serialize(CMsgStream *s)
{
    SimSerShort(s, &m_To.id);
}

// FUNCTION: SH3SIM 0x10025e10
void sOpenTubeMsg::Serialize(CMsgStream *s)
{
    SimSerShort(s, &m_To.id);
    SimSerByte(s, (unsigned char *)&m_nTube);
    SimSerByte(s, (unsigned char *)&m_bOpen);
}

// FUNCTION: SH3SIM 0x10025ea0
void sFireTubeMsg::Serialize(CMsgStream *s)
{
    SimSerShort(s, &m_To.id);
    SimSerInt(s, &m_TimePosted);
    SimSerByte(s, (unsigned char *)&m_nTube);
    SimSerByte(s, (unsigned char *)&m_nTorpType);
    SimSerInt(s, &m_nSpeedBits);
    SimSerInt(s, &m_nDepthBits);
    SimSerInt(s, &m_nGyroBits);
    SimSerInt(s, &m_nRunTimeBits);
}

void sEndFireTubeMsg::Serialize(CMsgStream *s)
{
    SimSerShort(s, &m_To.id);
    SimSerByte(s, (unsigned char *)&m_nTube);
}

void sBoldFireMsg::Serialize(CMsgStream *s) { SimSerShort(s, &m_To.id); }
// FUNCTION: SH3SIM 0x10026030
void sBombFireMsg::Serialize(CMsgStream *s)
{
    SimSerShort(s, &m_To.id);
    SimSerInt(s, &m_TimePosted);
    SimSerDouble(s, &m_Pos.m_dZ);
    SimSerDouble(s, &m_Pos.m_dX);
    SimSerInt(s, &m_Pos.m_fY);
    if (s->writing)
        SimWriteFloats(s, m_vAngles, 3);
    else
        SimReadFloats(s, m_vAngles, 3);
    if (s->writing)
        SimWriteFloats(s, m_vVel, 3);
    else
        SimReadFloats(s, m_vVel, 3);
}

// FUNCTION: SH3SIM 0x10025fc0
sBombFireMsg::sBombFireMsg(bool)
{
    m_Flags |= 0x100;
    m_vAngles[0] = m_vAngles[1] = m_vAngles[2] = 0;
    m_vVel[0] = m_vVel[1] = m_vVel[2] = 0;
}

// FUNCTION: SH3SIM 0x10026160
void sTorpedoPosMsg::Serialize(CMsgStream *s)
{
    SimSerInt(s, &m_TimePosted);
    SimSerDouble(s, &m_Pos.m_dZ);
    SimSerDouble(s, &m_Pos.m_dX);
    SimSerInt(s, &m_Pos.m_fY);
    SimSerInt(s, &m_vPitchYaw[0]);
    SimSerInt(s, &m_vPitchYaw[1]);
    SimSerInt(s, &m_fDistRun);
    SimSerInt(s, &m_vTurnGyro[0]);
    SimSerInt(s, &m_vTurnGyro[1]);
    if (s->writing)
        SimWriteFloats(s, m_vLocalVel, 3);
    else
        SimReadFloats(s, m_vLocalVel, 3);
}

// FUNCTION: SH3SIM 0x100260d0
sTorpedoPosMsg::sTorpedoPosMsg(bool)
{
    m_bNeedsStart = false;
    m_vPitchYaw[0] = m_vPitchYaw[1] = 0;
    m_fDistRun = 0;
    m_vTurnGyro[0] = m_vTurnGyro[1] = 0;
    m_vLocalVel[0] = m_vLocalVel[1] = m_vLocalVel[2] = 0;
}

// FUNCTION: SH3SIM 0x100262b0
void sTorpedoExplMsg::Serialize(CMsgStream *s)
{
    SimSerShort(s, &m_To.id);
    SimSerDouble(s, &m_Pos.m_dZ);
    SimSerDouble(s, &m_Pos.m_dX);
    SimSerInt(s, &m_Pos.m_fY);
}

// FUNCTION: SH3SIM 0x10026200
sTorpedoExplMsg::sTorpedoExplMsg(bool)
{
    m_Flags |= 0x100;
}

// FUNCTION: SH3SIM 0x10026300
void sExtensiblePosMsg::Serialize(CMsgStream *s)
{
    SimSerInt(s, &m_TimePosted);
    SimSerInt(s, &m_nTarget);
}
// FUNCTION: SH3SIM 0x10026340
sContactMsg::sContactMsg(bool)
{
    m_nNotify = 0;
    m_fUnseenTime = 0;
    m_fRange = 0;
    memset(m_anRateBits, 0, sizeof(m_anRateBits));
}

// FUNCTION: SH3SIM 0x10026390
void sContactMsg::Serialize(CMsgStream *s)
{
    SimSerShort(s, &m_To.id);
    SimSerInt(s, &m_TimePosted);
    SimSerShort(s, &m_Unit.id);
    SimSerByte(s, &m_Unit.machine);
    SimSerInt(s, &m_nNotify);
    SimSerInt(s, &m_fUnseenTime);
    SimSerInt(s, &m_fRange);
    if (s->writing)
        SimWriteFloats(s, (float *)m_anRateBits, 4);
    else
        SimReadFloats(s, (float *)m_anRateBits, 4);
}

// FUNCTION: SH3SIM 0x100270b0
bool SimSerShort(CMsgStream *s, unsigned short *v)
{
    if (s->writing) {
        unsigned short x = *v;
        if (s->error) return false;
        if (s->pos + 2 > s->size) { s->error = true; return false; }
        unsigned char *p = s->buffer + s->pos;
        p[0] = (unsigned char)(x >> 8);
        p[1] = (unsigned char)x;
        s->pos += 2;
        return true;
    }
    if (s->error) return false;
    if (s->pos + 2 > s->size) { s->error = true; return false; }
    unsigned short x = *(unsigned short *)(s->buffer + s->pos);
    ((unsigned char *)v)[0] = (unsigned char)(x >> 8);
    ((unsigned char *)v)[1] = (unsigned char)x;
    s->pos += 2;
    return true;
}

// ---------------------------------------------------------------- the creators
TSimCreator<sObjDestroyMsg, 0x96C> sObjDestroyMsg::s_creator;
TSimCreator<sObjPosMsg, 0x96D> sObjPosMsg::s_creator;
TSimCreator<sHydroStatMsg, 0x96E> sHydroStatMsg::s_creator;
TSimCreator<sShipCmdMsg, 0x96F> sShipCmdMsg::s_creator;
TSimCreator<sAirplaneCmdMsg, 0x970> sAirplaneCmdMsg::s_creator;
TSimCreator<sSubDepthMsg, 0x971> sSubDepthMsg::s_creator;
TSimCreator<sTurretAnglesMsg, 0x972> sTurretAnglesMsg::s_creator;
TSimCreator<sCannonFireMsg, 0x973> sCannonFireMsg::s_creator;
TSimCreator<sSearchlightFireMsg, 0x974> sSearchlightFireMsg::s_creator;
TSimCreator<sDCRackFireMsg, 0x975> sDCRackFireMsg::s_creator;
TSimCreator<sKGunFireMsg, 0x976> sKGunFireMsg::s_creator;
TSimCreator<sHedgehogFireMsg, 0x977> sHedgehogFireMsg::s_creator;
TSimCreator<sOpenTubeMsg, 0x978> sOpenTubeMsg::s_creator;
TSimCreator<sFireTubeMsg, 0x979> sFireTubeMsg::s_creator;
TSimCreator<sEndFireTubeMsg, 0x97A> sEndFireTubeMsg::s_creator;
TSimCreator<sBoldFireMsg, 0x97B> sBoldFireMsg::s_creator;
TSimCreator<sBombFireMsg, 0x97C> sBombFireMsg::s_creator;
TSimCreator<sTorpedoPosMsg, 0x97D> sTorpedoPosMsg::s_creator;
TSimCreator<sTorpedoExplMsg, 0x97F> sTorpedoExplMsg::s_creator;
TSimCreator<sExtensiblePosMsg, 0x980> sExtensiblePosMsg::s_creator;
TSimCreator<sContactMsg, 0x981> sContactMsg::s_creator;

// Header members (SimMessages.h), bound by decorated-name or Class::Member hints.
// Identical bodies are ICF-folded in the original: one annotation per surviving address.
// FUNCTION: SH3SIM 0x10025f50 sObjDestroyMsg::`scalar deleting destructor'
// FUNCTION: SH3SIM 0x10026430 sObjDestroyMsg::GetPhysicalDest
// FUNCTION: SH3SIM 0x10026450 sDCRackFireMsg::GetPhysicalDest
// (0x10001000 GetID, 0x10001020 OnReceive and 0x10001060 GetPhysicalDest 2: Sim.cpp, the first object)
// (0x10002c70 ~CSimObjMsg: annotated in Sim.cpp, whose object emits it first)
// FUNCTION: SH3SIM 0x10002cd0 sHydroStatMsg::`scalar deleting destructor'
// FUNCTION: SH3SIM 0x10026810 ?OnUnRegister@?$TSimCreator@VsObjDestroyMsg@@
// Creators: GetType (= the message's GetObjectType), GetName, CreateObject, scalar deleting dtor.
// FUNCTION: SH3SIM 0x10026420 ?GetType@?$TSimCreator@VsObjDestroyMsg@@
// FUNCTION: SH3SIM 0x100257e0 ?GetName@?$TSimCreator@VsObjDestroyMsg@@
// FUNCTION: SH3SIM 0x10026500 ?CreateObject@?$TSimCreator@VsObjDestroyMsg@@
// FUNCTION: SH3SIM 0x10026b70 ??_G?$TSimCreator@VsObjDestroyMsg@@
// FUNCTION: SH3SIM 0x10026440 ?GetType@?$TSimCreator@VsObjPosMsg@@
// FUNCTION: SH3SIM 0x10025820 ?GetName@?$TSimCreator@VsObjPosMsg@@
// FUNCTION: SH3SIM 0x10026bb0 ??_G?$TSimCreator@VsObjPosMsg@@
// FUNCTION: SH3SIM 0x10026550 ?CreateObject@?$TSimCreator@VsObjPosMsg@@
// FUNCTION: SH3SIM 0x10026460 ?GetType@?$TSimCreator@VsHydroStatMsg@@
// FUNCTION: SH3SIM 0x10025930 ?GetName@?$TSimCreator@VsHydroStatMsg@@
// FUNCTION: SH3SIM 0x10026570 ?CreateObject@?$TSimCreator@VsHydroStatMsg@@
// FUNCTION: SH3SIM 0x10026bf0 ??_G?$TSimCreator@VsHydroStatMsg@@
// FUNCTION: SH3SIM 0x10026470 ?GetType@?$TSimCreator@VsShipCmdMsg@@
// FUNCTION: SH3SIM 0x10025970 ?GetName@?$TSimCreator@VsShipCmdMsg@@
// FUNCTION: SH3SIM 0x100265b0 ?CreateObject@?$TSimCreator@VsShipCmdMsg@@
// FUNCTION: SH3SIM 0x10026c30 ??_G?$TSimCreator@VsShipCmdMsg@@
// FUNCTION: SH3SIM 0x10026480 ?GetType@?$TSimCreator@VsAirplaneCmdMsg@@
// FUNCTION: SH3SIM 0x10025a60 ?GetName@?$TSimCreator@VsAirplaneCmdMsg@@
// FUNCTION: SH3SIM 0x10026c70 ??_G?$TSimCreator@VsAirplaneCmdMsg@@
// FUNCTION: SH3SIM 0x10026610 ?CreateObject@?$TSimCreator@VsAirplaneCmdMsg@@
// FUNCTION: SH3SIM 0x10025a70 ??0sAirplaneCmdMsg@@QAE@_N@Z
// FUNCTION: SH3SIM 0x10026490 ?GetType@?$TSimCreator@VsSubDepthMsg@@
// FUNCTION: SH3SIM 0x10025b40 ?GetName@?$TSimCreator@VsSubDepthMsg@@
// FUNCTION: SH3SIM 0x10026630 ?CreateObject@?$TSimCreator@VsSubDepthMsg@@
// FUNCTION: SH3SIM 0x10026cb0 ??_G?$TSimCreator@VsSubDepthMsg@@
// FUNCTION: SH3SIM 0x10026680 ?GetType@?$TSimCreator@VsTurretAnglesMsg@@
// FUNCTION: SH3SIM 0x10025bb0 ?GetName@?$TSimCreator@VsTurretAnglesMsg@@
// FUNCTION: SH3SIM 0x10026690 ?CreateObject@?$TSimCreator@VsTurretAnglesMsg@@
// FUNCTION: SH3SIM 0x10026cf0 ??_G?$TSimCreator@VsTurretAnglesMsg@@
// FUNCTION: SH3SIM 0x100264c0 ?GetType@?$TSimCreator@VsCannonFireMsg@@
// FUNCTION: SH3SIM 0x10025bf0 ?GetName@?$TSimCreator@VsCannonFireMsg@@
// FUNCTION: SH3SIM 0x100266e0 ?CreateObject@?$TSimCreator@VsCannonFireMsg@@
// FUNCTION: SH3SIM 0x10026d30 ??_G?$TSimCreator@VsCannonFireMsg@@
// FUNCTION: SH3SIM 0x10026740 ?GetType@?$TSimCreator@VsSearchlightFireMsg@@
// FUNCTION: SH3SIM 0x10025cb0 ?GetName@?$TSimCreator@VsSearchlightFireMsg@@
// FUNCTION: SH3SIM 0x10026750 ?CreateObject@?$TSimCreator@VsSearchlightFireMsg@@
// FUNCTION: SH3SIM 0x10026d70 ??_G?$TSimCreator@VsSearchlightFireMsg@@
// FUNCTION: SH3SIM 0x100267a0 ?GetType@?$TSimCreator@VsDCRackFireMsg@@
// FUNCTION: SH3SIM 0x10025cc0 ?GetName@?$TSimCreator@VsDCRackFireMsg@@
// FUNCTION: SH3SIM 0x100267b0 ?CreateObject@?$TSimCreator@VsDCRackFireMsg@@
// FUNCTION: SH3SIM 0x10026db0 ??_G?$TSimCreator@VsDCRackFireMsg@@
// FUNCTION: SH3SIM 0x10026820 ?GetType@?$TSimCreator@VsKGunFireMsg@@
// FUNCTION: SH3SIM 0x10025d00 ?GetName@?$TSimCreator@VsKGunFireMsg@@
// FUNCTION: SH3SIM 0x10026830 ?CreateObject@?$TSimCreator@VsKGunFireMsg@@
// FUNCTION: SH3SIM 0x10026df0 ??_G?$TSimCreator@VsKGunFireMsg@@
// FUNCTION: SH3SIM 0x10026890 ?GetType@?$TSimCreator@VsHedgehogFireMsg@@
// FUNCTION: SH3SIM 0x10025db0 ?GetName@?$TSimCreator@VsHedgehogFireMsg@@
// FUNCTION: SH3SIM 0x100268a0 ?CreateObject@?$TSimCreator@VsHedgehogFireMsg@@
// FUNCTION: SH3SIM 0x10026e30 ??_G?$TSimCreator@VsHedgehogFireMsg@@
// FUNCTION: SH3SIM 0x100268f0 ?GetType@?$TSimCreator@VsOpenTubeMsg@@
// FUNCTION: SH3SIM 0x10025dc0 ?GetName@?$TSimCreator@VsOpenTubeMsg@@
// FUNCTION: SH3SIM 0x10026900 ?CreateObject@?$TSimCreator@VsOpenTubeMsg@@
// FUNCTION: SH3SIM 0x10026e70 ??_G?$TSimCreator@VsOpenTubeMsg@@
// FUNCTION: SH3SIM 0x10026960 ?GetType@?$TSimCreator@VsFireTubeMsg@@
// FUNCTION: SH3SIM 0x10025e40 ?GetName@?$TSimCreator@VsFireTubeMsg@@
// FUNCTION: SH3SIM 0x10026970 ?CreateObject@?$TSimCreator@VsFireTubeMsg@@
// FUNCTION: SH3SIM 0x10026eb0 ??_G?$TSimCreator@VsFireTubeMsg@@
// FUNCTION: SH3SIM 0x100269d0 ?GetType@?$TSimCreator@VsEndFireTubeMsg@@
// FUNCTION: SH3SIM 0x10025f00 ?GetName@?$TSimCreator@VsEndFireTubeMsg@@
// FUNCTION: SH3SIM 0x100269e0 ?CreateObject@?$TSimCreator@VsEndFireTubeMsg@@
// FUNCTION: SH3SIM 0x10026ef0 ??_G?$TSimCreator@VsEndFireTubeMsg@@
// FUNCTION: SH3SIM 0x10026a30 ?GetType@?$TSimCreator@VsBoldFireMsg@@
// FUNCTION: SH3SIM 0x10025f40 ?GetName@?$TSimCreator@VsBoldFireMsg@@
// FUNCTION: SH3SIM 0x10026a40 ?CreateObject@?$TSimCreator@VsBoldFireMsg@@
// FUNCTION: SH3SIM 0x10026f30 ??_G?$TSimCreator@VsBoldFireMsg@@
// FUNCTION: SH3SIM 0x10026a90 ?GetType@?$TSimCreator@VsBombFireMsg@@
// FUNCTION: SH3SIM 0x10025fb0 ?GetName@?$TSimCreator@VsBombFireMsg@@
// FUNCTION: SH3SIM 0x10026f70 ??_G?$TSimCreator@VsBombFireMsg@@
// FUNCTION: SH3SIM 0x10026aa0 ?CreateObject@?$TSimCreator@VsBombFireMsg@@
// FUNCTION: SH3SIM 0x10026ac0 ?GetType@?$TSimCreator@VsTorpedoPosMsg@@
// FUNCTION: SH3SIM 0x100260c0 ?GetName@?$TSimCreator@VsTorpedoPosMsg@@
// FUNCTION: SH3SIM 0x10026fb0 ??_G?$TSimCreator@VsTorpedoPosMsg@@
// FUNCTION: SH3SIM 0x10026ad0 ?CreateObject@?$TSimCreator@VsTorpedoPosMsg@@
// FUNCTION: SH3SIM 0x100264d0 ?GetType@?$TSimCreator@VsTorpedoExplMsg@@
// FUNCTION: SH3SIM 0x100261f0 ?GetName@?$TSimCreator@VsTorpedoExplMsg@@
// FUNCTION: SH3SIM 0x10026ff0 ??_G?$TSimCreator@VsTorpedoExplMsg@@
// FUNCTION: SH3SIM 0x10026af0 ?CreateObject@?$TSimCreator@VsTorpedoExplMsg@@
// FUNCTION: SH3SIM 0x100264e0 ?GetType@?$TSimCreator@VsExtensiblePosMsg@@
// FUNCTION: SH3SIM 0x100262f0 ?GetName@?$TSimCreator@VsExtensiblePosMsg@@
// FUNCTION: SH3SIM 0x10026b10 ?CreateObject@?$TSimCreator@VsExtensiblePosMsg@@
// FUNCTION: SH3SIM 0x10027030 ??_G?$TSimCreator@VsExtensiblePosMsg@@
// FUNCTION: SH3SIM 0x100264f0 ?GetType@?$TSimCreator@VsContactMsg@@
// FUNCTION: SH3SIM 0x10026330 ?GetName@?$TSimCreator@VsContactMsg@@
// FUNCTION: SH3SIM 0x10027070 ??_G?$TSimCreator@VsContactMsg@@
// FUNCTION: SH3SIM 0x10026130 ??_EsObjPosMsg@@
//   sObjPosMsg vector deleting destructor
// Compiler-generated members of the messages:
// FUNCTION: SH3SIM 0x10026250 ??_EsBombFireMsg@@UAEPAXI@Z
//   the deleting destructor of sBombFireMsg / sTorpedoExplMsg (ICF; CEarthCoords at +0x38)
// FUNCTION: SH3SIM 0x10026b50 ?CreateObject@?$TSimCreator@VsContactMsg@@
//   two creators fold into it (ICF)
// FUNCTION: SH3SIM 0x10027120 ??_EsObjPosMsg@@W3AEPAXI@Z
// FUNCTION: SH3SIM 0x10027140 ??_EsContactMsg@@W3AEPAXI@Z
// FUNCTION: SH3SIM 0x10027150 ??_EsExtensiblePosMsg@@W3AEPAXI@Z
// FUNCTION: SH3SIM 0x10027160 ??_EsBombFireMsg@@W3AEPAXI@Z
//   the IMessage adjustor thunks (sub ecx, 4; jmp ??_E); 0x10027130 (sAirplaneCmdMsg's) is emitted in Airplane.obj
// FUNCTION: SH3SIM 0x100326c0
//   dynamic initializer ($E14, TSimCreator registration)
// FUNCTION: SH3SIM 0x100326f0
//   dynamic initializer ($E17, TSimCreator registration)
// FUNCTION: SH3SIM 0x10032720
//   dynamic initializer ($E20, TSimCreator registration)
// FUNCTION: SH3SIM 0x10032750
//   dynamic initializer ($E23, TSimCreator registration)
// FUNCTION: SH3SIM 0x10032780
//   dynamic initializer ($E26, TSimCreator registration)
// FUNCTION: SH3SIM 0x100327b0
//   dynamic initializer ($E29, TSimCreator registration)
// FUNCTION: SH3SIM 0x100327e0
//   dynamic initializer ($E32, TSimCreator registration)
// FUNCTION: SH3SIM 0x10032810
//   dynamic initializer ($E35, TSimCreator registration)
// FUNCTION: SH3SIM 0x10032840
//   dynamic initializer ($E38, TSimCreator registration)
// FUNCTION: SH3SIM 0x10032870
//   dynamic initializer ($E41, TSimCreator registration)
// FUNCTION: SH3SIM 0x100328a0
//   dynamic initializer ($E44, TSimCreator registration)
// FUNCTION: SH3SIM 0x100328d0
//   dynamic initializer ($E47, TSimCreator registration)
// FUNCTION: SH3SIM 0x10032900
//   dynamic initializer ($E50, TSimCreator registration)
// FUNCTION: SH3SIM 0x10032930
//   dynamic initializer ($E53, TSimCreator registration)
// FUNCTION: SH3SIM 0x10032960
//   dynamic initializer ($E56, TSimCreator registration)
// FUNCTION: SH3SIM 0x10032990
//   dynamic initializer ($E59, TSimCreator registration)
// FUNCTION: SH3SIM 0x100329c0
//   dynamic initializer ($E62, TSimCreator registration)
