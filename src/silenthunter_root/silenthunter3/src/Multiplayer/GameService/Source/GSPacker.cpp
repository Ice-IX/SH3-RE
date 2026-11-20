// GSPacker.cpp - the game-service library's system message packers (Multiplayer.act, 0x1003f0d0-0x10040490,
// after GSMessage.cpp).  No __FILE__: the file name and every name are FITTED (the Pack/Unpack names follow
// the message names of GSNames.cpp).  Every message is written into a 0x100-byte buffer (the game result
// into a 0x800-byte one) through the bit stream at +0x908 and made into a CStaticMessage for the server
// (target 9); the unpackers check the type, the size and the target.  No /GS (docs/multiplayer.md).
#include <string.h>
#include "GameService.h"
#include "GSBitStream.h"
#include "GSMessage.h"

#include "GSPacker.h"

// FUNCTION: MULTIPLAYER 0x1003f0d0
CGSPacker::CGSPacker()
{
    m_nId = 0;
    memset(m_Buffer, 0, sizeof(m_Buffer));
}

// FUNCTION: MULTIPLAYER 0x1003f100
CGSPacker::~CGSPacker()
{
}

// FUNCTION: MULTIPLAYER 0x1003f120
bool CGSPacker::PackUdpConnect(CStaticMessage *msg)
{
    return msg->MakeMsg(m_nId, 0xed, 9, 0, m_Buffer, 0, false);
}

// FUNCTION: MULTIPLAYER 0x1003f150
// ??_GCGSPacker

// FUNCTION: MULTIPLAYER 0x1003f180
bool CGSPacker::PackRegister(CStaticMessage *msg, char *p2, char *p3, bool p4, char *p5)
{
    m_Stream.SetWriteBuffer(m_Buffer, sizeof(m_Buffer));
    m_Stream.WriteString(p2, 16);
    m_Stream.WriteBool(p4);
    m_Stream.WriteString(p3, 17);
    m_Stream.WriteString(p5, 33);
    return msg->MakeMsg(m_nId, 0xfa, 9, 0, m_Stream.GetBuffer(), m_Stream.GetSize(), true);
}

