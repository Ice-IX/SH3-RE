// RadarView.cpp - "RadarView" (CRadarView render controller: draws the radar screen into a render
// target texture "$$$Radar_screen_texture$$$") (SH3Controllers.act, __FILE__ .\RadarView.cpp; the
// props are on lines 37-46, EngAlloc lines 86, 147, 152, 156 and 164 must stay).  Class id from
// the export name (TRuntime<CRadarView, -0x4E997739, ...>).  The class (RadarView.h, our name) follows the original's code; member names other than the property names are ours.
#include "../Stability/Stability.h"
#include "RadarView.h"
#include "../FileManager/FileManager.h"
//
// The radar screen (an A-scope: range on one axis, echo strength across).  Properties:
//   Tga_file    the background/mark picture (drawn mirrored into the four quadrants)
//   Tex_dim     size of the square screen texture, rounded down to a power of 2 (256)
//   Border      margin in pixels where nothing is drawn (10)
//   RangeDim    RangeSteps (number of scale marks) and the Ranges list (Min and Step in
//               metres per entry; the range shown is Min .. Min + Step x RangeSteps)
//   LogFactor   logarithmic range scale factor (10), as the Dial log scale
// On the first Action (Init) the object's first material is replaced by one showing the
// render target "$$$Radar_screen_texture$$$".  Each draw, the screen is rendered: the
// background, up to two range scales labelled in hundreds of metres (the first two Ranges
// entries), and in mode 1 the echo profile: a vertical trace whose width at each range is
// the strength of the contact there plus random noise (Update; regenerated while time runs).
// The game feeds it through the interface slots: AddContact(distance, strength) keeps up to
// ten contacts sorted by distance (cleared by each Update), NextRange cycles the range list,
// SetMode switches the profile (and the material's alpha 0.7) on, SetFont gives the font for
// the labels, InRange tests a distance against the current range.
//

// Line numbers: these comment lines replace blank padding; the property EngAlloc calls must
// be on lines 37-46, and the #line directives below set the later ones (86, 147, 152, 156,
// 164) to the original's values.
//
//
//
// FUNCTION: SH3CONTROLLERS 0x1000c0c0
template <> RadarViewBase::RuntimeClass::RuntimeClass()
{
    ExportClass("RadarView", "RadarView Render Controller.", (RuntimeCategory)1001,
        new(__FILE__, __LINE__) CCopyProp("Tga_file", "string", "Mark tga file (max 256 chars)", (void *)offsetof(CRadarView, m_TgaFile), 0x104, //@L37
        new(__FILE__, __LINE__) CCopyProp("Tex_dim", "int", "Radar texture dimension (power of 2)", (void *)0x48, 4,
        new(__FILE__, __LINE__) CCopyProp("Border", "int", "Radar border (will not be drawn anything in this area)", (void *)0x4C, 4,
        new(__FILE__, __LINE__) CGroupProp("RangeDim", "Range dimension (in meters)", 0,
            new(__FILE__, __LINE__) CCopyProp("RangeSteps", "int", "Range steps", (void *)0x50, 4,
            new(__FILE__, __LINE__) CListProp("Ranges", "Ranges list", (void *)0x58, (void *)0x54, 8,
                new(__FILE__, __LINE__) CCopyProp("Range", "struct{int Min; int Step;}", "Minimum range and step", 0, 8, 0),
                0)),

        new(__FILE__, __LINE__) CCopyProp("LogFactor", "float", "Logarithmic display factor", (void *)0x60, 4, 0)))))); //@L46
}
ENG_ASSERT_OFFSET(CRadarView, m_TgaFile, 0x6c);
template <> RadarViewBase::RuntimeClass RadarViewBase::rtClass SH3CTL_RTCLASS_INIT;

// FUNCTION: SH3CONTROLLERS 0x1000c320
void CRadarView::DrawBackground(sCamera *cam)
{
    if (m_pMark) {
        sTexture *t = m_pScreen->textures[0];
        float h = (float)t->height;
        float w2 = (float)(t->width / 2);
        float h2 = (float)(t->height / 2);
        cam->BeginDrawPrimitive(m_pMark, 4, false);
        cam->DrawBitmap(0.0f, h, w2, h2, -1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f);
        cam->DrawBitmap(0.0f, h2, w2, h2, -1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f, 1.0f, -1.0f);
        cam->DrawBitmap(w2, h, w2, h2, -1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, -1.0f, 1.0f);
        cam->DrawBitmap(w2, h2, w2, h2, -1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, -1.0f, -1.0f);
        cam->EndDrawPrimitive();
    }
}

