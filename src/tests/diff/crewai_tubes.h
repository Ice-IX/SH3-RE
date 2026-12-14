// crewai_tubes.h - the torpedo system of the x_crewai tests: a real SH3Sim wpn_SubTorpedoSys of the build under
// test (a zeroed buffer with SH3Sim's vftable, so slot +0x84, CTubeSystem::Solve, is that build's SolveTDC) with the
// fields sh3.exe's CTDC view reads (MisEvTrigObj.h: tubes +0xac, count +0xb0) and the ones SolveTDC reads (the boat's
// velocity through m_Link.m_pTarget +0x84 -> +0x2a0, the launch points +0x134 / +0x138, the eject time +0x144;
// as img_cases.py's TDC cases).  Byte offsets only, no game header.
#ifndef CREWAI_TUBES_H
#define CREWAI_TUBES_H
#include <string.h>
#include <stdlib.h>
#include "diffrec.h"

enum { CAI_TS_SIZE = 0x400, CAI_BOAT_SIZE = 0x300, CAI_TUBE_SIZE = 0x38, CAI_NTUBES = 6 };

struct CaiTubes {
    unsigned char* ts;      // the wpn_SubTorpedoSys
    unsigned char* boat;    // its m_Link target: the boat's velocity
    unsigned char* tubes;   // STube[CAI_NTUBES]: 0..3 bow (angle 0), 4..5 stern (angle -180)
};

static void cai_f(unsigned char* p, unsigned off, float v) { memcpy(p + off, &v, 4); }
static void cai_p(unsigned char* p, unsigned off, const void* v) { memcpy(p + off, &v, 4); }
static float cai_getf(unsigned char* p, unsigned off) { float v; memcpy(&v, p + off, 4); return v; }

static void CaiTubesInit(CaiTubes& t, void* vft)
{
    t.ts = (unsigned char*)calloc(1, CAI_TS_SIZE);
    t.boat = (unsigned char*)calloc(1, CAI_BOAT_SIZE);
    t.tubes = (unsigned char*)calloc(CAI_NTUBES, CAI_TUBE_SIZE);
    cai_p(t.ts, 0, vft);
    cai_p(t.ts, 0x84, t.boat);
    cai_p(t.ts, 0xac, t.tubes);
    int n = CAI_NTUBES;
    memcpy(t.ts + 0xb0, &n, 4);
    for (int i = 0; i < CAI_NTUBES; i++) {
        cai_f(t.tubes + i * CAI_TUBE_SIZE, 0x14, i < 4 ? 0.0f : -180.0f);
        t.tubes[i * CAI_TUBE_SIZE + 4] = 1;     // open
    }
    cai_f(t.ts, 0x144, 1.2f);
}

// per sample: the boat's velocity (m/s, x / z) and the launch points of both ends (as img_cases.py)
static void CaiTubesSet(CaiTubes& t, float vx, float vz, float bow, float stern)
{
    cai_f(t.boat, 0x2a0, vx);
    cai_f(t.boat, 0x2a4, 0.0f);
    cai_f(t.boat, 0x2a8, vz);
    cai_f(t.ts, 0x134, bow);
    cai_f(t.ts, 0x138, stern);
}
#endif
