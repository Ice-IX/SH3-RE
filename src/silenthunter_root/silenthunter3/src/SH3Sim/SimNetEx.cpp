// SimNetEx.cpp - the code-only object between TU 28 (AcousticTorpedo) and SimMessages
// (0x100236b0-0x1002576f; our file name): the net sides' members of the classes written after
// the units and weapons (amun_Bomb's 0x10023990-, amun_Torpedo's 0x10023cf0-, the AI commanders'
// 0x100246b0-0x100254df, obj_Extensible's 0x10025600-) and the byte-stream helpers of Serialize
// (0x100243f0-0x100246af, 0x100254e0-0x100255ff).  The unit and weapon nets' members are TU 30
// (SimNet.cpp).  re/docs/sh3sim.md.
#include <string.h>
#include "Extensible.h"
#include "Torpedo.h"
#include "AICmdr.h"
#include "../Stability/Stability.h"
// The big-endian dword store of the writers (SimPutInt) and the inline stream helpers: Sim/SimSer.h.
#include "SimSer.h"

// The messenger's clock (IMessenger slot 7 returns the network time as a float).   // our view
struct CSimClock
{
    virtual void v0(); virtual void v1(); virtual void v2(); virtual void v3();
    virtual void v4(); virtual void v5(); virtual void v6();
    virtual float GetTime();                                               // 7
};

// FUNCTION: SH3SIM 0x10023950
void SimNetPost(CSimNetCtl *net, CSimTargetMsg *m)
{
    SSimID id = net->m_ID;
    m->m_To.id = id.id;
    m->m_To.machine = id.machine;
    GetDefaultMessenger()->Post(m, 0, 0);
}

// ---------------------------------------------------------------- CSimBombNet (Amun.h)
// A bomb or depth charge leaves its carrier: the master sends the release position (geodetic),
// angles and velocity once (sBombFireMsg); the remote copy releases its own bomb there and
// advances it by the message's age.
// FUNCTION: SH3SIM 0x10023990
int CSimBombNet::SendNetMessage(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == SIMMSG_BOMBDROP) {
        amun_Bomb *bomb = (amun_Bomb *)m_pCtl;
        sObject *obj = (sObject *)bomb->target;
        sBombFireMsg *m = new sBombFireMsg(false);
        bomb->FromSceneScaled((SSimPos *)&m->m_Pos, obj->local.t);
        obj->local.ToRadAngles(*(float (*)[3])m->m_v58, (AxisMode)0);
        m->m_v64[0] = bomb->m_vVel[0];
        m->m_v64[1] = bomb->m_vVel[1];
        m->m_v64[2] = bomb->m_vVel[2];
        SSimID id = m_ID;
        SIDNet &to = m->m_To;
        to.id = id.id;
        to.machine = id.machine;
        GetDefaultMessenger()->Post(m, 0, 0);
        return 1;
    }
    return CSimNetCtl::SendNetMessage(msg, p1, p2);
}

// FUNCTION: SH3SIM 0x10023aa0
int CSimBombNet::OnNetMessage(CSimMsg *msg)
{
    if (msg->GetObjectType() == SIMMSG_BOMBDROP) {
        sBombFireMsg *m = (sBombFireMsg *)msg;
        amun_Bomb *bomb = (amun_Bomb *)m_pCtl;
        sObject *obj = (sObject *)bomb->target;
        bomb->Release(-1.0f);
        STAB_DO(if (bomb->m_Link.m_pTarget) obj->ChangeParent(((sObject *)((CSimController *)bomb->m_Link.m_pTarget)->target)->parent, true)) STAB_ORIG(obj->ChangeParent(((sObject *)((CSimController *)bomb->m_Link.m_pTarget)->target)->parent, true))   // SIM-109
        bomb->ToSceneScaled(obj->local.t, (SSimPos *)&m->m_Pos);
        obj->local.SetRotation(m->m_v58[0], m->m_v58[1], m->m_v58[2], (AxisMode)0);
        obj->local.flag = true;
        obj->UpdateMatrix(1);
        bomb->m_vVel[0] = m->m_v64[0];
        bomb->m_vVel[1] = m->m_v64[1];
        bomb->m_vVel[2] = m->m_v64[2];
        float dt = ((CSimClock *)GetDefaultMessenger())->GetTime() - m->m_TimePosted;
        obj->Action(dt > 0 ? dt : 0);
        return 1;
    }
    return CSimNetCtl::OnNetMessage(msg);
}