// FUNCTION: SH3CONTROLLERS 0x1000c470
void CRadarView::DrawScales(sCamera *cam)
{
    if (m_nRanges > 0)
        DrawScale(cam, (float)(m_nTexDim * 5 / 16), (float)m_nBorder, 10.0f,
                  (float)m_nTexDim - (float)(m_nBorder * 2), m_pRanges[0].Min, m_pRanges[0].Step, 0xff);
    if (m_nRanges > 1)
        DrawScale(cam, (float)(m_nTexDim * 11 / 16), (float)m_nBorder, -10.0f,
                  (float)m_nTexDim - (float)(m_nBorder * 2), m_pRanges[1].Min, m_pRanges[1].Step, 0xff);
    if (m_nMode == 1)
        DrawProfile(cam, (float)(m_nTexDim / 2), (float)m_nBorder, 0xff, 0xff00ff);
}

// FUNCTION: SH3CONTROLLERS 0x1000c590
void CRadarView::DrawScale(sCamera *cam, float x, float y, float w, float h, int min, int step, unsigned int color)
{
    cam->BeginLines(false);
    cam->MoveTo2D(x, y, color);
    float y1 = y + h;
    cam->LineTo2D(x, y1, 0u);
    cam->MoveTo2D(x, y, color);
    float x1 = x + w;
    cam->LineTo2D(x1, y, 0u);
    cam->MoveTo2D(x, y1, color);
    cam->LineTo2D(x1, y1, 0u);
    int i;
    for (i = 0; i < m_nRangeSteps - 1; i++) {
        float yy = h * m_pSteps[i] + y;
        cam->MoveTo2D(x, yy, color);
        cam->LineTo2D(w * 0.5f + x, yy, 0u);
    }
    cam->EndLines();
    if (m_pFont) {
        char text[32];
        x += 2.0f;                      // (p5) the labels start 2 right of the scale (ours used x + 2 as their y)
        int align = 4;
        float fh = (float)m_pFont->GetHeight(1.0f) + 4.0f;
        if (w > 0.0f) {
            align = 6;
            x -= 68.0f;
        }
        bool draw = true;
        for (i = 0; i < m_nRangeSteps; i++) {
            if (draw) {
                float ty = h * m_pSteps[i] + fh * 0.5f + y;
                sprintf(text, "%d", min / 100);
                m_pFont->Print(cam, x, ty, 64.0f, fh, text, align, color, 1.0f, 1.0f, 0, 0, 0, 0u);
                draw = i == 0 || fh - 2.0f < (m_pSteps[i] - m_pSteps[i - 1]) * h;
            } else
                draw = true;
            min += step;
        }
    }
}

// FUNCTION: SH3CONTROLLERS 0x1000c800
void CRadarView::DrawProfile(sCamera *cam, float x, float y, unsigned int color, unsigned int color2)
{
    cam->BeginLines(true);
    cam->MoveTo2D(x, y, color);
    cam->LineTo2D(x, (float)m_nProfile + y, 0u);
    cam->MoveTo2D(x - m_pProfile[0], y, color2);
    // one counter per loop: the original homes the second in a dead argument slot (codegen-recipes item 47)
    for (int i = 0; i < m_nProfile; i++)
        cam->LineTo2D(x - m_pProfile[i + 1], (float)i + y, 0u);
    cam->MoveTo2D(x + m_pProfile[0], y, color2);
    for (int i = 0; i < m_nProfile; i++)
        cam->LineTo2D(x + m_pProfile[i + 1], (float)i + y, 0u);
    cam->EndLines();
    if (m_pFont)
        m_pFont->Print(cam, x - 15.0f, y, 30.0f, 20.0f, "hm", 1, color, 1.0f, 1.0f, 0, 0, 0, 0u);
}

