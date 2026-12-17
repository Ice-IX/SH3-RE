// CrewRec.h -- one crew record (SCrewRec, 0xe4 bytes) and the crew table g_crew of game/gameinfo.cpp (0x5f6238,
// 121 records: the boat's crew by category range, SH3/CrewData.h).  Its own header (cleanup C6) so that the patch
// and debug code (CommunityPatches, Stability/StateDump.cpp) reads the records by member; game/gameinfo_decls.h
// includes it.  Image: sh3.exe; the field names are the career files' keys ([CREW_%d] in the career's crew ini).
#ifndef GAME_CREWREC_H
#define GAME_CREWREC_H
#ifndef PAD
#define PAD(from, to) char _pad_##from[(to) - (from)]   // as game/gameinfo_types.h
#endif

struct SCrewRec
{
    char  name[0x34];               // +0x00  "Name" (0x31 read)
    int   m_index;                  // +0x34  "Index"
    int   id;                       // +0x38  "NrComp": compartment, -1: empty
    float m_renown;                 // +0x3c  "Renown"
    int   m_patrols;                // +0x40  "Patrols"
    int   m_type;                   // +0x44  "Type"
    int   m_grade;                  // +0x48  "Grad" 0..8
    bool  m_bReassigned;            // +0x4c  set when MoveToCategory (0x428140, with update) moves a record below 17;
                                    //        CPageBarracks::TakeMarked (0x418550) takes the first such fit record
    float m_morale;                 // +0x50  "Morale"
    float m_fatigue;                // +0x54  "Fatigue"
    int   m_healthStatus;           // +0x58  "HealthStatus" (2: not a model)
    bool  m_wasWounded;             // +0x5c  "WasWounded"
    float m_exp;                    // +0x60  "Experience"
    int   m_rank;                   // +0x64  "Rank"
    int   m_nQual;                  // +0x68  "NrQual"
    int   m_qual[3];                // +0x6c  "Qualification%d"
    int   m_special;                // +0x78  "SpecialAbility"
    int   m_medalIdx[9];            // +0x7c  "MedalsInx%d"
    float m_hitPoints;              // +0xa0  "HitPoints"
    int   m_unused_a4;              // +0xa4  these two: no access in our source, no sh3.exe instruction addresses
    int   m_unused_a8;              // +0xa8  g_crew + 0xa4 / + 0xa8; only whole-record copies move them
    bool  m_needsRest;              // +0xac  the barracks' "needs rest" mark
    PAD(0xad, 0xb0);
    int   m_head;                   // +0xb0  "HeadIdx"
    int   m_headTga;                // +0xb4  "HeadTgaIdx"
    int   m_body;                   // +0xb8  "BodyIdx"
    int   m_bodyTga;                // +0xbc  "BodyTgaIdx"
    bool  m_hasHelmet;              // +0xc0  "HasHelmet"
    int   m_helmet;                 // +0xc4  "HelmetIdx"
    int   m_helmetTga;              // +0xc8  "HelmetTgaIdx"
    int   m_voice;                  // +0xcc  "VoiceIdx"
    bool  m_prom;                   // +0xd0  "Prom"
    bool  m_medal[9];               // +0xd1  "Medal%d"
    bool  m_qualFlag[9];            // +0xda  "Qual%d"
    PAD(0xe3, 0xe4);
};
extern SCrewRec g_crew[];           // 0x5f6238  (121 records)

#endif
