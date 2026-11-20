// NetStream.h -- the MessageNet stream helpers of sh3.exe: one class for every TU that reads or writes a message body
// (IMessage::Serialize gets a MsgNet::CMsgStream*).  The class name CNetStream is INVENTED (no decorated name survives): sh3.exe has one out-of-line copy of each helper, so the original had one class; the per-TU views (CNetSyncStream, CContactArchive, CNetArchive, CSensorArchive, CTorpStream, CChatStream) were unified onto it (re/docs/alias-decisions.md "Archive helpers").  Needs MsgNet::CMsgStream (IMessageNet.h) and strlen (<string.h>) declared first.
#ifndef NETSTREAM_NOINLINE   // FITTED opt-in (fableS14, codegen-recipes item 203): PageBarracks.cpp defines it before its include, so that
#define NETSTREAM_NOINLINE __declspec(noinline)   // ReadInt / WriteByte / ReadByte are inline candidates there and c2 decides per site
#endif                       // (item 200); every other TU keeps the calls (same tokens as before)
#pragma once
#ifndef NETSTREAM_OOL   // FITTED opt-in (emission order, codegen-recipes item 110): PageNetSync.cpp's PCH source defines it
#define NETSTREAM_OOL(body) body   // as `;`: Serialize(SIDNet*) and ReadStr are then only declared here and defined in that
#endif                            // TU at sh3.exe's positions (same code); every other TU gets the in-class bodies
// Wire format of a network message body (part of sh3.exe):
// * the stream (MsgNet::CMsgStream) is a byte buffer with a position, a size, a `writing`
//   direction flag and a sticky `error` flag: once a read or write would pass the end of the
//   buffer, error is set and every later call fails (returns false) without touching the buffer;
// * ints are 4 bytes and shorts (network object ids, SIDNet) 2 bytes, both big-endian (most
//   significant byte first);
// * strings are one length byte followed by the characters, no terminator (at most 255
//   characters; a longer string sets error); reading appends the terminating zero;
// * the SerializeX helpers write when `writing` is set and read otherwise, so one Serialize
//   function per message describes both directions.
class CNetStream : public MsgNet::CMsgStream {
public:
    bool WriteInt(unsigned int v);                  // 0x429230
    NETSTREAM_NOINLINE bool ReadInt(void* v)
    {
        if (error)
            return false;
        if (pos + 4 > size) {
            error = true;
            return false;
        }
        unsigned int x = *(unsigned int*)(buffer + pos);
        ((unsigned char*)v)[0] = ((unsigned char*)&x)[3];
        ((unsigned char*)v)[1] = ((unsigned char*)&x)[2];
        ((unsigned char*)v)[2] = ((unsigned char*)&x)[1];
        ((unsigned char*)v)[3] = ((unsigned char*)&x)[0];
        pos += 4;
        return true;
    }
    NETSTREAM_NOINLINE bool WriteByte(unsigned char v)
    {
        if (error)
            return false;
        if (pos + 1 > size) {
            error = true;
            return false;
        }
        buffer[pos] = v;
        pos++;
        return true;
    }
    NETSTREAM_NOINLINE bool ReadByte(void* v)
    {
        if (error)
            return false;
        if (pos + 1 > size) {
            error = true;
            return false;
        }
        *(unsigned char*)v = buffer[pos];
        pos++;
        return true;
    }
    __declspec(noinline) bool SerializeBytes(void* data, unsigned int n)
    {
        unsigned int i;
        if (writing) {
            for (i = 0; i < n; i++)
                if (!WriteRef(((char*)data)[i]))
                    return false;
        } else {
            for (i = 0; i < n; i++)
                if (!ReadByte((unsigned char*)data + i))
                    return false;
        }
        return true;
    }
    __declspec(noinline) bool WriteString(const char* s)
    {
        if (error)
            return false;
        unsigned int len = strlen(s);
        if (len > 0xff) {
            error = true;
            return false;
        }
        if (!WriteByteI((unsigned char)len))    // inline: its `this` copy leaves `this` rank 2 (edi)
            return false;
        for (unsigned int i = 0; i < len; i++)
            if (!WriteByte(s[i]))
                return false;
        return true;
    }
    __declspec(noinline) bool ReadString(char* s)
    {
        unsigned char len;
        if (!ReadByteI(&len))                   // inline, as WriteString's WriteByteI: both wait for the late in-class
            return false;                       // bodies, so sh3.exe's Game.obj has WriteString 0x409660 in front of
                                                // ReadString 0x4096f0 (emission order; same code as the written-out read)



        for (unsigned int i = 0; i < len; i++)
            if (!ReadByte(s + i))
                return false;
        s[len] = 0;
        return true;
    }
    __forceinline bool SerializeByte(void* v)
    {
        if (writing)
            return WriteByte(*(unsigned char*)v);
        return ReadByte(v);
    }
    __forceinline void SerializeInt(void* v)
    {
        if (writing)
            WriteInt(*(unsigned int*)v);
        else
            ReadInt(v);
    }
    __forceinline bool WriteRef(const unsigned char& v) { return WriteByte(v); }
    __forceinline bool WriteIntRef(const unsigned int& v) { return WriteInt(v); }
    __forceinline bool SerializeString(char* s)
    {
        if (writing)
            return WriteString(s);
        return ReadString(s);
    }

