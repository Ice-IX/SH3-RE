// AIUnit.cpp - cmdr_AIUnit, the base of the AI commanders (FITTED file name; the runtime class
// name "cmdr_AIUnit" and its description are attested).  TU 20 of the map in re/docs/sh3sim.md:
// 0x1001ddc0-0x1001e6ff.  Member names FITTED (Sim/AICmdr.h).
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
    m_b9C = false;
    m_nA0 = 0;
    m_pGroup = 0;
    m_nKind = 0;
    m_nD0 = 0;
    m_List.m_nC = (int)this;
    m_fSkill = 1.0f;
    m_fC0 = -500.0f;
}

cmdr_AIUnit::cmdr_AIUnit(cmdr_AIUnit &other) : CSimLinked(other)
{
    m_b9C = other.m_b9C;
    m_nA0 = 0;
    m_pGroup = 0;
    m_nKind = other.m_nKind;
    m_List.m_nC = (int)this;
    m_fSkill = other.m_fSkill;
    m_fC0 = -500.0f;
    m_dHostile = other.m_dHostile;
    m_nD0 = other.m_nD0;
}

cmdr_AIUnit::~cmdr_AIUnit()
{
    if (m_pGroup)
        m_pGroup->m_pCmdr = 0;
}

// FUNCTION: SH3SIM 0x1001dfd0
sRuntimeClass *cmdr_AIUnit::GetRuntimeClass()
{
    return &s_AIUnitClass;
}

// The kind of an AI group's units from the unit type ranges of the mission records.   // FITTED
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
        m_pGroup = *(SAIGroup **)unit->Message(SIMMSG_QUERYKIND, 0x4B911073, 0);
        if (!m_pGroup)
            return 1;
    }
    sObject *obj = (sObject *)unit->target;
    sRuntimeInstance *c;
    for (c = (sRuntimeInstance *)obj->_unk_0xa0; c; c = (sRuntimeInstance *)c->next)
        if (c->IsKindOf(0x37C6BADA))
            ((sController *)c)->Action(0);
    for (c = obj->controllers; c; c = (sRuntimeInstance *)c->next)
        if (c->IsKindOf(0x37C6BADA))
            ((sController *)c)->Action(0);
    obj->UpdateMatrix(0);
    for (sObject *ch = obj->child; ch; ch = ch->sibling)
        ch->Action(0);
    m_pGroup->m_pCmdr = this;
    m_List.Link((sAutoList **)&s_p45988);
    m_dHostile = 0;
    m_nKind = SimAIKind(m_pGroup->m_nType);
    float skill[5] = { 0.2f, 0.4f, 0.6f, 0.8f, 1.0f };
    unsigned int s = m_pGroup->m_nSkill;
    if (s >= 4)
        s = 4;
    m_fSkill = skill[s];
    m_nA0 = 0;
    return 0;
}

// 0x2DD7AA02: leave the game (p1 passed to the AI manager).  0x2DD7AA03 (SIMMSG_AMMOHIT, p1 the
// round): a neutral unit hit by a round marks the shooter's commander hostile for 86400 s, unless
// both are in the same formation.
// FUNCTION: SH3SIM 0x1001e250
int cmdr_AIUnit::Message(int msg, unsigned int p1, unsigned int p2)
{
    switch (msg) {
    case 0x2DD7AA02:
        Leave(p1);
        break;
    case 0x2DD7AA03: {
        SAIGroup *g = m_pGroup;
        if (g && g->m_nSide == 0) {
            sRefTarget *u = ((cmdr_AIUnit *)p1)->m_Link.m_pTarget;
            SAIGroup *o;
            cmdr_AIUnit *c;
            if (u && (o = *(SAIGroup **)((char *)u + 0x130)) != 0 && g != o && (c = o->m_pCmdr) != 0) {
                if (c->Leader() != Leader())
                    c->m_dHostile = 86400.0;
            }
        }
        break;
    }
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
            AIHost()->Leave(m_pGroup);
        AIHost()->Detach(m_pGroup, *(int *)((char *)m_Link.m_pTarget + 0x2c), p);
    }
    m_List.Remove();
    m_pGroup->m_pCmdr = 0;
    running = false;
}

