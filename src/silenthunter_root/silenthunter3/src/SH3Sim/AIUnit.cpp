// AIUnit.cpp - cmdr_AIUnit, the base of the AI commanders (our file name; the runtime class
// name "cmdr_AIUnit" and its description are attested).  TU 20 of the map in re/archive/docs/sh3sim.md:
// 0x1001ddc0-0x1001e6ff.  Member names are ours (Sim/AICmdr.h).
//
// Image: SH3Sim.act.  In game terms: the minimal AI of every AI-controlled unit.  The commander is
// a controller attached to the unit; it binds to the unit's group record in sh3.exe's AI manager
// (CGameSim + 0x7EC: side, unit type, waypoints, formation, crew skill), turns the crew skill
// rating 0..4 into a factor 0.2..1.0, follows the group's waypoints (with the waypoints' random
// branches), keeps the formation together (a unit more than 25 km from its leader leaves the
// group; when a formation leader leaves, another group is promoted or the formation disbanded),
// records the sea-floor height under the unit, and tracks hostility: sides 1 and 2 are enemies,
// and a unit of side 0 (neutral) that is hit marks the shooter as hostile for 24 hours.  It only
// runs on the master copy of the unit.
#include "AICmdr.h"
#include "SimUnit.h"
#include "Hydro.h"       // obj_Hydro: a unit's record (SSimFound::m_p)
#include "Amun.h"        // CSimAmmo (SIMMSG_AMMOHIT's round)
#include "SimAIHost.h"   // cmdr_AIUnit::AIHost: the mission's CMisUnitsConfig
#include "../Sim/SimScene.h"   // CGameSim::m_terrain
#include "../game/Terrain.h"    // CTerrain::m_tiles
#include "../game/TerUtils.h"   // CTerrainTiles::GetHeight (was the CSimTerrain view)

cmdr_AIUnitClass::cmdr_AIUnitClass()
{
    ExportClass("cmdr_AIUnit", "Unit AI Commander.", (RuntimeCategory)1001, 0);
}

static cmdr_AIUnitClass s_AIUnitClass;

// FUNCTION: SH3SIM 0x1001ddc0 cmdr_AIUnit::GetClassID
// FUNCTION: SH3SIM 0x1001ddd0 cmdr_AIUnit::Clone
// FUNCTION: SH3SIM 0x1001de00 cmdr_AIUnitClass::CreateInstance
// FUNCTION: SH3SIM 0x1001deb0 ??_Gcmdr_AIUnit@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x1001dfe0 cmdr_AIUnit::CreateNet
// FUNCTION: SH3SIM 0x1001de30 ??0cmdr_AIUnit@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z
// FUNCTION: SH3SIM 0x1001df00 ??0cmdr_AIUnit@@QAE@AAV0@@Z

cmdr_AIUnit::cmdr_AIUnit(sRuntimeInstance **list, sObject *owner) : CSimLinked(list, owner)
{
    m_dHostile = 0;
    m_unused_9C = false;
    m_nScanMark = 0;
    m_pRecord = 0;
    m_nKind = 0;
    m_nAttackers = 0;
    m_List.m_nMember = (intptr_t)this;
    m_fSkill = 1.0f;
    m_fTerrainHeight = -500.0f;
}

cmdr_AIUnit::cmdr_AIUnit(cmdr_AIUnit &other) : CSimLinked(other)
{
    m_unused_9C = other.m_unused_9C;
    m_nScanMark = 0;
    m_pRecord = 0;
    m_nKind = other.m_nKind;
    m_List.m_nMember = (intptr_t)this;
    m_fSkill = other.m_fSkill;
    m_fTerrainHeight = -500.0f;
    m_dHostile = other.m_dHostile;
    m_nAttackers = other.m_nAttackers;
}

cmdr_AIUnit::~cmdr_AIUnit()
{
    if (m_pRecord)
        SimUnitCmdr(m_pRecord) = 0;
}

// FUNCTION: SH3SIM 0x1001dfd0
sRuntimeClass *cmdr_AIUnit::GetRuntimeClass()
{
    return &s_AIUnitClass;
}

// The kind of an AI group's units from the unit type ranges of the mission records.
inline int SimAIKind(int type)
{
    if (type >= 0 && type <= 4)
        return 2;
    if (type >= 5 && type <= 13)
        return 4;
    if (type >= 100 && type <= 104)
        return 3;
    if (type >= 200 && type <= 203)
        return 1;
    if (type >= 300 && type <= 306)
        return 5;
    if (type >= 400 && type <= 408)
        return 6;
    return 0;
}