// TU 30's helpers of the SerializeState members (SimNet.cpp; our names): the controller's
// link (0x1002d010: stream edi, controller on the stack) and the target's pose (0x1002cf70:
// net ecx, controller eax, stream on the stack).
void SimSerLink(CMsgStream *s, CSimController *ctl);
void SimSerPose(CSimNetCtl *net, CSimController *ctl, CMsgStream *s);
bool SimSerByte(CMsgStream *s, unsigned char *v);
bool SimSerInt(CMsgStream *s, void *v);
bool SimWriteInt(CMsgStream *s, unsigned int x);                         // 0x100255b0
bool SimWriteFloats(CMsgStream *s, float *v, unsigned int n);
bool SimReadFloats(CMsgStream *s, float *v, unsigned int n);
inline void SimSerFloats(CMsgStream *s, float *v, unsigned int n)        // FITTED
{
    if (s->writing)
        SimWriteFloats(s, v, n);
    else
        SimReadFloats(s, v, n);
}

// FUNCTION: SH3SIM 0x10023bc0
void CSimBombNet::SerializeState(CMsgStream *s)
{
    SimSerLink(s, m_pCtl);
    amun_Bomb *b = (amun_Bomb *)m_pCtl;
    SimSerByte(s, (unsigned char *)&b->running);
    SimSerInt(s, &b->m_fDelay);
    if (b->running) {
        if (b->m_fDelay >= 0) {
            STAB_DO(if (!s->writing) b->Release(b->m_fDelay)) STAB_ORIG(b->Release(b->m_fDelay))   // SIM-108: the writer must not release it again
            return;
        }
        SimSerPose(this, b, s);
        SimSerInt(s, &b->m_fFallSpeed);
        SimSerInt(s, &b->m_fAC);
        SimSerInt(s, &b->m_fDetonateDepth);
        SimSerInt(s, &b->m_fPrecision);
        SimSerInt(s, &b->m_fRange);
        SimSerInt(s, &b->m_fImpulse);
        SimSerFloats(s, b->m_vVel, 3);
        SimSerFloats(s, b->m_vE0, 3);
        SimSerByte(s, (unsigned char *)&b->m_bEC);
    }
}

// ---------------------------------------------------------------- CSimTorpedoNet (Torpedo.h)
// FUNCTION: SH3SIM 0x10023cf0
void CSimTorpedoNet::Refresh()
{
    SimNetSetup(&m_Pos, 5.0f, this);
    m_v110[0] = m_v110[1] = m_v110[2] = 0;
    m_v11C[0] = m_v11C[1] = m_v11C[2] = 0;
}

// ---------------------------------------------------------------- stream helpers (FITTED)
// FUNCTION: SH3SIM 0x100243f0
bool SimSerByte(CMsgStream *s, unsigned char *v)
{
    if (s->writing) {
        unsigned char x = *v;
        if (s->error) return false;
        if (s->pos + 1 > s->size) { s->error = true; return false; }
        s->buffer[s->pos] = x;
        s->pos++;
        return true;
    }
    if (s->error) return false;
    if (s->pos + 1 > s->size) { s->error = true; return false; }
    *v = s->buffer[s->pos];
    s->pos++;
    return true;
}

