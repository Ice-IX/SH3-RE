#define KERNEL_DEFER_OPERATORS  // SoundSM.cpp -- sh3.exe 0x494280-0x4951ff (TU boundaries: Menu/TU_MAP.md).
// All functions have complete bodies (MenuStub.h is still included, unused).  Image: sh3.exe; the
// actions are registered into StateMachine.dll's action table when sh3.exe starts (g_SoundSMRegister).
//
// StateMachine.dll actions of the crew speech / music state machines: "UboatState"
// (music state), "HasExtMsg", "PlayExtMsg" (pending crew message of the unit's category,
// gameinfo's CMsgList), "PlayMsg" and "PlayNumber".  The sound file names get a variant
// letter (K/S/P) from the player's boat type.
#define SME_ACTION_PLAIN    // SME::CAction without a DeleteMe of its own (StateMachine.h); the action classes declare it
#include <windows.h>
#include <float.h>
#include "../game/gameinfo.h"
#include "../StateMachine/StateMachine.h"
#include "MenuStub.h"
inline void SS_Late2();     // FITTED (emission order), defined on the last line; see operator delete
#include "../Stability/Stability.h"
STAB_SWITCH(FixCrewSoundVariant6, 1)   // A3-G2-25
#line 17
// The speech controller of a unit (sub-object 0x375d0e3e).
class ISpeechCtl {
public:
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07();
    virtual void _v08(); virtual void _v09(); virtual void _v10(); virtual void _v11();
    virtual void _v12(); virtual void _v13(); virtual void _v14(); virtual void _v15();
    virtual void _v16();
    virtual bool Play(char *file);                  // +0x44
    virtual bool PlayNumber(int n, char *file);     // +0x48
};
#define SPEECH_CTL_ID 0x375d0e3e

// Owner of a running state machine (first argument of CAction::Execute); same view as
// sh3commands/InOutCmd/AI_SM_Actions_decls.h.
class CSMOwner
{
public:
    virtual void vf00(); virtual void vf01(); virtual void vf02(); virtual void vf03();
    virtual void vf04(); virtual void vf05(); virtual void vf06(); virtual void vf07();
    virtual void vf08(); virtual void vf09(); virtual void vf10(); virtual void vf11();
    virtual SME::CGraphElem *GetGraph();        // +0x30
    virtual void vf13();
    virtual sRefTarget *GetUnit();              // +0x38
};
#define SM_OWNER(owner) ((CSMOwner *)(owner))

inline CGameInfo *GameInfo() { return g_pGame->m_sim->m_pGameInfo; }

// The log book's view used here (CGameSimView::m_7ec; gameinfo_decls.h pads these fields).
struct CLogbookView {
    char _pad_00[0x14];
    int m_date;                 // +0x14
    int m_time;                 // +0x18
    char _pad_1c[0x88 - 0x1c];
    CEarthCoords *m_player;     // +0x88
};
#define LOGBOOK(sim) ((CLogbookView *)(sim)->m_7ec)

// SH3/Pages/CareerUtils.cpp
struct CBaseUnitD;
struct CMissionObjectives;
CBaseUnitD* FindNearbyBase(int player, CMissionObjectives* objs, int date, int time, float range);   // 0x444ca0

#define DECLARE_SM_ACTION(Name)                                                     \
    class Name : public SME::CAction                                                \
    {                                                                               \
    public:                                                                         \
        virtual void DeleteMe() { delete this; }                                    \
        virtual bool Execute(void *owner, char *args);                              \
    };

DECLARE_SM_ACTION(CHasExtMsgAction)         // "HasExtMsg"
DECLARE_SM_ACTION(CPlayExtMsgAction)        // "PlayExtMsg"
DECLARE_SM_ACTION(CPlayMsgAction)           // "PlayMsg"
DECLARE_SM_ACTION(CPlayNumberAction)        // "PlayNumber"

// "UboatState": the music state (0x38 bytes, vtable 0x526828).
class CUboatStateAction : public SME::CAction
{
public:
    CEarthCoords *m_player;     // +0x0c player position (log book +0x88)
    CEarthCoords m_pos;         // +0x10 player position when m_dist was computed
    double m_dist;              // +0x30 cached distance to the nearest friendly base (FLT_MAX: none / not yet)

    CUboatStateAction();
    virtual void DeleteMe() { delete this; }
    virtual bool Execute(void *owner, char *args);
    bool IsBaseFar(double range);
};

