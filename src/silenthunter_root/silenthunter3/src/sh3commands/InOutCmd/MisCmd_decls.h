// MisCmd_decls.h -- sh3.exe-side declarations used by MisCmd.cpp.
// Only the members observed from sh3commands are declared; names are
// reconstructed (see Mission\*.h, menubase\menumanagers.cpp, SH3\Game.h of the
// sh3.exe sources for the same classes).  Addresses are those of vanilla 1.4b.
#ifndef SH3COMMANDS_MISCMD_DECLS_H
#define SH3COMMANDS_MISCMD_DECLS_H

#include "../_pending_engine_decls.h"

// ITimeComprManager / GetTimeComprManager come from Utils.h.

// ------------------------------------------------------------------ contacts
struct sContactPos                      // +0x38 in sUnitContact
{
    int    _unk_0x00[2];
    double x;                           // +0x08
    double y;                           // +0x10
    float  z;                           // +0x18
};

struct sUnitContact
{
    void         *vptr;                 // +0x000
    sUnitContact *next;                 // +0x004
    char          _pad_0x008[0x30];
    sContactPos   pos;                  // +0x038
    char          _pad_0x058[0x0C];     // (sContactPos is padded to 0x20)
    float         heading;              // +0x064
    float         speed;                // +0x068
    char          _pad_0x06c[0x90];
    int           unitType;             // +0x0FC
    unsigned int  classMask;            // +0x100
    char          _pad_0x104[0x0C];
    bool          removed;              // +0x110
    char          _pad_0x111[0x0B];
    int           category;             // +0x11C
};
extern sUnitContact *g_pContactList;    // 0x554694
extern sUnitContact *g_pOwnContact;     // 0x554698

struct CContactsManager
{
public:
    sUnitContact *GetClosest(int cls);  // 0x4b2b30
    void ClearClosest(int cls);         // 0x4b2b40
};
extern CContactsManager *g_pContactsMgr;    // 0x5546a0

class CContactSettings
{
public:
    int GetRangeClass(float range);                             // 0x4c0340
    int GetSpeedClass(float speed, int category, int unitType); // 0x4c0370
};
extern CContactSettings g_ContactSettings;  // 0x554aa0

float BearingTo(class CEarthCoords *from, float heading, CEarthCoords *to);  // 0x490a10 (RadioReports.cpp)
bool IsBowAspect(CEarthCoords *pos, float *heading, CEarthCoords *viewer, float limit);   // 0x490a70
bool IsSternAspect(CEarthCoords *pos, float *heading, CEarthCoords *viewer, float limit); // 0x490ac0
bool IsSurfaceType(int unitType);      // 0x467300

// SH3 Game.cpp: sends a message to a game object (here: a radio message about a contact) (0x402b50).
struct sRuntimeInstance; sRuntimeInstance *SendGameMessage(unsigned id, int msg, unsigned p1, unsigned p2, int *result);

// ------------------------------------------------------------------- strings
class CMenuStrings
{
public:
    virtual char *GetString(int i);             // 0x4ca800
};
extern CMenuStrings g_MenuStrings;      // 0x566058

// --------------------------------------------------------------------- game
struct sMessageData
{
    int type;
    int value;
    int extra[5];
};

class CGameInterface; class CGameSim;
class CGameInfo                 // game/gameinfo.h (CGameInterface +0x83c)
{
public:
    void PostLogMessage(const char *text, int cat, struct CGameSimView *sim, int idx, bool setVals, int *vals);  // 0x4efb40
};

class CLogText
{
public:
    void *vptr;                         // +0x00
    CLogText *next;                     // +0x04
    char  _pad_0x08[0x0C];
    char *m_pszText;                    // +0x14
    char *m_pszTitle;                   // +0x18
    int   m_nCateg;                     // +0x1C
    int   m_nDate;                      // +0x20
    int   m_nTime;                      // +0x24

    CLogText(const char *text, const char *title, int categ, int date, int time, sAutoList **list); // 0x4b79c0
};
class CLogEntry;                        // base of CLogText at offset 0 (Logging.cpp)
class CLogbook
{
public:
    char      _pad_0x00[0x0C];
    CLogText *m_pFirst;                 // +0x0C
    void AddEntry(CLogEntry *e);        // 0x4b7df0
};

struct CCareer
{
    char     _pad_0x0000[0x27E8];
    CLogbook m_logbook;                 // +0x27E8
};

class CGameInterface
{
public:
    char         _pad_0x000[0x7EC];
    CCareer     *m_career;              // +0x7EC
    char         _pad_0x7f0[0x4C];
    CGameInfo   *m_msgBox;              // +0x83C
};

class CGame
{
public:
    char            _pad_0x00[0xD8];
    CGameInterface *m_interface;        // +0xD8
};
extern CGame *g_pGame;                  // 0x5449b0

class CRadioReports
{
public:
    bool HasPendingReport();                        // 0x491a00
    void SendContactReport(CGameSim *sim);        // 0x492a30
    void SendPatrolReport(CGameSim *sim);        // 0x491020
};
extern CRadioReports *g_pRadioReports;  // 0x55408c

// The gui dials manager (Menu library, ../Menu/Gui/Dials.h, data/menu/cfg/Dials.cfg).  The dial
// values read here: m_values[0] speed (+0x10), [34] fog (+0x98), [35] wind speed (+0x9c),
// [36] rain (+0xa0), [39] visibility (+0xac).
#include "../../Menu/Gui/GuiDials.h"

#endif