// FUNCTION: SH3SIM 0x10024580
__declspec(noinline) bool SimReadInt(CMsgStream *s, void *v)        // FITTED noinline
{
    unsigned int x;
    if (s->error) return false;
    if (s->pos + 4 > s->size) { s->error = true; return false; }
    memcpy(&x, s->buffer + s->pos, sizeof(x));
    ((unsigned char *)v)[0] = (unsigned char)(x >> 24);
    ((unsigned char *)v)[1] = (unsigned char)(x >> 16);
    ((unsigned char *)v)[2] = (unsigned char)(x >> 8);
    ((unsigned char *)v)[3] = (unsigned char)x;
    s->pos += 4;
    return true;
}

// The dword and byte helpers of CSimManNet::SerializeState (SimNet.cpp, their only caller).   // our names
// FUNCTION: SH3SIM 0x100245e0
__declspec(noinline) bool SimPutIntV(CMsgStream *s, unsigned int x)        // FITTED noinline
{
    return SimPutInt(s, x);
}

// FUNCTION: SH3SIM 0x10024630
__declspec(noinline) bool SimReadByte(CMsgStream *s, unsigned char *v)     // FITTED noinline
{
    if (s->error) return false;
    if (s->pos + 1 > s->size) { s->error = true; return false; }
    *v = s->buffer[s->pos];
    s->pos++;
    return true;
}

// FUNCTION: SH3SIM 0x10024670
__declspec(noinline) bool SimWriteByte(CMsgStream *s, unsigned char x)     // FITTED noinline
{
    if (s->error) return false;
    if (s->pos + 1 > s->size) { s->error = true; return false; }
    s->buffer[s->pos] = x;
    s->pos++;
    return true;
}

// FUNCTION: SH3SIM 0x10024450
__declspec(noinline) bool SimSerInt(CMsgStream *s, void *v)        // FITTED noinline
{
    if (s->writing) {
        unsigned int x = *(unsigned int *)v;
        return SimPutInt(s, x);
    }
    return SimReadInt(s, v);
}

// FUNCTION: SH3SIM 0x100244b0
bool SimWriteFloats(CMsgStream *s, float *v, unsigned int n)
{
    for (unsigned int i = 0; i < n; i++) {
        float f = v[i];
        if (!SimPutInt(s, *(unsigned int *)&f))
            return false;
    }
    return true;
}

// FUNCTION: SH3SIM 0x10024510
bool SimReadFloats(CMsgStream *s, float *v, unsigned int n)
{
    for (unsigned int i = 0; i < n; i++) {
        unsigned int x;
        if (s->error) return false;
        if (s->pos + 4 > s->size) { s->error = true; return false; }
        memcpy(&x, s->buffer + s->pos, sizeof(x));
        ((unsigned char *)&v[i])[0] = (unsigned char)(x >> 24);
        ((unsigned char *)&v[i])[1] = (unsigned char)(x >> 16);
        ((unsigned char *)&v[i])[2] = (unsigned char)(x >> 8);
        ((unsigned char *)&v[i])[3] = (unsigned char)x;
        s->pos += 4;
    }
    return true;
}

// ---------------------------------------------------------------- the AI commanders' nets (AICmdr.h)
// The commander's group record (sh3.exe's SAIGroup: its position doubles, +0x18, +0x78, +0x7c, +0x34)
// and the hostility timer.
// FUNCTION: SH3SIM 0x100246d0
void CSimAIUnitNet::SerializeState(CMsgStream *s)
{
    cmdr_AIUnit *u = (cmdr_AIUnit *)m_pCtl;
    char *g = (char *)u->m_pGroup;
    if (g) {
        SimSerDouble(s, (double *)(g + 0x10));
        SimSerDouble(s, (double *)(g + 8));
        SimSerInt(s, g + 0x18);
        SimSerInt(s, g + 0x78);
        SimSerInt(s, g + 0x7c);
        if (s->writing)
            SimWriteInt(s, *(unsigned int *)(g + 0x34));
        else
            SimReadInt(s, g + 0x34);
        SimSerDouble(s, &u->m_dHostile);
    }
}

