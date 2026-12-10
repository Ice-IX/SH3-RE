// SubAmmoCfg.h -- the boat configuration per submarine type (gameinfo.cpp: [SUBMARINE_AMMO%d] of the campaign
// files), shared by gameinfo_decls.h and the map tools (Menu/MapTools.cpp).
#ifndef GAME_SUBAMMOCFG_H
#define GAME_SUBAMMOCFG_H

// Torpedo room / boat configuration per submarine type ([SUBMARINE_AMMO%d], 0xa5c bytes).
struct SSubAmmoCfg
{
    int   m_type;                   // +0x000 "Type"
    int   m_version;                // +0x004 "Version"
    int   m_foreTubes;              // +0x008 "ForeTubes"
    int   m_aftTubes;               // +0x00c "AftTubes"
    int   m_foreResIntern;          // +0x010 "ForeResIntern"
    int   m_foreResExtern;          // +0x014 "ForeResExtern"
    int   m_foreResExtra;           // +0x018 "ForeResExtra"
    int   m_aftResIntern;           // +0x01c "AftResIntern"
    int   m_aftResExtern;           // +0x020 "AftResExtern"
    int   m_nbYears;                // +0x024 "NbYears"
    float m_renown[10];             // +0x028 "Renown%d"
    char  m_snkMask[0x34];          // +0x050 "SNK_MASK"
    int   m_year[10];               // +0x084 "Year%d"
    int   m_foreTubeSlot[10][10];       // +0x0ac "ForeTube%d%d"
    int   m_aftTubesSlot[10][2];        // +0x23c "AftTubes%d%d"
    int   m_foreResInternSlot[10][17];  // +0x28c "ForeResIntern%d%d"
    int   m_foreResExternSlot[10][8];   // +0x534 "ForeResExtern%d%d"
    int   m_foreResExtraSlot[10][2];    // +0x674 "ForeResExtra%d%d"
    int   m_aftResInternSlot[10][2];    // +0x6c4 "AftResIntern%d%d"
    int   m_aftResExternSlot[10][4];    // +0x714 "AftResExtern%d%d"
    int   m_guns[10][7];            // +0x7b4 "Z01_%d%d" .. "S03_%d%d" (-100: missing)
    int   m_upgrades[10][10];       // +0x8cc "<upgrade>_%d%d" (-100: missing)
};
extern SSubAmmoCfg g_subAmmoCfg[12];        // 0x566a70 (12 records: the range to 0x56e6c0 holds exactly 12 and no padding)

#endif