// Registers the actions for the lifetime of the module (0x5540a4).
class CSoundSMRegister : public SME::CActionRegister
{
public:
    CSoundSMRegister();
};
int g_soundSMUnused;                    // 0x5540a0: this TU's first plain .bss item (before g_SoundSMRegister 0x5540a4); cleared by CGame's ctor (Game.cpp), never read
// FITTED (emission order; KERNEL_DEFER_OPERATORS, line 1): the client operators of EngOperators.h written here, and
// operator delete waits for SS_Late2 (an empty inline that is itself deferred, end of TU): every ??_G then waits for
// ??3 and ??_GCUboatStateAction comes after the register ctor in end sweep 2, as in sh3.exe (codegen-recipes item 105).
inline void *__cdecl operator new(unsigned int size) { return EngAlloc(size, 0, 0); }
inline void __cdecl operator delete(void *p) { EngFree(p); SS_Late2(); }
// FUNCTION: SH3 0x0051b330  dynamic initializer of g_SoundSMRegister
// FUNCTION: SH3 0x0051c960  atexit destructor of g_SoundSMRegister
CSoundSMRegister g_SoundSMRegister;

// Defined here, in front of the first user of the argument parser: the object's import references
// (sh3.exe's IAT load order, re/docs/sh3exe-link.md fableL1 / fableL2) have ~CActionRegister (the global
// above), then SME::CAction's vftable (GetName, SetName, CGraphElem's DeleteMe: an import the image
// drops with the vftable) and ??0CGraphElem / ??1CGraphElem, then the parser's members.  The first
// constructor of an action class is therefore parsed here.
inline CUboatStateAction::CUboatStateAction()
{
    m_dist = FLT_MAX;
    m_player = 0;
}

// Message category of a unit, from its name (crew member types): name characters 8-11 "u_CH" -> 0,
// 7-10 "lu_N" -> 1, 8-11 "u_WP" -> 2, "u_RA" -> 3, "u_SN" -> 4, 9-12 "_UZO" -> 5; *cat is left
// unchanged for any other unit.  (Which crew stations these are is inferred from the tags.)
// FUNCTION: SH3 0x00494280
void GetMsgCategory(sRefTarget *unit, int *cat)
{
    char *name = unit->name;
    int key = *(int *)(name + 8);
    if (key == 0x48435f75)
        *cat = 0;
    else if (*(int *)(name + 7) == 0x4e5f756c)
        *cat = 1;
    else if (key == 0x50575f75)
        *cat = 2;
    else if (key == 0x41525f75)
        *cat = 3;
    else if (key == 0x4e535f75)
        *cat = 4;
    else if (*(int *)(name + 9) == 0x4f5a555f)
        *cat = 5;
}

// Replaces the variant letter (third last character) of a sound name by the player's
// boat type: K, S or P.  The type is career field +0x1fea58, compared against three fixed lists;
// value 61 picks K or S by career flag +0x1da484, and career flag +0x1fea5c forces S.  The result is
// built in a static buffer and copied back into `name'.
// FUNCTION: SH3 0x00494300
void SetSoundVariant(char *name)
{
    static char s_name[MAX_PATH];
    STAB_RET(!name || strlen(name) < 2 || strlen(name) >= MAX_PATH) strcpy(s_name, name);   // UI-27: no variant letter for a NULL, short or over-long name
    {
        int types[20] = { 1, 3, 4, 4, 7, 8, 11, 12, 13, 16, 17, 18, 21, 22, 23, 26, 27, 28, 31, 57 };
        for (int i = 0; i < 20; i++)
            if (GameInfo()->m_1fea58 == types[i])
                s_name[strlen(name) - 2] = 'K';
        // A3-G2-25 (B, FixCrewSoundVariant6): the list has 4 twice and no 6 (the three lists cover 1..66 but 6;
        // the neighbours 7, 8 K / 9, 10 P and 11..13 K / 14, 15 P show 6 = K).  State 6 occurs (contact state with
        // variant 2); the name then kept the caller's letter.
        if (STAB_FIX(FixCrewSoundVariant6) && GameInfo()->m_1fea58 == 6)
            s_name[strlen(name) - 2] = 'K';
    }
    {
        int types[4] = { 58, 61, 63, 66 };
        for (int i = 0; i < 4; i++)
            if (GameInfo()->m_1fea58 == types[i])
                s_name[strlen(name) - 2] = 'S';
    }
    {
        int types[17] = { 2, 5, 9, 10, 14, 15, 19, 20, 24, 25, 29, 30, 59, 60, 62, 64, 65 };
        for (int i = 0; i < 17; i++)
            if (GameInfo()->m_1fea58 == types[i])
                s_name[strlen(name) - 2] = 'P';
    }
    if (GameInfo()->m_1fea58 == 61) {
        if (GameInfo()->m_1da484)
            s_name[strlen(name) - 2] = 'K';
        else
            s_name[strlen(name) - 2] = 'S';
    }
    if (GameInfo()->m_1fea5c)
        s_name[strlen(name) - 2] = 'S';
    strcpy(name, s_name);
}