// Binds the commander: finds the unit and its AI group (asked through SIMMSG_QUERYKIND), starts the
// unit's attached parts, registers in the commanders' list (s_p45988), and derives the unit kind
// from the group's unit type and the skill factor from the group's crew rating.
// FUNCTION: SH3SIM 0x1001e040
int cmdr_AIUnit::Init()
{
    if (!m_pGame || !AIHost())
        return 1;
    CSimController *unit = (CSimController *)m_Link.m_pTarget;
    if (!unit) {
        if (!FindController(0, 0xCFEBB343, 0x4B911073))
            return 1;
        unit = (CSimController *)m_Link.m_pTarget;
        if (!unit->m_bStarted) {
            unit->Action(0);
            if (!unit->m_bStarted)
                return 1;
        }
        m_pRecord = ((SSimFound *)unit->Message(SIMMSG_QUERYKIND, SIMMSG_IID_TARGET, 0))->m_p;
        if (!m_pRecord)
            return 1;
    }
    sObject *obj = (sObject *)unit->target;
    sRuntimeInstance *c;
    for (c = (sRuntimeInstance *)obj->renderControllers; c; c = (sRuntimeInstance *)c->next)
        if (c->IsKindOf(0x37C6BADA))
            ((sController *)c)->Action(0);
    for (c = obj->controllers; c; c = (sRuntimeInstance *)c->next)
        if (c->IsKindOf(0x37C6BADA))
            ((sController *)c)->Action(0);
    obj->UpdateMatrix(0);
    for (sObject *ch = obj->child; ch; ch = ch->sibling)
        ch->Action(0);
    SimUnitCmdr(m_pRecord) = this;
    m_List.Link((sAutoList **)&s_p45988);
    m_dHostile = 0;
    m_nKind = SimAIKind(m_pRecord->m_eType);
    float skill[5] = { 0.2f, 0.4f, 0.6f, 0.8f, 1.0f };
    unsigned int s = m_pRecord->m_nCrewRating;
    if (s >= 4)
        s = 4;
    m_fSkill = skill[s];
    m_nScanMark = 0;
    return 0;
}

// 0x2DD7AA02: leave the game (p1 passed to the AI manager).  0x2DD7AA03 (SIMMSG_AMMOHIT, p1 the
// round): a neutral unit hit by a round marks the shooter's commander hostile for 86400 s, unless
// both are in the same formation.
// FUNCTION: SH3SIM 0x1001e250
intptr_t cmdr_AIUnit::Message(int msg, uintptr_t p1, uintptr_t p2)
{
    switch (msg) {
    case 0x2DD7AA02:
        Leave(p1);
        break;
    case 0x2DD7AA03: {
        CUnit *g = m_pRecord;
        if (g && g->m_nSide == 0) {
            sRefTarget *u = ((CSimAmmo *)p1)->m_Link.m_pTarget;   // (the round's shooter)
            CUnit *o;
            cmdr_AIUnit *c;
            if (u && (o = ((obj_Hydro *)u)->m_p) != 0 && g != o && (c = SimUnitCmdr(o)) != 0) {
                if (c->Leader() != Leader())
                    c->m_dHostile = 86400.0;
            }
        }
        break;
    }
    case SIMMSG_AI_DIAG:                    // [Debug] AIAfterLoadLog: sh3.exe's sweep at the end of a load
        if (p1 == 0)
            SimAILoadLog("--- end of the load (after ReleaseSunkCommanders): every 3D unit's commander ---");
        SimAILoadLogCmdr("end of load", this);
        return 0;
    default:
        if (msg == SIMMSG_LINKDELETED) {
            if (OnLinkDeleted()) {
                Remove();
                DeleteMe();
            }
            return 0;
        }
    }
    return CSimLinked::Message(msg, p1, p2);
}

// The unit leaves AI control (sunk, removed): formation hand-over, the AI manager is told, the
// commander stops.
// FUNCTION: SH3SIM 0x1001e3a0
void cmdr_AIUnit::Leave(int p)
{
    if (m_bMaster) {
        LeaveFormation();
        if (m_bMaster)
            AIHost()->DetachFromGroup(m_pRecord);
        AIHost()->OnUnitDestroyed(m_pRecord, (sObject *)((sController *)m_Link.m_pTarget)->target, p);
    }
    m_List.Remove();
    SimUnitCmdr(m_pRecord) = 0;
    running = false;
}