    // ---- the helpers with the buffer access written out (no WriteByte/ReadByte calls).
    bool SerializeUChar(unsigned char* v);          // 0x4100a0 (inline, defined in PageTorpedo.cpp)
    bool ReadBytes(void* data, unsigned int n);     // 0x4b36b0 (defined in MisContacts.cpp)
    __declspec(noinline) bool Serialize(MsgNet::SIDNet* id)     // 0x485d50
    NETSTREAM_OOL({
        if (writing) {
            unsigned short v = id->id;
            if (error)
                return false;
            if (pos + 2 > size) {
                error = true;
                return false;
            }
            unsigned char* p = buffer + pos;
            p[0] = (unsigned char)(v >> 8);
            p[1] = (unsigned char)v;
            pos += 2;
            return true;
        }
        if (error)
            return false;
        if (pos + 2 > size) {
            error = true;
            return false;
        }
        unsigned short x = *(unsigned short*)(buffer + pos);
        ((unsigned char*)id)[1] = (unsigned char)x;
        ((unsigned char*)id)[0] = (unsigned char)(x >> 8);
        pos += 2;
        return true;
    })
    __forceinline bool WriteByteI(unsigned char v)  // FITTED forceinline: WriteString 0x409660 inlines it in sh3.exe
    {
        if (error)
            return false;
        if (pos + 1 > size) {
            error = true;
            return false;
        }
        buffer[pos] = v;
        pos++;
        return true;
    }
    __forceinline bool ReadByteI(unsigned char* v)  // FITTED forceinline (as WriteByteI): ReadString 0x4096f0 inlines it
    {
        if (error)
            return false;
        if (pos + 1 > size) {
            error = true;
            return false;
        }
        *v = buffer[pos];
        pos++;
        return true;
    }
    __declspec(noinline) bool ReadStr(char* s)      // 0x486390
    NETSTREAM_OOL({
        unsigned char len;
        if (!ReadByteI(&len))
            return false;
        if (!ReadBytes(s, len))
            return false;
        s[len] = 0;
        return true;
    })
    __forceinline bool SerializeStr(char* s)
    {
        if (writing)
            return WriteString(s);
        return ReadStr(s);
    }
    __declspec(noinline) bool WriteBytes(const void* data, unsigned int n)     // 0x4856b0
    {
        for (unsigned int i = 0; i < n; i++)
            if (!WriteByteI(((const unsigned char*)data)[i]))
                return false;
        return true;
    }
    void SerializeBlock(void* data, unsigned int n)
    {
        if (writing)
            WriteBytes(data, n);
        else
            ReadBytes(data, n);
    }
    // A name: written from a const string, read back through ReadString (0x4096f0), or into a
    // buffer through ReadStr (0x486390) (MisContacts).
    void SerializeName(const char* s)
    {
        if (writing)
            WriteString(s);
        else
            ReadString((char*)s);
    }
    void SerializeName(char* s)
    {
        if (writing)
            WriteString(s);
        else
            ReadStr(s);
    }
};