// Speaks the oldest active message of the unit's category: for each parameter of the record either
// prefix + the sound file chosen by the parameter's value, or (file name "0...") the value read out
// as a number with the `suffix' sound set; then the message is removed from the list.
// FUNCTION: SH3 0x004945c0
void PlayExtMsg(sRefTarget *unit, ISpeechCtl *ctl, char *prefix, char *suffix)
{
    static char s_file[MAX_PATH];
    int cat = -1;
    GetMsgCategory(unit, &cat);
    if (cat == -1)
        return;
    CGameSimView *sim = g_pGame->m_sim;
    CMsgRecord *rec = sim->m_pGameInfo->m_msgLists[cat].GetActive(sim, 0);
    if (!rec)
        return;
    for (int i = 0; i < rec->m_nParams; i++) {
        STAB_DO(if (!ctl || !prefix || !suffix) break) SetSoundVariant(prefix);   // UI-27: no speech controller or a missing argument (the message is still removed)
        SetSoundVariant(suffix);
        strcpy(s_file, prefix);
        if (rec->m_param[i]) {
            if (rec->m_ogg[i][0][0] != '0') {
                STAB_DO(if ((unsigned)(rec->m_val[i] + 7 * i) >= 49) continue) strcat(s_file, rec->m_ogg[i][rec->m_val[i]]);   // UI-27: m_ogg[7][7], read flat as [m_val[i] + 7i]
                ctl->Play(s_file);
            } else
                { STAB_DO(if (strlen(suffix) > 58) continue) ctl->PlayNumber(rec->m_val[i], suffix); }   // MIS-49: as PlayNumber below
        }
    }
    GameInfo()->m_msgLists[cat].RemoveAt(0);
}

// Plays prefix (with the boat variant letter) + suffix through the unit's speech controller.
// FUNCTION: SH3 0x00494750
void PlayMsg(sRefTarget *unit, ISpeechCtl *ctl, char *prefix, char *suffix)
{
    static char s_file[MAX_PATH];
    STAB_RET(!ctl || !prefix || !suffix) SetSoundVariant(prefix);   // UI-27
    strcpy(s_file, prefix);
    strcat(s_file, suffix);
    ctl->Play(s_file);
}

// FUNCTION: SH3 0x004947b0
bool HasExtMsg(sRefTarget *unit)
{
    int cat = -1;
    GetMsgCategory(unit, &cat);
    if (cat == -1)
        return false;
    CGameSimView *sim = g_pGame->m_sim;
    if (sim->m_pGameInfo->m_msgLists[cat].GetActive(sim, 0))
        return true;
    return false;
}

// The state machine actions.  Arguments come as the action's text, split by SME::CArgsParser:
//   HasExtMsg                 condition: a message of the owner's category is pending
//   PlayExtMsg prefix suffix  speak that message (PlayExtMsg above)
//   PlayMsg prefix suffix     play one sound file
//   PlayNumber var file       read out the value of state machine variable `var' ("l..." = the
//                             unit's local variables, else the default set) as a number
// FUNCTION: SH3 0x00494810
bool CHasExtMsgAction::Execute(void *owner, char *args)
{
    sRefTarget *unit = SM_OWNER(owner)->GetUnit();
    if (!unit)
        return false;
    return HasExtMsg(unit);
}

// FUNCTION: SH3 0x00494830
bool CPlayExtMsgAction::Execute(void *owner, char *args)
{
    if (!args)
        return false;
    sRefTarget *unit = SM_OWNER(owner)->GetUnit();
    if (!unit)
        return false;
    SME::CArgsParser parser(0);
    parser.Assign(args);
    char *prefix = parser.GetStringParam(1);
    char *suffix = parser.GetStringParam(2);
    ISpeechCtl *ctl = (ISpeechCtl *)unit->subObjects->FindByID(0, SPEECH_CTL_ID, 0);
    PlayExtMsg(unit, ctl, prefix, suffix);
    return true;
}