// FUNCTION: SH3CONTROLLERS 0x1000c9c0
int CRadarView::AddContact(float dist, float val)
{
    int i;
    for (i = m_nContacts; i > 0; i--) {
        if (!(dist < m_Contacts[i - 1].dist))
            break;
        if (i < 10)
            m_Contacts[i] = m_Contacts[i - 1];
    }
    if (i < 10) {   // the store block first, `return -1` after it (item 37's shape)
        m_Contacts[i].dist = dist;
        m_Contacts[i].val = val;
        STAB_DO(if (m_nContacts < 10) m_nContacts++) STAB_ORIG(m_nContacts++)   // COL-65: the count stays at 10
        return i;
    }
    return -1; }

// FUNCTION: SH3CONTROLLERS 0x1000cba0
CRadarView::CRadarView(sRuntimeInstance **list, sObject *owner) : RadarViewBase(list, owner)
{
    m_nTexDim = 0x100;
    m_nBorder = 10;
    m_nRangeSteps = 1;
    m_nRanges = 0;
    m_pRanges = 0;
    m_nRange = 0;
    m_fLogFactor = 10.0f;
    m_TgaFile[0] = 0;
    m_pScreen = 0;
    m_pMark = 0;
    memset(m_Contacts, 0, sizeof(m_Contacts));
    m_nContacts = 0;
    m_pSteps = 0;
    m_nMode = 0;
    m_nProfile = 0;
    m_pProfile = 0;
    m_pFont = 0;
}

// FUNCTION: SH3CONTROLLERS 0x1000cc40
CRadarView::CRadarView(CRadarView &other) : RadarViewBase(other)
{
    m_nTexDim = other.m_nTexDim;
    m_nBorder = other.m_nBorder;
    m_nRanges = other.m_nRanges;
    if (!m_nRanges) m_pRanges = 0; else {
#line 86 // LAYOUT (snd3_pad)
        m_pRanges = (RadarRange *)EngAlloc(m_nRanges * sizeof(RadarRange), __FILE__, __LINE__); //@L86
        memcpy(m_pRanges, other.m_pRanges, m_nRanges * sizeof(RadarRange));
    }   // the zero arm first: the original falls through to it (jne to the copy)

    m_nRange = 0;
    m_fLogFactor = other.m_fLogFactor;
    strncpy(m_TgaFile, other.m_TgaFile, sizeof(m_TgaFile));
    m_pScreen = 0;
    m_pMark = 0;
    memset(m_Contacts, 0, sizeof(m_Contacts));
    m_nContacts = 0;
    m_pSteps = 0;
    m_nMode = 0;
    m_pFont = 0; STAB_DO(m_nRangeSteps = other.m_nRangeSteps; m_nProfile = 0; m_pProfile = 0)   // COL-63: not malloc garbage (Init sizes m_pSteps by it, the dtor frees m_pProfile)
}

// FUNCTION: SH3CONTROLLERS 0x1000cd10
CRadarView::~CRadarView()
{
    if (m_pMark)
        m_pMark->DeleteMe();
    if (m_pRanges)
        EngFree(m_pRanges);
    if (m_pSteps)
        EngFree(m_pSteps);
    if (m_pProfile)
        EngFree(m_pProfile);
}

// FUNCTION: SH3CONTROLLERS 0x1000cd70
void CRadarView::Update(float scale, float noise)
{
    STAB_DO(if (!m_pRanges || m_nRanges <= 0 || m_nRange < 0 || m_nRange >= m_nRanges || !m_pProfile) { m_nContacts = 0; return; }) int steps = m_nRangeSteps;   // COL-64: no Ranges / no profile
    int step = m_pRanges[m_nRange].Step;
    int k = 0;
    for (int i = 0; i <= m_nProfile; i++) {
        float v = 0.0f;
        if (k < m_nContacts
            && m_Contacts[k].dist < DialExp((float)i / (float)m_nProfile, m_fLogFactor) * (float)((steps - 1) * step)
                                    + (float)m_pRanges[m_nRange].Min)
            v = scale * m_Contacts[k++].val;
        float hi = v + noise;
        if (v < hi)
            hi = (float)((hi - v) * (Random32() * 2.3283064365386963e-10) + v);
        m_pProfile[i] = hi;
    }
    m_nContacts = 0;
}

