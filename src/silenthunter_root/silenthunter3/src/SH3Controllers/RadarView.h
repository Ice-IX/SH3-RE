// RadarView.h - the "RadarView" render controller CRadarView: draws the radar screen (range scales,
// the echo profile of the contacts, the range marks) into the render target texture
// "$$$Radar_screen_texture$$$" of its object's first material.  Header name not attested (as
// UnitMark.h); member names follow the property names, the others are ours.
#ifndef SH3CONTROLLERS_RADARVIEW_H
#define SH3CONTROLLERS_RADARVIEW_H
#include "SH3CtlCommon.h"
#include "../Utils/TRuntime.h"
#include <stdio.h>
#include "../Utils/UtilsDefs.h"
float GetTimeCompr(E_TimeCompr which);   // Utils.dll (called through its import thunk)

float DialLog(float x, float k);    // Dial.cpp (0x10005960)
float DialExp(float x, float k);    // Dial.cpp (0x100059e0)

// The text renderer the radar writes its range labels with (set by SetFont; our view)
struct IRadarFont
{
    virtual void _v0() = 0;
    virtual void _v1() = 0;
    virtual void Print(sCamera *cam, float x, float y, float w, float h, char *text, int align,
                          unsigned int color, float sx, float sy, int additive, int *lines, int *drawn, int firstLine) = 0;    // 2 (CFontBase::Render; x64: lines / drawn were int, as in DrawLib's IFontDraw)
    virtual void _v3() = 0;
    virtual int  GetHeight(float scale) = 0;                                                    // 4
};

struct RadarRange { int Min; int Step; };           // "Range"
struct RadarContact { float dist; float val; };     // sorted by distance

class CRadarView;   // the original's own class name (SH3Controllers.act exports ?rtClass@?$TRuntime@VCRadarView@@...), not a view of another class (inventory.py's "...View" row excludes it); a rename would change that export
typedef TRuntime<CRadarView, (int)0xB16688C7, sRenderController, CRuntimeProps> RadarViewBase;

class CRadarView : public RadarViewBase
{
public:
    int   m_nTexDim;                // +0x048  "Tex_dim" (rounded down to a power of 2)
    int   m_nBorder;                // +0x04C  "Border"
    int   m_nRangeSteps;            // +0x050  "RangeSteps"
    int   m_nRanges;                // +0x054  "Ranges" count
    RadarRange *m_pRanges;          // +0x058  "Ranges"
    int   m_nRange;                 // +0x05C  the current range
    float m_fLogFactor;             // +0x060  "LogFactor"
    sMaterial *m_pScreen;           // +0x064  the render target material
    sMaterial *m_pMark;             // +0x068  "Tga_file"
    char  m_TgaFile[0x104];         // +0x06C  "Tga_file"
    int   m_nContacts;              // +0x170
    RadarContact m_Contacts[10];    // +0x174
    float *m_pSteps;                // +0x1C4  the scale marks (0..1, logarithmic)
    int   m_nMode;                  // +0x1C8
    int   m_nProfile;               // +0x1CC  profile length (pixels)
    float *m_pProfile;              // +0x1D0
    IRadarFont *m_pFont;            // +0x1D4

    CRadarView(sRuntimeInstance **list, sObject *owner);
    CRadarView(CRadarView &other);
    virtual ~CRadarView();
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool b);
    virtual void NextRange(bool up)                                         // 16
    { STAB_RET(m_nRanges <= 0)   // COL-64: no ranges (m_nRange would become -1); STAB macros: RadarView.cpp includes Stability.h first
        if (up) {
            if (++m_nRange == m_nRanges)
                m_nRange = 0;
        } else if (m_nRange-- == 0)
            m_nRange = m_nRanges - 1;
    }
    virtual int  AddContact(float dist, float val);                         // 17
    virtual void DrawScale(sCamera *cam, float x, float y, float w, float h, int min, int step,
                           unsigned int color);                             // 18
    virtual void DrawProfile(sCamera *cam, float x, float y, unsigned int color, unsigned int color2); // 19
    virtual void SetMode(bool on) { m_nMode = on ? 1 : 0; }                 // 20
    virtual void SetFont(IRadarFont *f) { m_pFont = f; }                    // 21
    virtual int  InRange(float dist)                                        // 22
    { STAB_RETV(!m_pRanges || m_nRange < 0 || m_nRange >= m_nRanges, 0)   // COL-64
        if (m_pRanges[m_nRange].Min <= dist
            && (float)(m_pRanges[m_nRange].Min + m_pRanges[m_nRange].Step * m_nRangeSteps) >= dist)
            return 1;
        return 0;
    }

    void DrawBackground(sCamera *cam);
    void DrawScales(sCamera *cam);
    void Update(float scale, float noise);
    bool Init();
};

#endif // SH3CONTROLLERS_RADARVIEW_H
