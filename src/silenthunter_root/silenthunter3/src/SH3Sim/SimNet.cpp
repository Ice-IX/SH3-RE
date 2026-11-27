// SimNet.cpp - TU 30 of SH3Sim.act (0x10027170-0x1002e45f, code only: no runtime class, no
// initializer): the network controllers.  FITTED file name; class and member names FITTED
// (re/docs/sh3sim.md, "SimNet.cpp").
//
// CSimNetCtl (Sim.h) is a controller of the controller it serves (it sits in that controller's
// own controllers list), a message with a registered ID (CSimObjMsg) and a save/load object.
// The derived per-unit net classes (0x10027170-0x1002cd8f, the large Serialize functions on the
// stream helpers 0x100243f0..) are not written yet.
//
// The replication model (multiplayer; SH3Sim.act): every simulated object has one master
// machine (CSimController::m_bMaster).  The master's net side posts state messages: a
// position message on a long period (4-5 s, SimNetSetup) plus a burst of short-period resends
// (m_n24 = 3 or 6) whenever an order changes noticeably (rudder > 3 deg, shaft rate > 60 deg/s,
// ordered depth > 5 m, airplane speed > 5 kt, ...).  A remote copy runs the same physics; on a
// position message it takes the master's state, simulates it forward by the message's age,
// and blends the difference to its own state in over about a second (CSimUnitNet::Action) so
// the object does not jump.  SerializeState is the full state for a joining machine / save.
// Messages older than the last one applied are ignored (m_f28 holds the last post time).
#include "Sim.h"
#include "SimUnitNet.h"
#include "Amun.h"
#include "SimMath.h"
#include "Hydro.h"
#include "Turret.h"
#include "SimSer.h"
#include <math.h>
#include "../Stability/Stability.h"
// ---------------------------------------------------------------- CSimNetCtl
// FUNCTION: SH3SIM 0x1002cd90
unsigned int CSimNetCtl::GetClassID()
{
    return SIMNETCTL_CLASSID;
}

// The resend timer of a periodic message (message esi, dt on the stack): true when it is due.
// A burst (m_n24 > 0) uses the short period; its last send restarts the long one at a random
// phase.   // FITTED name; FITTED __stdcall: the original pops dt itself (ret 4, an LTCG custom
// convention of a helper with 8+ callers); our link has three callers and would make it cdecl.
// FUNCTION: SH3SIM 0x1002cda0
bool __stdcall SimNetDue(CSimMsg *m, float dt)
{
    int n = m->m_n24;
    float period = n > 0 ? m->m_f30 : m->m_f2C;
    if ((m->m_f28 += dt) >= period) {
        m->m_f28 = n > 0 && (m->m_n24 = n - 1) <= 0 ? SimRandom(0, m->m_f2C) : 0.0f;
        return true;
    }
    return false;
}

// FUNCTION: SH3SIM 0x1002ce00
CSimNetCtl::CSimNetCtl(CSimController *ctl) : sController((sRuntimeInstance **)&ctl->controllers)
{
    m_pCtl = ctl;
    target = ctl->target;
    _unk_0x34 = 0;
    _unk_0x38 = 0;
    running = true;
    ctl->m_pNet = this;
}

// The ID manager's lookup with the ID passed as one dword (IIDManager slot 21; SIDNet's copy
// ctor is an import SH3Sim does not use).   // FITTED view
struct CSimIDFind
{
    virtual void v0(); virtual void v1(); virtual void v2(); virtual void v3(); virtual void v4();
    virtual void v5(); virtual void v6(); virtual void v7(); virtual void v8(); virtual void v9();
    virtual void v10(); virtual void v11(); virtual void v12(); virtual void v13(); virtual void v14();
    virtual void v15(); virtual void v16(); virtual void v17(); virtual void v18(); virtual void v19();
    virtual void v20();
    virtual IBaseObject *FindObject(SSimID id);                            // 21
};

inline void SimSerFloats(CMsgStream *s, float *v, unsigned int n)        // FITTED (as SimNetEx.cpp)
{
    if (s->writing)
        SimWriteFloats(s, v, n);
    else
        SimReadFloats(s, v, n);
}

// A scene position as a geodetic CSimNetPos (stream eax, net on the stack, v edi, scaled bl).   // FITTED name
// FUNCTION: SH3SIM 0x1002ce60
void SimSerPos(CMsgStream *s, CSimNetCtl *net, float *v, bool scaled)
{
    CSimNetPos p;
    if (s->writing) {
        if (scaled)
            net->m_pCtl->FromSceneScaled((SSimPos *)&p, v);
        else
            net->m_pCtl->FromScene((SSimPos *)&p, v);
    }
    SimSerDouble(s, &p.m_d10);
    SimSerDouble(s, &p.m_d8);
    SimSerInt(s, &p.m_n18);
    if (!s->writing) {
        if (scaled)
            net->m_pCtl->ToSceneScaled(v, (SSimPos *)&p);
        else
            net->m_pCtl->ToScene(v, (SSimPos *)&p);
    }
}

// The target's pose: position and angles (net ecx, controller eax, stream on the stack).   // FITTED name
// FUNCTION: SH3SIM 0x1002cf70
void SimSerPose(CSimNetCtl *net, CSimController *ctl, CMsgStream *s)
{
    sObject *obj = (sObject *)ctl->target;
    float a[3];
    SimSerPos(s, net, obj->local.t, true);
    if (s->writing)
        obj->local.ToRadAngles(a, (AxisMode)0);
    SimSerFloats(s, a, 3);
    if (!s->writing) {
        obj->local.SetRotation(a[0], a[1], a[2], (AxisMode)0);
        obj->local.flag = true;
        obj->UpdateMatrix(1);
    }
}

