// LastAttacker.h -- AI-03 ([Stability] FixSaveLastAttacker): the save entry that keeps a ship's last attacker.
//
// The last attacker of a ship (SH3Collisions' ColisionableObject::m_nAttacker, +0x174: the mission unit id of the
// last unit whose weapon hit it) is what CMisUnitsConfig::OnUnitDestroyed books a kill for.  The original game
// stores it nowhere, so after a load every ship's attacker is "nobody" until it is hit again
// (docs/stability/audit4/KILL_CREDIT.md, D1).
//
// The entry is one message of its own in the save's .isf (the file of the objects' saved state), net type 0x7E,
// physical destination 2 (the save file only, never the network), one per ship that has an attacker:
//
//     header word, type word 0x007E          (MessageNet's framing; the header's low 10 bits are the length, 28)
//     the mission's net id          2 bytes  (as the other .isf messages of the mission, 0x7B-0x7D)
//     magic "LATK"                  4 bytes
//     version (1)                   1 byte
//     victim: mission unit id       2 bytes  (big-endian, as every id of the save)
//     attacker: mission unit id     2 bytes
//     kind                          1 byte   1 = another unit, 2 = the player's own boat
//     victim check                  4 bytes  hash of the victim's class name and unit type
//     attacker check                4 bytes  the same of the attacker (kind 1)
//     checksum                      4 bytes  FNV-1a of the 14 bytes from the version on
//
// A reader that does not know type 0x7E (the original game, v1.3) skips the message by its length: MessageNet's
// CMessenger::Update, original MessageNet.dll 0x1000473e -> 0x100049c0 (pos = start + length).  A save without the
// entry simply restores nothing.
//
// This header has no dependency but MsgNet::CMsgStream (IMessageNet.h), so that src/tests/Stability can run the
// same code through MessageNet's real messenger.
#ifndef MISSION_LASTATTACKER_H
#define MISSION_LASTATTACKER_H

#define LASTATTACKER_NETTYPE    0x7e
#define LASTATTACKER_MAGIC      0x4C41544Bu     // "LATK"
#define LASTATTACKER_VERSION    1
#define LASTATTACKER_BODY       22              // bytes from the magic to the end of the checksum
#define LASTATTACKER_NONE       0xFFFF          // ColisionableObject::m_nAttacker's -1: nobody

enum { LASTATTACKER_UNIT = 1, LASTATTACKER_PLAYER = 2 };

struct SLastAttackerRec {
    unsigned short m_nVictim;       // the hit ship's mission unit id (CUnit +0x3C, SimData's id manager)
    unsigned short m_nAttacker;     // its last attacker's, as it stood in m_nAttacker when the game was saved
    unsigned char m_nKind;          // LASTATTACKER_UNIT / LASTATTACKER_PLAYER
    unsigned int m_nVictimCheck;    // LastAttackerCheck of the victim
    unsigned int m_nAttackerCheck;  // LastAttackerCheck of the attacker
};

inline unsigned int LastAttackerFnv(const unsigned char* p, unsigned int n, unsigned int h = 0x811C9DC5u)
{
    for (unsigned int i = 0; i < n; i++)
        h = (h ^ p[i]) * 0x01000193u;
    return h;
}

// What identifies a unit besides its id: its class name and unit type (from the mission file, or from the
// random-group generator, which the replay runs with the session's seed, message 0x70).  A difference between
// session and replay would only lose the restore of that record (the original behaviour).
inline unsigned int LastAttackerCheck(const char* cls, long type)
{
    unsigned int h = 0x811C9DC5u;
    if (cls)
        for (; *cls; cls++)
            h = (h ^ (unsigned char)*cls) * 0x01000193u;
    unsigned char t[4] = { (unsigned char)(type >> 24), (unsigned char)(type >> 16), (unsigned char)(type >> 8),
                           (unsigned char)type };
    return LastAttackerFnv(t, 4, h);
}