// The ID manager's lookup with the ID passed as one dword (IIDManager slot 21).   // our view (as SimNet.cpp)
struct CSimIDFind
{
    virtual void v0(); virtual void v1(); virtual void v2(); virtual void v3(); virtual void v4();
    virtual void v5(); virtual void v6(); virtual void v7(); virtual void v8(); virtual void v9();
    virtual void v10(); virtual void v11(); virtual void v12(); virtual void v13(); virtual void v14();
    virtual void v15(); virtual void v16(); virtual void v17(); virtual void v18(); virtual void v19();
    virtual void v20();
    virtual IBaseObject *FindObject(SSimID id);                            // 21
};

void SimSerPos(CMsgStream *s, CSimNetCtl *net, float *v, bool scaled);  // 0x1002ce60 (SimNet.cpp)

// SimSerPos written out with the doubles out of line and the int inline (the fight net's points).   // FITTED
__forceinline void SimSerPosD(CMsgStream *s, CSimController *ctl, float *v)
{
    CSimNetPos p;
    if (s->writing)
        ctl->FromScene((SSimPos *)&p, v);
    SimSerDouble(s, &p.m_d10);
    SimSerDouble(s, &p.m_d8);
    SimSerIntI(s, &p.m_n18);
    if (!s->writing)
        ctl->ToScene(v, (SSimPos *)&p);
}

// The fight commander's state: its flags and counters, then its point list as one length-prefixed
// block (per point: the linked unit's net ID, the point's values, position, vectors and state).  A
// slave rebuilds the list from the block.
// FUNCTION: SH3SIM 0x10024760
void CSimAIFightNet::SerializeState(CMsgStream *s)
{
    CSimAIUnitNet:: SerializeState(s);  // (P10: the space keeps ltcgmatch from taking this call for a definition)
    cmdr_AIFight *f = (cmdr_AIFight *)m_pCtl;
    SimSerByte(s, (unsigned char *)&f->m_bDC);
    SimSerByte(s, (unsigned char *)&f->m_bDD);
    SimSerInt(s, &f->m_nE0);
    SimSerInt(s, &f->m_nE4);
    if (s->writing) {
        unsigned int start = s->pos;
        SimPutInt(s, 0);
        for (CAIPoint *p = f->m_pE8; p; p = (CAIPoint *)p->next) {
            SSimID id;
            CSimController *c = (CSimController *)p->m_Link.m_pTarget;
            if (c && c->m_pNet) {
                id.id = c->m_pNet->m_ID.id;
                id.machine = c->m_pNet->m_ID.machine;
            }
            if (!s->error) {
                if (s->pos + 2 > s->size)
                    s->error = true;
                else {
                    unsigned char *b = s->buffer + s->pos;
                    b[0] = (unsigned char)(id.id >> 8);
                    b[1] = (unsigned char)id.id;
                    s->pos += 2;
                    if (s->pos + 1 > s->size)
                        s->error = true;
                    else {
                        s->buffer[s->pos] = id.machine;
                        s->pos++;
                    }
                }
            }
            SimPutInt(s, p->m_nC);
            SimPutInt(s, p->m_n10);
            SimPutInt(s, (unsigned int)p->m_p14);
            SimPutInt(s, p->m_n18);
            SimPutInt(s, p->m_n1C);
            SimWriteFloats(s, p->m_afRate, 4);
            SimSerPosD(s, m_pCtl, &p->m_f74);
            SimWriteFloats(s, &p->m_f80, 3);
            SimWriteFloats(s, &p->m_f8C, 3);
            SimPutInt(s, p->m_n98);
            SimPutInt(s, p->m_n9C);
            SimPutInt(s, p->m_nA0);
            SimPutInt(s, p->m_nA4);
        }
        // P10: the length patched in as the original: the position set back to the block's start, a put
        // (which sets the error flag when there is no room), the position restored
        unsigned int end = s->pos;
        unsigned int len = end - start;
        s->pos = start;
        SimPutInt(s, len);
        s->pos = end;


    } else {
        unsigned int end;
        SimReadInt(s, &end);
        end = end - 4 + s->pos;
        while (STAB_SEL(!s->error && s->pos < end, s->pos < end)) {   // SIM-104: a short stream
            CAIPoint *p = f->NewPoint();
            SSimID id;
            if (!s->error) {
                if (s->pos + 2 > s->size)
                    s->error = true;
                else {
                    unsigned short x;
                    memcpy(&x, s->buffer + s->pos, sizeof(x));
                    ((unsigned char *)&id.id)[0] = (unsigned char)(x >> 8);
                    ((unsigned char *)&id.id)[1] = (unsigned char)x;
                    s->pos += 2;
                    if (s->pos + 1 > s->size)
                        s->error = true;
                    else {
                        id.machine = s->buffer[s->pos];
                        s->pos++;
                    }
                    if (id.id != 0xFFFF && id.machine != 0xFF) {
                        IBaseObject *o = ((CSimIDFind *)GetDefaultIDManager())->FindObject(id);
                        CSimNetCtl *n = static_cast<CSimNetCtl *>(o);
                        if (n)
                            p->m_Link.Set(n->m_pCtl);
                    }
                }
            }
            SimGetIntI(s, &p->m_nC);
            SimGetIntI(s, &p->m_n10);
            SimGetIntI(s, &p->m_p14);
            SimGetIntI(s, &p->m_n18);
            SimGetIntI(s, &p->m_n1C);
            SimReadFloats(s, p->m_afRate, 4);
            SimSerPosD(s, m_pCtl, &p->m_f74);
            SimReadFloats(s, &p->m_f80, 3);
            SimReadFloats(s, &p->m_f8C, 3);
            SimGetIntI(s, &p->m_n98);
            SimGetIntI(s, &p->m_n9C);
            SimGetIntI(s, &p->m_nA0);
            SimGetIntI(s, &p->m_nA4);
            p->m_n10 = 0;
            p->Remove();
            p->Link((sAutoList **)&f->m_pE8);
        }
    }
}