// FUNCTION: SH3 0x004948d0
bool CPlayMsgAction::Execute(void *owner, char *args)
{
    if (!args)
        return false;
    sRefTarget *unit = SM_OWNER(owner)->GetUnit();
    if (!unit)
        return false;
    SME::CArgsParser parser(0);
    parser.Assign(args);
    char *prefix = parser.GetStringParam(1);
    char *suffix = parser.GetStringParam(2);
    ISpeechCtl *ctl = (ISpeechCtl *)unit->subObjects->FindByID(0, SPEECH_CTL_ID, 0);
    PlayMsg(unit, ctl, prefix, suffix);
    return true;
}

// FUNCTION: SH3 0x00494970
bool CPlayNumberAction::Execute(void *owner, char *args)
{
    sRefTarget *unit = SM_OWNER(owner)->GetUnit();
    if (!unit)
        return false;
    SME::CArgsParser parser(0);
    parser.Assign(args);
    char *var = parser.GetStringParam(1);
    char *file = parser.GetStringParam(2);
    SetSoundVariant(file);
    IVariables *vars;
    if (!var)
        return false;
    if (*var == 'l') {
        var++;
        vars = GetLocalVarsFrom(unit);
    } else
        vars = GetDefaultSet();
    if (!vars)
        return false;
    int n = (int)vars->GetFloat(var);
    STAB_RETV(!file || strlen(file) > 58 || !unit->subObjects->FindByID(0, SPEECH_CTL_ID, 0), false) return ((ISpeechCtl *)unit->subObjects->FindByID(0, SPEECH_CTL_ID, 0))->PlayNumber(n, file);   /// UI-27: no speech controller or file name; MIS-49: a prefix of 59+ chars overflows SayNumber name[64]; MIS-49: SayNumber builds prefix + digit + "_end" in name[64]
}

// FUNCTION: SH3 0x00494a40
//   = CEarthCoords::operator= (implicit), emitted by its use in IsBaseFar

// (0x00494a70, the register's constructor, is defined at the end of the file.)

// FUNCTION: SH3 0x00494bb0
//   = CUboatStateAction::`scalar deleting destructor'

// True when the nearest friendly base is at most `range` away from the player (`range >= m_dist';
// despite the reconstructed name).  The distance is cached and only recomputed when the player
// changed or moved by more than 25 and either more than 2500 or more than could change the answer.
// FUNCTION: SH3 0x00494be0
//   (the guard reads m_7ec through a pointer (recipe 5) so the m_player compare reloads it; the base distance
//   as one conditional expression keeps the ebx push inside the recompute block; `range >= m_dist')
bool CUboatStateAction::IsBaseFar(double range)
{
    CGameSimView *sim; void **pl;
    if (!g_pGame || !(sim = g_pGame->m_sim) || !*(pl = (void **)&sim->m_7ec) || !sim->m_7e4 || !((CLogbookView *)*pl)->m_player)
        return false;
    if (m_player != LOGBOOK(sim)->m_player) {
        m_player = LOGBOOK(sim)->m_player;
        m_dist = FLT_MAX;
    } else {
        double d = m_pos.DistanceTo(*m_player);
        if (!(d > 25.0 && (d > 2500.0 || range + d > m_dist)))
            goto done;
    }
    {
        m_pos = *m_player;
        CBaseUnitD *base = FindNearbyBase((int)m_player, (CMissionObjectives *)sim->m_7e4,
                                          LOGBOOK(sim)->m_date, LOGBOOK(sim)->m_time, 20000.0f);
        m_dist = base ? m_pos.DistanceTo(*(CEarthCoords *)base) : FLT_MAX;

    }
done:
    return range >= m_dist;
}

extern float g_lastHull;            // 0x566a28 (game/gameinfo.cpp)

#define SND_SIM (g_pGame->m_sim)
#define PLAYER_DEPTH (SND_SIM->m_pPlayer->m_pDepth->m_depth + SND_SIM->m_pPlayer->m_94)
#define STATE (SND_SIM->m_pGameInfo->m_1fea58)
#define CAREER (SND_SIM->m_pGameInfo)

