// ConfigureMan.h -- crew figure (3D crew-member model with a rank decoration texture) and
// the shared rank-decoration resources (Ranks.ini + rank texture material).
// The figure is constructed by the scene TU (vtable 0x52d6a0 lives there); its Message
// override and the rank drawing code are out of line in ConfigureMan.cpp.  Part of sh3.exe
// (game library).
#ifndef GAME_CONFIGUREMAN_H
#define GAME_CONFIGUREMAN_H

#include "../Kernel/Kernel.h"

// Light parameters copied into a figure's lighting controller (0x30 bytes).
struct SFigureLight
{
    float values[11];           // +0x00
    bool  _unk_0x2c;            // +0x2c
    bool  _unk_0x2d;            // +0x2d
    bool  enabled;              // +0x2e
    bool  _unk_0x2f;            // +0x2f
};

// The light set passed by the game (sh3.exe 0x40360a): one entry per figure part.
struct SFigureLightSet
{
    char         _pad_0x00[0x18];
    SFigureLight parts[4];      // +0x18 body, +0x48 head, +0x78 head children, +0xa8 extra
};

// The lighting controller of a part (id {0, 0x180ff4a7}), found in sObject::_unk_0xa0's list.
struct SFigureLightCtl
{
    char         _pad_0x00[0x40];
    SFigureLight light;         // +0x40
};

#define FIGURE_CLASS_ID   0x78d85a4c
#define FIGURE_MSG_INDEX  0xe79a8174
#define FIGURE_LIGHT_ID   0x180ff4a7

class CCrewFigure : public sRuntimeInstance
{
public:
    sObject  *m_body;           // +0x18  "Body" child of the body model
    sObject  *m_head;           // +0x1c  head model (linked under DMY_Head)
    sObject  *m_headPart1;      // +0x20  first child of the head
    sObject  *m_headPart2;      // +0x24  further children of the head
    sObject  *m_extra;          // +0x28  optional extra model (hat, ...)
    sTexture *m_rankTex;        // +0x2c  render target holding the rank decoration
    bool      m_rankCleared;    // +0x30  render target cleared once (DrawRank)
    int       m_index;          // +0x34  answered to FIGURE_MSG_INDEX

    // The constructor is an inline of the scene TU (scene.cpp, behind CUnitInstance's constructor): sh3.exe's
    // scene.obj emits this class's vftable 0x52d6a0 and its GetClassID / IsKindOf 0x4d69f0 / 0x4d6a00 behind
    // CUnitInstance's and CSkyController's, i.e. the constructor was compiled there, not at this class
    // (fableL6; re/docs/cl-emission-order.md "scene.obj").
    CCrewFigure(sRuntimeInstance **list);
    //
    //
    //
    //
    //
    virtual unsigned int GetClassID() { return FIGURE_CLASS_ID; }
    virtual bool IsKindOf(unsigned int id) { return id == FIGURE_CLASS_ID || sRuntimeInstance::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);    // ConfigureMan.cpp

    void SetLight(SFigureLightSet *lights);         // ConfigureMan.cpp
    void DrawRank(int rank, int crop);              // ConfigureMan.cpp
};

bool InitRanks(const char *dir);                    // ConfigureMan.cpp: load <dir>/Ranks.ini and its [RANKS] TgaFile (must be 256 x 128)
void ReleaseRanks();                                // ConfigureMan.cpp

#endif