// The ship commander's current contact point, sent as a burst of six after it changes (p1: the
// point; none clears the slave's).
// FUNCTION: SH3SIM 0x100252b0
int CSimAIShipNet::SendNetMessage(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == 0x981) {
        CAIPoint *p = (CAIPoint *)p1;
        if (p && *(float *)&p->m_n70 != 0)
            m_n84 = 6;
        else
            p = 0;
        if (m_n84 > 0) {
            m_n84--;
            sContactMsg *m = new sContactMsg(false);
            CSimController *c;
            if (p && (c = (CSimController *)p->m_Link.m_pTarget) != 0 && c->m_pNet) {
                m->m_Unit.id = c->m_pNet->m_ID.id;
                m->m_Unit.machine = c->m_pNet->m_ID.machine;
            } else {
                m->m_Unit.id = 0xFFFF;
                m->m_Unit.machine = 0xFF;
            }
            m->m_n3C = p ? (int)p->m_p14 : 0;
            m->m_f40 = p ? *(float *)&p->m_n10 : 0;
            m->m_f44 = p ? *(float *)&p->m_nA0 : 0;
            if (p)
                memcpy(m->m_n48, &p->m_n64, sizeof(m->m_n48));
            else
                memset(m->m_n48, 0, sizeof(m->m_n48));
            SSimID id = m_ID;
            SIDNet &to = m->m_To;
            to.id = id.id;
            to.machine = id.machine;
            GetDefaultMessenger()->Post(m, 0, 0);
        }
        return 1;
    }
    return CSimNetCtl::SendNetMessage(msg, p1, p2);
}