// The 22 bytes of a record.
inline void LastAttackerPack(const SLastAttackerRec& r, unsigned char* b)
{
    b[0] = (unsigned char)(LASTATTACKER_MAGIC >> 24); b[1] = (unsigned char)(LASTATTACKER_MAGIC >> 16);
    b[2] = (unsigned char)(LASTATTACKER_MAGIC >> 8); b[3] = (unsigned char)LASTATTACKER_MAGIC;
    b[4] = LASTATTACKER_VERSION;
    b[5] = (unsigned char)(r.m_nVictim >> 8); b[6] = (unsigned char)r.m_nVictim;
    b[7] = (unsigned char)(r.m_nAttacker >> 8); b[8] = (unsigned char)r.m_nAttacker;
    b[9] = r.m_nKind;
    b[10] = (unsigned char)(r.m_nVictimCheck >> 24); b[11] = (unsigned char)(r.m_nVictimCheck >> 16);
    b[12] = (unsigned char)(r.m_nVictimCheck >> 8); b[13] = (unsigned char)r.m_nVictimCheck;
    b[14] = (unsigned char)(r.m_nAttackerCheck >> 24); b[15] = (unsigned char)(r.m_nAttackerCheck >> 16);
    b[16] = (unsigned char)(r.m_nAttackerCheck >> 8); b[17] = (unsigned char)r.m_nAttackerCheck;
    unsigned int sum = LastAttackerFnv(b + 4, 14);
    b[18] = (unsigned char)(sum >> 24); b[19] = (unsigned char)(sum >> 16);
    b[20] = (unsigned char)(sum >> 8); b[21] = (unsigned char)sum;
}

// The reverse; false for anything that is not a record this version wrote (wrong magic, version, checksum, kind
// or a nil id).
inline bool LastAttackerUnpack(const unsigned char* b, SLastAttackerRec& r)
{
    unsigned int magic = ((unsigned int)b[0] << 24) | ((unsigned int)b[1] << 16) | ((unsigned int)b[2] << 8) | b[3];
    if (magic != LASTATTACKER_MAGIC || b[4] != LASTATTACKER_VERSION)
        return false;
    unsigned int sum = ((unsigned int)b[18] << 24) | ((unsigned int)b[19] << 16) | ((unsigned int)b[20] << 8) | b[21];
    if (sum != LastAttackerFnv(b + 4, 14))
        return false;
    r.m_nVictim = (unsigned short)((b[5] << 8) | b[6]);
    r.m_nAttacker = (unsigned short)((b[7] << 8) | b[8]);
    r.m_nKind = b[9];
    r.m_nVictimCheck = ((unsigned int)b[10] << 24) | ((unsigned int)b[11] << 16) | ((unsigned int)b[12] << 8) | b[13];
    r.m_nAttackerCheck = ((unsigned int)b[14] << 24) | ((unsigned int)b[15] << 16) | ((unsigned int)b[16] << 8) | b[17];
    if (r.m_nKind != LASTATTACKER_UNIT && r.m_nKind != LASTATTACKER_PLAYER)
        return false;
    if (r.m_nVictim == LASTATTACKER_NONE || r.m_nAttacker == LASTATTACKER_NONE)
        return false;
    return true;
}

// The record's part of the message's Serialize, called with the stream behind the mission's net id.  `entry` is
// the stream position at which Serialize was entered (behind MessageNet's header word and type word).
// Writing: appends the 22 bytes (the stream's error flag is set when they do not fit; MessageNet then retries
// the message in an empty stream).  Reading: true and `r` filled only when exactly the 22 bytes of a valid
// record are left in this message; the length of the message being read is the stream's first member
// (CNetStream::m_length, set by CMessenger::Update around the call).  Nothing is consumed from a message of
// another length, and MessageNet moves to the message's end whatever was read.
inline bool LastAttackerSerialize(MsgNet::CMsgStream* s, unsigned int entry, SLastAttackerRec& r)
{
    unsigned char b[LASTATTACKER_BODY];
    if (s->writing) {
        if (s->error)
            return false;
        if (s->pos + LASTATTACKER_BODY > s->size) {
            s->error = true;
            return false;
        }
        LastAttackerPack(r, b);
        for (unsigned int i = 0; i < LASTATTACKER_BODY; i++)
            s->buffer[s->pos + i] = b[i];
        s->pos += LASTATTACKER_BODY;
        return true;
    }
    unsigned int length = (unsigned int)(size_t)s->_vtbl_or_unk;
    if (s->error || entry < 4 || length < 4)
        return false;
    unsigned int end = entry - 4 + length;
    if (end > s->size || s->pos > end || end - s->pos != LASTATTACKER_BODY)
        return false;
    for (unsigned int i = 0; i < LASTATTACKER_BODY; i++)
        b[i] = s->buffer[s->pos + i];
    s->pos += LASTATTACKER_BODY;
    return LastAttackerUnpack(b, r);
}