// The ammunition's link target as its net controller's ID, then the bool +0x9c (stream edi,
// controller on the stack).   // FITTED name
// FUNCTION: SH3SIM 0x1002d010
void SimSerLink(CMsgStream *s, CSimController *c)
{
    CSimAmmo *ctl = (CSimAmmo *)c;
    SSimID id;
    if (s->writing) {
        CSimController *t = (CSimController *)ctl->m_Link.m_pTarget;
        if (t && t->m_pNet) {
            id.id = t->m_pNet->m_ID.id;
            id.machine = t->m_pNet->m_ID.machine;
        }
        if (!s->error) {
            if (s->pos + 2 > s->size)
                s->error = true;
            else {
                unsigned char *p = s->buffer + s->pos;
                p[0] = (unsigned char)(id.id >> 8);
                p[1] = (unsigned char)id.id;
                s->pos += 2;
            }
        }
        if (!s->error) {
            if (s->pos + 1 > s->size)
                s->error = true;
            else {
                s->buffer[s->pos] = id.machine;
                s->pos++;
            }
        }
    } else {
        if (!s->error) {
            if (s->pos + 2 > s->size)
                s->error = true;
            else {
                unsigned short x;
                memcpy(&x, s->buffer + s->pos, 2);
                ((unsigned char *)&id.id)[0] = (unsigned char)(x >> 8);
                ((unsigned char *)&id.id)[1] = (unsigned char)x;
                s->pos += 2;
            }
        }
        if (!s->error) {
            if (s->pos + 1 > s->size)
                s->error = true;
            else {
                id.machine = s->buffer[s->pos];
                s->pos++;
            }
        }
        if (id.id != 0xFFFF && id.machine != 0xFF) {
            CSimNetCtl *n = static_cast<CSimNetCtl *>(((CSimIDFind *)GetDefaultIDManager())->FindObject(id));
            if (n)
                ctl->m_Link.Set(n->m_pCtl);
        }
    }
    SimSerByte(s, (unsigned char *)&ctl->m_b9C);
}

// Switches the network sides of obj's whole sub-tree on (create 1) or off (0) with this
// controller's master flag, in this net object's world (SIMMSG_SETNET, Sim.cpp).
// FUNCTION: SH3SIM 0x1002d170
void CSimNetCtl::Send(sRefTarget *obj, int create, unsigned int id)
{
    unsigned char a[2];
    unsigned char world = GetDefaultIDManager()->SetCrtWorld(m_ID.machine);
    a[0] = m_pCtl->m_bMaster;
    a[1] = (unsigned char)create;
    SimMessageAll(obj, SIMMSG_SETNET, (unsigned int)a, 0, id);
    GetDefaultIDManager()->SetCrtWorld(world);
}

// Controller messages reach the net side as send requests, master side only; received net
// messages are applied on the other machines only (HandleMessage), starting the controller
// first if needed.
// FUNCTION: SH3SIM 0x1002d1e0
int CSimNetCtl::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (m_pCtl->m_bMaster)
        return SendNetMessage(msg, p1, p2);
    return 0;
}

// FUNCTION: SH3SIM 0x1002d200
bool CSimNetCtl::HandleMessage(IBaseObject *sender)
{
    if (!m_pCtl->m_bMaster && (m_pCtl->m_bStarted || !((CSimMsg *)sender)->m_b34 || Start()))
        OnNetMessage((CSimMsg *)sender);
    return true;
}

// FUNCTION: SH3SIM 0x1002d240
int CSimNetCtl::SendNetMessage(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == 0x96C) {
        sObjDestroyMsg *m = new sObjDestroyMsg(false);
        m->m_b38 = p1 != 0;
        SSimID id = m_ID;
        m->m_To.id = id.id;
        m->m_To.machine = id.machine;
        GetDefaultMessenger()->Post(m, 0, 0);
        return 1;
    }
    return 0;
}

// FUNCTION: SH3SIM 0x1002d2e0
int CSimNetCtl::OnNetMessage(CSimMsg *msg)
{
    if (msg->GetObjectType() == 0x96C) {
        sObject *obj = (sObject *)target;
        bool detach = ((sObjDestroyMsg *)msg)->m_b38 && m_pCtl->m_bStarted;
        Send(obj, 0, 0);
        if (obj->parent) {
            if (detach)
                CSimController::SimDetach(obj, obj->parent);
            obj->parent->RemoveChild(obj, false, true);
        } else
            obj->DeleteMe();
        return 1;
    }
    return 0;
}

// FUNCTION: SH3SIM 0x1002d370
void *CSimNetCtl::GetInterface(unsigned int iid, unsigned short role)
{
    if (iid == 0xDC4D7B64)
        return (ISaveLoad *)this;
    return CMessage::GetInterface(iid, role);
}

// FUNCTION: SH3SIM 0x1002d3a0
void CSimNetCtl::ConfigObject(unsigned int cfg)
{
    if (m_pCtl) {
        unsigned char a[2];
        a[0] = cfg == 0;
        a[1] = 1;
        m_pCtl->Message(SIMMSG_SETNET, (unsigned int)a, 0);
    }
}

// FUNCTION: SH3SIM 0x1002d3d0
int CSimNetCtl::InstantSave(IMessenger *messenger, char const *const file, char const *const name)
{
    if (m_pCtl->m_bStarted)
        messenger->Post(this, 0, 0);
    return 1;
}

// A sized block of the stream: a placeholder dword for its length (returns the block's start) ...
// (stream edx).   // FITTED name
__forceinline unsigned int SimBlockBeginI(CMsgStream *s)
{
    unsigned int start = s->pos;
    SimPutInt(s, 0);
    return start;
}

// ... and its end: the length from start is written into the placeholder (stream ecx, start edi).
// FITTED name
__forceinline unsigned int SimBlockEndI(CMsgStream *s, unsigned int start)
{
    unsigned int end = s->pos;
    unsigned int n = end - start;
    s->pos = start;
    SimPutInt(s, n);
    s->pos = end;
    return end;
}

// FUNCTION: SH3SIM 0x1002d400
__declspec(noinline) unsigned int SimBlockBegin(CMsgStream *s)          // FITTED noinline (out of line in the original, 2 callers; the third call is inline)
{
    return SimBlockBeginI(s);
}

// FUNCTION: SH3SIM 0x1002d440
__declspec(noinline) unsigned int SimBlockEnd(CMsgStream *s, unsigned int start)   // FITTED noinline (as SimBlockBegin)
{
    return SimBlockEndI(s, start);
}

// FUNCTION: SH3SIM 0x1002d4a0
bool CSimNetCtl::Start()
{
    if (!m_pCtl->m_bStarted) {
        running = false;
        ((sRefTarget *)m_pCtl->target)->Action(0);
        if (!m_pCtl->m_bStarted)
            ((sRefTarget *)m_pCtl->target)->Action(0);
        running = true;
    }
    return m_pCtl->m_bStarted;
}