// FUNCTION: SH3SIM 0x1001e410
void cmdr_AIUnit::LeaveFormation()
{
    if (!m_bMaster)
        return;
    SAIGroup *g = m_pGroup;
    SAIFormation *f = g->m_pFormation;
    if (!f)
        return;
    if (f->m_pLeader && f->m_pLeader != g && f->m_pLeader->m_pCmdr != this)
        return;
    if (!f)
        return;
    for (int i = 0; i < f->m_nGroups; i++) {
        SAIGroup *o = f->m_ppGroups[i];
        if (o != g && o->m_pCmdr) {
            AIHost()->Promote(f->m_ppGroups[i]);
            return;
        }
    }
    AIHost()->Disband(f);
}

// The terrain of the game (CGameSim + 0x79c, its +8).   // FITTED view
struct CSimTerrain
{
    virtual void v0();
    virtual float Height(double x, double z);                              // 1
};

// FUNCTION: SH3SIM 0x1001e380
void cmdr_AIUnit::LeaveGroup()
{
    if (m_bMaster)
        AIHost()->Leave(m_pGroup);
}

// Advance the group to its next waypoint (or the waypoint's random branch: +0x28 the target,
// +0x2C the percentage), take over its speed (+0x20) and move the formation's other groups along.
// u is an enemy of me: the other side, or a neutral turned hostile (out of line here; AIFight.cpp
// inlines its own copy).   // FITTED name
// FUNCTION: SH3SIM 0x1001e310
bool SimAIHostile(cmdr_AIUnit *me, cmdr_AIUnit *u)
{
    if (!u)
        return false;
    SAIGroup *g = u->m_pGroup;
    if (!g || g->m_pCmdr != u)
        return false;
    int side = me->m_pGroup->m_nSide;
    return (g->m_nSide ^ side) == 3 || (side == 0 && u->m_dHostile != 0);
}

// FUNCTION: SH3SIM 0x1001e4a0
void cmdr_AIUnit::NextWaypoint()
{
    int i = m_pGroup->m_nWaypoint;
    char *w = (char *)m_pGroup->m_ppWaypoints[i];
    int n;
    if (*(int *)(w + 0x28) >= 0 && (int)(100.0 * (Random32() * (1.0 / 4294967296.0))) < *(int *)(w + 0x2C))
        n = *(int *)(w + 0x28);
    else
        n = i + 1;
    m_pGroup->m_nWaypoint = n;
    m_pGroup->m_n7C = *(int *)(w + 0x20);
    AIHost()->SetWaypoint(m_pGroup, i);
    SAIFormation *f = m_pGroup->m_pFormation;
    if (f) {
        for (int k = 0; k < f->m_nGroups; k++) {
            cmdr_AIUnit *c = f->m_ppGroups[k]->m_pCmdr;
            if (c && c != this) {
                AIHost()->SetWaypoint(c->m_pGroup, i);
                c->m_pGroup->m_nWaypoint = m_pGroup->m_nWaypoint;
                c->m_pGroup->m_n7C = m_pGroup->m_n7C;
            }
        }
    }
}

// Per frame (master only): the hostility timer, the terrain height under the unit (m_fC0), and the
// 25 km leash to the formation leader.
// FUNCTION: SH3SIM 0x1001e5a0
void cmdr_AIUnit::Update(float dt)
{
    if (!((CSimController *)m_Link.m_pTarget)->m_bMaster) {
        running = false;
        return;
    }
    if (m_dHostile != 0.0 && (m_dHostile -= dt) < 0.0)
        m_dHostile = 0;
    void *world = *(void **)((char *)m_pGame + 0x79c);
    if (world) {
        CSimTerrain *t = *(CSimTerrain **)((char *)world + 8);
        if (t) {
            CSimNetPos pos;
            FromScene((SSimPos *)&pos, ((CSimUnitBase *)m_Link.m_pTarget)->m_Frame.t);
            m_fC0 = t->Height(pos.m_d8, pos.m_d10);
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