// FUNCTION: SH3SIM 0x10025400
int CSimAIShipNet::OnNetMessage(CSimMsg *msg)
{
    if (msg->GetObjectType() == 0x981) {
        sContactMsg *m = (sContactMsg *)msg;
        cmdr_AIShip *a = (cmdr_AIShip *)m_pCtl;
        if (!a->m_nFC)
            a->m_nFC = (int)a->NewPoint();
        CSimController *c = 0;
        if (m->m_Unit.id != 0xFFFF && m->m_Unit.machine != 0xFF) {
            CSimNetCtl *n = static_cast<CSimNetCtl *>(((CSimIDFind *)GetDefaultIDManager())->FindObject(m->m_Unit));
            if (n)
                c = n->m_pCtl;
        }
        ((CAIPoint *)a->m_nFC)->SetUnit(c);
        ((CAIPoint *)a->m_nFC)->m_p14 = (void *)m->m_n3C;
        *(float *)&((CAIPoint *)a->m_nFC)->m_n10 = m->m_f40;
        *(float *)&((CAIPoint *)a->m_nFC)->m_nA0 = m->m_f44;
        CAIPoint *p = (CAIPoint *)a->m_nFC;
        p->m_n64 = m->m_n48[0];
        p->m_n68 = m->m_n48[1];
        p->m_n6C = m->m_n48[2];
        p->m_n70 = m->m_n48[3];
        return 1;
    }
    return CSimNetCtl::OnNetMessage(msg);
}

// The big-endian dword writer, out of line (stream ecx, value on the stack; 12 callers).   // our name
// FUNCTION: SH3SIM 0x100255b0
bool SimWriteInt(CMsgStream *s, unsigned int x)
{
    return SimPutInt(s, x);
}

// ---------------------------------------------------------------- the double helpers (our names)
// The big-endian store of a double (high dword first; destination eax, value on the stack).
// FUNCTION: SH3SIM 0x10025560
void SimPutDouble(unsigned char *p, unsigned __int64 d)        // P10: the bits (the original pushes dwords)
{
    p[0] = (unsigned char)(((unsigned int *)&d)[1] >> 24);
    p[1] = (unsigned char)(((unsigned int *)&d)[1] >> 16);
    p[2] = (unsigned char)(((unsigned int *)&d)[1] >> 8);
    p[3] = (unsigned char)((unsigned int *)&d)[1];
    p[4] = (unsigned char)(((unsigned int *)&d)[0] >> 24);
    p[5] = (unsigned char)(((unsigned int *)&d)[0] >> 16);
    p[6] = (unsigned char)(((unsigned int *)&d)[0] >> 8);
    p[7] = (unsigned char)((unsigned int *)&d)[0];
}

// Reading swaps the stream's bytes into *v through the same store (stream esi, v eax).
// FUNCTION: SH3SIM 0x100254e0
bool SimSerDouble(CMsgStream *s, double *v)
{
    if (s->writing) {
        double d = *v;
        if (s->error) return false;
        if (s->pos + 8 > s->size) { s->error = true; return false; }
        SimPutDouble(s->buffer + s->pos, *(unsigned __int64 *)&d);
    } else {
        if (s->error) return false;
        if (s->pos + 8 > s->size) { s->error = true; return false; }
        SimPutDouble((unsigned char *)v, *(unsigned __int64 *)(s->buffer + s->pos));     // P10: no x87 copy
    }
    s->pos += 8;
    return true;
}

// ---------------------------------------------------------------- CSimExtensibleNet (Extensible.h)
// FUNCTION: SH3SIM 0x10025600
void CSimExtensibleNet::Refresh()
{
    SimNetSetup(&m_Pos, 5.0f, this);
}

// The master sends the current fraction (as a float in the message's +0x40) on the resend timer,
// three times in a row after a change.
bool __stdcall SimNetDue(CSimMsg *m, float dt);         // SimNet.cpp 0x1002cda0 (__stdcall: FITTED, see there)
// FUNCTION: SH3SIM 0x10025640
void CSimExtensibleNet::Action(float dt)
{
    obj_Extensible *e = (obj_Extensible *)m_pCtl;
    if (e->m_bMaster) {
        if (*(float *)&m_Pos.m_n40 != e->m_fB8)
            m_Pos.m_n24 = 3;
        sExtensiblePosMsg *m = &m_Pos;
        if (SimNetDue(m, dt)) {
            *(float *)&m_Pos.m_n40 = e->m_fB8;
            SSimID id = m_ID;
            m->m_To.id = id.id;
            m->m_To.machine = id.machine;
            GetDefaultMessenger()->Post(m, 0, 0);
        }
    }
}