// FUNCTION: SH3SIM 0x1002d4f0
void CSimNetCtl::Serialize(CMsgStream *s)
{
    if (s->writing) {
        if (!s->error) {
            if (s->pos + 4 > s->size)
                s->error = true;
            else {
                unsigned char *p = s->buffer + s->pos;
                p[0] = (unsigned char)(SIMCONTROLLER_CLASSID >> 24);
                p[1] = (unsigned char)(SIMCONTROLLER_CLASSID >> 16);
                p[2] = (unsigned char)(SIMCONTROLLER_CLASSID >> 8);
                p[3] = (unsigned char)SIMCONTROLLER_CLASSID;
                s->pos += 4;
            }
        }
        SerializeState(s);
    } else if (Start()) {
        unsigned int id;
        SimReadInt(s, &id);
        if (id == SIMCONTROLLER_CLASSID)
            SerializeState(s);
    }
}

// ---------------------------------------------------------------- CSimManNet
// FUNCTION: SH3SIM 0x1002d580
void CSimManNet::Refresh()
{
    m_n84 = 0;
}

// FUNCTION: SH3SIM 0x1002d590
int CSimManNet::InstantSave(IMessenger *messenger, char const *const file, char const *const name)
{
    m_n84 = (int)m_pCtl->m_pGame->World()->child;
    return CSimNetCtl::InstantSave(messenger, file, name);
}

// The out-of-line stream helpers of SimNetEx.cpp's object (FITTED names).
bool SimWriteInt(CMsgStream *s, unsigned int x);                         // 0x100255b0
bool SimPutIntV(CMsgStream *s, unsigned int x);                          // 0x100245e0
bool SimReadByte(CMsgStream *s, unsigned char *v);                       // 0x10024630
bool SimWriteByte(CMsgStream *s, unsigned char x);                       // 0x10024670

#define SHELL_CLASSID           0x2F9CF7DC          // (Shell.cpp)

// amun_Shell's members (Shell.cpp).   // FITTED view
class CSimShellView : public CSimAmmo
{
public:
    sObject *m_pA8, *m_pAC, *m_pB0, *m_pB4; // +0xA8
    float    m_fRange;                      // +0xB8
    float    m_fBC;                         // +0xBC
    float    m_vC0[3];                      // +0xC0
};

// A launcher of the unit that holds depth charges (wpn_DCRack in the unit's list +0x330: the charge
// object +0xB0; wpn_KGun in the list +0x334: +0xAC), with its slots (8 bytes, the charge first).   // FITTED view
struct SSimDCSlot
{
    sObject *m_pObj;
    int      m_n4;
};
struct SSimDCLauncher
{
    char        _0[0xac];
    sObject    *m_pAC;                      // +0xAC
    sObject    *m_pB0;                      // +0xB0
    int         m_nSlots;                   // +0xB4
    SSimDCSlot *m_pSlots;                   // +0xB8
};
#define SIM_UNIT_LIST(u, k) (*(SSimAutoList **)((char *)(u) + 0x330 + 4 * (k)))     // FITTED view