// FUNCTION: SH3SIM 0x1001e410
void cmdr_AIUnit::LeaveFormation()
{
    if (!m_bMaster)
        return;
    CUnit *g = m_pRecord;
    CUnitGroup *f = g->m_pGroup;
    if (!f)
        return;
    if (f->m_pLeader && f->m_pLeader != g && SimUnitCmdr(f->m_pLeader) != this)
        return;
    if (!f)
        return;
    for (int i = 0; i < f->m_units.m_size; i++) {
        CUnit *o = f->m_units.m_data[i];
        if (o != g && SimUnitCmdr(o)) {
            AIHost()->SetGroupLeader(o);
            return;
        }
    }
    AIHost()->DisbandGroup(f);
}

// FUNCTION: SH3SIM 0x1001e380
void cmdr_AIUnit::LeaveGroup()
{
    if (m_bMaster)
        AIHost()->DetachFromGroup(m_pRecord);
}

// Advance the group to its next waypoint (or the waypoint's random branch: +0x28 the target,
// +0x2C the percentage), take over its speed (+0x20) and move the formation's other groups along.
// u is an enemy of me: the other side, or a neutral turned hostile (out of line here; AIFight.cpp
// inlines its own copy).   // our name
// FUNCTION: SH3SIM 0x1001e310
bool SimAIHostile(cmdr_AIUnit *me, cmdr_AIUnit *u)
{
    if (!u)
        return false;
    CUnit *g = u->m_pRecord;
    if (!g || SimUnitCmdr(g) != u)
        return false;
    int side = me->m_pRecord->m_nSide;
    return (g->m_nSide ^ side) == 3 || (side == 0 && u->m_dHostile != 0);
}

// FUNCTION: SH3SIM 0x1001e4a0
void cmdr_AIUnit::NextWaypoint()
{
    int i = m_pRecord->m_nCurWaypoint;
    CWaypoint *w = m_pRecord->m_waypoints.m_data[i];
    int n;
    if (w->m_nJumpTo >= 0 && (int)(100.0 * (Random32() * (1.0 / 4294967296.0))) < w->m_nJumpChance)
        n = w->m_nJumpTo;
    else
        n = i + 1;
    m_pRecord->m_nCurWaypoint = n;
    m_pRecord->m_fSpeed = w->m_fSpeed;
    AIHost()->OnWaypointReached(m_pRecord, i);
    CUnitGroup *f = m_pRecord->m_pGroup;
    if (f) {
        for (int k = 0; k < f->m_units.m_size; k++) {
            cmdr_AIUnit *c = SimUnitCmdr(f->m_units.m_data[k]);
            if (c && c != this) {
                AIHost()->OnWaypointReached(c->m_pRecord, i);
                c->m_pRecord->m_nCurWaypoint = m_pRecord->m_nCurWaypoint;
                c->m_pRecord->m_fSpeed = m_pRecord->m_fSpeed;
            }
        }
    }
}

// Per frame (master only): the hostility timer, the terrain height under the unit (m_fTerrainHeight), and the
// 25 km leash to the formation leader.
// FUNCTION: SH3SIM 0x1001e5a0
void cmdr_AIUnit::Update(float dt)
{
    if (!((CSimController *)m_Link.m_pTarget)->m_bMaster) {
        if (running && SimAILoadLogOn())        // [Debug] AIAfterLoadLog (AI-01 on x64)
            SimAILoadLogCmdr("STOPS ITSELF (unit not master)", this);
        running = false;
        return;
    }
    if (m_dHostile != 0.0 && (m_dHostile -= dt) < 0.0)
        m_dHostile = 0;
    CTerrain *world = m_pGame->m_terrain;
    if (world) {
        CTerrainTiles *t = world->m_tiles;
        if (t) {
            CEarthCoords pos;
            FromScene(&pos, ((CSimUnitBase *)m_Link.m_pTarget)->m_Frame.t);
            m_fTerrainHeight = t->GetHeight(pos.m_dX, pos.m_dZ);
        }
    }
    cmdr_AIUnit *lead = Leader();
    if (lead && lead != this) {
        float *a = ((CSimUnitBase *)lead->m_Link.m_pTarget)->m_Frame.t;
        float *b = ((CSimUnitBase *)m_Link.m_pTarget)->m_Frame.t;
        float d[3] = { a[0] - b[0], a[1] - b[1], a[2] - b[2] };
        if (d[2] * d[2] + d[0] * d[0] + d[1] * d[1] > 625000000.0f)
            LeaveGroup();
    }
}