// FUNCTION: SH3SIM 0x100256d0
int CSimExtensibleNet::OnNetMessage(CSimMsg *msg)
{
    if (msg->GetObjectType() == 0x980) {
        if (m_Pos.m_f28 <= m_Pos.m_TimePosted) {
            m_Pos.m_f28 = m_Pos.m_TimePosted;
            ((obj_Extensible *)m_pCtl)->SetTarget(*(float *)&m_Pos.m_n40);
        }
        return 1;
    }
    return CSimNetCtl::OnNetMessage(msg);
}

// FUNCTION: SH3SIM 0x10025730
void CSimExtensibleNet::SerializeState(CMsgStream *s)
{
    obj_Extensible *e = (obj_Extensible *)m_pCtl;
    SimSerInt(s, &e->m_fB4);
    SimSerInt(s, &e->m_fB8);
    if (!s->writing)
        e->running = true;
}

// FUNCTION: SH3SIM 0x10024300
void CSimTorpedoNet::SerializeState(CMsgStream *s)
{
    SimSerLink(s, m_pCtl);
    amun_Torpedo *t = (amun_Torpedo *)m_pCtl;
    SimSerPose(this, t, s);
    SimSerInt(s, &t->m_fBC);
    SimSerInt(s, &t->m_fC0);
    SimSerInt(s, &t->m_fEC);
    SimSerInt(s, &t->m_fF0);
    SimSerInt(s, &t->m_fF4);
    SimSerInt(s, &t->m_fF8);
    SimSerInt(s, &t->m_vFC[0]);
    SimSerInt(s, &t->m_vFC[1]);
    SimSerInt(s, &t->m_vFC[2]);
    SimSerInt(s, &t->m_f108);
    SimSerInt(s, &t->m_f10C);
    SimSerInt(s, &t->m_f110);
    SimSerFloats(s, t->m_v114, 3);
}

#define SIMMSG_TORPEDOEXPL      0x97F       // the torpedo exploded at p1 (float[3], scene)   // our name

// FUNCTION: SH3SIM 0x10023fb0
int CSimTorpedoNet::SendNetMessage(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == SIMMSG_TORPEDOEXPL) {
        CSimController *t = m_pCtl;
        sTorpedoExplMsg *m = new sTorpedoExplMsg(false);
        t->FromSceneScaled((SSimPos *)&m->m_Pos, (float *)p1);
        SSimID id = m_ID;
        SIDNet &to = m->m_To;
        to.id = id.id;
        to.machine = id.machine;
        GetDefaultMessenger()->Post(m, 0, 0);
        return 1;
    }
    return CSimNetCtl::SendNetMessage(msg, p1, p2);
}

#define SIMMSG_TORPEDOPOS       0x97D       // the master's state of the torpedo (the net's m_Pos)   // our name