// "UboatState <name>": the music state machine's condition, true when the named state applies.  With
// depth = player depth (negative below the surface), state = career +0x1fea58 and the flag career +0x1da484:
//   ReadyForShake         deeper than 15 m, flag clear, hull unchanged since the last check
//                         (g_lastHull), or state 63 / 65 / (66 with flag clear)
//   TakingDamage, OnCollision  deeper than 15 m, flag clear, hull value grew
//   ReadyForShakeSurface  state 62 / 64 / (66 with flag set)
//   Stalker (1-3, not deeper than 15 m), InHarbor (1-3, nearest base within 150), InHarborNeutral
//   (0 and base within 150, or 1-3 and base within 400), Contact (4-6), Hunter (7-21), Hunter_Success
//   (22-26), Hunter_Failed (27-31), Silent_Hunter (32-46), _Success (47-51), _Failed (52-56), Prey
//   (57-61, not deeper than 15 m), Silent_Prey (67-71), Silent_ReadyForShake (72-76).
// "Within 150" is IsBaseFar(150): the cached distance to the nearest friendly base is at most that
// (FindNearbyBase searches 20000 around the player; units as CEarthCoords::DistanceTo).
// FUNCTION: SH3 0x00494d00
bool CUboatStateAction::Execute(void *owner, char *args)
{
    if (PLAYER_DEPTH < -15.0f && !CAREER->m_1da484 && g_lastHull == CAREER->m_hull && !strcmpi(args, "ReadyForShake"))
        return true;
    if (PLAYER_DEPTH < -15.0f && !CAREER->m_1da484 && g_lastHull < CAREER->m_hull && (!strcmpi(args, "TakingDamage") || !strcmpi(args, "OnCollision")))
        return true;
    if (STATE >= 1 && STATE <= 3 && !strcmpi(args, "Stalker") && !(PLAYER_DEPTH < -15.0f))
        return true;
    if (STATE >= 1 && STATE <= 3 && !strcmpi(args, "InHarbor") && IsBaseFar(150.0))
        return true;
    if (STATE == 0 && !strcmpi(args, "InHarborNeutral") && IsBaseFar(150.0))
        return true;
    if (STATE >= 1 && STATE <= 3 && !strcmpi(args, "InHarborNeutral") && IsBaseFar(400.0))
        return true;
    if (STATE >= 4 && STATE <= 6 && !strcmpi(args, "Contact"))
        return true;
    if (STATE >= 7 && STATE <= 21 && !strcmpi(args, "Hunter"))
        return true;
    if (STATE >= 22 && STATE <= 26 && !strcmpi(args, "Hunter_Success"))
        return true;
    if (STATE >= 27 && STATE <= 31 && !strcmpi(args, "Hunter_Failed"))
        return true;
    if (STATE >= 57 && STATE <= 61 && !strcmpi(args, "Prey") && !(PLAYER_DEPTH < -15.0f))
        return true;
    if ((STATE == 63 || STATE == 65 || STATE == 66 && !CAREER->m_1da484) && !strcmpi(args, "ReadyForShake"))
        return true;
    if ((STATE == 62 || STATE == 64 || STATE == 66 && CAREER->m_1da484) && !strcmpi(args, "ReadyForShakeSurface"))
        return true;
    if (STATE >= 32 && STATE <= 46 && !strcmpi(args, "Silent_Hunter"))
        return true;
    if (STATE >= 47 && STATE <= 51 && !strcmpi(args, "Silent_Hunter_Success"))
        return true;
    if (STATE >= 52 && STATE <= 56 && !strcmpi(args, "Silent_Hunter_Failed"))
        return true;
    if (STATE >= 67 && STATE <= 71 && !strcmpi(args, "Silent_Prey"))
        return true;
    if (STATE >= 72 && STATE <= 76 && !strcmpi(args, "Silent_ReadyForShake"))
        return true;
    return false;
}

// The registration, last in the file (sh3.exe has it behind CEarthCoords' implicit operator=, which IsBaseFar's
// use generates, and in front of ??_GCUboatStateAction: an end-phase function that follows the action code).
// FUNCTION: SH3 0x00494a70
CSoundSMRegister::CSoundSMRegister()
{
    SME::CAction::RegisterAction("UboatState", new CUboatStateAction, SME::EActionType_0);
    SME::CAction::RegisterAction("HasExtMsg", new CHasExtMsgAction, SME::EActionType_0);
    SME::CAction::RegisterAction("PlayExtMsg", new CPlayExtMsgAction, SME::EActionType_1);
    SME::CAction::RegisterAction("PlayMsg", new CPlayMsgAction, SME::EActionType_1);
    SME::CAction::RegisterAction("PlayNumber", new CPlayNumberAction, SME::EActionType_1);
}
inline void SS_Late3(); inline void SS_Late2() { SS_Late3(); } inline void SS_Late3() {}   // FITTED: no code