// SimFindCtl without the recursion, inlined here (Sim.cpp keeps its out-of-line copy).   // FITTED
__forceinline sRuntimeInstance *SimFindCtlHere(sObject *obj, unsigned int id)
{
    if (obj) {
        sRuntimeInstance *c;
        for (c = (sRuntimeInstance *)obj->_unk_0xa0; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
        for (c = obj->controllers; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
    }
    return 0;
}

// A copy of an ammunition prototype in the world, at the world's origin.   // FITTED
__forceinline sObject *SimSpawnAmmo(sObject *proto, sObject *world)
{
    sObject *o = (sObject *)proto->Clone();
    o->RecCloneSubHierarchy(proto);
    o->ChangeParent(world, false);
    o->local.t[0] = 0;
    o->local.t[1] = 0;
    o->local.t[2] = 0;
    o->local.flag = true;
    o->UpdateMatrix(1);
    return o;
}

// The flying ammunition of the world (shells and depth charges), one sized block per round:
// written from the world's child m_n84 on (set by InstantSave) until the message is nearly full
// (flag 0x800: continued in the next message); read back as copies of the registered prototypes.
// FUNCTION: SH3SIM 0x1002d5e0
void CSimManNet::SerializeState(CMsgStream *s)
{
    if (s->writing) {
        unsigned int start = SimBlockBeginI(s);
        for (; m_n84; m_n84 = (int)((sObject *)m_n84)->sibling) {
            CSimAmmo *c = (CSimAmmo *)SimFindCtlHere((sObject *)m_n84, SIMCONTROLLER_CLASSID);
            if (c && c->m_bStarted && !c->m_pNet) {
                if (s->size - s->pos < 0x96) {
                    SetFlags(0x800);
                    break;
                }
                unsigned int b;
                switch (c->GetClassID()) {
                case SHELL_CLASSID: {
                    CSimShellView *a = (CSimShellView *)c;
                    STAB_DO(if ((unsigned int)a->GetSlot() >= SIMAMMO_SLOTS) continue)   // SIM-110: a round of a prototype without a slot (table full): no block (a reader would resolve slot 1024 past the table)
                    b = SimBlockBegin(s);
                    SimWriteInt(s, SHELL_CLASSID);
                    SimWriteInt(s, a->GetSlot());
                    SimWriteByte(s, a->m_bMaster);
                    SimSerPose(this, a, s);
                    SimSerLink(s, a);
                    SimPutIntV(s, *(unsigned int *)&a->m_fRange);
                    SimPutIntV(s, *(unsigned int *)&a->m_fBC);
                    SimWriteFloats(s, a->m_vC0, 3);
                    break;
                }
                case DEPTHCHARGE_CLASSID: {
                    amun_DepthCharge *a = (amun_DepthCharge *)c;
                    STAB_DO(if ((unsigned int)a->GetSlot() >= SIMAMMO_SLOTS) continue)   // SIM-110: a round of a prototype without a slot (table full): no block (a reader would resolve slot 1024 past the table)
                    b = SimBlockBegin(s);
                    SimWriteInt(s, DEPTHCHARGE_CLASSID);
                    SimWriteInt(s, a->GetSlot());
                    SimWriteByte(s, a->m_bMaster);
                    SimSerPose(this, a, s);
                    SimSerLink(s, a);
                    SimPutIntV(s, *(unsigned int *)&a->m_fFallSpeed);
                    SimPutIntV(s, *(unsigned int *)&a->m_fAC);
                    SimPutIntV(s, *(unsigned int *)&a->m_fDetonateDepth);
                    SimPutIntV(s, *(unsigned int *)&a->m_fPrecision);
                    SimPutIntV(s, *(unsigned int *)&a->m_fRange);
                    SimPutIntV(s, *(unsigned int *)&a->m_fImpulse);
                    SimWriteFloats(s, a->m_vVel, 3);
                    SimWriteFloats(s, a->m_vE0, 3);
                    SimWriteByte(s, a->m_bEC);
                    break;
                }
                default:
                    continue;
                }
                SimBlockEnd(s, b);
            }
        }
        SimBlockEndI(s, start);
    } else {
        unsigned int start = s->pos;
        unsigned int len;
        SimReadInt(s, &len);
        len += start;
        unsigned int pos = start + 4;
        if (pos < len) {
            do {
                unsigned int size, id;
                SimGetIntI(s, &size);
                SimGetIntI(s, &id); STAB_DO(if (s->error || size < 8 || size > len - pos) break)   // SIM-105: a zero / bad block size
                switch (id) {
                case SHELL_CLASSID: {
                    unsigned int slot;
                    SimGetIntI(s, &slot);
                    CSimAmmo *a = STAB_SEL(slot < 1024 ? (CSimAmmo *)m_pCtl->Get44988(slot) : 0, (CSimAmmo *)m_pCtl->Get44988(slot));   // SIM-105 / SIM-110
                    if (a && a->GetClassID() == SHELL_CLASSID) {
                        sObject *world = m_pCtl->m_pGame->World();
                        sObject *proto = (sObject *)a->target;
                        if (proto) {
                            sObject *o = SimSpawnAmmo(proto, world);
                            o->Action(0);
                            CSimShellView *c = (CSimShellView *)SimFindCtl(o, SHELL_CLASSID, 0); STAB_DO(if (!c) break)   // SIM-105
                            SimReadByte(s, (unsigned char *)&c->m_bMaster);
                            SimSerPose(this, c, s);
                            SimSerLink(s, c);
                            SimReadInt(s, &c->m_fRange);
                            SimReadInt(s, &c->m_fBC);
                            SimReadFloats(s, c->m_vC0, 3);
                        }
                    }
                    break;
                }
                case DEPTHCHARGE_CLASSID: {
                    unsigned int slot;
                    SimReadInt(s, &slot);
                    CSimAmmo *a = STAB_SEL(slot < 1024 ? (CSimAmmo *)m_pCtl->Get44988(slot) : 0, (CSimAmmo *)m_pCtl->Get44988(slot));   // SIM-105 / SIM-110
                    if (a && a->GetClassID() == DEPTHCHARGE_CLASSID) {
                        sObject *world = m_pCtl->m_pGame->World();
                        sObject *proto = (sObject *)a->target;
                        if (proto) {
                            sObject *o = SimSpawnAmmo(proto, world);
                            SimForAllCtls(o, SimRunCtls, 0, 0, true);
                            o->Action(0);
                            amun_DepthCharge *c = (amun_DepthCharge *)SimFindCtl(o, DEPTHCHARGE_CLASSID, 0); STAB_DO(if (!c) break)   // SIM-105
                            SimReadByte(s, (unsigned char *)&c->m_bMaster);
                            SimSerPose(this, c, s);
                            SimSerLink(s, c);
                            SimReadInt(s, &c->m_fFallSpeed);
                            SimReadInt(s, &c->m_fAC);
                            SimReadInt(s, &c->m_fDetonateDepth);
                            SimReadInt(s, &c->m_fPrecision);
                            SimReadInt(s, &c->m_fRange);
                            SimReadInt(s, &c->m_fImpulse);
                            SimReadFloats(s, c->m_vVel, 3);
                            SimReadFloats(s, c->m_vE0, 3);
                            SimReadByte(s, (unsigned char *)&c->m_bEC);
                            // the charge's launcher on the unit: its own charge object goes under the copy
                            sRefTarget *u = c->m_Link.m_pTarget;
                            if (u) {
                                sObject *f = 0;
                                SSimAutoList *l;
                                for (l = SIM_UNIT_LIST(u, 0); l && !f; l = (SSimAutoList *)l->next) {
                                    SSimDCLauncher *r = (SSimDCLauncher *)l->m_nC;
                                    int i;
                                    for (i = 0; i < r->m_nSlots; i++)
                                        if (r->m_pSlots[i].m_pObj == (sObject *)a->target)
                                            break;
                                    if (i < r->m_nSlots)
                                        f = r->m_pB0;
                                }
                                for (l = SIM_UNIT_LIST(u, 1); l && !f; l = (SSimAutoList *)l->next) {
                                    SSimDCLauncher *r = (SSimDCLauncher *)l->m_nC;
                                    int i;
                                    for (i = 0; i < r->m_nSlots; i++)
                                        if (r->m_pSlots[i].m_pObj == (sObject *)a->target)
                                            break;
                                    if (i < r->m_nSlots)
                                        f = r->m_pAC;
                                }
                                if (f) {
                                    sObject *x = (sObject *)f->Clone();
                                    x->RecCloneSubHierarchy(f);
                                    x->ChangeParent(o, false);
                                    x->UpdateMatrix(1);
                                    sRefTarget::DeleteList((sRefTarget **)&x->controllers);
                                    x->local.Init(true, true);
                                    o->UpdateMatrix(1);
                                }
                            }
                        }
                    }
                    break;
                }
                }
                pos += size;
                s->pos = pos;
            } while (pos < len);
        }
    }
}

// ---------------------------------------------------------------- the units' net classes (SimUnitNet.h)
// FUNCTION: SH3SIM 0x10027170
void CSimUnitNet::Refresh()
{
    SimNetSetup(&m_Pos, 4.0f, this);
    m_v110[0] = m_v110[1] = m_v110[2] = 0;
    m_v11C[0] = m_v11C[1] = m_v11C[2] = 0;
}

// The messenger's clock (IMessenger slot 7 returns the network time as a float).   // FITTED view (as SimNetEx.cpp)
struct CSimClock
{
    virtual void v0(); virtual void v1(); virtual void v2(); virtual void v3();
    virtual void v4(); virtual void v5(); virtual void v6();
    virtual float GetTime();                                               // 7
};

// Master: post the position message when due.  Remote copy: feed in the pending correction
// (m_v110 position, m_v11C rotation angles, from OnNetMessage) at a rate of min(dt, 1) of the
// remainder per frame - an exponential blend with a time constant of about one second.
// FUNCTION: SH3SIM 0x100271e0
void CSimUnitNet::Action(float dt)
{
    CSimUnitBase *u = (CSimUnitBase *)m_pCtl;
    if (u->m_bMaster) {
        if (SimNetDue(&m_Pos, dt)) {
            u->FromScene((SSimPos *)&m_Pos.m_Pos, u->m_Frame.t);
            u->m_Frame.T().ToRadAngles(m_Pos.m_v60, (AxisMode)0);
            m_Pos.m_v6C[0] = u->m_vP[0];
            m_Pos.m_v6C[1] = u->m_vP[1];
            m_Pos.m_v6C[2] = u->m_vP[2];
            m_Pos.m_v78[0] = u->m_vL[0];
            m_Pos.m_v78[1] = u->m_vL[1];
            m_Pos.m_v78[2] = u->m_vL[2];
            CSimTargetMsg *m = &m_Pos;
            SSimID id = m_ID;
            m->m_To.id = id.id;
            m->m_To.machine = id.machine;
            GetDefaultMessenger()->Post(m, 0, 0);
        }
        return;
    }
    float k = dt < 1.0f ? dt : 1.0f;
    float d[3];
    d[0] = k * m_v110[0];
    d[1] = k * m_v110[1];
    d[2] = k * m_v110[2];
    m_v110[0] -= d[0];
    m_v110[1] -= d[1];
    m_v110[2] -= d[2];
    u->m_Frame.t[0] += d[0];
    u->m_Frame.t[1] += d[1];
    u->m_Frame.t[2] += d[2];
    k = dt < 1.0f ? dt : 1.0f;
    d[0] = k * m_v11C[0];
    d[1] = k * m_v11C[1];
    d[2] = k * m_v11C[2];
    m_v11C[0] -= d[0];
    m_v11C[1] -= d[1];
    m_v11C[2] -= d[2];
    SSimFrame r;
    r.T().SetRotation(d[0], d[1], d[2], (AxisMode)0);
    MatrixProduct(u->m_Frame.r.m, r.r.m, u->m_Frame.r.m);
}

// A position from the master: put the body in the received state, integrate it over the
// message's age (network clock), keep the difference to the local state as the correction to
// blend in, and restore the local state.
// FUNCTION: SH3SIM 0x10027400
int CSimUnitNet::OnNetMessage(CSimMsg *msg)
{
    if (msg->GetObjectType() == 0x96D) {
        if (m_Pos.m_f28 <= m_Pos.m_TimePosted) {
            m_Pos.m_f28 = m_Pos.m_TimePosted;
            CSimUnitBase *u = (CSimUnitBase *)m_pCtl;
            SSimFrame old = u->m_Frame;
            u->ToScene(u->m_Frame.t, (SSimPos *)&m_Pos.m_Pos);
            u->m_Frame.T().SetRotation(m_Pos.m_v60[0], m_Pos.m_v60[1], m_Pos.m_v60[2], (AxisMode)0);
            u->m_vP[0] = m_Pos.m_v6C[0];
            u->m_vP[1] = m_Pos.m_v6C[1];
            u->m_vP[2] = m_Pos.m_v6C[2];
            u->m_vL[0] = m_Pos.m_v78[0];
            u->m_vL[1] = m_Pos.m_v78[1];
            u->m_vL[2] = m_Pos.m_v78[2];
            float dt = ((CSimClock *)GetDefaultMessenger())->GetTime() - m_Pos.m_TimePosted;
            if (dt > 0.0005f)
                u->Update(dt);
            m_v110[0] = u->m_Frame.t[0] - old.t[0];
            m_v110[1] = u->m_Frame.t[1] - old.t[1];
            m_v110[2] = u->m_Frame.t[2] - old.t[2];
            MatrixProductWithTranspose(u->m_Frame.r.m, u->m_Frame.r.m, old.r.m);
            u->m_Frame.T().ToRadAngles(m_v11C, (AxisMode)0);
            u->m_Frame = old;
            u->ToTarget(false);
        }
        return 1;
    }
    return CSimNetCtl::OnNetMessage(msg);
}

// FUNCTION: SH3SIM 0x100275d0 CSimUnitNet::SerializeState
void CSimUnitNet::SerializeState(CMsgStream *s)
{
    CSimUnitBase *u = (CSimUnitBase *)m_pCtl;
    float a[3];
    SimSerPos(s, this, u->m_Frame.t, false);
    if (s->writing)
        u->m_Frame.T().ToRadAngles(a, (AxisMode)0);
    SimSerFloats(s, a, 3);
    if (!s->writing)
        u->m_Frame.T().SetRotation(a[0], a[1], a[2], (AxisMode)0);
    SimSerFloats(s, u->m_vP, 3);
    SimSerFloats(s, u->m_vL, 3);
    if (!s->writing) {
        m_v110[0] = m_v110[1] = m_v110[2] = 0;
        m_v11C[0] = m_v11C[1] = m_v11C[2] = 0;
    }
}

// FUNCTION: SH3SIM 0x100276e0
void CSimHydroNet::Refresh()
{
    SimNetSetup(&m_Hydro, 0.25f, this);
}

// FUNCTION: SH3SIM 0x10027720
void CSimHydroNet::Action(float dt)
{
    CSimUnitNet:: Action(dt);           // (P10: the space keeps ltcgmatch from taking this call for a definition)
    obj_Hydro *h = (obj_Hydro *)m_pCtl;
    if (h->m_bMaster) {
        if (fabs(m_Hydro.m_f40 - h->m_f17C) > h->m_f17C * 0.01f)
            m_Hydro.m_n24 = 3;
        if (m_Hydro.m_n24 && SimNetDue(&m_Hydro, dt)) {
            m_Hydro.m_f40 = h->m_f17C;
            SimNetPost(this, &m_Hydro);
        }
    }
}

// FUNCTION: SH3SIM 0x100277a0
int CSimHydroNet::OnNetMessage(CSimMsg *msg)
{
    if (msg->GetObjectType() == 0x96E) {
        if (m_Hydro.m_f28 <= m_Hydro.m_TimePosted) {
            m_Hydro.m_f28 = m_Hydro.m_TimePosted;
            ((obj_Hydro *)m_pCtl)->m_f17C = ((sHydroStatMsg *)msg)->m_f40;
        }
        return 1;
    }
    return CSimUnitNet::OnNetMessage(msg);
}

// FUNCTION: SH3SIM 0x10027800
void CSimHydroNet::SerializeState(CMsgStream *s)
{
    CSimUnitNet:: SerializeState(s);    // (P10: the space keeps ltcgmatch from taking this call for a definition)
    SimSerInt(s, &((obj_Hydro *)m_pCtl)->m_f17C);
}

// FUNCTION: SH3SIM 0x10027830
void CSimShipNet::Refresh()
{
    SimNetSetup(&m_Pos, 5.0f, this);
    SimNetSetup(&m_Cmd, 5.0f, this);
    *(char *)&m_Cmd.m_b44 = (char)((unit_Ship *)m_pCtl)->m_nRecs;
}

// FUNCTION: SH3SIM 0x100278c0
void CSimShipNet::Action(float dt)
{
    CSimHydroNet:: Action(dt);          // (P10: the space keeps ltcgmatch from taking this call for a definition)
    unit_Ship *u = (unit_Ship *)m_pCtl;
    if (u->m_bMaster && u->m_nRecs) {
        if (fabs(*(float *)&m_Cmd.m_n40 - *(float *)&u->m_2D4.m_n1C[1]) > 0.052359875f
            || fabs(*(float *)&m_Cmd.m_Data[0] - *(float *)&u->m_pRecs[0].m_nC) > 1.0471975f
            || u->m_pRecs[0].m_b1C != (m_Cmd.m_b45 & 1))
            m_Pos.m_n24 = m_Cmd.m_n24 = 6;
        CSimTargetMsg *m = &m_Cmd;
        if (SimNetDue(m, dt)) {
            m_Cmd.m_n40 = u->m_2D4.m_n1C[0];
            *(char *)&m_Cmd.m_b45 = 0;
            for (int i = 0; i < STAB_SEL(u->m_nRecs < 8 ? u->m_nRecs : 8, u->m_nRecs); i++) {   // SIM-107: the message holds 8 records
                m_Cmd.m_Data[i] = u->m_pRecs[i].m_nC;
                if (u->m_pRecs[i].m_b1C)
                    *(char *)&m_Cmd.m_b45 |= u->m_pRecs[i].m_b1C << i;
            }
            SSimID id = m_ID;
            m->m_To.id = id.id;
            m->m_To.machine = id.machine;
            GetDefaultMessenger()->Post(m, 0, 0);
        }
    }
}

// FUNCTION: SH3SIM 0x10027a10
int CSimShipNet::OnNetMessage(CSimMsg *msg)
{
    if (msg->GetObjectType() == 0x96F) {
        if (m_Cmd.m_f28 <= m_Cmd.m_TimePosted) {
            m_Cmd.m_f28 = m_Cmd.m_TimePosted;
            unit_Ship *u = (unit_Ship *)m_pCtl;
            u->m_2D4.m_n1C[0] = m_Cmd.m_n40;
            int bits = *(signed char *)&m_Cmd.m_b45;
            for (int i = 0; i < STAB_SEL(u->m_nRecs < 8 ? u->m_nRecs : 8, u->m_nRecs); i++) {   // SIM-107: the message holds 8 records
                u->m_pRecs[i].m_n8 = m_Cmd.m_Data[i];
                u->m_pRecs[i].m_b1C = (bits & 1) != 0;
                bits >>= 1;
            }
        }
        return 1;
    }
    return CSimHydroNet::OnNetMessage(msg);
}

// One of unit_Ship's records (stream esi, ship ebx, index eax).   // FITTED name
// FUNCTION: SH3SIM 0x10027ad0
void SimSerShipRec(CMsgStream *s, unit_Ship *u, int i)
{
    SShipRec *r = &u->m_pRecs[i];
    SimSerInt(s, &r->m_n0);
    SimSerInt(s, &r->m_n8);
    SimSerInt(s, &r->m_nC);
    SimSerInt(s, &r->m_n14);
    SimSerInt(s, &r->m_n18);
    SimSerByte(s, (unsigned char *)&r->m_b1C);
    unsigned char k;
    if (s->writing) {
        if (!r->m_pOwner)
            k = 0;
        else
            k = (r->m_pOwner != &u->m_300) + 1;
    }
    SimSerByte(s, &k);
    if (!s->writing) {
        if (!k) {
            r->m_pOwner = 0;
            return;
        }
        r->m_pOwner = k == 1 ? &u->m_300 : (SShip300 *)((char *)u + 0x370);
    }
}

// FUNCTION: SH3SIM 0x10027b80 CSimShipNet::SerializeState
void CSimShipNet::SerializeState(CMsgStream *s)
{
    CSimUnitNet:: SerializeState(s);    // (P10: the space keeps ltcgmatch from taking this call for a definition)
    SimSerInt(s, &((obj_Hydro *)m_pCtl)->m_f17C);
    unit_Ship *u = (unit_Ship *)m_pCtl;
    SimSerInt(s, &u->m_2D4.m_n1C[0]);
    SimSerInt(s, &u->m_2D4.m_n1C[1]);
    SimSerInt(s, &u->m_2D4.m_n1C[2]);
    SimSerInt(s, &u->m_2D4.m_n1C[3]);
    for (int i = 0; i < u->m_nRecs; i++)
        SimSerShipRec(s, u, i);
    SimSerIntI(s, &u->m_2B8.a);
}

// The base slots are empty (ICF-folded with the other empty `ret 4` functions, 0x1002f190; the
// folded copy sits in Extensible.cpp's range of the original).
// FUNCTION: SH3SIM 0x1002f190
void CSimNetCtl::Action(float)
{
}

void CSimNetCtl::SerializeState(CMsgStream *)
{
}

// The squared distance of two points.   // FITTED
inline float SimDist2(const float *a, const float *b)
{
    float x = a[0] - b[0];
    float y = a[1] - b[1];
    float z = a[2] - b[2];
    return x * x + y * y + z * z;
}

// What the airplane's net side reads of unit_Airplane (Airplane.cpp).   // FITTED view
struct SSimAirplaneView
{
    char  _0[0x3d8];
    float m_f3D8;                           // +0x3D8
    float m_f3DC;                           // +0x3DC
    float m_v3E0[3];                        // +0x3E0
};

// FUNCTION: SH3SIM 0x10027d30
void CSimAirplaneNet::Action(float dt)
{
    CSimHydroNet:: Action(dt);          // (P10: the space keeps ltcgmatch from taking this call for a definition)
    SSimAirplaneView *a = (SSimAirplaneView *)m_pCtl;
    if (m_pCtl->m_bMaster) {
        if (fabs(*(float *)&m_Cmd.m_n40 - a->m_f3D8) > 2.5749967f
            || fabs(*(float *)&m_Cmd.m_n44 - a->m_f3DC) > 5.0f
            || SimDist2(m_Cmd.m_v68, a->m_v3E0) > 100.0f)
            m_Pos.m_n24 = m_Cmd.m_n24 = 3;
        CSimTargetMsg *m = &m_Cmd;
        if (SimNetDue(m, dt)) {
            *(float *)&m_Cmd.m_n40 = a->m_f3D8;
            *(float *)&m_Cmd.m_n44 = a->m_f3DC;
            float *v = m_Cmd.m_v68;
            v[0] = a->m_v3E0[0];
            v[1] = a->m_v3E0[1];
            v[2] = a->m_v3E0[2];
            m_pCtl->FromScene((SSimPos *)&m_Cmd.m_Pos, v);
            SSimID id = m_ID;
            m->m_To.id = id.id;
            m->m_To.machine = id.machine;
            GetDefaultMessenger()->Post(m, 0, 0);
        }
    }
}

// FUNCTION: SH3SIM 0x10027e70
int CSimAirplaneNet::OnNetMessage(CSimMsg *msg)
{
    if (msg->GetObjectType() == 0x970) {
        if (m_Cmd.m_f28 <= m_Cmd.m_TimePosted) {
            m_Cmd.m_f28 = m_Cmd.m_TimePosted;
            CSimController *c = m_pCtl;
            SSimAirplaneView *a = (SSimAirplaneView *)c;
            a->m_f3D8 = *(float *)&m_Cmd.m_n40;
            a->m_f3DC = *(float *)&m_Cmd.m_n44;
            c->ToScene(a->m_v3E0, (SSimPos *)&m_Cmd.m_Pos);
        }
        return 1;
    }
    return CSimHydroNet::OnNetMessage(msg);
}

// The ship's state (as CSimShipNet's), the three wings' angles and rates (SAirWing +0x1C..+0x28 of
// +0x34C), the commanded values and the commanded position.   // FITTED raw offsets (unit_Airplane)
// FUNCTION: SH3SIM 0x10027f30
void CSimAirplaneNet::SerializeState(CMsgStream *s)
{
    CSimHydroNet:: SerializeState(s);   // (P10: the space keeps ltcgmatch from taking this call for a definition)
    unit_Ship *u = (unit_Ship *)m_pCtl;
    SimSerInt(s, &u->m_2D4.m_n1C[0]);
    SimSerInt(s, &u->m_2D4.m_n1C[1]);
    SimSerInt(s, &u->m_2D4.m_n1C[2]);
    SimSerInt(s, &u->m_2D4.m_n1C[3]);
    for (int i = 0; i < u->m_nRecs; i++)
        SimSerShipRec(s, u, i);
    SimSerIntI(s, &u->m_2B8.a);
    SAirWing *w = (SAirWing *)((char *)u + 0x34c);
    for (int j = 0; j < 3; j++) {
        SimSerIntI(s, &w[j].m_fAngle);
        SimSerIntI(s, &w[j].m_f20[0]);
        SimSerIntI(s, &w[j].m_f20[1]);
        SimSerIntI(s, &w[j].m_f20[2]);
    }
    SSimAirplaneView *a = (SSimAirplaneView *)u;
    SimSerIntI(s, &a->m_f3D8);
    SimSerIntI(s, &a->m_f3DC);
    SimSerPosI(s, u, a->m_v3E0);
}

// What the submarine's net side reads of unit_Submarine (Submarine.cpp).   // FITTED view
struct SSimSubDepth
{
    int  _0, _4;
    int  m_n8;                              // +0x08
    int  m_nC;                              // +0x0C
    bool m_b10;                             // +0x10
};
struct SSimSubView
{
    char         _0[0x418];
    float        m_f418;                    // +0x418
    SSimSubDepth m_41C;                     // +0x41C
    SSimSubDepth m_430;                     // +0x430
};

// FUNCTION: SH3SIM 0x100287a0
void CSimSubNet::Refresh()
{
    SimNetSetup(&m_Depth, 5.0f, this);
}

// FUNCTION: SH3SIM 0x100287e0
void CSimSubNet::Action(float dt)
{
    CSimShipNet:: Action(dt);           // (P10: the space keeps ltcgmatch from taking this call for a definition)
    SSimSubView *u = (SSimSubView *)m_pCtl;
    if (m_pCtl->m_bMaster) {
        if (fabs(*(float *)&m_Depth.m_n40 - u->m_f418) > 5.0f)
            m_Depth.m_n24 = 3;
        CSimTargetMsg *m = &m_Depth;
        if (SimNetDue(m, dt)) {
            *(float *)&m_Depth.m_n40 = u->m_f418;
            m_Depth.m_n44 = u->m_41C.m_n8;
            m_Depth.m_n4C = u->m_41C.m_nC;
            m_Depth.m_b54 = u->m_41C.m_b10;
            m_Depth.m_n48 = u->m_430.m_n8;
            m_Depth.m_n50 = u->m_430.m_nC;
            m_Depth.m_b55 = u->m_430.m_b10;
            SSimID id = m_ID;
            m->m_To.id = id.id;
            m->m_To.machine = id.machine;
            GetDefaultMessenger()->Post(m, 0, 0);
        }
    }
}

// FUNCTION: SH3SIM 0x100288d0
int CSimSubNet::OnNetMessage(CSimMsg *msg)
{
    if (msg->GetObjectType() == 0x971) {
        if (m_Depth.m_f28 <= m_Depth.m_TimePosted) {
            m_Depth.m_f28 = m_Depth.m_TimePosted;
            SSimSubView *u = (SSimSubView *)m_pCtl;
            u->m_f418 = *(float *)&m_Depth.m_n40;
            u->m_41C.m_n8 = m_Depth.m_n44;
            u->m_41C.m_nC = m_Depth.m_n4C;
            u->m_41C.m_b10 = m_Depth.m_b54;
            u->m_430.m_n8 = m_Depth.m_n48;
            u->m_430.m_nC = m_Depth.m_n50;
            u->m_430.m_b10 = m_Depth.m_b55;
        }
        return 1;
    }
    return CSimShipNet::OnNetMessage(msg);
}

// The submarine's state after the ship's: the battery/air values, the per-record ints, the two
// diveplanes, the depth records, the 0x444 pair and the flags; a stream that ends there (an older
// sender: +0x00 holds the length) skips the later fields.   // FITTED raw offsets (unit_Submarine)
struct CSimSubVf { virtual void v0(); virtual void v1(); virtual void v2(); virtual void Set(int, int, int); };   // FITTED view
// FUNCTION: SH3SIM 0x10028980 CSimSubNet::SerializeState
void CSimSubNet::SerializeState(CMsgStream *s)
{
    unsigned int end = *(unsigned int *)s + s->pos - 8;
    CSimShipNet:: SerializeState(s);    // (the space: see CSimShipNet::SerializeState)
    char *u = (char *)m_pCtl;
    SimSerInt(s, u + 0x348);
    SimSerInt(s, u + 0x34c);
    SimSerDouble(s, (double *)(u + 0x360));
    for (int i = 0; i < ((unit_Ship *)u)->m_nRecs; i++)
        SimSerIntI(s, u + 0x390 + i * 4);
    unit_Ship *sh = (unit_Ship *)u;
    if (sh->m_pRecs && sh->m_n340)
        ((CSimSubVf *)sh->m_n340)->Set(6, sh->m_pRecs->m_pOwner != &sh->m_300, 0);
    SimSerDouble(s, (double *)(u + 0x3a0));
    SAirWing *w = (SAirWing *)(u + 0x3bc);
    for (int j = 0; j < 2; j++) {
        SimSerIntI(s, &w[j].m_fAngle);
        SimSerIntI(s, &w[j].m_f20[0]);
        SimSerIntI(s, &w[j].m_f20[1]);
        SimSerIntI(s, &w[j].m_f20[2]);
    }
    SSimSubView *v = (SSimSubView *)u;
    SimSerIntI(s, u + 0x414);
    SimSerIntI(s, &v->m_f418);
    SimSerIntI(s, &v->m_41C.m_n8);
    SimSerIntI(s, &v->m_41C.m_nC);
    SimSerByteI(s, &v->m_41C.m_b10);
    SimSerIntI(s, &v->m_430.m_n8);
    SimSerIntI(s, &v->m_430.m_nC);
    SimSerByteI(s, &v->m_430.m_b10);
    SSimSubDepth *d = (SSimSubDepth *)(u + 0x444);
    for (int k = 0; k < 2; k++) {
        SimSerIntI(s, &d[k].m_n8);
        SimSerIntI(s, &d[k].m_nC);
        SimSerByteI(s, &d[k].m_b10);
    }
    SimSerIntI(s, u + 0x480);
    SimSerByteI(s, u + 0x4bc);
    if (!s->writing && end == s->pos)
        return;
    SimSerDoubleI(s, (double *)(u + 0x358));
    SimSerDoubleI(s, (double *)(u + 0x398));
    SimSerIntI(s, u + 0x31c);
    SimSerIntI(s, u + 0x310);
    SimSerIntI(s, u + 0x314);
    SimSerIntI(s, u + 0x318);
    SimSerIntI(s, u + 0x38c);
    SimSerIntI(s, u + 0x380);
    SimSerIntI(s, u + 0x384);
    SimSerIntI(s, u + 0x388);
}

// ---------------------------------------------------------------- CSimTurretNet (Turret.h)
// FUNCTION: SH3SIM 0x10029b00
void CSimTurretNet::Refresh()
{
    SimNetSetup(&m_Angles, 60.0f, this);
}

// FUNCTION: SH3SIM 0x10029b40
void CSimTurretNet::Action(float dt)
{
    obj_Turret *t = (obj_Turret *)m_pCtl;
    if (t->m_bMaster) {
        if (m_Angles.m_f40 != t->m_Yaw.m_f14 || m_Angles.m_f44 != t->m_Pitch.m_f14)
            m_Angles.m_n24 = 3;
        CSimTargetMsg *m = &m_Angles;
        if (SimNetDue(m, dt)) {
            m_Angles.m_f40 = t->m_Yaw.m_f14;
            m_Angles.m_f44 = t->m_Pitch.m_f14;
            SSimID id = m_ID;
            m->m_To.id = id.id;
            m->m_To.machine = id.machine;
            GetDefaultMessenger()->Post(m, 0, 0);
        }
    }
}

// FUNCTION: SH3SIM 0x10029bf0
int CSimTurretNet::OnNetMessage(CSimMsg *msg)
{
    if (msg->GetObjectType() == 0x972) {
        if (m_Angles.m_f28 <= m_Angles.m_TimePosted) {
            m_Angles.m_f28 = m_Angles.m_TimePosted;
            obj_Turret *t = (obj_Turret *)m_pCtl;
            t->m_Yaw.m_f10 = m_Angles.m_f40;
            t->m_Pitch.m_f10 = m_Angles.m_f44;
        }
        return 1;
    }
    return CSimNetCtl::OnNetMessage(msg);
}

// FUNCTION: SH3SIM 0x10029c60
void CSimTurretNet::SerializeState(CMsgStream *s)
{
    obj_Turret *t = (obj_Turret *)m_pCtl;
    SimSerInt(s, &t->m_Yaw.m_f8);
    SimSerInt(s, &t->m_Yaw.m_fC);
    SimSerInt(s, &t->m_Yaw.m_f10);
    SimSerInt(s, &t->m_Yaw.m_f14);
    SimSerInt(s, &t->m_Pitch.m_f8);
    SimSerInt(s, &t->m_Pitch.m_fC);
    SimSerInt(s, &t->m_Pitch.m_f10);
    SimSerInt(s, &t->m_Pitch.m_f14);
}

// FUNCTION: SH3SIM 0x10027cb0
void CSimAirplaneNet::Refresh()
{
    SimNetSetup(&m_Pos, 5.0f, this);
    SimNetSetup(&m_Cmd, 5.0f, this);
}