// FUNCTION: SH3SIM 0x10024090
int CSimTorpedoNet::OnNetMessage(CSimMsg *msg)
{
    amun_Torpedo *t = (amun_Torpedo *)m_pCtl;
    switch (msg->GetObjectType()) {
    case SIMMSG_TORPEDOPOS:
        if (m_pCtl->m_bStarted && m_Pos.m_f28 <= m_Pos.m_TimePosted) {
            m_Pos.m_f28 = m_Pos.m_TimePosted;
            sObject *obj = (sObject *)t->target;
            float *p = obj->local.t;
            float old[5];
            old[0] = p[0];
            old[1] = p[1];
            old[2] = p[2];
            old[3] = t->m_f10C;
            old[4] = t->m_f108;
            t->ToSceneScaled(p, (SSimPos *)&m_Pos.m_Pos);
            t->m_f10C = m_Pos.m_v60[0];
            t->m_f108 = m_Pos.m_v60[1];
            t->m_vFC[2] = m_Pos.m_f68;
            t->m_f110 = m_Pos.m_v6C[0];
            t->m_fF4 = m_Pos.m_v6C[1];
            if (m_Pos.m_v74[2] == 0 && t->m_v114[2] != 0)
                t->Dud();
            t->m_v114[0] = m_Pos.m_v74[0];
            t->m_v114[1] = m_Pos.m_v74[1];
            t->m_v114[2] = m_Pos.m_v74[2];
            float dt = ((CSimClock *)GetDefaultMessenger())->GetTime() - m_Pos.m_TimePosted;
            if (dt > 0.0005f)
                t->Update(dt);
            m_v110[0] = p[0] - old[0];
            m_v110[1] = p[1] - old[1];
            m_v110[2] = p[2] - old[2];
            m_v11C[0] = t->m_f10C - old[3];
            m_v11C[2] = 0;
            m_v11C[1] = t->m_f108 - old[4];
            p[0] = old[0];
            p[2] = old[2];
            p[1] = old[1];
            t->m_f108 = old[4];
            t->m_f10C = old[3];
            obj->local.SetRotation(old[3], old[4], 0, (AxisMode)2);
            obj->local.flag = true;
            obj->UpdateMatrix(1);
        }
        return 1;
    case SIMMSG_TORPEDOEXPL: {
        float p[3];
        t->ToSceneScaled(p, (SSimPos *)&((sTorpedoExplMsg *)msg)->m_Pos);
        t->Explode(p);
        return 1;
    }
    }
    return CSimNetCtl::OnNetMessage(msg);
}

// TU 30's resend timer of a periodic message (0x1002cda0: message esi, dt on the stack; 8 callers;
// not written).   // our name
bool __stdcall SimNetDue(CSimMsg *m, float dt);

// The torpedo's replication follows the units' pattern (CSimUnitNet, SimNet.cpp) with the
// torpedo's own state: position, its two rotation angles (m_f10C, m_f108), m_vFC[2], and the
// values m_f110 / m_fF4 whose change triggers a burst of three resends; the remote copy blends corrections in over about a second.
// The explosion is a separate message so every machine explodes the torpedo at the master's
// point; a dud flag change seen in the position message makes the copy a dud too.
// FUNCTION: SH3SIM 0x10023d60
void CSimTorpedoNet::Action(float dt)
{
    amun_Torpedo *t = (amun_Torpedo *)m_pCtl;
    sObject *obj = (sObject *)t->target;
    if (t->m_bMaster) {
        if (m_Pos.m_v6C[1] != t->m_fF4 || m_Pos.m_v6C[0] != t->m_f110)
            m_Pos.m_n24 = 3;
        if (SimNetDue(&m_Pos, dt)) {
            t->FromSceneScaled((SSimPos *)&m_Pos.m_Pos, obj->local.t);
            m_Pos.m_v60[0] = t->m_f10C;
            m_Pos.m_v60[1] = t->m_f108;
            m_Pos.m_f68 = t->m_vFC[2];
            m_Pos.m_v6C[0] = t->m_f110;
            m_Pos.m_v6C[1] = t->m_fF4;
            m_Pos.m_v74[0] = t->m_v114[0];
            m_Pos.m_v74[1] = t->m_v114[1];
            m_Pos.m_v74[2] = t->m_v114[2];
            SSimID id = m_ID;
            m_Pos.m_To.id = id.id;
            m_Pos.m_To.machine = id.machine;
            GetDefaultMessenger()->Post(&m_Pos, 0, 0);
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
    obj->local.t[0] += d[0];
    obj->local.t[1] += d[1];
    obj->local.t[2] += d[2];
    k = dt < 1.0f ? dt : 1.0f;
    d[0] = k * m_v11C[0];
    d[1] = k * m_v11C[1];
    d[2] = k * m_v11C[2];
    m_v11C[0] -= d[0];
    m_v11C[1] -= d[1];
    m_v11C[2] -= d[2];
    t->m_f108 += d[1];
    t->m_f10C += d[0];
    obj->local.SetRotation(t->m_f10C, t->m_f108, 0, (AxisMode)2);
    obj->local.flag = true;
}
