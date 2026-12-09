// SimSer.h - the stream helpers written out: the large Serialize functions of the net classes inline
// them (SimSerInt 0x10024450, SimSerByte 0x100243f0, SimSerDouble 0x100254e0 are out of line too).
// FITTED file and names; __forceinline FITTED (LTCG keeps one shared out-of-line copy otherwise).
//
// Wire format of SH3Sim's net state (SH3Sim.act): every value big-endian (network order) -
// dwords most significant byte first, doubles as their high dword then their low dword, floats
// by their bit pattern as dwords.  One function serves both directions (CMsgStream::writing);
// the stream's error flag is sticky: once a read or write would run past the buffer, every
// later call does nothing.
#ifndef SIM_SIMSER_H
#define SIM_SIMSER_H
#include "Sim.h"
#include <string.h>

// SimSerInt written out (the original inlines it here).   // FITTED
__forceinline void SimSerIntI(CMsgStream *s, void *v)
{
    if (s->writing) {
        unsigned int x = *(unsigned int *)v;
        if (s->error)
            return;
        if (s->pos + 4 > s->size) {
            s->error = true;
            return;
        }
        unsigned char *p = s->buffer + s->pos;
        p[0] = (unsigned char)(x >> 24);
        p[1] = (unsigned char)(x >> 16);
        p[2] = (unsigned char)(x >> 8);
        p[3] = (unsigned char)x;
        s->pos += 4;
    } else {
        if (s->error)
            return;
        if (s->pos + 4 > s->size) {
            s->error = true;
            return;
        }
        unsigned int x;
        memcpy(&x, s->buffer + s->pos, sizeof(x));
        ((unsigned char *)v)[0] = (unsigned char)(x >> 24);
        ((unsigned char *)v)[1] = (unsigned char)(x >> 16);
        ((unsigned char *)v)[2] = (unsigned char)(x >> 8);
        ((unsigned char *)v)[3] = (unsigned char)x;
        s->pos += 4;
    }
}

// SimSerByte and SimSerDouble written out (the large Serialize functions inline them).   // FITTED
__forceinline void SimSerByteI(CMsgStream *s, void *v)
{
    if (s->writing) {
        unsigned char x = *(unsigned char *)v;      // (P10: read before the tests, as the original)
        if (s->error)
            return;
        if (s->pos + 1 > s->size) {
            s->error = true;
            return;
        }
        s->buffer[s->pos] = x;
        s->pos++;
    } else {
        if (s->error)
            return;
        if (s->pos + 1 > s->size) {
            s->error = true;
            return;
        }
        *(unsigned char *)v = s->buffer[s->pos];
        s->pos++;
    }
}

__forceinline void SimSerDoubleI(CMsgStream *s, double *v)
{
    if (s->writing) {
        double d = *v;
        if (s->error)
            return;
        if (s->pos + 8 > s->size) {
            s->error = true;
            return;
        }
        unsigned char *p = s->buffer + s->pos;
        p[0] = (unsigned char)(((unsigned int *)&d)[1] >> 24);
        p[1] = (unsigned char)(((unsigned int *)&d)[1] >> 16);
        p[2] = (unsigned char)(((unsigned int *)&d)[1] >> 8);
        p[3] = (unsigned char)((unsigned int *)&d)[1];
        p[4] = (unsigned char)(((unsigned int *)&d)[0] >> 24);
        p[5] = (unsigned char)(((unsigned int *)&d)[0] >> 16);
        p[6] = (unsigned char)(((unsigned int *)&d)[0] >> 8);
        p[7] = (unsigned char)((unsigned int *)&d)[0];
        s->pos += 8;
    } else {
        if (s->error)
            return;
        if (s->pos + 8 > s->size) {
            s->error = true;
            return;
        }
        double d;
        memcpy(&d, s->buffer + s->pos, sizeof(d));
        unsigned char *p = (unsigned char *)v;
        p[0] = (unsigned char)(((unsigned int *)&d)[1] >> 24);
        p[1] = (unsigned char)(((unsigned int *)&d)[1] >> 16);
        p[2] = (unsigned char)(((unsigned int *)&d)[1] >> 8);
        p[3] = (unsigned char)((unsigned int *)&d)[1];
        p[4] = (unsigned char)(((unsigned int *)&d)[0] >> 24);
        p[5] = (unsigned char)(((unsigned int *)&d)[0] >> 16);
        p[6] = (unsigned char)(((unsigned int *)&d)[0] >> 8);
        p[7] = (unsigned char)((unsigned int *)&d)[0];
        s->pos += 8;
    }
}

// SimSerPos written out with the doubles inline (the airplane's and the cannon's state).   // FITTED
__forceinline void SimSerPosI(CMsgStream *s, CSimController *ctl, float *v)
{
    CSimNetPos p;
    if (s->writing)
        ctl->FromScene((SSimPos *)&p, v);
    SimSerDoubleI(s, &p.m_d10);
    SimSerDoubleI(s, &p.m_d8);
    SimSerIntI(s, &p.m_n18);
    if (!s->writing)
        ctl->ToScene(v, (SSimPos *)&p);
}

// The writer of SimSerInt with the value by reference (as SimNetEx.cpp: the original re-reads the
// dword from its stack slot after every byte store).   // FITTED
inline bool SimPutInt(CMsgStream *s, const unsigned int &x)
{
    if (s->error) return false;
    if (s->pos + 4 > s->size) { s->error = true; return false; }
    unsigned char *p = s->buffer + s->pos;
    p[0] = (unsigned char)(x >> 24);
    p[1] = (unsigned char)(x >> 16);
    p[2] = (unsigned char)(x >> 8);
    p[3] = (unsigned char)x;
    s->pos += 4;
    return true;
}

// The reading half of SimSerIntI, for code that has already tested the direction.   // FITTED
__forceinline void SimGetIntI(CMsgStream *s, void *v)
{
    if (s->error)
        return;
    if (s->pos + 4 > s->size) {
        s->error = true;
        return;
    }
    unsigned int x;
    memcpy(&x, s->buffer + s->pos, sizeof(x));
    ((unsigned char *)v)[0] = (unsigned char)(x >> 24);
    ((unsigned char *)v)[1] = (unsigned char)(x >> 16);
    ((unsigned char *)v)[2] = (unsigned char)(x >> 8);
    ((unsigned char *)v)[3] = (unsigned char)x;
    s->pos += 4;
}

#endif // SIM_SIMSER_H