// FUNCTION: SH3CONTROLLERS 0x1000cf20
bool CRadarView::BeforeRender(sCamera *cam, Transform3D *tr, bool b)
{
    if (m_pScreen && m_pScreen->textures[0]) {
        float alpha[2];
        Quat c;
        alpha[0] = 0.0f;
        alpha[1] = 0.7f;
        float a = alpha[m_nMode];
        c.x = 1.0f;
        c.y = 1.0f;
        c.z = 1.0f;
        c.w = 1.0f;
        m_pScreen->SetColor(&c);
        FLD(float, m_pScreen, 0x4C) = a;
        if (GetTimeCompr((E_TimeCompr)0x12) != 0.0f)
            Update(0.01f, 5.0f);
        cam->SetRenderTarget(m_pScreen->textures[0], 0, 0, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
        DrawBackground(cam);
        DrawScales(cam);
        cam->ReleaseRenderTarget();
    }
    return true;
}

// FUNCTION: SH3CONTROLLERS 0x1000d010
bool CRadarView::Init()
{
    sGeometry *g = target ? ((sObject *)target)->geometry : 0;
    m_pScreen = g ? g->materials[0] : 0;
    if (!m_pScreen)
        return false;
    int bit;
    for (bit = 30; bit > 0; bit--)
        if (m_nTexDim & (1 << bit))
            break;
    m_nTexDim = 1 << bit;
    m_pScreen->DeleteMe();
    sTexture *tex = Tex.AddTexture("$$$Radar_screen_texture$$$", 0, (MatFlag)8, (TexFormat)8, m_nTexDim, m_nTexDim,
                                   (DataFormat)6, (TexType)0, 1, true);
#line 147 // LAYOUT (snd3_pad)
    m_pScreen = new(__FILE__, __LINE__) LocalMaterial(0xFFFFFFFE, 0, 0.0f, 0.0f, 0.0f, 0, tex, 0); //@L147
    m_pScreen->refcount++;
    g->materials[0] = m_pScreen;
    sTexture *mark = LoadTgaTexture(m_TgaFile, 0x28, 8, 0u);

    m_pMark = new(__FILE__, __LINE__) LocalMaterial(0xFFFFFFFE, 0, 0.0f, 0.0f, 0.0f, 0, mark, 0); //@L152
    if (m_nRangeSteps && m_nRanges && m_pRanges) {
        if (m_nRangeSteps < 1)
            m_nRangeSteps = 0;
#line 155 // LAYOUT (snd3_pad)
        else
            m_pSteps = (float *)EngAlloc(m_nRangeSteps * sizeof(float), __FILE__, __LINE__); //@L156
        for (int i = 0; i < m_nRangeSteps; i++)
            m_pSteps[i] = DialLog((float)i / (float)(m_nRangeSteps - 1), m_fLogFactor);
    }
    m_nProfile = m_nTexDim - m_nBorder * 2;
    if (m_nProfile < 1)
        m_nProfile = 0;
    else
        m_pProfile = (float *)EngAlloc(m_nProfile * sizeof(float) + sizeof(float), __FILE__, __LINE__); //@L164
    Update(1.0f, 5.0f);
    return true;
}

// FUNCTION: SH3CONTROLLERS 0x1000d280
void CRadarView::Action(float dt)
{
    if (!m_bFlag)
        m_bFlag = Init();
}

// Header (RadarView.h, TRuntime.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x1000c980
// CRadarView::NextRange
// FUNCTION: SH3CONTROLLERS 0x1000cae0
// CRadarView::SetMode
// FUNCTION: SH3CONTROLLERS 0x1000cb00
// CRadarView::InRange
// FUNCTION: SH3CONTROLLERS 0x1000cb50
// TRuntime<CRadarView,...>::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x1000cb80
// TRuntime<CRadarView,...>::GetRuntimeClass
// FUNCTION: SH3CONTROLLERS 0x1000cb90
// TRuntime<CRadarView,...>::GetClassID
// FUNCTION: SH3CONTROLLERS 0x1000cc30
// CRadarView::SetFont
// FUNCTION: SH3CONTROLLERS 0x1000ce90
// TRuntime<CRadarView,...>::Clone
// FUNCTION: SH3CONTROLLERS 0x1000cec0
// TRuntime<CRadarView,...>::RuntimeClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x1000cf00
// CRadarView::`scalar deleting destructor'