// The whole body of the message, both directions: the mission's net id (2 bytes, big-endian, as the mission's
// other .isf messages write their m_To), then the record.  Called first thing in the message's Serialize.
// Reading: false = not a valid entry (`r` is then not to be used).
inline bool LastAttackerMessage(MsgNet::CMsgStream* s, unsigned short& to, SLastAttackerRec& r)
{
    unsigned int entry = s->pos;
    if (s->error)
        return false;
    if (s->pos + 2 > s->size) {
        s->error = true;
        return false;
    }
    if (s->writing) {
        s->buffer[s->pos] = (unsigned char)(to >> 8);
        s->buffer[s->pos + 1] = (unsigned char)to;
    } else
        to = (unsigned short)((s->buffer[s->pos] << 8) | s->buffer[s->pos + 1]);
    s->pos += 2;
    return LastAttackerSerialize(s, entry, r);
}

// Save: are the entries written at all?  Only with the switch on, by the machine that runs the mission, in a
// single player mission (CMission::m_bMultiplayer, the mission type, 0); in-mission saves are single player.
inline bool LastAttackerWrites(bool switchOn, bool server, long missionType)
{
    return switchOn && server && missionType == 0;
}

// Save: the kind of an attacker id, 0 = nothing is stored for the ship.  `isUnit`: the id is a mission unit now.
// An attacker that no longer exists (sunk and removed: its id is free, or belongs to something else by now) is
// not stored: a game that was never loaded books such a kill for nobody as well.
inline unsigned char LastAttackerKindOf(unsigned short attacker, unsigned short player, bool isUnit)
{
    if (attacker == LASTATTACKER_NONE)
        return 0;
    if (player != LASTATTACKER_NONE && attacker == player)
        return LASTATTACKER_PLAYER;
    return isUnit ? LASTATTACKER_UNIT : 0;
}

// Load: the id to put back into the ship's m_nAttacker, LASTATTACKER_NONE = leave it alone.
//   victimCheck     LastAttackerCheck of the unit that has the record's victim id now (the caller has made sure
//                   that it is a unit with a 3D object)
//   player          the id of the player's own boat now (LASTATTACKER_NONE: none)
//   attackerIsUnit  the record's attacker id is a mission unit now; attackerCheck: its LastAttackerCheck
// The player's kills do not depend on the player's id being the same as in the session: a record of kind
// "player" gives the player's present id.  Another unit is taken back only when the id still names a unit of
// the same class and type; otherwise the ship has no attacker, as after a load of the original game.
inline unsigned short LastAttackerResolve(const SLastAttackerRec& r, unsigned int victimCheck, unsigned short player,
                                          bool attackerIsUnit, unsigned int attackerCheck)
{
    if (r.m_nVictimCheck != victimCheck)
        return LASTATTACKER_NONE;
    if (r.m_nKind == LASTATTACKER_PLAYER)
        return player;
    if (r.m_nKind == LASTATTACKER_UNIT && attackerIsUnit && r.m_nAttackerCheck == attackerCheck
        && r.m_nAttacker != player)
        return r.m_nAttacker;
    return LASTATTACKER_NONE;
}

#endif  // MISSION_LASTATTACKER_H