// FUNCTION: MULTIPLAYER 0x1003f210
bool CGSPacker::UnpackRegister(CStaticMessage *msg, char *p2, char *p3, bool *p4, char *p5)
{
    if (!msg->Is(0xfa, 67, 9))
        return false;
    m_Stream.SetReadBuffer(msg->m_Data, 67);
    m_Stream.ReadString(p2, 16);
    m_Stream.ReadBool(p4);
    m_Stream.ReadString(p3, 17);
    m_Stream.ReadString(p5, 33);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003f280
bool CGSPacker::PackRegister2(CStaticMessage *msg, unsigned short p2, char *p3, char *p4, unsigned int p5, unsigned int p6, bool p7, bool p8)
{
    m_Stream.SetWriteBuffer(m_Buffer, sizeof(m_Buffer));
    m_Stream.WriteShort(p2);
    m_Stream.WriteInt(p5);
    m_Stream.WriteInt(p6);
    m_Stream.WriteString(p3, 16);
    m_Stream.WriteString(p4, 33);
    m_Stream.WriteBool(p7);
    m_Stream.WriteBool(p8);
    return msg->MakeMsg(m_nId, 0xfa, 9, 0, m_Stream.GetBuffer(), m_Stream.GetSize(), true);
}

// FUNCTION: MULTIPLAYER 0x1003f330
bool CGSPacker::UnpackRegister2(CStaticMessage *msg, unsigned short *p2, char *p3, char *p4, unsigned int *p5, unsigned int *p6, bool *p7, bool *p8)
{
    if (!msg->Is(0xfa, 61, 9))
        return false;
    m_Stream.SetReadBuffer(msg->m_Data, 61);
    m_Stream.ReadShort(p2);
    m_Stream.ReadInt(p5);
    m_Stream.ReadInt(p6);
    m_Stream.ReadString(p3, 16);
    m_Stream.ReadString(p4, 33);
    m_Stream.ReadBool(p7);
    m_Stream.ReadBool(p8);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003f3c0
bool CGSPacker::UnpackUdpConnect(CStaticMessage *msg)
{
    if (!msg->Is(0xed, 0, 9))
        return false;
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003f3f0
bool CGSPacker::PackUdpAddress(CStaticMessage *msg, unsigned short p2, unsigned int p3, unsigned short p4, unsigned int p5, unsigned short p6)
{
    m_Stream.SetWriteBuffer(m_Buffer, sizeof(m_Buffer));
    m_Stream.WriteShort(p2);
    m_Stream.WriteInt(p3);
    m_Stream.WriteShort(p4);
    m_Stream.WriteInt(p5);
    m_Stream.WriteShort(p6);
    return msg->MakeMsg(m_nId, 0xd4, 9, 0, m_Stream.GetBuffer(), m_Stream.GetSize(), true);
}

// FUNCTION: MULTIPLAYER 0x1003f480
bool CGSPacker::UnpackUdpAddress(CStaticMessage *msg, unsigned short *p2, unsigned int *p3, unsigned short *p4, unsigned int *p5, unsigned short *p6)
{
    if (!msg->Is(0xd4, 14, 9))
        return false;
    m_Stream.SetReadBuffer(msg->m_Data, 14);
    m_Stream.ReadShort(p2);
    m_Stream.ReadInt(p3);
    m_Stream.ReadShort(p4);
    m_Stream.ReadInt(p5);
    m_Stream.ReadShort(p6);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003f500
bool CGSPacker::PackUdpCheck(CStaticMessage *msg, unsigned short p2, unsigned int p3, bool p4)
{
    m_Stream.SetWriteBuffer(m_Buffer, sizeof(m_Buffer));
    m_Stream.WriteShort(p2);
    m_Stream.WriteInt(p3);
    m_Stream.WriteBool(p4);
    return msg->MakeMsg(m_nId, 0xd3, 9, 0, m_Stream.GetBuffer(), m_Stream.GetSize(), false);
}

// FUNCTION: MULTIPLAYER 0x1003f570
bool CGSPacker::UnpackUdpCheck(CStaticMessage *msg, unsigned short *p2, unsigned int *p3, bool *p4)
{
    if (!msg->Is(0xd3, 7, 9))
        return false;
    m_Stream.SetReadBuffer(msg->m_Data, 7);
    m_Stream.ReadShort(p2);
    m_Stream.ReadInt(p3);
    m_Stream.ReadBool(p4);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003f5d0
bool CGSPacker::PackUdpReply(CStaticMessage *msg, unsigned short p2, unsigned int p3, bool p4)
{
    m_Stream.SetWriteBuffer(m_Buffer, sizeof(m_Buffer));
    m_Stream.WriteShort(p2);
    m_Stream.WriteInt(p3);
    m_Stream.WriteBool(p4);
    return msg->MakeMsg(m_nId, 0xd2, 9, 0, m_Stream.GetBuffer(), m_Stream.GetSize(), false);
}

// FUNCTION: MULTIPLAYER 0x1003f640
bool CGSPacker::UnpackUdpReply(CStaticMessage *msg, unsigned short *p2, unsigned int *p3, bool *p4)
{
    if (!msg->Is(0xd2, 7, 9))
        return false;
    m_Stream.SetReadBuffer(msg->m_Data, 7);
    m_Stream.ReadShort(p2);
    m_Stream.ReadInt(p3);
    m_Stream.ReadBool(p4);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003f6a0
bool CGSPacker::PackNewPlayer(CStaticMessage *msg, unsigned short p2, char *p3, bool p4)
{
    m_Stream.SetWriteBuffer(m_Buffer, sizeof(m_Buffer));
    m_Stream.WriteShort(p2);
    m_Stream.WriteString(p3, 16);
    m_Stream.WriteBool(p4);
    return msg->MakeMsg(m_nId, 0xf3, 9, 0, m_Stream.GetBuffer(), m_Stream.GetSize(), true);
}

// FUNCTION: MULTIPLAYER 0x1003f720
bool CGSPacker::UnpackNewPlayer(CStaticMessage *msg, unsigned short *p2, char *p3, bool *p4)
{
    if (!msg->Is(0xf3, 19, 9))
        return false;
    m_Stream.SetReadBuffer(msg->m_Data, 19);
    m_Stream.ReadShort(p2);
    m_Stream.ReadString(p3, 16);
    m_Stream.ReadBool(p4);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003f780
bool CGSPacker::PackNewMaster(CStaticMessage *msg, unsigned short p2)
{
    m_Stream.SetWriteBuffer(m_Buffer, sizeof(m_Buffer));
    m_Stream.WriteShort(p2);
    return msg->MakeMsg(m_nId, 0xf1, 9, 0, m_Stream.GetBuffer(), m_Stream.GetSize(), true);
}

// FUNCTION: MULTIPLAYER 0x1003f7e0
bool CGSPacker::UnpackNewMaster(CStaticMessage *msg, unsigned short *p2)
{
    if (!msg->Is(0xf1, 2, 9))
        return false;
    m_Stream.SetReadBuffer(msg->m_Data, 2);
    m_Stream.ReadShort(p2);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003f830
bool CGSPacker::PackPlayerLeft(CStaticMessage *msg, unsigned short p2)
{
    m_Stream.SetWriteBuffer(m_Buffer, sizeof(m_Buffer));
    m_Stream.WriteShort(p2);
    return msg->MakeMsg(m_nId, 0xf2, 9, 0, m_Stream.GetBuffer(), m_Stream.GetSize(), true);
}

// FUNCTION: MULTIPLAYER 0x1003f890
bool CGSPacker::UnpackPlayerLeft(CStaticMessage *msg, unsigned short *p2)
{
    if (!msg->Is(0xf2, 2, 9))
        return false;
    m_Stream.SetReadBuffer(msg->m_Data, 2);
    m_Stream.ReadShort(p2);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003f8e0
bool CGSPacker::PackDisconnect(CStaticMessage *msg, unsigned char p2)
{
    m_Stream.SetWriteBuffer(m_Buffer, sizeof(m_Buffer));
    m_Stream.WriteByte(p2);
    return msg->MakeMsg(m_nId, 0xdc, 9, 0, m_Stream.GetBuffer(), m_Stream.GetSize(), true);
}

// FUNCTION: MULTIPLAYER 0x1003f990
bool CGSPacker::PackServerTime(CStaticMessage *msg, unsigned int p2, unsigned short p3)
{
    m_Stream.SetWriteBuffer(m_Buffer, sizeof(m_Buffer));
    m_Stream.WriteShort(p3);
    m_Stream.WriteInt(p2);
    return msg->MakeMsg(m_nId, 0xf0, 9, 0, m_Stream.GetBuffer(), m_Stream.GetSize(), false);
}

// FUNCTION: MULTIPLAYER 0x1003fa00
bool CGSPacker::UnpackServerTime(CStaticMessage *msg, unsigned int *p2, unsigned short *p3)
{
    if (!msg->Is(0xf0, 6, 9))
        return false;
    m_Stream.SetReadBuffer(msg->m_Data, 6);
    m_Stream.ReadShort(p3);
    m_Stream.ReadInt(p2);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003fa50
bool CGSPacker::PackServerTime2(CStaticMessage *msg, unsigned int p2, unsigned int p3, unsigned short p4)
{
    m_Stream.SetWriteBuffer(m_Buffer, sizeof(m_Buffer));
    m_Stream.WriteShort(p4);
    m_Stream.WriteInt(p3);
    m_Stream.WriteInt(p2);
    return msg->MakeMsg(m_nId, 0xf0, 9, 0, m_Stream.GetBuffer(), m_Stream.GetSize(), false);
}

// FUNCTION: MULTIPLAYER 0x1003fac0
bool CGSPacker::UnpackServerTime2(CStaticMessage *msg, unsigned int *p2, unsigned int *p3, unsigned short *p4)
{
    if (!msg->Is(0xf0, 10, 9))
        return false;
    m_Stream.SetReadBuffer(msg->m_Data, 10);
    m_Stream.ReadShort(p4);
    m_Stream.ReadInt(p3);
    m_Stream.ReadInt(p2);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003fb20
bool CGSPacker::PackPlayerData(CStaticMessage *msg, void *p2, void *p3)
{
    m_Stream.SetWriteBuffer(m_Buffer, sizeof(m_Buffer));
    m_Stream.WriteBytes(p2, 16);
    m_Stream.WriteBytes(p3, 64);
    return msg->MakeMsg(m_nId, 0xd8, 9, 0, m_Buffer, m_Stream.GetSize(), true);
}

// FUNCTION: MULTIPLAYER 0x1003fb80
bool CGSPacker::UnpackPlayerData(CStaticMessage *msg, void *p2, void *p3)
{
    if (!msg->Is(0xd8, 80, 9))
        return false;
    m_Stream.SetReadBuffer(msg->m_Data, 80);
    m_Stream.ReadBytes(p2, 16);
    m_Stream.ReadBytes(p3, 64);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003fbe0
bool CGSPacker::UnpackPlayerData2(CStaticMessage *msg, unsigned short *p2, void *p3, void *p4)
{
    if (!msg->Is(0xd8, 82, 9))
        return false;
    m_Stream.SetReadBuffer(msg->m_Data, 82);
    m_Stream.ReadShort(p2);
    m_Stream.ReadBytes(p3, 16);
    m_Stream.ReadBytes(p4, 64);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003fc40
bool CGSPacker::PackKick(CStaticMessage *msg, unsigned short p2)
{
    m_Stream.SetWriteBuffer(m_Buffer, sizeof(m_Buffer));
    m_Stream.WriteShort(p2);
    return msg->MakeMsg(m_nId, 0xd9, 9, 0, m_Stream.GetBuffer(), m_Stream.GetSize(), true);
}

// FUNCTION: MULTIPLAYER 0x1003fca0
bool CGSPacker::UnpackKick(CStaticMessage *msg, unsigned short *p2)
{
    if (!msg->Is(0xd9, 2, 9))
        return false;
    m_Stream.SetReadBuffer(msg->m_Data, 2);
    m_Stream.ReadShort(p2);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003fcf0
bool CGSPacker::PackSessionInfo(CStaticMessage *msg, unsigned short p2, unsigned int p3, char *p4)
{
    m_Stream.SetWriteBuffer(m_Buffer, sizeof(m_Buffer));
    m_Stream.WriteShort(p2);
    m_Stream.WriteInt(p3);
    m_Stream.WriteString(p4, 128);
    return msg->MakeMsg(m_nId, 0xda, 9, 0, m_Stream.GetBuffer(), m_Stream.GetSize(), true);
}

// FUNCTION: MULTIPLAYER 0x1003fd70
bool CGSPacker::UnpackSessionInfo(CStaticMessage *msg, unsigned short *p2, unsigned int *p3, char *p4)
{
    if (!msg->Is(0xda, 134, 9))
        return false;
    m_Stream.SetReadBuffer(msg->m_Data, 134);
    m_Stream.ReadShort(p2);
    m_Stream.ReadInt(p3);
    m_Stream.ReadString(p4, 128);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003fde0
bool CGSPacker::PackLockSession(CStaticMessage *msg, bool p2)
{
    m_Stream.SetWriteBuffer(m_Buffer, sizeof(m_Buffer));
    m_Stream.WriteBool(p2);
    return msg->MakeMsg(m_nId, 0xdb, 9, 0, m_Stream.GetBuffer(), m_Stream.GetSize(), true);
}

// FUNCTION: MULTIPLAYER 0x1003fe40
bool CGSPacker::UnpackLockSession(CStaticMessage *msg, bool *p2)
{
    if (!msg->Is(0xdb, 1, 9))
        return false;
    m_Stream.SetReadBuffer(msg->m_Data, 1);
    m_Stream.ReadBool(p2);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003fe90
bool CGSPacker::PackServerPing(CStaticMessage *msg, unsigned int p2, unsigned int p3)
{
    m_Stream.SetWriteBuffer(m_Buffer, sizeof(m_Buffer));
    m_Stream.WriteInt(p2);
    m_Stream.WriteInt(p3);
    return msg->MakeMsg(m_nId, 0xdd, 9, 0, m_Stream.GetBuffer(), m_Stream.GetSize(), false);
}

// FUNCTION: MULTIPLAYER 0x1003ff00
bool CGSPacker::UnpackServerPing(CStaticMessage *msg, unsigned int *p2, unsigned int *p3)
{
    if (!msg->Is(0xdd, 8, 9))
        return false;
    m_Stream.SetReadBuffer(msg->m_Data, 8);
    m_Stream.ReadInt(p2);
    m_Stream.ReadInt(p3);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003ffd0
bool CGSPacker::PackEnableMaster(CStaticMessage *msg, bool p2, bool p3, unsigned short p4)
{
    m_Stream.SetWriteBuffer(m_Buffer, sizeof(m_Buffer));
    m_Stream.WriteBool(p2);
    m_Stream.WriteBool(p3);
    m_Stream.WriteShort(p4);
    return msg->MakeMsg(m_nId, 0xd5, 9, 0, m_Stream.GetBuffer(), m_Stream.GetSize(), true);
}

// FUNCTION: MULTIPLAYER 0x10040040
bool CGSPacker::UnpackEnableMaster(CStaticMessage *msg, bool *p2, bool *p3, unsigned short *p4)
{
    if (!msg->Is(0xd5, 4, 9))
        return false;
    m_Stream.SetReadBuffer(msg->m_Data, 4);
    m_Stream.ReadBool(p2);
    m_Stream.ReadBool(p3);
    m_Stream.ReadShort(p4);
    return true;
}

// FUNCTION: MULTIPLAYER 0x100400a0
bool CGSPacker::PackStartGame(CStaticMessage *msg, bool p2)
{
    m_Stream.SetWriteBuffer(m_Buffer, sizeof(m_Buffer));
    m_Stream.WriteBool(p2);
    return msg->MakeMsg(m_nId, 0xd7, 9, 0, m_Stream.GetBuffer(), m_Stream.GetSize(), true);
}

// FUNCTION: MULTIPLAYER 0x10040100
bool CGSPacker::UnpackStartGame(CStaticMessage *msg, bool *p2)
{
    if (!msg->Is(0xd7, 1, 9))
        return false;
    m_Stream.SetReadBuffer(msg->m_Data, 1);
    m_Stream.ReadBool(p2);
    return true;
}

// FUNCTION: MULTIPLAYER 0x10040150
bool CGSPacker::UnpackMsgCB(CStaticMessage *msg, bool *p2)
{
    if (!msg->Is(0xcb, 1, 9))
        return false;
    m_Stream.SetReadBuffer(msg->m_Data, 1);
    m_Stream.ReadBool(p2);
    return true;
}

// FUNCTION: MULTIPLAYER 0x100403c0
bool CGSPacker::PackMsgCC(CStaticMessage *msg, unsigned short p2, unsigned int p3, bool p4)
{
    m_Stream.SetWriteBuffer(m_Buffer, sizeof(m_Buffer));
    m_Stream.WriteShort(p2);
    m_Stream.WriteInt(p3);
    m_Stream.WriteBool(p4);
    return msg->MakeMsg(m_nId, 0xcc, 9, 0, m_Stream.GetBuffer(), m_Stream.GetSize(), true);
}

// FUNCTION: MULTIPLAYER 0x10040430
bool CGSPacker::UnpackMsgCC(CStaticMessage *msg, unsigned short *p2, unsigned int *p3, bool *p4)
{
    if (!msg->Is(0xcc, 7, 9))
        return false;
    m_Stream.SetReadBuffer(msg->m_Data, 7);
    m_Stream.ReadShort(p2);
    m_Stream.ReadInt(p3);
    m_Stream.ReadBool(p4);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003f940
bool CGSPacker::UnpackDisconnectReason(CStaticMessage *msg, unsigned int *reason)
{
    if (!msg->Is(0xdc, 1, 9))
        return false;
    m_Stream.SetReadBuffer(msg->m_Data, 1);
    unsigned char v;
    m_Stream.ReadByte(&v);
    *reason = v;
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003ff50
bool CGSPacker::UnpackText(CStaticMessage *msg, char *text)
{
    if (msg->m_nType != 0xd6)
        return false;
    int size = msg->m_nSize;
    if (size < 3)
        return false;
    m_Stream.SetReadBuffer(msg->m_Data, size);
    unsigned char len;
    m_Stream.ReadByte(&len);
    int n = len;
    if (n > 0xfa)
        n = 0xfa;
    if (n + 2 != size)
        return false;
    m_Stream.ReadString(text, n + 1);
    return true;
}

// FUNCTION: MULTIPLAYER 0x100401a0
bool CGSPacker::PackGameResult(CStaticMessage *msg, SGameResult *r)
{
    unsigned short n = r->m_nCount;
    if (n > 8)
        return false;
    m_Stream.SetWriteBuffer(m_Big, 0x800);
    m_Stream.WriteInt(r->m_n[0]);
    m_Stream.WriteInt(r->m_n[1]);
    m_Stream.WriteInt(r->m_n[2]);
    m_Stream.WriteInt(r->m_n[3]);
    m_Stream.WriteShort(n);
    for (unsigned short i = 0; i < n; i++) {
        SResultEntry e;
        r->Get(i, &e);
        m_Stream.WriteString(e.m_Name, 16);
        m_Stream.WriteInt(e.m_n[0]);
        m_Stream.WriteInt(e.m_n[1]);
        m_Stream.WriteInt(e.m_n[2]);
        m_Stream.WriteInt(e.m_n[3]);
    }
    return msg->MakeMsg(m_nId, 0xcf, 9, 0, m_Stream.GetBuffer(), m_Stream.GetSize(), true);
}

// FUNCTION: MULTIPLAYER 0x100402b0
bool CGSPacker::UnpackGameResult(CStaticMessage *msg, SGameResult *r)
{
    if (msg->m_nType != 0xcf)
        return false;
    int size = msg->m_nSize;
    if (size < 0x12)
        return false;
    r->Clear();
    m_Stream.SetReadBuffer(msg->m_Data, size);
    m_Stream.ReadInt(&r->m_n[0]);
    m_Stream.ReadInt(&r->m_n[1]);
    m_Stream.ReadInt(&r->m_n[2]);
    m_Stream.ReadInt(&r->m_n[3]);
    unsigned short n;
    m_Stream.ReadShort(&n);
    if (n > 8)
        return false;
    if (size != n * 32 + 0x12)
        return false;
    for (unsigned short i = 0; i < n; i++) {
        SResultEntry e;
        m_Stream.ReadString(e.m_Name, 16);
        m_Stream.ReadInt(&e.m_n[0]);
        m_Stream.ReadInt(&e.m_n[1]);
        m_Stream.ReadInt(&e.m_n[2]);
        m_Stream.ReadInt(&e.m_n[3]);
        r->Add(&e);
    }
    return true;
}
